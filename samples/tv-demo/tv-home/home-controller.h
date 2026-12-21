// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <dali-ui-foundation/dali-ui-foundation.h>
#include <dali-ui-foundation/public-api/image-loader/image-url-utils.h>
#include <dali-ui-foundation/public-api/layouts/layout-controller.h>
#include <dali-ui-foundation/public-api/render-effects/background-blur-effect.h>
#include <dali/devel-api/adaptor-framework/application.h>
#include <dali/integration-api/adaptor-framework/adaptor.h>
#include <dali/integration-api/debug.h>
#include <dali/public-api/adaptor-framework/timer.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include "../gpu-memory.h"
#include "../texture-memory.h"
#include "home-measurement.h"
#include "home-model.h"
#include "home-motion.h"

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
inline bool SameVisual(const Element& a, const Element& b)
{
  if(a.setupWindow != b.setupWindow) return false;
  if(a.kind == Kind::Gradient && (a.fade.horizontal != b.fade.horizontal || a.fade.start != b.fade.start || a.fade.end != b.fade.end || a.fade.from != b.fade.from || a.fade.to != b.fade.to)) return false;
  return a.kind == b.kind && (a.kind == Kind::Label || a.content == b.content) && a.color == b.color && a.alpha == b.alpha && a.font == b.font && a.bold == b.bold && a.center == b.center && a.radius == b.radius && a.squareness == b.squareness && a.desiredW == b.desiredW && a.desiredH == b.desiredH;
}
class HomeController : public ConnectionTracker
{
public:
  explicit HomeController(const Library& library, bool logMemory = false, bool keepTabs = false, GameConfig game = GameConfig::environment())
  : model(library), memoryLog(logMemory)
  {
    model.keepTabs = keepTabs;
    model.configureGame(game);
  }
  ~HomeController() override
  {
    CancelWindowClose();
  }
  void Init(Application application)
  {
    app = application;
    application.TerminateSignal().Connect(this, &HomeController::Terminate);
    Mount(application.GetWindow(), std::getenv("TV_HOME_MEASURE"));
  }
  Window InputWindow() const { return setupWindow && !ClosingWindow() ? setupWindow : window; }
  bool QuitRequested() const { return quitReason != nullptr; }
  void Dispatch(const std::string& key)
  {
    const bool wasOpen = model.setup.page != GameSetup::Closed;
    if(!model.key(key))
    {
      RequestQuit("home_back");
      return;
    }
    // Teardown must not depend on a successful layout or a drawable parent.
    if(wasOpen && model.setup.page == GameSetup::Closed)
    {
      const auto heldPasses = RemoveSetupViews();
      if(memoryLog)
      {
        const auto size = window.GetPositionSize();
        const bool drawable = size.width > 0 && size.height > 0;
#ifdef TV_DEMO_TIZEN
        DALI_LOG_RELEASE_INFO("[HomeSetup] entry=%s phase=%s drawable=%d held_blur_tasks=%u\n",
                              model.gameEntryName(), model.gamePhase(), int(drawable), heldPasses);
#else
        std::clog << "[HomeSetup] entry=" << model.gameEntryName() << " phase=" << model.gamePhase()
                  << " drawable=" << drawable << " held_blur_tasks=" << heldPasses << '\n';
#endif
      }
      if(setupWindow) ScheduleWindowClose();
      else if(Adaptor::IsAvailable()) Adaptor::Get().RequestProcessEventsAndUpdate();
    }
    Render(key);
  }
  void Mount(Window target, const char* report = nullptr)
  {
    const auto memoryFlag = std::getenv("TV_HOME_MEMORY_LOG");
    memoryLog = memoryLog || report || (memoryFlag && std::string(memoryFlag) == "1");
    const auto tabFlag = std::getenv("TV_HOME_KEEP_TABS");
    if(tabFlag && std::string(tabFlag) == "1") model.keepTabs = true;
    if(memoryLog) tracker.Start();
    window = target;
    window.SetBackgroundColor(Vector4(0, 0, 0, 1));
    window.KeyEventSignal().Connect(this, &HomeController::Key);
    window.ResizedSignal().Connect(this, &HomeController::Resize);
    playHold = Timer::New(1000);
    playHold.TickSignal().Connect(this, &HomeController::HoldPlay);
    channelHold = Timer::New(1000);
    channelHold.TickSignal().Connect(this, &HomeController::HoldChannel);
    hold = Timer::New(600);
    hold.TickSignal().Connect(this, &HomeController::HoldInput);
    if(app && !report)
    {
      if(const char* config = std::getenv("TV_HOME_MODES"))
      {
        for(char mode : std::string(config))
          if(mode == 'v') model.keepTabs = true;
          else if(mode == 'e' || mode == 'g' || mode == 'c' || mode == 'd' || mode == 'm' || mode == 'p' || mode == 't' || mode == 'r') model.key(std::string(1, mode));
      }
      if(const char* log = std::getenv("TV_HOME_CSV"))
      {
        csv.open(log);
        if(!csv)
          std::cerr << "Cannot write " << log << '\n';
        else
          csv << "ms,step,state,mode,residency,size,ready,views,texture_handles,pixel_mib,rss_mib,motion,release,prefetched,retiring,failed,transitioning,peak_pixel_mib,peak_retiring,guide_channel,guide_slot,preview_width,preview_height,covered_images,front_mib,covered_mib,shared_mib,prefetch_mib,retiring_mib,all_mib,vm_hwm_mib"
              << tabColumns << '\n';
      }
      const char* tourFlag = std::getenv("TV_HOME_TOUR");
      autoRun              = tourFlag && std::string(tourFlag) == "1";
    }
    running = autoRun;
    start   = Clock::now();
    sampler = Timer::New(33);
    sampler.TickSignal().Connect(this, &HomeController::SampleTransition);
    if(report)
    {
      const auto releaseFlag = std::getenv("TV_HOME_MEASURE_IMMEDIATE");
      model.immediate = releaseFlag && std::string(releaseFlag) == "1";
      const auto tabRoute = std::getenv("TV_HOME_MEASURE_TABS");
      const auto gameRoute = std::getenv("TV_HOME_MEASURE_GAMING");
      measurement.start(report, !app, tabRoute && std::string(tabRoute) == "1",
                        gameRoute ? gameRoute : "0", model.needsGameSetup());
      Dispatch(measurement.key());
      if(app)
      {
        timer = Timer::New(33);
        timer.TickSignal().Connect(this, &HomeController::MeasureFrame);
        timer.Start();
      }
      return;
    }
    Render();
    timer = Timer::New(300);
    timer.TickSignal().Connect(this, &HomeController::Tick);
    timer.Start();
  }

