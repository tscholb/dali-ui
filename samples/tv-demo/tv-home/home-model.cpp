// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <fstream>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <utility>
#include "home-hub.h"

namespace TvHome
{
using std::to_string;
string title(int i)
{
  static const char* names[] = {"비가 그친 서울", "가을의 온도", "라스트 랩", "모모의 숲", "달빛 연서", "북극의 밤", "블루 노트", "그라운드", "푸른 행성", "한 그릇 기행", "스테이지 온", "여름의 항해", "네온 시티", "작은 야생", "두 번째 궤도", "눈 오는 카페", "궤도 너머"};
  return names[std::clamp(i, 0, 16)];
}
Library::Library(string path)
: root(std::move(path))
{
  if(root.empty() || root.back() != '/') root += '/';
  std::ifstream f(root + "catalog.tsv");
  string        line;
  if(!getline(f, line)) throw std::runtime_error("No catalog in " + root);
  if(!line.empty() && line.back() == '\r') line.pop_back();
  if(line != "id\tpath\twidth\theight\tcodec\trole\tstill\taxis\tstart\tend\tbinding") throw std::runtime_error("Invalid catalog header in " + root);
  std::map<string, int*> bindings  = {{"hero0", &covers[0]}, {"hero1", &covers[1]}, {"hero2", &covers[2]}, {"shadeX", &shadeX}, {"shadeY", &shadeY}};
  bindings.emplace("gameWelcome", &setupArt[0]);
  bindings.emplace("gameController", &setupArt[1]);
  bindings.emplace("gamePreference", &setupArt[2]);
  for(size_t i = 0; i < setupExtra.size(); ++i)
    bindings.emplace("gameLayer" + to_string(i + 2), &setupExtra[i]);
  bool hasPhotos = false, hasLive = false, hasApps = false;
  while(getline(f, line))
  {
    std::istringstream in(line);
    in.imbue(std::locale::classic());
    Asset a;
    a.slot = static_cast<int>(slots.size());
    string tag, extra;
    if(!(in >> a.id >> a.path >> a.w >> a.h >> a.format >> a.role >> a.still >> a.axis >> a.start >> a.end >> tag) || in >> extra ||
       a.id < 0 || a.w <= 0 || a.h <= 0 || a.still < 0 || a.still > 16 || a.path.front() == '/' || a.path.find("..") != string::npos)
      throw std::runtime_error("Invalid catalog row " + to_string(a.slot + 2));
    if(a.role == "gradient" && ((a.axis != "x" && a.axis != "y") || !(0 <= a.start && a.start < a.end && a.end <= 1)))
      throw std::runtime_error("Invalid gradient " + a.path);
    if(tag != "-")
    {
      auto it = bindings.find(tag);
      if(it == bindings.end() || *it->second >= 0) throw std::runtime_error("Unknown or repeated binding " + tag);
      if(tag == "shadeX" || tag == "shadeY")
      {
        if(a.role != "gradient" || a.axis != (tag == "shadeX" ? "x" : "y")) throw std::runtime_error("Invalid shade " + tag);
      }
      else if(tag.rfind("game", 0) == 0)
      {
        if(a.role != "game-setup") throw std::runtime_error("Expected setup artwork for " + tag);
      }
      else if(a.role != "photo")
        throw std::runtime_error("Expected a photo for " + tag);
      *it->second = a.id;
    }
    if(a.role == "game-setup" && tag == "-") throw std::runtime_error("Missing setup artwork binding");
    auto [it, inserted] = byId.emplace(a.id, a);
    const Asset& prev   = it->second;
    if(!inserted && (prev.path != a.path || prev.w != a.w || prev.h != a.h || prev.format != a.format || prev.role != a.role || prev.still != a.still || prev.axis != a.axis || prev.start != a.start || prev.end != a.end))
      throw std::runtime_error("Conflicting asset ID " + to_string(a.id));
    if(a.role == "photo")
    {
      if(a.format == "J420")
        hasLive = true;
      else
        hasPhotos = true;
    }
    if(a.role == "logo" || a.role == "icon" || a.role == "art") hasApps = true;
    slots.push_back(a);
  }
  // The public demo needs no additional files. Optional setup-only artwork
  // must stay out of the home, app, search and gallery collections.
  for(size_t i = 0; i < setupArt.size(); ++i)
    if(setupArt[i] < 0) setupArt[i] = covers[(i + 1) % covers.size()];
  for(const auto& binding : bindings)
    if(*binding.second < 0 && binding.first.rfind("gameLayer", 0) != 0) throw std::runtime_error("Missing binding " + binding.first);
  if(!hasPhotos || !hasLive || !hasApps) throw std::runtime_error("Missing a tab's images");
  for(const auto& [id, a] : byId)
  {
    if(a.role == "photo")
    {
      sections[a.format == "J420" ? Live : ForYou].push_back(id);
      // Use the best available variant for a large preview and search result.
      auto [entry, inserted] = titles.emplace(title(a.still), id);
      const auto& current    = get(entry->second);
      if(!inserted && int64_t(a.w) * a.h > int64_t(current.w) * current.h) entry->second = id;
    }
    else if(a.role == "logo" || a.role == "icon" || a.role == "art")
      sections[Apps].push_back(id);
  }
  // Virtual USB media: one item per subject, using the smallest suitable
  // thumbnail. The viewer can request the larger variant with large().
  std::map<int, int> thumbnails;
  for(int id : sections[ForYou])
  {
    const auto& candidate = get(id);
    auto [it, inserted] = thumbnails.emplace(candidate.still, id);
    const auto& old = get(it->second);
    if(!inserted && (old.w < 400 ? candidate.w > old.w : candidate.w >= 400 && candidate.w < old.w))
      it->second = id;
  }
  for(const auto& entry : thumbnails)
    media.push_back({entry.second, int(media.size() % 3) + 1});

  // App variants can share a display name. Keep all files for the loading experiment.
  std::ifstream labels(root + "app-names.tsv");
  int           assetId;
  while(labels >> assetId && labels.get() == '\t' && getline(labels, line))
  {
    if(!line.empty() && line.back() == '\r') line.pop_back();
    if(!line.empty()) appNames[assetId] = line;
  }
  auto&            store = sections[Apps];
  std::set<string> shown;
  store.erase(std::remove_if(store.begin(), store.end(), [&](int id)
  {
    const auto& a = get(id);
    for(int i = 0; i < Model::AppCount; ++i)
      if(a.path == "ui/app" + to_string(i) + ".webp") appNames.emplace(id, apps[i]);
    if(!appNames.count(id)) return a.role == "art";
    return !shown.insert(appNames.at(id)).second;
  }),
              store.end());
  if(store.empty())
    for(auto& [id, a] : byId)
      if(a.role == "art") store.push_back(id);
  // Curate the fictional channels by artwork, never by a particular catalog's IDs.
  auto curate = [&](Section section, std::initializer_list<int> themes)
  {
    auto&                         items = sections[section];
    std::vector<std::vector<int>> variants;
    for(int still : themes)
    {
      size_t n = 0;
      for(int id : sections[ForYou])
      {
        if(get(id).still != still) continue;
        if(n == variants.size()) variants.emplace_back();
        variants[n++].push_back(id);
      }
    }
    for(const auto& group : variants) items.insert(items.end(), group.begin(), group.end());
    if(items.empty()) items = sections[ForYou];
  };
  curate(Art, {12, 8, 11, 6, 15, 5});
  curate(Game, {2, 3, 11, 10, 16, 12});
  curate(Daily, {9, 7, 3, 12, 15, 10});
  auto& home    = sections[ForYou];
  auto  playing = std::find_if(home.begin(), home.end(), [&](int id)
   { return get(id).still == 2; });
  if(playing != home.end()) std::rotate(home.begin(), playing, playing + 1);
}

string Library::imagePath(const string& relative) const
{
  // Navigation glyphs belong to the app, independent of the selected workload.
  return (relative.rfind("ui/nav-", 0) == 0 ? string(RESOURCES_DIR) : root) + relative;
}
std::vector<std::vector<int>> Model::rails() const
{
  auto ids = lib.sections.at(tab);
  if(tab == ForYou && (viewer().lastInput >= 0 || viewer().lastMedia >= 0))
    ids.front() = viewer().lastInput >= 0 ? inputImage(viewer().lastInput) : viewer().lastMedia;
  if((tab == Art && hero > 0) || (tab == Live && filter > 0))
  {
    // Group by subject. Show each title once even when several sizes exist.
    static const std::set<int> exhibitions[] = {{}, {8, 11, 5}, {12, 15, 6}};
    static const std::set<int> categories[]  = {{}, {0, 1, 4, 12, 14, 15}, {2, 7}, {6, 10}, {5, 8, 11, 13}, {3, 13}};
    const auto&                group         = tab == Art ? exhibitions[hero] : categories[filter];
    std::set<int>              seen;
    std::vector<int>           selected;
    for(int id : ids)
    {
      int still = lib.get(id).still;
      if(group.count(still) && seen.insert(still).second) selected.push_back(id);
    }
    if(!selected.empty()) ids.swap(selected);
  }
  const size_t                  lead = std::min<size_t>(tab == Daily || tab == Apps ? 6 : 5, ids.size());
  std::vector<std::vector<int>> result;
  result.emplace_back(ids.begin(), ids.begin() + lead);
  // Curated tabs repeat the same subjects in several encodings. Start
  // successive shelves on a different subject, keeping all variants reachable.
  const bool   curated  = tab == Art || tab == Daily || tab == Game;
  const size_t perShelf = curated ? 6 : 12;
  for(size_t i = lead; i < ids.size(); i += perShelf)
  {
    auto& shelf = result.emplace_back(ids.begin() + i, ids.begin() + std::min(ids.size(), i + perShelf));
    if(curated)
    {
      const size_t offset = tab == Daily ? result.size() + 3 : result.size() + (tab == Game ? gamePreference : 0);
      std::rotate(shelf.begin(), shelf.begin() + offset % shelf.size(), shelf.end());
    }
  }
  if(tab == Apps && !installed.empty()) result.emplace_back(installed.begin(), installed.end());
  const int service = app >= 0 ? app : (tab == ForYou ? viewer().preferredService : -1);
  if(service >= 0 && result.size() > 1)
  {
    auto& items = result[1];
    std::rotate(items.begin(), items.begin() + (service + 1) * 5 % items.size(), items.end());
  }
  if(tab == ForYou && !viewer().continueServices.empty())
  {
    // One synthetic programme per enabled provider. Do not replace the resume card.
    auto& shelf = result.emplace_back();
    for(int provider : viewer().continueServices)
      shelf.push_back(lib.sections[ForYou][provider % lib.sections[ForYou].size()]);
  }
  return result;
}

int Model::current() const
{
  if(row == Featured || row >= FirstShelf)
    return rails().at(row == Featured ? 0 : row - 1).at(col);
  if(tab == Live || tab == Daily || tab == Game)
  {
    const auto lead = rails().front();
    return lead.at(hero % lead.size());
  }
  return lib.covers[hero];
}

string Model::itemTitle(int id) const
{
  const auto& a = lib.get(id);
  if(a.role == "photo") return title(a.still);
  if(lib.appNames.count(id)) return lib.appNames.at(id);
  const auto& ids = lib.sections[Apps];
  return "스튜디오 " + to_string(1 + std::distance(ids.begin(), std::find(ids.begin(), ids.end(), id)));
}

string Model::state() const
{
  return to_string(tab) + ":" + to_string(row) + ":" + to_string(col) + ":" +
         to_string(static_cast<int>(panel) - 1) + ":" + to_string(hero) + ":" + to_string(dialog);
}

void Model::selectTab(int section)
{
  filter    = 0;
  tab       = section;
  hero      = 0;
  app       = -1;
  companion = false;
}

bool Model::hasHoldAction() const
{
  if(help || multi.active() || editing || channelMenu.open || appPopup.page != AppPopup::Page::Closed) return false;
  if(dialog >= 0) return !playing && installed.count(dialog);
  if(panel == Panel::Manage) return !options().empty();
  if(panel == Panel::None && tab == Apps && (row == Featured || row >= FirstShelf))
    return installed.count(current());
  return inputTiles() || (panel == Panel::Guide && guidePopup == GuidePopup::None) ||
         (panel == Panel::None && tab == ForYou && row == Shortcuts && col < visibleApps);
}

void Model::beginAppEdit(bool pick)
{
  sorting    = SortStep::None;
  editOrigin = col;
  editing    = true;
  draftApps  = appOrder;
  draftCount = visibleApps;
  hiddenRow  = !draftCount;
  if(!pick) col = 0;
  picked = pick ? col : -1;
}

void Model::editApps(const string& k, bool ok, bool back)
{
  if(sorting == SortStep::Preview)
  {
    if(k == "Left" || k == "Right") undoSort = k == "Right";
    if(back || (ok && undoSort))
      sorting = SortStep::Button;
    else if(ok)
    {
      appOrder    = sortedApps;
      visibleApps = draftCount;
      sorting     = SortStep::None;
      editing     = false;
      picked      = -1;
      col         = 0;
    }
    return;
  }
  else if(sorting == SortStep::Button)
  {
    if(back || k == "Down")
      sorting = SortStep::None;
    else if(ok)
    {
      sortedApps = draftApps;
      std::stable_sort(sortedApps.begin(), sortedApps.begin() + draftCount, [&](int a, int b)
      { return appUses[a] > appUses[b]; });
      undoSort = false;
      sorting  = SortStep::Preview;
    }
    return;
  }
  else if(k == "Up" && !hiddenRow && draftCount > 1)
  {
    sorting = SortStep::Button;
    return;
  }
  if(back || (ok && (picked >= 0 || hiddenRow)))
  {
    if(!back)
    {
      appOrder    = draftApps;
      visibleApps = draftCount;
    }
    if(back) col = editOrigin;
    else if(hiddenRow) col = visibleApps;
    picked = -1;
    editing = hiddenRow = false;
    return;
  }
  const int dx = (k == "Right") - (k == "Left");
  const int first = hiddenRow ? draftCount : 0;
  const int last = hiddenRow ? AppCount : draftCount;
  const int next = std::clamp(col + dx, first, last - 1);
  if(picked >= 0 && next != col)
  {
    std::swap(draftApps[col], draftApps[next]);
    picked = next;
  }
  col = next;
  if(ok)
    picked = col;
  else if(k == "Down" && !hiddenRow)
  {
    if(picked >= 0)
    {
      std::rotate(draftApps.begin() + col, draftApps.begin() + col + 1, draftApps.begin() + draftCount);
      --draftCount;
    }
    if(draftCount < AppCount)
    {
      hiddenRow = true;
      picked    = -1;
      col       = draftCount;
    }
  }
  else if(k == "Up" && hiddenRow)
  {
    std::rotate(draftApps.begin() + draftCount, draftApps.begin() + col, draftApps.begin() + col + 1);
    hiddenRow = false;
    col = picked = draftCount++;
  }
}

bool Model::key(const string& k)
{
  const bool back = k == "Escape" || k == "BackSpace" || k == "Back";
  const bool ok   = k == "Return" || k == "KP_Enter" || k == "space";
  if(k == "F1")
  {
    help = !help;
    return true;
  }
  if(help)
  {
    if(back) help = false;
    return true;
  }
  if(enteringText() && k != "Home")
  {
    if(panel == Panel::Profile) profileKey(k, ok, back);
    else searchKey(k, ok, back);
    return true;
  }
  if(k == "g")
  {
    gradients = !gradients;
    return true;
  }
  if(k == "t")
  {
    motion = !motion;
    return true;
  }
  if(k == "r")
  {
    immediate = !immediate;
    return true;
  }
  if(k == "v")
  {
    keepTabs = !keepTabs;
    return true;
  }
  if(k == "c")
  {
    all = !all;
    return true;
  }
  if(k == "p")
  {
    preload = !preload;
    return true;
  }
  if(k == "e")
  {
    fitGuide = !fitGuide;
    return true;
  }
  if(k == "d")
  {
    fit = !fit;
    return true;
  }
  if(k == "m")
  {
    hud = !hud;
    return true;
  }
  if(k == "Home" || k == "h" || k == "F7")
  {
    // F7 is a lab shortcut. Skip warming Art and Live on the way to Game.
    selectTab(k == "F7" ? Game : ForYou);
    row    = Featured;
    col    = 0;
    setup.page = GameSetup::Closed;
    dialog = picked = -1;
    editing = hiddenRow = false;
    sorting = SortStep::None;
    appPopup = {};
    multi = {};
    open(Panel::None);
    if(tab == Game) beginGameSetup();
    return true;
  }
  if(setup.page != GameSetup::Closed)
  {
    gameSetupKey(k, ok, back);
    return true;
  }
  if(appPopup.page != AppPopup::Page::Closed)
  {
    appPopupKey(k, ok, back);
    return true;
  }
  if(multi.active())
  {
    multiKey(k, ok, back);
    return true;
  }
  if(gameBar.open || k == "F6")
  {
    barKey(k, ok, back);
    return true;
  }
  if(k == "F5" && !channelMenu.open &&
     (channelAvailable() || (panel == Panel::Settings && settings.page == SettingsPage::Quick) ||
      (panel == Panel::Inputs && devices.page == InputPage::Preview && option < UsbBrowser::Port)))
  {
    startMulti();
    return true;
  }
  if(channelMenu.open || k == "F3" || k == "F4" || k == "Guide" || k == "ChannelList" ||
     k == "Page_Up" || k == "Page_Down" || k == "ChannelUp" || k == "ChannelDown")
  {
    if(channelAvailable()) channelKey(k, ok, back);
    return true;
  }
  if(dialog >= 0)
  {
    detailKey(k, ok, back);
    return true;
  }
  // Preview is non-modal. Horizontal input still belongs to the navigation bar.
  if(panel == Panel::Settings && settings.page == SettingsPage::Preview)
  {
    if(ok || k == "Down")
    {
      open(Panel::Settings);
      return true;
    }
    if(!back && k != "Left" && k != "Right") return true;
    open(Panel::None);
    if(back) return true;
  }
  if(panel != Panel::None)
  {
    panelKey(k, ok, back);
    return true;
  }
  if(editing)
  {
    editApps(k, ok, back);
    return true;
  }
  if(back)
  {
    if(companion)
      companion = false;
    else if(hud)
      hud = false;
    else if(row != Featured || col || tab || hero || app >= 0)
      key("Home");
    else
      return false;
    return true;
  }
  const int dx = (k == "Right") - (k == "Left");
  if(row == Navigation)
  {
    if(companion)
    {
      companion = false;
      if(ok) row = Prompts;
      return true;
    }
    if(k == "Up" && col == ForYou)
    {
      companion = true;
      return true;
    }
    if(dx)
    {
      col = std::clamp(col + dx, -4, static_cast<int>(SectionCount) + 1);
      if(col >= 0 && col < SectionCount) selectTab(col);
      if(col == -1)
      {
        open(Panel::Settings);
        settings.page = SettingsPage::Preview;
      }
    }
    if((ok && col < 0) || (k == "Down" && col == -1))
    {
      static constexpr Panel menus[] = {Panel::Profile, Panel::Search, Panel::Inputs, Panel::Settings};
      open(menus[col + 4]);
    }
    else if(ok && col == SectionCount)
      open(Panel::Saved);
    else if(ok && col == SectionCount + 1)
      help = true;
    else if(k == "Down" || ok)
    {
      row = ok ? Featured : Banner;
      col = 0;
      if(tab == Game) beginGameSetup();
    }
    return true;
  }
  if(row == Banner)
  {
    const bool followsCards = tab == Live || tab == Daily || tab == Game;
    if(dx)
    {
      const int count = followsCards ? int(rails().front().size()) : 3;
      hero            = (hero + dx + count) % count;
    }
    if(k == "Up")
    {
      row = Navigation;
      col = tab;
    }
    if(k == "Down")
    {
      row = Featured;
      if(followsCards) col = hero;
    }
    if(ok)
    {
      if(tab == Apps && hero > 0)
      {
        filter = hero;
        open(Panel::Manage);
      }
      else if(tab == Art)
        openGallery(rails().front(), 0);
      else if(tab == Apps)
      {
        row = Featured;
        col = 0;
      }
      else if(tab == ForYou)
        openItem(lib.covers[hero]);
      else
      {
        const auto lead     = rails().front();
        const int  selected = hero % lead.size();
        if(tab == Daily)
        {
          open(Panel::Service);
          option = selected;
        }
        else
          openItem(lead.at(selected));
      }
    }
    return true;
  }

  const auto items = rails();
  if(row == MediaOptions)
  {
    col = std::clamp(col + dx, 0, int(MediaCount) - 1);
    if(k == "Up")
    {
      row = items.size() == 1 ? Prompts : int(items.size());
      col = row == Prompts ? 0 : std::min(mediaReturnCol, int(items.back().size()) - 1);
    }
    else if(ok)
      open(col == Later ? Panel::Saved : Panel::Media);
    return true;
  }
  if(tab == ForYou && k == "Down" &&
     ((items.size() > 1 && row == int(items.size())) || (items.size() == 1 && row == Prompts)))
  {
    mediaReturnCol = col;
    row = MediaOptions;
    col = 0;
    return true;
  }
  if(row == GameOptions)
  {
    col = std::clamp(col + dx, 0, int(std::size(gameOptions)) - 1);
    if(k == "Up")
    {
      row = int(items.size());
      col = 0;
    }
    else if(ok)
    {
      open(Panel::Gaming);
      option = col;
    }
    return true;
  }
  if(tab == Game && k == "Down" && row == int(items.size()))
  {
    row = GameOptions;
    col = 0;
    return true;
  }
  if(row == Prompts)
  {
    col = std::clamp(col + dx, 0, 4);
    if(ok && col == 4)
      promptOffset = (promptOffset + 1) % std::size(prompts);
    else if(ok)
    {
      open(Panel::Search);
      search.input = promptQueries[(promptOffset + col) % std::size(prompts)];
      if(!options().empty()) search.result = 0;
    }
    else if(k == "Up" || (k == "Down" && items.size() > 1))
    {
      row = k == "Up" ? Shortcuts : FirstShelf;
      col = 0;
      app = -1;
    }
    return true;
  }
  if(row == Shortcuts)
  {
    if(tab != ForYou)
    {
      col = std::clamp(col + dx, 0, static_cast<int>(actions().size()) - 1);
      if(ok)
        hubAction();
      else if(k == "Up" || (k == "Down" && items.size() > 1))
      {
        if(tab == Apps)
        {
          if(k == "Down") return true;
          row = items.size() > 1 ? int(items.size()) : Featured;
        }
        else
          row = k == "Up" ? Featured : FirstShelf;
        col = tab == Game && !legacyGame() && row == Featured ? hero : 0;
      }
      return true;
    }
    if((k == "Menu" || k == "F2") && col < visibleApps)
    {
      beginAppEdit(true);
      return true;
    }
    const int pencil = visibleApps + static_cast<int>(devices.pinned.size());
    col              = std::clamp(col + dx, 0, pencil);
    if(ok && col >= visibleApps && col < pencil)
    {
      int source = devices.pinned[col - visibleApps];
      open(Panel::Inputs);
      enterInput(source);
      return true;
    }
    if(ok && col == pencil)
    {
      beginAppEdit(false);
      return true;
    }
    if(ok)
    {
      useShortcut();
      return true;
    }
    if(k == "Up" || k == "Down")
    {
      row = k == "Down" ? Prompts : Featured;
      col = 0;
    }
    return true;
  }

  const auto& cards = items.at(row == Featured ? 0 : row - 1);
  if(tab == Apps && (k == "F2" || k == "Menu") && installed.count(cards.at(col)))
  {
    showAppMenu(cards.at(col));
    return true;
  }
  if(dx) col = std::clamp(col + dx, 0, static_cast<int>(cards.size()) - 1);
  if(ok)
  {
    if(tab == ForYou && row == Featured && col == 0 && viewer().lastInput >= 0)
    {
      open(Panel::Inputs);
      enterInput(viewer().lastInput);
    }
    else if(tab == ForYou && row == Featured && col == 0 && viewer().lastMedia >= 0)
    {
      const int id = viewer().lastMedia;
      if(lockedApps.count(id))
        requestPin(id, AppPopup::Task::Resume);
      else if(installed.count(id))
        launchApp(id);
      else
      {
        openItem(id);
        playing = true;
      }
    }
    else if(tab == Art)
    {
      openGallery(cards, col, false, true);
    }
    else if(tab == Daily && row == Featured)
    {
      open(Panel::Service);
      option = col;
    }
    else if(tab == ForYou && row >= FirstShelf && parental)
      requestPin(cards.at(col), AppPopup::Task::Card);
    else
      openItem(cards.at(col));
  }
  if(k == "Up")
  {
    if(row == Featured && (tab == Live || tab == Daily || tab == Game)) hero = col;
    if(row == FirstShelf && tab == ForYou && app < 0)
      row = Prompts;
    else
      row = tab == Apps && row == FirstShelf ? Featured : row - 1;
    col = 0;
  }
  if(k == "Down" && tab == Apps)
  {
    // Apps places the management actions after the last row of tiles.
    const int next = row == Featured ? FirstShelf : row + 1;
    row            = next > int(items.size()) ? Shortcuts : next;
    col            = 0;
  }
  else if(k == "Down" && row < static_cast<int>(items.size()))
  {
    if(tab == Game && !legacyGame() && row == Featured) hero = col;
    ++row;
    col = 0;
  }
  return true;
}

const std::vector<string>& tour()
{
  static const std::vector<string> steps = {"Home", "Right", "Right", "Right", "Right", "Down", "Right", "Down", "Down", "Right", "Right", "Right", "Right", "Down", "Home", "Up", "Up", "Right", "Right", "Return", "Home"};
  return steps;
}
} // namespace TvHome
