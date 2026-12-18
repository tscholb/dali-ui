// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <dali/public-api/object/weak-handle.h>
#include <dali/public-api/rendering/renderer.h>
#include <dali/public-api/rendering/texture-set.h>
#include <dali/public-api/rendering/texture.h>
#include <algorithm>
#include <cstdint>
#include <ostream>
#include <unordered_map>
#if !defined(TV_DEMO_STOCK_CORE) && __has_include(<dali/integration-api/texture-lifecycle-observer.h>)
#include <dali/integration-api/texture-lifecycle-observer.h>
#define TV_DEMO_TEXTURE_EVENTS 1
#endif

namespace TvDemo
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

template<class Visitor>
inline void VisitTextures(Dali::Actor actor, Visitor visit)
{
  for(unsigned r = 0; r < actor.GetRendererCount(); ++r)
  {
    auto renderer = actor.GetRendererAt(r);
    if(!renderer) continue;
    auto textures = renderer.GetTextures();
    if(!textures) continue;
    for(unsigned i = 0; i < textures.GetTextureCount(); ++i)
    {
      auto texture = textures.GetTexture(i);
      if(texture) visit(texture);
    }
  }
}

// Counts do not keep textures alive. Event mode tracks accepted DALi uploads,
// not driver completion. With stock Core, only objects seen by a scene sample
// are known; losing the last renderer is not evidence that a texture died.
struct TextureStats
{
  bool     events{};
  uint64_t live{}, peak{}, unknown{}, seen{}, released{}, uploads{};

  const char* Mode() const
  {
    return events ? "events" : "observed";
  }

  void Log(std::ostream& out) const
  {
    out << " tex_mode=" << Mode() << " tex_live_B=" << live << " tex_peak_B=" << peak
        << " tex_unknown=" << unknown << " tex_seen=" << seen << " tex_released=" << released
        << " tex_uploads=";
    if(events)
      out << uploads;
    else
      out << "na";
  }

  void Csv(std::ostream& out) const
  {
    out << ',' << Mode() << ',' << live << ',' << peak << ',' << unknown << ',' << seen << ',' << released << ',';
    if(events)
      out << uploads;
    else
      out << -1;
  }
};

class TextureTracker
#ifdef TV_DEMO_TEXTURE_EVENTS
: private Dali::Integration::TextureLifecycleObserver
#endif
{
public:
  void Start()
  {
    Stop();
    active = true;
#ifdef TV_DEMO_TEXTURE_EVENTS
    stats.events = StartObserving();
#endif
  }

  void Stop()
  {
#ifdef TV_DEMO_TEXTURE_EVENTS
    StopObserving();
#endif
    active = false;
    sizes.clear();
    handles.clear();
    stats = {};
  }

  TextureStats Read() const
  {
    return stats;
  }
  void ResetPeak()
  {
    stats.peak = stats.live;
  }

  // Prune before inserting any new objects: the allocator can reuse an address.
  void BeginSample()
  {
    if(!active || stats.events) return;
    for(auto it = handles.begin(); it != handles.end();)
    {
      auto texture = it->second.GetHandle();
      if(!texture)
      {
        Release(it->first);
        it = handles.erase(it);
      }
      else
      {
        Update(it->first, PayloadBytes(texture.GetPixelFormat(), texture.GetWidth(), texture.GetHeight()));
        ++it;
      }
    }
    stats.peak = std::max(stats.peak, stats.live);
  }

  // Include labels and auxiliary renderers in the fallback too. This does not
  // change Home's separate image and gradient budget.
  void ObserveTree(Dali::Actor actor)
  {
    if(!active || stats.events) return;
    VisitTextures(actor, [this](Dali::Texture& texture)
    { Observe(texture); });
    for(unsigned i = 0; i < actor.GetChildCount(); ++i) ObserveTree(actor.GetChildAt(i));
  }

  void Observe(Dali::Texture& texture)
  {
    if(!active || stats.events || !texture) return;
    const auto id = texture.GetObjectPtr();
    if(handles.try_emplace(id, texture).second)
      Update(id, PayloadBytes(texture.GetPixelFormat(), texture.GetWidth(), texture.GetHeight()));
    stats.peak = std::max(stats.peak, stats.live);
  }

private:
  void RemoveBytes(uint64_t bytes)
  {
    stats.live -= bytes;
    if(!bytes) --stats.unknown;
  }

  void Release(const void* id)
  {
    auto it = sizes.find(id);
    if(it == sizes.end()) return;
    RemoveBytes(it->second);
    sizes.erase(it);
    ++stats.released;
  }

  void Update(const void* id, uint64_t bytes)
  {
    auto [it, inserted] = sizes.try_emplace(id, bytes);
    if(inserted)
      ++stats.seen;
    else
    {
      RemoveBytes(it->second);
      it->second = bytes;
    }
    if(!bytes) ++stats.unknown;
    stats.live += bytes;
  }

#ifdef TV_DEMO_TEXTURE_EVENTS
  void OnTextureEvent(Event event, const void* id, Dali::TextureType::Type type,
                      Dali::Pixel::Format format, uint32_t width, uint32_t height) override
  {
    if(event == Event::DESTROYED)
    {
      Release(id);
      return;
    }
    if(event != Event::CREATED && !sizes.count(id)) return; // created before registration
    if(event == Event::UPLOAD_QUEUED) ++stats.uploads;
    Update(id, type == Dali::TextureType::TEXTURE_2D ? PayloadBytes(format, width, height) : 0);
    stats.peak = std::max(stats.peak, stats.live);
  }
#endif

  bool                                                             active{};
  TextureStats                                                     stats;
  std::unordered_map<const void*, uint64_t>                        sizes;
  std::unordered_map<const void*, Dali::WeakHandle<Dali::Texture>> handles;
};
} // namespace TvDemo
