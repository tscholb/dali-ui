// SPDX-License-Identifier: Apache-2.0
#include <cstdlib>
#include <stdexcept>
#include "home-screen.h"

namespace TvHome
{
namespace
{
constexpr const char* entries[] = {"overlay", "plain", "solo", "off", "legacy", "window"};

enum class Target
{
  Controller,
  Console,
  App,
  Inputs,
  Manage,
  Settings,
  Saved
};
struct Shortcut
{
  Target      target;
  string      label;
  const char* icon;
  int         id = -1;
};

// Use the same objects for focus order, artwork and activation. The demo
// services are catalog apps, so their normal install and PIN rules apply.
std::vector<Shortcut> gameShortcuts(const Model& m)
{
  std::vector<Shortcut> result{{Target::Controller, "컨트롤러", "game"}};
  if(!m.legacyGame())
  {
    constexpr int port = 2;
    const int     type = m.devices.names.at(port);
    result.push_back({Target::Console, ports[port], deviceIcons[type], port});
    const auto& appsInStore = m.lib.sections[Apps];
    for(size_t i = 0; i < std::min<size_t>(4, appsInStore.size()); ++i)
    {
      const int id = appsInStore[i];
      result.push_back({Target::App, m.itemTitle(id), nullptr, id});
    }
  }
  result.push_back({Target::Inputs, "연결 기기", "inputs"});
  result.push_back({Target::Manage, "게임 앱", "apps"});
  result.push_back({Target::Settings, "게임 설정", "gear"});
  result.push_back({Target::Saved, "보관함", "bookmark"});
  return result;
}
} // namespace

GameConfig GameConfig::environment()
{
  return {std::getenv("TV_HOME_GAME_ENTRY"), std::getenv("TV_HOME_GAME_LAYERS"),
          std::getenv("TV_HOME_GAME_BLUR"), std::getenv("TV_HOME_GAME_SHARED")};
}

void Model::configureGame(GameConfig options)
{
  auto match = std::find(std::begin(entries), std::end(entries), string(options.entry ? options.entry : "overlay"));
  if(match == std::end(entries)) throw std::runtime_error("TV_HOME_GAME_ENTRY expects overlay, plain, solo, off, legacy or window");
  gameEntry = static_cast<GameEntry>(match - entries);
  const bool bypass = legacyGame() || gameEntry == GameEntry::Off;
  const bool noArt  = bypass || gameEntry == GameEntry::Plain;
  const string layers = options.layers ? options.layers : (noArt ? "0" : "1");
  if(layers.size() != 1 || layers.find_first_of("01248") == string::npos)
    throw std::runtime_error("--game-layers expects 0, 1, 2, 4 or 8");
  gameLayers = layers[0] - '0';
  const string factor = options.blur ? options.blur : "0";
  if(factor == "0") gameBlur = 0.f;
  else if(factor == "0.25") gameBlur = .25f;
  else if(factor == "0.5") gameBlur = .5f;
  else if(factor == "1" || factor == "1.0") gameBlur = 1.f;
  else throw std::runtime_error("--game-blur expects 0, 0.25, 0.5 or 1");
  const string shared = options.shared ? options.shared : "0";
  if(shared != "0" && shared != "1") throw std::runtime_error("TV_HOME_GAME_SHARED expects 0 or 1");
  gameShared = shared == "1";
  if(noArt && gameLayers) throw std::runtime_error("Use overlay, solo or window for setup artwork");
  if(bypass && gameBlur) throw std::runtime_error("Blur requires a setup screen");
}

const char* Model::gameEntryName() const
{
  return entries[static_cast<int>(gameEntry)];
}

const char* Model::gamePhase() const
{
  if(tab != Game) return "outside";
  switch(setup.page)
  {
    case GameSetup::Welcome:
      return "welcome";
    case GameSetup::Controller:
      return "controller";
    case GameSetup::Preference:
      return "preference";
    case GameSetup::Closed:
      break;
  }
  if(dialog >= 0 || panel != Panel::None || multi.active()) return "detail";
  if(row >= FirstShelf || row == GameOptions) return "list";
  return row == Navigation ? "tab" : "hub";
}

void Model::beginGameSetup()
{
  if(needsGameSetup()) setup = {GameSetup::Welcome, false, false, controller, gamePreference};
}

void Model::gameSetupKey(const string& key, bool ok, bool back)
{
  if(back)
  {
    if(setup.page == GameSetup::Welcome)
    {
      setup.page = GameSetup::Closed;
      row        = Navigation;
      col        = Game;
    }
    else
      setup.page = setup.page == GameSetup::Preference ? GameSetup::Controller : GameSetup::Welcome;
    return;
  }
  const int dx = (key == "Right") - (key == "Left");
  if(setup.page == GameSetup::Welcome)
  {
    if(dx) setup.skip = dx > 0;
    if(!ok) return;
    if(!setup.skip)
    {
      setup.page = GameSetup::Controller;
      return;
    }
  }
  else if(setup.page == GameSetup::Controller)
  {
    if(dx) setup.connect = dx > 0;
    if(ok) setup.page = GameSetup::Preference;
    return;
  }
  else
  {
    setup.preference = std::clamp(setup.preference + dx, 0, int(std::size(gameTypes)) - 1);
    if(!ok) return;
    controller     = setup.connect;
    gamePreference = setup.preference;
  }
  setup.page = GameSetup::Closed;
  setup.done = true;
}

std::vector<string> Model::gameActions() const
{
  std::vector<string> labels;
  for(const auto& item : gameShortcuts(*this)) labels.push_back(item.label);
  return labels;
}

bool Model::directGameInput() const
{
  return tab == Game && row == Shortcuts && gameShortcuts(*this).at(col).target == Target::Console;
}

void Model::gameAction()
{
  const auto item = gameShortcuts(*this).at(col);
  switch(item.target)
  {
    case Target::Console:
      open(Panel::Inputs);
      enterInput(item.id);
      break;
    case Target::App:
      openItem(item.id);
      break;
    case Target::Inputs:
      open(Panel::Inputs);
      break;
    case Target::Manage:
      filter = 1;
      open(Panel::Manage);
      break;
    case Target::Saved:
      open(Panel::Saved);
      break;
    case Target::Controller:
    case Target::Settings:
      open(Panel::Gaming);
      option = item.target == Target::Settings ? 1 : 0;
      break;
  }
}

void Screen::gameSetup()
{
  // Opaque even in plain mode. Never tag these transient views as tab content.
  const auto            first          = elements.size();
  const auto&           setup          = m.setup;
  const int             step           = int(setup.page) - 1;
  constexpr unsigned    violet         = 0xc6afff;
  constexpr const char* titles[]       = {"게이밍 허브 시작하기", "컨트롤러 설정", "어떤 게임을 좋아하세요?"};
  constexpr const char* descriptions[] = {
    "추천 게임과 게임 앱, 연결한 콘솔을 한곳에서 만나보세요.",
    "지금 연결하거나 나중에 컨트롤러 메뉴에서 설정하세요.",
    "선택한 취향에 따라 아래 게임 목록의 순서가 달라집니다."};
  box("setupBase", 0, 0, 1920, 1080, 0x211336);
  // Preserve the original first photo. Additional layers are independent
  // FHD textures unless a catalog binding or the sharing control overrides it.
  for(int i = 0; i < m.gameLayers; ++i)
  {
    const int id = i && !m.gameShared ? lib.setupExtra.at(i - 1) : lib.setupArt.at(step);
    const string key = i ? "setupArt" + to_string(i + 1) : "setupArt";
    if(id < 0) image(key, "generated:rgba8888", 0, 0, 1920, 1080);
    else resource(key, id, 0, 0, 1920, 1080);
    elements.back().gamePart = GamePart::SetupArt;
    if(i) elements.back().alpha = .3f / (m.gameLayers - 1);
  }
  if(m.gameBlur > 0.f) elements.push_back({"setupBlur", Kind::Blur, 0, 0, 1920, 1080, ""});
  fade("setupWash", 0, 0, 1920, 1080, {true, .09f, .86f, 1, .06f});
  elements.back().color = 0x140d29;
  fade("setupFloor", 0, 0, 1920, 1080, {false, .52f, 1, 0, .96f});
  elements.back().color = 0x100a20;
  icon("setupGlyph", "game", 112, 97, 46, violet);
  text("setupBrand", 175, 96, 700, 48, "NOVA   /   게이밍 허브", 27, white, true);
  for(int i = 0; i < 3; ++i)
    box("setupStep" + to_string(i), 114 + 83 * i, 348, 73, 6, i <= step ? violet : 0x514362, 3);
  text("setupIndex", 380, 329, 200, 44, to_string(step + 1) + "   /   3", 22, violet, true);
  text("setupTitle" + to_string(step), 108, 392, 1250, 112, titles[step], 70, white, true);
  text("setupDescription", 114, 518, 1180, 64, descriptions[step], 30, 0xe8e2f4);
  if(setup.page == GameSetup::Preference)
  {
    for(int i = 0; i < int(std::size(gameTypes)); ++i)
      pill("setupType" + to_string(i), gameTypes[i], 114 + i * 203, 664, 181, 76, i == setup.preference, 0x413359, white, 27);
  }
  else
  {
    const bool welcome = setup.page == GameSetup::Welcome;
    const bool second  = welcome ? setup.skip : setup.connect;
    pill("setupFirst", welcome ? "시작하기" : "나중에", 114, 664, 226, 76, !second, 0x413359, white, 27);
    pill("setupSecond", welcome ? "건너뛰기" : "연결하기", 361, 664, 226, 76, second, 0x413359, white, 27);
  }
  text("setupHint", 114, 931, 1320, 53, step == 2 ? "←  →   취향 선택      Enter   완료      Esc   이전" : "←  →   항목 이동      Enter   선택      Esc   뒤로", 24, 0xd9cfea);
  text("setupDemo", 114, 987, 1080, 40, "데모   ·   기기 연결과 설정은 이번 실행에만 적용됩니다.", 20, quiet);
  for(auto i = first; i < elements.size(); ++i) elements[i].setupContent = true;
}

void Screen::gamingHub()
{
  const auto& items    = rows.front();
  const int   selected = m.row == Model::Featured ? m.col : m.hero;
  const int   card     = items.at(selected);
  const auto  first    = elements.size();
  resource("banner", m.large(card), 0, -172, 1920, 1080);
  resource("hveil", lib.shadeX, 0, 0, 1920, 1080);
  resource("vveil", lib.shadeY, 0, 0, 1920, 714);
  box("gameFloor", 0, 712, 1920, 368, 0x140f25);
  box("gameTint", 0, 0, 1920, 1080, 0x331264, 0, .16f);
  fade("gameWash", 0, 0, 1550, 1080, {true, .04f, 1, .89f, 0});
  elements.back().color = 0x1c1039;
  fade("gameTop", 0, 0, 1920, 160, {false, 0, 1, .8f, 0});
  icon("gameMark", "game", 86, 165, 37, 0xd1b5ff);
  text("gameHeading", 138, 157, 800, 54, "게이밍 허브", 28, 0xd1b5ff, true);
  text("hubTitle", 80, 216, 1120, 102, m.itemTitle(card), 74, white, true);
  text("gameStatus", 87, 319, 1090, 42, string("게임 미리보기    ·    ") + (m.controller ? "컨트롤러 연결됨" : "컨트롤러 미연결"), 24, 0xe2dbf5);
  pill("hubButton", "자세히 보기", 86, 385, 198, 62, m.row == Model::Banner, 0x523980);
  markGamePart(first, GamePart::Backdrop);

  const auto start = elements.size();
  const int  count = int(items.size());
  const int  left  = std::clamp(selected - 2, 0, std::max(0, count - Model::CardsVisible));
  text("gameRecommendations", 84, 474, 900, 52, "추천 게임", 30, white, true);
  text("gameIndex", 1734, 478, 102, 45, to_string(selected + 1) + "   /   " + to_string(count), 22, 0xd4c8ed, true, true);
  for(int i = left; i < std::min(count, left + Model::CardsVisible); ++i)
  {
    const float  x     = 84 + 445 * (i - left);
    const string key   = "gameCard" + to_string(i);
    auto         group = tile(m.row == Model::Featured && selected == i, key, x, 549, 417, 234, 19);
    resource(key, items[i], x, 549, 417, 234, 19);
    fade(key + "Shade", x, 549, 417, 234, {false, .46f, 1, 0, .94f}, 19);
    text(key + "Title", x + 21, 720, 375, 52, m.itemTitle(items[i]), 27, white, true);
  }
  markGamePart(start, GamePart::Cards);

  const auto bar = elements.size();
  text("gameController", 84, 813, 225, 51, "컨트롤러", 28, white, true);
  box("gameDivider", 290, 832, 2, 190, 0x54466f);
  text("gameServices", 348, 813, 900, 51, "앱 및 기기", 28, white, true);
  const auto buttons = gameShortcuts(m);
  for(int i = 0; i < int(buttons.size()); ++i)
  {
    const auto&  item  = buttons[i];
    const bool   hot   = m.row == Model::Shortcuts && m.col == i;
    const float  x     = i ? 352 + (i - 1) * 171 : 94;
    const string key   = "gameDevice" + to_string(i);
    const int    style = item.target == Target::App ? m.shortcutId(item.id) : -1;
    auto         group = tile(hot, key, x, 891, 104, 104, 52);
    box(key, x, 891, 104, 104, style >= 0 ? appColors[style] : i ? 0x403458
                                                                 : 0x6641aa,
        52);
    if(item.target == Target::App)
      resource(key + "Logo", item.id, x + 8, 918, 88, 50, 8);
    else
      icon(key + "Icon", item.icon, x + 29, 920, 46);
    if(!i && m.controller) box("gameConnected", x + 82, 894, 20, 20, 0x55e4b0, 10);
    text(key + "Name", x - 29, 1008, 162, 46, i ? item.label : m.controller ? "연결됨"
                                                                            : "연결하기",
         21, hot ? white : 0xdbd3eb, hot, true);
  }
  markGamePart(bar, GamePart::Devices);
}
} // namespace TvHome
