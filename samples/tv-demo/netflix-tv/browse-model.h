// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "catalog.h"
#include "search-panel.h"

namespace NetflixTv
{
enum Tab
{
  SEARCH,
  HOME,
  SERIES,
  MOVIES,
  MY_LIST
};
inline constexpr std::array<const char*, 5> tabs = {"검색", "홈", "시리즈", "영화", "나의 넷플릭스"};

enum class ShelfKind
{
  STANDARD,
  WATCHING,
  RANKING,
  SAVED,
  LIKED,
  REMINDERS,
  TRAILERS
};

struct Shelf
{
  const char*      name;
  std::vector<int> items;
  ShelfKind        kind{ShelfKind::STANDARD};

  int Wrap(int column) const
  {
    const int count = static_cast<int>(items.size());
    if(count < 2) return 0;
    const int index = column % count;
    return index < 0 ? index + count : index;
  }
};

enum class Rating
{
  DISLIKE,
  LIKE,
  LOVE,
  NONE
};

struct RatedTitle
{
  int    id;
  Rating value{Rating::LIKE};
};

struct Profile
{
  const char*             name;
  unsigned                color;
  std::vector<int>        saved;
  std::vector<RatedTitle> ratings;
  std::vector<int>        reminders;
  std::vector<int>        percent;
  std::vector<int>        trailers{};
  std::vector<int>        resumeMs{};
  std::vector<bool>       hiddenFromWatching{};
};

struct BrowseModel
{
  enum Focus
  {
    MENU,
    CONTENT,
    DETAIL,
    EPISODE_LIST,
    PLAYER,
    PROFILES
  };
  enum DetailAction
  {
    PLAY,
    RESTART,
    EPISODES,
    SAVE,
    LIKE,
    REMIND,
    REMOVE_WATCHING
  };
  static constexpr int profileButton = -1;

  explicit BrowseModel(const Catalog& data)
  : catalog(data),
    search(data)
  {
    for(auto& account : profiles)
    {
      account.percent.resize(catalog.items.size());
      account.resumeMs.resize(catalog.items.size());
      account.hiddenFromWatching.resize(catalog.items.size());
    }
    shelves = ShelvesFor(HOME);
  }
  const Catalog&         catalog;
  SearchPanel            search;
  std::array<Profile, 3> profiles{{{"나", 0xcd1531, {1, 4, 8, 6}, {{0}, {2}, {7}}, {10, 3}, {54, 0, 24, 0, 76, 0, 0, 0, 0, 38, 12}},
                                   {"가족", 0x176cb5, {0, 3, 11}, {{1}, {4}}, {2, 8}, {0, 36, 0, 58, 0, 0, 0, 20}},
                                   {"게스트", 0x118371, {}, {}, {}, {}}}};
  int                    profile{0}, profileCursor{0};
  Focus                  focus{CONTENT};
  DetailAction           action{SAVE};
  Rating                 ratingCursor{Rating::LIKE};
  struct Episode
  {
    int season{0}, number{0};
  };
  Episode currentEpisode, pendingEpisode;
  bool    episodeColumn{false};
  int                    tab{HOME}, cursor{HOME};
  int                    row{-1}, column{0};
  std::vector<Shelf>     shelves;

  const Profile& User() const
  {
    return profiles[profile];
  }

  Shelf Recommendations(Shelf shelf, int section, bool reverse = false) const
  {
    // Keep the curated opening cards and append each matching sample once.
    auto&      ids   = shelf.items;
    const auto start = ids.size();
    ids.reserve(start + catalog.items.size() - std::size(titles));
    for(size_t id = std::size(titles); id < catalog.items.size(); ++id)
      if(section == HOME || catalog.items[id].movie == (section == MOVIES))
        ids.push_back(static_cast<int>(id));
    if(reverse) std::reverse(ids.begin() + start, ids.end());
    return shelf;
  }

