// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <codecvt>
#include <locale>
#include "home-hub.h"

namespace TvHome
{
namespace
{
using Text           = std::u32string;
const Text initials  = U"ㄱㄲㄴㄷㄸㄹㅁㅂㅃㅅㅆㅇㅈㅉㅊㅋㅌㅍㅎ";
const Text finals    = U" ㄱㄲㄳㄴㄵㄶㄷㄹㄺㄻㄼㄽㄾㄿㅀㅁㅂㅄㅅㅆㅇㅈㅊㅋㅌㅍㅎ";
const Text layouts[] = {
  U"ㄱㄴㄷㄹㅁㅂㅅㅇㅈㅊㅋㅌㅍㅎㅏㅑㅓㅕㅗㅛㅜㅠㅡㅣㅐㅔ",
  U"ㄲㄸㅃㅆㅉㅒㅖㅘㅙㅚㅝㅞㅟㅢㄳㄵㄶㄺㄻㄼㄽㄾㄿㅀㅄ.",
  U"ABCDEFGHIJKLMNOPQRSTUVWXYZ",
  U"1234567890+-./!?@#%&()_,*="};
string utf8(const Text& t)
{
  return std::wstring_convert<std::codecvt_utf8<char32_t>, char32_t>{}.to_bytes(t);
}
bool vowel(char32_t ch)
{
  return ch >= U'ㅏ' && ch <= U'ㅣ';
}
// Keep the original keystrokes so deleting one jamo also undoes resyllabification.
Text compose(const Text& keys)
{
  Text text;
  for(size_t i = 0; i < keys.size(); ++i)
  {
    auto initial = initials.find(keys[i]);
    if(initial == Text::npos || i + 1 >= keys.size() || !vowel(keys[i + 1]))
    {
      text += keys[i];
      continue;
    }
    int    medial = keys[++i] - U'ㅏ';
    size_t last   = 0;
    if(i + 1 < keys.size() && (i + 2 >= keys.size() || !vowel(keys[i + 2])))
    {
      auto j = finals.find(keys[i + 1]);
      if(j != Text::npos && j > 0)
      {
        last = j;
        ++i;
      }
    }
    text += static_cast<char32_t>(0xac00 + (initial * 21 + medial) * 28 + last);
  }
  return text;
}
Text normalise(Text text, bool initialOnly)
{
  Text result;
  for(auto ch : text)
  {
    if(ch == U' ') continue;
    if(ch >= U'a' && ch <= U'z') ch -= 32;
    if(ch >= 0xac00 && ch <= 0xd7a3)
    {
      const int offset = ch - 0xac00;
      result += initials[offset / 588];
      if(!initialOnly)
      {
        result += static_cast<char32_t>(U'ㅏ' + offset / 28 % 21);
        if(offset % 28) result += finals[offset % 28];
      }
    }
    else
      result += ch;
  }
  return result;
}
} // namespace
string Search::query() const
{
  return utf8(compose(input));
}
bool Search::matches(const string& name) const
{
  if(input.empty()) return true;
  const bool shortForm = std::all_of(input.begin(), input.end(), [](char32_t c)
  { return initials.find(c) != Text::npos; });
  auto       text      = std::wstring_convert<std::codecvt_utf8<char32_t>, char32_t>{}.from_bytes(name);
  return normalise(text, shortForm).find(normalise(compose(input), shortForm)) != Text::npos;
}
string Search::keyLabel(int index) const
{
  const char* tools[] = {"한글", "겹자모", "ABC", "123", "공백", "지우기", "초기화", "검색"};
  if(index < 26) return utf8(Text(1, layouts[layout].at(index)));
  return tools[index - 26];
}
void Search::type(const string& k)
{
  result = -1;
  if(k == "BackSpace")
  {
    if(!input.empty()) input.pop_back();
  }
  else if(k == "Delete")
    input.clear();
  else if(input.size() < 18)
  {
    if(k == "space")
      input += U' ';
    else if(k.size() == 1 && k[0] > 0)
      input += static_cast<char32_t>(k[0]);
    else if(k == "Insert")
      input += layouts[layout].at(pos);
  }
}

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
        openItem(found.id);
        playing = found.group == "채널";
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
  if(s.pos < 26)
    s.type("Insert");
  else if(s.pos < 30)
    s.layout = s.pos - 26;
  else if(s.pos == 30)
    s.type("space");
  else if(s.pos == 31)
    s.type("BackSpace");
  else
    s.type("Delete");
}
} // namespace TvHome
