// SPDX-License-Identifier: Apache-2.0
#include "home-hub.h"
#include <algorithm>
#include <iterator>

namespace TvHome
{
using std::to_string;

namespace
{
void toggle(std::set<int>& values, int id)
{
  if(!values.erase(id)) values.insert(id);
}
int delta(const string& key)
{
  return (key == "Right" || key == "Down") - (key == "Left" || key == "Up");
}
int grid(int current, int columns, int count, const string& k)
{
  if(k == "Up" && current >= columns) return current - columns;
  if(k == "Down" && current + columns < count) return current + columns;
  if(k == "Left" && current % columns) return current - 1;
  if(k == "Right" && current % columns < columns - 1 && current + 1 < count) return current + 1;
  return current;
}
// Firmware 1247 and later exposes AI choices within picture and sound modes.
const std::vector<string> modes[] = {
  {}, {}, {"표준", "AI 최적화", "AI 축구 모드 프로", "선명한 화면", "영화", "필름메이커 모드"}, {"표준", "AI 최적화", "AI 축구 모드 프로", "음성 강조"}, {"TV 스피커", "사운드바", "헤드폰"}, {"꺼짐", "켜짐"}, {"오프라인", "NOVA Wi-Fi", "유선 LAN"}, {"꺼짐", "30분", "60분", "120분"}, {"꺼짐", "켜짐", "자동"}, {"꺼짐", "한국어", "English"}, {"자동", "꺼짐", "사용자 설정"}, {"표준", "따뜻하게", "차갑게"}, {"꺼짐", "켜짐"}, {}};
static_assert(std::size(modes) == std::size(controls) && std::size(modes) == std::size(controlIcons) && std::size(modes) == std::size(tips) && std::size(modes) == std::tuple_size_v<decltype(Settings::values)>);
} // namespace

void Settings::edit(int id)
{
  selected = id;
  origin   = page;
  page     = id == 5 && origin != SettingsPage::Quick ? SettingsPage::Bluetooth : SettingsPage::Adjust;
  confirming = cancel = false;
}

string Settings::value(int id) const
{
  if(id == 1) return to_string(values[id] * 5);
  if(id < 2 || id >= int(std::size(modes)) || modes[id].empty()) return {};
  return modes[id].at(values[id]);
}
const std::vector<string>& Settings::choices() const
{
  return modes[selected];
}
void Settings::adjust(int direction)
{
  auto& v = values[selected];
  if(selected == 1)
    v = std::clamp(v + direction, 0, 20);
  else
  {
    int size = static_cast<int>(choices().size());
    if(!size) return;
    v = (v + direction + size) % size;
    if(selected == 5 && !v) connected = -1;
  }
}

int Model::large(int id) const
{
  const auto& card = lib.get(id);
  if(card.role != "photo") return id;
  const auto& best = lib.get(lib.titles.at(title(card.still)));
  return int64_t(best.w) * best.h > int64_t(card.w) * card.h ? best.id : id;
}
int Model::programme(int channel, int time) const
{
  const auto& ids = lib.sections[Live];
  return ids.at((channel + time * std::size(channels)) % ids.size());
}
int Model::inputImage(int port) const
{
  const int source     = devices.names.at(port);
  const int previews[] = {programme(0, 0), programme(1, 0), lib.sections[Game].front(), lib.covers[1], lib.covers[2]};
  return source < int(std::size(previews)) ? previews[source] : lib.covers[0];
}
string Model::station(int id) const
{
  const auto& list  = lib.sections[Live];
  size_t      index = std::distance(list.begin(), std::find(list.begin(), list.end(), id));
  if(index < std::size(channels)) return channels[index];
  return "NOVA " + to_string(101 + index);
}
void Model::open(Panel menu)
{
  channelMenu.open = false;
  channelMenu.returnVideo = -1;
  channelMenu.returnToSearch = false;
  collection = Collection::None;
  matEditing = false;
  transfer = {};
  gameBar.open = false;
  panel      = menu;
  guidePopup = GuidePopup::None;
  option = slot = action = 0;
  playing = slideshow = false;
  artDetails          = false;
  if(menu == Panel::Profile) profiles.reset();
  if(menu != Panel::Saved) profiles.fromSaved = false;
  if(menu == Panel::Search) search = Search{};
  if(menu == Panel::Inputs) devices.page = InputPage::Tiles;
  if(menu == Panel::Settings)
  {
    settings.page     = SettingsPage::Quick;
    settings.focus    = Settings::Focus::Grid;
    settings.moving   = -1;
    settings.expanded = false;
  }
}
void Model::openItem(int id)
{
  dialog  = id;
  action  = 0;
  playing = false;
  if(tab == Live && panel == Panel::None) playBroadcast(id);
}

string Model::panelTitle() const
{
  switch(panel)
  {
    case Panel::Media:
      return mediaItems[col];
    case Panel::Saved:
      return "내 보관함";
    case Panel::Manage:
      return libraryFilters[filter];
    case Panel::Gaming:
      return row == GameOptions ? "게임 활동 및 옵션" : "게임 환경";
    default:
      return {};
  }
}
std::vector<Choice> Model::options() const
{
  std::vector<Choice> items;
  switch(panel)
  {
    case Panel::Settings:
      if(search.input.empty() && !settings.history.empty())
      {
        for(int id : settings.history) items.push_back({controls[id], id, "최근 검색"});
      }
      else
      {
        for(const auto& group : settingsGroups)
          for(int id : group.items)
            if(search.matches(controls[id]) || search.matches(group.title))
              items.push_back({controls[id], id, group.title});
      }
      break;
    case Panel::Search:
    {
      auto add = [&](string name, int id, string group)
      {
        if(search.matches(name)) items.push_back({name, id, group});
      };
      // Interleave programmes, channels and apps in the result grid.
      auto        movie  = lib.titles.begin();
      const auto& appIds = lib.sections[Apps];
      for(size_t i = 0; i < std::max({lib.titles.size(), appIds.size(), std::size(channels)}); ++i)
      {
        if(movie != lib.titles.end())
        {
          add(movie->first, movie->second, "영화 · 프로그램");
          ++movie;
        }
        if(i < std::size(channels))
        {
          const int channel = (i + 2) % std::size(channels);
          add(channels[channel], programme(channel, 0), "채널");
        }
        if(i < appIds.size()) add(itemTitle(appIds[i]), appIds[i], "앱");
      }
      break;
    }
    case Panel::Media:
      mediaChoices(items);
      break;
    case Panel::Saved:
      for(int id : viewer().saved) items.push_back({itemTitle(id), id});
      break;
    case Panel::Manage:
      for(int id : lib.sections[Apps])
        if((filter == 1 ? installed : updates).count(id)) items.push_back({itemTitle(id), id});
      break;
    case Panel::Gaming:
      if(row == GameOptions)
      {
        const char*  ages[]   = {"해제", "전체 이용가", "12세", "15세"};
        const char*  types[]  = {"전체", "스포츠", "모험", "레이싱"};
        const string values[] = {ages[gameRating], tailored ? "켜짐" : "꺼짐", types[gamePreference], settings.value(4), music ? "재생 중" : "정지"};
        for(size_t i = 0; i < std::size(gameOptions); ++i)
          items.push_back({string(gameOptions[i]) + "     " + values[i]});
        break;
      }
      return {{controller ? "무선 컨트롤러     연결됨" : "무선 컨트롤러     연결하기"}, {"게임 모드     " + settings.value(8)}, {"소리 출력     " + settings.value(4)}, {"음향 모드     " + settings.value(3)}};
    default:
      break;
  }
  return items;
}

std::vector<string> Model::actions() const
{
  switch(tab)
  {
    case Art:
      return {"최근 감상", "즐겨찾기", "슬라이드 쇼", "내 사진", "감상 기록"};
    case Live:
      return {"편성표", "전체", "영화", "스포츠", "음악", "자연", "키즈"};
    case Game:
      return {"컨트롤러", "연결 기기", "게임 앱", "게임 설정", "보관함"};
    case Daily:
      return {"홈 기기", "운동 기록", "업무 공간", "키즈", "노래방"};
    case Apps:
      return {"앱 설정", "모두 업데이트", autoUpdate ? "자동 업데이트 켬" : "자동 업데이트 끔", "저작권"};
    default:
      return {};
  }
}
void Model::hubAction()
{
  switch(tab)
  {
    case Art:
      if(col == 0 && !viewer().history.empty())
        openGallery({viewer().history.front()}, 0);
      else if(col == 1)
        openGallery({viewer().favourites.begin(), viewer().favourites.end()}, 0);
      else if(col == 2)
        openGallery(lib.sections[Art], 0, true);
      else if(col == 3)
        openCollection(Collection::Photos);
      else
        openCollection(Collection::History);
      break;
    case Live:
      if(!col)
        open(Panel::Guide);
      else
      {
        filter = col - 1;
        hero   = 0;
        row    = Featured;
        col    = 0;
      }
      break;
    case Game:
      if(col == 1)
        open(Panel::Inputs);
      else if(col == 2)
      {
        filter = 1;
        open(Panel::Manage);
      }
      else if(col == 4)
        open(Panel::Saved);
      else
      {
        open(Panel::Gaming);
        option = col == 3 ? 1 : 0;
      }
      break;
    case Daily:
    {
      open(Panel::Service);
      option = dailyPromos[col];
      break;
    }
    case Apps:
      if(col == 0)
      {
        filter = 1;
        open(Panel::Manage);
      }
      else if(col == 1)
      {
        updates.clear();
        filter = 2;
        open(Panel::Manage);
      }
      else if(col == 2)
      {
        autoUpdate = !autoUpdate;
        if(autoUpdate) updates.clear();
      }
      else
        open(Panel::Credits);
      break;
  }
}

void Model::detailKey(const string& k, bool ok, bool back)
{
  if(back || (ok && playing))
  {
    if(playing && lib.get(dialog).role != "photo")
    {
      playing = false;
      return;
    }
    dialog  = -1;
    playing = false;
    if(panel == Panel::Manage) option = std::min(option, std::max(0, int(options().size()) - 1));
    return;
  }
  if(playing) return;
  if(lib.get(dialog).role != "photo")
  {
    if(installed.count(dialog) && (k == "Down" || k == "Menu" || k == "F2"))
    {
      showAppMenu(dialog);
      return;
    }
    action = installed.count(dialog) ? std::clamp(action + delta(k), 0, 2) : 0;
    if(!ok) return;
    if(action == 2)
      showAppMenu(dialog);
    else if(action == 1)
    {
      if(lockedApps.count(dialog)) requestPin(dialog, AppPopup::Task::Remove);
      else removeApp();
    }
    else if(!installed.count(dialog))
      installed.insert(dialog);
    else if(!updates.erase(dialog))
    {
      if(lockedApps.count(dialog)) requestPin(dialog, AppPopup::Task::Launch);
      else launchApp(dialog);
    }
    return;
  }
  if(tab == Game && panel == Panel::None) action = std::clamp(action + delta(k), 0, 1);
  if(!ok) return;
  if(action == 1)
  {
    playing = true;
    return;
  }
  toggle(viewer().saved, dialog);
  if(panel == Panel::Saved)
  {
    dialog = -1;
    option = std::max(0, std::min(option, int(viewer().saved.size()) - 1));
  }
}
void Model::deviceKey(const string& k, bool ok, bool back)
{
  auto& d = devices;
  if(d.page == InputPage::UsbList || d.page == InputPage::UsbViewer)
  {
    usbKey(k, ok, back);
    return;
  }
  if(d.page == InputPage::Preview && tab == ForYou && row == Featured && (back || ok))
  {
    open(Panel::None);
    return;
  }
  if(back)
  {
    if(d.page == InputPage::Tiles)
      open(Panel::None);
    else if(d.page == InputPage::Remote || d.page == InputPage::Rename)
      d.page = InputPage::Actions;
    else
      d.page = InputPage::Tiles;
    return;
  }
  switch(d.page)
  {
    case InputPage::Tiles:
      option = grid(option, 2, int(d.names.size()), k);
      if(k == "Menu" || k == "F2")
      {
        d.page   = InputPage::Actions;
        d.action = 0;
      }
      else if(ok) enterInput(option);
      break;
    case InputPage::Actions:
      d.action = std::clamp(d.action + delta(k), 0, 2);
      if(!ok) break;
      if(!d.action)
      {
        auto it = std::find(d.pinned.begin(), d.pinned.end(), option);
        if(it != d.pinned.end())
          d.pinned.erase(it);
        else
          d.pinned.push_back(option);
        if(tab == ForYou && row == Shortcuts) col = 0;
        d.page = InputPage::Tiles;
      }
      else if(d.action == 1)
      {
        d.page = InputPage::Rename;
        slot   = d.names[option];
      }
      else
        d.page = InputPage::Remote;
      break;
    case InputPage::Rename:
      slot = std::clamp(slot + delta(k), 0, int(std::size(deviceNames)) - 1);
      if(ok)
      {
        d.names[option] = slot;
        d.page          = InputPage::Tiles;
      }
      break;
    case InputPage::Remote:
      if(ok)
      {
        toggle(d.paired, option);
        d.page = InputPage::Tiles;
      }
      break;
    case InputPage::UsbList:
    case InputPage::UsbViewer:
      break;
    case InputPage::Preview:
      if(ok) d.page = InputPage::Tiles;
      break;
  }
}
void Model::settingsKey(const string& k, bool ok, bool back)
{
  using Focus  = Settings::Focus;
  auto&     s  = settings;
  const int dx = (k == "Right") - (k == "Left");
  if(s.page == SettingsPage::Bluetooth)
  {
    if(s.confirming)
    {
      if(ok && !s.cancel)
      {
        s.connected = s.connected == s.device ? -1 : s.device;
        if(s.connected >= 0) s.values[5] = 1;
      }
      if(ok || back) s.confirming = false;
      else if(dx) s.cancel = dx > 0;
    }
    else if(back || k == "Left")
      s.page = s.origin;
    else if(ok || k == "Right")
    {
      s.confirming = true;
      s.cancel     = false;
    }
    else
      s.device = std::clamp(s.device + delta(k), 0, int(std::size(bluetoothDevices)) - 1);
    return;
  }
  if(s.page == SettingsPage::Adjust)
  {
    if(back || ok)
      s.page = s.origin;
    else if(delta(k))
      s.adjust(delta(k));
    return;
  }
  if(s.page == SettingsPage::Alerts)
  {
    if(back || ok) s.page = SettingsPage::Quick;
    return;
  }
  if(s.page == SettingsPage::All)
  {
    const auto& group = settingsGroups[s.category];
    if(s.shortcut >= 0)
    {
      if(back || k == "Down")
        s.shortcut = -1;
      else if(ok)
      {
        if(s.shortcut)
          s.edit(s.shortcut == 1 ? 2 : 3);
        else
        {
          search = Search{};
          s.page = SettingsPage::Search;
        }
      }
      else
        s.shortcut = std::clamp(s.shortcut + dx, 0, 2);
    }
    else if(back || k == "Left")
    {
      if(s.item >= 0)
        s.item = -1;
      else
        s.page = SettingsPage::Quick;
    }
    else if(s.item < 0)
    {
      if(ok || k == "Right")
        s.item = 0;
      else if(k == "Up" && !s.category)
        s.shortcut = 0;
      else
        s.category = std::clamp(s.category + delta(k), 0, int(std::size(settingsGroups)) - 1);
    }
    else if(group.items.empty())
    {
      if(ok) help = true;
    }
    else if(ok || k == "Right")
      s.edit(group.items.at(s.item));
    else
      s.item = std::clamp(s.item + delta(k), 0, int(group.items.size()) - 1);
    return;
  }
  const bool editingGrid = s.page == SettingsPage::Reorder;
  if(back)
  {
    if(editingGrid)
    {
      s.moving = -1;
      s.page   = SettingsPage::Quick;
      s.focus  = Focus::Tools;
      s.button = 1;
      option   = 0;
    }
    else
      open(Panel::None);
    return;
  }
  if(s.focus != Focus::Grid)
  {
    s.button = std::clamp(s.button + dx, s.focus == Focus::Tools ? -1 : 0, 1);
    if(s.focus == Focus::Footer)
    {
      if(k == "Up") s.focus = Focus::Grid;
      if(ok && !s.button)
        s.draft = Settings::DefaultOrder;
      else if(ok)
      {
        s.order = s.draft;
        s.page  = SettingsPage::Quick;
        s.focus = Focus::Grid;
        option  = 0;
      }
    }
    else if(s.focus == Focus::Tools)
    {
      if(k == "Up")
        s.page = SettingsPage::Preview;
      else if(k == "Down")
      {
        s.button = std::max(0, s.button);
        s.focus = Focus::Status;
      }
      else if(ok && s.button == -1)
        startMulti();
      else if(ok && !s.button)
        s.page = SettingsPage::Alerts;
      else if(ok)
      {
        s.page     = SettingsPage::Reorder;
        s.focus    = Focus::Grid;
        s.draft    = s.order;
        s.expanded = true;
        option     = 0;
      }
    }
    else if(k == "Up")
      s.focus = Focus::Tools;
    else if(k == "Down")
    {
      s.focus = Focus::Grid;
      option  = s.button ? 2 : 0;
    }
    else if(ok)
      s.edit(s.button ? 5 : 6);
    return;
  }
  if(k == "Up" && option < Settings::Columns && !editingGrid)
  {
    s.focus  = Focus::Status;
    s.button = option == 2;
    return;
  }
  if(k == "Down" && editingGrid && s.moving < 0 && option + Settings::Columns >= int(s.order.size()))
  {
    s.focus  = Focus::Footer;
    s.button = 1;
    return;
  }
  option = grid(option, Settings::Columns, int(s.order.size()), k);
  if(option >= 2 * Settings::Columns) s.expanded = true;
  if(!ok) return;
  if(editingGrid)
  {
    if(s.moving < 0)
      s.moving = option;
    else
    {
      std::swap(s.draft[option], s.draft[s.moving]);
      s.moving = -1;
    }
    return;
  }
  const int id = s.order[option];
  if(id == 0 || id == 13)
  {
    s.page     = SettingsPage::All;
    s.category = id ? int(std::size(settingsGroups)) - 1 : 0;
    s.item     = id ? 0 : -1;
    s.shortcut = -1;
  }
  else
    s.edit(id);
}

void Model::panelKey(const string& k, bool ok, bool back)
{
  if(panel == Panel::Media)
  {
    mediaKey(k, ok, back);
    return;
  }
  if(panel == Panel::Profile)
  {
    profileKey(k, ok, back);
    return;
  }
  if(back && panel == Panel::Saved && profiles.fromSaved)
  {
    open(Panel::Profile);
    profiles.row = 2;
    return;
  }
  if(panel == Panel::Inputs)
  {
    deviceKey(k, ok, back);
    return;
  }
  if(panel == Panel::Settings)
  {
    settingsKey(k, ok, back);
    return;
  }
  if(panel == Panel::Guide && guidePopup != GuidePopup::None)
  {
    if(ok && !cancelGuide && guidePopup == GuidePopup::Schedule)
      toggle(reservations, option * 4 + slot);
    if(ok || back) guidePopup = GuidePopup::None;
    else if(k == "Left" || k == "Right") cancelGuide = k == "Right";
    return;
  }
  if(panel == Panel::ArtLibrary)
  {
    collectionKey(k, ok, back);
    return;
  }
  if(panel == Panel::Gallery)
  {
    galleryKey(k, ok, back);
    return;
  }
  if(back && panel == Panel::Guide)
  {
    closeGuide();
    return;
  }
  if(back || (panel == Panel::Credits && ok))
  {
    open(Panel::None);
    return;
  }
  if(panel == Panel::Guide)
  {
    option = std::clamp(option + (k == "Down") - (k == "Up"), 0, int(std::size(channels)) - 1);
    slot   = std::clamp(slot + (k == "Right") - (k == "Left"), 0, int(std::size(hours)) - 1);
    if(k == "Menu" || k == "F2" || (ok && slot))
    {
      guidePopup  = ok ? GuidePopup::Schedule : GuidePopup::Details;
      cancelGuide = false;
    }
    else if(ok)
    {
      tune(option);
    }
    return;
  }
  if(panel == Panel::Service)
  {
    option = std::clamp(option + delta(k), 0, int(std::size(serviceNames)) - 1);
    if(ok) services[option] = !services[option];
    return;
  }
  const auto choices = options();
  if(choices.empty()) return;
  option = std::clamp(option + delta(k), 0, int(choices.size()) - 1);
  if(panel == Panel::Manage && (k == "F2" || k == "Menu"))
  {
    showAppMenu(choices.at(option).id);
    return;
  }
  if(!ok) return;
  if(panel == Panel::Saved || panel == Panel::Manage)
    openItem(choices.at(option).id);
  else if(panel == Panel::Gaming && row == GameOptions)
  {
    col = option;
    switch(option)
    {
      case 0:
        gameRating = (gameRating + 1) % 4;
        break;
      case 1:
        tailored = !tailored;
        break;
      case 2:
        gamePreference = (gamePreference + 1) % 4;
        break;
      case 3:
        settings.selected = 4;
        settings.adjust(1);
        break;
      case 4:
        music = !music;
        break;
    }
  }
  else if(panel == Panel::Gaming)
  {
    const int ids[] = {0, 8, 4, 3};
    if(!option)
      controller = !controller;
    else
    {
      settings.selected = ids[option];
      settings.adjust(1);
    }
  }
}
} // namespace TvHome