  // The mock harness advances this after Render. The real window uses a timer.
  bool MeasureFrame()
  {
    if(windowFailed) return false;
    if(ClosingWindow() && !closeIdle) FinishWindowClose();
    const auto size = window.GetPositionSize();
    const char* marker = measurement.marker();
    const char* checkpoint = measurement.checkpoint();
    const auto snapshot = Probe();
    // gameTint also exists underneath the setup overlay.
    const bool matched = !marker || (nodes.count(marker) && (std::string(marker) != "gameTint" || !nodes.count("setupBase")));
    const auto result = measurement.sample(snapshot, IsTransitioning(), size.width, size.height, matched, tracker.Read(), model.immediate);
    if(result != Measurement::Result::Wait) LogMemory(snapshot, checkpoint);
    if(result == Measurement::Result::Next)
    {
      measurement.beginStep(); // exclude the previous driver probe and log writes
      if(*measurement.key()) Dispatch(measurement.key());
    }
    if(result == Measurement::Result::Wait || result == Measurement::Result::Next) return true;
    measurementFinished = result == Measurement::Result::Done;
    if(app) RequestQuit(measurementFinished ? "measurement_done" : "measurement_error");
    return false;
  }
  bool MeasurementOk() const { return !windowFailed && (!measurement.active() || measurementFinished); }

private:
  void TraceWindow(const char* event) const
  {
    if(!memoryLog || model.gameEntry != GameEntry::Window) return;
    const char* reason = quitReason ? quitReason : "none";
#ifdef TV_DEMO_TIZEN
    DALI_LOG_RELEASE_INFO("[HomeWindow] event=%s phase=%s quit=%s\n", event, model.gamePhase(), reason);
#else
    std::clog << "[HomeWindow] event=" << event << " phase=" << model.gamePhase() << " quit=" << reason << std::endl;
#endif
  }

  void RequestQuit(const char* reason)
  {
    quitReason = reason;
    TraceWindow("quit_requested");
    if(app) app.Quit();
  }

  bool OpenSetupWindow()
  {
    setupWindow = Window::New(PositionSize(0, 0, 1920, 1080), "NOVA Gaming Hub");
    if(!setupWindow)
    {
      std::cerr << "tv-home: --game-entry=window requires multiple-window support\n";
      windowFailed = true;
      RequestQuit("window_unavailable");
      return false;
    }
    if(app) setupWindow.SetParent(window);
    setupWindow.SetBackgroundColor(Vector4(0, 0, 0, 1));
    setupWindow.KeyEventSignal().Connect(this, &HomeController::Key);
    TraceWindow("opened");
    return true;
  }

  void CancelWindowClose()
  {
    if(closeIdle && Adaptor::IsAvailable()) Adaptor::Get().RemoveIdle(closeIdle);
    closeIdle = nullptr;
  }

  bool ClosingWindow() const
  {
    return setupWindow && model.setup.page == GameSetup::Closed;
  }

  void FinishWindowClose()
  {
    closeIdle = nullptr;
    if(!setupWindow) return;
    TraceWindow("close_begin");
    // Do not destroy the surface from its own key dispatch. Return focus
    // to the main window before hiding the child, even on a TV backend.
    auto child = std::move(setupWindow);
    child.KeyEventSignal().Disconnect(this, &HomeController::Key);
    window.Raise();
    if(app) window.Activate();
    child.Hide();
    LayoutController::Remove(child);
    retiredWindow = WeakHandle<Window>(child);
    child.Reset();
    TraceWindow("closed");
    if(Adaptor::IsAvailable()) Adaptor::Get().RequestProcessEventsAndUpdate();
  }

