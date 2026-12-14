// SPDX-License-Identifier: Apache-2.0
#include "home-model.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace TvHome
{
using std::to_string;
namespace
{
const char*        apps[] = {"nova+", "PLAY", "Flick", "MUSE", "ON AIR", "WAVE", "pop!", "KIDS", "arena", "CINE", "SONA", "day.", "LOOP"};
constexpr unsigned ink = 0x0b0f17, white = 0xffffff, quiet = 0xb0bdcf, blue = 0x6bbdff;
string             dec(double v)
{
  std::ostringstream s;
  s << std::fixed << std::setprecision(2) << v;
  return s.str();
}
} //namespace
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
  bool                   hasPhotos = false, hasLive = false, hasApps = false;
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
      else if(a.role != "photo")
        throw std::runtime_error("Expected a photo for " + tag);
      *it->second = a.id;
    }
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
  for(const auto& binding : bindings)
    if(*binding.second < 0) throw std::runtime_error("Missing binding " + binding.first);
  if(!hasPhotos || !hasLive || !hasApps) throw std::runtime_error("Missing a tab's images");
}
double rssMiB()
{
  std::ifstream f("/proc/self/status");
  string        line;
  while(getline(f, line))
    if(line.find("VmRSS:") == 0) return std::stod(line.substr(6)) / 1024.0;
  return -1;
}
std::vector<std::vector<int>> Model::rails() const
{
  if(favorites) return {std::vector<int>(saved.begin(), saved.end())};
  std::vector<int> ids;
  for(auto& entry : lib.byId)
  {
    auto& a = entry.second;
    if(tab == 2)
    {
      if(a.role == "logo" || a.role == "icon" || a.role == "art") ids.push_back(a.id);
    }
    else if(a.role == "photo" && ((tab == 1) == (a.format == "J420")))
      ids.push_back(a.id);
  }
  if(app >= 0) std::rotate(ids.begin(), ids.begin() + ((app + 1) * 5 % ids.size()), ids.end());
  std::vector<std::vector<int>> result;
  for(size_t i = 0; i < ids.size(); i += 12) result.emplace_back(ids.begin() + i, ids.begin() + std::min(ids.size(), i + 12));
  return result;
}
int Model::current() const
{
  if(row <= 0) return lib.covers[hero];
  auto r = rails();
  return r.at(row - 1).empty() ? -1 : r.at(row - 1).at(col);
}
string Model::state() const
{
  return to_string(tab) + ":" + to_string(row) + ":" + to_string(col) + ":" + to_string(side) + ":" + to_string(hero) + ":" + to_string(dialog);
}
bool Model::key(string k)
{
  if(k == "g")
  {
    gradients = !gradients;
    return true;
  }
  if(k == "c")
  {
    all = !all;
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
  if(k == "Home" || k == "h")
  {
    side = dialog = app = -1;
    tab = row = hero = col = 0;
    favorites              = false;
    return true;
  }
  bool back = k == "Escape" || k == "BackSpace" || k == "Back", ok = k == "Return" || k == "KP_Enter" || k == "space";
  if(dialog >= 0)
  {
    if(ok)
    {
      if(!saved.erase(dialog)) saved.insert(dialog);
      if(favorites)
      {
        dialog = -1;
        col    = 0;
        if(saved.empty()) row = 0;
      }
    }
    if(back) dialog = -1;
    return true;
  }
  if(back)
  {
    if(hud)
      hud = false;
    else if(side >= 0)
      side = -1;
    else if(favorites || row || col || tab || app != -1)
      key("Home");
    else
      return false;
    return true;
  }
  if(side >= 0)
  {
    if(k == "Down") side = std::min(4, side + 1);
    if(k == "Up") side = std::max(0, side - 1);
    if(k == "Right") side = -1;
    if(ok)
    {
      int selection = side;
      side          = -1;
      if(selection == 4)
        hud = !hud;
      else
      {
        key("Home");
        tab       = selection % 3;
        hero      = tab;
        favorites = selection == 3;
        if(favorites && !saved.empty()) row = 1;
      }
    }
    return true;
  }
  if(row == -2)
  {
    if(k == "Right") hero = (hero + 1) % 3;
    if(k == "Left") hero = (hero + 2) % 3;
    if(k == "Down") row = -1;
    if(ok) dialog = lib.covers[hero];
    return true;
  }
  if(row == -1)
  {
    if(k == "Up") row = -2;
    if(k == "Down" || ok)
    {
      row = 0;
      col = 0;
    }
    if(k == "Left" && tab == 0)
      side = 0;
    else if(k == "Left" || k == "Right")
    {
      tab       = std::clamp(tab + (k == "Left" ? -1 : 1), 0, 2);
      hero      = tab;
      favorites = false;
      app       = -1;
    }
    return true;
  }
  auto items = rails();
  if(k == "Left" && col == 0)
  {
    side = favorites ? 3 : tab;
    return true;
  }
  if(k == "Left") --col;
  if(k == "Right") col = std::min(col + 1, row ? int(items.at(row - 1).size()) - 1 : 12);
  if(k == "Down" && row < int(items.size()) && !items[row].empty())
  {
    ++row;
    col = std::min(col, int(items[row - 1].size()) - 1);
  }
  if(k == "Up")
  {
    --row;
    col = 0;
  }
  if(ok)
  {
    if(row == 0)
    {
      app       = col;
      col       = 0;
      favorites = false;
      row       = 1;
    }
    else
      dialog = current();
  }
  return true;
}
const std::vector<string>& tour()
{
  static const std::vector<string> steps = {"Home", "Right", "Down", "Right", "Right", "Right", "Right", "Right", "Right", "Down", "Down", "Down", "Up", "Up", "Home", "Up", "Right", "Down", "Down", "Home"};
  return steps;
}
Scene Model::scene(const Stats& stats, float scale) const
{
  Scene elements;
  auto  box = [&](string key, float x, float y, float w, float h, unsigned c, float radius = 0, float opacity = 1)
  { elements.push_back({key, Kind::Box, x, y, w, h, "", c, opacity, 0, false, false, radius}); };
  auto text = [&](string key, float x, float y, float w, float h, string val, int font, unsigned color = white, bool bold = false, bool center = false)
  { elements.push_back({key, Kind::Label, x, y, w, h, val, color, 1, font, bold, center}); };
  auto image = [&](string key, string path, float x, float y, float w, float h, float radius = 0)
  { elements.push_back({key, Kind::Image, x, y, w, h, path, white, 1, 0, false, false, radius}); };
  auto resource = [&](string key, int id, float x, float y, float w, float h, float radius = 0, bool reserve = false)
  {
    const auto& a = lib.get(id);
    image(key, a.path, x, y, w, h, radius);
    auto& e = elements.back();
    e.id    = id;
    if(gradients && a.role == "gradient") e.kind = Kind::Gradient;
    // The stress layer keeps full-size sources, independent of the thumbnail experiment.
    const bool small = fit && !reserve && a.role != "gradient";
    e.desiredW       = small ? std::clamp(int(std::ceil(w * scale)), 1, a.w) : a.w;
    e.desiredH       = small ? std::clamp(int(std::ceil(h * scale)), 1, a.h) : a.h;
  };
  // Deliberately covered but attached. Repeated slots share the very same URL.
  if(all)
    for(const Asset& a : lib.slots) resource("load" + to_string(a.slot), a.id, 0, 0, 8, 8, 0, true);
  box("base", 0, 0, 1920, 1080, ink);
  auto         items  = rails();
  bool         upper  = row < 2;
  int          banner = row > 0 && tab != 2 && !favorites ? current() : lib.covers[hero];
  const Asset& item   = lib.get(banner);
  int          still  = item.still;
  float        shift  = upper ? 0 : 222;
  resource("banner", item.id, 0, -94 - shift, 1920, 1080);
  resource("hveil", lib.shadeX, 0, 0, 1920, 1080);
  resource("vveil", lib.shadeY, 0, -shift, 1920, 624);
  box("floor", 0, 623 - shift, 1920, 1080 - 623 + shift, ink);
  string line = still == 16 ? "지구와의 교신이 끊긴 뒤, 단 하나의 신호가 도착했다." : still == 12 ? "기억을 거래하는 도시에서 사라진 어제를 추적한다."
                                                                                    : still == 13 ? "첫눈이 내리기 전, 작은 여우의 모험이 시작된다."
                                                                                                  : "지금 가장 주목받는 이야기를 한곳에서 만나보세요.";
  text("studio", 162, upper ? 82 : 40, 850, 35, tab == 1 ? "N O V A    L I V E" : tab == 2 ? "N O V A    A P P S"
                                                                                           : "N O V A    O R I G I N A L",
       21, 0x9ad5ff, true);
  text("title", 156, upper ? 123 : 75, 850, upper ? 126 : 88, title(still), upper ? 88 : 62, white, true);
  if(upper)
  {
    text("copy", 162, 259, 930, 50, line, 29, 0xe0e6ee);
    bool focus = row == -2 && side < 0;
    box("button", 162, 342, 217, 67, focus ? 0xffffff : 0x333d4d, 34, focus ? 1 : .86);
    text("cta", 162, 342, 217, 67, "자세히 보기", 25, focus ? ink : white, true, true);
    for(int i = 0; i < 3; i++) box("dot" + to_string(i), 1700 + i * 30, 449, i == hero ? 22 : 10, 10, i == hero ? white : 0x798293, 5);
  }
  else
    text("subtitle", 163, 181, 820, 54, "선택한 콘텐츠     " + to_string(col + 1) + " / " + to_string(items.at(row - 1).size()), 25, quiet);
  const char* tabs[] = {"추천", "라이브", "앱"};
  for(int i = 0; i < 3; i++)
  {
    float  x = 763 + i * 144, y = 475 - shift;
    string key     = "tab" + to_string(i);
    bool   focused = (i == tab && row == -1 && side < 0);
    if(focused) box("tabfocus", x, y - 1, 131, 57, white, 29);
    text(key, x, y, 131, 55, tabs[i], 29, focused ? ink : i == tab ? white
                                                                   : quiet,
         true, true);
    if(i == tab && !focused) box("selected", x + 43, y + 54, 45, 5, white, 3);
  }
  if(upper)
  {
    int start = row == 0 ? std::clamp(col - 8, 0, 3) : 0;
    for(int i = start; i < std::min(13, start + 10); i++)
    {
      float x = 161 + (i - start) * 171, y = 582;
      bool  hot = row == 0 && col == i && side < 0;
      if(hot)
      {
        box("focus", x - 10, y - 10, 174, 110, white, 22);
        box("gap", x - 5, y - 5, 164, 100, ink, 17);
      }
      image("app" + to_string(i), "ui/app" + to_string(i) + ".webp", x, y, 154, 90, 13);
    }
  }
  const char* shelf[] = {"이어 보기", "오늘의 추천", "인기 급상승", "정주행 시리즈", "주말 영화관", "취향 저격", "다시 만나는 명작"};
  int         first   = upper ? 0 : row - 1;
  for(int r = first; r < std::min(int(items.size()), first + (upper ? 1 : 2)); r++)
  {
    float  y       = upper ? 714 : 340 + (r - first) * 340;
    string id      = to_string(r);
    string heading = favorites ? "저장한 콘텐츠" : app >= 0 && r == 0 ? string(apps[app]) + " 추천"
                                                 : tab == 1           ? string("실시간 채널  ") + to_string(r + 1)
                                                 : tab == 2           ? string("추천 앱  ") + to_string(r + 1)
                                                                      : shelf[r % 7];
    text("shelf" + id, 160, y, 900, 52, heading, 32, white, true);
    if(items.at(r).empty()) text("empty", 162, y + 74, 1350, 54, "상세 화면에서 확인 버튼을 누르면 콘텐츠가 여기에 저장됩니다.", 27, quiet);
    bool active = row == r + 1;
    int  base   = active ? std::clamp(col - 3, 0, std::max(0, int(items[r].size()) - 4)) : 0;
    for(int i = base; i < std::min(base + 5, int(items[r].size())); i++)
    {
      int    a = items[r][i];
      float  x = 161 + (i - base) * 397, cy = y + 73;
      string key = "card" + id + "." + to_string(i);
      if(active && col == i && side < 0)
      {
        box("cardfocus", x - 8, cy - 8, 390, 226, white, 21);
        box("cardgap", x - 4, cy - 4, 382, 218, ink, 18);
      }
      resource(key, a, x, cy, 374, 210, 14);
      if(tab == 0 && !favorites && r == 0)
      {
        box(key + "track", x + 14, cy + 193, 346, 6, 0x838590, 3);
        box(key + "played", x + 14, cy + 193, 346 * (.18f + float((i * 33 + 13) % 68) / 100.f), 6, 0x52baff, 3);
      }
      if(tab == 1)
      {
        box(key + "red", x + 14, cy + 14, 73, 32, 0xd6274c, 7);
        text(key + "live", x + 14, cy + 14, 73, 32, "LIVE", 18, white, true, true);
      }
      string name = tab == 2 ? "스튜디오  " + to_string(a) : title(lib.get(a).still);
      text(key + "name", x + 1, cy + 217, 373, 43, name, 24, 0xe7ecf4, true);
    }
  }
  if(side >= 0)
  {
    box("drawerShade", 0, 0, 1920, 1080, 0x050912, 0, .44);
    box("drawer", 0, 0, 357, 1080, 0x111825, 0, .99);
    text("profile", 110, 43, 198, 55, "내 프로필", 26, white, true);
  }
  image("avatar", "ui/user.png", 39, 47, 49, 49);
  const char* symbols[]  = {"home", "live", "apps", "save", "graph"};
  const char* captions[] = {"홈", "라이브", "앱", "보관함", "메모리 비교"};
  for(int i = 0; i < 5; i++)
  {
    float y      = i == 4 ? 993 : 352 + i * 95;
    bool  chosen = side == i || (side < 0 && i == (favorites ? 3 : tab));
    if(chosen) box("navfocus", 29, y - 34, side < 0 ? 68 : 294, 68, side < 0 ? 0x34455b : 0x245dad, 34);
    image("nav" + to_string(i), "ui/" + string(symbols[i]) + ".png", 45, y - 18, 36, 36);
    if(side >= 0) text("menu" + to_string(i), 115, y - 27, 207, 54, captions[i], 26, chosen ? white : quiet, true);
  }
  if(dialog >= 0)
  {
    auto& a = lib.get(dialog);
    box("scrim", 0, 0, 1920, 1080, 0x020611, 0, .87);
    box("dialog", 479, 122, 962, 836, 0x182130, 28);
    resource("detail", dialog, 502, 145, 916, 515, 18);
    text("detailTitle", 535, 681, 840, 70, tab == 2 && a.role != "photo" ? "스튜디오 " + to_string(dialog) : title(a.still), 47, white, true);
    text("detailMeta", 538, 755, 870, 50, a.format + "    " + to_string(a.w) + " × " + to_string(a.h) + " px     " + a.path, 24, quiet);
    box("saveBtn", 537, 837, 268, 68, white, 34);
    text("saveText", 537, 837, 268, 68, saved.count(dialog) ? "보관함에서 삭제" : "보관함에 추가", 25, ink, true, true);
    text("closeTip", 1185, 844, 196, 50, "Esc    닫기", 24, quiet, false, true);
  }
  if(hud)
  {
    box("stats", 1305, 36, 572, 451, 0x101925, 23, .98);
    text("statsHeader", 1342, 56, 500, 55, "이미지 메모리", 32, white, true);
    text("bytes", 1342, 121, 490, 48, "텍스처 픽셀     " + dec(stats.pixelMiB) + " MiB", 29, blue, true);
    text("rss", 1342, 172, 500, 42, "프로세스 RSS     " + dec(stats.rssMiB) + " MiB", 24, white);
    text("ready", 1342, 217, 510, 42, "준비 " + to_string(stats.ready) + " / " + to_string(stats.total) + "       고유 텍스처 " + to_string(stats.textures), 23, quiet);
    box("rule", 1342, 272, 491, 1, 0x43506a);
    text("options1", 1342, 281, 510, 43, string("G    ") + (gradients ? "Gradient::Linear" : "원본 그라디언트") + "     C    " + (all ? "전체 적재" : "화면 범위"), 22);
    text("options2", 1342, 329, 520, 43, string("D    ") + (fit ? "표시 크기" : "원본 크기") + "     B    자동 탐색     M    닫기", 22);
    text("scope", 1342, 393, 510, 51, "이미지와 그라디언트만 집계     GPU 실측 제외", 20, quiet);
  }
  return elements;
}
void writeScene(const Library& lib, const Scene& nodes, const string& filename)
{
  std::ofstream file(filename);
  if(!file) throw std::runtime_error("Cannot write " + filename);
  for(const auto& n : nodes)
  {
    file << n.key << '\t' << int(n.kind) << '\t' << n.x << '\t' << n.y << '\t' << n.w << '\t' << n.h << '\t' << n.content << '\t' << n.color << '\t' << n.alpha << '\t' << n.font << '\t' << n.bold << '\t' << n.center << '\t' << n.radius << '\t' << n.id;
    if(n.kind == Kind::Gradient)
    {
      const auto& a = lib.get(n.id);
      file << '\t' << a.axis << '\t' << a.start << '\t' << a.end;
    }
    file << '\n';
  }
}
} // namespace TvHome
