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
namespace TvHome
{
namespace
{
void require(bool ok, const string& msg)
{
  if(!ok) throw std::runtime_error(msg);
}
} //namespace
void exercise(const Library& lib)
{
  Model m(lib);
  auto  check = [&]
  {
    std::set<string> seen;
    for(const auto& n : m.scene())
    {
      require(seen.insert(n.key).second, "duplicate node " + n.key);
      if(n.kind == Kind::Image) require(bool(std::ifstream(lib.imagePath(n.content))), "missing " + n.content);
      require(n.w > 0 && n.h > 0, "invalid geometry");
      if(n.key.find("Ring") != string::npos)
        require(n.x >= 0 && n.y >= 0 && n.x + n.w <= 1920 && n.y + n.h <= 1080, "focus clipped " + n.key);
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
  navigate({"Down"});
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
    else
      require(m.row == static_cast<int>(rows.size()), "bottom edge");
  }
  navigate({"Home", "Up", "Left", "Return"});
  require(m.dialog == lib.covers.back(), "banner wrap");
  navigate({"Home"});
  const auto savedId = m.current();
  navigate({"Return", "Return", "Escape"});
  require(m.saved.count(savedId), "save");
  navigate({"Up", "Up"});
  for(int i = 0; i < SectionCount; ++i) m.key("Right");
  navigate({"Return", "Return"});
  require(m.panel == Panel::Saved && m.dialog == savedId, "saved item");
  navigate({"Return"});
  require(m.saved.empty() && m.dialog < 0, "unsave");
  navigate({"Home", "Up", "Up", "Left", "Left", "Left", "Return"});
  require(m.panel == Panel::Search && m.options().size() > lib.titles.size(), "search");
  navigate({"Return", "Down", "Down", "Return"});
  require(m.search.query() == "가" && m.search.matches("가을의 온도"), "Hangul keyboard");
  navigate({"BackSpace", "BackSpace", "b", "p", "q"});
  require(m.search.query() == "bpq" && !m.preload, "search shortcut conflict");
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
    require(m.recent == m.gallery[1], "related art");
    navigate({"Escape", "Return"});
  }
  navigate({"Return", "Return"});
  require(m.panel == Panel::Gallery && m.favourites.count(m.recent), "art viewer");
  navigate({"F2"});
  if(m.gallery.size() > 1) require(m.advanceSlide() && m.option == 1, "slideshow");
  navigate({"Home", "Up", "Up", "Right", "Right", "Return", "Down", "Return", "Down", "Right", "Return"});
  require(m.panel == Panel::Guide && m.reservations.count(5), "guide reservation");
  navigate({"Return", "Left", "Return"});
  require(m.reservations.empty() && m.playing && m.dialog == m.programme(1, 0), "guide preview");
  require(m.lastMedia == m.dialog && m.lastInput < 0, "live programme replaces input");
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
  navigate({"Home", "Up", "Up", "Left", "Left", "Left", "Left", "Return", "Down", "Return", "Return", "Right", "Return"});
  require(!m.editing && m.appOrder[0] == 1 && m.appOrder[1] == 0, "move app");
  navigate({"Return"});
  require(m.app == 0, "launch reordered app");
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
  navigate({"Escape", "Up", "Up", "Return", "Return", "F2", "Return"});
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
    navigate({"Home", "Left", "Return", "g", "d", "c", "m", "p"});
    require(m.key(close) && !m.help, "close guide");
    require(m.state() == detail && m.saved.empty() && m.gradients && m.fit && m.hud && m.preload && !m.all, "guide changed the underlying screen");
  }
  std::cout << "PASS: six tabs, keyboard, device actions, settings, gallery, guide, games, services, app management, workload and F1\n";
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
