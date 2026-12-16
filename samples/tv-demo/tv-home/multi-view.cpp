// SPDX-License-Identifier: Apache-2.0
#include "home-screen.h"

namespace TvHome
{
namespace
{
using Page              = MultiView::Page;
using Layout            = MultiView::Layout;
constexpr int sources[] = {0, 1, 2, 3, MultiView::Phone};
enum Tool
{
  Maximize,
  PictureInPicture,
  Size,
  Position,
  Swap,
  Change,
  Remove,
  ToolCount
};

string sourceLabel(int port)
{
  if(port == MultiView::Phone) return "NOVA Phone";
  return port == 0 ? "TV 방송" : ports[port];
}
} // namespace

std::vector<int> Model::sourceChoices() const
{
  std::vector<int> choices;
  for(int port : sources)
    if(port != multi.sources[1 - multi.target]) choices.push_back(port);
  return choices;
}

int Model::sourceImage(int port) const
{
  if(port == 0) return large(programme(std::max(0, tunedChannel()), 0));
  if(port == MultiView::Phone) return lib.covers[2];
  return large(inputImage(port));
}

void Model::startMulti(bool phone)
{
  multi           = {};
  const int input = viewer().lastInput;
  if(input > 0 && input < UsbBrowser::Port) multi.sources[0] = input;
  multi.direct = phone;
  multi.page   = phone ? Page::Approve : Page::Pick;
}

void Model::multiKey(const string& k, bool ok, bool back)
{
  auto&      v       = multi;
  const int  dx      = (k == "Right") - (k == "Left");
  const bool two     = v.sources[1] >= 0;
  auto       install = [&](int port)
  {
    v.sources[v.target] = port;
    v.focus             = v.target;
    v.page              = Page::Watch;
    v.direct = v.adding = false;
  };
  auto picker = [&](int target)
  {
    v.adding         = !two;
    v.target         = target;
    v.page           = Page::Pick;
    const auto items = sourceChoices();
    const auto item  = std::find(items.begin(), items.end(), v.sources[target]);
    v.candidate      = item == items.end() ? 0 : int(item - items.begin());
  };
  if(k == "F5")
  {
    v = {};
    return;
  }
  if(v.page == Page::Approve)
  {
    if(dx) v.deny = dx > 0;
    if(back || (ok && v.deny))
    {
      if(v.direct)
        v = {};
      else
        v.page = Page::Pick;
    }
    else if(ok)
      install(MultiView::Phone);
    return;
  }
  if(v.page == Page::Pick)
  {
    const auto items = sourceChoices();
    v.candidate      = std::clamp(v.candidate + dx, 0, int(items.size()) - 1);
    if(back)
    {
      if(two || v.adding)
        v.page = Page::Watch;
      else
        v = {};
    }
    else if(ok)
    {
      const int port = items.at(v.candidate);
      if(port == MultiView::Phone && v.sources[v.target] != port)
      {
        v.deny = false;
        v.page = Page::Approve;
      }
      else
        install(port);
    }
    return;
  }
  if(v.full)
  {
    if(back || ok) v.full = false;
    return;
  }
  if(v.page == Page::Tools)
  {
    if(back || k == "Up")
    {
      v.page = Page::Watch;
      return;
    }
    if(dx)
    {
      v.tool = std::clamp(v.tool + dx, 0, int(ToolCount) - 1);
      if(v.layout == Layout::Split && (v.tool == Position || v.tool == Swap))
        v.tool = dx < 0 ? Size : Change;
    }
    if(!ok) return;
    switch(v.tool)
    {
      case Maximize:
        v.full = true;
        v.page = Page::Watch;
        break;
      case PictureInPicture:
        v.layout = v.layout == Layout::Split ? Layout::Inset : Layout::Split;
        v.inset  = v.focus;
        v.size   = 0;
        break;
      case Size:
        v.size = (v.size + 1) % 3;
        break;
      case Position:
        v.corner = (v.corner + 1) % 4;
        break;
      case Swap:
        v.inset = 1 - v.inset;
        break;
      case Change:
        picker(v.focus);
        break;
      case Remove:
        v.sources[0] = v.sources[1 - v.focus];
        v.sources[1] = -1;
        v.layout     = Layout::Split;
        v.size = v.focus = 0;
        v.page           = Page::Watch;
        break;
    }
    return;
  }
  if(back)
    v = {};
  else if(!two && (ok || k == "Down"))
    picker(1);
  else if(two)
  {
    if(dx) v.focus = dx > 0;
    if(k == "Down")
      picker(v.focus);
    else if(ok)
    {
      v.tool = Maximize;
      v.page = Page::Tools;
    }
  }
}

void Screen::multiView()
{
  const auto& v       = m.multi;
  const bool  two     = v.sources[1] >= 0;
  const bool  pip     = two && v.layout == Layout::Inset;
  const bool  picking = v.page == Page::Pick;
  const bool  tools   = v.page == Page::Tools;
  box("mvBase", 0, 0, 1920, 1080, 0x0b111b);
  auto pane = [&](int index, float x, float y, float w, float h)
  {
    const int    port = v.sources[index];
    const bool   hot  = index == v.focus && !v.full && !picking && v.page != Page::Approve;
    const string key  = "mv" + to_string(index);
    if(!v.full)
      box(key + "Outline", x - 6, y - 6, w + 12, h + 12, hot ? 0x92cfff : 0x303849, 28);
    resource(key + "Image", m.sourceImage(port), x, y, w, h, v.full ? 0 : 22);
    fade(key + "Shadow", x, y + h * .54f, w, h * .46f, {false, 0, 1, 0, .91f}, v.full ? 0 : 22);
    const bool lowerInset = pip && !v.full && !picking && v.page != Page::Approve &&
                            index != v.inset && (v.corner == 1 || v.corner == 2);
    const float by = lowerInset ? y + 30 : y + h - (v.full ? 172 : 83);
    if(lowerInset) box(key + "Caption", x + 8, by - 7, w - 16, 67, 0x10213a, 20, .75f);
    box(key + "Tag", x + 20, by, 195, 53, hot ? white : 0x10213a, 26, .97f);
    text(key + "Label", x + 20, by, 195, 53, to_string(index + 1) + "    " + sourceLabel(port), 22, hot ? ink : white, true, true);
    if(w > 650)
    {
      string title;
      if(port == 0)
        title = m.itemTitle(m.programme(std::max(0, m.tunedChannel()), 0));
      else
        title = port == MultiView::Phone ? "화면 공유" : deviceNames[m.devices.names[port]];
      text(key + "Name", x + 238, by, w - 258, 53, title, 24, white, true);
    }
  };
  if(v.full)
  {
    pane(v.focus, 0, 0, 1920, 1080);
    text("mvRestore", 50, 962, 1820, 68, "Enter 또는 Esc    멀티뷰로 돌아가기", 25, white, true, true);
    return;
  }
  text("mvTitle", 80, 49, 420, 90, "멀티뷰", 52, white, true);
  const string mode = pip ? "PIP" : two ? "나란히 보기"
                                        : "화면 추가";
  text("mvMode", 323, 57, 872, 77, mode + "     ·     정지 이미지 데모", 24, quiet);
  if(picking || v.page == Page::Approve)
  {
    // Do not attach a new mobile preview until the demo request has been accepted.
    pane(1 - v.target, 84, 175, 980, 551);
    if(picking)
    {
      text("mvPrompt", 1128, 272, 720, 80, two ? "화면 변경" : "함께 볼 화면을 고르세요", 37, white, true);
      text("mvSub", 1128, 363, 716, 62, "아래에서 TV나 연결 기기를 선택하세요.", 24, quiet);
      text("mvSelected", 1128, 436, 716, 62, "화면 공유에는 연결 승인이 필요합니다.", 24, quiet);
      const auto choices = m.sourceChoices();
      for(int i = 0; i < int(choices.size()); ++i)
      {
        const int    port  = choices[i];
        const float  x     = 81 + 445 * i;
        const string key   = "mvSource" + to_string(port);
        const bool   focus = i == v.candidate;
        box(key, x, 781, 423, 126, focus ? white : 0x222f43, 25);
        icon(key + "Icon", deviceIcons[m.devices.names[port]], x + 30, 815, 55, focus ? ink : blue);
        text(key + "Name", x + 112, 781, 290, 126, sourceLabel(port), 27, focus ? ink : white, true);
      }
      text("mvHint", 84, 946, 1744, 68, "← →  기기 선택        Enter  열기        Esc  돌아가기", 24, quiet);
    }
    else
    {
      box("mvApproval", 1117, 119, 725, 358, 0x222f43, 31);
      text("mvRequest", 1160, 152, 636, 64, "화면 공유 요청", 33, white, true);
      text("mvDevice", 1160, 226, 636, 60, "NOVA Phone의 화면을 표시할까요?", 26, white, true);
      text("mvNotice", 1160, 280, 636, 45, "실제 기기와 연결되지 않는 데모입니다.", 21, quiet);
      pill("mvAllow", "허용", 1158, 358, 302, 74, !v.deny);
      pill("mvDeny", "거부", 1493, 358, 302, 74, v.deny);
    }
    return;
  }
  if(pip || !two)
  {
    pane(pip ? 1 - v.inset : 0, 396, 155, 1128, 634.5f);
    if(pip)
    {
      const float widths[] = {384, 464, 320};
      const float w = widths[v.size], h = w * 9 / 16;
      pane(v.inset, v.corner == 0 || v.corner == 1 ? 1499 - w : 421,
           v.corner == 1 || v.corner == 2 ? 765 - h : 180, w, h);
    }
  }
  else
  {
    const float ratios[] = {.5f, .6f, .4f};
    const float left     = 1720 * ratios[v.size];
    for(int i = 0; i < 2; ++i)
    {
      const float w = i ? 1720 - left : left, h = w * 9 / 16;
      pane(i, i ? 140 + left : 60, 470 - h / 2, w, h);
    }
  }
  if(two)
    pill("mvFocus", "선택한 화면    " + to_string(v.focus + 1), 1572, 62, 265, 59, false, 0x243e5a, white, 22);
  if(tools)
  {
    const char* labels[ToolCount] = {"최대화", pip ? "나란히 보기" : "PIP", "화면 크기", "위치 이동", "화면 맞바꾸기", "화면 변경", "화면 삭제"};
    const float stride            = 1776.f / (pip ? ToolCount : ToolCount - 2);
    float       x                 = 80;
    for(int i = 0; i < ToolCount; ++i)
    {
      if(!pip && (i == Position || i == Swap)) continue;
      pill("mvTool" + to_string(i), labels[i], x, 847, stride - 16, 81, i == v.tool, 0x26354c, white, 25);
      x += stride;
    }
  }
  string hint = "Enter 또는 ↓  화면 추가       Esc  나가기";
  if(tools)
    hint = "← →  메뉴 이동       Enter  적용       Esc  화면 선택";
  else if(two)
    hint = "← →  화면 선택       Enter  화면 메뉴       ↓  화면 변경       Esc  나가기";
  text("mvHint", 84, 954, 1752, 68, hint, 25, quiet, true, true);
}
} // namespace TvHome
