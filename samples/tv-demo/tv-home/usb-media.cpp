// SPDX-License-Identifier: Apache-2.0
#include "home-screen.h"

namespace TvHome
{
namespace
{
constexpr const char* types[]    = {"전체", "사진", "동영상", "음악"};
constexpr const char* sorts[]    = {"기본 순서", "이름순", "이름 역순"};
constexpr int         sortButton = int(std::size(types));
constexpr int         sendButton = sortButton + 1;
using TransferPage               = Transfer::Page;
int duration(int type)
{
  // Synthetic preview time, independent of any file metadata.
  return type == 1 ? 5000 : 30000;
}
void preview(UsbBrowser& usb, const std::vector<UsbItem>& items, int index)
{
  usb.cursor  = index;
  usb.elapsed = 0;
  usb.paused  = items[index].type == 1;
}
} // namespace

void Model::enterInput(int port)
{
  option = port;
  if(port <= UsbBrowser::Port) viewer().lastInput = devices.active = port;
  if(port == MultiView::Phone)
  {
    devices.page = InputPage::Tiles;
    startMulti(true);
    return;
  }
  // Port identity is independent of user-edited labels and icons.
  if(port == UsbBrowser::Port)
  {
    devices.page = InputPage::UsbList;
    auto& usb    = viewer().usb;
    usb.control  = usbItems().empty() ? usb.filter : -1;
  }
  else
    devices.page = InputPage::Preview;
}

std::vector<UsbItem> Model::usbItems() const
{
  const auto&          usb = viewer().usb;
  std::vector<UsbItem> items;
  for(auto item : lib.media)
    if(!usb.filter || item.type == usb.filter) items.push_back(item);
  if(usb.sort)
    std::sort(items.begin(), items.end(), [&](UsbItem a, UsbItem b)
    {
      return usb.sort == 1 ? itemTitle(a.id) < itemTitle(b.id) : itemTitle(a.id) > itemTitle(b.id);
    });
  return items;
}

void Model::usbKey(const string& k, bool ok, bool back)
{
  auto&      usb   = viewer().usb;
  const auto items = usbItems();
  const int  count = int(items.size());
  const int  dx    = (k == "Right") - (k == "Left");
  if(devices.page == InputPage::UsbViewer)
  {
    if(back)
      devices.page = InputPage::UsbList;
    else if(ok)
      usb.paused = !usb.paused;
    else if(dx)
      preview(usb, items, (usb.cursor + dx + count) % count);
    return;
  }
  if(transfer.page == TransferPage::Sent)
  {
    if(dx) transfer.cancel = dx > 0;
    if(back || (ok && transfer.cancel))
      transfer = {};
    else if(ok)
      openCollection(Collection::Usb);
    return;
  }
  const bool photos    = usb.filter == 1 && count;
  const bool selecting = transfer.page == TransferPage::Select;
  if(selecting)
  {
    if(back)
    {
      transfer    = {};
      usb.control = -1;
      return;
    }
    if(k == "F2" || (ok && usb.control == sendButton))
    {
      if(transfer.marked.empty()) return;
      auto& saved = viewer().photos;
      for(const auto& item : items)
      {
        if(item.type != 1 || !transfer.marked.count(item.id)) continue;
        if(std::find(saved.begin(), saved.end(), item.id) == saved.end())
        {
          saved.push_back(item.id);
          ++transfer.added;
        }
      }
      transfer.page = TransferPage::Sent;
      usb.control   = -1;
      return;
    }
    if(usb.control == sendButton)
    {
      if(k == "Down") usb.control = -1;
      return;
    }
    if(ok)
    {
      const int id = items.at(usb.cursor).id;
      if(!transfer.marked.erase(id)) transfer.marked.insert(id);
      return;
    }
    if(k == "Up" && usb.cursor < UsbBrowser::Columns)
    {
      usb.control = sendButton;
      return;
    }
  }
  else if(photos && (k == "F2" || (ok && usb.control == sendButton)))
  {
    transfer.page = TransferPage::Select;
    usb.control   = -1;
    return;
  }
  if(back)
  {
    if(row == Navigation)
      devices.page = InputPage::Tiles;
    else
      open(Panel::None);
    return;
  }
  if(usb.control >= 0)
  {
    usb.control = std::clamp(usb.control + dx, 0, photos ? sendButton : sortButton);
    if(k == "Down" && count) usb.control = -1;
    if(!ok) return;
    if(usb.control == sortButton)
    {
      usb.sort = (usb.sort + 1) % std::size(sorts);
      if(count)
      {
        const auto sorted = usbItems();
        auto       same   = std::find_if(sorted.begin(), sorted.end(), [&](UsbItem item)
                { return item.id == items[usb.cursor].id; });
        usb.cursor        = int(same - sorted.begin());
      }
    }
    else if(usb.filter != usb.control)
    {
      usb.filter = usb.control;
      usb.cursor = 0;
    }
    return;
  }
  constexpr int columns = UsbBrowser::Columns;
  if(ok)
  {
    preview(usb, items, usb.cursor);
    devices.page = InputPage::UsbViewer;
  }
  else if(k == "Up")
  {
    if(usb.cursor < columns)
      usb.control = usb.filter;
    else
      usb.cursor -= columns;
  }
  else if(k == "Down" && (usb.cursor / columns + 1) * columns < count)
    usb.cursor = std::min(count - 1, usb.cursor + columns);
  else if(dx && (usb.cursor % columns + dx) >= 0 && (usb.cursor % columns + dx) < columns)
    usb.cursor = std::min(count - 1, usb.cursor + dx);
}

bool Model::advanceUsb(int milliseconds)
{
  if(help || panel != Panel::Inputs || devices.page != InputPage::UsbViewer) return false;
  auto& usb = viewer().usb;
  if(usb.paused) return false;
  const auto items = usbItems();
  const int  old   = usb.elapsed;
  usb.elapsed += milliseconds;
  if(usb.elapsed >= duration(items[usb.cursor].type))
  {
    usb.cursor  = (usb.cursor + 1) % items.size();
    usb.elapsed = 0;
    return true;
  }
  return old / 1000 != usb.elapsed / 1000;
}

void Screen::usbPanel()
{
  const auto& usb   = m.viewer().usb;
  const auto  items = m.usbItems();
  const int   count = int(items.size());
  box("usbBase", 0, 0, 1920, 1080, 0x0e141f);
  if(m.devices.page == InputPage::UsbViewer)
  {
    const auto item  = items.at(usb.cursor);
    const int  limit = duration(item.type);
    resource("usbPreview", m.large(item.id), 0, 0, 1920, 1080);
    fade("usbShade", 0, 410, 1920, 670, {false, 0, 1, 0, 1});
    text("usbMeta", 100, 699, 1600, 56, string("USB 1     /     ") + types[item.type] + "     ·     " + to_string(usb.cursor + 1) + " / " + to_string(count) + "     ·     데모", 25, blue, true);
    text("usbTitle", 96, 756, 1490, 96, m.itemTitle(item.id), 60, white, true);
    const string action = usb.paused ? (item.type == 1 ? "슬라이드 쇼" : "재생") : "일시 정지";
    pill("usbPlayback", "Enter    " + action, 98, 913, 312, 72, true);
    text("usbWatchHelp", 460, 913, 1150, 72, "←  →    이전·다음          Esc    목록으로", 25, white, true);
    box("usbTrack", 100, 869, 1720, 6, 0xbac6d8, 3, .46f);
    if(usb.elapsed) box("usbElapsed", 100, 869, 1720.f * usb.elapsed / limit, 6, 0x4ea5ff, 3);
    return;
  }
  icon("usbIcon", "usb", 91, 72, 55, blue);
  text("usbHeading", 174, 49, 920, 96, "USB 1    /    미디어", 47, white, true);
  text("usbCount", 1512, 68, 316, 64, "데모     ·     " + to_string(count) + "개 항목", 25, quiet, false, true);
  const bool selecting = m.transfer.page == TransferPage::Select;
  const bool photos    = usb.filter == 1 && count;
  if(photos)
  {
    const string title = selecting ? "보내기    " + to_string(m.transfer.marked.size()) + "장" : "아트 모드로 보내기";
    pill("usbSend", title, 1428, 179, 396, 66, usb.control == sendButton, 0x254f81, selecting && m.transfer.marked.empty() ? quiet : white, 23);
  }
  if(selecting)
    text("usbSelect", 92, 175, 945, 73, "내 사진에 추가할 사진을 선택하세요.", 28, white, true);
  else
  {
    for(int i = 0; i < sortButton; ++i)
      pill("usbType" + to_string(i), types[i], 92 + i * 188, 179, 170, 66, usb.control == i,
           usb.filter == i ? 0x235798 : 0x273244, white, 24);
    pill("usbSort", string("정렬     ") + sorts[usb.sort], photos ? 1076 : 1500, 179, 324, 66, usb.control == sortButton);
  }
  if(!count)
    text("usbEmpty", 230, 492, 1460, 80, "표시할 항목이 없어요. 다른 종류를 선택하세요.", 32, quiet, false, true);
  constexpr int columns = UsbBrowser::Columns;
  const int     first   = std::max(0, usb.cursor / columns - UsbBrowser::VisibleRows + 1) * columns;
  for(int i = first; i < std::min(count, first + columns * UsbBrowser::VisibleRows); ++i)
  {
    const auto   item = items[i];
    const bool   hot  = usb.control < 0 && i == usb.cursor;
    const string key  = "usbItem" + to_string(item.id);
    const float  x = 94 + i % columns * 440, y = 303 + (i - first) / columns * 326;
    auto         group = tile(hot, key, x, y, 404, 228, 21);
    resource(key, item.id, x, y, 404, 228, 21);
    box(key + "Badge", x + 15, y + 15, 96, 38, 0x0a1018, 19, .84f);
    text(key + "Type", x + 15, y + 15, 96, 38, types[item.type], 18, white, true, true);
    if(selecting)
    {
      const bool marked = m.transfer.marked.count(item.id);
      box(key + "Tick", x + 338, y + 16, 48, 48, marked ? 0x1268e5 : 0x162030, 24, .95f);
      if(marked)
        icon(key + "Check", "check", x + 347, y + 25, 30);
      else
        box(key + "Empty", x + 353, y + 31, 18, 18, 0x8494a9, 9);
    }
    text(key + "Label", x, y + 244, 404, 52, m.itemTitle(item.id), 26, hot ? white : quiet, hot);
  }
  box("usbDivider", 92, 954, 1736, 2, 0x2b3a4d);
  string hint;
  if(selecting)
    hint = "Enter    선택·해제       ↑    첫 줄에서 보내기 버튼       F2    보내기       Esc    취소";
  else if(photos)
    hint = "F2    아트 모드로 보내기       Enter    선택       ↑ ↓    필터·목록       Esc    돌아가기";
  else if(usb.control < 0)
    hint = "↑    첫 줄에서 필터 및 정렬        Enter    열기        Esc    돌아가기";
  else
    hint = "←  →    항목 선택        Enter    적용        ↓    목록으로        Esc    돌아가기";
  text("usbHint", 94, 971, 1530, 63, hint, 23, quiet);
  if(count) text("usbIndex", 1600, 971, 216, 63, to_string(usb.cursor + 1) + " / " + to_string(count), 23, white, true, true);
  if(m.transfer.page == TransferPage::Sent)
  {
    const string message = m.transfer.added ? to_string(m.transfer.added) + "장을 내 사진에 추가했어요." : "이미 내 사진에 있는 작품입니다.";
    confirm("아트 모드로 보내기", message, "내 사진 보기", m.transfer.cancel);
  }
}
} // namespace TvHome
