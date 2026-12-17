// SPDX-License-Identifier: Apache-2.0
#include <chrono>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <stdexcept>
#include <thread>
#include <dali/public-api/adaptor-framework/image-loading.h>
#include "memory-log.h"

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
  for(const auto* key : {"Return", "Down", "Return", "Down", "Return", "Down", "Return", "Escape"}) m.Key(key);
  Check(m.Saved() && m.CurrentRating() == Rating::LIKE && m.In(m.User().reminders), "independent detail actions");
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

void CheckRatings(const Catalog& catalog)
{
  BrowseModel m(catalog);
  const auto openRating = [&]
  {
    for(const auto* key : {"Return", "Down", "Down"}) m.Key(key);
    Check(m.action == BrowseModel::LIKE, "missing rating choices");
  };
  m.profile = 2;
  m.OpenTab(HOME);
  openRating();
  Check(m.ratingCursor == Rating::LIKE && m.CurrentRating() == Rating::NONE, "unrated title");
  for(const auto* key : {"Right", "Right", "Escape"}) m.Key(key);
  Check(m.CurrentRating() == Rating::NONE, "moving focus committed a rating");
  openRating();
  for(const auto* key : {"Return", "Right", "Right", "Return", "Escape"}) m.Key(key);
  Check(m.CurrentRating() == Rating::LOVE && m.User().ratings.size() == 1, "replace like with love");
  m.OpenTab(MY_LIST);
  Check(m.shelves[0].kind == ShelfKind::LIKED && m.Selected() == 0, "love missing in My Netflix");
  openRating();
  Check(m.ratingCursor == Rating::LOVE, "stored rating not focused");
  for(const auto* key : {"Left", "Left", "Left", "Return", "Escape"}) m.Key(key);
  Check(m.shelves[0].kind != ShelfKind::LIKED, "negative rating still in liked shelf");
  m.OpenTab(HOME);
  openRating();
  Check(m.CurrentRating() == Rating::DISLIKE && m.ratingCursor == Rating::DISLIKE, "negative rating not retained");
  m.Key("Return");
  Check(m.CurrentRating() == Rating::NONE && m.User().ratings.empty(), "same rating should clear");
  m.Key("Escape");
  m.profile = 0;
  m.OpenTab(HOME);
  Check(m.CurrentRating() == Rating::LIKE, "guest rating leaked into main profile");
  std::cout << "PASS: three ratings, focus, replacement, undo and per-profile liked shelf\n";
}

