// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "../search-keyboard.h"
#include "catalog.h"

#include <algorithm>
#include <vector>

namespace NetflixTv
{
// Keep the editor and results independent of the carousel. A detail page can
// temporarily cover the grid without changing its query, scroll or focus.
struct SearchPanel
{
  using Keyboard               = TvDemo::SearchKeyboard;
  static constexpr int columns = 4;
  enum Action
  {
    STAY,
    MENU,
    OPEN
  };

  Keyboard                 keys;
  int                      categoryCursor{-1}, filter{0};
  std::vector<std::string> categories;
  std::vector<int>         results;

  static std::string Genre(const Artwork& item)
  {
    const auto end  = item.info.find("·");
    auto       name = item.info.substr(0, end);
    name.resize(name.find_last_not_of(" ") + 1);
    return name;
  }

  explicit SearchPanel(const Catalog& catalog)
  {
    categories.emplace_back("전체 장르");
    for(const auto& item : catalog.items)
    {
      auto name = Genre(item);
      if(!name.empty() && std::find(categories.begin(), categories.end(), name) == categories.end())
        categories.push_back(name);
    }
    Update(catalog);
  }

  void Update(const Catalog& catalog)
  {
    results.clear();
    keys.result = -1;
    for(size_t i = 0; i < catalog.items.size(); ++i)
    {
      const auto& item  = catalog.items[i];
      const auto  genre = Genre(item);
      if((!filter || genre == categories[filter]) && (keys.matches(item.name) || keys.matches(genre)))
        results.push_back(static_cast<int>(i));
    }
  }

  Action Key(const Catalog& catalog, const std::string& key, bool enter, bool back)
  {
    int&      pos    = keys.pos;
    int&      result = keys.result;
    const int count  = static_cast<int>(results.size());
    if(key.size() == 1 || key == "Delete" || (key == "BackSpace" && result < 0 && !keys.input.empty()))
    {
      categoryCursor = -1;
      keys.type(key);
      if(key == "Delete") filter = 0;
      Update(catalog);
    }
    else if(back)
    {
      if(result >= 0)
        result = -1;
      else if(categoryCursor >= 0)
        categoryCursor = -1;
      else
        return MENU;
    }
    else if(result >= 0)
    {
      if(enter) return OPEN;
      if(key == "Left")
        result = result % columns ? result - 1 : -1;
      else if(key == "Right" && result % columns < columns - 1 && result + 1 < count)
        ++result;
      else if(key == "Down" && (result / columns + 1) * columns < count)
        result = std::min(result + columns, count - 1);
      else if(key == "Up")
      {
        if(result < columns) return MENU;
        result -= columns;
      }
      else if(key == "Tab")
        result = -1;
    }
    else if(key == "Tab" || (key == "Right" && (categoryCursor >= 0 || pos % Keyboard::Columns == Keyboard::Columns - 1 || pos == Keyboard::LastKey)))
    {
      if(count) result = 0;
    }
    else if(categoryCursor >= 0)
    {
      if(key == "Up")
        --categoryCursor;
      else if(key == "Down")
        categoryCursor = std::min(categoryCursor + 1, static_cast<int>(categories.size()) - 1);
      else if(enter)
      {
        filter = categoryCursor;
        Update(catalog);
        if(!results.empty()) result = 0;
      }
    }
    else if(enter)
    {
      if(pos == Keyboard::LastKey)
      {
        if(count) result = 0;
      }
      else
      {
        keys.activate();
        if(pos == 32) filter = 0;
        Update(catalog);
      }
    }
    else if(key == "Left" && pos % Keyboard::Columns)
      --pos;
    else if(key == "Right")
      ++pos;
    else if(key == "Up")
    {
      if(pos < Keyboard::Columns) return MENU;
      pos -= Keyboard::Columns;
    }
    else if(key == "Down")
    {
      if(pos / Keyboard::Columns == Keyboard::LastKey / Keyboard::Columns)
        categoryCursor = filter;
      else
        pos = std::min(Keyboard::LastKey, pos + Keyboard::Columns);
    }
    return STAY;
  }
};
} // namespace NetflixTv
