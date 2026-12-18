// SPDX-License-Identifier: Apache-2.0
#include <dali-ui/ui-test-application.h>
#include <ui-async-task-manager.h>
#include <chrono>
#include <initializer_list>
#include <iostream>
#include <set>
#include <stdexcept>
#include <thread>
#include "memory-log.h"
#include "mmplayer-source.h"
#ifdef NETFLIX_TV_AUDIO
#include "audio-probe.h"
#endif

namespace Test
{
void EmitGlobalTimerSignal();
}

namespace
{
using namespace Dali;
using namespace Dali::Ui;

void Require(bool ok, const std::string& what)
{
  if(!ok) throw std::runtime_error(what);
}

float Width(Actor v)
{
  return v.GetCurrentProperty<Vector3>(Actor::Property::SIZE).x;
}

float X(Actor v)
{
  return v.GetCurrentProperty<Vector3>(Actor::Property::POSITION).x;
}

bool Above(Actor front, Actor back)
{
  auto parent = front.GetParent();
  if(!parent || parent != back.GetParent()) return false;
  for(unsigned i = 0; i < parent.GetChildCount(); ++i)
  {
    if(parent.GetChildAt(i) == back) return true;
    if(parent.GetChildAt(i) == front) return false;
  }
  return false;
}

std::vector<Actor> Find(Actor parent, const char* name)
{
  std::vector<Actor> found;
  for(unsigned i = 0; i < parent.GetChildCount(); ++i)
  {
    auto child = parent.GetChildAt(i);
    if(child.GetName() == name) found.push_back(child);
  }
  return found;
}

bool Ready(Actor root)
{
  auto image = ImageView::DownCast(root);
  if(image && root.GetName() != "preview" && root.GetName() != "detail-preview")
  {
    const auto status = image.GetLoadingStatus();
    Require(status != Ui::Visual::ResourceStatus::FAILED, "Failed image: " + std::string(image.GetResourceUrl().CStr()));
    if(status != Ui::Visual::ResourceStatus::READY) return false;
  }
  for(unsigned i = 0; i < root.GetChildCount(); ++i)
    if(!Ready(root.GetChildAt(i))) return false;
  return true;
}

// Inspect settled scene bindings only. A reused URL can still need a decode,
// so neither this count nor the file sizes represent network or GPU usage.
void CollectArt(Actor actor, const std::set<std::string>& paths, std::set<std::string>& active)
{
  auto image = ImageView::DownCast(actor);
  if(image)
  {
    const std::string path = image.GetResourceUrl().CStr();
    if(paths.count(path)) active.insert(path);
  }
  for(unsigned i = 0; i < actor.GetChildCount(); ++i) CollectArt(actor.GetChildAt(i), paths, active);
}

void TestCounters()
{
  using namespace NetflixTv;
  Require(PayloadBytes(Pixel::COMPRESSED_RGBA_ASTC_8x8_KHR, 957, 504) == 120960, "8x8 ASTC rounded blocks");
  Require(PayloadBytes(Pixel::COMPRESSED_RGBA_ASTC_6x6_KHR, 300, 420) == 56000, "6x6 ASTC poster");
  Require(PayloadBytes(Pixel::COMPRESSED_RGBA_ASTC_4x4_KHR, 5, 7) == 64, "4x4 ASTC edge");
  Require(PayloadBytes(Pixel::RGB888, 300, 420) == 378000, "RGB888 poster");
  Gpu::Counters counters;
  using Status = Gpu::Result;
  Require(Gpu::Failure(EACCES) == Status::Denied && Gpu::Failure(EPERM) == Status::Denied &&
          Gpu::Failure(ENOENT) == Status::Missing && Gpu::Failure(EIO) == Status::ReadError, "GPU access diagnostics");
  std::istringstream other("pos: 0\n"), engine("drm-driver: test\ndrm-engine-render: 15 ns\n");
  Require(Gpu::ReadDrm(other, "1", counters) == Status::NoDrmInfo &&
          Gpu::ReadDrm(engine, "2", counters) == Status::NoCounters, "Missing DRM statistics");
  for(const char* invalid : {"-1 KiB", "1 blocks", "18446744073709551615 MiB", "12 MiB trailing"})
  {
    std::istringstream bad(std::string("drm-driver: test\ndrm-total-vram: ") + invalid);
    Require(Gpu::ReadDrm(bad, "4", counters) == Status::Unsupported && counters.empty(), "Malformed DRM metric");
  }
  std::istringstream zero("drm-driver: test\ndrm-resident-vram: 0 KiB\n");
  Require(Gpu::ReadDrm(zero, "4", counters) == Status::Reported && counters.begin()->second == 0, "Zero is a valid counter");
  counters.clear();
  std::istringstream absent("mali0 total used_pages 999\nkctx pid used_pages\na 21 12\n");
  std::istringstream broken("mali0 total used_pages 999\nkctx pid used_pages\na 24 -1\n");
  Require(Gpu::ReadMali(absent, 24, 4096, counters) == Status::NoPid &&
          Gpu::ReadMali(broken, 24, 4096, counters) == Status::Unsupported && counters.empty(), "Mali missing PID vs invalid data");
  for(auto fd : {"3", "7"})
  {
    std::istringstream input("drm-driver: test\ndrm-client-id: 1\ndrm-pdev: 1:2:3\n"
                             "drm-resident-memory: 3 MiB\ndrm-total-cycles-gpu: 99\n"
                             "drm-shared-memory: 90 KiB\ndrm-total-memory: 4300000\n");
    Gpu::ReadDrm(input, fd, counters);
  }
  const std::string key = "drm/test/1:2:3/client-1/";
  Require(counters.size() == 3 && counters.at(key + "drm-resident-memory") == 3145728 &&
          counters.at(key + "drm-shared-memory") == 92160 && counters.at(key + "drm-total-memory") == 4300000,
          "DRM units, duplicate descriptors and cycle exclusion");
  counters.clear();
  std::istringstream unsupported("mali0 total used_pages 999\nabc 24 12\n");
  Require(Gpu::ReadMali(unsupported, 24, 4096, counters) == Status::Unsupported, "Missing Mali header");
  Require(counters.empty(), "Unsupported data must not become a GPU measurement");
  std::istringstream mali("mali0 total used_pages 999\nkctx pid used_pages\na 24 12\nb 83 27\nc 24 3\n");
  Gpu::ReadMali(mali, 24, 16384, counters);
  Require(counters.size() == 1 && counters.at("mali/mali0/context-used") == 15 * 16384, "Mali PID and page size");
  std::cout << "PASS: texture payload, DRM and Mali accounting\n";
}

void TestTextureLifetime()
{
  TvDemo::TextureTracker tracker;
  tracker.Start();
  auto texture = Texture::New(TextureType::TEXTURE_2D, Pixel::RGBA8888, 4, 4);
  tracker.BeginSample();
  tracker.Observe(texture);
  tracker.Observe(texture);
  Require(tracker.Read().live == 64 && tracker.Read().seen == 1, "One handle, two bindings");
  auto data = PixelData::New(new uint8_t[16]{}, 16, 2, 2, Pixel::RGBA8888, PixelData::DELETE_ARRAY);
  Require(texture.Upload(data, 0, 0, 0, 0, 2, 2), "Partial upload");
  tracker.BeginSample(); // no binding in this sample, still alive
  Require(tracker.Read().live == 64 && tracker.Read().released == 0, "Unbound texture retained by owner");
  {
    auto transient = Texture::New(TextureType::TEXTURE_2D, Pixel::RGBA8888, 8, 8);
    Require(bool(transient), "Transient texture");
  }
  texture.Reset();
  tracker.BeginSample();
  const auto stats = tracker.Read();
  Require(!stats.live && stats.seen == stats.released && !stats.unknown, "Tracker must not retain textures");
#ifdef TV_DEMO_TEXTURE_EVENTS
  Require(stats.events && stats.uploads == 1 && stats.seen == 2 && stats.peak == 320, "Between-sample lifetime");
#else
  Require(!stats.events && stats.peak == 64 && stats.seen == 1, "Stock Core sampled lifetime");
#endif
  tracker.ResetPeak();
  Require(!tracker.Read().peak, "No stale interval peak");
  tracker.Stop();
}

// Exercise the same scene and log timer, without a physical GPU.
void ExerciseMemory()
{
  using namespace NetflixTv;
  UiTestApplication harness(1920, 1080);
  TestTextureLifetime();
  auto window = harness.GetWindow();
  auto root = window.GetRootLayer();
  SampleSession session(false);
  session.Mount(window);
  const bool empty = Enabled("NETFLIX_TV_EMPTY");
  const bool noImage = Enabled("NETFLIX_TV_NO_IMAGE");
  const bool noVideo = Enabled("NETFLIX_TV_NO_VIDEO");
  auto frame = [&]
  {
    harness.SendNotification();
    harness.Render(16);
    harness.RunIdles();
    Test::AsyncTaskManager::ProcessAllCompletedTasks();
  };
  for(const char* key : {"", "Down", "Right", "Return", "Escape"})
  {
    if(*key)
    {
      auto event = KeyEvent::New();
      event.SetKeyName(key);
      event.SetState(KeyEvent::DOWN);
      window.KeyEventSignal().Emit(window, event);
    }
    for(int i = 0; i < 50; ++i) frame();
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(8);
    while(!empty && !noImage && !Ready(root))
    {
      Require(std::chrono::steady_clock::now() < until, "Pending image in memory test");
      std::this_thread::sleep_for(std::chrono::milliseconds(3));
      frame();
    }
    frame();
    SceneMemory scene;
    scene.Inspect(root);
    Require(Find(root, "browse").empty() == empty, "Empty window must skip browse scene");
    Require((scene.image == 0) == (noImage || empty), "Unexpected artwork in memory test");
    if(noVideo || empty) Require(scene.videoViews == 0, "Video view in isolated run");
    if(!empty && std::string_view(key) == "Return")
    {
      auto selected = Find(Find(root, "browse").at(0), "selection").at(0);
      auto panel = Find(selected, "detail-ui").at(0);
      if(noVideo) Require(Find(panel, "play").empty(), "Manual play offered with video off");
    }
    Test::EmitGlobalTimerSignal();
    if(empty) break;
  }
  session.Unmount();
  Test::EmitGlobalTimerSignal();
  Require(Find(root, "browse").empty(), "Memory test teardown");
  std::cout << "PASS: memory sampling and isolated scene\n";
}

void Exercise()
{
  const NetflixTv::Catalog catalog;
  UiTestApplication        harness(1920, 1080);
  // Only inspect the source descriptor. Never hand a fake session to a player.
  int session = 0;
  for(bool underlay : {false, true})
  {
    auto source = NetflixTv::MakeMmPlayerSource(&session, underlay);
    Require(source && source.IsValid() && source.GetOwnership() == Dali::VideoSourceOwnership::EXTERNAL,
            "MMPlayer source ownership");
    Require(source.GetRenderingMode() == (underlay ? Dali::VideoRenderingMode::UNDERLAY : Dali::VideoRenderingMode::NATIVE_IMAGE),
            "MMPlayer rendering mode");
  }
  std::cout << "PASS: external MMPlayer descriptors for NativeImage and underlay\n";
  auto                     window = harness.GetWindow();
  NetflixTv::BrowseView    controller;
  controller.Mount(window);
  auto canvas = Find(window.GetRootLayer(), "browse").at(0);
  auto send   = [&](const std::string& key)
  {
    auto event = KeyEvent::New();
    event.SetKeyName(key.c_str());
    event.SetState(KeyEvent::DOWN);
    window.KeyEventSignal().Emit(window, event);
  };
  auto frame = [&]
  {
    harness.SendNotification();
    harness.Render(16);
    harness.RunIdles();
    Test::AsyncTaskManager::ProcessAllCompletedTasks();
  };
  auto settle = [&](const std::string& key)
  {
    const auto until  = std::chrono::steady_clock::now() + std::chrono::seconds(8);
    int        stable = 0;
    while(stable < 3)
    {
      frame();
      stable = !controller.Moving() && Ready(canvas) ? stable + 1 : 0;
      Require(std::chrono::steady_clock::now() < until, "Pending UI at " + key);
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    controller.LogImages();
  };
  auto run = [&](const std::string& key, int id, int posters, int peeks)
  {
    if(!key.empty()) send(key);
    settle(key);
    const auto focus = Find(canvas, "selection");
    Require(focus.size() == 1, "Retained outgoing selection at " + key);
    auto selected = focus[0];
    if(NetflixTv::Setting("NETFLIX_TV_AUTOPLAY") == "0")
      Require(Find(selected, "preview").empty(), "Autoplay disabled but preview attached");
    auto photo = ImageView::DownCast(selected.GetChildAt(0));
    Require(photo && photo.GetResourceUrl() == catalog.items[id].wide.c_str(), "Wrong wide image at " + key);
    auto neighbors = Find(canvas, "poster");
    auto below     = Find(canvas, "peek");
    Require(int(neighbors.size()) == posters && int(below.size()) == peeks,
            "Unexpected cards at " + key + " for title " + std::to_string(id) + " (posters " + std::to_string(neighbors.size()) + ", peeks " + std::to_string(below.size()) + ")");
    if(posters) Require(X(selected) == 64.f && Width(selected) == 912.f, "Selection left its anchor at " + key);
    float x = 994.f;
    for(auto v : neighbors)
    {
      Require(X(v) == x && Width(v) == (catalog.local ? 366.f : 316.f), "Wrong poster geometry at " + key);
      x += Width(v) + 18.f;
    }
    for(auto v : below)
      Require(Width(v) == 316.f, "Wrong preview row width");
    if(!catalog.items[id].logo.empty())
    {
      bool       logo      = false;
      const auto panels    = Find(selected, "detail-ui");
      auto       container = panels.empty() ? selected : panels.front();
      for(unsigned i = 0; i < container.GetChildCount(); ++i)
      {
        auto image = ImageView::DownCast(container.GetChildAt(i));
        if(image && image.GetResourceUrl() == catalog.items[id].logo.c_str()) logo = true;
      }
      Require(logo, "Missing title logo");
    }
    return selected;
  };

  const NetflixTv::BrowseModel reference(catalog);
  auto checkWindow = [&](int row, int column)
  {
    // Check exact URLs on both sides of the wrap, including invisible views.
    for(bool next : {false, true})
    {
      const int index = row + (next ? 1 : 0);
      const auto warm = Find(canvas, next ? "prefetch-next" : "prefetch-current");
      if(index < 0 || index >= static_cast<int>(reference.shelves.size()))
      {
        Require(warm.empty(), "Prefetch beyond Home");
        continue;
      }
      const auto& shelf = reference.shelves[index];
      auto visible = Find(canvas, next ? "peek" : "poster");
      if(!next) visible.push_back(Find(canvas, "selection").at(0));
      Require(visible.size() + warm.size() == 9, "Incorrect Home load window");
      std::multiset<std::string> actual, expected;
      for(auto card : warm)
      {
        Require(!card.IsVisible(), "Prefetch made visible");
        visible.push_back(card);
      }
      for(auto card : visible)
      {
        auto image = ImageView::DownCast(card.GetChildAt(0));
        Require(image.GetRendererCount() > 0, "Missing renderer on loaded poster");
        actual.insert(image.GetResourceUrl().CStr());
      }
      for(int offset = -2; offset <= 6; ++offset)
      {
        const auto& title = catalog.items[shelf.items[shelf.Wrap((next ? 0 : column) + offset)]];
        expected.insert(!next && offset == 0 ? title.wide : title.poster);
      }
      Require(actual == expected, "Wrong Home load window on row " + std::to_string(index));
    }
  };
  auto hero = run("", 0, 0, 6);
  checkWindow(-1, 0);
  Require(Width(hero) == 1792.f && X(hero) == 64.f, "Hero geometry");
  auto menu = [&] { return Find(canvas, "navigation").at(0); };
  Require(Find(menu(), "tab-underline").size() == 1 && Find(menu(), "tab-focus").empty() &&
          Find(menu(), "brand").size() == 1, "Header on Home");
  if(NetflixTv::Setting("NETFLIX_TV_IMAGE_AUDIT") == "1")
  {
    std::set<std::string> paths, seen, previous;
    for(const auto& item : catalog.items)
    {
      paths.insert(item.wide);
      paths.insert(item.poster);
      if(!item.logo.empty()) paths.insert(item.logo);
    }
    std::cout << "ART,action,column,unique_active,added_since_previous,unique_seen,file_bytes_active,row" << std::endl;
    auto measure = [&](const char* action, int row, int column)
    {
      std::set<std::string> active;
      CollectArt(canvas, paths, active);
      Require(!active.empty(), "No artwork at " + std::string(action));
      size_t added = 0, bytes = 0;
      for(const auto& path : active)
      {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        Require(file.good() && file.tellg() > 0, "Cannot measure " + path);
        bytes += static_cast<size_t>(file.tellg());
        added += !previous.count(path);
        seen.insert(path);
      }
      std::cout << "ART," << action << ',' << column << ',' << active.size() << ',' << added << ','
                << seen.size() << ',' << bytes << ',' << row << std::endl;
      previous = std::move(active);
    };
    measure("home", -1, -1);
    for(int r = 0; r < static_cast<int>(reference.shelves.size()); ++r)
    {
      const auto& row = reference.shelves[r].items;
      const int peeks = r + 1 < static_cast<int>(reference.shelves.size()) ? 6 : 0;
      for(int i = 0; i < static_cast<int>(row.size()); ++i)
      {
        run(i ? "Right" : "Down", row[i], 3, peeks);
        checkWindow(r, i);
        measure(i ? "right" : "down", r, i);
      }
      if(!r)
      {
        const int last = static_cast<int>(row.size()) - 1;
        run("Return", row.back(), 0, 0);
        Require(Find(canvas, "prefetch-current").empty() && Find(canvas, "prefetch-next").empty(), "Retained Home prefetch in detail");
        measure("detail", r, last);
        run("Escape", row.back(), 3, peeks);
        checkWindow(r, last);
        measure("back", r, last);
      }
      run("Right", row.front(), 3, peeks);
      checkWindow(r, 0);
      measure("wrap", r, 0);
    }
    controller.Unmount();
    return;
  }
  send("Escape");
  send("Left");
  send("Left");
  settle("profile navigation");
  Require(Find(Find(canvas, "navigation").at(0), "profile-focus").size() == 1, "Profile unreachable from Search");
  send("Return");
  send("Right");
  settle("profiles");
  Require(Find(canvas, "profile-picker").size() == 1 && Find(canvas, "selection").empty() && Find(canvas, "profile-selection").size() == 1, "Profile picker overlay");
  run("Return", 0, 0, 6);
  run("Down", 1, 3, 6);
  // The family profile has two reminders. Repeats and reversals both
  // revisit the same index, but must slide in different directions.
  for(const auto* key : {"Escape", "Right", "Right", "Right", "Down", "Down", "Down"}) send(key);
  run("Down", 2, 1, 0);
  run("Left", 8, 1, 0);
  send("Left");
  frame();
  send("Left");
  run("Left", 2, 1, 0);
  send("Right");
  frame();
  run("Left", 2, 1, 0);
  run("Right", 8, 1, 0);
  for(const auto* key : {"Return", "Down", "Down", "Down", "Down", "Return"}) send(key);
  auto       only     = run("Escape", 2, 0, 0);
  const auto previews = Find(only, "preview");
  for(const auto* key : {"Left", "Right"})
  {
    send(key);
    frame();
    Require(!controller.Moving() && only.GetParent() && Find(only, "preview") == previews, "Restarted single title");
  }
  run("Home", 0, 0, 6);
  std::cout << "PASS: two-title wrap and single-title preview continuity\n";
  // Use the family profile's movie, leaving the main profile's history untouched.
  run("Down", 1, 3, 6);
  run("Down", 1, 3, 6);
  auto watchingDetail = run("Return", 1, 0, 0);
  auto watchingPanel = [&] { return Find(watchingDetail, "detail-ui").at(0); };
  for(int i = 0; i < 7; ++i) send("Down");
  settle("remove watching");
  auto remove = Find(watchingPanel(), "remove-watching").at(0);
  Require(remove.GetCurrentProperty<Vector3>(Actor::Property::POSITION).y +
            remove.GetCurrentProperty<Vector3>(Actor::Property::SIZE).y <= 1080.f, "Removal outside screen");
  run("Return", 1, 0, 0);
  Require(Find(watchingPanel(), "undo-remove").size() == 1, "Missing removal undo");
  run("Return", 1, 0, 0);
  Require(Find(watchingPanel(), "remove-watching").size() == 1, "Unable to undo removal");
  run("Return", 1, 0, 0);
  run("Escape", 3, 3, 6);
  run("Home", 0, 0, 6);
  std::cout << "PASS: remove and undo from detail, focus moves to next item\n";
  send("Escape");
  send("Left");
  send("Left");
  send("Return");
  send("Left");
  run("Return", 0, 0, 6);
  send("Escape");
  send("Left");
  send("Return");
  settle("search");
  Require(Find(canvas, "key-focus").size() == 1 && Find(canvas, "result").size() == 8, "Keyboard and result grid");
  auto searchPoster = Find(canvas, "result").at(0).GetChildAt(0);
  send("Right");
  settle("keyboard navigation");
  Require(Find(canvas, "result").at(0).GetChildAt(0) == searchPoster, "Keyboard navigation reloaded a poster");
  send("Tab");
  send("Down");
  send("Down");
  settle("scrolled results");
  Require(Find(canvas, "result-focus").size() == 1 && Find(canvas, "result").size() == 7, "Scrolled grid");
  auto match = Find(canvas, "result-focus").at(0);
  Require(run("Return", 8, 0, 0) == match, "Result didn't open its own detail");
  send("Escape");
  settle("search return");
  Require(Find(canvas, "result-focus").at(0) == match, "Lost selected search result");
  send("Escape");
  send("z");
  send("z");
  settle("empty search");
  Require(Find(canvas, "result").empty() && Find(canvas, "key-focus").size() == 1, "Empty search stale posters");
  send("Delete");
  for(int i = 0; i < 6; ++i) send("Down");
  settle("categories");
  Require(Find(canvas, "genre-focus").size() == 1, "Genre focus");
  send("Return");
  settle("genre selection");
  const auto genre    = NetflixTv::SearchPanel::Genre(catalog.items[0]);
  const auto matching = std::count_if(catalog.items.begin(), catalog.items.end(), [&](const auto& item)
  { return NetflixTv::SearchPanel::Genre(item) == genre; });
  Require(Find(canvas, "result-focus").size() == 1 && Find(canvas, "result").size() + 1 == std::min<size_t>(8, matching), "Genre filtering");
  run("Home", 0, 0, 6);
  std::cout << "PASS: profile selection, search, poster reuse, result scroll, detail return and genre filter\n";
  hero          = Find(canvas, "selection").at(0);
  auto entering = Find(canvas, "peek").at(0);
  send("Down");
  for(int i = 0; i < 4; ++i) frame();
  const auto y = entering.GetCurrentProperty<Vector3>(Actor::Property::POSITION).y;
  Require(controller.Moving() && hero.GetParent() && y > 202.f && y < 1000.f, "Missing shelf transition");
  if(catalog.local)
  {
    auto h = entering.GetCurrentProperty<Vector3>(Actor::Property::SIZE).y;
    Require(h > 442.f && h < 512.f, "Instant height change on Down");
  }
  auto first = run("", 1, 3, 6);
  checkWindow(0, 0);
  auto preloaded = Find(canvas, "prefetch-current");
  Require(preloaded.size() == 5, "Missing offscreen posters");
  Require(first == entering && !hero.GetParent(), "Hero exit or shelf reuse failed");
  auto ring = Find(canvas, "focus-ring").at(0);
  Require(Width(ring) == 912.f && X(ring) == 64.f, "First focus ring geometry");
  auto next = Find(canvas, "poster").at(0);
  Require(Width(first) == 912.f && X(next) == 994.f, "Initial layout");
  auto image = ImageView::DownCast(next.GetChildAt(0));
  Require(image.GetResourceUrl() == catalog.items[2].poster.c_str(), "Wrong adjacent poster");
  send("Right");
  for(int i = 0; i < 4; ++i) frame();
  const auto width = catalog.local ? 366.f : 316.f;
  Require(controller.Moving() && Width(next) == width && X(next) < 976.f && X(next) > 976.f - width &&
            image.GetResourceUrl() == catalog.items[2].poster.c_str(),
          "Portrait not sliding underneath");
  Require(Width(first) == 912.f && X(first) == 64.f && Above(first, next) &&
            Find(canvas, "selection").at(0) == first,
          "Changed foreground before poster arrived");
  Require(Find(canvas, "focus-ring").size() == 1 && ring.GetParent() == canvas && X(ring) == 64.f &&
            Find(first, "focus-ring").empty() && Find(next, "focus-ring").empty(),
          "Card motion dragged or duplicated focus");
  auto active = run("", 2, 3, 6);
  checkWindow(0, 1);
  auto revealed = Find(canvas, "poster").back();
  Require(std::find(preloaded.begin(), preloaded.end(), revealed) != preloaded.end(), "Prefetched card recreated");
  preloaded.clear();
  Require(active == next && active.GetChildAt(0) == image && !first.GetParent(), "Card reuse or exit failed");
  Require(Width(active) == 912.f && X(active) == 64.f, "Final layout");
  // The portrait comes back out from beneath the still on a left press.
  auto peek  = Find(canvas, "peek").at(0);
  auto shade = peek.GetChildAt(1);
  send("Left");
  for(int i = 0; i < 4; ++i) frame();
  Require(Width(active) == 912.f && X(active) == 64.f && image.GetResourceUrl() == catalog.items[2].wide.c_str(), "Lost front on Left");
  bool emerging = false;
  for(auto poster : Find(canvas, "poster"))
    if(X(poster) > 976.f - width && X(poster) < 994.f && Width(poster) == width)
      emerging = true;
  Require(emerging, "Missing emerging poster");
  Require(peek.GetChildAt(1) == shade, "Horizontal scroll rebuilt the next shelf");
  run("", 1, 3, 6);
  Require(image.GetCurrentProperty<Vector3>(Actor::Property::SCALE) == Vector3::ONE, "Poster scale did not settle");
  send("Right");
  for(int i = 0; i < 4; ++i) frame();
  auto original = Find(canvas, "selection").at(0);
  send("Right");
  frame();
  Require(original.GetParent() && Width(original) == 912.f, "Interrupted movement displaced front card");
  active      = run("Left", 2, 3, 6);
  auto detail = run("Return", 2, 0, 0);
  auto panel  = [&]
  { return Find(detail, "detail-ui").at(0); };
  Require(Find(panel(), "like").size() == 1 && Find(panel(), "remind").size() == 1, "Missing feedback actions");
  Require(detail == active && Width(detail) == 1920.f, "Detail did not reuse the active still");
  Require(Find(detail, "preview").empty() && Find(panel(), "save").size() == 1, "Detail still and My List");
#ifdef NETFLIX_TV_VIDEO
  if(!catalog.items[2].trailer.empty())
  {
    Require(Find(panel(), "play").size() == 1, "Play missing for full trailer");
    if(NetflixTv::Setting("NETFLIX_TV_AUTOPLAY") == "0")
      Require(Find(detail, "detail-video").empty(), "Detail preview started while disabled");
    else
    {
      const auto surface = Find(detail, "detail-video").at(0);
      const auto movie   = ImageView::DownCast(Find(surface, "detail-preview").at(0));
      Require(Above(panel(), surface) && Width(surface) == 1920 && Width(movie) == Width(surface), "Detail video must be behind UI");
      run("Down", 2, 0, 0);
      run("Up", 2, 0, 0);
      Require(movie.GetParent() == surface && surface.GetParent() == detail, "Menu navigation restarted detail video");
      if(NetflixTv::Setting("NETFLIX_TV_SAMPLE_VIDEO") == "1")
      {
        const auto limit   = std::chrono::steady_clock::now() + std::chrono::seconds(6);
        auto       overlay = panel();
        while(overlay.GetCurrentProperty<float>(Actor::Property::OPACITY) > .01f)
        {
          Test::EmitGlobalTimerSignal();
          frame();
          Require(std::chrono::steady_clock::now() < limit, "Detail UI failed to fade");
          std::this_thread::sleep_for(std::chrono::milliseconds(6));
        }
        const auto url = movie.GetResourceUrl();
        Require(!url.Empty() && movie.GetParent() == surface, "Trailer stopped with overlay");
        send("Return");
        settle("wake detail");
        Require(panel() == overlay && Find(canvas, "player").empty(), "Wake activated hidden controls");
        Require(overlay.GetCurrentProperty<float>(Actor::Property::OPACITY) == 1.f, "Overlay failed to return: " +
                                                                                      std::to_string(overlay.GetCurrentProperty<float>(Actor::Property::OPACITY)));
        Require(movie.GetResourceUrl() == url && movie.GetParent() == surface, "Wake restarted the trailer");
#ifdef NETFLIX_TV_AUDIO
        Require(!AudioProbe::opened, "Detail preview opened audio");
#endif
        std::cout << "PASS: detail autoplay, fade, same texture after wake, no accidental play\n";
      }
    }
    send("Return");
    auto       player = Find(canvas, "player").at(0);
    auto       video  = ImageView::DownCast(Find(player, "trailer").at(0));
    const auto until  = std::chrono::steady_clock::now() + std::chrono::seconds(4);
    do
    {
      Test::EmitGlobalTimerSignal();
      frame();
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
      Require(std::chrono::steady_clock::now() < until, "Trailer upload timeout");
    } while(video.GetResourceUrl().Empty() || video.GetLoadingStatus() != Ui::Visual::ResourceStatus::READY);
    Require(Width(player) == 1920 && Width(video) == 1920, "Trailer size");
    for(int i = 0; i < 12; ++i)
    {
      std::this_thread::sleep_for(std::chrono::milliseconds(14));
      Test::EmitGlobalTimerSignal();
      frame();
    }
#ifdef NETFLIX_TV_AUDIO
    // The bundled clip is known to have an AAC stream. Local media may not.
    const bool checkAudio = catalog.items[2].trailer == TV_SAMPLE_CLIP && NetflixTv::Setting("NETFLIX_TV_AUDIO") != "0";
    auto waitForAudio = [&](auto condition, const char* message)
    {
      const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(2);
      while(!condition())
      {
        Require(std::chrono::steady_clock::now() < limit, message);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
      }
    };
    if(checkAudio)
    {
      waitForAudio([] { return AudioProbe::writes > 0; }, "Missing audio samples");
      Require(AudioProbe::opened == 1 && AudioProbe::stereo, "Expected one stereo output");
      send("m");
      waitForAudio([] { return AudioProbe::closed == 1; }, "Mute left output open");
      const auto before = AudioProbe::writes.load();
      send("m");
      waitForAudio([&] { return AudioProbe::writes > before; }, "Unmute did not resume audio");
    }
#endif
    send("space");
    auto overlay = Find(player, "paused").at(0);
    Require(Find(overlay, "progress").size() == 1, "Playback position not displayed");
    Require(Find(player, "paused").size() == 1, "Pause overlay");
#ifdef NETFLIX_TV_AUDIO
    if(checkAudio) waitForAudio([] { return AudioProbe::closed == 2; }, "Pause left output open");
#endif
    send("Return");
    Require(Find(player, "paused").empty(), "Resume");
#ifdef NETFLIX_TV_AUDIO
    if(checkAudio) waitForAudio([] { return AudioProbe::opened == 3; }, "Resume left audio paused");
#endif
    window.FocusChangedSignal().Emit(window, false);
    window.FocusChangedSignal().Emit(window, true);
#ifdef NETFLIX_TV_AUDIO
    if(checkAudio)
    {
      waitForAudio([] { return AudioProbe::closed == 3; }, "Focus loss left output open");
      std::cout << "PASS: stereo audio, mute, unmute, pause, resume and focus loss\n";
    }
    if(NetflixTv::Setting("NETFLIX_TV_AUDIO") == "0") Require(!AudioProbe::opened, "Audio opened while disabled");
#endif
    Require(Find(player, "paused").size() == 1 && video.GetParent() == player, "Lost paused trailer on focus change");
    send("Escape");
    Require(!player.GetParent() && !video.GetParent() && Find(panel(), "play").size() == 1, "Trailer exit");
    Require(Find(panel(), "restart").size() == 1, "Missing restart after watching part of the trailer");
    run("Down", 2, 0, 0);
    run("Down", 2, 0, 0);
    std::cout << "PASS: full trailer, pause, resume, focus loss and back to detail\n";
  }
  else
#endif
    Require(Find(panel(), "play").empty() && Find(detail, "detail-video").empty(), "Unexpected playback without a playable trailer");
  Require(Find(panel(), "episodes").size() == 1, "Missing episode action for series");
  run("Return", 2, 0, 0);
  Require(Find(panel(), "episode-list").size() == 1 && Find(detail, "detail-video").empty(), "Episode list must release the trailer");
  run("Down", 2, 0, 0);
  run("Right", 2, 0, 0);
  run("Down", 2, 0, 0);
  Require(Find(panel(), "episode-focus").size() == 1, "Episode selection");
  run("Return", 2, 0, 0);
  Require(Find(panel(), "episodes").size() == 1 && Find(panel(), "episode-list").empty(), "Episode selection returns to detail");
  run("Down", 2, 0, 0);
  run("Return", 2, 0, 0);
  run("Down", 2, 0, 0);
  Require(Find(panel(), "rating-option").size() == 2, "Three rating choices expected");
  const float likeX = X(Find(panel(), "rating-focus").at(0));
  run("Right", 2, 0, 0);
  Require(X(Find(panel(), "rating-focus").at(0)) > likeX, "Cannot focus Love");
  run("Return", 2, 0, 0);
  run("Left", 2, 0, 0);
  run("Left", 2, 0, 0);
  Require(X(Find(panel(), "rating-focus").at(0)) < likeX, "Cannot focus Not for me");
  run("Right", 2, 0, 0);
  run("Return", 2, 0, 0);
  run("Up", 2, 0, 0);
  Require(Find(panel(), "rating-option").empty() && Find(panel(), "like").size() == 1, "Rating row did not collapse");
  std::cout << "PASS: expand, move and collapse three rating options in details\n";
  Require(run("Escape", 2, 3, 6) == detail, "Selection changed on back");
  run("Left", 1, 3, 6);
  run("Return", 1, 0, 0);
  Require(Find(canvas, "episodes").empty(), "Episode action on a movie");
  run("Escape", 1, 3, 6);
  detail = run("Right", 2, 3, 6);
  std::cout << "PASS: series-only episode list, season change, episode focus and return\n";
  auto previousImage = detail.GetChildAt(0);
  send("Right");
  for(int i = 0; i < 5; ++i) frame();
  Require(X(detail) == 64.f && detail.GetParent(), "Selection slid away early");
  auto reversed = run("Left", 2, 3, 6);
  Require(reversed == detail && reversed.GetChildAt(0) == previousImage &&
            X(reversed) == 64.f && reversed.GetCurrentProperty<float>(Actor::Property::OPACITY) == 1.f,
          "Reversing recreated or lost the previous still");
  for(int i = 0; i < 16; ++i)
  {
    send(i % 2 ? "Left" : "Right");
    frame();
    Require(Find(canvas, "selection").size() <= 2, "Outgoing card backlog");
  }
  active = run("", 2, 3, 6);
  Require(Width(active) == 912 && X(active) == 64, "Interrupted motion");
  run("Escape", 2, 3, 6);
  Require(Find(menu(), "tab-underline").empty() && Find(menu(), "tab-focus").size() == 1, "Back to top menu");
  run("Right", 2, 3, 6);
  run("Down", 2, 3, 6);
  Require(Find(menu(), "tab-underline").size() == 1 && Find(menu(), "tab-focus").empty(), "Tab after leaving menu");
  auto seriesChart = run("Down", 7, 3, 6);
  Require(Find(seriesChart, "rank").size() == 1, "Missing series chart");
  run("Down", 7, 3, 6);
  const auto newSeries = reference.NewReleases(NetflixTv::SERIES).items.front();
  run("Down", newSeries, 3, 0);
  run("Escape", newSeries, 3, 0);
  run("Right", newSeries, 3, 0);
  run("Down", 1, 3, 6);
  auto movieChart = run("Down", 11, 3, 6);
  Require(Find(movieChart, "rank").size() == 1, "Missing movie chart");
  run("Down", 9, 3, 6);
  run("Down", reference.NewReleases(NetflixTv::MOVIES).items.front(), 3, 0);
  std::cout << "PASS: menu focus, category charts and new releases\n";
  run("Home", 0, 0, 6);
  auto checkPosters = [&](std::initializer_list<int> ids)
  {
    const auto posters = Find(canvas, "poster");
    Require(posters.size() == ids.size(), "Duplicated or missing neighbor");
    size_t i = 0;
    for(int id : ids)
    {
      auto photo = ImageView::DownCast(posters[i++].GetChildAt(0));
      Require(photo.GetResourceUrl() == catalog.items[id].poster.c_str(), "Wrong poster order across wrap");
    }
  };
  const auto firstSample = static_cast<int>(std::size(NetflixTv::titles));
  const auto lastSample  = static_cast<int>(catalog.items.size()) - 1;
  first                  = run("Down", 1, 3, 6);
  ring                   = Find(canvas, "focus-ring").at(0);
  next                   = Find(canvas, "poster").at(0);
  send("Left");
  for(int i = 0; i < 4; ++i) frame();
  Require(controller.Moving() && X(next) > 994.f && X(next) < 994.f + width + 18.f &&
            X(first) == 64.f && Above(first, next) && X(ring) == 64.f,
          "First to last did not slide right");
  Require(run("Right", 1, 3, 6) == first, "Reversing across first lost foreground");
  checkPosters({2, 3, 5});
  auto last = run("Left", lastSample, 3, 6);
  checkWindow(0, static_cast<int>(reference.shelves.front().items.size()) - 1);
  checkPosters({1, 2, 3});
  next = Find(canvas, "poster").at(0);
  send("Right");
  for(int i = 0; i < 4; ++i) frame();
  Require(controller.Moving() && X(next) < 994.f && X(next) > 976.f - width &&
            X(last) == 64.f && Above(last, next) && X(ring) == 64.f,
          "Last to first did not slide left");
  Require(run("Left", lastSample, 3, 6) == last, "Reversing across last lost foreground");
  Require(Find(canvas, "focus-ring").at(0) == ring, "Recreated focus at wrap");
  run("Return", lastSample, 0, 0);
  Require(Find(canvas, "focus-ring").empty(), "Shelf focus visible over detail");
  Require(run("Escape", lastSample, 3, 6) == last, "Lost wrapped selection on return");
  checkPosters({1, 2, 3});
  run("Right", 1, 3, 6);
  for(int id : {2, 3, 5, 0, 4, 6, 7}) run("Right", id, 3, 6);
  run("Right", firstSample, 3, 6);
  auto sweep = [&](const char* key, int count)
  {
    for(int i = 0; i < count; ++i)
    {
      send(key);
      frame();
      Require(Find(canvas, "selection").size() == 1 && Find(canvas, "poster").size() <= 4 &&
                Find(canvas, "peek").size() == 6,
              "Long scroll retained offscreen cards");
    }
  };
  sweep("Right", static_cast<int>(reference.shelves[0].items.size()) * 8 - 9);
  run("", lastSample, 3, 6);
  checkPosters({1, 2, 3});
  sweep("Right", 3);
  run("", 3, 3, 6);
  sweep("Left", 3);
  run("", lastSample, 3, 6);
  sweep("Left", static_cast<int>(reference.shelves[0].items.size()) * 8 - 9);
  run("", firstSample, 3, 6);
  run("Left", 7, 3, 6);
  for(int id : {6, 4, 0, 5, 3, 2, 1}) run("Left", id, 3, 6);
  // Reverse beyond the start of an in-flight move.
  send("Right");
  frame();
  sweep("Left", 3);
  run("", lastSample - 1, 3, 6);
  checkPosters({lastSample, 1, 2});
  sweep("Right", 2);
  run("", 1, 3, 6);
  std::cout << "PASS: repeated Home wraps both ways, fixed focus, bounded views, wrap, repeats, reversals and detail return\n";
  send("Down");
  frame();
  run("Left", reference.shelves[1].items.back(), 3, 6);
  auto watching = run("Right", 0, 3, 6);
  Require(Width(Find(watching, "progress").at(0)) > 465 && Width(Find(watching, "progress").at(0)) < 471, "Continue watching fraction");
  Require(Find(watching, "watch-position").size() == 1, "Missing progress caption");
  for(auto poster : Find(canvas, "poster"))
    Require(Find(poster, "progress").size() == 1 && Find(poster, "watch-position").empty(), "Neighbor progress");
  auto rank = [](Actor card)
  { return Label::DownCast(Find(card, "rank-number").at(0)).GetText(); };
  auto checkRanking = [&](NetflixTv::Tab tab)
  {
    const auto chart = reference.Chart(tab, true);
    for(size_t i = 0; i < chart.items.size(); ++i)
    {
      auto ranked = run(i ? "Right" : "Down", chart.items[i], 3, 6);
      Require(Find(ranked, "rank").size() == 1 && Find(ranked, "progress").empty(), "Top 10 rank or stale progress");
      Require(rank(ranked) == std::to_string(i + 1).c_str(), "Wrong number on ranked selection");
    }
    Require(rank(Find(canvas, "poster").at(0)) == "1", "Missing first rank after last");
    Require(rank(run("Right", chart.items.front(), 3, 6)) == "1" && rank(run("Left", chart.items.back(), 3, 6)) == "20", "Rank changed across wrap");
  };
  checkRanking(NetflixTv::SERIES);
  for(int id : {7, 10, 8, 0, 11, 3, 6, 9}) run(id == 7 ? "Down" : "Right", id, 3, 6);
  run("Right", lastSample, 3, 6);
  run("Return", lastSample, 0, 0);
  run("Escape", lastSample, 3, 6);
  checkRanking(NetflixTv::MOVIES);
  for(size_t r = 5; r < reference.shelves.size(); ++r)
    run("Down", reference.shelves[r].items.front(), 3, r + 1 == reference.shelves.size() ? 0 : 6);
  run("Down", reference.shelves.back().items.front(), 3, 0);
  checkWindow(static_cast<int>(reference.shelves.size()) - 1, 0);
  for(size_t r = reference.shelves.size() - 1; r > 0; --r)
    run("Up", reference.shelves[r - 1].items.front(), 3, 6);
  for(int i = 0; i < 12; ++i)
  {
    send(i % 2 ? "Down" : "Up");
    frame();
    Require(Find(canvas, "selection").size() <= 2, "Vertical exit backlog");
  }
  auto restored = run("", 1, 3, 6);
  Require(Width(restored) == 912 && X(restored) == 64, "Interrupted shelf transition");
  run("Up", 0, 0, 6);
  std::cout << "PASS: all home shelves and rapid vertical reversals\n";
#ifdef NETFLIX_TV_VIDEO
  if(NetflixTv::Setting("NETFLIX_TV_SAMPLE_VIDEO") == "1" && NetflixTv::Setting("NETFLIX_TV_AUTOPLAY") != "0")
  {
#ifdef NETFLIX_TV_AUDIO
    const auto opened = AudioProbe::opened.load();
#endif
    auto card = run("Down", 1, 3, 6);
    auto clip = ImageView::DownCast(Find(card, "preview").at(0));
    Test::EmitGlobalTimerSignal();
    Require(clip.GetResourceUrl().Empty(), "Started before delay");
    card = run("Right", 2, 3, 6);
    Require(!clip.GetParent(), "Old preview still attached");
    auto       now   = ImageView::DownCast(Find(card, "preview").at(0));
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(4);
    do
    {
      Test::EmitGlobalTimerSignal();
      frame();
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
      Require(std::chrono::steady_clock::now() < until, "Video upload timeout");
    } while(now.GetResourceUrl().Empty() || now.GetLoadingStatus() != Ui::Visual::ResourceStatus::READY);
    const auto url = now.GetResourceUrl();
    for(int i = 0; i < 14; ++i)
    {
      Test::EmitGlobalTimerSignal();
      frame();
      std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    Require(now.GetResourceUrl() == url, "Texture was not reused");
    Require(now.GetParent() == card && X(now) == 0.f && Width(now) == Width(card) &&
              now.GetCurrentProperty<Vector3>(Actor::Property::SIZE).y == 512.f &&
              Above(now, card.GetChildAt(0)),
            "Preview is not over the focused card");
#ifdef NETFLIX_TV_AUDIO
    Require(AudioProbe::opened == opened, "Card preview opened audio");
#endif
    window.FocusChangedSignal().Emit(window, false);
    Require(!now.GetParent(), "Video playing without window focus");
    window.FocusChangedSignal().Emit(window, true);
    auto pending = Find(card, "preview").at(0);
    window.VisibilityChangedSignal().Emit(window, false);
    Require(!pending.GetParent(), "Preview retained while hidden");
    window.VisibilityChangedSignal().Emit(window, true);
    pending = Find(card, "preview").at(0);
    run("Escape", 2, 3, 6);
    Require(!pending.GetParent() && Find(card, "preview").empty(), "Menu failed to stop video");
    std::cout << "PASS: delayed MP4 texture, cancellation, focus loss, hide and menu stop\n";
    if(catalog.items[2].clip.empty())
    {
      card               = run("Down", 2, 3, 6);
      auto       still   = ImageView::DownCast(card.GetChildAt(0));
      auto       movie   = ImageView::DownCast(Find(card, "preview").at(0));
      const auto timeout = std::chrono::steady_clock::now() + std::chrono::seconds(10);
      bool       played  = false;
      while(movie.GetParent())
      {
        Test::EmitGlobalTimerSignal();
        frame();
        played |= !movie.GetResourceUrl().Empty() && movie.GetLoadingStatus() == Ui::Visual::ResourceStatus::READY;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        Require(std::chrono::steady_clock::now() < timeout, "MP4 failed to finish");
      }
      Require(played && card.GetChildAt(0) == still && Ready(card) && Find(card, "preview").empty(), "Still not restored after MP4");
      std::cout << "PASS: restored the original still after MP4 playback\n";
    }
  }
#endif
  std::cout << "PASS: hero, poster/still swap, clip animation, rapid reversals, details, menu and shelves\n";
  controller.Unmount();
  Require(!canvas.GetParent(), "View still attached after shutdown");
  NetflixTv::BrowseView demo(true);
  demo.Mount(window);
  canvas = Find(window.GetRootLayer(), "browse").at(0);
  Test::EmitGlobalTimerSignal();
  Require(demo.Moving(), "Tour did not advance to the first shelf");
  send("Home");
  Test::EmitGlobalTimerSignal();
  Test::EmitGlobalTimerSignal();
  Require(Find(canvas, "poster").empty() && Find(canvas, "peek").size() == 6, "Tour ignored user input");
  demo.Unmount();
  Require(Find(window.GetRootLayer(), "browse").empty(), "Tour view still attached");
  std::cout << "PASS: automatic tour, manual takeover and scene teardown\n";
}
} //namespace

int main()
{
  try
  {
    TestCounters();
    if(!NetflixTv::Enabled("NETFLIX_TV_IMAGE_AUDIT") &&
       (NetflixTv::Enabled("NETFLIX_TV_EMPTY") || NetflixTv::Enabled("NETFLIX_TV_MEMORY_LOG") ||
        NetflixTv::Enabled("NETFLIX_TV_NO_IMAGE") || NetflixTv::Enabled("NETFLIX_TV_NO_VIDEO")))
      ExerciseMemory();
    else
      Exercise();
    return 0;
  }
  catch(const std::exception& e)
  {
    std::cerr << "netflix-tv-mock: " << e.what() << '\n';
    return 1;
  }
}