  void ScheduleWindowClose()
  {
    if(closeIdle) return;
    TraceWindow("close_queued");
    closeIdle = MakeCallback(this, &HomeController::FinishWindowClose);
    if(!Adaptor::Get().AddIdle(closeIdle, false))
    {
      // Registration failed. Let the next normal/measurement timer close
      // the child instead of falling back to destruction in the key handler.
      closeIdle = nullptr;
    }
  }

  enum class SetupTexture { File, Generated, Blur };
  struct RetiredTexture
  {
    WeakHandle<Dali::Texture> handle;
    SetupTexture kind;
  };

  void WatchSetupTexture(Dali::Texture& texture, SetupTexture kind)
  {
    retiredTextures.insert_or_assign(texture.GetObjectPtr(), RetiredTexture{WeakHandle<Dali::Texture>(texture), kind});
  }

  unsigned DetachSetupView(Node& node)
  {
    unsigned heldPasses = 0;
    if(node.spec.kind == Kind::Blur)
    {
      // Only the backward passes owned by this blur view. A task handle
      // can outlive ClearRenderEffect and still own its framebuffer.
      Dali::Vector<Dali::RenderTask> passes;
      node.view.GetImplementation().GetOffScreenRenderTasks(passes, false);
      std::vector<WeakHandle<Dali::RenderTask>> watched;
      for(auto& pass : passes)
      {
        auto buffer = pass.GetFrameBuffer();
        if(!buffer) continue;
        auto colour = buffer.GetColorTexture();
        if(colour) WatchSetupTexture(colour, SetupTexture::Blur);
        watched.emplace_back(pass);
      }
      passes.Clear();
      node.view.ClearRenderEffect();
      for(const auto& weak : watched)
      {
        auto task = weak.GetHandle();
        if(!task || !task.GetFrameBuffer()) continue;
        ++heldPasses;
        task.SetFrameBuffer({});
      }
    }
    if(node.spec.kind == Kind::Image)
    {
      auto image = ImageView::DownCast(node.view);
      if(node.spec.gamePart == GamePart::SetupArt)
      {
        if(!node.spec.generatedLayer()) image.ResourceReadySignal().Disconnect(this, &HomeController::PhotoReady);
        TvDemo::VisitTextures(image, [&](Dali::Texture& texture)
        {
          WatchSetupTexture(texture, node.spec.generatedLayer() ? SetupTexture::Generated : SetupTexture::File);
        });
      }
      // Let DETACHED release the visual before dropping the URL attachment.
      image.Unparent();
      image.SetResourceUrl(Dali::String{});
    }
    else node.view.Unparent();
    return heldPasses;
  }

  unsigned RemoveSetupViews()
  {
    unsigned heldPasses = 0;
    // Reverse draw order releases the blur before its sources. Include
    // diagnostics attached to the child, never the hub or retained tabs.
    for(auto it = drawOrder.rbegin(); it != drawOrder.rend(); ++it)
    {
      auto found = nodes.find(*it);
      if(found == nodes.end()) continue;
      auto& node = found->second;
      if(!node.spec.setupContent && !node.spec.setupWindow) continue;
      heldPasses += DetachSetupView(node);
      nodes.erase(found);
    }
    return heldPasses;
  }

  void Terminate(Application)
  {
    TraceWindow("terminate");
    CancelWindowClose();
    RemoveSetupViews();
    if(setupWindow)
    {
      setupWindow.KeyEventSignal().Disconnect(this, &HomeController::Key);
      LayoutController::Remove(setupWindow);
      setupWindow.Reset();
    }
  }

  static ImageUrl GeneratedLayer(PixelData& source)
  {
    // One CPU staging buffer per batch. GenerateUrl creates a distinct
    // texture for each view. The view owns its URL until removal.
    if(!source)
    {
      constexpr unsigned width = 1920, height = 1080, bytes = width * height * 4;
      auto pixels = new uint8_t[bytes];
      for(unsigned y = 0; y < height; ++y)
      {
        auto row = pixels + y * width * 4;
        for(unsigned x = 0; x < width; ++x)
        {
          row[4 * x]     = 45 + 95 * x / width;
          row[4 * x + 1] = 28 + 40 * y / height;
          row[4 * x + 2] = 130 + 95 * x / width;
          row[4 * x + 3] = 255;
        }
      }
      source = PixelData::New(pixels, bytes, width, height, Pixel::RGBA8888, PixelData::DELETE_ARRAY);
    }
    return ImageUrlUtils::GenerateUrl(source);
  }