  // Reuse the same sample chart on Home and the matching category tab.
  Shelf TopTen(Tab section) const
  {
    const bool movies = section == MOVIES;
    Shelf      chart{movies ? "오늘 대한민국의 TOP 10 영화" : "오늘 대한민국의 TOP 10 시리즈", {}, ShelfKind::RANKING};
    chart.items.reserve(10);
    for(int id : {7, 10, 8, 0, 11, 3, 6, 9, 2, 1, 4, 5})
      if(catalog.items[id].movie == movies && chart.items.size() < 10) chart.items.push_back(id);
    for(size_t id = std::size(titles); id < catalog.items.size() && chart.items.size() < 10; ++id)
      if(catalog.items[id].movie == movies) chart.items.push_back(static_cast<int>(id));
    return chart;
  }

  Shelf NewReleases(Tab section) const
  {
    // Use the latest batch of demo titles. Arrival order is independent of
    // the release year and the sample rankings.
    Shelf shelf{"넷플릭스의 새로운 콘텐츠", {}};
    for(size_t i = catalog.items.size(); i > std::size(titles) && shelf.items.size() < 16; --i)
      if(section == HOME || catalog.items[i - 1].movie == (section == MOVIES))
        shelf.items.push_back(static_cast<int>(i - 1));
    return shelf;
  }

  std::vector<Shelf> ShelvesFor(int section) const
  {
    if(section == SEARCH) return {};
    if(section == SERIES) return {Recommendations({"추천 시리즈", {2, 0, 4, 7, 8, 10}}, SERIES),
                                  TopTen(SERIES),
                                  Recommendations({"몰아보기 좋은 시리즈", {7, 10, 0, 4}}, SERIES, true),
                                  NewReleases(SERIES)};
    if(section == MOVIES) return {Recommendations({"추천 영화", {1, 3, 5, 6, 9, 11}}, MOVIES),
                                  TopTen(MOVIES),
                                  Recommendations({"주말에 보기 좋은 영화", {9, 6, 11, 3}}, MOVIES, true),
                                  NewReleases(MOVIES)};
    const auto& user = User();
    Shelf       watching{"시청 중인 콘텐츠", {}, ShelfKind::WATCHING};
    for(size_t id = 0; id < user.percent.size(); ++id)
      if(user.percent[id] > 0 && user.percent[id] < 100 && !user.hiddenFromWatching[id])
        watching.items.push_back(static_cast<int>(id));
    std::vector<Shelf> rows;
    if(section == MY_LIST)
    {
      if(!user.saved.empty()) rows.push_back({"내가 찜한 리스트", user.saved, ShelfKind::SAVED});
      if(!watching.items.empty()) rows.push_back(watching);
      Shelf liked{"좋아요를 표시한 콘텐츠", {}, ShelfKind::LIKED};
      for(const auto& rating : user.ratings)
        if(rating.value == Rating::LIKE || rating.value == Rating::LOVE) liked.items.push_back(rating.id);
      if(!liked.items.empty()) rows.push_back(std::move(liked));
      if(!user.reminders.empty()) rows.push_back({"알림을 설정한 콘텐츠", user.reminders, ShelfKind::REMINDERS});
      if(!user.trailers.empty()) rows.push_back({"시청한 예고편", user.trailers, ShelfKind::TRAILERS});
      if(rows.empty()) rows.push_back({"찜할 작품을 찾아보세요", {1, 2, 3, 5, 0, 4, 6, 7}});
      return rows;
    }
    rows.push_back(Recommendations({"오늘의 추천 작품", {1, 2, 3, 5, 0, 4, 6, 7}}, HOME));
    if(!watching.items.empty()) rows.push_back(watching);
    rows.push_back(TopTen(SERIES));
    rows.push_back(Recommendations({"지금 뜨는 콘텐츠", {7, 10, 8, 0, 11, 3, 6, 9}}, HOME, true));
    rows.push_back(TopTen(MOVIES));
    rows.push_back(Recommendations({"몰아보기 좋은 시리즈", {10, 4, 8, 0}}, SERIES));
    rows.push_back(Recommendations({"오늘 밤 영화 한 편", {6, 11, 9, 5}}, MOVIES, true));
    rows.push_back(NewReleases(HOME));
    return rows;
  }

  int Selected() const
  {
    if(tab == SEARCH) return search.keys.result < 0 ? -1 : search.results[search.keys.result];
    return row < 0 ? 0 : shelves[row].items[column];
  }

