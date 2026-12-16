// SPDX-License-Identifier: Apache-2.0
#include "home-screen.h"

namespace TvHome
{
namespace
{
using Page = Profiles::Page;
string displayName(const std::u32string& raw)
{
  Search input;
  input.input = raw;
  return input.query();
}
} // namespace

string Member::label() const
{
  return displayName(name);
}

Profiles::Profiles()
{
  members.emplace_back().name = U"NOVA";
  guest.name                  = U"게스트";
  guest.avatar                = AvatarCount - 1;
  guest.signedIn              = false;
}

void Profiles::reset()
{
  page  = Page::Choose;
  index = std::max(active, 0);
  row = shortcut = 0;
  error.clear();
}

void Profiles::beginEdit()
{
  page  = Page::Edit;
  field = 0;
  error.clear();
  if(adding())
  {
    draft = U"프로필 ";
    draft += char32_t(U'1' + index);
    avatar = index;
  }
  else
  {
    draft  = members[index].name;
    avatar = members[index].avatar;
  }
}

bool Profiles::validName(const std::u32string& name)
{
  const auto value = displayName(name);
  error.clear();
  if(name.empty() || name.front() == U' ' || name.back() == U' ')
    error = "앞뒤 공백 없이 이름을 입력하세요.";
  else if(std::count_if(value.begin(), value.end(), [](unsigned char c)
  { return (c & 0xc0) != 0x80; }) > 10)
    error = "이름은 10자까지 입력할 수 있어요.";
  else if(value == guest.label())
    error = "게스트는 사용할 수 없는 이름이에요.";
  else
    for(int i = 0; i < int(members.size()); ++i)
      if(i != index && value == members[i].label()) error = "이미 사용 중인 이름이에요.";
  return error.empty();
}

void Model::profileKey(const string& k, bool ok, bool back)
{
  auto&     p  = profiles;
  const int dx = (k == "Right") - (k == "Left");
  const int dy = (k == "Down") - (k == "Up");
  if(p.page == Page::Name)
  {
    auto& s = p.keyboard;
    p.error.clear();
    if((k == "BackSpace" && !s.input.empty()) || k == "Delete" || k.size() == 1)
      s.type(k);
    else if(back)
      p.page = Page::Edit;
    else if(k == "F2" || (ok && s.pos == Search::LastKey))
    {
      if(!p.validName(s.input)) return;
      p.draft = s.input;
      p.page  = Page::Edit;
      p.field = 2;
    }
    else if(ok)
      s.activate();
    else if(dx && s.pos % Search::Columns + dx >= 0 && s.pos % Search::Columns + dx < Search::Columns)
      s.pos = std::min(Search::LastKey, s.pos + dx);
    else if(dy && s.pos + dy * Search::Columns >= 0)
      s.pos = std::min(Search::LastKey, s.pos + dy * Search::Columns);
    return;
  }
  if(p.page == Page::Login || p.page == Page::Logout)
  {
    if(dx) p.cancel = dx > 0;
    if(back || (ok && p.cancel))
      p.page = p.page == Page::Login ? Page::Choose : Page::Edit;
    else if(ok)
    {
      const bool login            = p.page == Page::Login;
      p.members[p.index].signedIn = login;
      if(login)
        p.active = p.index;
      else if(p.active == p.index)
        p.active = -1;
      p.page = Page::Choose;
      p.row  = 0;
    }
    return;
  }
  if(p.page == Page::Edit)
  {
    if(back)
    {
      p.page = Page::Choose;
      return;
    }
    p.field = std::clamp(p.field + dy, 0, p.adding() ? 2 : 3);
    if(p.field == 1)
      p.avatar = (p.avatar + dx + Profiles::AvatarCount) % Profiles::AvatarCount;
    if(!ok) return;
    if(p.field == 0)
    {
      p.keyboard       = Search{};
      p.keyboard.input = p.draft;
      p.page           = Page::Name;
      p.error.clear();
    }
    else if(p.field == 1)
      p.field = 2;
    else if(p.field == 2)
    {
      if(!p.validName(p.draft)) return;
      if(p.adding())
      {
        p.members.emplace_back();
        p.active = p.index;
      }
      auto& member  = p.members[p.index];
      member.name   = p.draft;
      member.avatar = p.avatar;
      p.page        = Page::Choose;
      p.row         = 0;
    }
    else
    {
      p.page   = Page::Logout;
      p.cancel = false;
    }
    return;
  }
  if(back)
  {
    open(Panel::None);
    return;
  }
  if(dy)
  {
    p.row = std::clamp(p.row + dy, 0, 2);
    if(p.row == 1 && (p.adding() || !p.members[p.index].signedIn)) p.row += dy;
    return;
  }
  if(p.row == 2)
  {
    p.shortcut = std::clamp(p.shortcut + dx, 0, 2);
    if(!ok) return;
    if(p.shortcut == 0)
    {
      open(Panel::Saved);
      p.fromSaved = true;
    }
    else if(p.shortcut == 1)
    {
      selectTab(ForYou);
      open(Panel::None);
      row = Shortcuts;
      col = 0;
      beginAppEdit(false);
    }
    else
      help = true;
    return;
  }
  p.index = std::clamp(p.index + dx, 0, std::min(int(p.members.size()), Profiles::Limit - 1));
  if(p.adding() || !p.members[p.index].signedIn) p.row = 0;
  if(!ok) return;
  if(p.adding() || p.row == 1)
    p.beginEdit();
  else if(!p.members[p.index].signedIn)
  {
    p.page   = Page::Login;
    p.cancel = false;
  }
  else
  {
    p.active = p.index;
    open(Panel::None);
  }
}

void Screen::avatar(const string& key, int style, float x, float y, float size)
{
  if(!style)
  {
    image(key, "ui/user.png", x, y, size, size, size / 2);
    return;
  }
  constexpr unsigned    colors[] = {0, 0x4265d4, 0x097b72, 0xae4260, 0x824acf, 0x47536b};
  constexpr const char* icons[]  = {"", "game", "art", "heart", "music", "home"};
  static_assert(std::size(icons) == Profiles::AvatarCount && std::size(colors) == Profiles::AvatarCount);
  box(key + "Circle", x, y, size, size, colors[style], size / 2);
  icon(key, icons[style], x + .23f * size, y + .23f * size, .54f * size);
}

void Screen::profilePanel()
{
  const auto& p = m.profiles;
  box("profileShade", 0, 0, 1920, 1080, 0x050a15, 0, .92f);
  if(p.page == Page::Name)
  {
    text("nameTitle", 510, 115, 900, 85, "프로필 이름", 44, white, true, true);
    box("nameBox", 580, 237, 760, 86, 0x20344e, 20);
    text("nameValue", 605, 237, 710, 86, p.keyboard.query() + "│", 30, white, true);
    text("nameHint", 510, 339, 900, 53, p.error.empty() ? "10자 이내    ·    F2 완료    ·    Esc 취소" : p.error, 23,
         p.error.empty() ? quiet : 0xffad84, false, true);
    keyboard(p.keyboard, 580, 408, "완료");
    return;
  }
  if(p.page == Page::Edit || p.page == Page::Logout)
  {
    box("profileEditor", 486, 105, 948, 858, 0x192233, 40);
    text("editorHeading", 556, 151, 808, 74, p.adding() ? "프로필 추가" : "프로필 편집", 42, white, true);
    text("editorSub", 556, 228, 808, 48, "이름과 사진은 이 데모에서만 사용해요.", 23, quiet);
    const bool name = p.field == 0;
    box("nameButton", 550, 302, 820, 92, name ? white : 0x2b3a50, 20);
    text("nameField", 584, 302, 170, 92, "이름", 24, name ? ink : quiet);
    text("nameDraft", 756, 302, 480, 92, displayName(p.draft), 28, name ? ink : white, true);
    icon("namePencil", "edit", 1290, 332, 32, name ? ink : white);
    text("avatarTitle", 556, 431, 630, 49, "프로필 사진", 24, quiet, true);
    for(int i = 0; i < Profiles::AvatarCount; ++i)
    {
      const float x = 570 + i * 138;
      if(p.avatar == i)
        box("avatarSelected", x - 8, 495, 106, 106, p.field == 1 ? white : blue, 53);
      avatar("portrait" + to_string(i), i, x, 503, 90);
    }
    if(!p.error.empty()) text("editError", 560, 607, 800, 48, p.error, 22, 0xffad84, true, true);
    pill("saveProfile", p.adding() ? "추가하고 사용" : "저장", 550, 668, 820, 76, p.field == 2, 0x2854a3);
    if(!p.adding()) pill("signOut", "로그아웃", 550, 766, 820, 76, p.field == 3);
    text("editorBack", 554, 869, 810, 46, "↑ ↓   항목 이동      ← →   사진 선택      Esc   취소", 22, quiet, false, true);
    if(p.page == Page::Logout)
      confirm(p.members[p.index].label(), "데모에서 로그아웃할까요? 저장한 콘텐츠는 유지됩니다.", "로그아웃", p.cancel);
    return;
  }
  text("profileHeading", 190, 129, 1540, 90, "프로필 선택", 55, white, true, true);
  text("profileSub", 190, 226, 1540, 58, m.viewer().label() + "   ·   이 TV에서 사용 중", 26, blue, true, true);
  const int count = std::min(Profiles::Limit, int(p.members.size()) + 1);
  for(int i = 0; i < count; ++i)
  {
    const bool   add = i == int(p.members.size());
    const bool   hot = p.index == i;
    const string key = "member" + to_string(i);
    const float  cx  = 960 + (i - (count - 1) * .5f) * 344;
    if(hot && !p.row) box(key + "Ring", cx - 109, 332, 218, 218, white, 109);
    box(key + "Edge", cx - 101, 340, 202, 202, 0x101826, 101);
    if(add)
    {
      box("addCircle", cx - 95, 346, 190, 190, 0x2b374e, 95);
      text("addPlus", cx - 95, 342, 190, 190, "+", 84, white, false, true);
    }
    else
      avatar(key, p.members[i].avatar, cx - 95, 346, 190);
    text(key + "Name", cx - 164, 561, 328, 57, add ? "프로필 추가" : p.members[i].label(), 26, white, hot, true);
    if(add) continue;
    if(i == p.active) icon(key + "Check", "check", cx + 75, 510, 38, blue);
    if(p.members[i].signedIn)
      pill(key + "Edit", "편집", cx - 72, 640, 144, 56, hot && p.row == 1, 0x273448, white, 21);
    else
      text(key + "Login", cx - 121, 640, 242, 56, "로그인", 23, blue, true, true);
  }
  const string labels[] = {"내 보관함    " + to_string(m.viewer().saved.size()), "앱 목록 편집", "TV 홈 가이드"};
  for(int i = 0; i < 3; ++i)
    pill("profileLink" + to_string(i), labels[i], 480 + i * 326, 792, 304, 70, p.row == 2 && p.shortcut == i);
  text("profileHint", 260, 919, 1400, 52, "방향키로 이동     ·     Enter 선택     ·     Esc 닫기     ·     데모 프로필은 종료 시 초기화됩니다.", 22, quiet, false, true);
  if(p.page == Page::Login)
    confirm(p.members[p.index].label(), "이 프로필로 데모에 다시 로그인할까요?", "로그인", p.cancel);
}
} // namespace TvHome
