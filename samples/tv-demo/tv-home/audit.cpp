// SPDX-License-Identifier: Apache-2.0
#include <dali/dali.h>
#include <dali/devel-api/adaptor-framework/image-loading-devel.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include "home-model.h"
#include "home-measurement.h"
namespace TvHome
{
namespace
{
void require(bool ok, const string& msg)
{
  if(!ok) throw std::runtime_error(msg);
}

auto checkedKeys(Model& m, const Library& lib)
{
  return [&](std::initializer_list<const char*> seq)
  {
    for(auto k : seq)
    {
      require(m.key(k), string("unexpected quit on ") + k);
      std::set<string> seen;
      for(const auto& n : m.scene())
      {
        require(seen.insert(n.key).second, "duplicate node " + n.key);
        require(n.w > 0 && n.h > 0, "invalid dimensions " + n.key);
        if(n.kind == Kind::Image && !n.generatedLayer()) require(bool(std::ifstream(lib.imagePath(n.content))), "missing " + n.content);
      }
    }
  };
}

void checkChannelsAndApps(const Library& lib)
{
  using Page = AppPopup::Page;
  using Task = AppPopup::Task;
  Model m(lib);
  auto keys = checkedKeys(m, lib);

  keys({"F3", "Return"});
  const int first = m.dialog;
  require(m.panel == Panel::Guide && m.playing && first == m.programme(0, 0), "guide key");
  keys({"F4", "Down", "F2", "Left", "Down", "Escape"});
  require(m.channelMenu.category == -1 && m.channelMenu.group == 0 && m.channelMenu.focus == 1, "cancel category without changing focus");
  keys({"Left", "Down", "Return"});
  require(m.channelMenu.open && m.channelRows() == std::vector<int>{1} && m.dialog == first && m.viewer().lastMedia == first, "favourite without tuning");
  keys({"Left", "Down", "Return", "Return", "Left", "Up", "Return"});
  require(m.channelRows().empty() && m.channelMenu.hidden.count(1), "hidden favourite");
  keys({"Left", "Up", "Return", "Return", "Page_Up"});
  require(m.playing && !m.channelMenu.open && m.dialog == m.programme(2, 0), "channel up skips hidden");
  keys({"Page_Down", "Escape", "Escape"});
  require(m.dialog < 0 && m.viewer().lastMedia == first && m.panel == Panel::None, "return to home from guide");
  keys({"Return", "F4", "Down", "Escape"});
  require(m.playing && m.dialog == first && !m.channelMenu.open, "cancel channel change");
  keys({"F4", "Left", "Down", "Down", "Return", "Down", "Return", "Left", "Up", "Return", "Return"});
  require(m.playing && m.channelMenu.hidden.empty() && m.dialog == m.programme(1, 0), "restore and tune favourite");
  keys({"F3", "Down", "Escape"});
  require(m.playing && m.dialog == m.programme(1, 0), "back from guide restores broadcast");
  keys({"F3", "Down", "Return", "Escape", "Escape"});
  require(m.playing && m.dialog == m.programme(2, 0), "guide restored stale broadcast");

  keys({"Home", "Down", "Right", "Right", "Return", "Home", "Down", "F2", "Up", "Return"});
  const auto original = m.appOrder;
  require(m.sorting == SortStep::Preview && m.sortedApps[0] == 2 && m.sortedApps[1] == 0 && m.appUses[2] == 1, "stable usage preview");
  keys({"Right", "Return"});
  require(m.editing && m.sorting == SortStep::Button && m.appOrder == original && m.draftApps == original, "undo usage sort");
  keys({"Return", "Return"});
  require(!m.editing && m.appOrder[0] == 2 && m.appOrder[1] == 0, "commit usage sort");
  keys({"Home", "Down", "F2", "Down", "Return", "Home", "Down", "F2", "Up", "Return", "Return"});
  require(m.visibleApps == Model::AppCount - 1 && m.appOrder.back() == 2, "usage sort restored hidden app");

  auto appsTab = [&]
  { keys({"Home", "Up", "Up", "Right", "Right", "Right", "Right", "Right", "Return"}); };
  appsTab();
  keys({"Return"});
  const int id = m.dialog;
  require(m.installed.count(id) && m.hasHoldAction(), "installed app detail");
  keys({"Down", "Return", "0", "0", "0", "0"});
  require(m.appPopup.page == Page::Pin && m.appPopup.error && m.appPopup.input.empty() && !m.lockedApps.count(id), "rejected PIN");
  keys({"Return", "Right", "Return", "Right", "Return", "Left", "Left", "Down", "Return"});
  require(m.appPopup.page == Page::Closed && m.lockedApps.count(id), "lock with on-screen digits");
  keys({"F2", "Down", "Return", "Right", "Return"});
  require(m.appPopup.page == Page::Menu && m.updates.count(id), "cancel reinstall");
  keys({"Return", "Return"});
  require(m.appPopup.page == Page::Pin && m.appPopup.task == Task::Reinstall, "reinstall authentication");
  keys({"1", "2", "3", "4"});
  require(m.appPopup.page == Page::Done && !m.updates.count(id) && m.lockedApps.count(id), "reinstall state");
  keys({"Return", "Return", "0", "0", "0", "0"});
  require(m.appPopup.error && !m.playing && m.appPopup.task == Task::Launch, "failed PIN launched app");
  keys({"1", "0", "BackSpace", "2", "3", "4"});
  require(m.playing && m.viewer().lastMedia == id, "launch with PIN correction");
  keys({"Home", "Return"});
  require(!m.playing && m.appPopup.page == Page::Pin && m.appPopup.task == Task::Resume, "resume needs PIN");
  keys({"Escape", "Return", "1", "2", "3", "4"});
  require(m.playing && m.dialog == id, "resume after PIN");
  const int shortcut = m.shortcutId(id);
  keys({"Home", "Down"});
  for(int i = 0; i < m.visibleApps && m.appOrder[m.col] != shortcut; ++i) keys({"Right"});
  if(shortcut >= 0 && m.col < m.visibleApps)
  {
    const auto uses = m.appUses[shortcut];
    keys({"Return"});
    require(m.appPopup.page == Page::Pin && m.appPopup.task == Task::Shortcut && m.appUses[shortcut] == uses, "shortcut bypassed PIN");
    keys({"1", "2", "3", "4"});
    require(m.app == shortcut && m.appUses[shortcut] == uses + 1, "shortcut authenticated");
  }
  appsTab();
  keys({"Menu", "Return", "1", "2", "3", "4"});
  require(!m.lockedApps.count(id) && m.dialog < 0, "unlock from shelf");
  for(size_t r = 0; r < m.rails().size(); ++r) keys({"Down"});
  keys({"Return", "F2"});
  require(m.panel == Panel::Manage && m.appPopup.page == Page::Menu && m.appPopup.id == id, "installed app management");
  keys({"Return", "1", "2", "3", "4", "Return", "Right", "Return"});
  require(m.appPopup.page == Page::Pin && m.appPopup.task == Task::Remove, "delete needs PIN");
  keys({"Escape", "Return", "1", "2", "3", "4"});
  require(!m.installed.count(id) && !m.lockedApps.count(id) && m.viewer().lastMedia != id, "remove clears lock and resume");
  std::cout << "PASS: channel list, guide return, favourites, usage sort, app PIN and reinstall\n";
}

void checkMediaFlows(const Library& lib)
{
  using Page = MultiView::Page;
  Model m(lib);
  auto keys = checkedKeys(m, lib);
  auto present = [&](const string& key)
  {
    for(const auto& e : m.scene())
      if(e.key == key) return true;
    return false;
  };
  keys({"Up", "Up", "Left", "Left", "Return", "Right", "Return", "Home"});
  require(m.viewer().lastInput == 1, "HDMI before channel search");
  keys({"Up", "Up", "Left", "Left", "Left", "Return", "m", "u", "s", "e", "F2", "Return"});
  const int live = m.programme(4, 0);
  require(m.playing && m.dialog == live && m.viewer().lastMedia == live && m.viewer().lastInput < 0, "tune from search");
  keys({"F4", "Down", "Escape", "F3"});
  require(m.panel == Panel::Guide, "guide from search broadcast");
  keys({"Escape"});
  require(m.playing && m.dialog == live && m.panel == Panel::Search, "return to search broadcast");
  keys({"Escape"});
  require(m.search.query() == "muse" && m.search.result == 0 && m.dialog < 0, "search result focus");
  keys({"Return", "Home", "Return"});
  require(m.dialog == live && m.playing, "resume broadcast from search");

  keys({"Home", "Up", "Up", "Left", "Return", "Up", "Up", "Left", "Return"});
  require(m.multi.page == Page::Pick && !present("mv1Image"), "quick multi view");
  keys({"Right", "Return"});
  require(m.multi.sources[0] == 0 && m.multi.sources[1] == 2 && present("mv1Image"), "split sources");
  keys({"Return", "Return"});
  require(m.multi.full && !present("mv0Image") && present("mv1Image"), "maximize hides other pane");
  keys({"Escape", "Return", "Right", "Return", "Right", "Return", "Right", "Return"});
  require(m.multi.layout == MultiView::Layout::Inset && m.multi.size == 1 && m.multi.corner == 1, "PIP geometry");
  keys({"Right", "Return"});
  require(m.multi.inset == 0 && m.multi.focus == 1, "swap while keeping the selected source");
  keys({"Escape", "Down", "Left", "Return"});
  require(m.multi.sources[1] == 1 && m.multi.focus == 1, "switch focused source");
  keys({"Return", "Right", "Right", "Right", "Right", "Right", "Right", "Return"});
  require(m.multi.sources[1] < 0 && !present("mv1Image"), "remove pane");
  keys({"Return", "Escape"});
  require(m.multi.page == Page::Watch && m.multi.sources[1] < 0, "cancel re-adding a pane");
  keys({"Return", "Return", "F5"});
  require(!m.multi.active() && m.panel == Panel::Settings && m.settings.button == -1, "restore quick settings");
  keys({"Home", "Up", "Up", "Left", "Left", "Return", "Down", "Down", "Down", "Return"});
  require(m.multi.page == Page::Approve && !present("mv1Image"), "approval before phone image");
  keys({"Right", "Return"});
  require(!m.multi.active() && m.inputTiles() && m.option == MultiView::Phone, "deny sharing");
  keys({"Return", "Return"});
  require(m.multi.sources[1] == MultiView::Phone && present("mv1Image"), "allow sharing");
  keys({"Escape", "Up", "Return", "Up", "Right", "Return", "Down"});
  require(m.devices.page == InputPage::UsbList && m.viewer().usb.filter == 1, "photo filter");
  if(m.usbItems().empty()) return;
  keys({"F2", "Return", "Escape"});
  require(m.viewer().photos.empty() && m.transfer.marked.empty(), "discard pending transfer");
  keys({"Up", "Right", "Right", "Right", "Right", "Return", "Return"});
  require(m.transfer.marked.size() == 1, "start transfer using remote");
  const bool pair = m.usbItems().size() > 1;
  if(pair) keys({"Right", "Return"});
  const size_t count = pair ? 2 : 1;
  keys({"Up", "Return"});
  require(m.transfer.page == Transfer::Page::Sent && m.viewer().photos.size() == count, "transfer selections");
  keys({"Return", "Return", "Up", "Down", "Right", "Escape"});
  require(m.panel == Panel::Gallery && m.viewer().mats.empty(), "cancel mat");
  keys({"Up", "Down", "Right", "Return"});
  const int first = m.gallery.at(0);
  require(m.artMat(first).style == 2 && m.artMat(first).colour == 1, "save mat");
  keys({"Right", "Escape"});
  require(m.panel == Panel::ArtLibrary && m.option == int(pair), "restore selected photo");
  keys({"Escape", "F2", "Return", "F2"});
  require(m.transfer.page == Transfer::Page::Sent && !m.transfer.added && m.viewer().photos.size() == count, "no duplicate import");
  keys({"Escape", "Home", "Up", "Up", "Right", "Return", "Down", "Right", "Right", "Right", "Return"});
  require(m.collection == Collection::Photos && m.gallery == m.viewer().photos, "my photos");
  keys({"F2", "Up"});
  require(!m.advanceSlide() && m.option == 0 && m.matDraft.style == 2, "pause slide during mat edit");
  keys({"Escape"});
  if(pair) require(m.advanceSlide() && m.option == 1, "resume slideshow");
  keys({"Home", "Up", "Up", "Right", "Return", "Down", "Return"});
  require(m.panel == Panel::Gallery && m.gallery == std::vector<int>{m.viewer().photos.back()}, "resume most recent artwork");
  keys({"Escape", "Right", "Right", "Right", "Right", "Return"});
  require(m.collection == Collection::History && m.gallery.size() == count &&
          m.gallery.front() == m.viewer().photos.back(), "recent art is unique and newest first");
  keys({"Home", "Up", "Up", "Right", "Return"});
  const auto viewed = m.viewer().history;
  keys({"Return", "Down", "Return", "Escape"});
  require(m.viewer().history == viewed, "preview did not create viewing history");
  keys({"Home"});
  m.profiles.active = -1;
  require(m.viewer().history.empty() && m.viewer().photos.empty() && !m.artMat(first).style, "private art state");
  std::cout << "PASS: search resume, multi view, device approval, USB transfer, art history and mats\n";
}
void checkGamingHub(const Library& lib)
{
  Model m(lib);
  auto keys = checkedKeys(m, lib);
  auto has = [&](const string& key)
  {
    const auto scene = m.scene();
    return std::any_of(scene.begin(), scene.end(), [&](const Element& e) { return e.key == key; });
  };
  keys({"Up", "Up", "Right", "Right", "Right"});
  require(has("gameServices") && !has("setupBase"), "tab preview consumed first-use setup");
  keys({"Return"});
  require(has("setupTitle0") && has("setupArt") && has("gameCard0"), "layered welcome");
  for(const auto& e : m.scene())
  {
    if(e.key.rfind("setup", 0) == 0) require(!e.tabContent, "cached a setup view");
    if(e.key == "setupArt") require(e.id == lib.setupArt[0] && e.gamePart == GamePart::SetupArt, "setup art binding");
  }
  keys({"F3", "Down", "Return", "Right", "Return", "Right", "Escape"});
  require(m.panel == Panel::None && has("setupTitle1") && !m.controller, "setup modal and draft");
  keys({"Escape", "Escape"});
  require(!m.setup.done && !m.controller && !m.gamePreference && m.row == Model::Navigation, "cancel setup");
  keys({"Down", "Return", "Right", "Return", "Right", "Return"});
  require(m.setup.done && m.controller && m.gamePreference == 1 && m.row == Model::Banner && !has("setupArt"), "apply setup");
  keys({"Home", "F7"});
  require(has("gameCard0Ring") && !has("setupBase"), "repeat visit");
  for(size_t i = 1; i < m.rails().front().size(); ++i) keys({"Right"});
  const int chosen = m.col;
  require(has("gameCard" + std::to_string(chosen) + "Ring"), "recommendations scroll to last card");
  keys({"Down", "Right", "Return"});
  require(m.panel == Panel::Inputs && m.option == 2 && m.devices.page == InputPage::Preview, "open game console");
  keys({"Escape"});
  require(m.panel == Panel::None && m.col == 1 && m.row == Model::Shortcuts, "return to console shortcut");
  keys({"Right", "Return"});
  require(m.dialog == lib.sections[Apps].front(), "open catalog app");
  keys({"Escape", "Up"});
  require(m.col == chosen && m.row == Model::Featured, "restore chosen game");

  for(auto mode : {"plain", "solo", "off", "legacy"})
  {
    m.setup = {};
    m.configureGame({mode});
    keys({"Home", "F7"});
    const bool plain = m.gameEntry == GameEntry::Plain, solo = m.gameEntry == GameEntry::Solo;
    require(has("setupBase") == (plain || solo) && has("setupArt") == solo && has("gameTint") != solo, "setup comparison modes");
    if(plain || solo) keys({"Right", "Return"});
    require(has("gameTint") && !has("setupBase") && has("gameServices") != m.legacyGame(), "skip or bypass setup");
  }

  for(auto layers : {"0", "1", "2", "4", "8"})
  {
    m.setup = {};
    m.configureGame({"window", layers, "1"});
    keys({"Home", "F7", "m"});
    int art = 0;
    bool blur = false;
    for(const auto& e : m.scene({}, 2.f))
    {
      if(e.key == "gameTint") require(!e.setupWindow, "hub moved to setup window");
      if(e.key == "stats") require(e.setupWindow, "HUD missing from setup window");
      if(e.key.rfind("setup", 0) != 0) continue;
      require(e.setupWindow && !e.tabContent, "setup window lifetime");
      if(e.gamePart == GamePart::SetupArt)
      {
        require(!blur && e.w == 1920 && e.h == 1080, "setup layer order or bounds");
        if(art) require(e.id == lib.setupExtra.at(art - 1), "setup layer override");
        ++art;
      }
      if(e.kind == Kind::Blur) blur = true;
      if(e.key == "setupTitle0") require(blur, "blur covered setup title");
    }
    require(blur && art == layers[0] - '0', "setup layer count");
    keys({"m", "Right", "Return", "Home", "F7"});
    require(m.setup.done && !has("setupBlur") && !has("setupBase"), "skip window setup");
  }
  m.setup = {};
  m.configureGame({"overlay", "8", "0.25", "1"});
  keys({"F7"});
  for(const auto& e : m.scene())
    if(e.gamePart == GamePart::SetupArt) require(e.id == lib.setupArt[0], "shared layer requested another image");
  for(auto invalid : {GameConfig{"window", "3"}, GameConfig{"window", "8", "2"}, GameConfig{"plain", "1"}, GameConfig{"off", "0", "1"}})
  {
    bool rejected = false;
    try { m.configureGame(invalid); }
    catch(const std::runtime_error&) { rejected = true; }
    require(rejected, "invalid setup configuration accepted");
  }

  int handles[3]{};
  TextureBudget budget;
  budget.add(handles, 1048576, Layer::HiddenTab);
  budget.add(handles, 1048576, Layer::Front, GamePart::SetupArt);
  budget.add(handles + 1, 524288, Layer::Front, GamePart::SetupArt);
  budget.add(handles + 1, 524288, Layer::Front, GamePart::SetupArt);
  budget.add(handles + 2, 262144, Layer::Covered, GamePart::Cards);
  budget.add(handles + 2, 262144, Layer::Covered, GamePart::Backdrop);
  Stats s;
  budget.summarize(s);
  require(s.textures == 3 && s.gameArtTextures == 2 && s.gameArtBoundMiB == 1.5 && s.gameSetupMiB == .5 && s.gameSharedMiB == 1.25 &&
          s.pixelMiB == 1.75 && s.sharedMiB == 1., "game artwork and hidden tab deduplication");
  std::cout << "PASS: Gaming Hub setup, cancellation, shortcuts, game focus, windows, layers and blur\n";
}

void checkTvControls(const Library& lib)
{
  // An object shared between a covered row and the front must not count twice.
  int handles[4]{};
  TextureBudget budget;
  budget.add(handles, 1048576, Layer::Front);
  budget.add(handles, 1048576, Layer::Covered);
  budget.add(handles, 1048576, Layer::Prefetch);
  budget.add(handles + 1, 524288, Layer::Covered);
  budget.add(handles + 1, 524288, Layer::Covered);
  budget.add(handles + 2, 262144, Layer::Retiring);
  budget.add(handles, 1048576, Layer::HiddenTab);
  budget.add(handles + 3, 131072, Layer::HiddenTab);
  budget.add(handles + 3, 131072, Layer::HiddenTab);
  Stats s;
  budget.summarize(s);
  require(s.textures == 4 && s.sharedMiB == 1. && s.frontMiB == 0 && s.coveredMiB == .5 &&
          s.retiringMiB == .25 && s.hiddenTabMiB == .125 && s.pixelMiB == 1.875, "texture handle classification");

  Model m(lib);
  auto keys = checkedKeys(m, lib);
  const auto n = m.rails().size();
  for(size_t i = 0; i < n + 2; ++i) keys({"Down"});
  require(m.row == Model::MediaOptions, "reach media options");
  keys({"Return", "Down", "Return", "Escape", "Right", "Return", "Return", "Down", "Return", "Escape"});
  require(m.viewer().preferredService == 0 && m.rails().size() == n + 1 && m.rails().back().size() == 2, "selected providers");
  keys({"Right", "Return"});
  require(m.panel == Panel::Saved, "watch later");
  keys({"Escape", "Right", "Return", "Return", "Escape"});
  require(!m.parental, "cancel parental change");
  keys({"Return", "1", "2", "3", "4", "Escape", "Right", "Return", "Return", "Escape", "Up", "Return"});
  require(m.viewer().previewSound && m.parental && m.appPopup.task == AppPopup::Task::Card && m.dialog < 0, "card PIN");
  keys({"1", "2", "3", "4"});
  require(m.dialog == m.current(), "card after PIN");
  keys({"Home"});
  m.profiles.active = -1;
  require(!m.viewer().previewSound && m.viewer().preferredService == -1 && m.rails().size() == n, "profile media isolation");
  keys({"Up", "Up", "Left", "Left", "Return", "Down", "Return", "F6"});
  require(m.gameSource() && !m.gameBar.open, "game mode off");
  keys({"Home", "Up", "Up", "Left", "Return", "Right", "Return", "Right", "Return",
        "Home", "Up", "Up", "Left", "Left", "Return", "Down", "Return", "F6", "Return", "Right"});
  require(m.gameBar.open && m.gameBar.genre == 1 && m.gameBar.focus == 2, "skip PC-only option on console");
  keys({"Escape"});
  require(m.devices.page == InputPage::Preview && m.option == 2 && !m.gameBar.open, "resume HDMI");
  keys({"Escape", "Right", "Return", "F6", "Right", "Return"});
  require(m.option == 3 && m.gameBar.open && m.gameBar.ratio == 1, "PC screen ratio");
  keys({"Home", "F6"});
  require(!m.gameBar.open, "no game bar on Home");
  std::cout << "PASS: media options, HDMI game bar, shared and covered textures\n";
}

} //namespace
void exercise(const Library& lib)
{
  checkChannelsAndApps(lib);
  checkMediaFlows(lib);
  checkGamingHub(lib);
  checkTvControls(lib);
  Model m(lib);
  auto  check = [&]
  {
    std::set<string> seen;
    for(const auto& n : m.scene())
    {
      require(seen.insert(n.key).second, "duplicate node " + n.key);
      if(n.kind == Kind::Image && !n.generatedLayer()) require(bool(std::ifstream(lib.imagePath(n.content))), "missing " + n.content);
      require(n.w > 0 && n.h > 0, "invalid geometry");
      if(n.key.find("Ring") != string::npos)
        require(n.drawX() >= 0 && n.drawY() >= 0 && n.drawX() + n.w * n.zoom <= 1920 && n.drawY() + n.h * n.zoom <= 1080, "focus clipped " + n.key);
      if(n.key == "banner" && (m.row >= Model::FirstShelf || (m.row == Model::Featured && m.col > 0)))
      {
        const auto& card   = lib.get(m.current());
        const auto& banner = lib.get(n.id);
        if(card.role == "photo")
          require(banner.still == card.still && int64_t(banner.w) * banner.h >= int64_t(card.w) * card.h, "wrong preview photo");
      }
    }
  };
  auto navigate = [&](std::initializer_list<const char*> keys)
  {
    for(const char* key : keys) require(m.key(key), string("unexpected quit on ") + key);
    check();
  };
  auto node = [&](const string& key)
  {
    for(const auto& e : m.scene())
      if(e.key == key) return e;
    throw std::runtime_error("missing node " + key);
  };
  require(!m.keepTabs && node("card0.0").tabContent && node("banner").tabContent &&
          !node("navBar").tabContent && !node("base").tabContent, "tab retention scope");
  navigate({"v", "Up", "Up", "Right", "F1"});
  require(m.keepTabs && node("work0").tabContent && !node("helpPanel").tabContent, "art retention scope");
  navigate({"v", "Escape", "Home"});
  require(m.keepTabs, "help or home reset the tab option");
  navigate({"v", "d"});
  const auto focused = node("card0.0");
  navigate({"t"});
  const auto plain = node("card0.0");
  require(focused.zoom > 1 && plain.zoom == 1 && focused.desiredW == plain.desiredW && focused.desiredH == plain.desiredH, "focus changed decode size");
  navigate({"t", "d", "Down"});
  auto plate = node("app0Base");
  require(plate.w == plate.h && plate.radius == plate.w / 2 && plate.squareness > 0 && plate.squareness < 1, "app mask");
  require(node("app0Ring").squareness == plate.squareness && node("app0Inset").squareness == plate.squareness, "app focus mask");
  navigate({"Down", "Return"});
  require(m.panel == Panel::Search && !m.search.input.empty(), "recommendation search");
  navigate({"Home", "Up", "Up", "Up", "Return"});
  require(m.row == Model::Prompts && !m.companion, "companion shortcut");
  for(const auto& k : tour())
  {
    require(m.key(k), "unexpected quit");
    check();
  }
  require(m.state() == "0:0:0:-1:0:-1", "tour did not return home");
  for(int t = 0; t < SectionCount; ++t)
  {
    navigate({"Home", "Up", "Up"});
    for(int i = 0; i < t; i++) m.key("Right");
    require(m.row == Model::Navigation && m.tab == t, "tab navigation");
    navigate({"Return"});
    if(t == Game) navigate({"Right", "Return"}); // skip the first-use walkthrough
    auto rows = m.rails();
    for(size_t r = 0; r < rows.size(); ++r)
    {
      if(r == 1 && t != Apps) navigate({"Down"});   // app strip
      if(r == 1 && t == ForYou) navigate({"Down"}); // suggestions
      if(r > 0) navigate({"Down"});
      const auto& items = rows[r];
      require(m.current() == items.front(), "first card");
      for(size_t i = 1; i < items.size(); i++)
      {
        navigate({"Right"});
        require(m.current() == items[i], "card navigation");
      }
      m.key("Right");
      require(m.current() == items.back(), "right edge");
      for(size_t i = 1; i < items.size(); i++) m.key("Left");
    }
    navigate({"Down"});
    if(t == Apps)
    {
      require(m.row == Model::Shortcuts && node("storeSettings").content == "앱 관리", "app management at bottom");
      navigate({"Right", "Right", "Right", "Return"});
      require(m.panel == Panel::Credits, "app copyright");
      navigate({"Escape", "Up"});
      require(m.row == (rows.size() > 1 ? int(rows.size()) : Model::Featured), "last app row");
    }
    else if(t == Game)
    {
      require(m.row == Model::GameOptions, "game footer");
      navigate({"Right", "Right", "Return", "Return", "Escape", "Up"});
      require(m.row == int(rows.size()) && m.gamePreference == 1, "game preference");
    }
    else if(t == ForYou)
    {
      require(m.row == Model::MediaOptions, "media footer");
      navigate({"Up"});
      require(m.row == int(rows.size()), "media footer up");
    }
    else
      require(m.row == static_cast<int>(rows.size()), "bottom edge");
  }
  navigate({"Home", "Up", "Left", "Return"});
  require(m.dialog == lib.covers.back(), "banner wrap");
  navigate({"Home"});
  const auto savedId = m.current();
  navigate({"Return", "Return", "Escape"});
  require(m.viewer().saved.count(savedId), "save");
  navigate({"Up", "Up"});
  for(int i = 0; i < SectionCount; ++i) m.key("Right");
  navigate({"Return", "Return"});
  require(m.panel == Panel::Saved && m.dialog == savedId, "saved item");
  navigate({"Return"});
  require(m.viewer().saved.empty() && m.dialog < 0, "unsave");
  navigate({"Home", "Up", "Up", "Left", "Left", "Left", "Return"});
  require(m.panel == Panel::Search && m.options().size() > lib.titles.size(), "search");
  navigate({"Return", "Down", "Down", "Return"});
  require(m.search.query() == "가" && m.search.matches("가을의 온도"), "Hangul keyboard");
  navigate({"BackSpace", "BackSpace", "b", "p", "q", "t", "r", "e", "v"});
  require(m.search.query() == "bpqtrev" && !m.keepTabs && !m.fitGuide && !m.preload && m.motion && !m.immediate, "search shortcut conflict");
  navigate({"Delete", "F2", "Return"});
  require(m.dialog >= 0, "search result");
  navigate({"Escape", "Escape", "Escape", "Right", "Return", "Right", "Return"});
  require(m.panel == Panel::Inputs && m.devices.page == InputPage::Preview && m.devices.active == 1, "input source");
  navigate({"Home"});
  require(node("card0.0Channel").content == "HDMI 1" && m.current() == m.inputImage(1), "resume input");
  navigate({"Return"});
  require(m.panel == Panel::Inputs && m.option == 1 && m.devices.page == InputPage::Preview, "open last input");
  navigate({"Escape", "Up", "Up", "Left", "Left", "Return", "Right", "Return"});
  navigate({"Escape", "Menu", "Down", "Return", "Right", "Return"});
  require(m.devices.names[1] == 2, "rename device");
  navigate({"F2", "Down", "Down", "Return", "Return"});
  require(m.devices.paired.count(1), "remote pairing");
  navigate({"F2", "Return", "Home", "Down"});
  for(int i = 0; i < Model::AppCount; ++i) m.key("Right");
  navigate({"Return"});
  require(m.devices.page == InputPage::Preview && m.option == 1, "pinned device");
  navigate({"Escape", "F2", "Return"});
  require(m.devices.pinned.empty(), "unpin device");
  navigate({"Down", "Down", "Down"});
  require(m.option == 7 && node("input7").y == node("input6").y && node("input7").x > node("input6").x, "scroll inputs");
  navigate({"F2", "Down", "Return", "Down", "Down", "Down"});
  require(node("deviceType9").color == 0xffffff, "device type list scroll");
  navigate({"Home", "Up", "Up", "Right", "Return", "Return"});
  require(m.artDetails && node("artPreview").id == m.large(m.current()), "art detail");
  if(m.gallery.size() > 1)
  {
    navigate({"Down", "Return"});
    require(m.option == 1 && node("artPreview").id == m.large(m.gallery[1]), "related art");
    navigate({"Escape", "Return"});
  }
  navigate({"Return", "Return"});
  require(m.panel == Panel::Gallery && !m.viewer().history.empty() && m.viewer().favourites.count(m.viewer().history.front()), "art viewer");
  navigate({"F2"});
  if(m.gallery.size() > 1) require(m.advanceSlide() && m.option == 1, "slideshow");
  navigate({"Home", "Up", "Up", "Right", "Right", "Return", "Down", "Return", "Down", "Right", "Return"});
  require(m.panel == Panel::Guide && m.reservations.empty() && node("confirmActionLabel").content == "시청 예약", "guide confirmation");
  navigate({"Right", "Return", "F2"});
  require(m.guidePopup == GuidePopup::Details && m.reservations.empty(), "guide cancellation and long press");
  navigate({"Escape", "Return", "Return"});
  require(m.reservations.count(5) && m.option == 1 && m.slot == 1, "guide reservation");
  const auto full = node("epgPreview");
  bool shared = false;
  for(const auto& e : m.scene())
    if(e.key != full.key && e.kind == Kind::Image && e.content == full.content) shared = true;
  navigate({"e"});
  const auto fitted = node("epgPreview");
  require(fitted.desiredW == (shared ? full.desiredW : std::min(full.desiredW, 438)) &&
          fitted.desiredH == (shared ? full.desiredH : std::min(full.desiredH, 246)), "preview sizing");
  navigate({"c"});
  require(node("epgPreview").desiredW == full.desiredW && node("epgPreview").desiredH == full.desiredH, "shared guide request");
  navigate({"d"});
  require(node("epgPreview").desiredW == std::min(full.desiredW, 438), "fit takes priority");
  navigate({"d", "c", "e", "Return", "Escape"});
  require(m.reservations.count(5) && m.option == 1 && m.slot == 1, "cancel removal of reservation");
  navigate({"Return", "Return", "Left", "F2", "Return"});
  require(m.dialog < 0 && m.viewer().lastInput == 1 && !m.playing, "details started playback");
  navigate({"Return"});
  require(m.reservations.empty() && m.playing && m.dialog == m.programme(1, 0), "guide preview");
  require(m.viewer().lastMedia == m.dialog && m.viewer().lastInput < 0, "live programme replaces input");
  navigate({"Escape", "Escape", "Right", "Right", "Right", "Return"});
  require(m.tab == Live && m.row == Model::Featured && m.filter == 2, "genre selection");
  navigate({"Right"});
  const int programme = m.current();
  navigate({"Up"});
  require(m.current() == programme, "banner follows focused channel");
  navigate({"Down"});
  require(m.current() == programme, "return from channel banner");
  navigate({"Home", "Return"});
  require(m.playing && m.dialog == m.programme(1, 0), "resume live programme");
  navigate({"Home", "Up", "Up", "Right", "Right", "Right", "Return", "Down", "Return", "Return"});
  require(m.panel == Panel::Gaming && m.controller, "controller");
  navigate({"Home", "Up", "Up", "Right", "Right", "Right", "Right", "Return", "Return", "Return"});
  require(m.panel == Panel::Service && m.services[0], "daily service");
  navigate({"Escape", "Down", "Right", "Return"});
  require(m.panel == Panel::Service && m.option == 1, "daily promo opens displayed service");
  navigate({"Home", "Up", "Up", "Right", "Right", "Right", "Right", "Right", "Return", "Return", "Return"});
  const int firstApp = m.dialog;
  require(!m.updates.count(firstApp), "update app");
  navigate({"Right", "Return"});
  require(!m.installed.count(firstApp), "delete app");
  navigate({"Return", "Return"});
  require(m.installed.count(firstApp) && m.playing, "install and open");
  navigate({"Home"});
  require(m.current() == firstApp && node("card0.0Channel").content == "앱", "app replaces live programme");
  navigate({"Return"});
  require(m.playing && m.dialog == firstApp, "resume app");
  navigate({"Home", "Down"});
  for(int i = 0; i < Model::AppCount; ++i) m.key("Right");
  navigate({"Return", "Return", "Right", "Escape"});
  require(!m.editing && m.appOrder[0] == 0, "cancel edit");
  navigate({"Home", "Up", "Up", "Left", "Left", "Left", "Left", "Return", "Down", "Down", "Right", "Return", "Return", "Right", "Return"});
  require(!m.editing && m.appOrder[0] == 1 && m.appOrder[1] == 0, "move app");
  navigate({"Return"});
  require(m.app == 0, "launch reordered app");
  const auto installedBefore = m.installed;
  const auto ordered = m.appOrder;
  navigate({"Home", "Down", "Menu", "Down", "Escape"});
  require(m.visibleApps == Model::AppCount && m.appOrder == ordered && m.col == 0, "cancel hide");
  navigate({"F2", "Down", "Return"});
  require(m.visibleApps == Model::AppCount - 1 && m.appOrder.back() == ordered.front() && m.installed == installedBefore, "hide without uninstall");
  navigate({"Return", "Down", "Up", "Return"});
  require(m.visibleApps == Model::AppCount && m.appOrder.back() == ordered.front(), "restore hidden app");
  for(int i = 0; i < Model::AppCount; ++i) navigate({"Home", "Down", "F2", "Down", "Return"});
  require(m.visibleApps == 0 && m.col == 0 && !m.hasHoldAction(), "empty app strip");
  navigate({"Return", "Right", "Up", "Return"});
  require(m.visibleApps == 1 && m.appOrder[0] == ordered.back() && m.hasHoldAction(), "restore when all hidden");
  for(int i = 1; i < Model::AppCount; ++i)
  {
    navigate({"Home", "Down"});
    for(int j = 0; j < i; ++j) m.key("Right");
    navigate({"Return", "Down", "Up", "Return"});
  }
  require(m.visibleApps == Model::AppCount && std::set<int>(m.appOrder.begin(), m.appOrder.end()).size() == Model::AppCount, "lost app");
  navigate({"Home", "Up", "Up", "Left"});
  require(m.panel == Panel::Settings && m.settings.page == SettingsPage::Preview, "preview settings on focus");
  require(node("alerts").y < node("control0").y && node("editSettings").x > node("alerts").x, "settings header");
  navigate({"Left"});
  require(m.panel == Panel::None && m.col == -2, "skip preview to devices");
  navigate({"Right", "Right"});
  require(m.panel == Panel::None && m.col == 0, "skip preview to tabs");
  navigate({"Left", "Escape"});
  require(m.panel == Panel::None && m.col == -1, "dismiss preview");
  navigate({"Down"});
  const auto compact = node("settingsBody");
  require(node("control0").y == node("control2").y && node("control3").x == node("control0").x && node("control4").y > node("control2").y, "quick settings 3x2");
  navigate({"Up", "Right", "Return", "Down", "Return"});
  require(m.settings.values[5] == 1, "bluetooth status");
  navigate({"Left", "Up", "Return"});
  require(m.settings.page == SettingsPage::Alerts, "notification bell");
  navigate({"Escape", "Up", "F1", "Escape"});
  require(m.settings.page == SettingsPage::Preview && !m.help, "return to preview");
  navigate({"Down", "Down", "Right", "Return", "Left", "Return"});
  require(m.panel == Panel::Settings && m.settings.values[1] == 15, "quick brightness");
  navigate({"Down", "Down"});
  require(node("settingsBody").h > compact.h && node("control13").y + 86 < compact.y + node("settingsBody").h, "quick settings 3x4");
  navigate({"Up", "Up", "Up", "Left", "Return"});
  require(node("settingsBody").w < 600 && node("settingsSearch").y < node("category0").y, "floating categories");
  navigate({"Right"});
  require(node("settingTip").x > node("settingsBody").x + node("settingsBody").w, "context help");
  navigate({"Return", "Down", "Return"});
  require(m.settings.value(2) == "AI 최적화" && m.settings.page == SettingsPage::All && m.settings.item == 0, "picture mode in all settings");
  navigate({"Left", "Down", "Right", "Return", "Down", "Down", "Return"});
  require(m.settings.value(3) == "AI 축구 모드 프로" && m.settings.category == 1, "sound mode in all settings");
  navigate({"Left", "Down", "Right", "Down", "Return", "Down", "Return", "Right", "Return"});
  require(m.settings.page == SettingsPage::Bluetooth && m.settings.connected < 0, "cancel Bluetooth connection");
  navigate({"Return", "Return"});
  require(m.settings.connected == 1 && node("bt1Status").content == "연결됨", "pair Bluetooth");
  navigate({"Return", "Escape"});
  require(m.settings.connected == 1 && m.settings.device == 1, "keep Bluetooth connection");
  navigate({"Return", "Return", "Escape"});
  require(m.settings.connected < 0 && m.settings.page == SettingsPage::All && m.settings.item == 1, "disconnect Bluetooth");
  navigate({"Escape", "Up", "Up", "Up", "Return", "Return", "F2", "Return"});
  require(m.settings.page == SettingsPage::Adjust && m.settings.origin == SettingsPage::Search && !m.settings.history.empty(), "search settings");
  navigate({"Escape", "BackSpace", "F2", "Delete"});
  require(m.settings.history.empty() && m.search.result == -1, "remove history");
  navigate({"Escape", "Down", "Escape", "Right", "Right", "Return", "Down", "Return", "Left", "Left", "Down", "Return", "Up", "Return"});
  require(m.settings.value(2) == "AI 축구 모드 프로" && m.settings.value(3) == "AI 최적화", "quick AI modes");
  navigate({"Up", "Up", "Up", "Right", "Return", "Return", "Right", "Return", "Escape"});
  require(m.settings.order[0] == 0 && m.settings.focus == Settings::Focus::Tools, "cancel settings edit");
  navigate({"Return", "Return", "Right", "Return", "Down", "Down", "Down", "Down", "Return"});
  require(m.settings.order[0] == 8 && m.settings.order[1] == 0, "reorder settings");
  navigate({"Right", "Return"});
  require(m.settings.page == SettingsPage::All, "open reordered settings");
  navigate({"Down", "Down", "Down", "Down", "Down", "Return"});
  require(node("supportTitle").kind == Kind::Label && m.settings.item == 0, "support page");
  navigate({"Escape", "Escape", "Up", "Up", "Right", "Return", "Down", "Down", "Down", "Down", "Left", "Return", "Right", "Return"});
  require(m.settings.order == Settings::DefaultOrder && m.settings.page == SettingsPage::Quick, "reset quick settings");
  navigate({"Escape", "Home", "p", "c", "g"});
  size_t        count = 0;
  std::set<int> ids;
  for(const auto& n : m.scene())
    if(n.key.rfind("load", 0) == 0)
    {
      ++count;
      ids.insert(n.id);
      require((n.kind == Kind::Gradient) == (lib.get(n.id).role == "gradient"), "gradient selected incorrectly");
    }
  require(count == lib.slots.size() && ids.size() == lib.byId.size(), "asset coverage");
  navigate({"c", "m", "d", "Right", "Return"});
  const auto detail = m.state();
  for(const auto* close : {"F1", "Escape", "BackSpace", "Back"})
  {
    require(m.key("F1") && m.help, "open guide");
    navigate({"Home", "Left", "Return", "g", "d", "c", "m", "p", "t", "r", "e"});
    require(m.motion && !m.immediate && !m.fitGuide, "guide changed settings");
    require(m.key(close) && !m.help, "close guide");
    require(m.state() == detail && m.viewer().saved.empty() && m.gradients && m.fit && m.hud && m.preload && !m.all, "guide changed the underlying screen");
  }
  // USB is reached through the source tile, a pinned shortcut and the resume card.
  navigate({"Home", "Up", "Up", "Left", "Left", "Return", "Down", "Down", "Return"});
  require(m.devices.page == InputPage::UsbList && m.option == UsbBrowser::Port, "USB source");
  auto thumbnails = [&]
  {
    int n = 0;
    for(const auto& e : m.scene())
      if(e.key.find("usbItem") == 0 && e.kind == Kind::Image) ++n;
    return n;
  };
  require(thumbnails() == std::min(int(lib.media.size()), 8), "USB visible window");
  navigate({"Down", "Down", "Down", "Down", "Down"});
  require(thumbnails() <= 8 && m.viewer().usb.cursor / 4 == (int(lib.media.size()) - 1) / 4, "USB last row");
  const int cursor = m.viewer().usb.cursor;
  navigate({"Return"});
  require(thumbnails() == 0 && node("usbPreview").id == m.large(lib.media[cursor].id), "USB viewer kept thumbnails");
  navigate({"Escape"});
  require(m.viewer().usb.cursor == cursor, "USB cursor lost");
  navigate({"Up", "Up", "Up", "Up", "Up", "Right", "Return", "Down", "Return"});
  require(m.viewer().usb.filter == 1 && m.viewer().usb.paused, "photos start paused");
  navigate({"Return", "F1"});
  require(!m.advanceUsb(5000), "guide should pause USB");
  navigate({"Escape"});
  require(m.advanceUsb(5000) && !m.viewer().usb.paused, "USB automatic advance");
  navigate({"Escape", "Up", "Up", "Right", "Return"});
  if(!m.usbItems().empty())
  {
    navigate({"Down", "Return", "Return"});
    require(!m.advanceUsb(1500) && m.viewer().usb.paused, "USB pause");
    navigate({"Return", "Right", "Left", "Escape", "Up"});
  }
  navigate({"Left", "Left", "Return", "Right", "Right", "Right", "Right", "Return"});
  auto orderedMedia = m.usbItems();
  require(m.viewer().usb.sort == 1 && orderedMedia.at(m.viewer().usb.cursor).id == lib.media.front().id, "USB sort focus");
  for(size_t i = 1; i < orderedMedia.size(); ++i)
    require(m.itemTitle(orderedMedia[i - 1].id) <= m.itemTitle(orderedMedia[i].id), "USB title order");
  navigate({"Down", "Escape"});
  require(m.inputTiles() && m.option == UsbBrowser::Port, "back to USB tile");
  navigate({"F2", "Return", "Home", "Down"});
  for(int i = 0; i < m.visibleApps; ++i) m.key("Right");
  navigate({"Return"});
  require(m.devices.page == InputPage::UsbList && m.viewer().usb.sort == 1, "USB shortcut");
  navigate({"Escape"});
  require(m.panel == Panel::None && m.row == Model::Shortcuts, "return to pinned USB");
  navigate({"Home", "Return"});
  require(m.devices.page == InputPage::UsbList, "USB resume");

  auto profiles = [&] { navigate({"Home", "Up", "Up", "Left", "Left", "Left", "Left", "Return"}); };
  const auto before = m.viewer().favourites;
  profiles();
  navigate({"Right", "Return", "Return", "Delete", "F2"});
  require(!m.profiles.error.empty() && m.enteringText(), "empty profile name");
  navigate({"Return", "Down", "Down", "Return", "F2", "Up", "Right", "Down", "Return"});
  require(m.viewer().label() == "가" && m.viewer().avatar == 2 && m.profiles.active == 1, "add Korean profile");
  require(m.viewer().lastInput < 0 && m.viewer().favourites.empty() && m.viewer().usb.sort == 0, "profile isolation");
  navigate({"Home", "Return", "Return", "Escape"});
  require(m.viewer().saved.size() == 1, "new profile library");
  profiles();
  navigate({"Down", "Down", "Return", "Escape"});
  require(m.panel == Panel::Profile && m.profiles.row == 2, "profile link back");
  navigate({"Up", "Return", "Return", "Delete", "q", "b", "p", "F2", "Escape"});
  require(m.viewer().label() == "가", "profile edit rollback");
  navigate({"Return", "Return", "Delete", "q", "b", "p", "F2", "Return"});
  require(m.viewer().label() == "qbp", "profile rename");
  navigate({"Down", "Return", "Down", "Down", "Down", "Return", "Right", "Return"});
  require(m.profiles.active == 1 && m.profiles.page == Profiles::Page::Edit, "cancel logout");
  navigate({"Return", "Return"});
  require(m.profiles.active < 0 && m.viewer().saved.empty(), "guest isolation");
  navigate({"Return", "Escape", "Return", "Return"});
  require(m.viewer().label() == "qbp" && m.viewer().saved.size() == 1, "sign in restores data");
  navigate({"Left", "Return"});
  require(m.panel == Panel::None && m.viewer().lastInput == UsbBrowser::Port &&
          m.viewer().favourites == before && m.viewer().saved.empty(), "switch back to original profile");
  std::cout << "PASS: profiles, USB browser, six tabs, keyboard, device actions, settings, gallery, guide, games, services, app management, workload and F1\n";
}
// This diagnostic exercises the real DALi adaptor decoder. No window, retained pool or GPU.
void audit(const Library& lib, const string& file)
{
  std::ofstream csv(file);
  require(bool(csv), "Cannot open CSV " + file);
  csv << "path,codec,role,width,height,planes,layout,decoded_bytes,decode_us,gradient_max_alpha_error\n";
  std::map<string, uint64_t> totals;
  std::map<int, uint64_t>    bytes;
  std::map<string, int>      counts;
  uint64_t                   sum = 0, grads = 0;
  int                        worst = 0;
  for(auto& [id, a] : lib.byId)
  {
    std::vector<Dali::PixelBuffer> buf;
    auto                           start = std::chrono::steady_clock::now();
    Dali::LoadImagePlanesFromFile(lib.root + a.path, buf);
    auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start).count();
    require(!buf.empty() && bool(buf[0]), "DALi decode failed: " + a.path);
    require(int(buf[0].GetWidth()) >= a.w && int(buf[0].GetHeight()) >= a.h, "unexpected dimensions: " + a.path);
    uint64_t n = 0;
    string   layout;
    for(auto& p : buf)
    {
      require(bool(p), "empty plane: " + a.path);
      n += p.GetBufferSize();
      if(!layout.empty()) layout += "+";
      layout += std::to_string(p.GetWidth()) + "x" + std::to_string(p.GetHeight()) + "@" + std::to_string(int(p.GetPixelFormat()));
    }
    int err = -1;
    if(a.role == "gradient")
    {
      grads += n;
      require(buf[0].GetPixelFormat() == Dali::Pixel::RGBA8888, "gradient expected RGBA");
      const uint8_t* ptr = buf[0].GetBuffer();
      for(int y = 0; y < a.h; ++y)
        for(int x = 0; x < a.w; ++x)
        {
          float pos   = a.axis == "x" ? (x + .5f) / a.w : (y + .5f) / a.h;
          float t     = std::clamp((pos - a.start) / (a.end - a.start), 0.f, 1.f);
          auto  alpha = int(std::lround(255 * (a.axis == "x" ? 1 - t : t)));
          auto  pixel = ptr + y * buf[0].GetStrideBytes() + x * 4;
          require(!pixel[3] || (pixel[0] == 11 && pixel[1] == 15 && pixel[2] == 23), "non-uniform RGB " + a.path);
          err = std::max(err, std::abs(int(pixel[3]) - alpha));
        }
      worst = std::max(worst, err);
    }
    csv << a.path << ',' << a.format << ',' << a.role << ',' << a.w << ',' << a.h << ',' << buf.size() << ',' << layout << ',' << n << ',' << us << ',' << err << '\n';
    string type = a.format + " / " + std::to_string(buf.size()) + " plane(s)";
    totals[type] += n;
    counts[type]++;
    bytes[id] = n;
    sum += n;
  }
  std::cout << std::fixed << std::setprecision(3);
  for(auto& p : totals) std::cout << p.first << " : " << counts[p.first] << " files, " << p.second / 1048576. << " MiB\n";
  std::cout << "Unique source pixel buffers (sum, not RSS): " << sum / 1048576. << " MiB\nGradient buffers: " << grads / 1048576. << " MiB. Max analytic alpha error: " << worst << "/255\n";
  require(worst <= 1, "gradient does not match the supplied stop metadata");
  Model model(lib);
  for(int i = 0; i < 2; i++)
  {
    model.gradients = i;
    uint64_t      b = 0;
    std::set<int> seen;
    for(auto& e : model.scene())
      if(e.id >= 0 && seen.insert(e.id).second) b += e.kind == Kind::Gradient ? 512 * 4 : bytes.at(e.id);
    std::cout << "Home fixture payload " << (i ? "with 512x1 estimate" : "decoded") << " (excludes UI chrome): " << b / 1048576. << " MiB\n";
  }
}
} //namespace TvHome
