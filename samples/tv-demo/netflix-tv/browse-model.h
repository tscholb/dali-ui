// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <algorithm>
#include <array>
#include <string>
#include <string_view>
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

struct Profile
{
  const char*      name;
  unsigned         color;
  std::vector<int> saved, liked, reminders;
  std::vector<int> percent;
  std::vector<int> trailers{};
  std::vector<int> resumeMs{};
};

struct BrowseModel
{
  enum Focus
  {
    MENU,
    CONTENT,
    DETAIL,
    PLAYER,
    PROFILES
  };
  enum DetailAction
  {
    PLAY,
    RESTART,
    SAVE,
    LIKE,
    REMIND
  };
  static constexpr int profileButton = -1;
  // Sample ordering, independent of the service's current charts.
  static constexpr std::array<int, 10> topTen{7, 10, 8, 0, 11, 3, 6, 9, 2, 1};

  explicit BrowseModel(const Catalog& data)
  : catalog(data),
    search(data)
  {
    for(auto& account : profiles)
    {
      account.percent.resize(catalog.items.size());
      account.resumeMs.resize(catalog.items.size());
    }
    shelves = ShelvesFor(HOME);
  }
  const Catalog&         catalog;
  SearchPanel            search;
  std::array<Profile, 3> profiles{{{"나", 0xcd1531, {1, 4, 8, 6}, {0, 2, 7}, {10, 3}, {54, 0, 24, 0, 76, 0, 0, 0, 0, 38, 12}},
                                   {"가족", 0x176cb5, {0, 3, 11}, {1, 4}, {2, 8}, {0, 36, 0, 58, 0, 0, 0, 20}},
                                   {"게스트", 0x118371, {}, {}, {}, {}}}};
  int                    profile{0}, profileCursor{0};
  Focus                  focus{CONTENT};
  DetailAction           action{SAVE};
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

  std::vector<Shelf> ShelvesFor(int section) const
  {
    const auto& user = User();
    Shelf       watching{"시청 중인 콘텐츠", {}, ShelfKind::WATCHING};
    for(size_t id = 0; id < user.percent.size(); ++id)
      if(user.percent[id] > 0 && user.percent[id] < 100) watching.items.push_back(static_cast<int>(id));
    if(section == SEARCH) return {};
    if(section == SERIES) return {Recommendations({"추천 시리즈", {2, 0, 4, 7, 8, 10}}, SERIES),
                                  Recommendations({"새로 올라온 시리즈", {7, 10, 0, 4}}, SERIES, true)};
    if(section == MOVIES) return {Recommendations({"추천 영화", {1, 3, 5, 6, 9, 11}}, MOVIES),
                                  Recommendations({"주말에 보기 좋은 영화", {9, 6, 11, 3}}, MOVIES, true)};
    std::vector<Shelf> rows;
    if(section == MY_LIST)
    {
      if(!user.saved.empty()) rows.push_back({"내가 찜한 리스트", user.saved, ShelfKind::SAVED});
      if(!watching.items.empty()) rows.push_back(watching);
      if(!user.liked.empty()) rows.push_back({"좋아요를 표시한 콘텐츠", user.liked, ShelfKind::LIKED});
      if(!user.reminders.empty()) rows.push_back({"알림을 설정한 콘텐츠", user.reminders, ShelfKind::REMINDERS});
      if(!user.trailers.empty()) rows.push_back({"시청한 예고편", user.trailers, ShelfKind::TRAILERS});
      if(rows.empty()) rows.push_back({"찜할 작품을 찾아보세요", {1, 2, 3, 5, 0, 4, 6, 7}});
      return rows;
    }
    rows.push_back(Recommendations({"오늘의 추천 작품", {1, 2, 3, 5, 0, 4, 6, 7}}, HOME));
    if(!watching.items.empty()) rows.push_back(watching);
    rows.push_back({"오늘의 TOP 10 콘텐츠", {topTen.begin(), topTen.end()}, ShelfKind::RANKING});
    rows.push_back(Recommendations({"지금 뜨는 콘텐츠", {7, 10, 8, 0, 11, 3, 6, 9}}, HOME, true));
    rows.push_back(Recommendations({"몰아보기 좋은 시리즈", {10, 4, 8, 0}}, SERIES));
    rows.push_back(Recommendations({"오늘 밤 영화 한 편", {6, 11, 9, 5}}, MOVIES, true));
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

  void RecordPlayback(int percent, int positionMs = 0)
  {
    auto&     user    = profiles[profile];
    const int id      = Selected();
    user.percent[id]  = std::clamp(percent, 0, 100);
    user.resumeMs[id] = percent > 0 && percent < 100 ? positionMs : 0;
    auto& history     = user.trailers;
    history.erase(std::remove(history.begin(), history.end(), id), history.end());
    history.insert(history.begin(), id);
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
    else if(focus == DETAIL)
    {
      if(back)
        CloseDetail();
      else if(key == "Down" || key == "Right" || key == "Up" || key == "Left")
      {
        const int delta = (key == "Down" || key == "Right") ? 1 : -1;
        int       next  = action + delta;
        if(next == RESTART && !ResumeMs()) next += delta;
        action = static_cast<DetailAction>(std::clamp(next, int(canPlay ? PLAY : SAVE), int(REMIND)));
      }
      else if(enter)
      {
        auto& user = profiles[profile];
        if((action == PLAY || action == RESTART) && canPlay)
          focus = PLAYER;
        else if(action == SAVE)
          Toggle(user.saved);
        else if(action == LIKE)
          Toggle(user.liked);
        else if(action == REMIND)
          Toggle(user.reminders);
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
      if(result == SearchPanel::OPEN)
      {
        focus  = DETAIL;
        action = canPlay ? PLAY : SAVE;
      }
    }
    else if(back || (key == "Up" && row == (tab == HOME ? -1 : 0)))
    {
      cursor = tab;
      focus  = MENU;
    }
    else if(enter)
    {
      focus  = DETAIL;
      action = canPlay ? PLAY : SAVE;
    }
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