  View Create(const Element& e, float unit, PixelData& layerSource)
  {
    View view;
    switch(e.kind)
    {
      case Kind::Label:
      {
        auto label = Label::New(e.content.c_str());
        label.SetTextColor(ColorFor(e.color));
        label.SetFontSize(e.font * unit);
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
        image.SetSynchronousLoading(false);
        image.SetLoadPolicy(Ui::Image::LoadPolicy::ATTACHED);
        image.SetReleasePolicy(Ui::Image::ReleasePolicy::DETACHED);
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
          if(role == "photo" || role == "game-setup")
          {
            image.SetFittingMode(Ui::Image::FittingMode::OVER_FIT_KEEP_ASPECT_RATIO);
            // A colour visual avoids loading another texture for the placeholder.
            if(e.key.compare(0, 4, "load") != 0)
            {
              image.SetBackgroundColor(ColorFor(0x263445));
              image.ResourceReadySignal().Connect(this, &HomeController::PhotoReady);
            }
          }
          else if(role != "gradient" && role != "soft")
            image.SetFittingMode(Ui::Image::FittingMode::FIT_KEEP_ASPECT_RATIO);
        }
        if(e.generatedLayer()) image.SetResourceUrl(GeneratedLayer(layerSource));
        else image.SetResourceUrl(model.lib.imagePath(e.content).c_str());
        // Prepare the visual before layout. Creating it during OnMeasure can
        // invalidate an already running layout pass when the resource is cached.
        (void)image.GetNaturalSize();
        if(e.alpha != 1.f) image.SetProperty(Actor::Property::OPACITY, e.alpha);
        view = image;
        break;
      }
      case Kind::Blur:
      {
        view = View::New();
        auto effect = BackgroundBlurEffect::New();
        effect.SetBlurDownscaleFactor(model.gameBlur);
        // Keep updating as asynchronous setup photos arrive.
        effect.SetBlurOnce(false);
        view.SetRenderEffect(effect);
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
    if(e.radius > 0) view.SetCornerRadius(e.radius * unit);
    if(e.squareness > 0) view.SetCornerSquareness(e.squareness);
    return view;
  }
  void PhotoReady(View view)
  {
    auto image = ImageView::DownCast(view);
    if(!image || image.GetLoadingStatus() == Ui::Visual::ResourceStatus::PREPARING) return;
    image.ResourceReadySignal().Disconnect(this, &HomeController::PhotoReady);
    if(image.GetLoadingStatus() == Ui::Visual::ResourceStatus::READY)
      image.ClearBackground();
    else
      image.SetBackgroundColor(ColorFor(0x412933));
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
  using Nodes = std::map<string, Node>;

  static void Discard(Nodes& entries)
  {
    for(auto& entry : entries) entry.second.view.Unparent();
    entries.clear();
  }

  // Keep at most the last mounted page of each inactive tab. Detaching a
  // view would trigger its DETACHED release policy even with a strong handle.
  void SwitchTab(bool resized)
  {
    const bool invalidate = resized || profile != model.profiles.active ||
                            fit != model.fit || gradients != model.gradients;
    if(!model.keepTabs || invalidate)
    {
      for(auto& tab : hidden) Discard(tab);
      reusedTabViews = 0;
    }
    else if(renderedTab != model.tab)
    {
      auto& previous = hidden[renderedTab];
      for(auto it = nodes.begin(); it != nodes.end();)
      {
        if(!it->second.spec.tabContent)
        {
          ++it;
          continue;
        }
        it->second.view.SetVisible(false);
        previous.insert(nodes.extract(it++));
      }
    }
    renderedTab = model.tab;
    profile     = model.profiles.active;
    fit         = model.fit;
    gradients   = model.gradients;
  }

  void Render(const string& key = {})
  {
    auto size = window.GetPositionSize();
    if(size.width < 1 || size.height < 1) return;
    const float nextScale = std::min(size.width / 1920.f, size.height / 1080.f);
    const bool  resized   = nextScale != scale;
    const bool switching = model.keepTabs && renderedTab != model.tab;
    if((switching || resized || !model.motion || key == "d") && outgoing)
    {
      if(crossfade) crossfade.Clear();
      crossfade.Reset();
      nodes.at("banner").view.SetProperty(Actor::Property::OPACITY, 1.f);
      ReleaseBanner();
    }
    scale                          = nextScale;
    auto                        ox = (size.width - 1920 * scale) / 2, oy = (size.height - 1080 * scale) / 2;
    Nodes                       next;
    auto                        scene = model.scene(last, scale);
    const bool separate = model.gameEntry == GameEntry::Window && model.setup.page != GameSetup::Closed;
    if(separate && closeIdle) CancelWindowClose(); // Reopened before idle: reuse the still-live child.
    const bool opening  = separate && !setupWindow;
    if(opening && !OpenSetupWindow()) return;
    // Observe the existing draw order without detaching or hiding any actor.
    // A translucent dialog or a partial box does not count as an opaque cover.
    bool covered = false;
    for(auto it = scene.rbegin(); it != scene.rend(); ++it)
    {
      it->covered = covered;
      if(it->kind == Kind::Box && it->alpha == 1.f && it->radius == 0 && it->zoom == 1.f &&
         it->x == 0 && it->y == 0 && it->w == 1920 && it->h == 1080) covered = true;
    }
    motion.Begin(model, scene, nodes, scale, resized || ox != previousX || oy != previousY, key);
    SwitchTab(resized);
    auto& returning = hidden[model.tab];
    std::vector<std::string> order;
    bool                     changed       = switching;
    bool                     waitForBanner = false;
    PixelData                layerSource;
    for(auto& e : scene)
    {
      auto          it = nodes.find(e.key);
      View          v;
      bool          attach = false;
      const float unit = e.setupWindow ? 1.f : scale;
      const Vector3 target((e.setupWindow ? 0.f : ox) + e.drawX() * unit, (e.setupWindow ? 0.f : oy) + e.drawY() * unit, 0.f);
      auto saved = e.tabContent ? returning.find(e.key) : returning.end();
      if(saved != returning.end() && SameVisual(saved->second.spec, e))
      {
        v = saved->second.view;
        if(e.kind == Kind::Label && saved->second.spec.content != e.content) Label::DownCast(v).SetText(e.content.c_str());
        // A fast tab change can interrupt a shelf slide or banner fade.
        v.SetProperty(Actor::Property::POSITION, target);
        v.SetProperty(Actor::Property::OPACITY, 1.f);
        motion.Place(v, e, nullptr, target, true);
        v.SetVisible(true);
        returning.erase(saved);
        ++reusedTabViews;
      }
      else if(it != nodes.end() && SameVisual(it->second.spec, e) && !(resized && e.kind == Kind::Label))
      {
        v = it->second.view;
        motion.Place(v, e, &it->second.spec, target, false);
        if(e.kind == Kind::Label && it->second.spec.content != e.content) Label::DownCast(v).SetText(e.content.c_str());
        if(!resized && it->second.spec.w == e.w && it->second.spec.h == e.h && it->second.spec.drawX() == e.drawX() && it->second.spec.drawY() == e.drawY() && ox == previousX && oy == previousY)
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
        v      = Create(e, unit, layerSource);
        attach = changed = true;
        motion.Place(v, e, nullptr, target, true);
        if(model.motion && e.key == "banner" && it != nodes.end())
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
      }
      v.SetRequestedWidth(e.w * unit);
      v.SetRequestedHeight(e.h * unit);
      v.SetRequestedX(target.x);
      v.SetRequestedY(target.y);
      if(resized && e.radius > 0) v.SetCornerRadius(e.radius * unit);
      if(attach) (e.setupWindow ? setupWindow : window).Add(v);
      order.push_back(e.key);
      next.emplace(e.key, Node{e, v});
    }
    // Data, selection or layout may have changed since the previous visit.
    Discard(returning);
    if(!next.count("banner") && outgoing)
    {
      if(crossfade) crossfade.Clear();
      crossfade.Reset();
      ReleaseBanner();
    }
    // Iterate in the old draw order, not map order. A fading image must
    // stay behind its caption and in front of its own border.
    for(const auto& name : drawOrder)
    {
      auto old = nodes.find(name);
      if(old == nodes.end()) continue;
      if(old->second.spec.setupContent) DetachSetupView(old->second);
      else motion.Remove(old->second, model.immediate);
    }
    nodes.swap(next);
    next.clear();
    previousX = ox;
    previousY = oy;
    // Keep matching ImageView handles alive across focus changes instead of reloading the page.
    if(changed || order != drawOrder || !motion.Exiting().empty())
    {
      bool raised = false;
      for(auto& nodeName : order)
      {
        if(!raised && nodes.at(nodeName).spec.flow == Flow::Shelf)
        {
          motion.RaiseExits();
          raised = true;
        }
        if(nodeName == "banner" && outgoing) outgoing.RaiseToTop();
        nodes.at(nodeName).view.RaiseToTop();
      }
      drawOrder = std::move(order);
    }
    if(opening)
    {
      setupWindow.Show();
      setupWindow.Raise();
      if(app) setupWindow.Activate();
    }
    motion.Play();
    if(waitForBanner)
    {
      auto banner = ImageView::DownCast(nodes.at("banner").view);
      if(banner.GetLoadingStatus() == Ui::Visual::ResourceStatus::PREPARING)
        banner.ResourceReadySignal().Connect(this, &HomeController::BannerReady);
      else
        BannerReady(banner);
    }
    if(!key.empty() || resized)
    {
      peakMiB      = 0.;
      peakRetiring = 0;
      if(sampler.IsRunning()) sampler.Stop();
      if((model.hud || csv.is_open() || (memoryLog && !measurement.active() && !tracker.Read().events)) && !model.help && IsTransitioning())
      {
        SampleTransition();
        sampler.Start();
      }
    }
  }
  void Resize(Window, Window::WindowSize)
  {
    Render();
  }
  bool HoldInput()
  {
    if(holding && model.hasHoldAction()) Dispatch("Menu");
    holding = false;
    return false;
  }
  bool HoldPlay()
  {
    if(playPending && model.gameBarAvailable()) Dispatch("F6");
    playPending = false;
    return false;
  }
  bool HoldChannel()
  {
    if(channelPending) Dispatch("ChannelList");
    channelPending = false;
    return false;
  }
  void Key(Window source, KeyEvent ev)
  {
    if(ClosingWindow() && source == setupWindow) return;
    std::string key = ev.GetKeyName().CStr();
    if(measurement.active())
    {
      if((key == "q" || key == "Q" || key == "Escape") && app) RequestQuit("measurement_cancel");
      return;
    }
    const bool play = key == "XF86AudioPlay" || key == "XF86AudioPlayPause" || key == "PlayPause";
    if(play)
    {
      if(ev.GetState() == KeyEvent::DOWN && !playDown)
      {
        playDown = true;
        playPending = model.gameBarAvailable();
        if(playPending) playHold.Start();
      }
      else if(ev.GetState() == KeyEvent::UP)
      {
        playHold.Stop();
        playPending = playDown = false;
      }
      return;
    }
    if(ev.GetState() == KeyEvent::DOWN && playPending)
    {
      playPending = false;
      playHold.Stop();
    }
    // The channel rocker has a separate threshold from the Select hold.
    if(key == "F3" || key == "XF86Guide" || key == "Guide")
    {
      if(ev.GetState() == KeyEvent::DOWN && !channelDown)
      {
        if(holding)
        {
          holding = false;
          hold.Stop();
        }
        channelDown = true;
        channelPending = model.channelAvailable();
        if(channelPending) channelHold.Start();
      }
      else if(ev.GetState() == KeyEvent::UP)
      {
        channelHold.Stop();
        if(channelPending) Dispatch("Guide");
        channelPending = channelDown = false;
      }
      return;
    }
    if(ev.GetState() == KeyEvent::DOWN && channelPending)
    {
      channelPending = false;
      channelHold.Stop();
    }
    // Defer selection to key-up on tiles with a separate hold action.
    const bool select = key == "Return" || key == "KP_Enter" || key == "space";
    if(select && ev.GetState() == KeyEvent::UP)
    {
      if(holding && model.hasHoldAction()) Dispatch(key);
      hold.Stop();
      holding = selectDown = false;
      return;
    }
    if(ev.GetState() != KeyEvent::DOWN) return;
    if(select && selectDown) return;
    if(select && model.hasHoldAction())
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
      RequestQuit("quit_key");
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
    return bool(outgoing) || motion.Running();
  }
  Stats Probe(bool withRss = true)
  {
    Stats out;
    if(withRss) readProcessMemory(out);
    TextureBudget unique;
    if(memoryLog && !tracker.Read().events)
    {
      tracker.BeginSample();
      tracker.ObserveTree(window.GetRootLayer());
      if(setupWindow) tracker.ObserveTree(setupWindow.GetRootLayer());
    }
    out.gameEntry = model.gameEntryName();
    out.gamePhase = model.gamePhase();
    out.gameShared = model.gameShared;
    out.gameRetiredWindow = bool(retiredWindow.GetHandle());
    out.gameWindowClosing = ClosingWindow();
    // Inspect actual colour attachments, including intermediate passes. Never
    // hold a handle beyond this sample or count these as artwork.
    std::unordered_set<const void*> targets;
    auto inspect = [&](Window surface)
    {
      auto tasks = surface.GetRenderTaskList();
      for(uint32_t i = 0; i < tasks.GetTaskCount(); ++i)
      {
        auto buffer = tasks.GetTask(i).GetFrameBuffer();
        if(!buffer) continue;
        auto texture = buffer.GetColorTexture();
        if(!texture || !targets.insert(texture.GetObjectPtr()).second) continue;
        tracker.Observe(texture);
        ++out.offscreenTextures;
        out.offscreenMiB += TvDemo::PayloadBytes(texture.GetPixelFormat(), texture.GetWidth(), texture.GetHeight()) / 1048576.;
      }
    };
    inspect(window);
    if(setupWindow)
    {
      auto bounds = setupWindow.GetPositionSize();
      out.gameWindowW = bounds.width;
      out.gameWindowH = bounds.height;
      inspect(setupWindow);
    }
    auto count = [&](View view, Kind kind, Layer layer, GamePart part = GamePart::None)
    {
      if(kind != Kind::Image && kind != Kind::Gradient) return;
      ++out.total;
      const auto status = kind == Kind::Image ? ImageView::DownCast(view).GetLoadingStatus() : Ui::Visual::ResourceStatus::READY;
      if(status == Ui::Visual::ResourceStatus::FAILED) ++out.failed;
      bool bound = false;
      TvDemo::VisitTextures(view, [&](Dali::Texture& t)
      {
        bound = true;
        unique.add(t.GetObjectPtr(), TvDemo::PayloadBytes(t.GetPixelFormat(), t.GetWidth(), t.GetHeight()), layer, part);
      });
      if(bound && status == Ui::Visual::ResourceStatus::READY) ++out.ready;
    };
    for(auto& [key, n] : nodes)
    {
      if(n.spec.gamePart == GamePart::SetupArt) ++out.gameLayers;
      if(n.spec.generatedLayer()) ++out.generatedLayers;
      if(n.spec.kind == Kind::Blur) out.gameBlur = model.gameBlur;
      const bool warm = n.spec.flow == Flow::Prefetch;
      const bool stress = model.all && key.rfind("load", 0) == 0;
      const auto layer = warm ? Layer::Prefetch : stress ? Layer::LoadAll : n.spec.covered ? Layer::Covered : Layer::Front;
      count(n.view, n.spec.kind, layer, n.spec.gamePart);
      if(layer == Layer::Prefetch && n.spec.kind == Kind::Image) ++out.prefetched;
      if(layer == Layer::Covered && n.spec.kind == Kind::Image) ++out.coveredImages;
    }
    const int active = out.total;
    for(const auto& n : motion.Exiting()) count(n.view, n.spec.kind, Layer::Retiring);
    if(outgoing) count(outgoing, Kind::Image, Layer::Retiring);
    out.keepTabs       = model.keepTabs;
    out.reusedTabViews = reusedTabViews;
    // Include hidden resources in the same handle budget without making the
    // current screen wait for a background tab's requests.
    for(const auto& tab : hidden)
    {
      if(tab.empty()) continue;
      ++out.hiddenTabs;
      out.hiddenViews += static_cast<int>(tab.size());
      for(const auto& entry : tab)
      {
        const auto& n = entry.second;
        if(n.spec.kind != Kind::Image && n.spec.kind != Kind::Gradient) continue;
        TvDemo::VisitTextures(n.view, [&](Dali::Texture& t)
        {
          unique.add(t.GetObjectPtr(), TvDemo::PayloadBytes(t.GetPixelFormat(), t.GetWidth(), t.GetHeight()), Layer::HiddenTab);
        });
      }
    }
    unique.summarize(out);
    // A setup file can also be a hidden Home banner. Count the actual
    // handle once and separate current use from detached live objects.
    for(auto it = retiredTextures.begin(); it != retiredTextures.end();)
    {
      auto texture = it->second.handle.GetHandle();
      if(!texture)
      {
        it = retiredTextures.erase(it);
        continue;
      }
      const auto kind = it->second.kind;
      const double mib = TvDemo::PayloadBytes(texture.GetPixelFormat(), texture.GetWidth(), texture.GetHeight()) / 1048576.;
      if(kind == SetupTexture::Generated) ++out.gameRetiredLive;
      if(kind == SetupTexture::Blur) out.gameRetiredBlurMiB += mib;
      else if(unique.contains(it->first)) out.gameReusedArtMiB += mib;
      else out.gameRetiredArtMiB += mib;
      ++it;
    }
    out.retiring     = out.total - active;
    out.pending      = out.total - out.ready - out.failed;
    out.peakMiB      = std::max(out.pixelMiB, peakMiB);
    out.peakRetiring = std::max(out.retiring, peakRetiring);
    return out;
  }

private:
  // Read driver counters only at checkpoints or on the slower interactive timer.
  void LogMemory(const Stats& snapshot, const char* checkpoint = nullptr)
  {
    auto write = [](const std::string& line)
    {
#ifdef TV_DEMO_TIZEN
      DALI_LOG_RELEASE_INFO("[HomeMemory] %s\n", line.c_str());
#else
      std::clog << "[HomeMemory] " << line << '\n';
#endif
    };
    const auto gpu = app ? TvDemo::Gpu::Sample() : TvDemo::Gpu::Report{};
    std::string key = "sample=" + std::to_string(memorySample++);
    if(checkpoint) key += std::string(" checkpoint=") + checkpoint;
#ifdef __linux__
    key += " pid=" + std::to_string(getpid());
#endif
    std::ostringstream line;
    line << key << " gpu=" << (app ? gpu.Status() : "mock") << " pixel_mib=" << snapshot.pixelMiB
         << " pending=" << snapshot.pending << " failed=" << snapshot.failed << " moving=" << IsTransitioning();
    line << " tab=" << model.tab << " keep_tabs=" << snapshot.keepTabs << " hidden_tabs=" << snapshot.hiddenTabs
         << " hidden_views=" << snapshot.hiddenViews << " hidden_tab_mib=" << snapshot.hiddenTabMiB
         << " reused_tab_views=" << snapshot.reusedTabViews
         << " game_entry=" << snapshot.gameEntry << " game_phase=" << snapshot.gamePhase
         << " game_setup_mib=" << snapshot.gameSetupMiB << " game_backdrop_mib=" << snapshot.gameBackdropMiB
         << " game_cards_mib=" << snapshot.gameCardsMiB << " game_devices_mib=" << snapshot.gameDevicesMiB
         << " game_shared_mib=" << snapshot.gameSharedMiB << " game_art_bound_mib=" << snapshot.gameArtBoundMiB
         << " game_layers=" << snapshot.gameLayers << " game_generated_layers=" << snapshot.generatedLayers
         << " game_retired_live=" << snapshot.gameRetiredLive << " game_window_closing=" << snapshot.gameWindowClosing
         << " game_retired_art_mib=" << snapshot.gameRetiredArtMiB << " game_reused_art_mib=" << snapshot.gameReusedArtMiB
         << " game_retired_blur_mib=" << snapshot.gameRetiredBlurMiB << " game_retired_window=" << snapshot.gameRetiredWindow
         << " game_art_textures=" << snapshot.gameArtTextures
         << " game_shared=" << snapshot.gameShared << " game_blur=" << snapshot.gameBlur
         << " game_window=" << snapshot.gameWindowW << 'x' << snapshot.gameWindowH
         << " offscreen_textures=" << snapshot.offscreenTextures << " offscreen_mib=" << snapshot.offscreenMiB;
    tracker.Read().Log(line);
    write(line.str());
    gpu.Print(key, write);
    tracker.ResetPeak();
  }

  bool SampleTransition()
  {
    if(model.help || (!model.hud && !csv.is_open() && !memoryLog)) return false;
    const auto sample = Probe(false);
    peakMiB           = sample.peakMiB;
    peakRetiring      = sample.peakRetiring;
    return IsTransitioning();
  }
  bool Tick()
  {
    if(ClosingWindow() && !closeIdle) FinishWindowClose();
    // Keep the tour cursor and skip samples while the guide is on screen.
    if(model.help) return true;
    if(model.advanceUsb(300)) Render();
    if(!model.slideshow)
      slideTicks = 0;
    else if(++slideTicks >= 17)
    {
      slideTicks = 0;
      if(model.advanceSlide()) Render();
    }
    last = Probe();
    if(memoryLog && Clock::now() >= nextMemoryLog)
    {
      LogMemory(last);
      nextMemoryLog = Clock::now() + std::chrono::seconds(1);
    }
    if(csv.is_open())
    {
      const auto  preview   = nodes.find("epgPreview");
      const bool  inGuide   = preview != nodes.end();
      const char* residency = model.all ? "all" : model.preload ? "preload" : "visible";
      const char* sizing    = model.fit ? "fit" : model.fitGuide ? "guide" : "original";
      csv << std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count()
          << ',' << cursor << ',' << model.state() << ',' << (model.gradients ? "linear" : "raster") << ',' << residency
          << ',' << sizing << ',' << last.ready << ',' << last.total << ',' << last.textures << ',' << last.pixelMiB << ',' << last.rssMiB
          << ',' << model.motion << ',' << (model.immediate || !model.motion ? "immediate" : "after_scroll") << ',' << last.prefetched
          << ',' << last.retiring << ',' << last.failed << ',' << IsTransitioning() << ',' << last.peakMiB << ',' << last.peakRetiring
          << ',' << (inGuide ? model.option : -1) << ',' << (inGuide ? model.slot : -1)
          << ',' << (inGuide ? preview->second.spec.desiredW : 0) << ',' << (inGuide ? preview->second.spec.desiredH : 0)
          << ',' << last.coveredImages << ',' << last.frontMiB << ',' << last.coveredMiB << ',' << last.sharedMiB
          << ',' << last.prefetchMiB << ',' << last.retiringMiB << ',' << last.loadAllMiB << ',' << last.hwmMiB;
      writeTabStats(csv, last);
      csv << std::endl;
    }
    if(running && ++delay >= 4)
    {
      delay = 0;
      if(cursor < tour().size())
      {
        Dispatch(tour()[cursor++]);
      }
      else
      {
        running = false;
        if(autoRun)
        {
          RequestQuit("tour_done");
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
  Window                      setupWindow;
  CallbackBase*               closeIdle = nullptr;
  WeakHandle<Window>          retiredWindow;
  std::unordered_map<const void*, RetiredTexture> retiredTextures;
  bool                        windowFailed = false;
  const char*                 quitReason = nullptr;
  Timer                       timer;
  Timer                       playHold;
  bool                        playDown = false, playPending = false;
  Timer                       channelHold;
  bool                        channelDown = false, channelPending = false;
  Timer                       hold;
  Timer                       sampler;
  double                      peakMiB      = 0.;
  int                         peakRetiring = 0;
  int                         slideTicks   = 0;
  bool                        holding = false, selectDown = false;
  View                        outgoing;
  Animation                   crossfade;
  HomeMotion                  motion;
  std::ofstream               csv;
  Clock::time_point           start;
  Stats                       last;
  Measurement                 measurement;
  TvDemo::TextureTracker      tracker;
  bool                        memoryLog = false;
  unsigned                    memorySample = 0;
  Clock::time_point           nextMemoryLog{};
  bool                        measurementFinished = false;
  Nodes                       nodes;
  std::array<Nodes, SectionCount> hidden;
  int                         renderedTab = ForYou, profile = -1;
  bool                        fit = false, gradients = false;
  size_t                      reusedTabViews = 0;
  std::vector<std::string>    drawOrder;
  float                       scale = 0, previousX = 0, previousY = 0;
  bool                        autoRun = false, running = false;
  size_t                      cursor = 0;
  int                         delay  = 0;
};
} //namespace TvHome
