// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <dali-ui-foundation/dali-ui-foundation.h>
#include <dali/integration-api/debug.h>
#include <algorithm>
#include <iostream>
#include <set>
#include <sstream>
#include "catalog.h"

namespace NetflixTv
{
// Count only static ImageViews. No texture or view handles survive a snapshot.
class ImageTrace : public Dali::ConnectionTracker
{
public:
  const bool skipImages{Enabled("NETFLIX_TV_NO_IMAGE")};
  const bool enabled{!skipImages && Setting("NETFLIX_TV_IMAGE_LOG") == "1"};

  void Bind(Dali::Ui::ImageView image, const std::string& path, int row, bool created = false)
  {
    if(skipImages) return;
    if(enabled)
    {
      if(created) image.ResourceReadySignal().Connect(this, &ImageTrace::Ready);
      requested.insert(path);
      std::ostringstream line;
      line << "event=SetResourceUrl requests=" << ++requests << " unique_requests=" << requested.size()
           << " row=" << row << " file=" << File(path);
      Write(line.str());
    }
    image.SetResourceUrl(path.c_str());
  }

  bool Snapshot(Dali::Actor root, int tab, int row, int column, bool moving, bool shelf)
  {
    if(!enabled || !root) return false;
    Counts counts;
    Inspect(root, counts);
    peak = std::max(peak, counts.textures.size());
    const auto pending = counts.views - counts.ready - counts.failed;
    std::ostringstream line;
    line << "event=" << (moving || pending ? "loading" : "settled")
         << " tab=" << tab << " row=" << row << " column=" << column
         << " requests=" << requests << " unique_requests=" << requested.size()
         << " ready_events=" << readyEvents << " unique_ready=" << completed.size() << " failures=" << failures
         << " views=" << counts.views << " ready_views=" << counts.ready << " pending=" << pending
         << " failed_views=" << counts.failed
         << " current_cards=" << (shelf ? counts.current : 0) << " next_cards=" << counts.next
         << " prefetch=" << counts.prefetch
         << " bound_textures=" << counts.textures.size() << " peak_bound=" << peak;
    Write(line.str());
    return moving || pending;
  }

private:
  struct Counts
  {
    size_t views{}, ready{}, failed{}, prefetch{}, current{}, next{};
    std::set<const void*> textures;
  };

  static std::string File(const std::string& path)
  {
    return path.substr(path.find_last_of('/') + 1);
  }

  static void Write(const std::string& line)
  {
#ifdef NETFLIX_TV_TIZEN
    DALI_LOG_RELEASE_INFO("[NetflixImage] %s\n", line.c_str());
#else
    std::clog << "[NetflixImage] " << line << '\n';
#endif
  }

  void Ready(Dali::Ui::View view)
  {
    auto image = Dali::Ui::ImageView::DownCast(view);
    const auto status = image.GetLoadingStatus();
    if(status == Dali::Ui::Visual::ResourceStatus::PREPARING) return;
    const std::string path = image.GetResourceUrl().CStr();
    const bool success = status == Dali::Ui::Visual::ResourceStatus::READY;
    if(success)
    {
      ++readyEvents;
      completed.insert(path);
    }
    else ++failures;
    std::ostringstream line;
    line << "event=" << (success ? "ready" : "failed") << " ready_events=" << readyEvents
         << " unique_ready=" << completed.size() << " failures=" << failures << " file=" << File(path);
    Write(line.str());
  }

  static void Inspect(Dali::Actor node, Counts& counts)
  {
    auto image = Dali::Ui::ImageView::DownCast(node);
    const auto name = node.GetName();
    if(name == "poster" || name == "selection" || name == "prefetch-current") ++counts.current;
    if(name == "peek" || name == "prefetch-next") ++counts.next;
    if(name == "prefetch-current" || name == "prefetch-next") ++counts.prefetch;
    if(image && name != "preview" && name != "detail-preview" && name != "trailer")
    {
      ++counts.views;
      const auto status = image.GetLoadingStatus();
      if(status == Dali::Ui::Visual::ResourceStatus::READY) ++counts.ready;
      if(status == Dali::Ui::Visual::ResourceStatus::FAILED) ++counts.failed;
      for(unsigned j = 0; j < image.GetRendererCount(); ++j)
      {
        auto renderer = image.GetRendererAt(j);
        if(!renderer) continue;
        auto textures = renderer.GetTextures();
        if(!textures) continue;
        for(unsigned i = 0; i < textures.GetTextureCount(); ++i)
        {
          auto texture = textures.GetTexture(i);
          if(texture) counts.textures.insert(texture.GetObjectPtr());
        }
      }
    }
    for(unsigned i = 0; i < node.GetChildCount(); ++i) Inspect(node.GetChildAt(i), counts);
  }

  std::set<std::string> requested, completed;
  size_t requests{}, readyEvents{}, failures{}, peak{};
};
} // namespace NetflixTv
