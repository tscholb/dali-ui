// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>
#include "home-hub.h"

namespace TvHome
{
using std::to_string;
constexpr unsigned ink = 0x0b0f17, white = 0xffffff, quiet = 0xb0bdcf, blue = 0x6bbdff;
inline string      dec(double v)
{
  std::ostringstream s;
  s << std::fixed << std::setprecision(2) << v;
  return s.str();
}

inline constexpr unsigned appColors[] = {
  0x0878fa, 0xf7f8fb, 0x121117, 0x2730ac, 0xd6174b, 0x181e43, 0xa746f5,
  0xf7b325, 0x11443b, 0xe44921, 0x125b9e, 0x007b72, 0x391572};
static_assert(std::size(apps) == Model::AppCount && std::size(appColors) == Model::AppCount);

struct Screen
{
  const Model&                        m;
  const Library&                      lib;
  float                               scale;
  const std::vector<std::vector<int>> rows;
  Scene                               elements;

  Screen(const Model& model, float s)
  : m(model),
    lib(model.lib),
    scale(s),
    rows(model.rails())
  {
    elements.reserve(120 + (m.all ? lib.slots.size() : 0));
  }

  void box(string key, float x, float y, float w, float h, unsigned c, float radius = 0, float opacity = 1, float squareness = 0)
  {
    elements.push_back({std::move(key), Kind::Box, x, y, w, h, "", c, opacity, 0, false, false, radius});
    elements.back().squareness = squareness;
  }
  void text(string key, float x, float y, float w, float h, string value, int font, unsigned color = white, bool bold = false, bool center = false)
  {
    elements.push_back({std::move(key), Kind::Label, x, y, w, h, std::move(value), color, 1, font, bold, center});
  }
  void image(string key, string path, float x, float y, float w, float h, float radius = 0, unsigned color = white)
  {
    elements.push_back({std::move(key), Kind::Image, x, y, w, h, std::move(path), color, 1, 0, false, false, radius});
  }
  void glyph(const string& name, float x, float y, float size, unsigned color = white)
  {
    image("glyph-" + name, "ui/nav-" + name + ".png", x, y, size, size, 0, color);
  }
  void fade(string key, float x, float y, float w, float h, Fade stops, float radius = 0)
  {
    Element e{std::move(key), Kind::Gradient, x, y, w, h, "", ink, 1, 0, false, false, radius};
    e.fade = stops;
    elements.push_back(std::move(e));
  }
  void focus(const string& id, float x, float y, float w, float h, float radius, unsigned color = white, float squareness = 0)
  {
    box(id + "Ring", x - 10, y - 10, w + 20, h + 20, color, radius + 10, 1, squareness);
    box(id + "Inset", x - 5, y - 5, w + 10, h + 10, ink, radius + 5, 1, squareness);
  }
  void resource(string key, int id, float x, float y, float w, float h, float radius = 0, bool reserve = false)
  {
    const auto& a = lib.get(id);
    image(std::move(key), a.path, x, y, w, h, radius);
    auto& e = elements.back();
    e.id    = id;
    if(m.gradients && a.role == "gradient")
    {
      e.kind                = Kind::Gradient;
      e.color               = ink;
      const bool horizontal = a.axis == "x";
      e.fade                = {horizontal, a.start, a.end, horizontal ? 1.f : 0.f, horizontal ? 0.f : 1.f};
    }
    const bool small = m.fit && !reserve && a.role != "gradient";
    e.desiredW       = small ? std::clamp(int(std::ceil(w * scale)), 1, a.w) : a.w;
    e.desiredH       = small ? std::clamp(int(std::ceil(h * scale)), 1, a.h) : a.h;
  }

  void icon(const string& key, const string& name, float x, float y, float size, unsigned color = white)
  {
    image(key, "ui/nav-" + name + ".png", x, y, size, size, 0, color);
  }
  void pill(const string& key, const string& label, float x, float y, float width, float height, bool active, unsigned fill = 0x253143, unsigned color = white, int font = 24)
  {
    box(key, x, y, width, height, active ? white : fill, height / 2);
    text(key + "Label", x + 4, y, width - 8, height, label, font, active ? ink : color, active, true);
  }
  void navigation();
  void banner(bool compact);
  void shortcuts(float y);
  void promptBar(float y);
  void artDetail();
  void cards(int index, float y, bool warm = false);
  void panel();
  void detail();
  void diagnostics(const Stats& stats);
  void guide();
  void hub();
  void heroPanel();
  void art();
  void appStore();
  void storeRow(int index, float y, bool warm = false);
  void actionBar(float y);
  void gameFooter();
  void programmeGuide();
  void searchPanel();
  void settingsPanel();
  void allSettings();
  void settingOptions(float x, float y);
  void inputPanel();
  void viewer();
  void servicePanel();
  void appDetail();
  void drawPanel();
};
} // namespace TvHome
