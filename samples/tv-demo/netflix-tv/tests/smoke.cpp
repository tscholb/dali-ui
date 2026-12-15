// SPDX-License-Identifier: Apache-2.0
#include <dali-ui/ui-test-application.h>
#include <ui-async-task-manager.h>
#include <chrono>
#include <initializer_list>
#include <iostream>
#include <set>
#include <stdexcept>
#include <thread>
#include "browse-view.h"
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

void Exercise()
{
  const NetflixTv::Catalog catalog;
  UiTestApplication        harness(1920, 1080);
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

  auto hero = run("", 0, 0, 6);
  Require(Width(hero) == 1792.f && X(hero) == 64.f, "Hero geometry");
  if(NetflixTv::Setting("NETFLIX_TV_IMAGE_AUDIT") == "1")
  {
    std::set<std::string> paths, seen, previous;
    for(const auto& item : catalog.items)
    {
      paths.insert(item.wide);
      paths.insert(item.poster);
      if(!item.logo.empty()) paths.insert(item.logo);
    }
    std::cout << "ART,action,column,unique_active,added_since_previous,unique_seen,file_bytes_active" << std::endl;
    auto measure = [&](const char* action, int column)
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
                << seen.size() << ',' << bytes << std::endl;
      previous = std::move(active);
    };
    measure("home", -1);
    const auto row = NetflixTv::BrowseModel(catalog).shelves.front().items;
    for(size_t i = 0; i < row.size(); ++i)
    {
      run(i ? "Right" : "Down", row[i], 3, 5);
      measure(i ? "right" : "down", static_cast<int>(i));
    }
    run("Return", row.back(), 0, 0);
    measure("detail", static_cast<int>(row.size()) - 1);
    run("Escape", row.back(), 3, 5);
    measure("back", static_cast<int>(row.size()) - 1);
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
  run("Down", 1, 3, 3);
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
  auto still = Find(canvas, "result").at(0).GetChildAt(0);
  send("Right");
  settle("keyboard navigation");
  Require(Find(canvas, "result").at(0).GetChildAt(0) == still, "Keyboard navigation reloaded a poster");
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
  auto first = run("", 1, 3, 5);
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
  auto active = run("", 2, 3, 5);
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
  run("", 1, 3, 5);
  Require(image.GetCurrentProperty<Vector3>(Actor::Property::SCALE) == Vector3::ONE, "Poster scale did not settle");
  send("Right");
  for(int i = 0; i < 4; ++i) frame();
  auto original = Find(canvas, "selection").at(0);
  send("Right");
  frame();
  Require(original.GetParent() && Width(original) == 912.f, "Interrupted movement displaced front card");
  active      = run("Left", 2, 3, 5);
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
    std::cout << "PASS: full trailer, pause, resume, focus loss, back to detail and My List\n";
  }
  else