void CheckWatching(const Catalog& catalog)
{
  BrowseModel m(catalog);
  const auto lastAction = [&]
  {
    m.Key("Return", true);
    for(int i = 0; i < 7; ++i) m.Key("Down", true);
  };
  lastAction();
  Check(m.action == BrowseModel::REMIND, "remove outside Continue Watching");
  m.Key("Escape");
  m.Key("Down");
  m.Key("Down");
  m.RecordPlayback(45, 3210);
  lastAction();
  Check(m.FromWatching() && m.action == BrowseModel::REMOVE_WATCHING, "missing removal action");
  m.Key("Return", true);
  Check(m.User().hiddenFromWatching[0] && m.Selected() == 0 && m.ResumeMs() == 3210, "removal must only hide the row entry");
  m.Key("Return", true);
  m.Key("Escape");
  Check(m.Selected() == 0 && !m.User().hiddenFromWatching[0], "undo removal did not restore original position");
  lastAction();
  m.Key("Return", true);
  m.Key("Escape");
  Check(m.Selected() == 2 && m.column == 0, "focus after removal");
  m.OpenTab(MY_LIST);
  m.Key("Down");
  const auto left = m.shelves[m.row].items.size();
  Check(m.FromWatching() && left == 21 && m.Selected() == 2, "removal missing from My Netflix");
  Check(m.User().trailers.front() == 0 && !m.profiles[1].hiddenFromWatching[0], "history or another profile changed");
  for(int remaining = static_cast<int>(left); remaining > 0; --remaining)
  {
    Check(m.FromWatching() && static_cast<int>(m.shelves[m.row].items.size()) == remaining, "unexpected watching count");
    m.Key("Left");
    lastAction();
    m.Key("Return", true);
    m.Key("Escape");
  }
  Check(m.shelves[m.row].kind == ShelfKind::LIKED && m.column == 0, "last hidden item did not move to next shelf");
  m.Key("Home");
  Check(m.shelves.at(1).kind == ShelfKind::RANKING && m.ResumeMs() == 3210, "empty watching shelf or lost resume time");
  m.RecordPlayback(60, 4321);
  m.Key("Home");
  Check(m.shelves.at(1).items == std::vector<int>{0} && m.ResumeMs() == 4321, "new playback should reinsert a hidden title");
  std::cout << "PASS: Continue Watching removal, undo, profile isolation, empty shelf and playback return\n";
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
            << (catalog.astc ? "per-title ASTC" : catalog.scaledSamples ? "per-title WebP" : "shared JPEG") << '\n';
  Check(names.size() == 192, "sample catalog");
  for(int profile = 0; profile < static_cast<int>(m.profiles.size()); ++profile)
  {
    m.profile = profile;
    const auto home = m.ShelvesFor(HOME);
    Check(home.size() >= 26, "too few Home shelves");
    std::set<int> ids;
    std::set<std::string> labels;
    for(const auto& shelf : home)
    {
      Check(labels.insert(shelf.name).second, "duplicate Home heading");
      Check(shelf.items.size() >= 20 && shelf.items.size() <= 30, "wrong Home shelf size");
      ids.insert(shelf.items.begin(), shelf.items.end());
    }
    Check(ids.size() == catalog.items.size(), "incomplete Home catalog");
  }
  m.profile = 0;
  Check(m.shelves.at(1).items.size() == 22 && m.shelves.at(2).items.size() == 20, "history and ranking size");
  for(auto section : {SERIES, MOVIES})
  {
    const auto page = m.ShelvesFor(section);
    const auto& chart = page.at(1);
    Check(chart.kind == ShelfKind::RANKING && chart.items.size() == 10, "missing category Top 10");
    for(auto id : chart.items)
      Check(catalog.items.at(id).movie == (section == MOVIES), "mixed chart types");
    Check(std::count_if(m.shelves.begin(), m.shelves.end(), [&](const Shelf& shelf)
    {
      return shelf.kind == ShelfKind::RANKING && shelf.items.size() == 20 &&
             std::equal(chart.items.begin(), chart.items.end(), shelf.items.begin());
    }) == 1, "home and category chart mismatch");
  }
  std::cout << "PASS: Home Top 20 and category Top 10 charts\n";
  for(int section : {HOME, SERIES, MOVIES})
  {
    const auto page = m.ShelvesFor(section);
    Check(page.back().items.size() == (section == HOME ? 24u : 16u) && std::string_view(page.back().name) == "넷플릭스의 새로운 콘텐츠", "new releases missing");
    for(const auto& shelf : page)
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
  // Both recommendation rows contain this title. A detail round trip must preserve
  // the original row as well as the title, even after the history changes.
  for(int i = 0; i < 4; ++i) m.Key("Down");
  for(int i = 0; i < 8; ++i) m.Key("Right");
  const auto id = m.Selected();
  Check(id == static_cast<int>(catalog.items.size()) - 1, "last sample ID");
  m.Key("Return");
  if(m.action == BrowseModel::EPISODES) m.Key("Down");
  m.Key("Return");
  m.RecordPlayback(40, 1234);
  m.Key("Escape");
  Check(m.row == 3 && m.column == 8 && m.Selected() == id && m.Saved(), "lost selection on lower shelf");
  Check(m.ResumeMs() == 1234 && m.profiles[1].resumeMs.at(id) == 0, "sample profile isolation");
  Check(m.shelves.at(1).items.back() == id && m.User().trailers.front() == id, "sample history");
  std::cout << "PASS: 26+ Home shelves of 20-30 titles, genre tabs, sample artwork, detail return and profile state\n";
}

void CheckEpisodes(const Catalog& catalog)
{
  BrowseModel m(catalog);
  int series = 0;
  for(int id = 0; id < static_cast<int>(catalog.items.size()); ++id)
  {
    const auto& item = catalog.items[id];
    m.OpenTab(item.movie ? MOVIES : SERIES);
    const auto& row = m.shelves.front().items;
    const auto position = std::find(row.begin(), row.end(), id);
    Check(position != row.end(), "missing title in genre tab: " + item.name);
    m.column = static_cast<int>(position - row.begin());
    m.Key("Return", true);
    m.Key("Down", true);
    if(item.episodes.empty())
    {
      Check(m.action == BrowseModel::SAVE, "movie should skip episodes");
      continue;
    }
    ++series;
    Check(!item.movie && m.action == BrowseModel::EPISODES, "series episode button");
    Check(item.info.find("시즌 " + std::to_string(item.episodes.size()) + "개") != std::string::npos, "season label for " + item.name);
    m.Key("Return", true);
    Check(m.focus == BrowseModel::EPISODE_LIST && !m.episodeColumn, "season focus");
    for(size_t i = 0; i < item.episodes.size(); ++i)
    {
      Check(m.pendingEpisode.season == static_cast<int>(i), "season index");
      m.Key("Right");
      for(int j = 0; j <= item.episodes[i]; ++j) m.Key("Down");
      Check(m.pendingEpisode.number == item.episodes[i] - 1, "episode bound");
      if(i + 1 < item.episodes.size())
      {
        m.Key("Left");
        m.Key("Down");
        Check(m.pendingEpisode.number == 0, "season change resets episode");
      }
    }
    m.Key("Return");
    Check(m.focus == BrowseModel::DETAIL && m.currentEpisode.number == item.episodes.back() - 1, "choose episode");
    for(const auto* key : {"Return", "Right", "Up", "Escape"}) m.Key(key);
    Check(m.focus == BrowseModel::DETAIL && m.currentEpisode.number == item.episodes.back() - 1, "cancel episode change");
    m.Key("Escape");
    Check(m.focus == BrowseModel::CONTENT && m.Selected() == id && !m.ResumeMs(), "return without playback");
  }
  std::cout << "PASS: season selection, episode bounds, cancel and return for " << series << " series\n";
}

void CheckAstc(const Catalog& catalog)
{
  std::set<std::string> paths;
  size_t                bytes = 0;
  auto verify = [&](const std::string& path, unsigned block)
  {
    Check(paths.insert(path).second, "duplicate ASTC texture " + path);
    const auto buffer = Dali::LoadImageFromFile(path.c_str());
    const auto format = block == 8 ? Dali::Pixel::COMPRESSED_RGBA_ASTC_8x8_KHR :
                        block == 6 ? Dali::Pixel::COMPRESSED_RGBA_ASTC_6x6_KHR :
                                     Dali::Pixel::COMPRESSED_RGBA_ASTC_4x4_KHR;
    Check(buffer && buffer.GetPixelFormat() == format, "wrong ASTC format " + path);
    const auto payload = 16u * ((buffer.GetWidth() + block - 1) / block) * ((buffer.GetHeight() + block - 1) / block);
    Check(buffer.GetBufferSize() == payload, "wrong ASTC payload size " + path);
    bytes += payload;
  };
  for(const auto& item : catalog.items)
  {
    verify(item.wide, catalog.tvWide ? 8 : 6);
    verify(item.poster, 6);
    verify(item.logo, 4);
  }
  verify(catalog.Icon("nav-search"), 4);
  verify(catalog.Icon("nav-smile"), 4);
  std::cout << "PASS: " << paths.size() << " ASTC textures loaded by DALi, " << bytes << " bytes total\n";
}

void Exercise()
{
  Catalog catalog;
  if(catalog.astc)
    CheckAstc(catalog);
  else
  {
    for(const auto& title : titles)
      Check(std::ifstream(std::string(RESOURCES_DIR) + "media/" + title.image).good(), title.image);
    Check(std::ifstream(catalog.Icon("nav-search")).good(), "search");
    Check(std::ifstream(catalog.Icon("nav-smile")).good(), "profile");
  }
  std::cout << "Catalog: " << (catalog.local ? "local" : "synthetic") << ", " << catalog.items.size() << " titles\n";
  if(catalog.scaledSamples && Setting("NETFLIX_TV_ART").empty())
  {
    const Dali::ImageDimensions expected = catalog.tvWide ? Dali::ImageDimensions(957, 504) : Dali::ImageDimensions(1279, 585);
    for(const auto& item : catalog.items)
      Check(Dali::GetOriginalImageSize(item.wide.c_str()) == expected, "wrong wide image dimensions " + item.wide);
    std::cout << "PASS: " << catalog.items.size() << " wide stills, " << (catalog.tvWide ? "957x504" : "1279x585")
              << (catalog.astc ? (catalog.tvWide ? " ASTC 8x8" : " ASTC 6x6") : " WebP") << '\n';
  }
  CheckSearch(catalog);
  CheckProfiles(catalog);
  CheckRatings(catalog);
  CheckWatching(catalog);
  CheckLongShelves(catalog);
  CheckEpisodes(catalog);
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
  Check(m.action == BrowseModel::EPISODES, "focus episodes");
  m.Key("Down", true);
  Check(m.action == BrowseModel::SAVE, "focus My List");
  m.Key("Up", true);
  m.Key("Up", true);
  Check(m.action == BrowseModel::PLAY, "focus Play");
  m.Key("Down", true);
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
    if(m.action == BrowseModel::EPISODES) m.Key("Down");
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
    bool tour = false;
    bool test = false;
    while(argc > 1)
    {
      const std::string_view option(argv[1]);
      if(option == "--astc") setenv("NETFLIX_TV_ASTC", "1", 1);
      else if(option == "--high-res") setenv("NETFLIX_TV_HIGH_RES", "1", 1);
      else if(option == "--image-log") setenv("NETFLIX_TV_IMAGE_LOG", "1", 1);
      else if(option == "--underlay") setenv("NETFLIX_TV_UNDERLAY", "1", 1);
      else if(option == "--memory-log") setenv("NETFLIX_TV_MEMORY_LOG", "1", 1);
      else if(option == "--empty") setenv("NETFLIX_TV_EMPTY", "1", 1);
      else if(option == "--no-image") setenv("NETFLIX_TV_NO_IMAGE", "1", 1);
      else if(option == "--no-video") setenv("NETFLIX_TV_NO_VIDEO", "1", 1);
      else if(option == "--tour") tour = true;
      else if(option == "--test") test = true;
      else break;
      std::move(argv + 2, argv + argc + 1, argv + 1);
      --argc;
    }
    const bool underlay = NetflixTv::Enabled("NETFLIX_TV_UNDERLAY");
#ifndef NETFLIX_TV_TIZEN
    if(underlay) throw std::runtime_error("--underlay requires a Tizen build with MMPlayer video enabled");
#endif
    if(NetflixTv::Enabled("NETFLIX_TV_EMPTY") && (tour || test))
      throw std::runtime_error("--empty requires a normal run without --test or --tour");
    if(test)
    {
      NetflixTv::Exercise();
#ifdef NETFLIX_TV_TIZEN
      std::cout << "MMPlayer rendering mode requested: " << (underlay ? "UNDERLAY" : "NATIVE_IMAGE") << '\n';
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
      if(!NetflixTv::Enabled("NETFLIX_TV_NO_VIDEO")) NetflixTv::TestClip();
#else
      std::cout << "Video support disabled, stills only\n";
#endif
      return 0;
    }
    auto app = Dali::Application::New(&argc, &argv);
    Dali::Ui::UiConfig::New().Apply();
    NetflixTv::SampleSession session(tour);
    app.InitSignal().Connect(&session, &NetflixTv::SampleSession::Init);
    app.MainLoop();
    return 0;
  }
  catch(const std::exception& error)
  {
    std::cerr << "netflix-tv: " << error.what() << '\n';
    return 1;
  }
}