  bool In(const std::vector<int>& list) const
  {
    return std::find(list.begin(), list.end(), Selected()) != list.end();
  }
  bool Saved() const
  {
    return In(User().saved);
  }

  Rating CurrentRating() const
  {
    for(const auto& rating : User().ratings)
      if(rating.id == Selected()) return rating.value;
    return Rating::NONE;
  }

  void Rate()
  {
    auto& ratings = profiles[profile].ratings;
    auto  it      = std::find_if(ratings.begin(), ratings.end(), [id = Selected()](const auto& rating) { return rating.id == id; });
    if(it == ratings.end())
      ratings.push_back({Selected(), ratingCursor});
    else if(it->value == ratingCursor)
      ratings.erase(it);
    else
      it->value = ratingCursor;
  }

  void Toggle(std::vector<int>& list)
  {
    auto it = std::find(list.begin(), list.end(), Selected());
    if(it == list.end())
      list.push_back(Selected());
    else
      list.erase(it);
  }

  int ResumeMs() const
  {
    return User().resumeMs[Selected()];
  }

  bool FromWatching() const
  {
    // Keep the action available for Undo until the user leaves details.
    return row >= 0 && row < static_cast<int>(shelves.size()) && shelves[row].kind == ShelfKind::WATCHING &&
           User().percent[Selected()] > 0 && User().percent[Selected()] < 100;
  }

  void RecordPlayback(int percent, int positionMs = 0)
  {
    auto&     user    = profiles[profile];
    const int id      = Selected();
    user.percent[id]  = std::clamp(percent, 0, 100);
    user.resumeMs[id] = percent > 0 && percent < 100 ? positionMs : 0;
    user.hiddenFromWatching[id] = false;
    auto& history     = user.trailers;
    history.erase(std::remove(history.begin(), history.end(), id), history.end());
    history.insert(history.begin(), id);
  }

  const std::vector<int>& Seasons() const
  {
    return catalog.items[Selected()].episodes;
  }

  void OpenDetail(bool canPlay)
  {
    focus = DETAIL;
    action = canPlay ? PLAY : (Seasons().empty() ? SAVE : EPISODES);
    currentEpisode = {};
  }

  void EpisodeKey(int dy, int dx, bool enter, bool back)
  {
    auto& choice = pendingEpisode;
    const auto& counts = Seasons();
    if(back || (dx < 0 && !episodeColumn))
      focus = DETAIL;
    else if(!episodeColumn)
    {
      const int season = std::clamp(choice.season + dy, 0, static_cast<int>(counts.size()) - 1);
      if(season != choice.season) choice = {season, 0};
      if(enter || dx > 0) episodeColumn = true;
    }
    else if(dx < 0)
      episodeColumn = false;
    else if(enter)
    {
      currentEpisode = choice;
      focus = DETAIL;
    }
    else
      choice.number = std::clamp(choice.number + dy, 0, counts[choice.season] - 1);
  }

  void CloseDetail()
  {
    // Rebuild mutable shelves only after the detail page releases its title.
    // Keep the same shelf and title when another row was inserted or removed.
    if((tab == MY_LIST || tab == HOME) && row >= 0)
    {
      const auto             kind = shelves[row].kind;
      const std::string_view name = shelves[row].name;
      const int              id   = Selected();
      shelves                     = ShelvesFor(tab);
      auto found                  = std::find_if(shelves.begin(), shelves.end(), [kind, name](const auto& shelf)
                       { return shelf.kind == kind && name == shelf.name; });
      if(found == shelves.end())
      {
        row    = std::min(row, static_cast<int>(shelves.size()) - 1);
        column = 0;
      }
      else
      {
        row               = static_cast<int>(found - shelves.begin());
        const auto& items = found->items;
        auto        title = std::find(items.begin(), items.end(), id);
        column            = title == items.end() ? std::min(column, static_cast<int>(items.size()) - 1) : static_cast<int>(title - items.begin());
      }
    }
    else if(tab == HOME)
      shelves = ShelvesFor(tab);
    focus = CONTENT;
  }

