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
  // All layers emitted in a tile's scope move around one common centre.
  // A scope can end on a loop's continue (for instance a pinned input).
  struct Tile
  {
    Scene& scene;
    size_t first;
    float  cx, cy, zoom;
    ~Tile()
    {
      for(size_t i = first; i < scene.size(); ++i)
      {
        auto& e   = scene[i];
        e.flow    = Flow::Shelf;
        e.centerX = cx;
        e.centerY = cy;
        e.zoom    = zoom;
      }
    }
  };
  [[nodiscard]] Tile tile(bool hot, const string& id, float x, float y, float w, float h, float radius, unsigned color = white, float squareness = 0)
  {
    const auto first = elements.size();
    if(hot)
    {
      box(id + "Glow", x - 13, y - 13, w + 26, h + 26, color == white ? 0xa6d6ff : color, radius + 13, .22f, squareness);
      box(id + "Ring", x - 8, y - 8, w + 16, h + 16, color, radius + 8, 1, squareness);
      box(id + "Inset", x - 4, y - 4, w + 8, h + 8, ink, radius + 4, 1, squareness);
      for(size_t i = first; i < elements.size(); ++i) elements[i].focusFrame = true;
    }
    // Limit the enlargement to 8 logical pixels per side in narrow gutters.
    return {elements, first, x + w * .5f, y + h * .5f, hot && m.motion ? 1.f + std::min(.085f, 16.f / w) : 1.f};
  }
  void markShelf(size_t first, bool warm = false)
  {
    for(size_t i = first; i < elements.size(); ++i)
      elements[i].flow = warm ? Flow::Prefetch : Flow::Shelf;
  }
  enum class Sizing
  {
    Default,
    Original,
    Fit
  };
  void resource(string key, int id, float x, float y, float w, float h, float radius = 0, Sizing sizing = Sizing::Default)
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
    const bool small = (sizing == Sizing::Fit || (sizing == Sizing::Default && m.fit)) && a.role != "gradient";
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
  void appEditor();
  void promptBar(float y);
  void artDetail();
  void artLibrary();
  void artPhoto(int id);
  void multiView();
  void cards(int index, float y, bool warm = false);
  void panel();
  void detail();
  void diagnostics(const Stats& stats);
  void guide();
  void hub();
  void heroPanel();
  void gamingHub();
  void gameSetup();
  void markGamePart(size_t first, GamePart part)
  {
    for(size_t i = first; i < elements.size(); ++i)
      elements[i].gamePart = part;
  }
  void art();
  void appStore();
  void storeRow(int index, float y, bool warm = false);
  void actionBar(float y);
  void gameFooter();
  void mediaFooter();
  void gameBar();
  void programmeGuide();
  void channelList();
  void appOptions();
  void searchPanel();
  void settingsPanel();
  void bluetoothPanel();
  void confirm(const string& title, const string& description, const string& action, bool cancel, bool dismissOnly = false);
  void allSettings();
  void settingOptions(float x, float y);
  void inputPanel();
  void usbPanel();
  void profilePanel();
  void avatar(const string& key, int style, float x, float y, float size);
  void keyboard(const Search& s, float left, float top, const string& submit);
  void viewer();
  void servicePanel();
  void appDetail();
  void drawPanel();
};
} // namespace TvHome
