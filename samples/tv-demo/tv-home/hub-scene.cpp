// SPDX-License-Identifier: Apache-2.0
#include "home-screen.h"

namespace TvHome
{
namespace
{
constexpr unsigned    accents[]     = {0xef8c62, 0x3287ff, 0x9b75ed, 0x3079a7, 0x289b8c, 0xdb517c};
constexpr const char* serviceInfo[] = {"오늘의 한 끼를 위한 레시피", "집에서 시작하는 데일리 루틴", "온 가족이 함께 보는 이야기", "내 PC와 이어지는 작업 공간", "거실에서 만나는 스마트 홈", "지금 인기 있는 노래를 불러 보세요"};
} //namespace

void Screen::actionBar(float y)
{
  const auto  labels       = m.actions();
  const char* gameIcons[]  = {"game", "inputs", "apps", "gear", "bookmark"};
  const char* storeIcons[] = {"gear", "refresh", "clock", "info"};
  const float width        = (1776.f / labels.size()) - 20;
  for(int i = 0; i < int(labels.size()); ++i)
  {
    const string key = "action" + to_string(i);
    const float  x   = 84 + (width + 20) * i;
    const bool   hot = m.row == Model::Shortcuts && m.col == i;
    if(m.tab == Live)
    {
      const bool current = m.filter == i - 1;
      pill(key, labels[i], x, y, width, 76, hot, current ? 0x1a6486 : i ? 0x1b2a3d
                                                                        : 0x323e54);
      if(!i) icon("epgIcon", "guide", x + 28, y + 22, 32, hot ? ink : blue);
    }
    else
    {
      const bool game = m.tab == Game;
      box(key, x + width / 2 - 43, y, 86, 86, hot ? white : game ? 0x261f45
                                                                 : 0x282b33,
          43);
      icon(key + "Icon", game ? gameIcons[i] : storeIcons[i], x + width / 2 - 21, y + 22, 42, hot ? ink : game ? 0xcda5ff
                                                                                                               : white);
      text(key + "Name", x, y + 94, width, 44, game && !i && m.controller ? "컨트롤러 연결됨" : labels[i], 23, white, hot, true);
    }
  }
}
void Screen::art()
{
  box("artBase", 0, 0, 1920, 1080, 0x141416);
  const auto& art       = lib.sections[Art];
  const int   subject[] = {0, 1, 4};
  for(int i = 0; i < 3; ++i)
  {
    const float  x = i ? 840 + (i - 1) * 516 : 84, w = i ? 494 : 734;
    const string k     = "exhibit" + to_string(i);
    auto         group = tile(m.row == Model::Banner && m.hero == i, k, x, 159, w, 188, 20);
    resource(k, m.large(art.at(subject[i] % art.size())), x, 159, w, 188, 20);
    fade(k + "Shadow", x, 159, w, 188, {false, .2f, 1, 0, .82f}, 20);
    text(k + "Caption", x + 26, 265, w - 52, 70, collections[i], 33, white, true);
  }
  text("artHeader", 84, 367, 900, 58, m.hero ? collections[m.hero] : "글로벌 인기 작품", 31, white, true);
  const auto& items    = rows.front();
  const int   selected = m.row == Model::Featured ? m.col : 0;
  const int   start    = std::max(0, selected - 2);
  for(int i = start; i < std::min(start + Model::CardsVisible, int(items.size())); ++i)
  {
    const string k     = "work" + to_string(i);
    const float  x     = 84 + 483 * (i - start);
    const bool   hot   = m.row == Model::Featured && i == selected;
    auto         group = tile(hot, k, x, 450, 457, 257, 19);
    resource(k, items[i], x, 450, 457, 257, 19);
    if(m.viewer().favourites.count(items[i])) icon(k + "Heart", "heart", x + 399, 471, 36, 0xff7693);
  }
  const float captionX = 84 + 483 * (selected - start);
  text("artTitle", captionX, 724, 700, 53, m.itemTitle(items[selected]), 35, white, true);
  text("artArtist", captionX, 780, 700, 37, "NOVA 스튜디오", 21, quiet);
  text("recentLabel", 84, 841, 391, 46, "최근 감상", 26, white, true);
  text("myArtLabel", 529, 841, 740, 46, "나의 아트 스토어", 26, white, true);
  const auto     labels   = m.actions();
  const char*    icons[]  = {"clock", "heart", "play", "art", "clock"};
  const unsigned colors[] = {0x30323b, 0x933452, 0x3b4c89, 0x206e6f, 0x514270};
  for(int i = 0; i < int(labels.size()); ++i)
  {
    const string key   = "artAction" + to_string(i);
    const float  x     = i ? 529 + 332 * (i - 1) : 84;
    const float  width = i ? 307 : 416;
    auto         group = tile(m.row == Model::Shortcuts && m.col == i, key, x, 904, width, 127, 18);
    box(key, x, 904, width, 127, colors[i], 18);
    if(!i && !m.viewer().history.empty())
    {
      resource("recentArt", m.viewer().history.front(), x, 904, width, 127, 18);
      fade("recentGrad", x, 904, width, 127, {true, 0, 1, .94f, .27f}, 18);
    }
    icon(key + "Icon", icons[i], x + 25, 948, 39);
    text(key + "Name", x + 88, 904, width - 104, 127, !i && !m.viewer().history.empty() ? m.itemTitle(m.viewer().history.front()) : labels[i], 25, white, true);
  }
}

void Screen::artDetail()
{
  const int  id    = m.gallery.at(m.option);
  const bool saved = m.viewer().favourites.count(id);
  box("artDetailBase", 0, 0, 1920, 1080, 0x111214);
  resource("artPreview", m.large(id), 84, 139, 760, 428, 18);
  text("workTitle", 926, 133, 908, 93, m.itemTitle(id), 56, white, true);
  text("artist", 929, 235, 864, 54, "NOVA 스튜디오", 27, quiet);
  pill("artOpen", "아트 모드로 감상", 929, 333, 303, 75, m.action == 0, 0x303237);
  box("artSave", 1250, 333, 75, 75, m.action == 1 ? white : 0x303237, 38);
  icon("artHeart", "heart", 1270, 353, 35, saved ? 0xe84568 : m.action == 1 ? ink
                                                                            : white);
  text("workInfo", 929, 448, 896, 54, saved ? "내 즐겨찾기에 추가된 작품입니다." : "하트를 눌러 나의 아트 스토어에 보관하세요.", 25, quiet);
  text("artHelp", 929, 508, 864, 50, "F2   슬라이드 쇼     ·     Esc   돌아가기", 22, quiet);
  if(m.gallery.size() < 2) return;
  text("relatedTitle", 84, 673, 1220, 58, "비슷한 작품 더 보기", 31, white, true);
  for(int i = 0; i < std::min(5, int(m.gallery.size()) - 1); ++i)
  {
    const int    related = m.gallery[(m.option + 1 + i) % m.gallery.size()];
    const string key     = "related" + to_string(i);
    const float  x       = 84 + 354 * i;
    auto         group   = tile(m.action == 2 && i == m.slot, key, x, 761, 329, 185, 17);
    resource(key, related, x, 761, 329, 185, 17);
    text(key + "Title", x, 963, 329, 52, m.itemTitle(related), 23, quiet);
  }
}

void Screen::storeRow(int index, float y, bool warm)
{
  const auto   begin      = elements.size();
  const auto&  items      = rows.at(index);
  const bool   active     = m.row == (index ? index + 1 : Model::Featured);
  const bool   downloaded = !m.installed.empty() && index == int(rows.size()) - 1;
  const bool   icons      = !index || downloaded;
  const int    visible    = icons ? 6 : Model::CardsVisible;
  const int    first      = active ? std::max(0, m.col - visible + (icons ? 1 : 2)) : 0;
  const string prefix     = "store" + to_string(index);
  if(!warm)
  {
    text(prefix + "Heading", 85, y - 73, 1300, 55, downloaded ? "다운로드한 앱" : !index     ? "추천 앱"
                                                                                : index == 1 ? "에디터 추천"
                                                                                             : "더 많은 앱",
         29, white, true);
    if(!index && items.size() > 1) text("publisher", 368, y - 73, 1100, 55, "NOVA 제공 앱", 29, white, true);
  }
  for(int i = first; i < std::min(first + visible, int(items.size())); ++i)
  {
    const int      id        = items[i];
    const string   key       = prefix + "." + to_string(i);
    const bool     hot       = active && m.col == i;
    const bool     update    = m.updates.count(id);
    const bool     installed = m.installed.count(id);
    const string   state     = m.lockedApps.count(id) ? "잠금" : update ? "업데이트 가능" : installed ? "설치됨"
                                                                    : "설치하기";
    const float    x         = icons ? 86 + (i - first) * 283 : 86 + (i - first) * 486;
    const auto     name      = m.itemTitle(id);
    const auto     logo      = std::find(std::begin(apps), std::end(apps), name);
    const unsigned color     = appColors[logo == std::end(apps) ? i % Model::AppCount : int(logo - std::begin(apps))];
    if(icons)
    {
      auto group = tile(!warm && hot, key, x, y, 120, 120, 60, white, .83f);
      if(!warm)
      {
        box(key + "Base", x, y, 120, 120, color, 60, 1, .83f);
      }
      resource(key, id, x + 8, y + 28, 104, 64, 13);
      if(!warm && m.lockedApps.count(id)) pill(key + "Lock", "잠금", x + 60, y + 78, 74, 38, false, 0x172738, white, 18);
      if(!warm) text(key + "Title", x - 20, y + 132, 160, 41, name, 21, hot ? white : quiet, hot, true);
      continue;
    }
    const auto& photos = lib.sections[ForYou];
    auto        group  = tile(!warm && hot, key, x, y, 461, 260, 21);
    resource(key + "Cover", photos[(i + index * 5) % photos.size()], x, y, 461, 260, 21);
    if(!warm)
    {
      fade(key + "Shade", x, y, 461, 260, {false, .1f, 1, 0, .98f}, 21);
      box(key + "Base", x + 21, y + 168, 72, 72, color, 36, 1, .83f);
      text(key + "Title", x + 113, y + 161, 316, 46, name, 26, white, true);
      text(key + "State", x + 113, y + 205, 316, 35, state, 19, update ? blue : quiet);
    }
    resource(key, id, x + 26, y + 184, 62, 40, 8);
  }
  markShelf(begin, warm);
}

void Screen::appStore()
{
  const int last  = int(rows.size()) - 1;
  const int first = m.row == Model::Shortcuts ? last : m.row >= Model::FirstShelf ? m.row - 1
                                                                                  : 0;
  if(!first)
  {
    resource("storeHero", lib.covers[1], 0, -216, 1920, 1080);
    fade("storeShadow", 0, 0, 1920, 453, {true, .05f, .91f, .99f, .2f});
    fade("storeFade", 0, 0, 1920, 453, {false, .34f, 1, 0, 1});
    box("storeFloor", 0, 452, 1920, 628, ink);
    fade("storeTop", 0, 0, 1920, 152, {false, 0, 1, .78f, 0});
    text("storeTitle", 84, 149, 1233, 77, "즐겨 쓰는 앱을 한곳에서", 53, white, true);
    text("storeCount", 87, 231, 1100, 49, "설치된 앱   " + to_string(m.installed.size()) + "      ·      업데이트   " + to_string(m.updates.size()), 23, quiet);
    for(int i = 0; i < 3; ++i)
      pill("filter" + to_string(i), libraryFilters[i], 86 + 208 * i, 302, 188, 62, m.row == Model::Banner && m.hero == i, 0x30323b, white, 22);
  }
  const float y = first ? 145 : 484;
  storeRow(first, y);
  if(first < last)
    storeRow(first + 1, first ? 560 : 777);
  else
  {
    const float footer = first ? 588 : 796;
    text("storeSettings", 84, footer - 87, 960, 56, "앱 관리", 29, white, true);
    actionBar(footer);
  }
}
void Screen::heroPanel()
{
  const auto  start = elements.size();
  const bool  live = m.tab == Live, game = m.tab == Game;
  const bool  onHero = m.row == Model::Banner;
  int         i      = m.row == Model::Featured ? m.col : 0;
  const auto& items  = rows.front();
  if(onHero || m.row == Model::Navigation) i = m.hero % items.size();
  int         id     = m.large(items.at(i));
  const float bottom = game ? 725 : 675;
  resource("banner", id, 0, -132, 1920, 1080);
  resource("hveil", lib.shadeX, 0, 0, 1920, 1080);
  resource("vveil", lib.shadeY, 0, 0, 1920, bottom);
  box("floor", 0, bottom - 1, 1920, 1081 - bottom, ink);
  fade("topShade", 0, 0, 1920, 171, {false, 0, 1, .87f, 0});
  if(game)
  {
    box("gameTint", 0, 0, 1920, 1080, 0x301152, 0, .32f);
    fade("purple", 0, 0, 1450, 1080, {true, 0, 1, .93f, 0});
    elements.back().color = 0x251244;
  }
  const unsigned accent = game ? 0xd4a2ff : live ? 0xff87a4
                                                 : 0x78e0cd;
  string         badge  = game ? "N O V A    /    G A M I N G" : live ? "LIVE     •     " + m.station(items.at(i))
                                                                      : "N O V A    /    D A I L Y +";
  text("brand", 87, 152, 1050, 44, badge, 24, accent, true);
  text("hubTitle", 80, 196, 1175, 98, live || game ? m.itemTitle(id) : serviceNames[i], 68, white, true);
  string copy = live ? "20:00 – 20:30     ·     " + string(genres[m.filter]) + "     ·     실시간 방송" : game ? "게임 허브     ·     " + string(m.controller ? "컨트롤러 연결됨" : "컨트롤러 미연결")
                                                                                                               : serviceInfo[i];
  text("hubCopy", 86, 293, 1200, 54, copy, 26, 0xe0e5ed);
  pill("hubButton", live ? "시청하기" : "자세히 보기", 86, 361, 202, 57, onHero, game ? 0x583882 : 0x273447);
  if(live || game)
  {
    if(game) markGamePart(start, GamePart::Backdrop);
    const auto cardsStart = elements.size();
    text("hubRowTitle", 84, 449, 1120, 56, live ? m.filter ? string(genres[m.filter]) + " 추천 방송" : "지금 방송 중" : "추천 게임", 31, white, true);
    for(int n = 0; n < int(items.size()); ++n)
    {
      const int    photo = items[n];
      const string k     = "feature" + to_string(n);
      float        x = 84 + 355 * n, w = 328, h = live ? 185 : 238;
      auto         group = tile(m.row == Model::Featured && m.col == n, k, x, 524, w, h, 18);
      resource(k, photo, x, 524, w, h, 18);
      fade(k + "Shade", x, 524, w, h, {false, .18f, 1, 0, .89f}, 18);
      if(live)
      {
        box(k + "Flag", x + 14, 539, 74, 32, 0xe33457, 8);
        text(k + "Air", x + 14, 539, 74, 32, "LIVE", 17, white, true, true);
        box(k + "Track", x + 16, 685, 294, 5, 0x687485, 3);
        box(k + "Bar", x + 16, 685, 125, 5, 0xfc4c74, 3);
        text(k + "Station", x + 1, 718, w, 48, m.station(photo), 22, quiet, true);
      }
      else
      {
        box(k + "Rank", x + 17, 541, 54, 47, 0x160b32, 13, .87f);
        text(k + "Num", x + 17, 541, 54, 47, "0" + to_string(n + 1), 22, 0xdfb9ff, true, true);
      }
      text(k + "Caption", x + 17, live ? 619 : 688, w - 30, 53, m.itemTitle(photo), 27, white, true);
    }
    text("actionTitle", 85, 794, 960, 56, game ? "컨트롤러 및 게임 서비스" : "채널 가이드", 29, white, true);
    if(game) markGamePart(cardsStart, GamePart::Cards);
    const auto actionsStart = elements.size();
    actionBar(874);
    if(game) markGamePart(actionsStart, GamePart::Devices);
    if(live) text("guideNote", 85, 979, 1600, 46, "편성표에서 채널과 시간대를 선택해 시청을 예약할 수 있어요.", 22, quiet);
  }
  else
  {
    for(int j = 0; j < int(items.size()); ++j)
    {
      const bool  current = i == j;
      const float x       = 333 + j * 35 + (j > i ? 25 : 0);
      box("serviceDot" + to_string(j), x, 386, current ? 34 : 10, 10, current ? white : quiet, 5);
      const float  cx    = 146 + j * 202;
      const string k     = "service" + to_string(j);
      auto         group = tile(m.row == Model::Featured && m.col == j, k, cx - 60, 495, 120, 120, 60, white, .83f);
      box(k, cx - 60, 495, 120, 120, accents[j], 60, 1, .83f);
      icon(k + "Icon", serviceIcons[j], cx - 30, 525, 60);
      text(k + "Label", cx - 92, 634, 184, 46, serviceNames[j], 22, white, true, true);
    }
    const bool here    = m.row == Model::Shortcuts;
    const int  slide   = here ? m.col : 0;
    const int  service = dailyPromos[slide];
    box("promoPlate", 84, 732, 1752, 301, 0x172935, 24);
    resource("promoPhoto", m.large(items[service % items.size()]), 756, 732, 1080, 301, 24);
    fade("promoFade", 756, 732, 1080, 301, {true, .02f, .68f, 1, 0}, 24);
    elements.back().color = 0x172935;
    text("promoTitle", 139, 775, 702, 63, serviceNames[service], 40, white, true);
    text("promoDesc", 141, 848, 645, 49, serviceInfo[service], 25, 0xd0dce7);
    pill("promoOpen", "자세히 보기", 140, 927, 206, 61, here, 0x365163, white, 22);
    for(int j = 0; j < int(std::size(dailyPromos)); ++j)
      box("promoDot" + to_string(j), 389 + j * 30, 953, 10, 10, j == slide ? white : 0x72818c, 5);
  }
}
void Screen::gameFooter()
{
  text("gameFooter", 86, 708, 1040, 62, "게임 활동 및 옵션", 30, white, true);
  for(int i = 0; i < int(std::size(gameOptions)); ++i)
  {
    const float  x   = 244 + 356 * i;
    const bool   hot = m.row == Model::GameOptions && m.col == i;
    const string key = "gameOption" + to_string(i);
    box(key, x - 50, 810, 100, 100, hot ? white : 0x302743, 50);
    icon(key + "Icon", gameOptionIcons[i], x - 23, 837, 46, hot ? ink : 0xdfc8fe);
    text(key + "Title", x - 145, 929, 290, 53, gameOptions[i], 23, white, hot, true);
  }
}
void Screen::hub()
{
  if(m.tab == Art)
    art();
  else if(m.tab == Apps)
    appStore();
  else if(m.tab == Game && !m.legacyGame())
    gamingHub();
  else
    heroPanel();
}

void Screen::servicePanel()
{
  const int   i     = m.option;
  const auto& items = lib.sections[Daily];
  box("servicesMask", 0, 0, 1920, 1080, 0x030914, 0, .79f);
  box("serviceCard", 340, 183, 1240, 710, 0x132338, 36);
  resource("servicePhoto", m.large(items[i % items.size()]), 365, 208, 1190, 363, 24);
  fade("serviceShade", 365, 208, 1190, 363, {true, 0, 1, .77f, 0}, 24);
  box("serviceDisc", 413, 260, 90, 90, accents[i], 45);
  icon("serviceGlyph", serviceIcons[i], 433, 280, 50);
  text("serviceName", 410, 376, 900, 88, serviceNames[i], 58, white, true);
  text("serviceDesc", 413, 464, 1050, 54, serviceInfo[i], 27);
  text("servicePager", 412, 600, 1050, 45, "DAILY+     /     서비스 미리보기     " + to_string(i + 1) + "  /  6", 22, blue, true);
  pill("serviceAction", m.services[i] ? dailyUndo[i] : dailyActions[i], 413, 677, 338, 74, true);
  text("serviceHint", 412, 779, 1080, 60, "좌우로 서비스 변경     ·     Enter 선택     ·     Esc 닫기", 23, quiet);
}
} // namespace TvHome
