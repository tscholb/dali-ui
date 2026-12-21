// SPDX-License-Identifier: Apache-2.0
#include "home-measurement.h"
#include "../texture-memory.h"
#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace TvHome
{
namespace
{
// Fixed names only. Never serialize arbitrary input, search queries, URLs or file names.
constexpr Step gameIntro[] = {
  {"F7", "game_welcome", "setupTitle0"},
  {"Return", "game_controller", "setupTitle1"},
  {"Return", "game_preference", "setupTitle2"},
};
// Enter through the tab so Escape returns to the same preview and focus.
constexpr Step gameCancel[] = {
  {"Home", "game_before", "promptBrand"},
  {"Up", "banner"},
  {"Up", "tabs", "promptBrand"},
  {"Right", "art", "artTitle"},
  {"Right", "live", "guideNote"},
  {"Right", "game_tab", "gameTint"},
  {"Return", "game_welcome", "setupTitle0"},
  {"Escape", "game_cancelled", "gameTint", Step::Timing::FirstSample},
  {"", "game_cancel_tab", "gameTint"},
  {"", "game_cancel_5s", "gameTint", Step::Timing::AfterFiveSeconds},
};
// Reopen from the same tab. Take the idle sample before any navigation
// can trigger extra work, then restore the original tab focus for comparison.
constexpr Step gameComplete[] = {
  {"Return", "game_reopen", "setupTitle0"},
  {"Return", "game_controller", "setupTitle1"},
  {"Right", "game_connect", "setupTitle1"},
  {"Return", "game_preference", "setupTitle2"},
  {"Right", "game_select", "setupTitle2"},
  {"Return", "game_closed", "gameTint", Step::Timing::FirstSample},
  {"", "game_enter", "gameTint"},
  {"", "game_enter_5s", "gameTint", Step::Timing::AfterFiveSeconds},
  {"Up", "game_banner", "gameTint"},
  {"Up", "game_return_tab", "gameTint"},
};
constexpr Step gameVisits[] = {
  {"Home", "game_exit", "promptBrand"},
  {"F7", "game_reentry", "gameTint"},
  {"Right", "game_card", "gameTint"},
  {"Return", "game_detail", "gamePreview"},
  {"Right", "game_preview_button", "gamePreview"},
  {"Return", "game_preview", "fullPicture"},
  {"Escape", "game_card_back", "gameTint"},
  {"Down", "game_devices", "gameTint"},
  {"Return", "game_settings", "optionFocus"},
  {"Escape", "game_settings_back", "gameTint"},
  {"Home", "final_home", "promptBrand"},
};
constexpr Step mainRoute[] = {
  {"Home", "home", "banner"},
  {"F3", "guide", "guideBase"},
  {"Down", "guide_next"},
  {"Up", "guide_previous"},
  {"Escape", "guide_back", "banner"},
  {"F3", "guide_reopen", "guideBase"},
  {"Return", "live", "fullBody"},
  {"Escape", "live_back", "guideBase"},
  {"Escape", "live_home", "banner"},
  {"Down", "apps_strip", "promptBrand"},
  {"Down", "prompts", "promptBrand"},
  {"Down", "shelf"},
  {"Right", "shelf_next"},
  {"Home", "shelf_home"},
  {"Up", "banner"},
  {"Up", "tabs"},
  {"Right", "art_tab"},
  {"Return", "art_card", "artTitle"},
  {"Return", "art_details", "artDetailBase"},
  {"Return", "art_view", "matTip"},
  {"Escape", "art_back"},
  {"Home", "art_home"},
  {"Up", "banner"},
  {"Up", "tabs"},
  {"Left", "quick_preview"},
  {"Return", "quick", "multiQuick"},
  {"Return", "all_settings", "settingsSearch"},
  {"Home", "settings_home"},
  {"Up", "banner"},
  {"Up", "tabs"},
  {"Left", "quick_preview"},
  {"Return", "quick", "multiQuick"},
  {"Right", "game_mode_tile"},
  {"Return", "game_mode", "adjustTitle"},
  {"Down", "game_mode_on"},
  {"Return", "game_mode_back"},
  {"Home", "game_setup_home"},
  {"Up", "banner"},
  {"Up", "tabs"},
  {"Left", "quick_preview"},
  {"Left", "devices_tab"},
  {"Return", "devices"},
  {"Down", "console_tile"},
  {"Return", "hdmi", "signal"},
  {"F6", "game_bar", "barPanel"},
  {"Right", "game_bar_audio"},
  {"Escape", "game_bar_back", "sourceMessage"},
  {"Escape", "hdmi_back"},
  {"Down", "usb_tile"},
  {"Return", "usb_grid", "usbHeading"},
  {"Return", "usb_photo", "usbPreview"},
  {"Escape", "usb_back", "usbHeading"},
  {"Home", "usb_home"},
  {"F5", "multi_pick", "mvPrompt"},
  {"Right", "multi_console"},
  {"Return", "multi_split", "mv1Image"},
  {"Return", "multi_tools"},
  {"Right", "multi_pip_button"},
  {"Return", "multi_pip", "mvTool4Label"},
  {"Escape", "multi_watch"},
  {"Escape", "multi_home"},
  {"F3", "guide_after_usb", "guideBase"},
  {"Escape", "final_home", "banner"},
};

// Two passes expose both the cost of first visits and any growth on reuse.
constexpr Step tabRoute[] = {
  {"Home", "home", "banner"},
  {"Up", "banner"},
  {"Up", "tabs", "promptBrand"},
  {"Right", "art", "artTitle"},
  {"Right", "live", "guideNote"},
  {"Right", "game", "gameTint"},
  {"Right", "daily", "promoPhoto"},
  {"Right", "apps", "storeHero"},
  {"Left", "daily_back", "promoPhoto"},
  {"Left", "game_back", "gameTint"},
  {"Left", "live_back", "guideNote"},
  {"Left", "art_back", "artTitle"},
  {"Left", "home_back", "promptBrand"},
  {"Right", "art_again", "artTitle"},
  {"Right", "live_again", "guideNote"},
  {"Right", "game_again", "gameTint"},
  {"Right", "daily_again", "promoPhoto"},
  {"Right", "apps_again", "storeHero"},
  {"Left", "daily_return", "promoPhoto"},
  {"Left", "game_return", "gameTint"},
  {"Left", "live_return", "guideNote"},
  {"Left", "art_return", "artTitle"},
  {"Left", "final_home", "promptBrand"},
};

double field(const string& line)
{
  std::istringstream input(line);
  string             name, unit;
  double             kib;
  if(input >> name >> kib >> unit && unit == "kB" && kib >= 0.) return kib / 1024.;
  return -1.;
}

// Reading smaps_rollup can be costly. Only do it once at the end of a checkpoint.
double pssMiB()
{
  std::ifstream file("/proc/self/smaps_rollup");
  string        line;
  while(std::getline(file, line))
    if(line.rfind("Pss:", 0) == 0) return field(line);
  return -1.;
}
} // namespace

void readProcessMemory(Stats& out)
{
  std::ifstream file("/proc/self/status");
  string        line;
  while(std::getline(file, line))
  {
    if(line.rfind("VmRSS:", 0) == 0) out.rssMiB = field(line);
    if(line.rfind("VmHWM:", 0) == 0) out.hwmMiB = field(line);
    if(out.rssMiB >= 0 && out.hwmMiB >= 0) break;
  }
}

void TextureBudget::add(const void* handle, double bytes, Layer layer, GamePart part)
{
  auto [it, inserted] = textures.try_emplace(handle, Entry{bytes, layer, part, part == GamePart::SetupArt});
  if(part == GamePart::SetupArt) it->second.setupArt = true;
  if(!inserted && it->second.layer != layer) it->second.layer = Layer::Shared;
  if(!inserted && it->second.part != part) it->second.part = GamePart::Shared;
}

void TextureBudget::summarize(Stats& out) const
{
  out.textures = int(textures.size());
  for(const auto& pair : textures)
  {
    const auto&  entry = pair.second;
    const double mib   = entry.bytes / 1048576.;
    out.pixelMiB += mib;
    if(entry.setupArt)
    {
      ++out.gameArtTextures;
      out.gameArtBoundMiB += mib;
    }
    // This is a second partition, not extra bytes to add to the layer totals.
    switch(entry.part)
    {
      case GamePart::SetupArt: out.gameSetupMiB += mib; break;
      case GamePart::Backdrop: out.gameBackdropMiB += mib; break;
      case GamePart::Cards: out.gameCardsMiB += mib; break;
      case GamePart::Devices: out.gameDevicesMiB += mib; break;
      case GamePart::Shared: out.gameSharedMiB += mib; break;
      case GamePart::None: break;
    }
    switch(entry.layer)
    {
      case Layer::Front:
        out.frontMiB += mib;
        break;
      case Layer::Covered:
        out.coveredMiB += mib;
        break;
      case Layer::Prefetch:
        out.prefetchMiB += mib;
        break;
      case Layer::Retiring:
        out.retiringMiB += mib;
        break;
      case Layer::LoadAll:
        out.loadAllMiB += mib;
        break;
      case Layer::HiddenTab:
        out.hiddenTabMiB += mib;
        break;
      case Layer::Shared:
        out.sharedMiB += mib;
        break;
    }
  }
}

void writeTabStats(std::ostream& out, const Stats& stats)
{
  out << ',' << stats.keepTabs << ',' << stats.hiddenTabs << ',' << stats.hiddenViews
      << ',' << stats.hiddenTabMiB << ',' << stats.reusedTabViews
      << ',' << stats.gameEntry << ',' << stats.gamePhase << ',' << stats.gameSetupMiB << ',' << stats.gameBackdropMiB
      << ',' << stats.gameCardsMiB << ',' << stats.gameDevicesMiB << ',' << stats.gameSharedMiB << ',' << stats.gameArtBoundMiB
      << ',' << stats.gameLayers << ',' << stats.generatedLayers << ',' << stats.gameArtTextures << ',' << stats.gameShared << ',' << stats.gameBlur
      << ',' << stats.gameWindowW << ',' << stats.gameWindowH << ',' << stats.offscreenTextures << ',' << stats.offscreenMiB
      << ',' << stats.gameRetiredLive << ',' << stats.gameWindowClosing
      << ',' << stats.gameRetiredArtMiB << ',' << stats.gameReusedArtMiB << ',' << stats.gameRetiredBlurMiB << ',' << stats.gameRetiredWindow;
}

void Measurement::start(const char* path, bool isMock, bool tabs, const string& gaming, bool includeSetup)
{
  mock = isMock;
  if(gaming != "0" && gaming != "1" && gaming != "cancel" && gaming != "cycle") throw std::runtime_error("Invalid TV_HOME_MEASURE_GAMING");
  if(tabs && gaming != "0") throw std::runtime_error("Choose one measurement route");
  if(gaming == "cancel" || gaming == "cycle")
  {
    if(!includeSetup) throw std::runtime_error("Gaming cancellation requires a setup screen");
    route.assign(std::begin(gameCancel), std::end(gameCancel));
    if(gaming == "cycle") route.insert(route.end(), std::begin(gameComplete), std::end(gameComplete));
    route.push_back({"Home", "final_home", "promptBrand"});
  }
  else if(gaming == "1")
  {
    route.push_back({"Home", "game_before", "promptBrand"});
    if(includeSetup)
    {
      route.insert(route.end(), std::begin(gameIntro), std::end(gameIntro));
      route.push_back({"Return", "game_closed", "gameTint", Step::Timing::FirstSample});
      route.push_back({"", "game_enter", "gameTint"});
      route.push_back({"", "game_enter_5s", "gameTint", Step::Timing::AfterFiveSeconds});
    }
    else route.push_back({"F7", "game_enter", "gameTint"});
    route.insert(route.end(), std::begin(gameVisits), std::end(gameVisits));
  }
  else if(tabs)
    route.assign(std::begin(tabRoute), std::end(tabRoute));
  else
    route.assign(std::begin(mainRoute), std::end(mainRoute));
  output.open(path);
  if(!output) throw std::runtime_error("Cannot open measurement CSV");
  output << "runtime,width,height,step,checkpoint,key,status,samples,elapsed_ms,ready_observed_ms,"
            "ready,views,pending,failed,covered_images,prefetched,retiring,texture_handles,"
            "pixel_mib,peak_pixel_mib,front_mib,covered_mib,shared_mib,prefetch_mib,retiring_mib,all_mib,"
            "rss_mib,peak_rss_mib,vm_hwm_mib,pss_mib,release,tex_mode,tex_live_B,tex_peak_B,tex_unknown,tex_seen,tex_released,tex_uploads"
         << tabColumns << '\n'
         << std::fixed << std::setprecision(6);
  begin = Clock::now();
}

void Measurement::beginStep()
{
  // An empty key continues sampling the previous action without re-rendering.
  if(!*key()) return;
  begin = Clock::now();
  framesSinceKey = 0;
  readyMs = -1.;
}

const char* Measurement::key() const
{
  return route.at(step).key;
}

const char* Measurement::marker() const
{
  return route.at(step).marker;
}

Measurement::Result Measurement::sample(const Stats& s, bool moving, int width, int height, bool matched, const TvDemo::TextureStats& textures, bool immediate)
{
  const double ms = std::chrono::duration<double, std::milli>(Clock::now() - begin).count();
  const auto& current = route.at(step);
  ++framesSinceKey;
  ++samples;
  peak             = std::max(peak, s.pixelMiB);
  peakRss          = std::max(peakRss, s.rssMiB);
  const bool ready = s.total > 0 && s.ready == s.total && (!s.gameBlur || s.offscreenTextures > 0);
  if(ready && readyMs < 0.) readyMs = ms;
  stable = ready && !moving && !s.retiring && !s.gameWindowClosing ? stable + 1 : 0;
  // Live and simulated clocks advance at different rates. Require a quiet tail in both.
  const bool first = current.timing == Step::Timing::FirstSample;
  const bool delayed = current.timing == Step::Timing::AfterFiveSeconds;
  const bool elapsed = delayed ? (mock ? framesSinceKey * 16 >= 5000 : ms >= 5000.) : (mock ? samples >= 12 : ms >= 750.);
  const bool settled = stable >= 4 && elapsed;
  if(!first && !settled && !s.failed && ms < 15000.) return Result::Wait;
  const char* status = first ? "snapshot" : settled ? "settled" : "timeout";
  if(!matched) status = "wrong_screen";
  if(s.failed) status = "failed";
  output << (mock ? "mock" : "window") << ',' << width << ',' << height << ',' << step
         << ',' << current.point << ',' << current.key << ',' << status << ',' << samples << ',' << ms << ',' << readyMs
         << ',' << s.ready << ',' << s.total << ',' << s.pending << ',' << s.failed << ',' << s.coveredImages
         << ',' << s.prefetched << ',' << s.retiring << ',' << s.textures << ',' << s.pixelMiB << ',' << peak
         << ',' << s.frontMiB << ',' << s.coveredMiB << ',' << s.sharedMiB << ',' << s.prefetchMiB << ',' << s.retiringMiB
         << ',' << s.loadAllMiB << ',' << s.rssMiB << ',' << peakRss << ',' << s.hwmMiB << ',' << pssMiB()
         << ',' << (immediate ? "immediate" : "after_scroll");
  textures.Csv(output);
  writeTabStats(output, s);
  output << std::endl;
  if(!output || (!first && !settled) || s.failed || !matched)
  {
    std::cerr << "Measurement failed at " << current.point << ": " << (output ? status : "write error") << '\n';
    return Result::Error;
  }
  if(++step == route.size())
  {
    std::cout << "PASS: " << step << " measured checkpoints (" << (mock ? "mock" : "window") << ")\n";
    return Result::Done;
  }
  peakRss           = -1.;
  peak              = 0.;
  stable = samples = 0;
  return Result::Next;
}
} // namespace TvHome
