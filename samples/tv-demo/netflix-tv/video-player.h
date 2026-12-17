// SPDX-License-Identifier: Apache-2.0
#pragma once

#ifdef NETFLIX_TV_TIZEN
#include "tizen-video-player.h"
#else

#include <dali-ui-foundation/dali-ui-foundation.h>
#include <dali-ui-foundation/public-api/image-loader/image-url.h>
#include <dali/public-api/adaptor-framework/timer.h>
#include <algorithm>
#include <chrono>
#include <functional>
#include <limits>
#include <string>
#include <utility>
#ifdef NETFLIX_TV_VIDEO
#include "clip-decoder.h"
#endif
#ifdef NETFLIX_TV_AUDIO
#include "catalog.h"
#include "trailer-audio.h"
#endif

namespace NetflixTv
{
// The card and the full-screen player share one decoder and one texture.
class VideoPlayer : public Dali::ConnectionTracker
{
public:
  using Clock                 = std::chrono::steady_clock;
  static constexpr auto delay = std::chrono::milliseconds(850);

  void Stop()
  {
#ifdef NETFLIX_TV_VIDEO
    if(timer) timer.Stop();
    decoder.Cancel();
#ifdef NETFLIX_TV_AUDIO
    audio.Stop();
#endif
    if(screen) screen.Unparent();
    screen.Reset();
    texture.Reset();
    file.clear();
    positionMs = durationMs = 0;
    started                 = false;
    paused                  = false;
    completed               = {};
#endif
  }

#ifdef NETFLIX_TV_VIDEO
  void Arm(Dali::Ui::View parent, const std::string& clip, float width, float height, float radius)
  {
    Stop();
    if(clip.empty()) return;
    file = clip;
    Attach(parent, width, height, radius, true);
    due = Clock::now() + delay;
    timer.SetInterval(delay.count(), false);
    timer.Start();
  }

  void Play(Dali::Ui::View parent, const std::string& trailer, float width, float height, int startMs, std::function<void(bool)> onEnd, bool automatic = false)
  {
    Stop();
    file             = trailer;
    completed        = std::move(onEnd);
    automaticTrailer = automatic;
    Attach(parent, width, height, 0, false);
    decoder.Start(trailer, ClipDecoder::Mode::TRAILER, startMs);
    started = true;
    due     = Clock::now();
    timer.SetInterval(16, false);
    timer.Start();
  }

  void Resize(float width, float height)
  {
    screen.SetRequestedWidth(width);
    screen.SetRequestedHeight(height);
  }

  const char* State() const
  {
    if(!screen) return "idle";
    if(paused) return "paused";
    return texture ? "playing" : "pending";
  }

  int PositionMs() const
  {
    return static_cast<int>(positionMs);
  }

  int Percent() const
  {
    if(!completed || durationMs <= 0 || positionMs <= 0) return 0;
    return static_cast<int>(std::clamp<int64_t>(positionMs * 100 / durationMs, 1, 99));
  }

  bool Paused() const
  {
    return paused;
  }

#ifdef NETFLIX_TV_AUDIO
  bool Muted() const
  {
    return muted;
  }

  void ToggleMute()
  {
    muted = !muted;
    SyncAudio();
  }
#endif

  void Pause(bool value)
  {
    if(!completed || value == paused) return;
    decoder.Pause(value);
    paused = value;
    if(paused)
    {
      stoppedAt = Clock::now();
      timer.Stop();
    }
    else
    {
      due += Clock::now() - stoppedAt;
      timer.Start();
    }
#ifdef NETFLIX_TV_AUDIO
    SyncAudio();
#endif
  }

private:
#ifdef NETFLIX_TV_AUDIO
  void SyncAudio()
  {
    if(completed && !automaticTrailer && texture && !paused && !muted) audio.Play(file, due);
    else audio.Stop();
  }

  TrailerAudio audio;
  bool         muted{Setting("NETFLIX_TV_AUDIO") == "0"};
#endif

  void Attach(Dali::Ui::View parent, float width, float height, float radius, bool preview)
  {
    screen = Dali::Ui::ImageView::New();
    screen.SetName(preview ? "preview" : automaticTrailer ? "detail-preview"
                                                          : "trailer");
    screen.SetPivot(Dali::Pivot::TOP_LEFT);
    screen.SetParentOrigin(Dali::ParentOrigin::TOP_LEFT);
    Resize(width, height);
    screen.SetCornerRadius(radius);
    screen.SetFittingMode(preview ? Dali::Ui::Image::FittingMode::OVER_FIT_KEEP_ASPECT_RATIO
                                  : Dali::Ui::Image::FittingMode::FIT_KEEP_ASPECT_RATIO);
    screen.SetReleasePolicy(Dali::Ui::Image::ReleasePolicy::DETACHED);
    parent.Add(screen);
    if(!timer)
    {
      timer = Dali::Timer::New(delay.count());
      timer.TickSignal().Connect(this, &VideoPlayer::Tick);
    }
  }

  bool Tick()
  {
    if(!screen || paused) return false;
    const auto now = Clock::now();
    if(!started)
    {
      if(now < due)
      {
        timer.SetInterval(std::chrono::ceil<std::chrono::milliseconds>(due - now).count(), true);
        return true;
      }
      decoder.Start(file);
      started = true;
      due     = now;
      timer.SetInterval(16, true);
      return true;
    }
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - due).count();
    if((!completed && ms >= 8000) || decoder.Finished())
    {
      auto       onEnd  = std::move(completed);
      const bool played = bool(texture);
      Stop();
      if(onEnd) onEnd(played);
      return false;
    }
    // Audio and video share the same clock. Do not replay a backlog after a UI stall.
    const int dropBefore = texture && completed ? static_cast<int>(ms) - 100 : 0;
    auto      frame      = decoder.Take(texture ? ms : std::numeric_limits<int>::max(), dropBefore);
    if(frame.pixels)
    {
      positionMs       = frame.ms;
      durationMs       = frame.durationMs;
      const bool first = !texture;
      if(first) due = now - std::chrono::milliseconds(frame.ms);
      const auto format = Dali::Pixel::RGBA8888;
      const bool resize = first || texture.GetWidth() != frame.width || texture.GetHeight() != frame.height;
      if(resize)
        texture = Dali::Texture::New(Dali::TextureType::TEXTURE_2D, format, frame.width, frame.height);
      auto data = Dali::PixelData::New(frame.pixels.release(), 4 * frame.width * frame.height,
                                       frame.width, frame.height, format, Dali::PixelData::DELETE_ARRAY);
      texture.Upload(data);
      if(resize) screen.SetResourceUrl(Dali::Ui::ImageUrl::New(texture));
#ifdef NETFLIX_TV_AUDIO
      if(first && completed) SyncAudio();
#endif
    }
    return true;
  }

  ClipDecoder               decoder;
  std::string               file;
  Dali::Timer               timer;
  Dali::Texture             texture;
  Dali::Ui::ImageView       screen;
  Clock::time_point         due, stoppedAt;
  int64_t                   positionMs{}, durationMs{};
  bool                      started{}, paused{}, automaticTrailer{};
  std::function<void(bool)> completed;
#endif
};
} // namespace NetflixTv
#endif // NETFLIX_TV_TIZEN
