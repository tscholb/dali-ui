// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <algorithm>
#include <array>
#include <map>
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
    // Seed 22 partial titles per demo profile. The guest starts with no history.
    for(int i = 0; i < 19; ++i)
    {
      if(i < 17) profiles[0].percent[std::size(titles) + 2 * i] = 12 + i * 4;
      profiles[1].percent[std::size(titles) + 2 * i + 1] = 85 - i * 4;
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

  // Category tabs show the first ten entries of the Home chart.
  Shelf Chart(Tab section, bool home = false) const
  {
    const bool   movies = section == MOVIES;
    const size_t limit  = home ? 20 : 10;
    Shelf chart{movies ? (home ? "오늘 대한민국의 TOP 20 영화" : "오늘 대한민국의 TOP 10 영화")
                       : (home ? "오늘 대한민국의 TOP 20 시리즈" : "오늘 대한민국의 TOP 10 시리즈"), {}, ShelfKind::RANKING};
    chart.items.reserve(limit);
    for(int id : {7, 10, 8, 0, 11, 3, 6, 9, 2, 1, 4, 5})
      if(catalog.items[id].movie == movies) chart.items.push_back(id);
    for(size_t id = std::size(titles); id < catalog.items.size() && chart.items.size() < limit; ++id)
      if(catalog.items[id].movie == movies) chart.items.push_back(static_cast<int>(id));
    return chart;
  }

  Shelf NewReleases(Tab section) const
  {
    Shelf shelf{"넷플릭스의 새로운 콘텐츠", {}};
    const size_t limit = section == HOME ? 24 : 16;
    for(size_t i = catalog.items.size(); i > std::size(titles) && shelf.items.size() < limit; --i)
      if(section == HOME || catalog.items[i - 1].movie == (section == MOVIES))
        shelf.items.push_back(static_cast<int>(i - 1));
    return shelf;
  }

  void AddCollections(std::vector<Shelf>& rows) const
  {
    // Interleave two genres so each collection contains 24 distinct titles.
    struct Collection
    {
      const char* name;
      const char* first;
      const char* second;
    };
    static constexpr Collection collections[] = {
      {"심장을 뛰게 하는 승부", "스포츠", "레이싱"},
      {"우주와 미래를 넘나드는 SF", "SF 액션", "SF 모험"},
      {"마음을 울리는 이야기", "휴먼 드라마", "로맨스"},
      {"야생의 사계절", "자연 관찰", "자연 다큐멘터리"},
      {"역사 속에 숨은 비밀", "시대극", "미스터리"},
      {"무대 위의 별들", "공연", "음악 드라마"},
      {"온 가족이 함께 떠나는 여행", "가족 모험", "푸드 여행"},
      {"수평선 너머의 세계", "해양 모험", "해양 다큐멘터리"},
      {"멈출 수 없는 질주", "레이싱", "SF 액션"},
      {"사랑과 운명 사이", "로맨스", "시대극"},
      {"아이들과 함께 보는 자연", "가족 모험", "자연 관찰"},
      {"꿈을 향한 도전", "음악 드라마", "스포츠"},
      {"낯선 세계로 떠나는 모험", "SF 모험", "해양 모험"},
      {"마음이 따뜻해지는 한 끼", "푸드 여행", "휴먼 드라마"},
      {"푸른 지구의 비밀", "자연 다큐멘터리", "해양 다큐멘터리"},
      {"예측할 수 없는 전개", "미스터리", "SF 액션"},
      {"설렘 가득한 음악과 사랑", "음악 드라마", "로맨스"},
      {"현장의 열기 그대로", "공연", "스포츠"},
      {"미지의 세계를 탐험하는 사람들", "해양 다큐멘터리", "SF 모험"}};
    std::map<std::string, std::vector<int>> genres;
    for(size_t id = std::size(titles); id < catalog.items.size(); ++id)
      genres[SearchPanel::Genre(catalog.items[id])].push_back(static_cast<int>(id));
    for(const auto& group : collections)
    {
      Shelf shelf{group.name, {}};
      auto& a = genres.at(group.first);
      auto& b = genres.at(group.second);
      for(size_t i = 0; i < std::max(a.size(), b.size()); ++i)
      {
        if(i < a.size()) shelf.items.push_back(a[i]);
        if(i < b.size()) shelf.items.push_back(b[i]);
      }
      // Show different covers first when a genre appears in another row.
      for(auto* ids : {&a, &b})
        std::rotate(ids->begin(), ids->begin() + ids->size() / 3, ids->end());
      rows.push_back(std::move(shelf));
    }
  }

  std::vector<Shelf> ShelvesFor(int section) const
  {
    if(section == SEARCH) return {};
    if(section == SERIES) return {Recommendations({"추천 시리즈", {2, 0, 4, 7, 8, 10}}, SERIES),
                                  Chart(SERIES),
                                  Recommendations({"몰아보기 좋은 시리즈", {7, 10, 0, 4}}, SERIES, true),
                                  NewReleases(SERIES)};
    if(section == MOVIES) return {Recommendations({"추천 영화", {1, 3, 5, 6, 9, 11}}, MOVIES),
                                  Chart(MOVIES),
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
    auto& first = rows.back().items;
    // Include both ends of the catalog at the wrap boundary.
    first.erase(first.begin() + 16, first.end() - 8);
    if(!watching.items.empty())
    {
      if(watching.items.size() > 30) watching.items.resize(30);
      rows.push_back(std::move(watching));
    }
    rows.push_back(Chart(SERIES, true));
    rows.push_back(Recommendations({"지금 뜨는 콘텐츠", {7, 10, 8, 0, 11, 3, 6, 9}}, HOME, true));
    rows.back().items.resize(30);
    rows.push_back(Chart(MOVIES, true));
    rows.push_back(Recommendations({"몰아보기 좋은 시리즈", {10, 4, 8, 0}}, SERIES));
    rows.back().items.resize(24);
    rows.push_back(Recommendations({"오늘 밤 영화 한 편", {6, 11, 9, 5}}, MOVIES, true));
    rows.back().items.resize(24);
    AddCollections(rows);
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
