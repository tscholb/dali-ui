// SPDX-License-Identifier: Apache-2.0
#include "home-screen.h"

namespace TvHome
{
void Screen::drawPanel()
{
  switch(m.panel)
  {
    case Panel::Profile:
      profilePanel();
      break;
    case Panel::Inputs:
      inputPanel();
      break;
    case Panel::Settings:
      settingsPanel();
      break;
    case Panel::Search:
      searchPanel();
      break;
    case Panel::Guide:
      programmeGuide();
      break;
    case Panel::ArtLibrary:
      artLibrary();
      break;
    case Panel::Gallery:
      if(m.artDetails)
        artDetail();
      else
        viewer();
      break;
    case Panel::Service:
      servicePanel();
      break;
    case Panel::Credits:
      box("creditShade", 0, 0, 1920, 1080, ink, 0, .78f);
      box("creditPanel", 475, 329, 970, 422, 0x202732, 38);
      text("creditTitle", 536, 382, 846, 80, "저작권", 42, white, true);
      text("creditBody", 536, 489, 846, 60, "NOVA TV 홈 샘플 코드   ·   Apache License 2.0", 28);
      text("creditHint", 536, 554, 846, 52, "외부 이미지에는 각 저작권자의 이용 조건이 적용됩니다.", 23, quiet);
      pill("creditOk", "확인", 850, 634, 220, 65, true);
      break;
    default:
      panel();
      break;
  }
}

void Screen::programmeGuide()
{
  const int id = m.programme(m.option, m.slot);
  box("guideBase", 0, 0, 1920, 1080, 0x0c141f);
  text("guideHeader", 83, 46, 920, 78, "채널 편성표", 49, white, true);
  text("guideTime", 1380, 52, 444, 69, "오늘    20:12     ·     예시 편성", 26, quiet, false, true);
  const auto& preview = lib.get(m.large(id));
  // Reuse a full-size request already made by the page underneath the guide.
  const bool reduce = m.fitGuide && !m.fit && std::none_of(elements.begin(), elements.end(), [&](const Element& e)
  {
    return e.kind == Kind::Image && e.content == preview.path && e.desiredW == preview.w && e.desiredH == preview.h;
  });
  resource("epgPreview", preview.id, 84, 156, 438, 246, 22, reduce ? Sizing::Fit : Sizing::Default);
  text("epgStation", 570, 167, 1050, 55, string(channels[m.option]) + "     /     " + hours[m.slot], 26, blue, true);
  text("epgTitle", 566, 221, 1250, 88, m.itemTitle(id), 54, white, true);
  text("epgHint", 570, 319, 1300, 50, !m.slot ? "현재 방송 중     ·     Enter 시청하기" : m.reservations.count(m.option * 4 + m.slot) ? "시청 예약됨     ·     Enter 예약 취소"
                                                                                                                                      : "방송 예정     ·     Enter 시청 예약",
       26);
  text("epgCount", 86, 429, 300, 61, "시청 예약   " + to_string(m.reservations.size()), 23, quiet, true);
  for(int j = 0; j < 4; ++j) text("time" + to_string(j), 416 + j * 358, 429, 345, 61, hours[j], 23, !j ? blue : quiet, true);
  for(int i = 0; i < 6; ++i)
  {
    const float y = 502 + 78 * i;
    string      k = "ch" + to_string(i);
    text(k, 85, y, 295, 68, to_string(101 + i) + "    " + channels[i], 24, m.option == i ? white : quiet, true);
    for(int j = 0; j < 4; ++j)
    {
      const bool hot = i == m.option && j == m.slot;
      string     key = k + "." + to_string(j);
      float      x   = 399 + j * 358;
      box(key, x, y, 347, 68, hot ? white : j ? 0x1c2a3b
                                              : 0x203d56,
          13);
      text(key + "Title", x + 17, y, 285, 68, m.itemTitle(m.programme(i, j)), 23, hot ? ink : white, hot);
      if(m.reservations.count(i * 4 + j)) icon(key + "Clock", "clock", x + 296, y + 20, 28, hot ? ink : blue);
      if(!j) box(key + "Progress", x + 10, y + 62, 132, 4, 0x23aeee, 2);
    }
  }
  text("epgFooter", 86, 990, 1640, 52, "방향키 이동      ·      Enter 선택      ·      길게 누르기 또는 F2 상세 정보      ·      F4 채널 목록      ·      Esc 돌아가기", 23, quiet);
  if(m.guidePopup != GuidePopup::None)
  {
    const bool info = m.guidePopup == GuidePopup::Details;
    const bool scheduled = m.reservations.count(m.option * 4 + m.slot);
    const string action = scheduled ? "예약 취소" : "시청 예약";
    const string status = !m.slot ? "현재 방송 중" : scheduled ? "예약됨" : "방송 예정";
    const string meta = string(channels[m.option]) + "     ·     오늘 " + hours[m.slot] + "     ·     " + status;
    confirm(m.itemTitle(id), meta, info ? "닫기" : action, m.cancelGuide, info);
  }
}

void Screen::confirm(const string& title, const string& description, const string& action, bool cancel, bool dismissOnly)
{
  box("confirmShade", 0, 0, 1920, 1080, 0x03070f, 0, .72f);
  box("confirmBody", 558, 355, 804, 370, 0x202b3b, 35);
  text("confirmTitle", 590, 406, 740, 74, title, 37, white, true, true);
  text("confirmInfo", 590, 491, 740, 52, description, 24, quiet, false, true);
  pill("confirmAction", action, dismissOnly ? 804 : 631, 591, 312, 76, dismissOnly || !cancel, 0x354257);
  if(!dismissOnly) pill("confirmBack", "돌아가기", 977, 591, 312, 76, cancel, 0x354257);
}

void Screen::viewer()
{
  const bool gallery = m.panel == Panel::Gallery;
  box("fullBody", 0, 0, 1920, 1080, 0x050708);
  if(gallery && m.gallery.empty())
  {
    icon("emptyHeart", "heart", 915, 392, 90, blue);
    text("emptyBody", 200, 503, 1520, 76, "작품을 감상하며 Enter를 눌러 즐겨찾기에 추가해 보세요.", 33, white, true, true);
    text("emptyBack", 200, 610, 1520, 42, "Esc    돌아가기", 24, quiet, false, true);
    return;
  }
  const int id = gallery ? m.gallery.at(m.option) : m.dialog;
  if(gallery)
  {
    artPhoto(id);
    if(m.matEditing) return;
  }
  else resource("fullPicture", m.large(id), 0, 0, 1920, 1080);
  fade("fullShade", 0, 705, 1920, 375, {false, 0, 1, 0, .96f});
  string label = gallery ? "N O V A    A R T     /     " + to_string(m.option + 1) + "  /  " + to_string(m.gallery.size()) : m.tab == Game && m.panel == Panel::None && lib.get(id).format != "J420" ? "GAME     /     미리보기"
                                                                                                                                                                     : "ON AIR     /     방송 미리보기";
  text("fullStatus", 87, 834, 1400, 52, label, 24, 0xa4d8ff, true);
  text("fullTitle", 83, 890, 1015, 95, m.itemTitle(id), 53, white, true);
  if(gallery)
  {
    text("matTip", 88, 988, 740, 49, "↑    작품 테두리 설정", 22, quiet);
    icon("artFav", "heart", 1044, 917, 36, m.viewer().favourites.count(id) ? 0xff6891 : white);
    text("fullFav", 1100, 904, 730, 65, m.viewer().favourites.count(id) ? "Enter   즐겨찾기 해제" : "Enter   즐겨찾기 추가", 25, white, true);
    text("fullKey", 1046, 970, 834, 55, m.gallery.size() > 1 ? string("좌우   작품 이동       F2   ") + (m.slideshow ? "일시 정지" : "슬라이드 쇼") + "       Esc   닫기" : "Esc   닫기", 22, quiet);
  }
  else if(m.channelAvailable())
    text("fullKey", 1230, 901, 620, 66, "F3 편성표     ·     F4 채널 목록     ·     Esc 닫기", 23, quiet);
  else
    text("fullKey", 1466, 901, 386, 66, "정지 이미지     ·     Esc    닫기", 23, quiet);
}

void Screen::appDetail()
{
  const int  id        = m.dialog;
  const bool installed = m.installed.count(id);
  box("appMask", 0, 0, 1920, 1080, 0x030916, 0, .86f);
  box("product", 324, 225, 1272, 630, 0x172738, 32);
  resource("productLogo", id, 392, 327, 444, 256, 26);
  text("productType", 901, 309, 610, 53, "NOVA    /    앱 상세 정보", 22, blue, true);
  text("productTitle", 897, 366, 630, 100, m.itemTitle(id), 65, white, true);
  text("productState", 901, 479, 630, 62, m.playing ? "앱 미리보기" : m.updates.count(id) ? "새 버전을 사용할 수 있어요."
                                                                    : installed           ? "설치된 앱     ·     최신 버전"
                                                                                          : "엔터테인먼트     ·     무료",
       25, quiet);
  if(m.playing)
  {
    for(int i = 0; i < 4; ++i)
    {
      const auto& items = lib.sections[ForYou];
      resource("sample" + to_string(i), items[(id + i) % items.size()], 390 + i * 293, 620, 267, 149, 13);
    }
  }
  else
  {
    pill("install", !installed ? "설치" : m.updates.count(id) ? "업데이트"
                                                              : "열기",
         391, 638, 258, 75, m.action == 0);
    if(installed)
    {
      pill("remove", "삭제", 667, 638, 222, 75, m.action == 1, 0x34475e);
      pill("manageApp", "더보기", 907, 638, 222, 75, m.action == 2, 0x34475e);
      if(m.lockedApps.count(id)) pill("appLockStatus", "잠금", 1334, 312, 141, 56, false, 0x254677, white, 22);
    }
    text("installTip", 392, 743, 910, 60, installed ? "↓ 또는 F2    잠금 설정 · 재설치" : "샘플에서만 설치 상태가 바뀝니다.", 22, quiet);
  }
  text("productBack", 1258, 766, 290, 60, "Esc    돌아가기", 23, quiet, false, true);
}

namespace
{
constexpr unsigned panelInk = 0x131419, cell = 0x2b2c32, muted = 0xbfc1c8;
constexpr float    panelX = 78, panelY = 158, panelW = 514, panelH = 720;
} //namespace
void Screen::searchPanel()
{
  const bool  inSettings = m.panel == Panel::Settings;
  const auto& s          = m.search;
  const auto  results    = m.options();
  const int   count      = int(results.size());
  const bool  recent     = inSettings && s.input.empty() && !m.settings.history.empty();
  const bool  adjusting  = inSettings && m.settings.page == SettingsPage::Adjust;
  const int   first      = std::max(0, s.result - 4);
  box("searchBg", 0, 0, 1920, 1080, 0x050509, 0, .35f);
  box("keyPanel", panelX, panelY, panelW, panelH, panelInk, 32, .98f);
  text("searchHeader", 112, 175, 428, 62, inSettings ? "‹    설정 검색" : "‹    통합 검색", 30, white, true);
  box("searchField", 104, 250, 462, 68, white, 34);
  icon("searchGlyph", "search", 127, 270, 28, ink);
  text("entry", 170, 250, 378, 68, s.input.empty() ? inSettings ? "설정을 검색하세요" : "영화, 방송, 채널, 앱 검색" : s.query() + "│", 20, s.input.empty() ? 0x5c6065 : ink);
  text("resultsTitle", 120, 336, 290, 48, recent ? "최근 검색" : !s.input.empty() ? "검색 결과"
                                                               : inSettings       ? "추천 설정"
                                                                                  : "추천 콘텐츠",
       21, muted, true);
  text("resultsCount", 428, 336, 133, 48, count ? to_string(std::max(0, s.result) + 1) + " / " + to_string(count) : "0건", 19, muted, false, true);
  if(!count) text("noResults", 112, 460, 438, 60, "검색 결과가 없습니다.", 24, muted, false, true);
  for(int i = first; i < std::min(first + 5, count); ++i)
  {
    const auto&  result = results[i];
    const string key    = "result" + to_string(i);
    const float  y      = 395 + (i - first) * 80;
    const bool   hot    = s.result == i;
    box(key + "Base", 105, y, 460, 74, hot ? white : cell, 16);
    if(inSettings)
      icon(key, recent ? "clock" : controlIcons[result.id], 127, y + 22, 30, hot ? ink : muted);
    else
      resource(key, result.id, 118, y + 10, 94, 54, 9);
    const float x = inSettings ? 179 : 230;
    text(key + "Title", x, y + 3, 298, 39, result.label, 23, hot ? ink : white, true);
    text(key + "Group", x, y + 38, 294, 30, inSettings ? m.settings.value(result.id) : result.group, 17, hot ? 0x52565a : muted);
    if(recent) text(key + "Delete", 508, y, 42, 74, "×", 26, hot ? ink : muted, false, true);
  }
  text("searchHint", 101, 805, 465, 48, s.result < 0 ? "F2   결과 보기     ·     초성 검색 지원" : recent ? "Delete   기록 삭제     ·     →   키보드"
                                                                                                          : "Enter   선택     ·     →   키보드",
       20, muted, false, true);
  if(adjusting)
  {
    settingOptions(612, 395 + (s.result - first) * 80);
    return;
  }
  keyboard(s, 606, 250, "검색");
}

void Screen::keyboard(const Search& s, float left, float top, const string& submit)
{
  box("keyboard", left, top, 760, 460, panelInk, 30, .96f);
  for(int i = 0; i <= Search::LastKey; ++i)
  {
    const string key = "key" + to_string(i);
    const float  x = left + 24 + i % Search::Columns * 103, y = top + 24 + i / Search::Columns * 84;
    const bool   hot   = s.result < 0 && s.pos == i;
    const bool   mode  = i >= 26 && i < 30 && i - 26 == s.layout;
    const float  width = i == Search::LastKey ? 198 : 95;
    box(key, x, y, width, 75, hot ? white : i == Search::LastKey ? 0x2168ce
                                          : mode                 ? 0x374a66
                                                                 : cell,
        13);
    text(key + "Letter", x, y, width, 75, i == Search::LastKey ? submit : s.keyLabel(i), i >= 26 ? 21 : 29, hot ? ink : white, true, true);
  }
}

void Screen::settingOptions(float x, float y)
{
  const auto& s       = m.settings;
  const int   id      = s.selected;
  const auto& choices = s.choices();
  const float height  = id == 1 ? 246 : 149 + 67 * choices.size();
  y                   = std::min(y, 1000.f - height);
  box("adjustBox", x, y, 474, height, 0x272b35, 32);
  text("adjustTitle", x + 34, y + 20, 320, 62, controls[id], 30, white, true);
  if(id == 1)
  {
    text("adjustValue", x + 365, y + 20, 76, 62, s.value(id), 30, blue, true, true);
    box("brightnessTrack", x + 40, y + 122, 394, 8, 0x515a69, 4);
    const float length = 394.f * s.values[id] / 20;
    if(length > 0) box("brightnessValue", x + 40, y + 122, length, 8, blue, 4);
    box("brightnessThumb", x + 28 + length, y + 114, 24, 24, white, 12);
  }
  else
  {
    for(int i = 0; i < int(choices.size()); ++i)
    {
      const string key    = "mode" + to_string(i);
      const bool   active = s.values[id] == i;
      const float  top    = y + 87 + i * 67;
      if(active)
      {
        box(key + "Focus", x + 18, top, 438, 61, white, 30);
        icon("adjustCheck", "check", x + 391, top + 16, 29, 0x1663bb);
      }
      text(key, x + 43, top, 338, 61, choices[i], 24, active ? ink : white, active);
    }
  }
  text("adjustHint", x + 22, y + height - 56, 430, 39, id == 1 ? "좌우로 밝기 조절     ·     Enter 완료" : "상하로 선택     ·     Enter 완료", 20, quiet, false, true);
}

void Screen::allSettings()
{
  const auto& s         = m.settings;
  const bool  adjusting = s.page == SettingsPage::Adjust;
  const auto& group     = settingsGroups[s.category];
  box("settingsBody", panelX, panelY, panelW, panelH, panelInk, 32, .97f);
  if(s.item < 0)
  {
    box("account", 101, 181, 468, 119, cell, 22);
    text("accountName", 128, 193, 306, 55, m.viewer().label(), 29, white, true);
    text("accountLabel", 128, 247, 306, 36, "내 프로필", 21, muted);
    avatar("accountPhoto", m.viewer().avatar, 468, 199, 82);
    const bool search = s.shortcut == 0;
    box("settingsSearch", 102, 321, 68, 68, search ? white : cell, 34);
    icon("settingsSearchIcon", "search", 120, 339, 32, search ? ink : white);
    pill("pictureLink", controls[2], 181, 321, 188, 68, s.shortcut == 1, cell, white, 22);
    pill("soundLink", controls[3], 380, 321, 188, 68, s.shortcut == 2, cell, white, 22);
    constexpr unsigned colors[] = {0xee467e, 0x9067e9, 0x299de1, 0xe6a527, 0x32b77f, 0x3874ca};
    static_assert(std::size(colors) == std::size(settingsGroups));
    const int first = std::max(0, s.category - 4);
    for(int i = first; i < std::min(first + 5, int(std::size(settingsGroups))); ++i)
    {
      const auto&  category = settingsGroups[i];
      const string key      = "category" + to_string(i);
      const float  y        = 413 + (i - first) * 88;
      const bool   hot      = i == s.category && s.shortcut < 0;
      box(key, 102, y, 466, 81, hot ? white : cell, 17);
      box(key + "Disc", 123, y + 16, 49, 49, colors[i], 25);
      icon(key + "Icon", category.icon, 134, y + 27, 27);
      text(key + "Name", 194, y, 302, 81, category.title, 25, hot ? ink : white, hot);
      text(key + "Arrow", 500, y, 61, 81, "›", 30, hot ? ink : muted, false, true);
    }
    box("categoryScroll", 578, 420 + 81 * first, 4, 336, 0xacafb6, 2);
    if(adjusting) settingOptions(607, 321);
    return;
  }
  text("groupTitle", 112, 181, 431, 68, "‹    " + string(group.title), 31, white, true);
  if(group.items.empty())
  {
    text("supportTitle", 119, 295, 424, 62, "NOVA TV 홈", 30, white, true);
    text("supportNote", 119, 375, 424, 56, "공개 자료를 참고한 가상 TV입니다.", 22, muted);
    pill("supportHelp", "TV 홈 가이드", 112, 493, 444, 72, true);
    return;
  }
  for(int i = 0; i < int(group.items.size()); ++i)
  {
    const int    id  = group.items[i];
    const string key = "full" + to_string(id);
    const float  y   = 272 + i * 103;
    const bool   hot = i == s.item;
    box(key, 101, y, 468, 95, hot ? white : cell, 20);
    text(key + "Name", 128, y, 178, 95, id == 5 ? "블루투스 기기" : controls[id], 23, hot ? ink : white, true);
    if(id == 12)
    {
      const bool enabled = s.values[id];
      box(key + "Switch", 462, y + 29, 74, 37, enabled ? 0x2673ee : 0x787b82, 19);
      box(key + "Knob", 466 + (enabled ? 37 : 0), y + 33, 29, 29, white, 15);
    }
    else
    {
      text(key + "Value", 308, y, 207, 95, id == 5 && s.connected >= 0 ? "연결됨" : s.value(id), 20, hot ? 0x2357a0 : muted, false, true);
      text(key + "Arrow", 508, y, 48, 95, "›", 30, hot ? ink : muted, false, true);
    }
  }
  const float y = 272 + s.item * 103;
  if(adjusting)
    settingOptions(609, y);
  else
  {
    box("settingTip", 610, y + 5, 487, 85, 0x090a0d, 18, .96f);
    text("settingHint", 632, y + 5, 445, 85, tips[group.items[s.item]], 21);
  }
}

void Screen::bluetoothPanel()
{
  const auto& s = m.settings;
  box("bluetoothBody", 78, 148, 610, 688, panelInk, 32, .99f);
  text("bluetoothTitle", 115, 184, 532, 70, "‹    블루투스 기기", 33, white, true);
  text("bluetoothHelp", 118, 263, 522, 54, "연결할 기기를 선택하세요.", 23, quiet);
  for(int i = 0; i < int(std::size(bluetoothDevices)); ++i)
  {
    const string key = "bt" + to_string(i);
    const float y = 347 + 115 * i;
    const bool hot = s.device == i;
    box(key, 103, y, 558, 99, hot ? white : cell, 20);
    icon(key + "Icon", "bluetooth", 134, y + 33, 33, hot ? ink : white);
    text(key + "Name", 189, y, 271, 99, bluetoothDevices[i], 25, hot ? ink : white, true);
    text(key + "Status", 464, y, 165, 99, s.connected == i ? "연결됨" : "연결 가능", 21, hot ? 0x2357a0 : quiet, false, true);
  }
  text("bluetoothNote", 118, 731, 527, 51, "실제 기기에 연결하지 않는 체험 화면입니다.", 21, quiet);
  if(s.confirming)
  {
    const bool disconnect = s.connected == s.device;
    confirm(bluetoothDevices[s.device], disconnect ? "기기 연결을 해제할까요?" :
            s.connected >= 0 ? "연결된 기기를 이 기기로 바꿀까요?" : "이 기기에 연결할까요?",
            disconnect ? "연결 해제" : "페어링 및 연결", s.cancel);
  }
}

void Screen::settingsPanel()
{
  if(m.settings.page == SettingsPage::Bluetooth)
  {
    bluetoothPanel();
    return;
  }
  using Focus      = Settings::Focus;
  const auto& s    = m.settings;
  const auto  page = s.page == SettingsPage::Adjust ? s.origin : s.page;
  if(page == SettingsPage::Search)
  {
    searchPanel();
    return;
  }
  if(page == SettingsPage::All)
  {
    allSettings();
    return;
  }
  const bool  preview   = page == SettingsPage::Preview;
  const bool  editing   = page == SettingsPage::Reorder;
  const auto& order     = editing ? s.draft : s.order;
  const int   rowsShown = editing ? 3 : s.expanded && !preview ? 4
                                                               : 2;
  const int   firstRow  = editing ? std::max(0, m.option / Settings::Columns - rowsShown + 1) : 0;
  const float top       = 116;
  const float height    = 207 + rowsShown * 144 + (editing ? 62 : 0);
  // Keep the home visible, with only the circle behind the focused icon lit.
  box("settingsBody", panelX, top, panelW, height, panelInk, 34, .965f);
  if(editing)
    text("editTitle", 113, top + 11, 420, 60, "빠른 설정 편집", 25, white, true);
  else
  {
    pill("multiQuick", "멀티뷰", 103, top + 12, 164, 54, !preview && s.focus == Focus::Tools && s.button == -1, 0x353e52, white, 22);
    for(int i = 0; i < 2; ++i)
    {
      const float  x   = 450 + i * 62;
      const string key = i ? "editSettings" : "alerts";
      const bool   hot = !preview && s.focus == Focus::Tools && s.button == i;
      box(key, x, top + 12, 54, 54, white, 27, hot ? 1 : 0);
      icon(key + "Icon", i ? "edit" : "bell", x + 12, top + 24, 30, hot ? ink : white);
      if(!i && !m.reservations.empty()) box("alertsDot", x + 37, top + 21, 10, 10, 0xff5571, 5);
    }
  }
  for(int i = 0; i < 2; ++i)
  {
    const int    id  = i ? 5 : 6;
    const string key = i ? "bluetooth" : "network";
    const float  x   = 100 + i * 240;
    const bool   hot = !preview && s.focus == Focus::Status && s.button == i;
    box(key, x, top + 79, 230, 75, hot ? white : 0x34353b, 21, hot ? 1 : .88f);
    icon(key + "Icon", controlIcons[id], x + 19, top + 99, 35, hot ? ink : white);
    text(key + "Label", x + 67, top + 79, 159, 75, i ? "블루투스" : s.value(6), 21, hot ? ink : white, true);
    if(i && s.values[5]) box("pairedDot", x + 199, top + 112, 9, 9, 0x50cc97, 5);
  }
  for(int i = firstRow * Settings::Columns; i < (firstRow + rowsShown) * Settings::Columns; ++i)
  {
    const int    id  = order[i];
    const string key = "control" + to_string(id);
    const float  cx  = 179 + i % Settings::Columns * 156;
    const float  y   = top + 177 + (i / Settings::Columns - firstRow) * 144;
    const bool   hot = !preview && s.focus == Focus::Grid && m.option == i;
    if(i == s.moving) box(key + "Move", cx - 48, y - 5, 96, 96, blue, 48);
    box(key, cx - 43, y, 86, 86, hot ? white : 0x3c3d44, 43, hot ? 1 : .94f);
    icon(key + "Icon", controlIcons[id], cx - 21, y + 22, 42, hot ? ink : white);
    text(key + "Name", cx - 77, y + 88, 154, 41, controls[id], 21, white, hot, true);
  }
  if(editing)
  {
    pill("resetSettings", "초기화", 102, top + height - 86, 224, 62, s.focus == Focus::Footer && !s.button, cell);
    pill("doneSettings", "완료", 342, top + height - 86, 224, 62, s.focus == Focus::Footer && s.button, cell);
    box("editTip", 609, top + 184, 386, 77, 0x090a0d, 18, .97f);
    text("editTipText", 630, top + 184, 346, 77, s.moving < 0 ? "옮길 항목을 선택하세요." : "바꿀 위치를 선택하세요.", 22);
  }
  else if(rowsShown == 2)
    text("expand", 300, top + height - 51, 70, 48, "⌄", 32, muted, false, true);
  if(s.page == SettingsPage::Adjust)
    settingOptions(610, top + (s.focus == Focus::Status ? 79 : 177 + (m.option / Settings::Columns) * 144));
  if(page == SettingsPage::Alerts)
  {
    box("alertBody", 610, top, 434, 182, panelInk, 28, .98f);
    text("alertTitle", 645, top + 17, 365, 62, "알림", 29, white, true);
    text("alertCount", 645, top + 85, 365, 60, m.reservations.empty() ? "예약한 프로그램이 없어요." : "시청 예약    " + to_string(m.reservations.size()) + "건", 24, muted);
  }
}

void Screen::inputPanel()
{
  const auto&  d     = m.devices;
  if(d.page == InputPage::UsbList || d.page == InputPage::UsbViewer)
  {
    usbPanel();
    return;
  }
  const int    index = m.option;
  const string name  = deviceNames[d.names[index]];
  if(d.page == InputPage::Preview)
  {
    const char* sourceTips[] = {"안테나 신호 미리보기", "외부 영상 미리보기", "게임 화면 미리보기", "데스크톱 미리보기", "USB 미디어 미리보기", "조명과 연결 기기를 확인하세요.", "모바일 기기에서 화면 공유를 선택하세요.", "케이블을 연결하고 해당 HDMI 포트를 선택하세요."};
    const int   source       = d.names[index];
    box("sourceBase", 0, 0, 1920, 1080, ink);
    if(source < 5 || source >= 8)
      resource("signal", m.large(m.inputImage(index)), 0, 0, 1920, 1080);
    else
      icon("sourceBigIcon", deviceIcons[source], 864, 294, 192, blue);
    fade("sourceShade", 0, 510, 1920, 570, {false, 0, 1, 0, .95f});
    if(m.gameBar.open)
    {
      gameBar();
      return;
    }
    if(m.gameSource())
      text("gameBarHint", 92, 640, 1660, 60,
           m.gameBarAvailable() ? "F6 또는 재생/일시정지 길게 누르기    ·    게임 바" : "게임 바    ·    빠른 설정에서 게임 모드를 켜세요", 24, white, true);
    text("sourceBrand", 92, 722, 1600, 62, string(ports[index]) + "    /    NOVA", 26, blue, true);
    text("sourceTitle", 88, 782, 1680, 99, name, 64, white, true);
    text("sourceMessage", 91, 905, 1670, 63, string(sourceTips[source < 8 ? source : 1]) + "     ·     데모     ·     Esc 돌아가기", 27, white);
    return;
  }
  const bool edit   = d.page == InputPage::Rename;
  const bool remote = d.page == InputPage::Remote;
  if(edit || remote)
  {
    box("devicesMask", 0, 0, 1920, 1080, 0x050509, 0, .55f);
    box("editDevice", 78, 150, 467, 696, panelInk, 30, .99f);
    text("editDeviceTitle", 109, 172, 415, 63, edit ? "‹    기기 유형 편집" : "‹    통합 리모컨 설정", 28, white, true);
    icon("renameIcon", deviceIcons[edit ? m.slot : d.names[index]], 266, 257, 90);
    text("contextPort", 106, 352, 412, 55, ports[index], 23, muted, true, true);
    if(remote)
    {
      text("remoteName", 109, 459, 404, 63, name, 28, white, true, true);
      text("remoteState", 109, 529, 404, 58, d.paired.count(index) ? "통합 리모컨 연결됨" : "통합 리모컨 연결 안 됨", 22, muted, false, true);
      pill("pair", d.paired.count(index) ? "연결 해제" : "연결", 124, 690, 375, 76, true);
      return;
    }
    const int first = std::clamp(m.slot - 2, 0, int(std::size(deviceNames)) - 5);
    for(int i = first; i < first + 5; ++i)
    {
      const float  y   = 423 + (i - first) * 78;
      const string key = "deviceType" + to_string(i);
      const bool   hot = i == m.slot;
      box(key, 104, y, 411, 72, hot ? white : cell, 15);
      text(key + "Label", 133, y, 303, 72, deviceNames[i], 23, hot ? ink : white, hot);
      if(i == d.names[index]) icon("deviceCheck", "check", 459, y + 22, 28, hot ? 0x176fd1 : blue);
    }
    box("deviceTypeScroll", 527, 425 + first * 38, 4, 185, muted, 2);
    return;
  }
  const int first = std::max(0, index / 2 - 2) * 2;
  box("devicesBody", 78, 152, 466, 631, panelInk, 30, .95f);
  box("devicesEdge", 92, 166, 438, 602, 0x65666c, 22);
  box("devicesGrid", 93, 167, 436, 600, panelInk, 21);
  for(int i = first; i < first + 6; ++i)
  {
    const string key = "input" + to_string(i);
    const float  x = 104 + (i % 2) * 212, y = 178 + (i - first) / 2 * 196;
    const bool   hot    = index == i;
    const bool   pinned = std::find(d.pinned.begin(), d.pinned.end(), i) != d.pinned.end();
    box(key, x, y, 201, 186, hot ? white : cell, 18);
    icon(key + "Icon", deviceIcons[d.names[i]], x + 21, y + 20, 43, hot ? ink : white);
    if(i == d.active || pinned) icon(key + "Flag", pinned ? "bookmark" : "check", x + 154, y + 21, 26, hot ? 0x176fd1 : blue);
    text(key + "Port", x + 19, y + 93, 173, 36, ports[i], 18, hot ? 0x53565e : muted);
    text(key + "Name", x + 18, y + 124, 174, 48, deviceNames[d.names[i]], 22, hot ? ink : white, true);
  }
  box("deviceScroll", 535, 182 + first * 76, 4, 416, muted, 2);
  if(d.page != InputPage::Actions) return;
  box("contextMask", 0, 0, 1920, 1080, 0x010207, 0, .43f);
  const float x = 276 + (index % 2) * 212, y = 176 + (index - first) / 2 * 196;
  box("contextBody", x, y, 335, 239, panelInk, 24, .99f);
  const bool  pinned   = std::find(d.pinned.begin(), d.pinned.end(), index) != d.pinned.end();
  const char* labels[] = {pinned ? "홈에서 삭제" : "홈에 추가", "이름과 아이콘 편집", "통합 리모컨 설정"};
  for(int j = 0; j < 3; ++j)
    pill("deviceOption" + to_string(j), labels[j], x + 13, y + 13 + 73 * j, 309, 66, d.action == j, cell, white, 22);
}
} // namespace TvHome
