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
  void add(const void* handle, double bytes, Layer layer);
  void summarize(Stats& out) const;

private:
  struct Entry
  {
    double bytes;
    Layer  layer;
  };
  std::unordered_map<const void*, Entry> textures;
};

void readProcessMemory(Stats& out);
void writeTabStats(std::ostream& out, const Stats& stats);
inline constexpr char tabColumns[] = ",keep_tabs,hidden_tabs,hidden_views,hidden_tab_mib,reused_tab_views";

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
  void start(const char* path, bool mock, bool tabTour);
  bool active() const
  {
    return output.is_open();
  }
  void beginStep() { begin = Clock::now(); }
  const char* key() const;
  const char* marker() const;
  Result      sample(const Stats& s, bool moving, int width, int height, bool matched, const TvDemo::TextureStats& textures, bool immediate);

private:
  using Clock = std::chrono::steady_clock;
  std::ofstream     output;
  Clock::time_point begin;
  size_t            step    = 0;
  bool              mock    = false;
  bool              tabTour = false;
  unsigned          samples = 0, stable = 0;
  double            readyMs = -1., peak = 0., peakRss = -1.;
};
} // namespace TvHome
