// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <chrono>
#include <fstream>
#include <unordered_map>
#include "home-model.h"

namespace TvDemo { struct TextureStats; }

namespace TvHome
{
// A texture handle may occur in several layers, or several times in one layer.
enum class Layer
{
  Front,
  Covered,
  Prefetch,
  Retiring,
  LoadAll,
  HiddenTab,
  Shared
};
class TextureBudget
{
public:
  void add(const void* handle, double bytes, Layer layer, GamePart part = GamePart::None);
  bool contains(const void* handle) const { return textures.count(handle) != 0; }
  void summarize(Stats& out) const;

private:
  struct Entry
  {
    double bytes;
    Layer  layer;
    GamePart part;
    bool setupArt;
  };
  std::unordered_map<const void*, Entry> textures;
};

void readProcessMemory(Stats& out);
void writeTabStats(std::ostream& out, const Stats& stats);
inline constexpr char tabColumns[] = ",keep_tabs,hidden_tabs,hidden_views,hidden_tab_mib,reused_tab_views"
                                     ",game_entry,game_phase,game_setup_mib,game_backdrop_mib,game_cards_mib,game_devices_mib,game_shared_mib,game_art_bound_mib"
                                     ",game_layers,game_generated_layers,game_art_textures,game_shared,game_blur,game_window_w,game_window_h,offscreen_textures,offscreen_mib"
                                     ",game_retired_live,game_window_closing,game_retired_art_mib,game_reused_art_mib,game_retired_blur_mib,game_retired_window";

struct Step
{
  enum class Timing { Settled, FirstSample, AfterFiveSeconds };
  const char* key;
  const char* point;
  const char* marker = nullptr;
  Timing timing = Timing::Settled;
};

class Measurement
{
public:
  enum class Result
  {
    Wait,
    Next,
    Done,
    Error
  };
  void start(const char* path, bool mock, bool tabs, const string& gaming, bool includeSetup);
  bool active() const
  {
    return output.is_open();
  }
  void beginStep();
  const char* key() const;
  const char* marker() const;
  const char* checkpoint() const { return route.at(step).point; }
  Result      sample(const Stats& s, bool moving, int width, int height, bool matched, const TvDemo::TextureStats& textures, bool immediate);

private:
  using Clock = std::chrono::steady_clock;
  std::ofstream     output;
  Clock::time_point begin;
  size_t            step    = 0;
  bool              mock    = false;
  std::vector<Step> route;
  unsigned          samples = 0, stable = 0;
  unsigned          framesSinceKey = 0;
  double            readyMs = -1., peak = 0., peakRss = -1.;
};
} // namespace TvHome
