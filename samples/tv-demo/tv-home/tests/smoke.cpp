// SPDX-License-Identifier: Apache-2.0
#include <dali-ui/ui-test-application.h>
#include <dali-ui/ui-adaptor-impl.h>
#include <ui-async-task-manager.h>
#include <ui-environment-variable.h>
#include <chrono>
#include <cstdlib>
#include <functional>
#include <iomanip>
#include <iostream>
#include <thread>
#include "home-controller.h"
#include "home-hub.h"

namespace Test
{
void EmitGlobalTimerSignal();
}

int main(int argc, char** argv)
{
  try
  {
    const bool measure = argc == 4 && std::string(argv[1]) == "--measure";
    const int width = measure && std::string(argv[3]) == "3840" ? 3840 : 1920;
    // UiTestApplication has its own environment map and ignores the process environment.
    Dali::EnvironmentVariable::SetTestEnvironmentVariable("DALI_LOAD_IMAGE_YUV_PLANES", "1");
    Dali::EnvironmentVariable::SetTestEnvironmentVariable("DALI_ENABLE_DECODE_JPEG_TO_YUV_420", "1");
    Dali::EnvironmentVariable::SetTestEnvironmentVariable("DALI_ENABLE_DECODE_JPEG_TO_YUV_444", "0");
    Dali::UiTestApplication harness(width, width * 9 / 16);
    const char*             rootPath = std::getenv("TV_HOME_RES");
    TvHome::Library         lib(rootPath ? rootPath : RESOURCES_DIR);
    TvHome::HomeController  controller(lib);
    controller.Mount(harness.GetWindow(), measure ? argv[2] : nullptr);
    int  step    = 0;
    auto emitKey = [&](const std::string& key, bool down)
    {
      auto window = controller.InputWindow();
      auto event  = Dali::KeyEvent::New();
      event.SetKeyName(key.c_str());
      event.SetState(down ? Dali::KeyEvent::DOWN : Dali::KeyEvent::UP);
      window.KeyEventSignal().Emit(window, event);
    };
    auto send = [&](const std::string& key)
    {
      emitKey(key, true);
      emitKey(key, false);
    };
    // UiTestApplication initially renders only the primary scene. Register
    // the actual second test window and release its scene on close.
    Dali::Integration::Scene secondary;
    auto frame = [&](uint32_t elapsed)
    {
      auto input = controller.InputWindow();
      if(input != harness.GetWindow() && !secondary)
      {
        secondary = Dali::Internal::Adaptor::Adaptor::GetScene(input);
        Dali::Graphics::RenderTargetCreateInfo info{};
        info.SetExtent({1920, 1080});
        secondary.SetSurfaceRenderTarget(info);
        harness.AddScene(secondary);
      }
      else if(input == harness.GetWindow() && secondary)
      {
        harness.RemoveScene(secondary);
        secondary.Reset();
      }
      harness.SendNotification();
      harness.Render(elapsed);
      harness.RunIdles();
      Test::AsyncTaskManager::ProcessAllCompletedTasks();
    };
    if(measure)
    {
      do
      {
        frame(16);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
      } while(controller.MeasureFrame());
      return controller.MeasurementOk() ? 0 : 1;
    }
    std::ofstream log(argc > 1 ? argv[1] : "tv-home-mock.csv");
    if(!log) throw std::runtime_error("CSV open failed");
    log << "step,key,ready,views,texture_handles,pixel_mib,peak_pixel_mib,peak_retiring,prefetched,failed,frames,ready_observed_ms,covered_images,front_mib,covered_mib,shared_mib,prefetch_mib,retiring_mib,all_mib,rss_mib,vm_hwm_mib"
        << TvHome::tabColumns << '\n'
        << std::fixed << std::setprecision(6);
    auto run = [&](std::string key, std::function<void(int, const TvHome::Stats&)> inspect = {})
    {
      using Clock = std::chrono::steady_clock;
      const auto begin = Clock::now();
      if(!key.empty()) send(key);
      const auto limit = begin + std::chrono::seconds(20);
      double readyMs = -1.;
      int           stable = 0, frames = 0, retiring = 0;
      double        peak = 0.;
      TvHome::Stats t;
      do
      {
        frame(16);
        t = controller.Probe();
        // Wall time to the first fully bound sample, independent of motion settling.
        if(readyMs < 0 && t.total && t.ready == t.total)
          readyMs = std::chrono::duration<double, std::milli>(Clock::now() - begin).count();
        ++frames;
        if(inspect) inspect(frames, t);
        peak     = std::max(peak, t.pixelMiB);
        retiring = std::max(retiring, t.retiring);
        stable   = t.pending || controller.IsTransitioning() ? 0 : stable + 1;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
      } while(stable < 4 && std::chrono::steady_clock::now() < limit);
      log << step++ << ',' << key << ',' << t.ready << ',' << t.total << ',' << t.textures << ',' << t.pixelMiB
          << ',' << peak << ',' << retiring << ',' << t.prefetched << ',' << t.failed << ',' << frames << ',' << readyMs
          << ',' << t.coveredImages << ',' << t.frontMiB << ',' << t.coveredMiB << ',' << t.sharedMiB << ',' << t.prefetchMiB
          << ',' << t.retiringMiB << ',' << t.loadAllMiB << ',' << t.rssMiB << ',' << t.hwmMiB;
      TvHome::writeTabStats(log, t);
      log << std::endl;
      if(std::abs(t.pixelMiB - (t.frontMiB + t.coveredMiB + t.sharedMiB + t.prefetchMiB + t.retiringMiB + t.loadAllMiB + t.hiddenTabMiB)) > 1e-6)
        throw std::runtime_error("Texture accounting mismatch");
      if(!t.total || t.pending || t.failed || t.retiring || controller.IsTransitioning()) throw std::runtime_error("Unready images at key " + key);
      return t;
    };
    auto raster = run("Home");
    // The test window may own extra root children before the sample's views.
    const auto expected = TvHome::Model(lib).scene();
    auto       root     = harness.GetWindow().GetRootLayer();
    if(root.GetChildCount() < expected.size()) throw std::runtime_error("Missing actors");
    auto offset = root.GetChildCount() - expected.size();
    for(size_t i = 0; i < expected.size(); i++)
    {
      auto        v    = root.GetChildAt(offset + i);
      auto        pos  = v.GetCurrentProperty<Dali::Vector3>(Dali::Actor::Property::POSITION);
      auto        size = v.GetCurrentProperty<Dali::Vector3>(Dali::Actor::Property::SIZE);
      const auto& e    = expected[i];
      if(e.key == "app0Base")
      {
        auto plate = Dali::Ui::View::DownCast(v);
        if(!plate || plate.GetCornerSquareness().x <= 0.f || std::abs(plate.GetCornerSquareness().x - e.squareness) > .001f)
          throw std::runtime_error("App squircle did not reach DALi");
      }
      if(std::abs(pos.x - e.drawX()) > .51 || std::abs(pos.y - e.drawY()) > .51 || std::abs(size.width - e.w) > .5 || std::abs(size.height - e.h) > .5)
        throw std::runtime_error("Layout mismatch for " + e.key);
    }
    auto homeActor = [&](const std::string& key)
    {
      for(size_t i = 0; i < expected.size(); ++i)
        if(expected[i].key == key) return root.GetChildAt(offset + i);
      throw std::runtime_error("Missing home layer " + key);
    };
    auto zoom = [](Dali::Actor actor)
    { return actor.GetCurrentProperty<Dali::Vector3>(Dali::Actor::Property::SCALE).x; };
    {
      if(!raster.keepTabs) run("v");
      auto card = homeActor("card0.0");
      auto banner = homeActor("banner");
      auto texture = [](Dali::Actor actor)
      {
        Dali::Texture first;
        TvDemo::VisitTextures(actor, [&](Dali::Texture& t) { if(!first) first = t; });
        return first;
      };
      auto original = texture(card);
      if(!original) throw std::runtime_error("No initial card texture");
      Dali::WeakHandle<Dali::Texture> weak(original);
      original.Reset();
      run("Up");
      run("Up");
      const auto art = run("Right");
      if(!art.keepTabs || art.hiddenTabs != 1 || !art.hiddenViews || art.reusedTabViews ||
         card.IsVisible() || banner.IsVisible() || !card.GetParent() || !banner.GetParent() ||
         !weak.GetHandle() || texture(card) != weak.GetHandle())
        throw std::runtime_error("Leaving home did not keep the original hidden views and texture");
      auto hiddenCount = [&]
      {
        int count = 0;
        for(unsigned i = offset; i < root.GetChildCount(); ++i)
          if(!root.GetChildAt(i).IsVisible()) ++count;
        return count;
      };
      if(hiddenCount() != art.hiddenViews) throw std::runtime_error("Hidden tab leaked visible actors");
      auto homeAgain = run("Left");
      if(!card.IsVisible() || !banner.IsVisible() || texture(card) != weak.GetHandle() ||
         homeAgain.reusedTabViews != size_t(art.hiddenViews) || homeAgain.total != raster.total)
        throw std::runtime_error("Returning home did not reuse the original tab");
      unsigned mounted = 0;
      for(int pass = 0; pass < 2; ++pass)
      {
        for(int i = 1; i < TvHome::SectionCount; ++i) run("Right");
        for(int i = 1; i < TvHome::SectionCount; ++i) homeAgain = run("Left");
        if(homeAgain.hiddenTabs != TvHome::SectionCount - 1 || hiddenCount() != homeAgain.hiddenViews ||
           (pass && mounted != root.GetChildCount()) || texture(card) != weak.GetHandle())
          throw std::runtime_error("Repeated tab sweep changed the retained set");
        mounted = root.GetChildCount();
      }
      for(auto key : {"Right", "Right", "Left", "Left"}) send(key);
      run("Home");
      if(!card.IsVisible() || zoom(card) <= 1.f || card.GetCurrentProperty<float>(Dali::Actor::Property::OPACITY) != 1.f)
        throw std::runtime_error("Stale transform after rapid tab reversal");
      const auto cleared = run("v");
      if(cleared.keepTabs || cleared.hiddenTabs || cleared.hiddenViews || cleared.hiddenTabMiB ||
         root.GetChildCount() != offset + expected.size() || card != homeActor("card0.0") ||
         std::abs(cleared.pixelMiB - raster.pixelMiB) > .01)
        throw std::runtime_error("Disabling retention did not release inactive tabs");
      for(auto key : {"Up", "Up", "Right"}) run(key);
      if(card.GetParent()) throw std::runtime_error("Default policy retained previous tab");
      run("v");
      run("Left");
      if(run("d").hiddenViews) throw std::runtime_error("Decode policy kept old tab views");
      for(auto key : {"d", "v", "Home"}) run(key);
      std::cout << "PASS: six-tab retention, visibility, texture reuse and release\n";
    }
    {
      auto        first    = homeActor("card0.0");
      auto        second   = homeActor("card0.1");
      auto        caption  = homeActor("card0.1Name");
      const float expanded = zoom(first);
      if(expanded <= 1.f || zoom(second) != 1.f) throw std::runtime_error("Initial focus scale");
      auto image = Dali::Ui::ImageView::DownCast(first);
      if(image.IsSynchronousLoading() || image.GetLoadPolicy() != Dali::Ui::Image::LoadPolicy::ATTACHED || image.GetReleasePolicy() != Dali::Ui::Image::ReleasePolicy::DETACHED)
        throw std::runtime_error("Unexpected photo load policy");
      send("Right");
      frame(48);
      if(!controller.IsTransitioning() || zoom(second) <= 1.f || zoom(second) >= expanded || zoom(first) >= expanded ||
         std::abs(zoom(second) - zoom(caption)) > .001f) throw std::runtime_error("Missing in-flight focus scale");
      run("Left");
      if(std::abs(zoom(first) - expanded) > .001f || std::abs(zoom(second) - 1.f) > .001f || !first.GetParent() || !second.GetParent())
        throw std::runtime_error("Interrupted focus did not settle in place");
      auto       app      = homeActor("app0Base");
      const auto animated = run("Down", [&](int f, const TvHome::Stats& stats)
      {
        if(f != 4) return;
        auto y = app.GetCurrentProperty<Dali::Vector3>(Dali::Actor::Property::POSITION).y;
        if(y <= 90.f || y >= 820.f || !first.GetParent() || !stats.retiring)
          throw std::runtime_error("No shelf scroll or outgoing images");
      });
      if(first.GetParent() || std::abs(zoom(app) - 1.085f) > .001f) throw std::runtime_error("Scroll did not release the old shelf");
      run("Home");
      run("r");
      auto immediate = run("Down", [&](int f, const TvHome::Stats& stats)
      {
        if((f == 2 && !controller.IsTransitioning()) || stats.retiring) throw std::runtime_error("Immediate shelf release");
      });
      if(immediate.total != animated.total || std::abs(immediate.pixelMiB - animated.pixelMiB) > .01)
        throw std::runtime_error("Scroll release changed settled image set");
      run("r");
      run("Home");
      run("t");
      send("Right");
      if(controller.IsTransitioning()) throw std::runtime_error("Disabled animation still running");
      run("Home");
      run("t");
      auto heading = homeActor("popular");
      run("Right");
      run("Right");
      run("Right", [&](int f, const TvHome::Stats&)
      {
        if(f != 4) return;
        auto x = heading.GetCurrentProperty<Dali::Vector3>(Dali::Actor::Property::POSITION).x;
        if(!heading.GetParent() || x <= 86.f || x >= 589.f) throw std::runtime_error("Live heading did not follow the shelf");
      });
      for(auto key : {"Down", "Up", "Down", "Up"})
      {
        send(key);
        frame(32);
      }
      auto reset = run("Home");
      if(root.GetChildCount() != offset + expected.size() || reset.total != raster.total)
        throw std::runtime_error("Interrupted scroll retained a shelf");
    }
    auto gradient = run("g");
    auto scaled   = run("d");
    run("d");
    auto restored = run("g");
    if(gradient.total != raster.total || gradient.pixelMiB >= raster.pixelMiB || scaled.pixelMiB > gradient.pixelMiB || std::abs(raster.pixelMiB - restored.pixelMiB) > .01)
      throw std::runtime_error("Unexpected A/B result");
    auto all     = run("c");
    auto lean    = run("g");
    auto visible = run("c");
    if(all.textures <= all.total || all.total != raster.total + static_cast<int>(lib.slots.size()) || lean.pixelMiB >= all.pixelMiB || std::abs(visible.pixelMiB - gradient.pixelMiB) > .01)
      throw std::runtime_error("Unexpected stress or release result");
    run("g");
    auto      warm  = run("p");
    auto      rails = TvHome::Model(lib).rails();
    const int extra = rails.size() > 1 ? std::min<size_t>(TvHome::Model::CardsVisible, rails[1].size()) : 0;
    if(warm.total != raster.total + extra || warm.prefetched != extra) throw std::runtime_error("Unexpected preload range");
    auto prefetched = root.GetChildAt(offset);
    run("Down");
    run("Down");
    if(extra && (!prefetched.GetParent() || std::abs(prefetched.GetCurrentProperty<Dali::Vector3>(Dali::Actor::Property::POSITION).y - 545.f) > .5f))
      throw std::runtime_error("Prefetched view was not reused on the next shelf");
    prefetched.Reset();
    for(auto key : {"Down", "Up", "Home", "p", "m", "Down", "Right", "Return", "Return", "Escape", "m", "Home"}) run(key);
    send("Up");
    send("Right");
    if(lib.covers[0] != lib.covers[1] && !controller.IsTransitioning()) throw std::runtime_error("Missing outgoing banner");
    for(auto key : {"Right", "Left", "Right", "Up", "Right", "Right", "Right", "Left"}) send(key);
    const auto home = run("Home");
    if(root.GetChildCount() != offset + expected.size() || home.total != raster.total || std::abs(home.pixelMiB - raster.pixelMiB) > .01)
      throw std::runtime_error("Rapid navigation retained a banner");
    for(auto key : TvHome::tour()) run(key);
    auto hasLabel = [&](const char* value)
    {
      auto activeRoot = controller.InputWindow().GetRootLayer();
      for(uint32_t i = 0; i < activeRoot.GetChildCount(); ++i)
      {
        auto label = Dali::Ui::Label::DownCast(activeRoot.GetChildAt(i));
        if(label && label.GetText() == value) return true;
      }
      return false;
    };
    {
      TvHome::Model game(lib);
      game.configureGame(TvHome::GameConfig::environment());
      const auto first = run("F7");
      if(game.needsGameSetup())
      {
        const bool separate = game.gameEntry == TvHome::GameEntry::Window;
        auto weakInput = [&]()
        {
          auto input = controller.InputWindow();
          return Dali::WeakHandle<Dali::Window>(input);
        };
        auto cancelled = weakInput();
        std::vector<Dali::WeakHandle<Dali::Texture>> targets;
        std::vector<Dali::RenderTask> delayedTasks;
        std::vector<Dali::Texture> held;
        auto watchBlur = [&](bool retain)
        {
          targets.clear();
          delayedTasks.clear();
          auto tasks = controller.InputWindow().GetRenderTaskList();
          for(uint32_t i = 0; i < tasks.GetTaskCount(); ++i)
          {
            auto buffer = tasks.GetTask(i).GetFrameBuffer();
            if(!buffer) continue;
            // A removed task can outlive its window or effect. Holding it
            // must not keep the blur framebuffer alive after dismissal.
            delayedTasks.push_back(tasks.GetTask(i));
            auto attachment = buffer.GetColorTexture();
            if(attachment) targets.emplace_back(attachment);
            if(attachment && retain) held.push_back(attachment);
          }
        };
        if(game.gameBlur) watchBlur(true);
        if(!hasLabel("게이밍 허브 시작하기") || (first.gameArtBoundMiB > 0) != (game.gameLayers > 0) ||
           first.gameLayers != game.gameLayers || (controller.InputWindow() != harness.GetWindow()) != separate ||
           (separate && (first.gameWindowW != 1920 || first.gameWindowH != 1080)) ||
           first.gameBlur != game.gameBlur || (first.offscreenTextures > 0) != (game.gameBlur > 0.f) ||
           (first.coveredImages > 0) != (game.gameEntry != TvHome::GameEntry::Solo))
          throw std::runtime_error("Incorrect first-use artwork or covered game layer");
        if(first.gameArtTextures < first.generatedLayers + (game.gameLayers > 0) ||
           first.gameArtBoundMiB < first.generatedLayers * (1920. * 1080 * 4 / 1048576.))
          throw std::runtime_error("Generated setup layers did not get independent FHD textures");
        // Positive control: keep the texture objects past detachment for
        // one frame. An empty task list or a removed view must not hide them.
        std::vector<Dali::Ui::ImageView> delayedViews;
        {
          auto page = controller.InputWindow().GetRootLayer();
          for(uint32_t i = page.GetChildCount(); i && int(delayedViews.size()) < game.gameLayers; --i)
          {
            auto image = Dali::Ui::ImageView::DownCast(page.GetChildAt(i - 1));
            if(!image) continue;
            const int layer = game.gameLayers - 1 - int(delayedViews.size());
            const int id = layer && !game.gameShared ? lib.setupExtra.at(layer - 1) : lib.setupArt[0];
            const std::string url(image.GetResourceUrl().CStr());
            if(id < 0 ? url.rfind("dali://", 0) != 0 : url != lib.imagePath(lib.get(id).path)) continue;
            delayedViews.push_back(image);
            TvDemo::VisitTextures(image, [&](Dali::Texture& t) { held.push_back(t); });
          }
        }
        if(int(delayedViews.size()) != game.gameLayers) throw std::runtime_error("Missing welcome artwork");
        const auto afterEscape = run("Escape", [&](int frameNumber, const TvHome::Stats& sample)
        {
          if(frameNumber != 1) return;
          for(auto& task : delayedTasks)
            if(task.GetFrameBuffer()) throw std::runtime_error("Cancelled blur task retained its framebuffer");
          if(std::abs(sample.gameRetiredBlurMiB - first.offscreenMiB) > 1e-6 ||
             std::abs(sample.gameRetiredArtMiB + sample.gameReusedArtMiB - first.gameArtBoundMiB) > 1e-6 ||
             sample.gameRetiredLive != first.generatedLayers)
            throw std::runtime_error("Detached setup texture tracking missed a retained buffer");
          held.clear();
        });
        for(auto& view : delayedViews)
          if(!view.GetResourceUrl().Empty()) throw std::runtime_error("Cancelled artwork still has a URL");
        delayedViews.clear();
        if(controller.InputWindow() != harness.GetWindow() || secondary || afterEscape.offscreenTextures ||
           afterEscape.gameRetiredArtMiB || afterEscape.gameRetiredBlurMiB || afterEscape.gameRetiredLive ||
           afterEscape.gameRetiredWindow || (separate && cancelled.GetHandle()) || std::string(afterEscape.gamePhase) != "tab")
          throw std::runtime_error("Cancelled setup retained a scene or offscreen pass");
        for(const auto& target : targets)
          if(target.GetHandle()) throw std::runtime_error("Cancelled setup retained a colour attachment");
        run("F7");
        if(separate)
        {
          auto originalWindow = weakInput();
          send("Escape");
          if(!originalWindow.GetHandle() || !controller.Probe(false).gameWindowClosing)
            throw std::runtime_error("Setup window was destroyed inside key dispatch");
          send("F7");
          frame(16);
          if(!originalWindow.GetHandle() || originalWindow.GetHandle() != controller.InputWindow() ||
             controller.Probe(false).gameWindowClosing || !hasLabel("게이밍 허브 시작하기"))
            throw std::runtime_error("Stale close destroyed reopened setup");
        }
        const auto afterHome = run("Home");
        if(secondary || afterHome.gameArtTextures || afterHome.gameRetiredArtMiB || afterHome.gameRetiredBlurMiB ||
           afterHome.gameRetiredWindow) throw std::runtime_error("Setup survived Home");
        // Enter through the tab preview, as on TV. F7 bypasses these screens.
        for(auto key : {"Up", "Up", "Right", "Right", "Right"}) run(key);
        // Compare the same tab before and after cancellation. Include GL
        // creation/deletion in the mock, beyond event-side handle lifetimes.
        auto& gl = harness.GetGlAbstraction();
        for(int i = 0; i < 4; ++i) frame(16);
        const auto tabTextures = gl.GetNumGeneratedTextures();
        auto dismissWithoutLayout = [&](const std::string& key)
        {
          auto mainWindow = harness.GetWindow();
          const auto bounds = mainWindow.GetPositionSize();
          mainWindow.SetPositionSize(Dali::PositionSize(0, 0, 0, 0));
          send(key);
          for(int i = 0; i < 4; ++i) frame(16);
          const auto paused = controller.Probe(false);
          if(secondary || controller.InputWindow() != mainWindow || paused.gameWindowW || paused.gameWindowClosing ||
             paused.gameLayers || paused.gameBlur || paused.offscreenTextures || paused.gameRetiredLive ||
             paused.gameRetiredWindow || paused.gameRetiredArtMiB || paused.gameRetiredBlurMiB || controller.QuitRequested())
            throw std::runtime_error("Setup cleanup waited for a non-empty window after " + key);
          mainWindow.SetPositionSize(bounds);
          return run(""); // settle the restored scene without another key
        };
        for(int pass = 0; pass < 2; ++pass)
        {
          const auto welcome = run("Return");
          if(welcome.gameBlur && gl.GetNumGeneratedTextures() <= tabTextures && game.gameEntry != TvHome::GameEntry::Solo)
            throw std::runtime_error("Blur did not create mock GL textures");
          run("Return");
          run("Return");
          if(std::string(run("Escape").gamePhase) != "controller" || std::string(run("Escape").gamePhase) != "welcome")
            throw std::runtime_error("Escape skipped a setup page");
          const auto tab = pass ? dismissWithoutLayout("Escape") : run("Escape");
          for(int i = 0; i < 4; ++i) frame(16);
          if(std::string(tab.gamePhase) != "tab" || tab.gameRetiredArtMiB || tab.gameRetiredBlurMiB ||
             tab.gameRetiredWindow || tab.offscreenTextures || gl.GetNumGeneratedTextures() != tabTextures)
            throw std::runtime_error("Escape did not restore the Game tab texture count: " +
                                     std::to_string(tabTextures) + " -> " + std::to_string(gl.GetNumGeneratedTextures()));
        }
        run("Return");
        if(!hasLabel("게이밍 허브 시작하기")) throw std::runtime_error("Game tab did not open setup");
        auto completed = weakInput();
        run("Return");
        if(!hasLabel("컨트롤러 설정")) throw std::runtime_error("Missing controller setup");
        run("Right");
        run("Return");
        if(!hasLabel("어떤 게임을 좋아하세요?")) throw std::runtime_error("Missing game preference");
        run("Right");
        // Simulate a delayed view destructor. A detached ImageView can still
        // own its ImageUrl; observe actual textures without retaining them.
        std::vector<Dali::WeakHandle<Dali::Texture>> generated;
        {
          auto page = controller.InputWindow().GetRootLayer();
          for(uint32_t i = 0; i < page.GetChildCount(); ++i)
          {
            auto image = Dali::Ui::ImageView::DownCast(page.GetChildAt(i));
            if(!image || std::string(image.GetResourceUrl().CStr()).rfind("dali://", 0) != 0) continue;
            delayedViews.push_back(image);
            TvDemo::VisitTextures(image, [&](Dali::Texture& t) { generated.emplace_back(t); });
          }
        }
        if(int(generated.size()) != first.generatedLayers) throw std::runtime_error("Missing independent layer textures");
        // Exercise both dismissal paths in the independent/shared smoke runs.
        if(game.gameShared)
        {
          run("Escape");
          run("Escape");
          run("Right");
        }
        if(game.gameBlur) watchBlur(false);
        const auto closed = dismissWithoutLayout("Return");
        if(closed.gameLayers || closed.offscreenTextures || closed.gameRetiredLive || closed.gameWindowClosing ||
           closed.gameRetiredArtMiB || closed.gameRetiredBlurMiB || closed.gameRetiredWindow ||
           secondary || (separate && completed.GetHandle()))
          throw std::runtime_error("Dismissed setup retained a window, artwork or blur");
        for(auto& task : delayedTasks)
          if(task.GetFrameBuffer()) throw std::runtime_error("Completed blur task retained its framebuffer");
        for(const auto& target : targets)
          if(target.GetHandle()) throw std::runtime_error("Completed setup retained a colour attachment");
        for(const auto& texture : generated)
          if(texture.GetHandle()) throw std::runtime_error("Detached setup view retained an independent texture");
        const auto nextCard = run("Right");
        if(controller.QuitRequested() || controller.InputWindow() != harness.GetWindow() ||
           nextCard.gameLayers || !hasLabel("추천 게임") || std::string(nextCard.gamePhase) != "hub")
          throw std::runtime_error("Did not return to hub navigation");
        run("Left");
      }
      const auto hub = run("F7");
      if(hub.gameArtBoundMiB || hub.gameWindowW || hub.offscreenTextures || secondary ||
         hub.coveredImages || !hub.gameDevicesMiB || hasLabel("게이밍 허브 시작하기"))
        throw std::runtime_error("Setup artwork survived completion");
      run("Home");
      run("v");
      const auto retained = run("F7");
      run("Home");
      const auto again = run("F7");
      if(again.hiddenTabs != 1 || again.reusedTabViews <= retained.reusedTabViews ||
         again.gameArtBoundMiB || std::abs(again.pixelMiB - retained.pixelMiB) > .01)
        throw std::runtime_error("Game reentry changed the retained image set");
      run("v");
      run("Home");
      std::cout << "PASS: Gaming Hub first visit, setup release and retained reentry\n";
    }
    auto holdSelect = [&]
    {
      emitKey("Return", true);
      Test::EmitGlobalTimerSignal();
      emitKey("Return", false);
    };
    const auto menuHome = run("Home");
    emitKey("F3", true);
    Test::EmitGlobalTimerSignal();
    emitKey("F3", true);
    emitKey("F3", false);
    run("Down");
    if(!hasLabel("채널 목록") || hasLabel("채널 편성표")) throw std::runtime_error("CH hold also opened the guide");
    run("F2");
    run("Left");
    if(!hasLabel("분류")) throw std::runtime_error("Missing channel categories");
    run("Down");
    run("Return");
    if(!hasLabel("‹    즐겨찾기    1") || hasLabel("전체 목록에서 F2로 즐겨찾기를 추가하세요.")) throw std::runtime_error("Favourite missing");
    const auto menuClosed = run("Escape");
    if(hasLabel("채널 목록") || menuClosed.total != menuHome.total || std::abs(menuClosed.pixelMiB - menuHome.pixelMiB) > .01)
      throw std::runtime_error("Channel preview still resident after closing");
    const auto guideLayers = run("F3");
    if(!guideLayers.coveredImages || guideLayers.coveredMiB <= 0. || menuClosed.coveredImages)
      throw std::runtime_error("Opaque guide coverage");
    if(!hasLabel("채널 편성표") || hasLabel("채널 목록")) throw std::runtime_error("Short CH press");
    run("Escape");
    // Same full channel sweep with original and display-sized background images.
    for(int mode = 0; mode < 2; ++mode)
    {
      const auto start = run("Home");
      run("F4");
      for(size_t i = 1; i < std::size(TvHome::channels); ++i) run("Down");
      const auto finish = run("Escape");
      if(finish.total != start.total || std::abs(finish.pixelMiB - start.pixelMiB) > .01)
        throw std::runtime_error("Channel sweep retained a preview");
      run("d");
    }
    for(auto key : {"Down", "F2", "Up", "Return"}) run(key);
    if(!hasLabel("실행 취소") || !hasLabel("완료")) throw std::runtime_error("Missing usage sort preview");
    for(auto key : {"Right", "Return", "Home", "Up", "Up", "Right", "Right", "Right", "Right", "Right", "Return"}) run(key);
    holdSelect();
    run("Return");
    if(!hasLabel("앱 잠금")) throw std::runtime_error("No PIN after app hold");
    for(auto key : {"1", "2", "3", "4", "F2", "Down", "Return", "Return"}) run(key);
    if(!hasLabel("잠긴 앱")) throw std::runtime_error("Reinstall missing PIN");
    for(auto key : {"1", "2", "3", "4"}) run(key);
    if(!hasLabel("재설치가 완료되었습니다.   ·   데모")) throw std::runtime_error("No reinstall confirmation");
    for(auto key : {"Return", "F2", "Return", "1", "2", "3", "4", "Home"}) run(key);
    if(root.GetChildCount() != offset + expected.size()) throw std::runtime_error("Menu retained actors");
    run("Down");
    holdSelect();
    run("Down");
    if(!hasLabel("홈에서 숨김    1")) throw std::runtime_error("Missing app edit after hold");
    for(auto key : {"Return", "Return", "Down", "Up", "Return", "Home"}) run(key);
    if(root.GetChildCount() != offset + expected.size()) throw std::runtime_error("Lost app after restore");
    for(auto key : {"Up", "Up", "Right", "Right", "Return", "Down", "Return", "Down"}) run(key);
    // The public catalog uses large artwork in the third time slot.
    run("Right");
    const auto fullGuide = run("Right");
    const auto fittedGuide = run("e");
    if(fullGuide.total != fittedGuide.total || fittedGuide.pixelMiB > fullGuide.pixelMiB + .01)
      throw std::runtime_error("Unexpected guide texture cost");
    run("e");
    run("Left");
    holdSelect();
    run("Left");
    if(!hasLabel("닫기")) throw std::runtime_error("Long press did not show programme info");
    run("Escape");
    run("Return");
    if(!hasLabel("시청 예약")) throw std::runtime_error("Missing schedule confirmation");
    run("Return");
    if(!hasLabel("시청 예약   1")) throw std::runtime_error("Schedule not saved");
    for(auto key : {"Return", "Return", "Home", "Up", "Up", "Left", "Return", "Return", "Down", "Down", "Right", "Down", "Return", "Return"}) run(key);
    if(!hasLabel("페어링 및 연결")) throw std::runtime_error("Missing Bluetooth confirmation");
    run("Return");
    if(!hasLabel("연결됨")) throw std::runtime_error("Bluetooth connection failed");
    for(auto key : {"Return", "Return", "Home", "Up", "Up", "Left"}) run(key);
    if(!hasLabel("전체 설정") || hasLabel("자막")) throw std::runtime_error("Incorrect settings preview");
    run("Left");
    if(hasLabel("전체 설정")) throw std::runtime_error("Stale settings preview");
    for(auto key : {"Right", "Down", "Down", "Down"}) run(key);
    if(!hasLabel("자막") || !hasLabel("고객지원")) throw std::runtime_error("Missing expanded settings");
    for(auto key : {"Up", "Up", "Right", "Right", "Return", "Down"}) run(key);
    if(!hasLabel("AI 최적화") || !hasLabel("AI 축구 모드 프로")) throw std::runtime_error("Missing AI picture modes");
    for(auto key : {"Up", "Return", "Left", "Left", "Return", "Up", "Return"}) run(key);
    if(!hasLabel("‹    설정 검색")) throw std::runtime_error("Missing settings search");
    for(auto key : {"Escape", "Down", "Down", "Right", "Return", "Down"}) run(key);
    if(!hasLabel("AI 최적화") || !hasLabel("음성 강조") || !hasLabel("소리 출력")) throw std::runtime_error("Missing sound modes");
    for(auto key : {"Up", "Escape", "Escape", "Escape", "Down", "Right", "Return", "Left"}) run(key);
    if(!hasLabel("75")) throw std::runtime_error("Brightness adjustment failed");
    // Restore the initial brightness before comparing home actor counts.
    for(auto key : {"Right", "Return", "Escape", "Left", "Return", "Right"}) run(key);
    holdSelect();
    run("Down");
    if(!hasLabel("이름과 아이콘 편집")) throw std::runtime_error("Missing hold menu");
    for(auto key : {"Escape", "Return", "Escape", "Escape", "Left", "Return", "b", "q", "Delete", "F2", "Return"}) run(key);
    if(!hasLabel("보관함에 추가")) throw std::runtime_error("Search could not open detail");
    // The HDMI card replaces the original film and its two progress bars.
    TvHome::Model inputHome(lib);
    inputHome.viewer().lastInput   = 1;
    const auto inputCount = inputHome.scene().size();
    run("Home");
    if(!hasLabel("HDMI 1") || root.GetChildCount() != offset + inputCount) throw std::runtime_error("Incorrect HDMI resume card");
    run("Return");
    if(!hasLabel("셋톱박스")) throw std::runtime_error("Could not resume HDMI 1");
    run("Escape");
    for(int i = 1; i < 6; ++i)
    {
      run("Home");
      run("Up");
      run("Up");
      for(int j = 0; j < i; ++j) run("Right");
      run("Return");
      if(i == 2 || i == 3) run("Down");
      run("Return");
      const char* labels[] = {"", "아트 모드로 감상", "채널 편성표", "게임 환경", "레시피 저장", "NOVA    /    앱 상세 정보"};
      if(!hasLabel(labels[i])) throw std::runtime_error("Missing tab action " + std::to_string(i));
      run("Right");
      run("Return");
      run("Escape");
      run("Home");
      if(root.GetChildCount() != offset + inputCount || !hasLabel("HDMI 1")) throw std::runtime_error("Incorrect home after leaving tab " + std::to_string(i));
    }
    for(auto key : {"Home", "Up", "Up", "Right", "Right", "Right", "Right", "Right", "Right", "Return"}) run(key);
    if(!hasLabel("내 보관함")) throw std::runtime_error("Missing saved panel");
    for(auto key : {"Home", "Up", "Up", "Left", "Left", "Return", "Down", "Down"}) run(key);
    auto drive = run("Return");
    if(!hasLabel("USB 1    /    미디어") || !hasLabel("동영상"))
      throw std::runtime_error("Missing USB browser");
    auto viewer = run("Return");
    // The USB icon and visible thumbnails give way to one image and its gradient.
    const int visibleThumbs = int(std::min<size_t>(lib.media.size(), TvHome::UsbBrowser::Columns * TvHome::UsbBrowser::VisibleRows));
    if(!hasLabel("Enter    슬라이드 쇼") || hasLabel("USB 1    /    미디어") ||
       viewer.total != drive.total - visibleThumbs + 1)
      throw std::runtime_error("USB viewer retained thumbnails");
    run("Return");
    if(!hasLabel("Enter    일시 정지")) throw std::runtime_error("USB slideshow");
    auto restoredDrive = run("Escape");
    if(restoredDrive.total != drive.total || std::abs(restoredDrive.pixelMiB - drive.pixelMiB) > .01)
      throw std::runtime_error("USB preview retained after closing");
    for(auto key : {"Up", "Right", "Return", "Down", "Home"}) run(key);
    auto usbHome = run("Home");
    if(!hasLabel("USB 1") || hasLabel("USB 1    /    미디어") || usbHome.total != home.total)
      throw std::runtime_error("USB home return");
    for(auto key : {"Return", "Escape", "Up", "Up", "Left", "Left", "Left", "Left", "Return"}) run(key);
    if(!hasLabel("프로필 추가")) throw std::runtime_error("Missing profile chooser");
    for(auto key : {"Right", "Return", "Return", "Delete", "q", "b", "F2", "Return"}) run(key);
    if(!hasLabel("qb") || !hasLabel("프로필 선택")) throw std::runtime_error("Profile name keyboard");
    for(auto key : {"Down", "Return", "Down", "Down", "Down", "Return", "Return"}) run(key);
    if(!hasLabel("게스트   ·   이 TV에서 사용 중")) throw std::runtime_error("Missing guest after logout");
    for(auto key : {"Return", "Return", "Left", "Return"}) run(key);
    auto switched = run("Home");
    if(switched.total != usbHome.total || std::abs(switched.pixelMiB - usbHome.pixelMiB) > .01 || !hasLabel("USB 1"))
      throw std::runtime_error("Profile switch lost resume card or leaked views");
    std::cout << "USB mock MiB: list " << drive.pixelMiB << ", preview " << viewer.pixelMiB << ", restored " << restoredDrive.pixelMiB << "\n";
    run("Home");
    run("Right");
    run("Return");
    auto before = run("b");
    auto guide  = run("F1");
    if(!hasLabel("TV 홈 가이드") || guide.total != before.total || guide.textures != before.textures || guide.pixelMiB != before.pixelMiB)
      throw std::runtime_error("F1 guide missing or changed image memory");
    run("b");
    for(int i = 0; i < 4; ++i) Test::EmitGlobalTimerSignal();
    run("Escape");
    if(hasLabel("TV 홈 가이드") || !hasLabel("Esc    닫기")) throw std::runtime_error("Guide did not preserve detail");
    for(int i = 0; i < 4; ++i) Test::EmitGlobalTimerSignal();
    if(hasLabel("Esc    닫기")) throw std::runtime_error("Tour did not resume from its paused step");
    run("b");
    run("Home");
    run("m"); // The tour enables the HUD.
    for(auto key : {"Up", "Up", "Left", "Left", "Left", "Return", "m", "u", "s", "e", "F2", "Return", "F3"}) run(key);
    if(!hasLabel("채널 편성표")) throw std::runtime_error("Missing guide after channel search");
    for(auto key : {"Escape", "F4"}) run(key);
    if(!hasLabel("채널 목록")) throw std::runtime_error("Missing channel list after channel search");
    for(auto key : {"Escape", "Home", "Return"}) run(key);
    if(!hasLabel("ON AIR     /     방송 미리보기")) throw std::runtime_error("Missing broadcast resume");

    // Repeat the same phone preview with original and display-sized image requests.
    for(int mode = 0; mode < 2; ++mode)
    {
      const auto start = run("Home");
      for(auto key : {"F5", "Right", "Right", "Right", "Return"}) run(key);
      if(!hasLabel("화면 공유 요청") || hasLabel("2    NOVA Phone")) throw std::runtime_error("Premature phone preview");
      const auto split = run("Return");
      if(split.coveredImages || split.coveredMiB > 0.) throw std::runtime_error("Unexpected covered home in multi view");
      if(!hasLabel("2    NOVA Phone")) throw std::runtime_error("Missing approved phone");
      run("Return");
      const auto full = run("Return");
      if(full.total >= split.total || hasLabel("1    TV 방송")) throw std::runtime_error("Maximized pane retained background");
      const auto both = run("Escape");
      if(both.total != split.total || std::abs(both.pixelMiB - split.pixelMiB) > .01)
        throw std::runtime_error("Split preview did not recover");
      run("Return");
      run("Right");
      const auto pip = run("Return");
      if(!hasLabel("PIP     ·     정지 이미지 데모")) throw std::runtime_error("PIP unavailable");
      if(!hasLabel("화면 맞바꾸기")) throw std::runtime_error("Missing PIP swap");
      for(auto key : {"Right", "Return", "Right", "Return", "Right", "Return", "Escape"}) run(key);
      const auto finish = run("Escape");
      if(finish.total != start.total || std::abs(finish.pixelMiB - start.pixelMiB) > .01)
        throw std::runtime_error("Multi view retained an image on exit");
      std::cout << "Multi view mock MiB (" << (mode ? "fit" : "original") << "): split " << split.pixelMiB
                << ", full " << full.pixelMiB << ", PIP " << pip.pixelMiB << "\n";
      run("d");
    }
    // The USB browser retains the photo filter chosen before switching profiles.
    for(auto key : {"Home", "Up", "Up", "Left", "Left", "Return", "Down", "Down", "Return", "F2", "Return", "F2"}) run(key);
    if(!hasLabel("내 사진 보기")) throw std::runtime_error("Missing art transfer confirmation");
    run("Return");
    if(!hasLabel("내 사진")) throw std::runtime_error("Missing imported photos");
    run("Return");
    run("Up");
    if(!hasLabel("작품 테두리")) throw std::runtime_error("Missing mat controls");
    for(auto key : {"Down", "Right", "Return", "Escape", "Escape"}) run(key);
    if(!hasLabel("USB 1    /    미디어") || hasLabel("작품 테두리")) throw std::runtime_error("Failed to restore USB");
    for(auto key : {"Home", "Up", "Up", "Right", "Return", "Down", "Return"}) run(key);
    if(!hasLabel("↑    작품 테두리 설정")) throw std::runtime_error("Missing recent art");
    for(auto key : {"Escape", "Right", "Right", "Right", "Right", "Return"}) run(key);
    if(!hasLabel("감상 기록") || !hasLabel("Enter    감상하기       F2    슬라이드 쇼       Esc    돌아가기"))
      throw std::runtime_error("Missing art history");
    run("Home");
    for(size_t i = 0; i < TvHome::Model(lib).rails().size() + 2; ++i) run("Down");
    if(!hasLabel("미디어 옵션")) throw std::runtime_error("Missing media options");
    for(auto key : {"Right", "Return", "Return", "Escape", "Up"}) run(key);
    if(!hasLabel("이어보기") || !hasLabel("1개 서비스")) throw std::runtime_error("Missing continue service");
    for(auto key : {"Home", "Up", "Up", "Left", "Return", "Right", "Return", "Right", "Return",
                    "Home", "Up", "Up", "Left", "Left", "Return", "Down", "Return"}) run(key);
    const auto source = run("PlayPause");
    if(hasLabel("게임 바")) throw std::runtime_error("Short play opened game bar");
    emitKey("PlayPause", true);
    Test::EmitGlobalTimerSignal();
    emitKey("PlayPause", false);
    const auto bar = run("Return");
    if(!hasLabel("게임 바") || !hasLabel("스포츠") || bar.total != source.total ||
       std::abs(bar.pixelMiB - source.pixelMiB) > .01)
      throw std::runtime_error("Play hold did not retain HDMI");
    run("Escape");
    if(hasLabel("게임 바") || !hasLabel("게임 콘솔")) throw std::runtime_error("Back from game bar");
    run("Home");
    std::cout << "Guide mock MiB: " << fullGuide.pixelMiB << " -> " << fittedGuide.pixelMiB << "\n";
    std::cout << "PASS: " << step << " settled scenes, mock home " << raster.pixelMiB << " -> " << gradient.pixelMiB << " MiB\n";
    return 0;
  }
  catch(const std::exception& e)
  {
    std::cerr << e.what() << std::endl;
    return 1;
  }
}
