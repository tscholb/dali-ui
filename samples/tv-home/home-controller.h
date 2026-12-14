// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <dali-ui-foundation/dali-ui-foundation.h>
#include <dali/devel-api/adaptor-framework/application.h>
#include <dali/public-api/adaptor-framework/timer.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unordered_set>
#include "home-model.h"

namespace TvHome
{
using namespace Dali;
using namespace Dali::Ui;
using Dali::Ui::View;

using Clock = std::chrono::steady_clock;
inline UiColor ColorFor(unsigned c, float alpha = 1.f)
{
  return UiColor(float((c >> 16) & 255) / 255, float((c >> 8) & 255) / 255, float(c & 255) / 255, alpha);
}
struct Node
{
  Element spec;
  View    view;
};
inline bool SameVisual(const Element& a, const Element& b)
{
  return a.kind == b.kind && (a.kind == Kind::Label || a.content == b.content) && a.color == b.color && a.alpha == b.alpha && a.font == b.font && a.bold == b.bold && a.center == b.center && a.radius == b.radius && a.desiredW == b.desiredW && a.desiredH == b.desiredH;
}
class HomeController : public ConnectionTracker
{
public:
  explicit HomeController(const Library& library)
  : model(library)
  {
  }
  void Init(Application application)
  {
    app = application;
    Mount(application.GetWindow());
  }
  void Dispatch(const std::string& key)
  {
    if(!model.key(key))
    {
      if(app) app.Quit();
      return;
    }
    Render();
  }
  void Mount(Window target)
  {
    window = target;
    window.SetBackgroundColor(Vector4(0, 0, 0, 1));
    window.KeyEventSignal().Connect(this, &HomeController::Key);
    window.ResizedSignal().Connect(this, &HomeController::Resize);
    if(app)
    {
      if(const char* config = std::getenv("TV_HOME_MODES"))
      {
        for(char mode : std::string(config))
          if(mode == 'g' || mode == 'c' || mode == 'd' || mode == 'm') model.key(std::string(1, mode));
      }
      if(const char* log = std::getenv("TV_HOME_CSV"))
      {
        csv.open(log);
        if(!csv)
          std::cerr << "Cannot write " << log << '\n';
        else
          csv << "ms,step,state,mode,residency,size,ready,views,texture_handles,pixel_mib,rss_mib\n";
      }
      const char* tourFlag = std::getenv("TV_HOME_TOUR");
      autoRun              = tourFlag && std::string(tourFlag) == "1";
    }
    running = autoRun;
    start   = Clock::now();
    Render();
    timer = Timer::New(300);
    timer.TickSignal().Connect(this, &HomeController::Tick);
    timer.Start();
  }

private:
  View Create(const Element& e)
  {
    View view;
    switch(e.kind)
    {
      case Kind::Label:
      {
        auto label = Label::New(e.content.c_str());
        label.SetTextColor(ColorFor(e.color));
        label.SetFontSize(e.font * scale);
        if(e.bold) label.SetFontWeight(Text::FontWeight::BOLD);
        label.SetVerticalTextAlignment(Text::Alignment::CENTER);
        if(e.center) label.SetHorizontalTextAlignment(Text::Alignment::CENTER);
        view = label;
        break;
      }
      case Kind::Box:
        view = View::New();
        view.SetBackgroundColor(ColorFor(e.color, e.alpha));
        break;
      case Kind::Image:
      {
        auto image = ImageView::New();
        image.SetImageLoadWithViewSizeEnabled(false);
        if(e.id >= 0)
        {
          image.SetDesiredWidth(e.desiredW);
          image.SetDesiredHeight(e.desiredH);
        }
        image.SetResourceUrl((model.lib.root + e.content).c_str());
        // Prepare the visual before layout. Creating it during OnMeasure can
        // invalidate an already running layout pass when the resource is cached.
        (void)image.GetNaturalSize();
        view = image;
        break;
      }
      case Kind::Gradient:
      {
        auto&            a          = model.lib.get(e.id);
        bool             horizontal = a.axis == "x";
        Gradient::Linear gradient(horizontal ? Vector2(-.5f, 0) : Vector2(0, -.5f), horizontal ? Vector2(.5f, 0) : Vector2(0, .5f));
        gradient.SetUnits(Gradient::Units::OBJECT_BOUNDING_BOX);
        gradient.SetSpreadMethod(Gradient::SpreadMethod::PAD);
        gradient.SetStopNodes({Gradient::StopNode(a.start, ColorFor(0x0b0f17, horizontal ? 1 : 0)), Gradient::StopNode(a.end, ColorFor(0x0b0f17, horizontal ? 0 : 1))});
        view = View::New();
        view.SetBackgroundGradient(gradient);
        break;
      }
    }
    view.SetParentOrigin(ParentOrigin::TOP_LEFT);
    view.SetPivot(Pivot::TOP_LEFT);
    if(e.radius > 0) view.SetCornerRadius(e.radius * scale);
    return view;
  }
  void Render()
  {
    auto size = window.GetPositionSize();
    if(size.width < 1 || size.height < 1) return;
    const float nextScale          = std::min(size.width / 1920.f, size.height / 1080.f);
    const bool  resized            = nextScale != scale;
    scale                          = nextScale;
    auto                        ox = (size.width - 1920 * scale) / 2, oy = (size.height - 1080 * scale) / 2;
    std::map<std::string, Node> next;
    auto                        scene = model.scene(last, scale);
    std::vector<std::string>    order;
    bool                        changed = false;
    for(auto& e : scene)
    {
      auto it = nodes.find(e.key);
      View v;
      bool attach = false;
      if(it != nodes.end() && SameVisual(it->second.spec, e) && !(resized && e.kind == Kind::Label))
      {
        v = it->second.view;
        if(e.kind == Kind::Label && it->second.spec.content != e.content) Label::DownCast(v).SetText(e.content.c_str());
        if(!resized && it->second.spec.w == e.w && it->second.spec.h == e.h && it->second.spec.x == e.x && it->second.spec.y == e.y && ox == previousX && oy == previousY)
        {
          nodes.erase(it);
          order.push_back(e.key);
          next.emplace(e.key, Node{e, v});
          continue;
        }
        nodes.erase(it);
      }
      else
      {
        v      = Create(e);
        attach = changed = true;
      }
      v.SetRequestedWidth(e.w * scale);
      v.SetRequestedHeight(e.h * scale);
      v.SetRequestedX(ox + e.x * scale);
      v.SetRequestedY(oy + e.y * scale);
      if(resized && e.radius > 0) v.SetCornerRadius(e.radius * scale);
      if(attach) window.Add(v);
      order.push_back(e.key);
      next.emplace(e.key, Node{e, v});
    }
    for(auto& [name, n] : nodes) n.view.Unparent();
    nodes.swap(next);
    previousX = ox;
    previousY = oy;
    // Keep matching ImageView handles alive across focus changes instead of reloading the page.
    if(changed || order != drawOrder)
    {
      for(auto& key : order) nodes.at(key).view.RaiseToTop();
      drawOrder = std::move(order);
    }
  }
  void Resize(Window, Window::WindowSize)
  {
    Render();
  }
  void Key(Window, KeyEvent ev)
  {
    if(ev.GetState() != KeyEvent::DOWN) return;
    std::string key = ev.GetKeyName().CStr();
    if(IsKey(ev, DALI_KEY_ESCAPE) || IsKey(ev, DALI_KEY_BACK)) key = "Escape";
    if(key.size() == 1 && key[0] >= 'A' && key[0] <= 'Z') key[0] += 'a' - 'A';
    if(key == "q")
    {
      app.Quit();
      return;
    }
    if(key == "b")
    {
      running   = !running;
      cursor    = 0;
      delay     = 0;
      model.hud = true;
      autoRun   = false;
    }
    else
    {
      Dispatch(key);
      return;
    }
    Render();
  }

public:
  Stats Probe()
  {
    Stats out;
    out.rssMiB = rssMiB();
    std::unordered_set<const void*> unique;
    for(auto& [key, n] : nodes)
    {
      if(n.spec.kind != Kind::Image && n.spec.kind != Kind::Gradient) continue;
      ++out.total;
      bool bound = false;
      for(uint32_t j = 0; j < n.view.GetRendererCount(); ++j)
      {
        auto renderer = n.view.GetRendererAt(j);
        if(!renderer) continue;
        auto textures = renderer.GetTextures();
        if(!textures) continue;
        for(uint32_t i = 0; i < textures.GetTextureCount(); ++i)
        {
          auto t = textures.GetTexture(i);
          if(!t) continue;
          bound = true;
          if(unique.insert(t.GetObjectPtr()).second)
          {
            out.pixelMiB += double(t.GetWidth()) * t.GetHeight() * Pixel::GetBytesPerPixel(t.GetPixelFormat()) / 1048576.;
            ++out.textures;
          }
        }
      }
      if(bound && (n.spec.kind == Kind::Gradient || ImageView::DownCast(n.view).GetLoadingStatus() == Ui::Visual::ResourceStatus::READY)) ++out.ready;
    }
    out.pending = out.total - out.ready;
    return out;
  }

private:
  bool Tick()
  {
    last = Probe();
    if(csv.is_open()) csv << std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count() << ',' << cursor << ',' << model.state() << ',' << (model.gradients ? "linear" : "raster") << ',' << (model.all ? "all" : "visible") << ',' << (model.fit ? "fit" : "original") << ',' << last.ready << ',' << last.total << ',' << last.textures << ',' << last.pixelMiB << ',' << last.rssMiB << std::endl;
    if(running && ++delay >= 4)
    {
      delay = 0;
      if(cursor < tour().size())
      {
        model.key(tour()[cursor++]);
        Render();
      }
      else
      {
        running = false;
        if(autoRun)
        {
          app.Quit();
          return false;
        }
      }
    }
    if(model.hud) Render();
    return true;
  }
  Application                 app;
  Model                       model;
  Window                      window;
  Timer                       timer;
  std::ofstream               csv;
  Clock::time_point           start;
  Stats                       last;
  std::map<std::string, Node> nodes;
  std::vector<std::string>    drawOrder;
  float                       scale = 0, previousX = 0, previousY = 0;
  bool                        autoRun = false, running = false;
  size_t                      cursor = 0;
  int                         delay  = 0;
};
} //namespace TvHome
