// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <chrono>
#include <iomanip>
#include <memory>
#include <set>
#include "browse-view.h"
#include "gpu-memory.h"

namespace NetflixTv
{
// Payload of level zero only. The driver can pad, convert or cache a texture.
// Native video surfaces have their own layout, invisible to the scene graph.
inline uint64_t PayloadBytes(Dali::Pixel::Format format, uint64_t width, uint64_t height)
{
  using namespace Dali::Pixel;
  unsigned block = 0;
  switch(format)
  {
    case COMPRESSED_RGBA_ASTC_4x4_KHR:
    case COMPRESSED_SRGB8_ALPHA8_ASTC_4x4_KHR:
      block = 4;
      break;
    case COMPRESSED_RGBA_ASTC_6x6_KHR:
    case COMPRESSED_SRGB8_ALPHA8_ASTC_6x6_KHR:
      block = 6;
      break;
    case COMPRESSED_RGBA_ASTC_8x8_KHR:
    case COMPRESSED_SRGB8_ALPHA8_ASTC_8x8_KHR:
      block = 8;
      break;
    default:
      if(format == INVALID || IsCompressed(format)) return 0;
      return width * height * GetBytesPerPixel(format);
  }
  return ((width + block - 1) / block) * ((height + block - 1) / block) * 16u;
}

struct SceneMemory
{
  uint64_t              image{}, text{}, other{};
  unsigned              unknown{}, videoViews{}, pending{}, failed{};
  std::set<const void*> handles;

  void Inspect(Actor actor)
  {
    const auto name = actor.GetName();
    if(name == "preview" || name == "detail-preview" || name == "trailer")
    {
      ++videoViews;
      return;
    }
    auto view = ImageView::DownCast(actor);
    if(view && !view.GetResourceUrl().Empty())
    {
      const auto status = view.GetLoadingStatus();
      pending += status == Ui::Visual::ResourceStatus::PREPARING;
      failed += status == Ui::Visual::ResourceStatus::FAILED;
    }
    for(unsigned r = 0; r < actor.GetRendererCount(); ++r)
    {
      auto renderer = actor.GetRendererAt(r);
      if(!renderer) continue;
      auto textures = renderer.GetTextures();
      if(!textures) continue;
      for(unsigned i = 0; i < textures.GetTextureCount(); ++i)
      {
        auto texture = textures.GetTexture(i);
        if(!texture || !handles.insert(texture.GetObjectPtr()).second) continue;
        const auto bytes = PayloadBytes(texture.GetPixelFormat(), texture.GetWidth(), texture.GetHeight());
        if(!bytes)
          ++unknown;
        else if(view)
          image += bytes;
        else if(Label::DownCast(actor))
          text += bytes;
        else
          other += bytes;
      }
    }
    for(unsigned i = 0; i < actor.GetChildCount(); ++i) Inspect(actor.GetChildAt(i));
  }
};

// Empty runs keep the same DALi configuration and window but construct no
// catalog, browse tree or player. Logging never adds an overlay to the scene.
class SampleSession : public ConnectionTracker
{
public:
  explicit SampleSession(bool tour)
  {
    if(!Enabled("NETFLIX_TV_EMPTY")) view = std::make_unique<BrowseView>(tour);
  }

  void Init(Application target)
  {
    app = target;
    app.TerminateSignal().Connect(this, &SampleSession::Terminate);
    Mount(target.GetWindow());
  }

  void Mount(Window target)
  {
    window = target;
    if(view)
      view->Mount(target, app);
    else
    {
      window.SetBackgroundColor(Vector4(0, 0, 0, 1));
      window.KeyEventSignal().Connect(this, &SampleSession::EmptyKey);
    }
    if(!view || Enabled("NETFLIX_TV_MEMORY_LOG") || Enabled("NETFLIX_TV_NO_IMAGE") || Enabled("NETFLIX_TV_NO_VIDEO"))
    {
      start = Clock::now();
      timer = Timer::New(1000);
      timer.TickSignal().Connect(this, &SampleSession::Sample);
      timer.Start();
    }
  }

  void Unmount()
  {
    if(timer) timer.Stop();
    timer.Reset();
    DisconnectAll();
    if(view) view->Unmount();
    window.Reset();
    app.Reset();
  }

private:
  using Clock = std::chrono::steady_clock;
  std::unique_ptr<BrowseView> view;
  Application                 app;
  Window                      window;
  Timer                       timer;
  Clock::time_point           start;
  unsigned                    sequence{};

  void EmptyKey(Window, KeyEvent event)
  {
    if(event.GetState() != KeyEvent::DOWN) return;
    const auto key = event.GetKeyName();
    if(app && (IsKey(event, DALI_KEY_ESCAPE) || IsKey(event, DALI_KEY_BACK) || key == "Escape" ||
               key == "BackSpace" || key == "q" || key == "Q")) app.Quit();
  }

  static void Write(const std::string& line)
  {
#ifdef NETFLIX_TV_TIZEN
    DALI_LOG_RELEASE_INFO("[NetflixMemory] %s\n", line.c_str());
#else
    std::clog << "[NetflixMemory] " << line << '\n';
#endif
  }

  bool Sample()
  {
    const auto  now  = Clock::now();
    const auto  size = window.GetPositionSize();
    const auto  gpu  = app ? Gpu::Sample() : Gpu::Counters{};
    SceneMemory scene;
    scene.Inspect(window.GetRootLayer());

    std::ostringstream key;
    key << "sample=" << ++sequence;
#ifdef __linux__
    key << " pid=" << getpid();
#endif
    std::ostringstream line;
    line << key.str() << " elapsed_ms=" << std::chrono::duration_cast<std::chrono::milliseconds>(now - start).count()
         << " window=" << size.width << "x" << size.height;
    if(view)
      view->DescribeMemorySample(line);
    else
      line << " mode=empty";
    line << " pending=" << scene.pending << " failed=" << scene.failed
         << " textures=" << scene.handles.size() << " unknown=" << scene.unknown
         << " image_est_B=" << scene.image << " text_est_B=" << scene.text << " other_est_B=" << scene.other
         << " video_views=" << scene.videoViews << " gpu=" << (!app ? "mock" : gpu.empty() ? "unavailable"
                                                                                           : "reported")
         << " probe_us=" << std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - now).count();
    Write(line.str());
    for(const auto& metric : gpu)
    {
      std::ostringstream counter;
      counter << key.str() << " counter=" << metric.first << " bytes=" << metric.second
              << " MiB=" << std::fixed << std::setprecision(3) << (metric.second / 1048576.0);
      Write(counter.str());
    }
    return true;
  }

  void Terminate(Application)
  {
    Unmount();
  }
};
} // namespace NetflixTv
