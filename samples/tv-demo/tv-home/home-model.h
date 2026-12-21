// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "../search-keyboard.h"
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
  Credits,
  ArtLibrary,
  Media
};
enum class InputPage
{
  Tiles,
  Actions,
  Rename,
  Remote,
  Preview,
  UsbList,
  UsbViewer
};
enum class SettingsPage
{
  Preview,
  Quick,
  All,
  Search,
  Adjust,
  Alerts,
  Reorder,
  Bluetooth
};
enum class GuidePopup
{
  None,
  Schedule,
  Details
};
struct ChannelMenu
{
  bool          open  = false;
  int           group = 0, category = -1, focus = 0, returnVideo = -1;
  bool returnToSearch = false;
  std::set<int> hidden;
};
struct AppPopup
{
  enum class Page
  {
    Closed,
    Menu,
    Pin,
    Reinstall,
    Done
  };
  enum class Task
  {
    Lock,
    Unlock,
    Launch,
    Resume,
    Shortcut,
    Remove,
    Parental,
    Card,
    Reinstall
  };
  Page   page = Page::Closed;
  Task   task = Task::Lock;
  int    id = -1, selection = 0, digit = 0;
  bool   cancel = false, error = false;
  string input;
};
enum class SortStep
{
  None,
  Button,
  Preview
};
struct Choice
{
  string label;
  int    id = -1;
  string group{};
};
using Search = TvDemo::SearchKeyboard;
struct UsbItem
{
  int id, type;
};
struct UsbBrowser
{
  static constexpr int Port = 4, Columns = 4, VisibleRows = 2;
  int                  filter = 0, sort = 0, cursor = 0, control = -1;
  int                  elapsed = 0;
  bool                 paused  = false;
};
struct Mat
{
  int style = 0, colour = 0;
};
enum class Collection { None, History, Photos, Usb };
struct Transfer
{
  enum class Page { Off, Select, Sent };
  Page page = Page::Off;
  std::set<int> marked;
  int added = 0;
  bool cancel = false;
};
struct MultiView
{
  enum class Page { Off, Pick, Approve, Watch, Tools };
  enum class Layout { Split, Inset };
  static constexpr int Phone = 6;
  Page page = Page::Off;
  Layout layout = Layout::Split;
  // The indices in ports are stable, even when the user renames a device.
  std::array<int, 2> sources{0, -1};
  int focus = 0, target = 1, candidate = 0, tool = 0;
  int size = 0, corner = 0, inset = 1;
  bool full = false, deny = false, direct = false, adding = false;
  bool active() const { return page != Page::Off; }
};
struct Member
{
  std::u32string name;
  int            avatar   = 0;
  bool           signedIn = true;
  std::set<int>  saved, favourites, favouriteChannels;
  int            lastInput = -1, lastMedia = -1;
  int preferredService = -1;
  std::set<int> continueServices;
  bool previewSound = false;
  std::vector<int> photos, history;
  std::map<int, Mat> mats;
  UsbBrowser     usb;
  string         label() const;
};
struct Profiles
{
  enum class Page
  {
    Choose,
    Edit,
    Name,
    Login,
    Logout
  };
  static constexpr int Limit = 4, AvatarCount = 6;
  std::vector<Member>  members;
  Member               guest;
  Page                 page   = Page::Choose;
  int                  active = 0, index = 0, row = 0, shortcut = 0;
  int                  field = 0, avatar = 0;
  bool                 cancel = false, fromSaved = false;
  Search               keyboard;
  std::u32string       draft;
  string               error;
  Profiles();
  bool adding() const
  {
    return index == int(members.size());
  }
  void reset();
  void beginEdit();
  bool validName(const std::u32string& name);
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
  int                        device = 0, connected = -1;
  bool                       confirming = false, cancel = false;
  void                       edit(int id);
  const std::vector<string>& choices() const;
  string                     value(int id) const;
  void                       adjust(int direction);
};
struct Library
{
  string                                     root;
  std::vector<Asset>                         slots;
  std::vector<UsbItem>                       media;
  std::map<int, Asset>                       byId;
  std::array<int, 3>                         covers{{-1, -1, -1}};
  std::array<int, 3>                         setupArt{{-1, -1, -1}};
  std::array<int, 7>                         setupExtra{{-1, -1, -1, -1, -1, -1, -1}};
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
  Gradient,
  Blur
};
struct Fade
{
  bool  horizontal = false;
  float start = 0, end = 1, from = 0, to = 1;
};
enum class Flow
{
  Fixed,
  Shelf,
  Prefetch
};
// A second, independent breakdown of the same unique texture handles.
enum class GamePart { None, Backdrop, Cards, Devices, SetupArt, Shared };
enum class GameEntry { Overlay, Plain, Solo, Off, Legacy, Window };
struct GameConfig
{
  const char* entry  = nullptr;
  const char* layers = nullptr;
  const char* blur   = nullptr;
  const char* shared = nullptr;
  static GameConfig environment();
};
struct GameSetup
{
  enum Page { Closed, Welcome, Controller, Preference };
  Page page = Closed;
  bool done = false, skip = false, connect = false;
  int preference = 0;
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
  Flow     flow       = Flow::Fixed;
  bool     focusFrame = false;
  bool     covered = false;
  bool     tabContent = false;
  // Focus is a render transform. Keep the underlying decode and layout sizes stable.
  float zoom = 1, centerX = 0, centerY = 0;
  GamePart gamePart = GamePart::None;
  bool     setupContent = false;
  bool     setupWindow = false;
  bool generatedLayer() const { return gamePart == GamePart::SetupArt && id < 0; }
  float drawX() const
  {
    return x + (x - centerX) * (zoom - 1);
  }
  float drawY() const
  {
    return y + (y - centerY) * (zoom - 1);
  }
};
using Scene = std::vector<Element>;
struct Stats
{
  int    ready{}, total{}, textures{}, pending{};
  int    failed{}, prefetched{}, retiring{};
  int    peakRetiring{};
  double peakMiB{};
  double pixelMiB{}, rssMiB = -1., hwmMiB = -1.;
  int coveredImages{};
  double frontMiB{}, coveredMiB{}, sharedMiB{}, prefetchMiB{}, retiringMiB{}, loadAllMiB{};
  bool   keepTabs{};
  int    hiddenTabs{}, hiddenViews{};
  double hiddenTabMiB{};
  size_t reusedTabViews{};
  const char* gameEntry = "overlay";
  const char* gamePhase = "outside";
  double gameBackdropMiB{}, gameCardsMiB{}, gameDevicesMiB{}, gameSetupMiB{}, gameSharedMiB{};
  double gameArtBoundMiB{}; // Inclusive of shared handles. Not an additive bucket.
  int    gameLayers{}, generatedLayers{}, gameArtTextures{}, gameWindowW{}, gameWindowH{}, offscreenTextures{};
  int    gameRetiredLive{};
  double gameRetiredArtMiB{}, gameReusedArtMiB{}, gameRetiredBlurMiB{};
  bool   gameRetiredWindow{};
  bool   gameWindowClosing{};
  bool   gameShared{};
  float  gameBlur{};
  double offscreenMiB{};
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
    MediaOptions = -5,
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
  bool                      motion = true, immediate = false, fitGuide = false, keepTabs = false;
  GameEntry                 gameEntry = GameEntry::Overlay;
  int                       gameLayers = 1;
  float                     gameBlur = 0.f;
  bool                      gameShared = false;
  GameSetup                 setup;
  bool legacyGame() const { return gameEntry == GameEntry::Legacy; }
  bool needsGameSetup() const { return !setup.done && !legacyGame() && gameEntry != GameEntry::Off; }
  void configureGame(GameConfig options);
  const char* gameEntryName() const;
  const char* gamePhase() const;
  Profiles                  profiles;
  Member&       viewer() { return profiles.active < 0 ? profiles.guest : profiles.members.at(profiles.active); }
  const Member& viewer() const { return profiles.active < 0 ? profiles.guest : profiles.members.at(profiles.active); }
  std::vector<UsbItem> usbItems() const;
  bool                 advanceUsb(int milliseconds);
  Transfer transfer;
  Collection collection = Collection::None;
  bool matEditing = false;
  Mat matDraft;
  Mat artMat(int id) const;
  MultiView multi;
  enum MediaItem { Preference, Continue, Later, Parental, Sound, MediaCount };
  bool parental = false;
  int mediaReturnCol = 0;
  struct GameBar
  {
    bool open = false;
    int focus = 0, genre = 0, ratio = 0;
  } gameBar;
  bool gameSource() const;
  bool gameBarAvailable() const;
  string mediaValue(int index) const;
  void mediaChoices(std::vector<Choice>& choices) const;
  int sourceImage(int port) const;
  std::vector<int> sourceChoices() const;
  std::array<int, AppCount> appOrder{};
  // Each array is a permutation. The suffix after the visible count holds hidden apps.
  std::array<int, AppCount> draftApps{};
  int                       visibleApps = AppCount, draftCount = AppCount;
  int                       picked = -1, editOrigin = 0;
  bool                      editing = false, hiddenRow = false;
  SortStep                  sorting = SortStep::None;
  bool                           undoSort = false;
  std::array<int, AppCount>      sortedApps{};
  std::array<unsigned, AppCount> appUses{};
  std::set<int>                  lockedApps;
  AppPopup                       appPopup;
  ChannelMenu                    channelMenu;
  int                            shortcutId(int asset) const;
  bool                           shortcutLocked(int shortcut) const;
  std::vector<int>               channelRows() const;
  int                            tunedChannel() const;
  bool                           channelAvailable() const;
  GuidePopup                     guidePopup  = GuidePopup::None;
  bool                      cancelGuide = false;
  bool                      hasHoldAction() const;
  void                      beginAppEdit(bool pick);
  void                      editApps(const string& key, bool ok, bool back);
  Panel                     panel   = Panel::None;
  int                       option  = 0;
  Search                    search;
  Devices                   devices;
  Settings                  settings;
  // Each profile remembers its own resume target. Device names are shared.
  int                 inputImage(int port) const;
  int                 filter = 0, slot = 0, action = 0;
  bool                playing = false, slideshow = false, autoUpdate = false, controller = false;
  bool                artDetails = false;
  int                 gameRating = 0, gamePreference = 0;
  bool                tailored = false, music = false;
  std::set<int>       installed, updates, reservations;
  std::array<bool, 6> services{};
  std::vector<int>    gallery;
  std::vector<string> actions() const;
  std::vector<string> gameActions() const;
  int                 programme(int channel, int time) const;
  string              station(int id) const;
  int                 large(int id) const;
  bool                advanceSlide();
  bool                enteringText() const
  {
    return !help && !multi.active() && (panel == Panel::Search || (panel == Panel::Profile && profiles.page == Profiles::Page::Name) || (panel == Panel::Settings && settings.page == SettingsPage::Search)) && dialog < 0;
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
  void beginGameSetup();
  void gameSetupKey(const string& key, bool ok, bool back);
  void gameAction();
  bool directGameInput() const;
  void selectTab(int section);
  void channelKey(const string& k, bool ok, bool back);
  void tune(int index);
  void playBroadcast(int id);
  void showGuide(int index);
  void startMulti(bool phone = false);
  void mediaKey(const string& key, bool ok, bool back);
  void barKey(const string& key, bool ok, bool back);
  void multiKey(const string& k, bool ok, bool back);
  void rememberArt();
  void openCollection(Collection source);
  void collectionKey(const string& k, bool ok, bool back);
  void galleryKey(const string& k, bool ok, bool back);
  void closeGuide();
  void appPopupKey(const string& k, bool ok, bool back);
  void showAppMenu(int id);
  void requestPin(int id, AppPopup::Task task);
  void launchApp(int id);
  void useShortcut(bool verified = false);
  void removeApp();
  void open(Panel menu);
  void panelKey(const string& k, bool ok, bool back);
  void openItem(int id);
  void openGallery(std::vector<int> ids, int first, bool slides = false, bool details = false);
  void hubAction();
  void enterInput(int port);
  void usbKey(const string& k, bool ok, bool back);
  void profileKey(const string& k, bool ok, bool back);
  void deviceKey(const string& k, bool ok, bool back);
  void settingsKey(const string& k, bool ok, bool back);
  void searchKey(const string& k, bool ok, bool back);
  void detailKey(const string& k, bool ok, bool back);
};
string                     title(int index);
void                       writeScene(const Library&, const Scene&, const string&);
void                       exercise(const Library&);
void                       audit(const Library&, const string& file);
const std::vector<string>& tour();
} // namespace TvHome
