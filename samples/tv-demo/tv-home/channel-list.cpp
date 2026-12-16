// SPDX-License-Identifier: Apache-2.0
#include "home-screen.h"

namespace TvHome
{
namespace
{
constexpr int         channelCount = int(std::size(channels));
constexpr const char* groups[]     = {"전체", "즐겨찾기", "채널 편집"};
constexpr unsigned    badges[]     = {0x225be0, 0x974582, 0xad4738, 0x6b50bc, 0x056f6a, 0x30628c};
static_assert(std::size(badges) == std::size(channels));
} //namespace

bool Model::channelAvailable() const
{
  if(help || multi.active() || editing || appPopup.page != AppPopup::Page::Closed || guidePopup != GuidePopup::None) return false;
  if(dialog < 0) return panel == Panel::None || panel == Panel::Guide;
  return playing && lib.get(dialog).role == "photo" && lib.get(dialog).format == "J420" &&
         (panel == Panel::None || panel == Panel::Guide || panel == Panel::Search);
}

int Model::tunedChannel() const
{
  const int id = dialog >= 0 ? dialog : viewer().lastInput < 0 ? viewer().lastMedia
                                                               : -1;
  for(int i = 0; i < channelCount; ++i)
    if(programme(i, 0) == id) return i;
  return -1;
}

std::vector<int> Model::channelRows() const
{
  std::vector<int> result;
  for(int i = 0; i < channelCount; ++i)
  {
    if(channelMenu.group != 2 && channelMenu.hidden.count(i)) continue;
    if(channelMenu.group == 1 && !viewer().favouriteChannels.count(i)) continue;
    result.push_back(i);
  }
  return result;
}

void Model::showGuide(int index)
{
  if(panel != Panel::Guide)
  {
    const int  video        = dialog;
    const bool searchOrigin = panel == Panel::Search;
    open(Panel::Guide);
    channelMenu.returnVideo    = video;
    channelMenu.returnToSearch = searchOrigin;
  }
  channelMenu.open = false;
  dialog           = -1;
  playing          = false;
  option           = index;
  slot             = 0;
}

void Model::closeGuide()
{
  const int  video        = channelMenu.returnVideo;
  const bool searchOrigin = channelMenu.returnToSearch;
  open(Panel::None);
  // Preserve query, keyboard and focused result for the next Back.
  if(searchOrigin) panel = Panel::Search;
  dialog  = video;
  playing = video >= 0;
}

void Model::playBroadcast(int id)
{
  if(channelMenu.returnVideo >= 0) channelMenu.returnVideo = id;
  channelMenu.open   = false;
  dialog             = id;
  playing            = true;
  viewer().lastMedia = id;
  viewer().lastInput = -1;
}

void Model::tune(int index)
{
  if(panel == Panel::Guide)
  {
    option = index;
    slot   = 0;
  }
  playBroadcast(programme(index, 0));
}

void Model::channelKey(const string& k, bool ok, bool back)
{
  auto&      menu  = channelMenu;
  const bool guide = k == "F3" || k == "Guide";
  const bool list  = k == "F4" || k == "ChannelList";
  const int  step  = (k == "Page_Up" || k == "ChannelUp") - (k == "Page_Down" || k == "ChannelDown");
  if(!menu.open)
  {
    const int current = tunedChannel();
    const int start   = panel == Panel::Guide && dialog < 0 ? option : std::max(0, current);
    if(list)
    {
      menu.open     = true;
      menu.group    = 0;
      menu.category = -1;
      menu.focus    = menu.hidden.count(start) ? channelRows().front() : start;
    }
    else if(guide)
    {
      if(panel == Panel::Guide)
      {
        if(dialog >= 0)
          detailKey("Escape", false, true);
        else
          closeGuide();
      }
      else
        showGuide(start);
    }
    else if(step)
    {
      int next = current < 0 ? (step > 0 ? channelCount - 1 : 0) : current;
      do next = (next + step + channelCount) % channelCount;
      while(menu.hidden.count(next));
      tune(next);
    }
    return;
  }

  if(list || (back && menu.category < 0))
  {
    menu.open = false;
    return;
  }
  if(guide)
  {
    showGuide(menu.focus);
    return;
  }
  const int dy = (k == "Down") - (k == "Up");
  if(menu.category >= 0)
  {
    menu.category = std::clamp(menu.category + dy, 0, int(std::size(groups)) - 1);
    if(ok)
    {
      menu.group       = menu.category;
      const auto items = channelRows();
      if(!items.empty() && std::find(items.begin(), items.end(), menu.focus) == items.end()) menu.focus = items.front();
    }
    if(ok || back || k == "Right") menu.category = -1;
    return;
  }
  if(k == "Left")
  {
    menu.category = menu.group;
    return;
  }
  const auto items = channelRows();
  if(items.empty()) return;
  const int index = int(std::find(items.begin(), items.end(), menu.focus) - items.begin());
  // The demo list fits on a single page.
  if(step)
    menu.focus = step > 0 ? items.front() : items.back();
  else if(dy)
    menu.focus = items[std::clamp(index + dy, 0, int(items.size()) - 1)];
  else if(k == "F2" || k == "Menu")
  {
    auto& stars = viewer().favouriteChannels;
    if(!stars.erase(menu.focus)) stars.insert(menu.focus);
    if(menu.group == 1 && items.size() > 1)
      menu.focus = items[index + 1 < int(items.size()) ? index + 1 : index - 1];
  }
  else if(ok && menu.group == 2)
  {
    // Keep at least one reachable channel for the rocker and All list.
    if(!menu.hidden.erase(menu.focus) && menu.hidden.size() < channelCount - 1)
      menu.hidden.insert(menu.focus);
  }
  else if(ok)
    tune(menu.focus);
}

void Screen::channelList()
{
  const auto& menu  = m.channelMenu;
  const auto  items = m.channelRows();
  box("chScrim", 0, 0, 1920, 1080, 0x030711, 0, .39f);
  if(menu.category >= 0)
  {
    box("chCategories", 64, 46, 302, 988, 0x121925, 34);
    text("chCategoryTitle", 101, 83, 230, 60, "분류", 32, white, true);
    for(int i = 0; i < int(std::size(groups)); ++i)
      pill("chGroup" + to_string(i), groups[i], 87, 178 + i * 94, 256, 76, menu.category == i, 0x283346, white, 25);
    text("chCategoryHelp", 91, 940, 248, 50, "Enter 선택    Esc 취소", 21, quiet, false, true);
  }
  const float x = menu.category >= 0 ? 324 : 0;
  box("chPanel", x + 64, 46, 682, 988, 0x121925, 34, .99f);
  text("chTitle", x + 106, 77, 424, 68, "채널 목록", 38, white, true);
  text("chTime", x + 510, 82, 194, 61, "20:12   데모", 22, quiet, false, true);
  pill("chFilter", string("‹    ") + groups[menu.group] + "    " + to_string(items.size()), x + 99, 161, 230, 61, false, 0x283346, white, 22);
  text("chBrowse", x + 356, 161, 340, 61, menu.group == 2 ? "숨긴 채널도 표시됩니다" : "현재 방송 중", 22, quiet);
  const int tuned = m.tunedChannel();
  if(items.empty())
    text("chEmpty", x + 105, 418, 600, 170, "전체 목록에서 F2로 즐겨찾기를 추가하세요.", 24, quiet, true, true);
  for(int i = 0; i < int(items.size()); ++i)
  {
    const int      id  = items[i];
    const bool     hot = menu.category < 0 && id == menu.focus, hidden = menu.hidden.count(id);
    const string   key   = "chRow" + to_string(id);
    const float    y     = 253 + i * 105;
    const unsigned label = hot ? ink : hidden ? 0x8690a6
                                              : white;
    if(hot) box("chFocus", x + 95, y, 620, 95, white, 19);
    box(key + "Badge", x + 114, y + 14, 85, 67, badges[id], 15);
    text(key + "Number", x + 114, y + 14, 85, 67, to_string(101 + id), 25, white, true, true);
    text(key + "Name", x + 222, y + 5, 310, 46, channels[id], 24, label, true);
    text(key + "Title", x + 222, y + 47, 332, 38, m.itemTitle(m.programme(id, 0)), 20, hot ? 0x3c4758 : quiet);
    if(hidden || tuned == id)
      text(key + "Status", x + 496, y, 120, 95, hidden ? "숨김" : "시청 중", 19, hot ? 0x1855ab : blue, true, true);
    if(m.viewer().favouriteChannels.count(id)) icon(key + "Star", "heart", x + 645, y + 31, 33, 0xec5370);
  }
  if(!items.empty())
  {
    const int   id     = m.programme(menu.focus, 0);
    const int   photo  = m.large(id);
    const auto& asset  = lib.get(photo);
    const bool  shared = std::any_of(elements.begin(), elements.end(), [&](const Element& e)
     {
      return e.kind == Kind::Image && e.content == asset.path && e.desiredW == asset.w && e.desiredH == asset.h;
    });
    box("chInfo", x + 788, 253, 568, 466, 0x121925, 30);
    resource("channelPreview", photo, x + 816, 281, 512, 288, 16, shared ? Sizing::Original : Sizing::Fit);
    text("chMeta", x + 818, 589, 500, 42, string(channels[menu.focus]) + "     20:00 – 20:30", 21, blue, true);
    text("chProgramme", x + 816, 632, 510, 59, m.itemTitle(id), 32, white, true);
  }
  const bool   last   = menu.hidden.size() == channelCount - 1 && !menu.hidden.count(menu.focus);
  const string select = menu.group != 2 ? "Enter 시청" : last                          ? "한 채널은 남겨 두세요"
                                                       : menu.hidden.count(menu.focus) ? "Enter 복원"
                                                                                       : "Enter 숨김";
  text("chKeys", x + 108, 899, 600, 42, items.empty() ? "← 분류로 돌아가기" : "← 분류     ↑ ↓ 채널     " + select, 21, white, true);
  text("chBack", x + 108, 944, 600, 42, "F2 즐겨찾기     F3 편성표     Esc 돌아가기", 20, quiet);
}
} // namespace TvHome
