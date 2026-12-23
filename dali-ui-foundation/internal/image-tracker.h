// SPDX-License-Identifier: Apache-2.0
#ifndef DALI_UI_INTERNAL_IMAGE_TRACKER_H
#define DALI_UI_INTERNAL_IMAGE_TRACKER_H

#include <dali-ui-foundation/internal/visuals/visual-url.h>
#include <dali/integration-api/debug.h>
#include <cstdlib>
#include <string_view>

namespace DALI_NAMESPACE::Ui::Internal::ImageTracker
{
// Event-thread diagnostics. Keep no view, buffer or texture handles.
inline bool Enabled()
{
  static const bool enabled = []
  {
    const char* value = std::getenv("DALI_IMAGE_TRACKER");
    return value && std::string_view(value) == "1";
  }();
  return enabled;
}

// Reproducible join key for an explicit file mapping or local HAR. Never log
// the full path, server authority, query, fragment or encoded image content.
inline unsigned long long Key(std::string_view url)
{
  unsigned long long key = 14695981039346656037ULL;
  for(unsigned char byte : url)
  {
    key = (key ^ byte) * 1099511628211ULL;
  }
  return key;
}

inline bool InlineData(std::string_view url)
{
  return url.substr(0, 5) == "data:" || url.substr(0, 5) == "blob:";
}

inline std::string Label(const VisualUrl& url)
{
  std::string_view path(url.GetUrl());
  if(InlineData(path))
  {
    return "-";
  }
  path = path.substr(0, path.find_first_of("?#"));
  if(url.GetProtocolType() == VisualUrl::REMOTE)
  {
    const auto slash = path.find('/', path.find("://") + 3u);
    if(slash == path.npos)
    {
      return "-";
    }
    path.remove_prefix(slash);
  }
  path.remove_prefix(path.find_last_of("/\\") + 1u);
  if(path.empty() || path.size() > 128u)
  {
    return "-";
  }
  std::string    name;
  constexpr char hex[] = "0123456789ABCDEF";
  for(unsigned char ch : path)
  {
    if((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '-' || ch == '.' || ch == '_')
    {
      name.push_back(ch);
    }
    else
    {
      name.push_back('%');
      name.push_back(hex[ch >> 4]);
      name.push_back(hex[ch & 15]);
    }
  }
  return name;
}

inline const char* Source(const VisualUrl& url)
{
  if(InlineData(url.GetUrl()))
  {
    return "buffer";
  }
  switch(url.GetProtocolType())
  {
    case VisualUrl::LOCAL:
      return "local";
    case VisualUrl::REMOTE:
      return "server";
    case VisualUrl::BUFFER:
      return "buffer";
    case VisualUrl::TEXTURE:
      return "external";
  }
  return "unknown";
}
} // namespace DALI_NAMESPACE::Ui::Internal::ImageTracker
#endif