  void OpenTab(int section)
  {
    tab = cursor = section;
    shelves      = ShelvesFor(tab);
    row          = tab == HOME ? -1 : 0;
    column       = 0;
    focus        = CONTENT;
  }

  bool Key(const std::string& key, bool canPlay = false)
  {
    const bool enter = key == "Return" || key == "KP_Enter" || key == "space";
    const bool back  = key == "Escape" || key == "BackSpace";
    const int  dx    = (key == "Right") - (key == "Left");
    if((key == "q" || key == "Q") && !(tab == SEARCH && focus == CONTENT)) return false;
    if(key == "Home")
      OpenTab(HOME);
    else if(focus == PLAYER)
    {
      if(back)
      {
        focus  = DETAIL;
        action = PLAY;
      }
    }
    else if(focus == PROFILES)
    {
      profileCursor = std::clamp(profileCursor + dx, 0, static_cast<int>(profiles.size()) - 1);
      if(back)
        focus = MENU;
      else if(enter)
      {
        profile = profileCursor;
        search  = SearchPanel(catalog);
        OpenTab(HOME);
      }
    }
    else if(focus == EPISODE_LIST)
      EpisodeKey((key == "Down") - (key == "Up"), dx, enter, back);
    else if(focus == DETAIL)
    {
      if(back)
        CloseDetail();
      else if(action == LIKE && dx)
      {
        const int next = static_cast<int>(ratingCursor) + dx;
        ratingCursor = static_cast<Rating>(std::clamp(next, static_cast<int>(Rating::DISLIKE), static_cast<int>(Rating::LOVE)));
      }
      else if(key == "Down" || key == "Right" || key == "Up" || key == "Left")
      {
        const int delta = (key == "Down" || key == "Right") ? 1 : -1;
        int       next  = action + delta;
        while((next == RESTART && (!canPlay || !ResumeMs())) || (next == EPISODES && Seasons().empty())) next += delta;
        const int first = canPlay ? PLAY : (Seasons().empty() ? SAVE : EPISODES);
        const int last = FromWatching() ? REMOVE_WATCHING : REMIND;
        action = static_cast<DetailAction>(std::clamp(next, first, last));
        if(action == LIKE)
        {
          ratingCursor = CurrentRating();
          if(ratingCursor == Rating::NONE) ratingCursor = Rating::LIKE;
        }
      }
      else if(enter)
      {
        auto& user = profiles[profile];
        if((action == PLAY || action == RESTART) && canPlay)
          focus = PLAYER;
        else if(action == EPISODES)
        {
          pendingEpisode = currentEpisode;
          episodeColumn = false;
          focus = EPISODE_LIST;
        }
        else if(action == SAVE)
          Toggle(user.saved);
        else if(action == LIKE)
          Rate();
        else if(action == REMIND)
          Toggle(user.reminders);
        else if(action == REMOVE_WATCHING && FromWatching())
          user.hiddenFromWatching[Selected()].flip();
      }
    }
    else if(focus == MENU)
    {
      if(back) return false;
      cursor = std::clamp(cursor + dx, profileButton, static_cast<int>(tabs.size()) - 1);
      if(enter || key == "Down")
      {
        if(cursor == profileButton)
        {
          profileCursor = profile;
          focus         = PROFILES;
        }
        else if(tab != cursor)
          OpenTab(cursor);
        else
          focus = CONTENT;
      }
    }
    else if(tab == SEARCH)
    {
      const auto result = search.Key(catalog, key, enter, back);
      if(result == SearchPanel::MENU) focus = MENU;
      if(result == SearchPanel::OPEN) OpenDetail(canPlay);
    }
    else if(back || (key == "Up" && row == (tab == HOME ? -1 : 0)))
    {
      cursor = tab;
      focus  = MENU;
    }
    else if(enter)
      OpenDetail(canPlay);
    else if(key == "Up" || (key == "Down" && row + 1 < static_cast<int>(shelves.size())))
    {
      row += key == "Up" ? -1 : 1;
      column = 0;
    }
    else if(row >= 0 && dx)
      column = shelves[row].Wrap(column + dx);
    return true;
  }
};
} // namespace NetflixTv
