// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include "home-hub.h"

namespace TvHome
{
void Model::searchKey(const string& k, bool ok, bool back)
{
  auto&      s          = search;
  const bool inSettings = panel == Panel::Settings;
  const auto results    = options();
  const int  count      = int(results.size());
  if(inSettings && k == "Delete" && s.result >= 0 && s.input.empty() && !settings.history.empty())
  {
    settings.history.erase(settings.history.begin() + s.result);
    s.result = std::min(s.result, int(settings.history.size()) - 1);
    return;
  }
  if((k == "BackSpace" && !s.input.empty()) || k == "Delete" || k.size() == 1)
  {
    s.type(k);
    return;
  }
  if(back)
  {
    if(s.result >= 0)
      s.result = -1;
    else if(inSettings)
      settings.page = SettingsPage::All;
    else
      open(Panel::None);
    return;
  }
  if(s.result >= 0)
  {
    if(k == "Right" || k == "F2")
      s.result = -1;
    else if(ok)
    {
      const auto& found = results.at(s.result);
      if(inSettings)
      {
        auto& recent = settings.history;
        recent.erase(std::remove(recent.begin(), recent.end(), found.id), recent.end());
        recent.insert(recent.begin(), found.id);
        if(s.input.empty()) s.result = 0;
        settings.edit(found.id);
      }
      else
      {
        if(found.group == "채널") playBroadcast(found.id);
        else openItem(found.id);
      }
    }
    else
      s.result = std::clamp(s.result + (k == "Down") - (k == "Up"), 0, count - 1);
    return;
  }
  const int x = s.pos % Search::Columns;
  if(k == "Tab" || k == "F2" || (ok && s.pos == Search::LastKey) || (k == "Left" && !x) ||
     (k == "Right" && (x == Search::Columns - 1 || s.pos == Search::LastKey)))
  {
    if(count) s.result = 0;
    return;
  }
  if(k == "Left") --s.pos;
  if(k == "Right") ++s.pos;
  if(k == "Up" && s.pos >= Search::Columns) s.pos -= Search::Columns;
  if(k == "Down") s.pos = std::min(Search::LastKey, s.pos + Search::Columns);
  if(!ok) return;
  s.activate();
}
} // namespace TvHome
