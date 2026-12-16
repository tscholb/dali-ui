// SPDX-License-Identifier: Apache-2.0
#include "home-screen.h"

namespace TvHome
{
namespace
{
constexpr int         providerCount = 4;
constexpr const char* gameGenres[]      = {"표준", "스포츠", "레이싱", "RPG", "전략"};
constexpr const char* ratios[]      = {"16:9", "21:9", "32:9"};
} // namespace

string Model::mediaValue(int index) const
{
  const auto& user = viewer();
  switch(index)
  {
    case Preference:
      return user.preferredService < 0 ? "기본 추천" : apps[user.preferredService];
    case Continue:
      return to_string(user.continueServices.size()) + "개 서비스";
    case Later:
      return "보관함   " + to_string(user.saved.size());
    case Parental:
      return parental ? "잠금 켬" : "잠금 끔";
    case Sound:
      return user.previewSound ? "켜짐" : "꺼짐";
    default:
      return {};
  }
}

void Model::mediaChoices(std::vector<Choice>& choices) const
{
  if(col == Preference || col == Continue)
  {
    for(int i = col == Preference ? -1 : 0; i < providerCount; ++i)
    {
      const bool selected = col == Preference ? viewer().preferredService == i : viewer().continueServices.count(i) != 0;
      choices.push_back({string(i < 0 ? "기본 추천" : apps[i]) + (selected ? "        선택됨" : ""), i});
    }
  }
  else if(col == Parental)
    choices.push_back({string("추천 행 상세 잠금   ·   데모 PIN      ") + mediaValue(col)});
  else if(col == Sound)
    choices.push_back({string("미리보기 소리   ·   설정 데모      ") + mediaValue(col)});
}

void Model::mediaKey(const string& k, bool ok, bool back)
{
  if(back)
  {
    open(Panel::None);
    return;
  }
  const auto items = options();
  if(items.empty()) return;
  option = std::clamp(option + (k == "Down") - (k == "Up"), 0, int(items.size()) - 1);
  if(!ok) return;
  const int provider = items.at(option).id;
  auto&     user     = viewer();
  if(col == Preference)
    user.preferredService = provider;
  else if(col == Continue)
  {
    if(!user.continueServices.erase(provider)) user.continueServices.insert(provider);
  }
  else if(col == Parental)
    requestPin(-1, AppPopup::Task::Parental);
  else if(col == Sound)
    user.previewSound = !user.previewSound;
}

void Screen::mediaFooter()
{
  const bool  active = m.row == Model::MediaOptions;
  const float y      = active ? 593 : 697;
  text("mediaHeading", 86, y, 1010, 62, "미디어 옵션", 34, white, true);
  for(int i = 0; i < Model::MediaCount; ++i)
  {
    const string key   = "mediaOption" + to_string(i);
    const float  x     = 86 + i * 352;
    const bool   focus = active && m.col == i;
    auto         group = tile(focus, key, x, y + 90, 332, 154, 24);
    box(key, x, y + 90, 332, 154, focus ? white : 0x222a38, 24);
    text(key + "Name", x + 27, y + 109, 278, 57, mediaItems[i], 28, focus ? ink : white, true);
    text(key + "Value", x + 27, y + 171, 278, 49, m.mediaValue(i), 23, focus ? 0x305883 : quiet);
  }
  if(active)
    text("mediaKeys", 86, 918, 1650, 57, "← →   항목 선택          Enter   열기          ↑   콘텐츠로 돌아가기", 24, quiet);
}

bool Model::gameSource() const
{
  return !help && !multi.active() && panel == Panel::Inputs && devices.page == InputPage::Preview &&
         option >= 1 && option <= 3 && (devices.names[option] == 2 || devices.names[option] == 3);
}

bool Model::gameBarAvailable() const
{
  return gameSource() && settings.values[8] != 0;
}

void Model::barKey(const string& k, bool ok, bool back)
{
  auto& bar = gameBar;
  if(k == "F6" || back)
  {
    bar.open  = !back && !bar.open && gameBarAvailable();
    bar.focus = 0;
    return;
  }
  const bool pc = devices.names[option] == 3;
  const int  dx = (k == "Right") - (k == "Left");
  bar.focus     = std::clamp(bar.focus + dx, 0, 2);
  if(!pc && bar.focus == 1) bar.focus += dx;
  const int change = ok || k == "Up" ? 1 : k == "Down" ? -1
                                                       : 0;
  if(!change) return;
  auto cycle = [change](int& current, int count)
  { current = (current + change + count) % count; };
  if(bar.focus == 0)
    cycle(bar.genre, std::size(gameGenres));
  else if(bar.focus == 1 && pc)
    cycle(bar.ratio, std::size(ratios));
  else if(bar.focus == 2)
  {
    settings.selected = 4;
    settings.adjust(change);
  }
}

void Screen::gameBar()
{
  const auto&  bar      = m.gameBar;
  const bool   pc       = m.devices.names[m.option] == 3;
  const char*  labels[] = {"게임 장르", "화면 비율", "소리 출력"};
  const string values[] = {gameGenres[bar.genre], pc ? ratios[bar.ratio] : "16:9    ·    PC 전용", m.settings.value(4)};
  box("barPanel", 84, 656, 1752, 372, 0x101923, 37, .97f);
  text("barHeading", 137, 692, 465, 64, "게임 바", 38, white, true);
  text("barLabel", 339, 698, 345, 52, string(ports[m.option]) + "    /    신호 예시", 23, blue, true);
  text("barSignal", 730, 699, 1040, 52, "3840 × 2160       60 FPS       HDR   켜짐       VRR   꺼짐", 24, quiet, true, true);
  for(int i = 0; i < 3; ++i)
  {
    const bool   focus    = i == bar.focus;
    const string key      = "barControl" + to_string(i);
    const float  x        = 135 + i * 556;
    const bool   disabled = i == 1 && !pc;
    box(key, x, 782, 534, 128, focus ? white : 0x253141, 22);
    text(key + "Name", x + 31, 796, 470, 43, labels[i], 21, focus ? 0x315585 : quiet);
    text(key + "Value", x + 31, 840, 470, 52, values[i], 28, focus ? ink : disabled ? quiet
                                                                                    : white,
         true);
  }
  text("barHint", 139, 937, 1644, 55, "← →   이동        ↑ ↓ 또는 Enter   변경        Esc   닫기                 데모 설정과 예시 신호입니다.", 22, quiet);
}
} // namespace TvHome
