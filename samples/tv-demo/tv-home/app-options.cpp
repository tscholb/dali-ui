// SPDX-License-Identifier: Apache-2.0
#include "home-screen.h"

namespace TvHome
{
namespace
{
using Page                     = AppPopup::Page;
using Task                     = AppPopup::Task;
constexpr const char* demoPin  = "1234";
constexpr const char* keypad[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "지우기", "0", "취소"};
} //namespace

int Model::shortcutId(int asset) const
{
  const auto found = lib.appNames.find(asset);
  if(found == lib.appNames.end()) return -1;
  for(int i = 0; i < AppCount; ++i)
    if(found->second == apps[i]) return i;
  return -1;
}

bool Model::shortcutLocked(int shortcut) const
{
  for(int asset : lockedApps)
    if(shortcutId(asset) == shortcut) return true;
  return false;
}

void Model::useShortcut(bool verified)
{
  const int shortcut = appOrder[col];
  if(!verified && shortcutLocked(shortcut))
  {
    requestPin(-1, Task::Shortcut);
    return;
  }
  ++appUses[shortcut];
  app = shortcut;
  row = rails().size() == 1 ? Featured : FirstShelf;
  col = 0;
}

void Model::launchApp(int id)
{
  dialog             = id;
  playing            = true;
  action             = 0;
  viewer().lastMedia = id;
  viewer().lastInput = -1;
  const int shortcut = shortcutId(id);
  if(shortcut >= 0) ++appUses[shortcut];
}

void Model::removeApp()
{
  lockedApps.erase(dialog);
  for(auto& member : profiles.members)
    if(member.lastMedia == dialog) member.lastMedia = -1;
  if(profiles.guest.lastMedia == dialog) profiles.guest.lastMedia = -1;
  installed.erase(dialog);
  updates.erase(dialog);
  if(tab == Apps && row >= FirstShelf)
  {
    const auto shelves = rails();
    if(row > int(shelves.size()))
    {
      row = Shortcuts;
      col = 0;
    }
    else
      col = std::min(col, int(shelves[row - 1].size()) - 1);
  }
  action = 0;
}

void Model::showAppMenu(int id)
{
  appPopup      = {};
  appPopup.page = Page::Menu;
  appPopup.id   = id;
}

void Model::requestPin(int id, Task task)
{
  appPopup.page  = Page::Pin;
  appPopup.task  = task;
  appPopup.id    = id;
  appPopup.digit = 0;
  appPopup.input.clear();
  appPopup.error = false;
}

void Model::appPopupKey(const string& k, bool ok, bool back)
{
  auto&     p  = appPopup;
  const int dx = (k == "Right") - (k == "Left");
  const int dy = (k == "Down") - (k == "Up");
  if(p.page == Page::Menu)
  {
    if(back)
      p = {};
    else if(ok)
    {
      if(!p.selection)
        requestPin(p.id, lockedApps.count(p.id) ? Task::Unlock : Task::Lock);
      else
      {
        p.page   = Page::Reinstall;
        p.cancel = false;
      }
    }
    else
      p.selection = std::clamp(p.selection + dy, 0, 1);
    return;
  }
  if(p.page == Page::Done)
  {
    if(back || ok)
    {
      p = {};
      if(panel == Panel::Manage) option = std::min(option, std::max(0, int(options().size()) - 1));
    }
    return;
  }
  if(p.page == Page::Reinstall)
  {
    if(dx) p.cancel = dx > 0;
    if(back || (ok && p.cancel))
      p.page = Page::Menu;
    else if(ok)
    {
      if(lockedApps.count(p.id))
        requestPin(p.id, Task::Reinstall);
      else
      {
        updates.erase(p.id);
        p.page = Page::Done;
      }
    }
    return;
  }

  // Accept only the sample code. Raw digits are never used in scene text.
  if((k == "BackSpace" && !p.input.empty()) || k == "Delete" || (ok && p.digit == 9))
  {
    if(k == "Delete")
      p.input.clear();
    else if(!p.input.empty())
      p.input.pop_back();
    p.error = false;
    return;
  }
  if(back || (ok && p.digit == 11))
  {
    if(p.task == Task::Lock || p.task == Task::Unlock || p.task == Task::Reinstall)
    {
      p.input.clear();
      p.page = Page::Menu;
    }
    else
      p = {};
    return;
  }
  if(dx && p.digit % 3 + dx >= 0 && p.digit % 3 + dx < 3) p.digit += dx;
  if(dy && p.digit + 3 * dy >= 0 && p.digit + 3 * dy < 12) p.digit += 3 * dy;
  const string value = ok ? keypad[p.digit] : k;
  if(value.size() != 1 || value[0] < '0' || value[0] > '9') return;
  p.error = false;
  p.input += value;
  if(p.input.size() < 4) return;
  const bool accepted = p.input == demoPin;
  p.input.clear();
  if(!accepted)
  {
    p.error = true;
    return;
  }
  switch(p.task)
  {
    case Task::Parental:
      parental = !parental;
      break;
    case Task::Card:
      openItem(p.id);
      break;
    case Task::Lock:
      lockedApps.insert(p.id);
      break;
    case Task::Unlock:
      lockedApps.erase(p.id);
      break;
    case Task::Shortcut:
      useShortcut(true);
      break;
    case Task::Launch:
    case Task::Resume:
      launchApp(p.id);
      break;
    case Task::Remove:
      removeApp();
      break;
    case Task::Reinstall:
      updates.erase(p.id);
      p.page = Page::Done;
      return;
  }
  p = {};
}

void Screen::appOptions()
{
  const auto&  p    = m.appPopup;
  const bool parental = p.task == Task::Parental || p.task == Task::Card;
  const string name = parental ? "자녀 보호   ·   추천 행 상세 잠금 데모" :
                      p.task == Task::Shortcut ? apps[m.appOrder[m.col]] : m.itemTitle(p.id);
  if(p.page == Page::Menu)
  {
    box("appMenuShade", 0, 0, 1920, 1080, 0x01040a, 0, .62f);
    box("appMenu", 668, 306, 584, 468, 0x1c2636, 32);
    text("appMenuName", 712, 343, 496, 71, name, 35, white, true, true);
    pill("appLock", m.lockedApps.count(p.id) ? "잠금 해제" : "잠금", 711, 448, 498, 85, p.selection == 0);
    pill("appReinstall", "재설치", 711, 552, 498, 85, p.selection == 1);
    text("appMenuHelp", 696, 671, 528, 56, "↑ ↓ 선택     Enter 확인     Esc 닫기", 22, quiet, false, true);
    return;
  }
  if(p.page == Page::Reinstall || p.page == Page::Done)
  {
    const bool done = p.page == Page::Done;
    confirm(name, done ? "재설치가 완료되었습니다.   ·   데모" : "설정과 잠금을 유지하고 재설치할까요?",
            done ? "확인" : "재설치", p.cancel, done);
    return;
  }
  box("pinShade", 0, 0, 1920, 1080, 0x020511, 0, .79f);
  box("pinBox", 590, 126, 740, 828, 0x172132, 42);
  text("pinName", 646, 176, 628, 54, name, 27, blue, true, true);
  const string title = parental ? "데모 PIN 확인" : p.task == Task::Lock ? "앱 잠금" : p.task == Task::Unlock ? "잠금 해제"
                                                                                 : "잠긴 앱";
  text("pinTitle", 628, 227, 664, 78, title, 40, white, true, true);
  for(int i = 0; i < 4; ++i)
    box("pinDot" + to_string(i), 837 + i * 73, 330, 27, 27, i < int(p.input.size()) ? white : 0x465774, 14);
  text("pinHint", 608, 373, 704, 58, (p.error ? string("다시 입력하세요.    ") : string()) + "체험용 PIN    " + demoPin,
       24, p.error ? 0xffaa89 : quiet, true, true);
  for(int i = 0; i < 12; ++i)
    pill("pinKey" + to_string(i), keypad[i], 663 + i % 3 * 204, 460 + i / 3 * 95, 185, 78, p.digit == i,
         0x2d3e57, white, i == 9 || i == 11 ? 23 : 30);
  text("pinHelp", 630, 850, 660, 56, "숫자키 또는 방향키와 Enter     ·     Esc 취소", 22, quiet, false, true);
}
} // namespace TvHome
