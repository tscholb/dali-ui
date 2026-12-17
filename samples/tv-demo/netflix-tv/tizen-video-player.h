// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <dali-ui-foundation/public-api/views/video/video-view.h>
#include <dali/integration-api/debug.h>
#include <dali/public-api/adaptor-framework/timer.h>
#include <dali/public-api/adaptor-framework/window.h>
#include <player.h>
#include <algorithm>
#include <functional>
#include <utility>
#include "catalog.h"
#include "mmplayer-source.h"

namespace NetflixTv
{
// The VideoView owns the rendering target. The application owns one MMPlayer
// session at a time and keeps all control and UI transitions on the DALi thread.
class VideoPlayer : public Dali::ConnectionTracker
{
public:
  ~VideoPlayer() override { Stop(); }

  void Stop()
  {
    if(timer) timer.Stop();
    if(player)
    {
      player_state_e state{};
      player_get_state(player, &state);
      if(state == PLAYER_STATE_PLAYING || state == PLAYER_STATE_PAUSED) player_stop(player);
      if(screen) screen.ClearSource();
      if(preparing) player_unprepare(player);
      player_destroy(player);
      player = nullptr;
    }
    if(screen) screen.Unparent();
    screen.Reset();
    completed = {};
    file.clear();
    paused = preparing = started = automaticTrailer = false;
    elapsed = duration = resume = retries = 0;
  }

  void Arm(Dali::Ui::View parent, const std::string& clip, float width, float height, float radius)
  {
    Stop();
    if(!clip.empty()) Attach(parent, clip, width, height, radius);
  }

  void Play(Dali::Ui::View parent, const std::string& trailer, float width, float height, int startMs, std::function<void(bool)> onEnd, bool automatic = false)
  {
    Stop();
    completed        = std::move(onEnd);
    automaticTrailer = automatic;
    resume           = startMs;
    Attach(parent, trailer, width, height, 0.f);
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
    return started ? "playing" : "pending";
  }

  int PositionMs() const { return elapsed; }
  int Percent() const { return duration > 0 && elapsed > 0 ? std::clamp(elapsed * 100 / duration, 1, 99) : 0; }
  bool Paused() const { return paused; }

  void Pause(bool value)
  {
    if(!completed || paused == value) return;
    paused = value;
    if(!started) return;
    if(paused) screen.Pause();
    else screen.Play();
  }

#ifdef NETFLIX_TV_AUDIO
  bool Muted() const { return muted; }
  void ToggleMute()
  {
    muted = !muted;
    if(player && completed && !automaticTrailer) player_set_mute(player, muted);
  }
#endif

private:
  void Attach(Dali::Ui::View parent, const std::string& path, float width, float height, float radius)
  {
    file   = path;
    screen = Dali::Ui::VideoView::New();
    screen.SetName(completed ? (automaticTrailer ? "detail-preview" : "trailer") : "preview");
    screen.SetPivot(Dali::Pivot::TOP_LEFT);
    screen.SetParentOrigin(Dali::ParentOrigin::TOP_LEFT);
    screen.SetCornerRadius(radius);
    Resize(width, height);
    parent.Add(screen);
    timer = Dali::Timer::New(completed ? 16 : 850);
    timer.TickSignal().Connect(this, &VideoPlayer::Tick);
    timer.Start();
  }

  bool Open()
  {
    // MMPlayer can bind the underlay display only while IDLE. Attach() has
    // already added the view to the scene; SetSource must precede prepare.
    if(underlay && !Dali::Window::Get(screen))
    {
      DALI_LOG_ERROR("[NetflixVideo] UNDERLAY requires a VideoView attached to a window\n");
      return false;
    }
    if(player_create(&player) || player_set_uri(player, file.c_str())) return false;
    const char* mode = underlay ? "UNDERLAY" : "NATIVE_IMAGE";
    if(!screen.SetSource(MakeMmPlayerSource(static_cast<void*>(player), underlay)))
    {
      DALI_LOG_ERROR("[NetflixVideo] SetSource failed mode=%s\n", mode);
      return false;
    }
    DALI_LOG_RELEASE_INFO("[NetflixVideo] source mode=%s role=%s\n", mode, screen.GetName().CStr());
    // The DALi plugin registers its own completion callback. Poll state without
    // capturing the view in native callbacks that might outlive a focus change.
    preparing = player_prepare_async(player, [](void*) {}, nullptr) == PLAYER_ERROR_NONE;
    return preparing;
  }

  bool Finish(bool played)
  {
    auto end = std::move(completed);
    Stop();
    if(end) end(played);
    return false;
  }

  bool Tick()
  {
    if(paused) return true;
    if(!player)
    {
      if(!Open()) return Finish(false);
      timer.SetInterval(50, true);
      return true;
    }
    player_state_e state{};
    if(player_get_state(player, &state)) return Finish(false);
    if(!started)
    {
      if(++retries > 200) return Finish(false);
      if(state == PLAYER_STATE_IDLE) return true;
      if(state != PLAYER_STATE_READY) return Finish(false);
      player_get_duration(player, &duration);
      if(resume > 0)
      {
        const int position = std::exchange(resume, 0);
        if(!player_set_play_position(player, position, true, [](void*) {}, nullptr)) return true;
      }
      const bool silent = !completed || automaticTrailer || muted;
      if(player_set_mute(player, silent) && silent) return Finish(false);
      const int result = player_start(player);
      if(result == PLAYER_ERROR_INVALID_OPERATION) return true; // Async seek still pending.
      if(result != PLAYER_ERROR_NONE) return Finish(false);
      started = true;
      return true;
    }
    if(state == PLAYER_STATE_READY) return Finish(true);
    if(state == PLAYER_STATE_IDLE) return Finish(false);
    player_get_play_position(player, &elapsed);
    if(!completed && elapsed >= 8000) return Finish(true);
    return true;
  }

  const bool                underlay{Enabled("NETFLIX_TV_UNDERLAY")};
  player_h                  player{};
  Dali::Ui::VideoView       screen;
  Dali::Timer               timer;
  std::string               file;
  std::function<void(bool)> completed;
  int                       elapsed{}, duration{}, resume{}, retries{};
  bool                      preparing{}, started{}, paused{}, automaticTrailer{};
#ifdef NETFLIX_TV_AUDIO
  bool muted{Setting("NETFLIX_TV_AUDIO") == "0"};
#else
  static constexpr bool muted = true;
#endif
};
} // namespace NetflixTv