#endif
    Require(Find(panel(), "play").empty() && Find(detail, "detail-video").empty(), "Unexpected playback without a playable trailer");
  run("Return", 2, 0, 0);
  Require(run("Escape", 2, 3, 5) == detail, "Selection changed on back");
  auto previousImage = detail.GetChildAt(0);
  send("Right");
  for(int i = 0; i < 5; ++i) frame();
  Require(X(detail) == 64.f && detail.GetParent(), "Selection slid away early");
  auto reversed = run("Left", 2, 3, 5);
  Require(reversed == detail && reversed.GetChildAt(0) == previousImage &&
            X(reversed) == 64.f && reversed.GetCurrentProperty<float>(Actor::Property::OPACITY) == 1.f,
          "Reversing recreated or lost the previous still");
  for(int i = 0; i < 16; ++i)
  {
    send(i % 2 ? "Left" : "Right");
    frame();
    Require(Find(canvas, "selection").size() <= 2, "Outgoing card backlog");
  }
  active = run("", 2, 3, 5);
  Require(Width(active) == 912 && X(active) == 64, "Interrupted motion");
  run("Escape", 2, 3, 5);
  run("Right", 2, 3, 5);
  run("Down", 2, 3, 6);
  run("Down", 7, 3, 0);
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
  first                  = run("Down", 1, 3, 5);
  ring                   = Find(canvas, "focus-ring").at(0);
  next                   = Find(canvas, "poster").at(0);
  send("Left");
  for(int i = 0; i < 4; ++i) frame();
  Require(controller.Moving() && X(next) > 994.f && X(next) < 994.f + width + 18.f &&
            X(first) == 64.f && Above(first, next) && X(ring) == 64.f,
          "First to last did not slide right");
  Require(run("Right", 1, 3, 5) == first, "Reversing across first lost foreground");
  checkPosters({2, 3, 5});
  auto last = run("Left", lastSample, 3, 5);
  checkPosters({1, 2, 3});
  next = Find(canvas, "poster").at(0);
  send("Right");
  for(int i = 0; i < 4; ++i) frame();
  Require(controller.Moving() && X(next) < 994.f && X(next) > 976.f - width &&
            X(last) == 64.f && Above(last, next) && X(ring) == 64.f,
          "Last to first did not slide left");
  Require(run("Left", lastSample, 3, 5) == last, "Reversing across last lost foreground");
  Require(Find(canvas, "focus-ring").at(0) == ring, "Recreated focus at wrap");
  run("Return", lastSample, 0, 0);
  Require(Find(canvas, "focus-ring").empty(), "Shelf focus visible over detail");
  Require(run("Escape", lastSample, 3, 5) == last, "Lost wrapped selection on return");
  checkPosters({1, 2, 3});
  run("Right", 1, 3, 5);
  for(int id : {2, 3, 5, 0, 4, 6, 7}) run("Right", id, 3, 5);
  run("Right", firstSample, 3, 5);
  auto sweep = [&](const char* key, int count)
  {
    for(int i = 0; i < count; ++i)
    {
      send(key);
      frame();
      Require(Find(canvas, "selection").size() == 1 && Find(canvas, "poster").size() <= 4 &&
                Find(canvas, "peek").size() == 5,
              "Long scroll retained offscreen cards");
    }
  };
  sweep("Right", lastSample - firstSample);
  run("", lastSample, 3, 5);
  checkPosters({1, 2, 3});
  sweep("Right", 3);
  run("", 3, 3, 5);
  sweep("Left", 3);
  run("", lastSample, 3, 5);
  sweep("Left", lastSample - firstSample);
  run("", firstSample, 3, 5);
  run("Left", 7, 3, 5);
  for(int id : {6, 4, 0, 5, 3, 2, 1}) run("Left", id, 3, 5);
  // Reverse beyond the start of an in-flight move.
  send("Right");
  frame();
  sweep("Left", 3);
  run("", lastSample - 1, 3, 5);
  checkPosters({lastSample, 1, 2});
  sweep("Right", 2);
  run("", 1, 3, 5);
  std::cout << "PASS: 200 cards both ways, fixed focus, bounded views, wrap, repeats, reversals and detail return\n";
  send("Down");
  frame();
  run("Left", 10, 3, 6);
  auto watching = run("Right", 0, 3, 6);
  Require(Width(Find(watching, "progress").at(0)) > 465 && Width(Find(watching, "progress").at(0)) < 471, "Continue watching fraction");
  for(auto poster : Find(canvas, "poster")) Require(Find(poster, "progress").size() == 1, "Neighbor progress");
  for(int id : NetflixTv::BrowseModel::topTen)
  {
    auto ranked = run(id == NetflixTv::BrowseModel::topTen.front() ? "Down" : "Right", id, 3, 6);
    Require(Find(ranked, "rank").size() == 1 && Find(ranked, "progress").empty(), "Top 10 rank or stale progress");
  }
  auto rank = [](Actor card)
  { return Label::DownCast(Find(card, "rank-number").at(0)).GetText(); };
  Require(rank(Find(canvas, "poster").at(0)) == "1", "Missing first rank after tenth");
  Require(rank(run("Right", 7, 3, 6)) == "1" && rank(run("Left", 1, 3, 6)) == "10", "Rank changed across wrap");
  for(int id : {7, 10, 8, 0, 11, 3, 6, 9}) run(id == 7 ? "Down" : "Right", id, 3, 6);
  run("Right", lastSample, 3, 6);
  run("Return", lastSample, 0, 0);
  run("Escape", lastSample, 3, 6);
  run("Down", 10, 3, 6);
  run("Down", 6, 3, 0);
  run("Up", 10, 3, 6);
  run("Up", 7, 3, 6);
  run("Up", 7, 3, 6);
  run("Up", 0, 3, 6);
  run("Up", 1, 3, 5);
  for(int i = 0; i < 12; ++i)
  {
    send(i % 2 ? "Down" : "Up");
    frame();
    Require(Find(canvas, "selection").size() <= 2, "Vertical exit backlog");
  }
  auto restored = run("", 1, 3, 5);
  Require(Width(restored) == 912 && X(restored) == 64, "Interrupted shelf transition");
  run("Up", 0, 0, 6);
  std::cout << "PASS: all home shelves and rapid vertical reversals\n";
#ifdef NETFLIX_TV_VIDEO
  if(NetflixTv::Setting("NETFLIX_TV_SAMPLE_VIDEO") == "1" && NetflixTv::Setting("NETFLIX_TV_AUTOPLAY") != "0")
  {
#ifdef NETFLIX_TV_AUDIO
    const auto opened = AudioProbe::opened.load();
#endif
    auto card = run("Down", 1, 3, 5);
    auto clip = ImageView::DownCast(Find(card, "preview").at(0));
    Test::EmitGlobalTimerSignal();
    Require(clip.GetResourceUrl().Empty(), "Started before delay");
    card = run("Right", 2, 3, 5);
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
    run("Escape", 2, 3, 5);
    Require(!pending.GetParent() && Find(card, "preview").empty(), "Menu failed to stop video");
    std::cout << "PASS: delayed MP4 texture, cancellation, focus loss, hide and menu stop\n";
    if(catalog.items[2].clip.empty())
    {
      card               = run("Down", 2, 3, 5);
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
    Exercise();
    return 0;
  }
  catch(const std::exception& e)
  {
    std::cerr << "netflix-tv-mock: " << e.what() << '\n';
    return 1;
  }
}
