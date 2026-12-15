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
  if(a.kind == Kind::Gradient && (a.fade.horizontal != b.fade.horizontal || a.fade.start != b.fade.start || a.fade.end != b.fade.end || a.fade.from != b.fade.from || a.fade.to != b.fade.to)) return false;
  return a.kind == b.kind && (a.kind == Kind::Label || a.content == b.content) && a.color == b.color && a.alpha == b.alpha && a.font == b.font && a.bold == b.bold && a.center == b.center && a.radius == b.radius && a.squareness == b.squareness && a.desiredW == b.desiredW && a.desiredH == b.desiredH;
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
    hold = Timer::New(600);
    hold.TickSignal().Connect(this, &HomeController::HoldInput);
    if(app)
    {
      if(const char* config = std::getenv("TV_HOME_MODES"))
      {
        for(char mode : std::string(config))
          if(mode == 'g' || mode == 'c' || mode == 'd' || mode == 'm' || mode == 'p') model.key(std::string(1, mode));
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
        if(e.color != 0xffffff) image.SetImageColor(ColorFor(e.color));
        if(e.id >= 0)
        {
          const auto& role = model.lib.get(e.id).role;
          if(role == "photo")
            image.SetFittingMode(Ui::Image::FittingMode::OVER_FIT_KEEP_ASPECT_RATIO);
          else if(role != "gradient" && role != "soft")
            image.SetFittingMode(Ui::Image::FittingMode::FIT_KEEP_ASPECT_RATIO);
        }
        image.SetResourceUrl(model.lib.imagePath(e.content).c_str());
        // Prepare the visual before layout. Creating it during OnMeasure can
        // invalidate an already running layout pass when the resource is cached.
        (void)image.GetNaturalSize();
        view = image;
        break;
      }
      case Kind::Gradient:
      {
        const auto&      a          = e.fade;
        bool             horizontal = a.horizontal;
        Gradient::Linear gradient(horizontal ? Vector2(-.5f, 0) : Vector2(0, -.5f), horizontal ? Vector2(.5f, 0) : Vector2(0, .5f));
        gradient.SetUnits(Gradient::Units::OBJECT_BOUNDING_BOX);
        gradient.SetSpreadMethod(Gradient::SpreadMethod::PAD);
        gradient.SetStopNodes({Gradient::StopNode(a.start, ColorFor(e.color, a.from)), Gradient::StopNode(a.end, ColorFor(e.color, a.to))});
        view = View::New();
        view.SetBackgroundGradient(gradient);
        break;
      }
    }
    view.SetParentOrigin(ParentOrigin::TOP_LEFT);
    view.SetPivot(Pivot::TOP_LEFT);
    if(e.radius > 0) view.SetCornerRadius(e.radius * scale);
    if(e.squareness > 0) view.SetCornerSquareness(e.squareness);
    return view;
  }
  void ReleaseBanner()
  {
    if(outgoing)
    {
      outgoing.Unparent();
      outgoing.Reset();
    }
  }
  void FinishFade(Animation animation)
  {
    if(animation != crossfade) return;
    crossfade.Reset();
    ReleaseBanner();
  }
  void BannerReady(View view)
  {
    auto active = nodes.find("banner");
    if(!outgoing || crossfade || active == nodes.end() || active->second.view != view) return;
    if(ImageView::DownCast(view).GetLoadingStatus() != Ui::Visual::ResourceStatus::READY)
    {
      view.SetProperty(Actor::Property::OPACITY, 1.f);
      ReleaseBanner();
      return;
    }
    crossfade = Animation::New(.22f);
    crossfade.AnimateTo(Property(view, Actor::Property::OPACITY), 1.f, AlphaFunction::EASE_OUT);
    crossfade.FinishedSignal().Connect(this, &HomeController::FinishFade);
    crossfade.Play();
  }
  void Render()
  {
    auto size = window.GetPositionSize();
    if(size.width < 1 || size.height < 1) return;
    const float nextScale = std::min(size.width / 1920.f, size.height / 1080.f);
    const bool  resized   = nextScale != scale;
    if(resized && outgoing)
    {
      if(crossfade) crossfade.Clear();
      crossfade.Reset();
      nodes.at("banner").view.SetProperty(Actor::Property::OPACITY, 1.f);
      ReleaseBanner();
    }
    scale                          = nextScale;
    auto                        ox = (size.width - 1920 * scale) / 2, oy = (size.height - 1080 * scale) / 2;
    std::map<std::string, Node> next;
    auto                        scene = model.scene(last, scale);
    std::vector<std::string>    order;
    bool                        changed       = false;
    bool                        waitForBanner = false;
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
        if(e.key == "banner" && it != nodes.end())
        {
          // Keep at most one ready photo while the latest request is loading.
          // A size experiment must release the original immediately.
          if(crossfade) crossfade.Clear();
          crossfade.Reset();
          if(resized || it->second.spec.id == e.id)
            ReleaseBanner();
          else if(ImageView::DownCast(it->second.view).GetLoadingStatus() == Ui::Visual::ResourceStatus::READY)
          {
            ReleaseBanner();
            outgoing = it->second.view;
            outgoing.SetProperty(Actor::Property::OPACITY, 1.f);
            nodes.erase(it);
          }
          if(outgoing)
          {
            waitForBanner = true;
            v.SetProperty(Actor::Property::OPACITY, 0.f);
          }
        }
        if(!resized && (e.key == "tabFocus" || (e.key.size() >= 4 && e.key.compare(e.key.size() - 4, 4, "Ring") == 0)))
        {
          v.SetProperty(Actor::Property::OPACITY, .45f);
          auto highlight = Animation::New(.13f);
          highlight.AnimateTo(Property(v, Actor::Property::OPACITY), 1.f, AlphaFunction::EASE_OUT);
          highlight.Play();
        }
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
    if(!next.count("banner") && outgoing)
    {
      if(crossfade) crossfade.Clear();
      crossfade.Reset();
      ReleaseBanner();
    }
    for(auto& [name, n] : nodes) n.view.Unparent();
    nodes.swap(next);
    previousX = ox;
    previousY = oy;
    // Keep matching ImageView handles alive across focus changes instead of reloading the page.
    if(changed || order != drawOrder)
    {
      for(auto& key : order)
      {
        if(key == "banner" && outgoing) outgoing.RaiseToTop();
        nodes.at(key).view.RaiseToTop();
      }
      drawOrder = std::move(order);
    }
    if(waitForBanner)
    {
      auto banner = ImageView::DownCast(nodes.at("banner").view);
      if(banner.GetLoadingStatus() == Ui::Visual::ResourceStatus::PREPARING)
        banner.ResourceReadySignal().Connect(this, &HomeController::BannerReady);
      else
        BannerReady(banner);
    }
  }
  void Resize(Window, Window::WindowSize)
  {
    Render();
  }
  bool HoldInput()
  {
    if(holding && model.inputTiles()) Dispatch("Menu");
    holding = false;
    return false;
  }
  void Key(Window, KeyEvent ev)
  {
    std::string key = ev.GetKeyName().CStr();
    // Only source tiles have a long-press action. Defer their short press to key-up.
    const bool select = key == "Return" || key == "KP_Enter" || key == "space";
    if(select && ev.GetState() == KeyEvent::UP)
    {
      if(holding && model.inputTiles()) Dispatch(key);
      hold.Stop();
      holding = selectDown = false;
      return;
    }
    if(ev.GetState() != KeyEvent::DOWN) return;
    if(select && selectDown) return;
    if(select && model.inputTiles())
    {
      holding = selectDown = true;
      hold.Start();
      return;
    }
    if(holding)
    {
      holding = false;
      hold.Stop();
    }
    if(IsKey(ev, DALI_KEY_ESCAPE) || IsKey(ev, DALI_KEY_BACK)) key = "Escape";
    if(key.size() == 1 && key[0] >= 'A' && key[0] <= 'Z') key[0] += 'a' - 'A';
    if(model.enteringText())
    {
      Dispatch(key);
      return;
    }
    if(!model.help && key == "q")
    {
      if(app) app.Quit();
      return;
    }
    if(!model.help && key == "b")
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
  bool IsTransitioning() const
  {
    return bool(outgoing);
  }
  Stats Probe()
  {
    Stats out;
    out.rssMiB = rssMiB();
    std::unordered_set<const void*> unique;
    auto                            count = [&](View view, Kind kind)
    {
      if(kind != Kind::Image && kind != Kind::Gradient) return;
      ++out.total;
      bool bound = false;
      for(uint32_t j = 0; j < view.GetRendererCount(); ++j)
      {
        auto renderer = view.GetRendererAt(j);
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
      if(bound && (kind == Kind::Gradient || ImageView::DownCast(view).GetLoadingStatus() == Ui::Visual::ResourceStatus::READY)) ++out.ready;
    };
    for(auto& [key, n] : nodes) count(n.view, n.spec.kind);
    if(outgoing) count(outgoing, Kind::Image);
    out.pending = out.total - out.ready;
    return out;
  }

private:
  bool Tick()
  {
    // Keep the tour cursor and skip samples while the guide is on screen.
    if(model.help) return true;
    if(!model.slideshow)
      slideTicks = 0;
    else if(++slideTicks >= 17)
    {
      slideTicks = 0;
      if(model.advanceSlide()) Render();
    }
    last = Probe();
    if(csv.is_open()) csv << std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count() << ',' << cursor << ',' << model.state() << ',' << (model.gradients ? "linear" : "raster") << ',' << (model.all ? "all" : model.preload ? "preload"
                                                                                                                                                                                                                                                         : "visible")
                          << ',' << (model.fit ? "fit" : "original") << ',' << last.ready << ',' << last.total << ',' << last.textures << ',' << last.pixelMiB << ',' << last.rssMiB << std::endl;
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
  Timer                       hold;
  int                         slideTicks = 0;
  bool                        holding = false, selectDown = false;
  View                        outgoing;
  Animation                   crossfade;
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
