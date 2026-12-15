// SPDX-License-Identifier: Apache-2.0
#include <chrono>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <stdexcept>
#include <thread>
#include "browse-view.h"

namespace NetflixTv
{
void Check(bool ok, const std::string& what)
{
  if(!ok) throw std::runtime_error(what);
}

#if defined(NETFLIX_TV_VIDEO) && !defined(NETFLIX_TV_TIZEN)
void TestClip()
{
  ClipDecoder decoder;
  auto        next = [&](int time)
  {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(4);
    while(std::chrono::steady_clock::now() < until)
    {
      auto f = decoder.Take(time);
      if(f.pixels) return f;
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    throw std::runtime_error("MP4 frame timeout");
  };
  decoder.Start(TV_SAMPLE_CLIP);
  auto first = next(0);
  Check(first.width && first.height && first.width <= 960 && first.height <= 540, "preview dimensions");
  int        last = first.ms, frames = 1;
  bool       changed = false;
  const auto until   = std::chrono::steady_clock::now() + std::chrono::seconds(10);
  while(!decoder.Finished())
  {
    Check(std::chrono::steady_clock::now() < until, "MP4 did not finish");
    auto frame = decoder.Take(8000);
    if(!frame.pixels)
    {
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
      continue;
    }
    Check(frame.ms > last && frame.ms < 8000 && frame.width == first.width && frame.height == first.height, "video timing");
    changed |= std::memcmp(frame.pixels.get(), first.pixels.get(), 4 * frame.width * frame.height) != 0;
    last = frame.ms;
    ++frames;
  }
  Check(changed && last >= 4000, "truncated or static MP4");
  decoder.Start(TV_SAMPLE_CLIP);
  Check(next(0).ms == 0, "preview first frame");
  decoder.Cancel();
  Check(!decoder.Take(8000).pixels && decoder.Finished(), "preview cancelled");
  decoder.Start(TV_SAMPLE_CLIP);
  Check(next(0).ms == 0, "preview restarted");
  decoder.Start(TV_SAMPLE_CLIP, ClipDecoder::Mode::TRAILER, 2000);
  auto resumed = next(2200);
  Check(resumed.ms >= 2000 && resumed.ms < 2100 && resumed.durationMs >= 4000, "trailer resume timestamp");
  decoder.Start(TV_SAMPLE_CLIP, ClipDecoder::Mode::TRAILER);
  Check(next(0).ms == 0, "trailer restart");
  // One already-converted frame may be waiting when playback falls behind.
  decoder.Take(2000, 1900);
  auto after = next(2100);
  Check(after.ms >= 1900 && after.ms <= 2100, "trailer did not catch up after a stall");
  std::cout << "PASS: decoded " << frames << " MP4 frames at " << first.width << 'x' << first.height
            << " through " << last << " ms, cancel, resume, restart and stall recovery\n";

  const Catalog         catalog;
  std::set<std::string> previews, trailers;
  for(const auto& item : catalog.items)
  {
    if(!item.clip.empty() && previews.insert(item.clip).second)
    {
      decoder.Start(item.clip);
      Check(next(0).ms == 0, "preview start: " + item.name);
    }
    if(!item.trailer.empty() && trailers.insert(item.trailer).second)
    {
      decoder.Start(item.trailer, ClipDecoder::Mode::TRAILER);
      const auto duration = next(0).durationMs;
      if(duration > 1000)
      {
        const int halfway = static_cast<int>(duration / 2);
        decoder.Start(item.trailer, ClipDecoder::Mode::TRAILER, halfway);
        auto sample = next(halfway + 500);
        Check(sample.ms >= halfway && sample.ms < duration, "resume: " + item.name);
      }
    }
  }
  std::cout << "PASS: " << previews.size() << " previews, " << trailers.size() << " trailers, seek to midpoint where available\n";
}
#endif

void CheckSearch(const Catalog& catalog)
{
  BrowseModel m(catalog);
  m.Key("Escape");
  m.Key("Left");
  m.Key("Return");
  Check(m.tab == SEARCH && m.search.results.size() == catalog.items.size() && m.Selected() < 0, "search landing");
  for(const auto* k : {"Tab", "Down", "Down", "Right", "Right", "Right"}) m.Key(k);
  Check(m.Selected() == 11, "scroll to last original title");
  m.Key("Return", true);
  Check(m.focus == BrowseModel::DETAIL && m.action == BrowseModel::PLAY, "search result opens trailer detail");
  m.Key("Escape");
  Check(m.focus == BrowseModel::CONTENT && m.Selected() == 11, "retain search position");
  for(size_t i = 12; i < catalog.items.size(); i += SearchPanel::columns) m.Key("Down");
  Check(m.Selected() == static_cast<int>(catalog.items.size()) - 1, "scroll to last sample title");
  m.Key("Escape");
  m.Key("q");
  m.Key("q");
  m.Key("Tab");
  Check(m.search.keys.query() == "qq" && m.search.results.empty() && m.Selected() < 0, "empty query result");
  m.Key("Delete");
  for(int i = 0; i < 6; ++i) m.Key("Down");
  m.Key("Return");
  Check(m.search.filter == 1 && m.Selected() == 0, "genre filter");
  m.Key("Delete");
  Check(m.search.filter == 0 && m.search.keys.result < 0, "clear filters");
  m.Key("Escape");
  Check(m.focus == BrowseModel::MENU, "search back");

  TvDemo::SearchKeyboard keyboard;
  for(int pos : {7, 18, 8, 23, 7}) // ㅇ ㅗ ㅈ ㅣ ㅇ
  {
    keyboard.pos = pos;
    keyboard.activate();
  }
  Check(keyboard.query() == "오징" && keyboard.matches("오징어 게임"), "Hangul jamo composition");
  keyboard.type("BackSpace");
  Check(keyboard.query() == "오지", "Hangul undo");
  keyboard.input = U"ㅇㅈㅇ";
  Check(keyboard.matches("오징어 게임") && !keyboard.matches("다른 작품"), "initials");
  keyboard.input = U"sf";
  Check(keyboard.matches("SF 모험"), "Latin case");
  std::cout << "PASS: search keyboard, Hangul initials, genres, empty results, grid and detail return\n";
}

void CheckProfiles(const Catalog& catalog)
{
  BrowseModel m(catalog);
  const auto  original = m.User().saved;
  for(const auto* key : {"Escape", "Left", "Left", "Return", "Right", "Escape"}) m.Key(key);
  Check(m.focus == BrowseModel::MENU && m.profile == 0 && m.cursor == BrowseModel::profileButton, "cancel profile picker");
  for(const auto* key : {"Return", "Right", "Right", "Return"}) m.Key(key);
  Check(m.profile == 2 && m.User().saved.empty() && m.row == -1, "guest home");
  for(const auto* key : {"Return", "Return", "Down", "Return", "Down", "Return", "Escape"}) m.Key(key);
  Check(m.Saved() && m.In(m.User().liked) && m.In(m.User().reminders), "independent detail actions");
  m.Key("Return", true);
  m.Key("Return", true);
  m.RecordPlayback(35, 1234);
  m.Key("Escape");
  Check(m.ResumeMs() == 1234 && m.profiles[0].resumeMs[0] == 0, "per-profile resume position");
  m.Key("Down", true);
  Check(m.action == BrowseModel::RESTART, "explicit restart");
  m.Key("Return", true);
  Check(m.focus == BrowseModel::PLAYER, "restart enters player");
  m.Key("Escape");
  Check(m.action == BrowseModel::PLAY, "return to resume");
  m.Key("Escape");
  Check(m.shelves.at(1).kind == ShelfKind::WATCHING && m.User().percent[0] == 35, "partial trailer");
  m.OpenTab(MY_LIST);
  Check(m.shelves.size() == 5 && m.shelves.back().kind == ShelfKind::TRAILERS, "my Netflix shelves");
  m.Key("Down");
  m.Key("Return", true);
  m.Key("Return", true);
  m.RecordPlayback(100);
  Check(m.ResumeMs() == 0, "completed trailer clears resume");
  m.Key("Escape");
  m.Key("Escape");
  Check(m.Selected() == 0 && m.shelves.size() == 4 && m.User().trailers.size() == 1, "completed title leaves Continue Watching");
  for(const auto* key : {"Home", "Escape", "Left", "Left", "Return", "Left", "Left", "Return"}) m.Key(key);
  Check(m.profile == 0 && m.User().saved == original && m.User().percent[0] == 54 && m.User().trailers.empty(), "profile isolation");
  std::cout << "PASS: profiles, likes, reminders, progress, trailer history and completion\n";
}

void CheckLongShelves(const Catalog& catalog)
{
  BrowseModel           m(catalog);
  std::set<std::string> names;
  std::set<std::string> artwork;
  for(size_t i = std::size(titles); i < catalog.items.size(); ++i)
  {
    const auto& item = catalog.items[i];
    Check(!item.name.empty() && names.insert(item.name).second, "duplicate sample title");
    for(const auto* path : {&item.poster, &item.wide, &item.logo})
    {
      if(path->empty() && !catalog.scaledSamples && path == &item.logo) continue;
      Check(std::ifstream(*path).good(), "sample artwork: " + *path);
      artwork.insert(*path);
    }
  }
  if(catalog.scaledSamples) Check(artwork.size() == 3 * names.size(), "shared sample artwork");
  std::cout << "Sample artwork: " << artwork.size() << " unique paths, "
            << (catalog.scaledSamples ? "per-title WebP" : "shared JPEG") << '\n';
  Check(names.size() == 192 && m.shelves.front().items.size() == 200, "long recommendation shelf");
  Check(m.shelves.at(1).items.size() == 5 && m.shelves.at(2).items.size() == 10, "history and ranking size");
  for(int section : {HOME, SERIES, MOVIES})
  {
    for(const auto& shelf : m.ShelvesFor(section))
    {
      std::set<int> unique;
      for(int id : shelf.items)
      {
        Check(unique.insert(id).second, "duplicate shelf entry");
        if(section != HOME && id >= static_cast<int>(std::size(titles)))
          Check(catalog.items.at(id).movie == (section == MOVIES), "wrong tab for sample");
      }
    }
  }
  // Both standard rows contain this title. A detail round trip must preserve
  // the original row as well as the title, even after the history changes.
  for(int i = 0; i < 4; ++i) m.Key("Down");
  for(int i = 0; i < 8; ++i) m.Key("Right");
  const auto id = m.Selected();
  Check(id == static_cast<int>(catalog.items.size()) - 1, "last sample ID");
  m.Key("Return");
  m.Key("Return");
  m.RecordPlayback(40, 1234);
  m.Key("Escape");
  Check(m.row == 3 && m.column == 8 && m.Selected() == id && m.Saved(), "lost selection on lower shelf");
  Check(m.ResumeMs() == 1234 && m.profiles[1].resumeMs.at(id) == 0, "sample profile isolation");
  Check(m.shelves.at(1).items.back() == id && m.User().trailers.front() == id, "sample history");
  std::cout << "PASS: 200 distinct recommendations, genre tabs, sample artwork, detail return and profile state\n";
}

void Exercise()
{
  for(const auto& title : titles)
    Check(std::ifstream(std::string(RESOURCES_DIR) + "media/" + title.image).good(), title.image);
  Check(std::ifstream(std::string(RESOURCES_DIR) + "ui/nav-search.png").good(), "search");
  Check(std::ifstream(std::string(RESOURCES_DIR) + "ui/nav-smile.png").good(), "profile");
  Catalog catalog;
  std::cout << "Catalog: " << (catalog.local ? "local" : "synthetic") << ", " << catalog.items.size() << " titles\n";
  CheckSearch(catalog);
  CheckProfiles(catalog);
  CheckLongShelves(catalog);
  BrowseModel m(catalog);
  Check(m.row == -1, "home hero");
  m.Key("Down");
  m.Key("Right");
  auto selected = m.Selected();
  m.Key("Return", true);
  Check(m.focus == BrowseModel::DETAIL && m.action == BrowseModel::PLAY && !m.Saved(), "default play button");
  m.Key("Return", true);
  m.Key("Right", true);
  Check(m.focus == BrowseModel::PLAYER && m.Selected() == selected && !m.Saved(), "play without saving or moving");
  m.Key("Escape");
  Check(m.focus == BrowseModel::DETAIL && m.action == BrowseModel::PLAY, "return from player");
  m.Key("Down", true);
  Check(m.action == BrowseModel::SAVE, "focus My List");
  m.Key("Up", true);
  Check(m.action == BrowseModel::PLAY, "focus Play");
  m.Key("Down", true);
  m.Key("Return");
  m.Key("Escape");
  Check(m.focus == BrowseModel::CONTENT && m.Selected() == selected && m.Saved(), "saved title");
  m.Key("Escape");
  Check(m.focus == BrowseModel::MENU, "back to menu");
  m.Key("Down");
  Check(m.Selected() == selected && m.column == 1, "resume row");
  m.Key("Escape");
  m.Key("Left");
  for(int i = 0; i < static_cast<int>(tabs.size()); ++i)
  {
    m.Key("Return");
    Check(m.tab == i && m.focus == BrowseModel::CONTENT, "open tab");
    if(m.row < 0) m.Key("Down");
    for(const auto& shelf : m.shelves)
    {
      for(auto id : shelf.items)
      {
        Check(m.Selected() == id && id >= 0 && id < static_cast<int>(catalog.items.size()), "shelf item");
        m.Key("Right");
      }
      Check(m.column == 0 && m.Selected() == shelf.items.front(), "last to first");
      for(auto it = shelf.items.rbegin(); it != shelf.items.rend(); ++it)
      {
        m.Key("Left");
        Check(m.Selected() == *it, "reverse shelf order");
      }
      m.Key("Left");
      Check(m.column == static_cast<int>(shelf.items.size()) - 1 && m.Selected() == shelf.items.back(), "first to last");
      m.Key("Right");
      Check(m.column == 0 && m.Selected() == shelf.items.front(), "reverse across wrap");
      m.Key("Down");
    }
    m.Key("Escape");
    m.Key("Right");
  }
  m.OpenTab(MY_LIST);
  for(auto remaining = m.User().saved.size(); remaining > 0; --remaining)
  {
    auto id = m.Selected();
    if(remaining == 1)
    {
      m.Key("Left");
      m.Key("Right");
      Check(m.column == 0 && m.Selected() == id, "one-item shelf");
    }
    m.Key("Return");
    m.Key("Return");
    Check(m.User().saved.size() == remaining - 1 && !m.Saved() && m.Selected() == id, "remove title");
    m.Key("Escape");
  }
  Check(m.shelves.at(0).kind == ShelfKind::WATCHING && m.Selected() == 0, "empty list fallback");
  m.Key("Escape");
  Check(!m.Key("Escape"), "exit from menu");
  std::cout << "PASS: home, five tabs, circular shelves in both directions, details, saved titles and back\n";
}
} // namespace NetflixTv

int DALI_EXPORT_API main(int argc, char** argv)
{
  try
  {
    if(argc > 1 && std::string(argv[1]) == "--test")
    {
      NetflixTv::Exercise();
#ifdef NETFLIX_TV_TIZEN
      const NetflixTv::Catalog catalog;
      if(catalog.local)
      {
        for(size_t i = 0; i < std::size(NetflixTv::titles); ++i)
        {
          const auto& item = catalog.items[i];
          NetflixTv::Check(!item.clip.empty() && !item.trailer.empty(), "Missing videos for " + item.name);
        }
        std::cout << "PASS: TV catalog and video paths\n";
      }
#elif defined(NETFLIX_TV_VIDEO)
      NetflixTv::TestClip();
#else
      std::cout << "Video support disabled, stills only\n";
#endif
      return 0;
    }
    const bool tour = argc > 1 && std::string(argv[1]) == "--tour";
    if(tour)
    {
      std::move(argv + 2, argv + argc + 1, argv + 1);
      --argc;
    }
    auto app = Dali::Application::New(&argc, &argv);
    Dali::Ui::UiConfig::New().Apply();
    NetflixTv::BrowseView view(tour);
    app.InitSignal().Connect(&view, &NetflixTv::BrowseView::Init);
    app.MainLoop();
    return 0;
  }
  catch(const std::exception& error)
  {
    std::cerr << "netflix-tv: " << error.what() << '\n';
    return 1;
  }
}
