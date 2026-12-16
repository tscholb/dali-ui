// SPDX-License-Identifier: Apache-2.0
#include "home-screen.h"

namespace TvHome
{
namespace
{
constexpr unsigned    colours[]     = {0xefe8db, 0xc2b7a4, 0x5a7168, 0x2a3854, 0x242323};
constexpr const char* styles[]      = {"없음", "기본", "이중"};
constexpr const char* colourNames[] = {"아이보리", "모래", "세이지", "남색", "먹색"};
static_assert(std::size(colours) == std::size(colourNames));
constexpr int columns = 4;
void          favourite(Member& viewer, int id)
{
  if(!viewer.favourites.erase(id)) viewer.favourites.insert(id);
}
} // namespace

void Model::rememberArt()
{
  auto&     history = viewer().history;
  const int id      = gallery.at(option);
  // One subject can have several resolutions. Keep the last selected variant.
  history.erase(std::remove_if(history.begin(), history.end(), [&](int old)
  { return lib.get(old).still == lib.get(id).still; }),
                history.end());
  history.insert(history.begin(), id);
}

void Model::openGallery(std::vector<int> ids, int first, bool slides, bool details)
{
  open(Panel::Gallery);
  gallery    = std::move(ids);
  option     = first;
  artDetails = details;
  if(!details && !gallery.empty()) rememberArt();
  slideshow = slides && gallery.size() > 1;
}

bool Model::advanceSlide()
{
  if(help || panel != Panel::Gallery || !slideshow || matEditing || gallery.empty()) return false;
  option = (option + 1) % gallery.size();
  rememberArt();
  return true;
}

void Model::openCollection(Collection source)
{
  open(Panel::ArtLibrary);
  collection = source;
  // Snapshot the ordering until the browser is closed. Playback can update history.
  gallery = source == Collection::History ? viewer().history : viewer().photos;
}

void Model::collectionKey(const string& k, bool ok, bool back)
{
  if(back)
  {
    const bool usb = collection == Collection::Usb;
    open(usb ? Panel::Inputs : Panel::None);
    if(usb)
    {
      devices.page = InputPage::UsbList;
      option       = UsbBrowser::Port;
    }
    return;
  }
  const int count = int(gallery.size());
  if(!count) return;
  const int dx = (k == "Right") - (k == "Left");
  if(k == "Up" && option >= columns) option -= columns;
  if(k == "Down" && (option / columns + 1) * columns < count) option = std::min(count - 1, option + columns);
  if(dx && option % columns + dx >= 0 && option % columns + dx < columns && option + dx < count) option += dx;
  if(ok || k == "F2")
  {
    panel     = Panel::Gallery;
    slideshow = k == "F2" && gallery.size() > 1;
    rememberArt();
  }
}

Mat Model::artMat(int id) const
{
  const auto& mats = viewer().mats;
  auto        it   = mats.find(lib.get(id).still);
  return it == mats.end() ? Mat{} : it->second;
}

void Model::galleryKey(const string& k, bool ok, bool back)
{
  const int dx    = (k == "Right") - (k == "Left");
  const int dy    = (k == "Down") - (k == "Up");
  const int count = int(gallery.size());
  if(matEditing)
  {
    matDraft.style = std::clamp(matDraft.style + dy, 0, int(std::size(styles)) - 1);
    if(dx && matDraft.style)
      matDraft.colour = (matDraft.colour + dx + int(std::size(colours))) % int(std::size(colours));
    if(ok)
    {
      const int subject = lib.get(gallery.at(option)).still;
      if(matDraft.style)
        viewer().mats[subject] = matDraft;
      else
        viewer().mats.erase(subject);
    }
    if(ok || back) matEditing = false;
    return;
  }
  if(back)
  {
    if(collection == Collection::None)
      open(Panel::None);
    else
    {
      panel     = Panel::ArtLibrary;
      slideshow = false;
    }
    return;
  }
  if(!count) return;
  if(artDetails)
  {
    if(k == "Down" && action < 2 && count > 1)
    {
      action = 2;
      slot   = 0;
      return;
    }
    if(k == "Up") action = 0;
    if(action < 2)
      action = std::clamp(action + dx, 0, 1);
    else
    {
      slot = std::clamp(slot + dx + dy, 0, std::min(5, count - 1) - 1);
      if(ok)
      {
        option = (option + 1 + slot) % count;
        action = slot = 0;
      }
      return;
    }
    if(ok && action == 1)
      favourite(viewer(), gallery[option]);
    else if(ok || k == "F2")
    {
      artDetails = false;
      slideshow  = k == "F2" && count > 1;
      rememberArt();
    }
    return;
  }
  if(k == "Up")
  {
    matEditing = true;
    matDraft   = artMat(gallery[option]);
    if(!matDraft.style) matDraft.style = 1;
    return;
  }
  if(dx)
  {
    option = (option + dx + count) % count;
    rememberArt();
  }
  if(ok) favourite(viewer(), gallery[option]);
  if(k == "F2" && count > 1) slideshow = !slideshow;
}

void Screen::artLibrary()
{
  const bool history = m.collection == Collection::History;
  const int  count   = int(m.gallery.size());
  box("artShelfBase", 0, 0, 1920, 1080, 0x13151b);
  text("artShelfTag", 90, 53, 1300, 59, "N O V A    A R T      /      나의 아트 스토어", 23, blue, true);
  text("artShelfTitle", 86, 112, 1000, 94, history ? "감상 기록" : "내 사진", 53, white, true);
  text("artShelfCount", 1370, 118, 450, 76, m.viewer().label() + "    ·    " + to_string(count) + "점", 25, quiet, false, true);
  if(!count)
  {
    icon("artEmptyIcon", history ? "clock" : "art", 908, 375, 104, blue);
    text("artEmpty", 120, 505, 1680, 77, history ? "아트 모드로 감상한 작품이 여기에 표시됩니다." : "USB에서 사진을 골라 아트 모드로 보내세요.", 33, white, true, true);
    if(!history) text("artEmptyHint", 140, 592, 1640, 65, "연결된 기기   ›   USB 1   ›   사진   ›   아트 모드로 보내기", 24, quiet, false, true);
  }
  const int first = std::max(0, m.option / columns - 1) * columns;
  for(int i = first; i < std::min(count, first + columns * 2); ++i)
  {
    const int    id = m.gallery.at(i);
    const float  x = 90 + i % columns * 441, y = 254 + (i - first) / columns * 337;
    const bool   hot   = i == m.option;
    const string key   = "artThumb" + to_string(i);
    auto         group = tile(hot, key, x, y, 410, 231, 16);
    resource(key, id, x, y, 410, 231, 16, Sizing::Fit);
    text(key + "Name", x, y + 242, 407, 59, m.itemTitle(id), 26, hot ? white : quiet, hot);
    if(m.viewer().favourites.count(id)) icon(key + "Heart", "heart", x + 350, y + 23, 35, 0xff6990);
  }
  box("artShelfRule", 90, 930, 1740, 2, 0x33363e);
  text("artShelfHelp", 90, 953, 1740, 76, !count ? "Esc    돌아가기" : "Enter    감상하기       F2    슬라이드 쇼       Esc    돌아가기", 25, quiet);
}

void Screen::artPhoto(int id)
{
  const Mat   mat   = m.matEditing ? m.matDraft : m.artMat(id);
  const float inset = mat.style == 2 ? 120 : mat.style == 1 ? 88
                                                            : 0;
  if(inset)
  {
    box("matColour", 0, 0, 1920, 1080, colours[mat.colour]);
    if(mat.style == 2)
    {
      box("matTrim", inset - 16, inset * 9 / 16 - 16, 1952 - inset * 2, 1112 - inset * 9 / 8, 0xb69d72);
      box("matInner", inset - 12, inset * 9 / 16 - 12, 1944 - inset * 2, 1104 - inset * 9 / 8, 0xf4ede0);
    }
  }
  resource("fullPicture", m.large(id), inset, inset * 9 / 16, 1920 - inset * 2, 1080 - inset * 9 / 8);
  if(!m.matEditing) return;
  box("matPanel", 415, 753, 1090, 250, 0x10151e, 33, .97f);
  text("matHeading", 456, 779, 510, 60, "작품 테두리", 30, white, true);
  text("matStyle", 456, 846, 380, 55, string("↑ ↓    ") + styles[mat.style], 26, blue, true);
  if(mat.style)
  {
    text("matName", 821, 846, 259, 55, string("← →    ") + colourNames[mat.colour], 23, white, true);
    for(int i = 0; i < int(std::size(colours)); ++i)
    {
      const float x = 1100 + 73 * i;
      if(i == mat.colour) box("matSelected", x - 6, 844, 58, 58, white, 29);
      box("matSwatch" + to_string(i), x, 850, 46, 46, colours[i], 23);
    }
  }
  text("matHelp", 456, 918, 993, 61, "↑ ↓  스타일      ← →  색상      Enter  저장      Esc  취소", 23, quiet);
}
} // namespace TvHome
