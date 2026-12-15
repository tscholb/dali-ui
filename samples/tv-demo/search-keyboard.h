// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <algorithm>
#include <codecvt>
#include <locale>
#include <string>

namespace TvDemo
{
using std::string;

struct SearchKeyboard
{
  static constexpr int Columns = 7, LastKey = 33;
  int                  pos = 0, result = -1, layout = 0;
  std::u32string       input;
  string               query() const
  {
    return utf8(compose(input));
  }
  bool matches(const string& name) const
  {
    if(input.empty()) return true;
    const bool shortForm = std::all_of(input.begin(), input.end(), [](char32_t c)
    { return initials.find(c) != Text::npos; });
    auto       text      = std::wstring_convert<std::codecvt_utf8<char32_t>, char32_t>{}.from_bytes(name);
    return normalise(text, shortForm).find(normalise(compose(input), shortForm)) != Text::npos;
  }
  string keyLabel(int index) const
  {
    const char* tools[] = {"한글", "겹자모", "ABC", "123", "공백", "지우기", "초기화", "검색"};
    if(index < 26) return utf8(Text(1, layouts[layout].at(index)));
    return tools[index - 26];
  }
  void type(const string& k)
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

  // The caller handles the last (submit) key and result navigation.
  void activate()
  {
    if(pos < 0 || pos >= LastKey) return;
    if(pos < 26)
      type("Insert");
    else if(pos < 30)
      layout = pos - 26;
    else if(pos == 30)
      type("space");
    else if(pos == 31)
      type("BackSpace");
    else
      type("Delete");
  }

private:
  using Text                         = std::u32string;
  inline static const Text initials  = U"ㄱㄲㄴㄷㄸㄹㅁㅂㅃㅅㅆㅇㅈㅉㅊㅋㅌㅍㅎ";
  inline static const Text finals    = U" ㄱㄲㄳㄴㄵㄶㄷㄹㄺㄻㄼㄽㄾㄿㅀㅁㅂㅄㅅㅆㅇㅈㅊㅋㅌㅍㅎ";
  inline static const Text layouts[] = {
    U"ㄱㄴㄷㄹㅁㅂㅅㅇㅈㅊㅋㅌㅍㅎㅏㅑㅓㅕㅗㅛㅜㅠㅡㅣㅐㅔ",
    U"ㄲㄸㅃㅆㅉㅒㅖㅘㅙㅚㅝㅞㅟㅢㄳㄵㄶㄺㄻㄼㄽㄾㄿㅀㅄ.",
    U"ABCDEFGHIJKLMNOPQRSTUVWXYZ",
    U"1234567890+-./!?@#%&()_,*="};
  static string utf8(const Text& t)
  {
    return std::wstring_convert<std::codecvt_utf8<char32_t>, char32_t>{}.to_bytes(t);
  }
  static bool vowel(char32_t ch)
  {
    return ch >= U'ㅏ' && ch <= U'ㅣ';
  }
  // Keep the original keystrokes so deleting one jamo also undoes resyllabification.
  static Text compose(const Text& keys)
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
  static Text normalise(Text text, bool initialOnly)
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
};
} // namespace TvDemo
