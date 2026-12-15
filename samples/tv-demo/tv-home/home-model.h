// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>
namespace TvHome
{
using std::string;
struct Asset
{
  int    slot{}, id{};
  string path;
  int    w{}, h{};
  string format, role;
  int    still{};
  string axis;
  float  start{}, end{};
};
enum Section
{
  ForYou,
  Art,
  Live,
  Game,
  Daily,
  Apps,
  SectionCount
};
enum class Panel
{
  None,
  Profile,
  Search,
  Inputs,
  Settings,
  Saved,
  Guide,
  Gallery,
  Gaming,
  Service,
  Manage,
  Credits
};
enum class InputPage
{
  Tiles,
  Actions,
  Rename,
  Remote,
  Preview
};
enum class SettingsPage
{
  Preview,
  Quick,
  All,
  Search,
  Adjust,
  Alerts,
  Reorder
};
struct Choice
{
  string label;
  int    id = -1;
  string group{};
};
struct Search
{
  static constexpr int Columns = 7, LastKey = 33;
  int                  pos = 0, result = -1, layout = 0;
  std::u32string       input;
  string               query() const;
  string               keyLabel(int index) const;
  bool                 matches(const string& name) const;
  void                 type(const string& key);
};
struct Devices
{
  InputPage          page   = InputPage::Tiles;
  int                action = 0, active = 0;
  std::array<int, 8> names{0, 1, 2, 3, 4, 5, 6, 7};
  std::set<int>      paired;
  std::vector<int>   pinned;
};
struct Settings
{
  using Order = std::array<int, 12>;
  static constexpr Order DefaultOrder{0, 8, 2, 3, 1, 4, 7, 9, 10, 11, 12, 13};
  static constexpr int   Columns = 3;
  SettingsPage           page    = SettingsPage::Quick;
  SettingsPage           origin  = SettingsPage::Quick;
  enum class Focus
  {
    Grid,
    Status,
    Tools,
    Footer
  };
  Focus                      focus    = Focus::Grid;
  int                        selected = 0, moving = -1, button = 0;
  int                        category = 0, item = -1, shortcut = -1;
  bool                       expanded = false;
  Order                      order = DefaultOrder, draft = DefaultOrder;
  std::array<int, 14>        values{0, 16, 0, 0, 0, 0, 1, 0, 0, 0};
  std::vector<int>           history;
  void                       edit(int id);
  const std::vector<string>& choices() const;
  string                     value(int id) const;
  void                       adjust(int direction);
};
struct Library
{
  string                                     root;
  std::vector<Asset>                         slots;
  std::map<int, Asset>                       byId;
  std::array<int, 3>                         covers{{-1, -1, -1}};
  int                                        shadeX{-1}, shadeY{-1};
  std::array<std::vector<int>, SectionCount> sections;
  std::map<string, int>                      titles;
  std::map<int, string>                      appNames;
  string                                     imagePath(const string& relative) const;
  explicit Library(string root);
  const Asset& get(int id) const
  {
    return byId.at(id);
  }
};
enum class Kind
{
  Box,
  Label,
  Image,
  Gradient
};
struct Fade
{
  bool  horizontal = false;
  float start = 0, end = 1, from = 0, to = 1;
};
struct Element
{
  string   key;
  Kind     kind;
  float    x, y, w, h;
  string   content;
  unsigned color = 0xffffff;
  float    alpha = 1;
  int      font  = 0;
  bool     bold = false, center = false;
  float    radius   = 0;
  int      id       = -1;
  int      desiredW = 0, desiredH = 0;
  Fade     fade{};
  float    squareness = 0;
};
using Scene = std::vector<Element>;
struct Stats
{
  int    ready{}, total{}, textures{}, pending{};
  double pixelMiB{}, rssMiB{};
};
struct Model
{
  const Library& lib;
  explicit Model(const Library& library)
  : lib(library)
  {
    for(int i = 0; i < AppCount; ++i) appOrder[i] = i;
    for(size_t i = 0; i < lib.sections[Apps].size() && i < 4; ++i) installed.insert(lib.sections[Apps][i]);
    if(!installed.empty()) updates.insert(*installed.begin());
  }
  // Content rows increase downwards. The app strip sits between the first two rails.
  enum Row
  {
    GameOptions = -4,
    Prompts     = -3,
    Navigation  = -2,
    Banner      = -1,
    Featured    = 0,
    Shortcuts   = 1,
    FirstShelf  = 2
  };
  static constexpr int      AppCount     = 13;
  static constexpr int      CardsVisible = 4;
  int                       promptOffset = 0;
  bool                      companion    = false;
  int                       tab = ForYou, row = Featured, col = 0, hero = 0, dialog = -1, app = -1;
  bool                      gradients = false, all = false, fit = false, hud = false, help = false, preload = false;
  std::set<int>             saved;
  std::array<int, AppCount> appOrder{};
  bool                      editing = false;
  int                       picked  = -1;
  Panel                     panel   = Panel::None;
  int                       option  = 0;
  Search                    search;
  Devices                   devices;
  Settings                  settings;
  // One resume target per session. Inputs use a port so edits to the name
  // and icon are reflected when the user returns to the home screen.
  int                 lastInput = -1, lastMedia = -1;
  int                 inputImage(int port) const;
  int                 filter = 0, slot = 0, recent = -1, action = 0;
  bool                playing = false, slideshow = false, autoUpdate = false, controller = false;
  bool                artDetails = false;
  int                 gameRating = 0, gamePreference = 0;
  bool                tailored = false, music = false;
  std::set<int>       installed, updates, favourites, reservations;
  std::array<bool, 6> services{};
  std::vector<int>    gallery;
  std::vector<string> actions() const;
  int                 programme(int channel, int time) const;
  string              station(int id) const;
  int                 large(int id) const;
  bool                advanceSlide();
  bool                enteringText() const
  {
    return !help && (panel == Panel::Search || (panel == Panel::Settings && settings.page == SettingsPage::Search)) && dialog < 0;
  }
  bool inputTiles() const
  {
    return !help && panel == Panel::Inputs && devices.page == InputPage::Tiles;
  }
  int                           current() const;
  bool                          key(const string& k);
  std::vector<std::vector<int>> rails() const;
  Scene                         scene(const Stats& stats = {}, float scale = 1.0f) const;
  string                        state() const;
  string                        itemTitle(int id) const;
  string                        panelTitle() const;
  std::vector<Choice>           options() const;

private:
  void selectTab(int section);
  void open(Panel menu);
  void panelKey(const string& k, bool ok, bool back);
  void openItem(int id);
  void openGallery(std::vector<int> ids, int first, bool slides = false);
  void hubAction();
  void deviceKey(const string& k, bool ok, bool back);
  void settingsKey(const string& k, bool ok, bool back);
  void searchKey(const string& k, bool ok, bool back);
  void detailKey(const string& k, bool ok, bool back);
};
string                     title(int index);
double                     rssMiB();
void                       writeScene(const Library&, const Scene&, const string&);
void                       exercise(const Library&);
void                       audit(const Library&, const string& file);
const std::vector<string>& tour();
} // namespace TvHome
