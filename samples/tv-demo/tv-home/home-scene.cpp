// SPDX-License-Identifier: Apache-2.0
#include "home-screen.h"

namespace TvHome
{
void Screen::navigation()
{
  const int   active  = m.row == Model::Navigation ? m.col : -10;
  const char* tools[] = {"내 프로필", "통합 검색", "연결 기기", "설정"};
  if(active >= -4 && active < 0)
  {
    float x = 100 + 70 * (active + 4);
    box("toolFocus", x - 30, 36, 60, 60, 0x36679d, 30);
    if(m.panel != Panel::Settings) text("toolName", x - 75, 100, 150, 38, tools[active + 4], 20, white, true, true);
  }
  avatar("avatar", m.viewer().avatar, 76, 43, 46);
  glyph("search", 154, 50, 32);
  glyph("inputs", 222, 50, 32);
  glyph("gear", 290, 50, 32);

  box("navOutline", 708, 26, 586, 80, 0x8792a0, 40, .56f);
  box("navBar", 709, 27, 584, 78, 0x101116, 39, .94f);
  box("companionHalo", 622, 27, 78, 78, 0x488aff, 39, .28f);
  box("companionButton", 627, 32, 68, 68, m.companion ? white : 0x185dc8, 34);
  text("sparkle", 634, 28, 51, 74, "✦", 46, m.companion ? 0x185dc8 : white, false, true);
  text("sparkleSmall", 668, 33, 24, 34, "✦", 19, m.companion ? 0x185dc8 : white, false, true);
  const char*    names[]   = {"추천", "아트", "라이브", "게임", "데일리", "앱"};
  const char*    symbols[] = {"home", "art", "live", "game", "daily", "apps"};
  const unsigned colors[]  = {0x1668e8, 0xa33a87, 0xd62c55, 0x663abc, 0x098965, 0x2467b5};
  for(int i = 0; i < SectionCount; ++i)
  {
    const float cx = 761 + i * 96;
    if(m.tab == i) box("tabSelected", cx - 39, 34, 78, 64, white, 32);
    glyph(symbols[i], cx - 17, 49, 34, m.tab == i ? colors[i] : 0xe5e6eb);
    if(!m.companion && active == i)
      text("tabName", cx - 86, 109, 172, 41, names[i], 22, white, true, true);
  }
  if(m.companion) text("companionName", 533, 109, 256, 41, "NOVA 추천", 22, white, true, true);
  box("utilityBar", 1645, 40, 199, 53, 0x0b111c, 27, .78f);
  if(active == SectionCount)
  {
    box("savedFocus", 1646, 40, 64, 53, 0x36679d, 27);
    text("savedName", 1598, 100, 160, 38, "보관함", 20, white, true, true);
  }
  if(active == SectionCount + 1) box("helpFocus", 1711, 40, 134, 53, 0x36679d, 27);
  glyph("bookmark", 1666, 53, 25, m.viewer().saved.empty() ? white : blue);
  box("utilRule", 1710, 54, 1, 25, 0x8996a9, 0, .7f);
  text("guideHint", 1713, 42, 128, 48, "F1  도움말", 21, white, false, true);
}

void Screen::banner(bool compact)
{
  const int   selected = compact ? rows.at(m.row - 1).at(m.col) : rows.front().at(m.row == Model::Featured ? m.col : 0);
  const auto& card     = lib.get(selected);
  const bool  follow   = (compact || (m.row == Model::Featured && m.col > 0)) && card.role == "photo";
  const int   id       = follow ? m.large(selected) : lib.covers.at(m.hero);
  const int   still    = lib.get(id).still;
  const float bottom   = compact ? 434 : 685;
  resource("banner", id, 0, compact ? -226 : -65, 1920, 1080);
  resource("hveil", lib.shadeX, 0, 0, 1920, 1080);
  resource("vveil", lib.shadeY, 0, 0, 1920, bottom);
  box("floor", 0, bottom - 1, 1920, 1081 - bottom, ink);
  fade("topShade", 0, 0, 1920, 192, {false, 0, 1, .76f, 0});
  const char* brands[] = {"N O V A   O R I G I N A L", "N O V A   A R T", "N O V A   L I V E", "N O V A   G A M E", "N O V A   D A I L Y", "N O V A   A P P S"};
  text("studio", 87, compact ? 129 : 150, 810, 46, brands[m.tab], 21, 0xb8dbff, true);
  text("title", 79, compact ? 168 : 188, 1050, compact ? 84 : 108, title(still), compact ? 57 : 77, white, true);
  if(compact) return;
  const char* stories[] = {
    "마지막 지하철이 떠난 밤, 오래전 사라진 친구가 전화를 걸어왔다.",
    "가을 기차에서 우연히 만난 두 사람이 같은 역에 내렸다.",
    "은퇴를 앞둔 드라이버가 마지막 한 바퀴에 모든 걸 건다.",
    "숲에서 눈을 뜬 작은 로봇 모모가 집으로 가는 길을 찾는다.",
    "보름달이 뜨면 백 년 전 궁궐에서 편지가 도착한다.",
    "오로라가 춤추는 북극의 밤을 따라 떠나는 겨울 여행.",
    "전설의 재즈 클럽이 문을 닫기 전, 마지막 공연이 시작된다.",
    "후반 추가 시간, 승부를 뒤집을 기회는 단 한 번.",
    "혹등고래 가족과 함께 바다를 가로지르는 긴 여행.",
    "골목마다 숨은 한 그릇의 맛과 그 안에 담긴 사람들의 이야기.",
    "무대 뒤의 떨림부터 앙코르까지, 가장 가까이에서 만나는 공연.",
    "한여름의 바람을 타고 지도에 없는 섬을 향해 떠난다.",
    "기억을 거래하는 도시에서 사라진 어제를 추적한다.",
    "첫눈이 내리기 전, 작은 여우의 모험이 시작된다.",
    "예정된 궤도를 벗어난 우주선에 또 하나의 항로가 나타난다.",
    "폭설로 발이 묶인 낯선 사람들이 작은 카페에 모였다.",
    "지구와의 교신이 끊긴 뒤, 단 하나의 신호가 도착했다."};
  if(m.panel != Panel::Settings && m.panel != Panel::Inputs && m.panel != Panel::Search)
    text("copy", 86, 280, 1040, 56, stories[still], 26, 0xe5ebf1);
  const bool hot = m.row == Model::Banner;
  box("button", 86, 349, 196, 55, white, 28, hot ? 1.f : .18f);
  text("cta", 86, 349, 196, 55, "자세히 보기", 22, hot ? ink : white, true, true);
  for(int i = 0; i < 3; ++i) box("dot" + to_string(i), 1758 + i * 28 + (i > m.hero ? 16 : 0), 379, i == m.hero ? 26 : 10, 10, i == m.hero ? white : 0x9aa7b8, 5);
}

void Screen::shortcuts(float y)
{
  const auto      begin  = elements.size();
  const bool      here   = m.row == Model::Shortcuts;
  const int       pencil = m.visibleApps + int(m.devices.pinned.size());
  const int       start  = here ? std::clamp(m.col - Model::AppCount + 1, 0, std::max(0, pencil - Model::AppCount)) : 0;
  constexpr float curve  = .83f;
  for(int i = start; i < std::min(pencil, start + Model::AppCount); ++i)
  {
    const float  x      = 86 + (i - start) * 129;
    const bool   pinned = i >= m.visibleApps;
    const int    id     = pinned ? m.devices.pinned.at(i - m.visibleApps) : m.appOrder[i];
    const string key    = (pinned ? "pin" : "app") + to_string(id);
    auto         group  = tile(here && m.col == i, key, x, y, 102, 102, 51, white, curve);
    if(pinned)
    {
      box(key, x, y, 102, 102, 0x204368, 51, 1, curve);
      icon(key + "Icon", deviceIcons[m.devices.names[id]], x + 34, y + 18, 34);
      text(key + "Name", x, y + 56, 102, 33, ports[id], 16, white, true, true);
      continue;
    }
    box(key + "Base", x, y, 102, 102, appColors[id], 51, 1, curve);
    image(key, "ui/app" + to_string(id) + ".webp", x + 5, y + 25, 92, 52);
    if(m.shortcutLocked(id)) pill(key + "Lock", "잠금", x + 44, y + 73, 64, 33, false, 0x202c40, white, 17);
  }
  const bool  editButton = here && m.col == pencil;
  const float editX      = 92 + std::min(pencil, Model::AppCount) * 129;
  box("editButton", editX, y + 15, 72, 72, editButton ? white : 0x282b33, 36);
  glyph("edit", editX + 21, y + 36, 30, editButton ? ink : white);
  if(here)
  {
    string hint;
    if(editButton)
      hint = "앱 목록 편집";
    else if(m.col >= m.visibleApps)
      hint = deviceNames[m.devices.names[m.devices.pinned[m.col - m.visibleApps]]];
    else
      hint = string(apps[m.appOrder[m.col]]) + "  추천 보기     ·     길게 누르기 또는 F2로 편집";
    text("appHint", 86, y + 114, 1620, 42, hint, 22, white, true);
  }
  markShelf(begin);
}

void Screen::appEditor()
{
  text("editorTitle", 86, 91, 1300, 80, "앱 목록 편집", 52, white, true);
  text("editorNote", 86, 180, 1650, 54, "홈에서 숨겨도 설치된 앱은 그대로 남아요.", 25, quiet);
  const bool preview = m.sorting == SortStep::Preview;
  if(m.draftCount > 1)
  {
    if(preview)
    {
      pill("sortApply", "완료", 1304, 106, 227, 72, !m.undoSort);
      pill("sortUndo", "실행 취소", 1551, 106, 268, 72, m.undoSort);
    }
    else
      pill("sortApps", "자주 사용하는 순", 1452, 106, 364, 72, m.sorting == SortStep::Button);
  }
  text("shownTitle", 86, 282, 1200, 56, "홈에 표시    " + to_string(m.draftCount), 29, m.hiddenRow ? quiet : blue, true);
  text("hiddenTitle", 86, 574, 1200, 56, "홈에서 숨김    " + to_string(Model::AppCount - m.draftCount), 29, m.hiddenRow ? blue : quiet, true);
  for(int i = 0; i < Model::AppCount; ++i)
  {
    const bool   hidden = i >= m.draftCount;
    const int    id     = preview ? m.sortedApps[i] : m.draftApps[i];
    const float  x      = 86 + (hidden ? i - m.draftCount : i) * 129;
    const float  y      = hidden ? 666 : 374;
    const string key    = "app" + to_string(id);
    auto group = tile(i == m.col && m.sorting == SortStep::None, key, x, y, 102, 102, 51, i == m.picked ? blue : white, .83f);
    box(key + "Base", x, y, 102, 102, appColors[id], 51, 1, .83f);
    image(key, "ui/app" + to_string(id) + ".webp", x + 5, y + 25, 92, 52);
    if(preview && !hidden)
      text(key + "Uses", x - 9, y + 119, 120, 43, to_string(m.appUses[id]) + "회", 21, blue, true, true);
    else if(i == m.col && m.sorting == SortStep::None) text("pickedName", x - 10, y + 126, 122, 40, apps[id], 21, white, true, true);
  }
  if(!m.draftCount) text("emptyHome", 86, 376, 1100, 80, "아래에서 앱을 골라 홈에 추가하세요.", 24, quiet);
  if(m.draftCount == Model::AppCount) text("emptyHidden", 86, 668, 1100, 80, "숨긴 앱이 없어요.", 24, quiet);
  const string hint = m.hiddenRow ? "← → 선택     ↑ 홈에 추가     Enter 저장" :
                      m.picked >= 0 ? "← → 이동     ↓ 홈에서 숨기기     Enter 저장" :
                      m.draftCount < Model::AppCount ? "Enter 선택     ↓ 숨긴 앱 보기" : "Enter 이동할 앱 선택";
  box("editorFooter", 78, 912, 1764, 90, 0x19283b, 24);
  const string instruction = preview ? "← → 선택     Enter 완료 또는 실행 취소     Esc 정렬 취소" :
                             m.sorting == SortStep::Button ? "Enter 정렬 미리보기     ↓ 앱으로 돌아가기" :
                             hint + (!m.hiddenRow && m.draftCount > 1 ? "     ↑ 자동 정렬" : "") + "     Esc 편집 취소";
  text("editHint", 122, 912, 1650, 90, instruction, 26, white, true);
}

void Screen::promptBar(float y)
{
  const auto begin = elements.size();
  const bool here  = m.row == Model::Prompts;
  text("promptBrand", 86, y - 61, 1250, 51, "✦   NOVA 추천", 28, white, true);
  for(int i = 0; i < 4; ++i)
    pill("prompt" + to_string(i), prompts[(m.promptOffset + i) % std::size(prompts)], 86 + 419 * i, y, 397, 69, here && m.col == i, 0x252831, white, 22);
  const bool refresh = here && m.col == 4;
  box("refresh", 1765, y, 69, 69, refresh ? white : 0x252831, 35);
  icon("refreshIcon", "refresh", 1785, y + 20, 29, refresh ? ink : white);
  markShelf(begin);
}

void Screen::cards(int index, float y, bool warm)
{
  const auto      begin  = elements.size();
  const auto&     items  = rows.at(index);
  const bool      lead   = index == 0;
  const bool      active = m.row == (lead ? Model::Featured : index + 1);
  const int       start  = active ? std::max(0, m.col - Model::CardsVisible + 2) : 0;
  const bool      split  = lead && start == 0 && m.tab == ForYou;
  constexpr float width = 458, height = 258, stride = 485;
  if(!warm)
  {
    const string h = "heading" + to_string(index);
    if(split)
    {
      text(h, 86, y - 70, width, 58, "지금 시청 중", 31, white, true);
      if(items.size() > 1) text("popular", 589, y - 70, 1120, 58, "지금 방송 중", 31, white, true);
    }
    else
    {
      string caption = "지금 방송 중";
      if(!lead)
      {
        switch(m.tab)
        {
          case Art:
            caption = index % 2 ? "추천 작품" : "갤러리 컬렉션";
            break;
          case Live:
            caption = "실시간 채널  " + to_string(index);
            break;
          case Game:
            caption = index % 2 ? "주목할 게임" : "인기 게임";
            break;
          case Daily:
            caption = serviceNames[(index + 4) % std::size(serviceNames)];
            break;
          default:
          {
            const int service = m.app >= 0 ? m.app : m.viewer().preferredService;
            if(!m.viewer().continueServices.empty() && index == int(rows.size()) - 1)
              caption = "이어보기";
            else if(index == 1 && service < 0)
              caption = "인터넷에서 인기 있는 영상";
            else
              caption = string(apps[index == 1 ? service : (index - 2) % Model::AppCount]) + " 추천";
            break;
          }
        }
      }
      // Keep the live heading attached as the resume card scrolls out.
      text(lead && m.tab == ForYou ? "popular" : h, 86, y - 70, 1210, 58, caption, 31, white, true);
    }
  }
  for(int i = start; i < std::min(start + Model::CardsVisible, int(items.size())); ++i)
  {
    const int    id    = items[i];
    const string key   = "card" + to_string(index) + "." + to_string(i);
    const float  x     = 86 + (i - start) * stride + (split && i > 0 ? 18 : 0);
    const bool   hot   = active && m.col == i;
    auto         group = tile(!warm && hot, key, x, y, width, height, 20);
    if(!warm && lib.get(id).role != "photo") box(key + "Plate", x, y, width, height, 0x243450, 20);
    resource(key, id, x, y, width, height, 20);
    if(warm) continue;
    if(m.tab == Art || m.tab == Daily)
    {
      if(hot) text(key + "Name", x, y + height + 12, width, 49, m.itemTitle(id), 26, white, true);
      continue;
    }
    fade(key + "Shade", x, y, width, height, {false, .35f, 1, 0, .86f}, 20);
    const bool playing = split && i == 0;
    const bool input   = playing && m.viewer().lastInput >= 0;
    if(playing || m.tab == Live)
    {
      string badge = "LIVE";
      if(input)
        badge = ports[m.viewer().lastInput];
      else if(playing && m.viewer().lastMedia < 0)
        badge = "NOVA+";
      else if(playing && lib.get(id).role != "photo")
        badge = "앱";
      box(key + "Badge", x + 19, y + 17, 98, 34, playing ? 0x040a12 : 0xd52946, 8, .88f);
      text(key + "Channel", x + 19, y + 17, 98, 34, badge, 18, white, true, true);
    }
    if(playing)
    {
      icon("resumeIcon", input ? deviceIcons[m.devices.names[m.viewer().lastInput]] : "play", x + 19, y + 195, 27);
      if(!input && lib.get(id).role == "photo")
      {
        box("track", x + 22, y + 231, width - 44, 6, 0xcacfdc, 3, .45f);
        box("played", x + 22, y + 231, 165, 6, blue, 3);
      }
    }
    text(key + "Name", x + (playing ? 53 : 20), y + (playing ? 180 : 194), width - (playing ? 75 : 40), 54, input ? deviceNames[m.devices.names[m.viewer().lastInput]] : m.itemTitle(id), 28, white, true);
  }
  markShelf(begin, warm);
}

void Screen::panel()
{
  const auto entries = m.options();
  const int  count   = static_cast<int>(entries.size());
  const int  first   = std::clamp(m.option - 2, 0, std::max(0, count - 6));
  box("modalMask", 0, 0, 1920, 1080, 0x020611, 0, .72f);
  box("modal", 518, 155, 884, 770, 0x111d2e, 36);
  text("modalTitle", 580, 203, 653, 75, m.panelTitle(), 38, white, true);
  if(count) text("modalPosition", 1210, 211, 150, 62, to_string(m.option + 1) + " / " + to_string(count), 23, quiet, false, true);
  box("modalLine", 580, 303, 760, 2, 0x344253);
  if(!count) text("empty", 580, 441, 760, 145, m.panel == Panel::Saved ? "상세 화면에서 콘텐츠를 보관함에 추가해 보세요." : m.filter == 2 ? "모든 앱이 최신 상태예요."
                                                                                                                                          : "설치한 앱이 없습니다.",
                  27, quiet, false, true);
  for(int i = first; i < std::min(first + 6, count); ++i)
  {
    const float  y  = 331 + (i - first) * 77;
    const string id = "choice" + to_string(i);
    if(m.option == i) box("optionFocus", 565, y, 790, 68, white, 19);
    const bool locked = m.panel == Panel::Manage && m.lockedApps.count(entries[i].id);
    text(id, 595, y, locked ? 600 : 730, 68, entries[i].label, 27, m.option == i ? ink : 0xdde7f5, m.option == i);
    if(locked) text(id + "Lock", 1195, y, 110, 68, "잠금", 22, m.option == i ? ink : blue, true, true);
  }
  text("modalHint", 560, 816, 800, 62, m.panel == Panel::Manage && count ? "Enter 상세     F2 잠금 · 재설치     Esc 닫기" : "상하 탐색      Enter 선택      Esc 닫기", 23, quiet, false, true);
}

void Screen::detail()
{
  const auto& a = lib.get(m.dialog);
  if(a.role != "photo")
  {
    appDetail();
    return;
  }
  if(m.playing)
  {
    viewer();
    return;
  }
  box("scrim", 0, 0, 1920, 1080, 0x020611, 0, .92f);
  box("dialog", 479, 122, 962, 836, 0x182130, 28);
  resource("detail", m.dialog, 502, 145, 916, 515, 18);
  text("detailTitle", 535, 681, 840, 70, m.itemTitle(m.dialog), 47, white, true);
  const bool game = m.tab == Game && m.panel == Panel::None;
  string     info = game ? (m.controller ? "컨트롤러 연결됨    ·    게임 미리보기" : "컨트롤러 미연결    ·    게임 미리보기") : "NOVA   ·   추천 콘텐츠";
  if(m.hud) info = a.format + "    " + to_string(a.w) + " × " + to_string(a.h) + " px     " + a.path;
  text("detailMeta", 538, 755, 870, 50, info, 24, quiet);
  pill("saveBtn", m.viewer().saved.count(m.dialog) ? "보관함에서 삭제" : "보관함에 추가", 537, 837, 268, 68, m.action == 0);
  if(game) pill("gamePreview", "미리보기", 828, 837, 210, 68, m.action == 1);
  text("closeTip", 1185, 844, 196, 50, "Esc    닫기", 24, quiet, false, true);
}

void Screen::diagnostics(const Stats& stats)
{
  box("stats", 1290, 129, 584, m.tab == Game ? 812 : 644, 0x101925, 23, .98f);
  text("statsHeader", 1320, 145, 380, 50, "이미지 메모리", 29, white, true);
  text("statsHelp", 1700, 145, 154, 50, "F1  도움말", 20, quiet, false, true);
  text("bytes", 1320, 198, 530, 42, "텍스처 픽셀     " + dec(stats.pixelMiB) + " MiB", 26, blue, true);
  auto memory = [](double value) { return value < 0 ? string("—") : dec(value); };
  text("rss", 1320, 241, 530, 37, "RSS   " + memory(stats.rssMiB) + "    누적 최대   " + memory(stats.hwmMiB) + " MiB", 21);
  text("ready", 1320, 279, 530, 37, "준비 " + to_string(stats.ready) + " / " + to_string(stats.total) + "       고유 텍스처 " + to_string(stats.textures), 22, quiet);
  box("rule", 1320, 327, 520, 1, 0x43506a);
  text("options1", 1320, 333, 532, 38, string("G  ") + (m.gradients ? "선형 음영" : "이미지 음영") + "     D  " + (m.fit ? "표시 크기" : "원본 크기") + "     C  " + (m.all ? "전체" : "화면"), 21);
  text("options2", 1320, 372, 532, 38, string("P  미리 읽기 ") + (m.all ? "대기" : m.preload ? "켬"
                                                                                             : "끔") +
                                         "     E  편성표 축소 " + (m.fit ? "D 우선" : m.fitGuide ? "켬" : "끔"),
       21);
  text("motion", 1320, 411, 532, 38, string("T  모션 ") + (m.motion ? "켬" : "끔") + "      R  화면 밖 행 " + (m.immediate || !m.motion ? "즉시 해제" : "전환 후 해제"), 21);
  text("peak", 1320, 452, 532, 38, "전환 중 최대   " + dec(stats.peakMiB) + " MiB     해제 대기   " + to_string(stats.peakRetiring), 21, blue, true);
  text("loading", 1320, 491, 532, 38, "미리 읽기   " + to_string(stats.prefetched) + "     로딩 중   " + to_string(stats.pending) + "     실패   " + to_string(stats.failed), 21, stats.failed ? 0xffad99 : quiet);
  box("layerRule", 1320, 539, 520, 1, 0x43506a);
  text("layerFront", 1320, 550, 532, 36, "앞 화면 전용   " + dec(stats.frontMiB) + "    영역 간 공유   " + dec(stats.sharedMiB) + " MiB", 21);
  text("layerCovered", 1320, 589, 532, 36, "가려진 이미지   " + to_string(stats.coveredImages) + "개    배경 전용   " + dec(stats.coveredMiB) + " MiB", 21, blue, true);
  text("keepTabs", 1320, 628, 532, 36, string("V  방문한 탭의 행 유지   ") + (m.keepTabs ? "켬" : "끔") + "      숨긴 탭   " + to_string(stats.hiddenTabs), 21, white, true);
  text("hiddenTabs", 1320, 667, 532, 36, "숨긴 탭 전용   " + dec(stats.hiddenTabMiB) + " MiB     재사용   " + to_string(stats.reusedTabViews) + "회", 21, blue, true);
  text("scope", 1320, 716, 532, 36, "텍스처는 연결된 픽셀 추정치입니다. GPU 실측 제외", 19, quiet);
  if(m.tab == Game)
  {
    text("gameMemory", 1320, 757, 535, 38, "안내 그림 전체   " + dec(stats.gameArtBoundMiB) + "    전용   " + dec(stats.gameSetupMiB) + " MiB", 21, blue, true);
    text("gameMemoryParts", 1320, 798, 535, 38, "배경 " + dec(stats.gameBackdropMiB) + "    카드 " + dec(stats.gameCardsMiB) + "    기기 " + dec(stats.gameDevicesMiB) + " MiB", 20);
    text("gameLayers", 1320, 837, 535, 38, "안내 " + to_string(stats.gameLayers) + "장    고유 텍스처 " + to_string(stats.gameArtTextures) + "개    " + (stats.gameWindowW ? "별도 창" : "기본 창"), 20);
    text("gameTargets", 1320, 876, 535, 38, "오프스크린 색상 버퍼 " + to_string(stats.offscreenTextures) + "개    " + dec(stats.offscreenMiB) + " MiB", 20, blue, true);
  }
}

void Screen::guide()
{
  // Append only boxes and labels so the underlying image views stay mounted.
  box("helpShade", 0, 0, 1920, 1080, 0x020611, 0, .72);
  box("helpPanel", 160, 80, 1600, 920, 0x101a29, 32);
  text("helpTitle", 228, 117, 950, 76, "TV 홈 가이드", 48, white, true);
  text("helpClose", 1460, 129, 258, 52, "F1  /  Esc     닫기", 25, quiet, false, true);
  box("helpRule", 230, 216, 1460, 2, 0x304056);
  text("helpNav", 230, 241, 680, 48, "화면 탐색", 29, blue, true);
  text("helpLab", 1006, 241, 680, 48, "이미지 실험", 29, blue, true);
  auto shortcut = [&](int index, string key, string description)
  {
    const bool   nav = index < 5;
    const float  x = nav ? 230 : 1006, y = 309 + 69 * (index % 5), width = nav ? 202 : 64;
    const string id = "helpKey" + to_string(index);
    box(id + "Cap", x, y, width, 49, 0x233750, 11);
    text(id, x, y, width, 49, key, 22, white, true, true);
    text(id + "Action", x + width + 24, y, 666 - width, 49, description, 25, 0xe0e6ee);
  };
  shortcut(0, "방향키", "↑ ↑ 탭 이동   ·   ← 빠른 설정   ·   ↓ 진입");
  shortcut(1, "Enter / Space", "선택 · 상세에서 보관함에 넣거나 빼기");
  shortcut(2, "Esc / Backspace", "뒤로 가기 · 첫 화면에서 종료");
  shortcut(3, "Home / F2", "홈 복귀 / 길게 선택 · 검색 결과 · 자동 넘김");
  shortcut(4, "F3 / F4", "편성표 / 채널 목록  ·  F3 길게 눌러도 열기");
  text("helpTour", 796, 130, 670, 50, "F5 멀티뷰   F6 게임 바   F7 게이밍 허브   B 자동 탐색   Q 종료", 21, quiet, true);
  shortcut(5, "M", "이미지 메모리 패널 열기 또는 닫기");
  shortcut(6, "G", "배너 음영 비교 · 이미지 / 선형 그라디언트");
  shortcut(7, "D / E", "표시 크기로 요청 · 전체 / 편성표 미리보기");
  shortcut(8, "C", "이미지 로딩 범위 전환 · 현재 화면 / 전체 목록");
  shortcut(9, "P", "다음 줄 미리 읽기 켜기 또는 끄기");

  box("helpMetrics", 206, 674, 1508, 278, 0x19283b, 21);
  text("helpRead", 242, 694, 1420, 52, "메모리 비교 방법", 28, blue, true);
  text("helpMotion", 626, 694, 1050, 52, "T   모션 전환      R   행 해제 시점      V   방문한 탭의 행 유지", 23, white, true);
  text("helpTip", 242, 750, 1420, 43, "M을 켜고 준비 수가 전체와 같아지면 G를 눌러 같은 화면에서 텍스처 픽셀 값을 비교하세요.", 25, white, true);
  auto metric = [&](string id, float y, string name, string meaning)
  {
    text(id, 242, y, 216, 41, name, 23, white, true);
    text(id + "Meaning", 470, y, 1200, 41, meaning, 23, 0xc5d2e3);
  };
  metric("helpPixels", 805, "텍스처 픽셀", "이미지와 그라디언트의 픽셀 용량 추정치입니다. 실제 GPU 사용량과 다를 수 있습니다.");
  metric("helpTextures", 848, "고유 텍스처", "공유 텍스처는 한 번만 세고, YUV처럼 여러 평면으로 나뉜 이미지는 평면별로 셉니다.");
  metric("helpRss", 891, "프로세스 RSS", "앱 프로세스가 현재 RAM에 보유한 메모리입니다. 이미지 외의 데이터도 포함합니다.");
}
Scene Model::scene(const Stats& stats, float scale) const
{
  Screen     s(*this, scale);
  const bool setupOpen = setup.page != GameSetup::Closed;
  const bool setupOnly = setupOpen && gameEntry == GameEntry::Solo;
  const bool compact = row >= FirstShelf && tab != Apps;
  const bool strip   = tab == ForYou && (row == Shortcuts || row == Prompts);
  const int  first   = compact ? row - 1 : 0;
  const int  count   = static_cast<int>(s.rows.size());
  // Deliberately attach behind the opaque base so a prefetched view can be
  // moved into place without issuing a new URL or changing its decode size.
  if(all)
  {
    for(const auto& a : lib.slots) s.resource("load" + to_string(a.slot), a.id, 0, 0, 8, 8, 0, Screen::Sizing::Original);
  }
  else if(preload && !setupOnly && !multi.active() && row != GameOptions && row != MediaOptions)
  {
    int next = first + ((compact || strip) ? 2 : 1);
    if(tab == Apps)
    {
      next = row >= FirstShelf ? row + 1 : 2;
      if(row != Shortcuts && next < count) s.storeRow(next, 0, true);
    }
    else if(next < count)
      s.cards(next, 0, true);
  }
  s.box("base", 0, 0, 1920, 1080, ink);
  if(setupOnly)
  {
    s.gameSetup();
    if(hud) s.diagnostics(stats);
    if(help) s.guide();
    return std::move(s.elements);
  }
  if(multi.active())
  {
    // Opaque Multi View replaces the home layers. Keep explicit C-mode loads only.
    s.multiView();
    if(hud) s.diagnostics(stats);
    if(help) s.guide();
    return std::move(s.elements);
  }
  const auto contentStart = s.elements.size();
  if(editing)
    s.appEditor();
  else if(row == MediaOptions)
  {
    s.cards(count - 1, 227);
    s.mediaFooter();
  }
  else if(row == GameOptions)
  {
    s.cards(count - 1, 291);
    s.gameFooter();
  }
  else if(compact)
  {
    const bool galleryLayout = tab == Art || tab == Daily;
    if(!galleryLayout) s.banner(true);
    s.cards(first, galleryLayout ? 151 : 354);
    if(first + 1 < count)
      s.cards(first + 1, galleryLayout ? 594 : 710);
    else if(tab == Game)
      s.gameFooter();
    else if(tab == ForYou)
      s.mediaFooter();
  }
  else if(strip)
  {
    s.shortcuts(89);
    s.promptBar(349);
    if(count > 1) s.cards(1, 545);
  }
  else if(tab == ForYou)
  {
    s.banner(false);
    s.cards(0, 501);
    s.shortcuts(820);
    s.promptBar(992);
  }
  else
    s.hub();
  // The base, preloads, navigation and overlays have independent lifetimes.
  if(!editing)
    for(size_t i = contentStart; i < s.elements.size(); ++i) s.elements[i].tabContent = true;
  if(!editing && !compact && !strip && row != GameOptions && row != MediaOptions && !(tab == Apps && (row == Shortcuts || row >= FirstShelf))) s.navigation();
  if(settings.values[1] < 16)
    s.box("dimmer", 0, 0, 1920, 1080, 0, 0, (16 - settings.values[1]) * .045f);
  else if(settings.values[1] > 16)
    s.box("bright", 0, 0, 1920, 1080, white, 0, (settings.values[1] - 16) * .03f);
  if(panel != Panel::None && dialog < 0) s.drawPanel();
  if(dialog >= 0) s.detail();
  if(channelMenu.open) s.channelList();
  if(appPopup.page != AppPopup::Page::Closed) s.appOptions();
  const auto setupStart = s.elements.size();
  const bool separate   = setupOpen && gameEntry == GameEntry::Window;
  if(separate) s.scale = 1.f;
  if(setupOpen) s.gameSetup();
  if(hud) s.diagnostics(stats);
  if(help) s.guide();
  if(separate)
    for(size_t i = setupStart; i < s.elements.size(); ++i) s.elements[i].setupWindow = true;
  return std::move(s.elements);
}
void writeScene(const Library&, const Scene& nodes, const string& filename)
{
  std::ofstream file(filename);
  if(!file) throw std::runtime_error("Cannot write " + filename);
  for(const auto& n : nodes)
  {
    file << n.key << '\t' << int(n.kind) << '\t' << n.drawX() << '\t' << n.drawY() << '\t' << n.w * n.zoom << '\t' << n.h * n.zoom << '\t' << n.content << '\t' << n.color << '\t' << n.alpha << '\t' << std::lround(n.font * n.zoom) << '\t' << n.bold << '\t' << n.center << '\t' << n.radius * n.zoom << '\t' << n.id;
    if(n.kind == Kind::Image && n.id >= 0) file << '\t' << "request" << '\t' << n.desiredW << '\t' << n.desiredH;
    if(n.kind == Kind::Gradient)
    {
      file << '\t' << (n.fade.horizontal ? "x" : "y") << '\t' << n.fade.start << '\t' << n.fade.end << '\t' << n.fade.from << '\t' << n.fade.to;
    }
    if(n.squareness > 0) file << '\t' << "squircle" << '\t' << n.squareness;
    if(n.setupWindow) file << "\tsetup-window";
    file << '\n';
  }
}
} // namespace TvHome
