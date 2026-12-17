// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <dali-ui-foundation/dali-ui-foundation.h>
#include <dali/devel-api/adaptor-framework/application.h>
#include <dali/public-api/animation/key-frames.h>
#include <cmath>
#include <map>
#include <string_view>
#include <tuple>
#include "browse-model.h"
#include "image-trace.h"
#include "video-player.h"

namespace NetflixTv
{
using namespace Dali;
using namespace Dali::Ui;
using Dali::Ui::View;

class BrowseView : public ConnectionTracker
{
public:
  explicit BrowseView(bool demo = false)
  : autoTour(demo)
  {
  }

  void Mount(Window target, Application owner = {})
  {
    application = owner;
    window      = target;
    window.SetBackgroundColor(Vector4(0, 0, 0, 1));
    window.KeyEventSignal().Connect(this, &BrowseView::Key);
    window.ResizedSignal().Connect(this, &BrowseView::Resize);
    window.FocusChangedSignal().Connect(this, &BrowseView::Focus);
    window.VisibilityChangedSignal().Connect(this, &BrowseView::Visibility);
    MountScene(window.GetRootLayer(), window.GetPositionSize());
  }

  // Desktop and offscreen playback use the same scene and key handling.
  void MountScene(Layer root, PositionSize bounds)
  {
    viewport = bounds;
    canvas   = View::New();
    canvas.SetName("browse");
    canvas.SetBackgroundColor(ColorOf(ink));
    canvas.SetClippingMode(ClippingMode::CLIP_TO_BOUNDING_BOX);
    root.Add(canvas);
    Draw();
    if(autoTour)
    {
      step = 0;
      tour = Timer::New(steps[0].delay);
      tour.TickSignal().Connect(this, &BrowseView::Advance);
      tour.Start();
    }
  }

  void Unmount()
  {
    StopTour();
    if(imageTimer) imageTimer.Stop();
    imageTimer.Reset();
    EndDetailPreview();
    detailUi.Reset();
    DisconnectAll();
    video.Stop();
    ClearMotion();
    if(canvas) canvas.Unparent();
    active = nullptr;
    cards.clear();
    labels.clear();
    shelfRing.Reset();
    info.Reset();
    story.Reset();
    heading.Reset();
    header.Reset();
    controls.Reset();
    playback.Reset();
    profile.Reset();
    search.Reset();
    parent.Reset();
    canvas.Reset();
  }

  bool Moving() const
  {
    return bool(motion);
  }

  void DescribeMemorySample(std::ostream& line) const
  {
    line << " mode=ui tab=" << model.tab << " row=" << model.row << " column=" << model.column
         << " focus=" << int(model.focus) << " moving=" << Moving() << " visible=" << shown
         << " images=" << (images.skipImages ? "off" : catalog.astc ? "astc" : "regular")
         << " tv_wide=" << catalog.tvWide;
#ifdef NETFLIX_TV_VIDEO
    line << " video=" << (disableVideo ? "off" : video.State());
#ifdef NETFLIX_TV_TIZEN
    line << " requested=" << (Enabled("NETFLIX_TV_UNDERLAY") ? "underlay" : "native_image");
#endif
#else
    line << " video=off";
#endif
  }

  bool LogImages()
  {
    const bool shelf = model.tab != SEARCH && model.row >= 0 &&
                       (model.focus == BrowseModel::CONTENT || model.focus == BrowseModel::MENU);
    return images.Snapshot(canvas, model.tab, model.row, model.column, Moving(), shelf);
  }

private:
  void ScheduleImageLog()
  {
    if(!images.enabled) return;
    // A ready callback can arrive before the new renderer is attached.
    if(!imageTimer)
    {
      imageTimer = Timer::New(100);
      imageTimer.TickSignal().Connect(this, &BrowseView::LogImages);
    }
    if(!imageTimer.IsRunning()) imageTimer.Start();
  }

  struct Step
  {
    unsigned           delay;
    const char*        key;
    BrowseModel::Focus focus;
  };
  // Advance through the same actions as the remote. A missing or short
  // trailer must never turn a scheduled Play/Pause into a My List toggle.
  static constexpr Step steps[] = {
    {2250, "Down", BrowseModel::CONTENT},
    {2650, "Right", BrowseModel::CONTENT},
    {2350, "Return", BrowseModel::CONTENT},
    {1350, "Return", BrowseModel::DETAIL},
    {2650, "space", BrowseModel::PLAYER},
    {1150, "space", BrowseModel::PLAYER},
    {1600, "Escape", BrowseModel::PLAYER},
    {800, "Escape", BrowseModel::DETAIL},
    {750, "Down", BrowseModel::CONTENT},
    {1100, "Down", BrowseModel::CONTENT},
    {1550, "Escape", BrowseModel::CONTENT},
    {450, "Left", BrowseModel::MENU},
    {500, "Return", BrowseModel::MENU},
    {1050, "Tab", BrowseModel::CONTENT},
    {1050, "Home", BrowseModel::CONTENT}};

  void StopTour()
  {
    if(tour) tour.Stop();
    tour.Reset();
  }

  bool Advance()
  {
    if(!tour || !focused || !shown || step >= std::size(steps)) return false;
    const auto& action       = steps[step++];
    const bool  missingVideo = action.focus == BrowseModel::DETAIL && model.action != BrowseModel::PLAY && std::string_view(action.key) == "Return";
    if(model.focus == action.focus && !missingVideo) HandleKey(action.key);
    while(step < std::size(steps) && steps[step].focus == BrowseModel::PLAYER && model.focus != BrowseModel::PLAYER) ++step;
    if(step == std::size(steps)) return false;
    tour.SetInterval(steps[step].delay, true);
    return true;
  }

  static constexpr unsigned ink = 0x050505, white = 0xffffff;
  static constexpr float    margin = 64, gap = 18, wide = 912, peekWidth = 316, cardHeight = 512;

  // The public portrait set has titles printed all the way to both edges.
  // Match its 5:7 aspect without stretching the lettering.
  float PosterWidth() const
  {
    return catalog.local ? 366.f : peekWidth;
  }

  struct Card
  {
    View        frame;
    ImageView   photo, logo;
    std::string path;
    bool        used{};
    bool        prefetch{};
  };
  using CardKey = std::tuple<int, int, int>; // tab, row and title, independent of column

  static UiColor ColorOf(unsigned rgb, float alpha = 1.f)
  {
    return UiColor(((rgb >> 16) & 255) / 255.f, ((rgb >> 8) & 255) / 255.f, (rgb & 255) / 255.f, alpha);
  }

  void Place(View view, float x, float y, float w, float h, float radius = 0)
  {
    view.SetParentOrigin(ParentOrigin::TOP_LEFT);
    view.SetPivot(Pivot::TOP_LEFT);
    view.SetRequestedX(x * scale);
    view.SetRequestedY(y * scale);
    view.SetRequestedWidth(w * scale);
    view.SetRequestedHeight(h * scale);
    view.SetCornerRadius(radius * scale);
  }

  void Decorate(View view, float x, float y, float w, float h, float radius = 0)
  {
    Place(view, x, y, w, h, radius);
    parent.Add(view);
    if(parent == canvas) labels.push_back(view);
  }

  View Box(float x, float y, float w, float h, unsigned rgb, float radius, float alpha = 1.f)
  {
    auto plate = View::New();
    plate.SetBackgroundColor(ColorOf(rgb, alpha));
    Decorate(plate, x, y, w, h, radius);
    return plate;
  }

  Label LabelAt(const std::string& text, float x, float y, float w, float h, float size,
                unsigned rgb = white, bool bold = false, bool centered = false, bool wrap = false)
  {
    auto label = Label::New(text.c_str());
    label.SetTextColor(ColorOf(rgb));
    label.SetFontSize(size * scale);
    label.SetVerticalTextAlignment(Text::Alignment::CENTER);
    if(centered) label.SetHorizontalTextAlignment(Text::Alignment::CENTER);
    if(bold) label.SetFontWeight(Text::FontWeight::BOLD);
    if(wrap)
    {
      label.SetMultiLine(true);
      label.SetMaximumLines(2);
      label.SetLineWrapMode(Text::LineWrapMode::WORD);
    }
    Decorate(label, x, y, w, h);
    return label;
  }

  void Fade(float x, float y, float w, float h, bool horizontal, float from, float to, float radius = 0, unsigned tint = ink)
  {
    const Vector2    direction = horizontal ? Vector2(.5f, 0) : Vector2(0, .5f);
    Gradient::Linear gradient(-direction, direction);
    gradient.SetUnits(Gradient::Units::OBJECT_BOUNDING_BOX);
    gradient.SetSpreadMethod(Gradient::SpreadMethod::PAD);
    gradient.SetStopNodes({Gradient::StopNode(0.f, ColorOf(tint, from)), Gradient::StopNode(1.f, ColorOf(ink, to))});
    auto shade = View::New();
    shade.SetBackgroundGradient(gradient);
    Decorate(shade, x, y, w, h, radius);
  }

  ImageView Photo(const std::string& path, float width, float height, bool fit = false, int row = -1)
  {
    auto image = ImageView::New();
    image.SetSynchronousLoading(false);
    image.SetLoadPolicy(Ui::Image::LoadPolicy::ATTACHED);
    image.SetReleasePolicy(Ui::Image::ReleasePolicy::DETACHED);
    image.SetImageLoadWithViewSizeEnabled(false);
    // ASTC contains straight alpha. DALi cannot premultiply compressed blocks.
    if(catalog.astc) image.SetPreMultiplyAlphaOnLoadEnabled(false);
    image.SetFittingMode(fit ? Ui::Image::FittingMode::FIT_KEEP_ASPECT_RATIO : Ui::Image::FittingMode::OVER_FIT_KEEP_ASPECT_RATIO);
    // All artwork has a fixed layout. Set it before the URL so ImageView
    // can create the visual without probing the file for its natural size.
    image.SetRequestedWidth(width * scale);
    image.SetRequestedHeight(height * scale);
    images.Bind(image, path, row, true);
    return image;
  }

  void Header()
  {
    const bool created = !header;
    if(created)
    {
      header = View::New();
      header.SetName("navigation");
      canvas.Add(header);
    }
    // Keep the fixed menu and heading above cards passing through the top
    // edge. The hero has its own gradient extending behind the menu.
    parent = header;
    if(created || dy)
    {
      const bool hasShelf = model.row >= 0 && model.tab != SEARCH;
      Place(header, 0, 0, 1920, hasShelf ? 202 : 130);
      header.SetBackgroundColor(ColorOf(ink, hasShelf ? 1.f : 0.f));
      if(hasShelf)
      {
        const auto name = model.shelves[model.row].name;
        if(heading)
          heading.SetText(name);
        else
          heading = LabelAt(name, margin, 136, 1550, 54, 34, white, true);
      }
      else if(heading)
      {
        heading.Unparent();
        heading.Reset();
      }
    }
    if(!created)
    {
      header.RaiseToTop();
      parent = canvas;
      return;
    }
    const bool profileSelected = model.focus == BrowseModel::MENU && model.cursor == BrowseModel::profileButton;
    if(profileSelected) Box(margin - 8, 37, 66, 66, white, 12).SetName("profile-focus");
    Box(margin, 45, 50, 50, model.User().color, 6);
    if(!profile) profile = Photo(catalog.Icon("nav-smile"), 42, 42, true);
    Decorate(profile, margin + 4, 49, 42, 42);
    LabelAt("▾", 122, 44, 28, 52, 19, 0xcccccc, false, true);
    constexpr float centers[] = {544, 660, 832, 1004, 1242};
    constexpr float widths[]  = {76, 130, 176, 140, 286};
    for(int i = 0; i < static_cast<int>(tabs.size()); ++i)
    {
      const bool  tabFocused = model.focus == BrowseModel::MENU && model.cursor == i;
      const float x          = centers[i] - widths[i] / 2;
      if(tabFocused)
        Box(x, 32, widths[i], 76, white, 38).SetName("tab-focus");
      else if(i == model.tab && model.focus == BrowseModel::CONTENT)
      {
        constexpr float lines[] = {36, 38, 94, 66, 192};
        Box(centers[i] - lines[i] / 2, 100, lines[i], 4, white, 2).SetName("tab-underline");
      }
      if(i == SEARCH)
      {
        if(!search) search = Photo(catalog.Icon("nav-search"), 34, 34, true);
        search.SetImageColor(ColorOf(tabFocused ? ink : white));
        Decorate(search, centers[i] - 17, 53, 34, 34);
      }
      else
        LabelAt(tabs[i], x, 32, widths[i], 76, 29, tabFocused ? ink : white, true, true);
    }
    LabelAt("NETFLIX", 1686, 32, 180, 76, 39, 0xe50914, true, true).SetName("brand");
    parent = canvas;
  }

  void Progress(float x, float y, float w, int percent)
  {
    Box(x, y, w, 8, 0x777777, 4, .85f).SetName("progress-track");
    if(percent > 0) Box(x, y, w * percent / 100.f, 8, 0xe50914, 4).SetName("progress");
  }

  View Outline(float w, float h, float radius)
  {
    auto border = Box(0, 0, w, h, ink, radius, 0.f);
    border.SetName("focus-ring");
    border.SetBorderlineColor(ColorOf(white));
    border.SetBorderlineWidth(4 * scale);
    border.SetBorderlineOffset(-1.f);
    return border;
  }

  void ShelfFocus()
  {
    // The outline stays on the canvas as posters slide behind the still.
    if(!shelfRing)
    {
      shelfRing = Outline(wide, cardHeight, 14);
      shelfRing.SetRequestedX(active->frame.GetRequestedX());
      shelfRing.SetRequestedY(active->frame.GetRequestedY());
      if(dy) Track(shelfRing, Actor::Property::OPACITY, 0.f, 1.f);
    }
    else
      shelfRing.RaiseToTop();
  }

  void ProfilePicker()
  {
    Box(0, 0, 1920, 1080, 0x141414, 0).SetName("profile-picker");
    LabelAt("넷플릭스를 시청할 프로필을 선택하세요.", 0, 260, 1920, 100, 55, white, true, true);
    for(int i = 0; i < static_cast<int>(model.profiles.size()); ++i)
    {
      const auto& account = model.profiles[i];
      const bool  hot     = model.profileCursor == i;
      const float x       = 550 + 290 * i;
      if(hot) Box(x - 8, 418, 256, 256, white, 22).SetName("profile-selection");
      Box(x, 426, 240, 240, account.color, 16);
      Decorate(Photo(catalog.Icon("nav-smile"), 156, 156, true), x + 42, 468, 156, 156);
      LabelAt(account.name, x, 687, 240, 60, 33, hot ? white : 0xb4b4b4, hot, true);
      if(i == model.profile) LabelAt("현재 프로필", x, 751, 240, 44, 22, 0x999999, false, true);
    }
  }

  void SearchPage()
  {
    const auto& searchPanel = model.search;
    const auto& keys        = searchPanel.keys;
    const bool  content     = model.focus == BrowseModel::CONTENT;
    const bool  editor      = content && keys.result < 0;
    const int   count       = static_cast<int>(searchPanel.results.size());
    Box(margin, 154, 574, 72, 0x262627, 12).SetName("query");
    LabelAt(keys.input.empty() ? "제목 또는 장르 검색" : keys.query(), 84, 155, 536, 70, 28, keys.input.empty() ? 0xa6a6a6 : white);
    for(int i = 0; i <= SearchPanel::Keyboard::LastKey; ++i)
    {
      const float x = margin + i % SearchPanel::Keyboard::Columns * 83, y = 246 + i / SearchPanel::Keyboard::Columns * 72;
      const float width = i == SearchPanel::Keyboard::LastKey ? 159 : 76;
      const bool  hot   = editor && searchPanel.categoryCursor < 0 && i == keys.pos;
      const bool  mode  = i == 26 + keys.layout;
      Box(x, y, width, 65, hot ? white : mode ? 0x57575b
                                              : 0x202022,
          8)
        .SetName(hot ? "key-focus" : "key");
      LabelAt(keys.keyLabel(i), x, y, width, 65, i < 26 ? 29 : 21, hot ? ink : white, hot || mode, true);
    }
    LabelAt("카테고리", margin, 628, 574, 54, 29, white, true);
    const int first = std::max(0, (searchPanel.categoryCursor >= 0 ? searchPanel.categoryCursor : searchPanel.filter) - 4);
    for(int i = first; i < std::min(first + 5, static_cast<int>(searchPanel.categories.size())); ++i)
    {
      const bool  hot = editor && searchPanel.categoryCursor == i;
      const float y   = 696 + (i - first) * 68;
      if(hot || i == searchPanel.filter)
        Box(margin, y, 574, 62, hot ? white : 0x272729, 10).SetName(hot ? "genre-focus" : "genre-filter");
      LabelAt(searchPanel.categories[i], margin + 18, y, 480, 62, 26, hot ? ink : white, hot);
      if(i == searchPanel.filter) LabelAt("✓", margin + 503, y, 52, 62, 24, hot ? ink : white, true, true);
    }

    const std::string resultHeading = searchPanel.filter ? searchPanel.categories[searchPanel.filter] : (keys.input.empty() ? "추천 콘텐츠" : "검색 결과");
    LabelAt(resultHeading + "   ·   " + std::to_string(count) + "편", 700, 153, 1156, 68, 32, white, true);
    if(!count)
    {
      LabelAt("일치하는 작품이 없습니다.", 700, 485, 1156, 70, 38, white, true, true);
      LabelAt("검색어를 바꾸거나 전체 장르를 선택하세요.", 700, 561, 1156, 55, 26, 0xb8b8b8, false, true);
      return;
    }

    constexpr int   columns = SearchPanel::columns;
    const int       start   = std::max(0, keys.result / columns - 1) * columns;
    constexpr float w = 275, h = 385;
    for(int i = start; i < std::min(start + columns * 2, count); ++i)
    {
      const int   id = searchPanel.results[i];
      const auto& t  = catalog.items[id];
      const float x = 700 + (i - start) % columns * 293, y = 244 + (i - start) / columns * 404;
      OpenCard(0, id, x, y, w, h, 12, false);
      const bool hot = content && keys.result == i;
      parent.SetName(hot ? "result-focus" : "result");
      if(t.logo.empty())
      {
        Fade(0, h - 160, w, 160, false, 0.f, .96f, 12);
        LabelAt(t.name, 10, h - 108, w - 20, 96, 26, white, true, true, true);
      }
      if(hot) Outline(w, h, 12);
      parent = canvas;
    }
  }

  static std::string RatingText(Rating rating)
  {
    switch(rating)
    {
      case Rating::DISLIKE: return "맘에 안 들어요";
      case Rating::LIKE:    return "좋아요";
      case Rating::LOVE:    return "최고예요!";
      default:              return "평가하기";
    }
  }

  std::string Callout(ShelfKind kind) const
  {
    const auto& user = model.User();
    const int   id   = model.Selected();
    if(kind == ShelfKind::RANKING) return model.tab == HOME ? "오늘의 TOP 20" : "오늘의 TOP 10";
    if(kind == ShelfKind::TRAILERS) return "시청한 예고편";
    if(kind == ShelfKind::REMINDERS) return "✓  알림 설정";
    if(kind == ShelfKind::LIKED) return "✓  " + RatingText(model.CurrentRating());
    if(kind == ShelfKind::SAVED) return "✓  내가 찜한 작품";
    if(!catalog.items[id].callout.empty()) return catalog.items[id].callout;
    if(model.Saved()) return "✓  내가 찜한 작품";
    const auto rating = model.CurrentRating();
    if(rating == Rating::LIKE || rating == Rating::LOVE) return "✓  " + RatingText(rating);
    if(model.In(user.reminders)) return "✓  알림 설정";
    return SearchPanel::Genre(catalog.items[id]) + " 추천";
  }

  void Track(View v, Property::Index prop, float from, float to)
  {
    if(std::abs(from - to) < .01f) return;
    if(!motion)
    {
      motion = Animation::New(dx ? .20f : .245f);
      motion.SetEndAction(Animation::BAKE_FINAL);
    }
    auto frames = KeyFrames::New();
    frames.Add(0.f, from);
    frames.Add(1.f, to);
    motion.AnimateBetween(Property(v, prop), frames, AlphaFunction::EASE_OUT);
  }

  void ClearMotion()
  {
    dx         = 0;
    dy         = 0;
    slideSteps = 0;
    if(motion) motion.Clear();
    motion.Reset();
    for(auto& entry : retiring) entry.second.frame.Unparent();
    retiring.clear();
  }

  void Done(Animation done)
  {
    if(done != motion) return;
    motion.Reset();
    if(dx)
    {
      const int goal = model.column;
      if(slideSteps <= 0)
      {
        // A reversal should reveal the same front card, including its logo.
        const auto key       = retiring.begin()->first;
        auto       duplicate = cards.find(key);
        if(duplicate != cards.end())
        {
          duplicate->second.frame.Unparent();
          cards.erase(duplicate);
        }
        cards.merge(retiring);
      }
      // Keep at most one more step when a held key outruns rendering.
      int follow = 0;
      if(slideSteps > 1) follow = dx;
      if(slideSteps < 0) follow = -dx;
      model.column = model.shelves[model.row].Wrap(goal - follow);
      Draw(0, true);
      if(follow)
      {
        model.column = goal;
        MoveShelf(follow);
      }
      return;
    }
    ClearMotion();
  }

  void OpenCard(int row, int id, float x, float y, float w, float h, float radius, bool selected, bool prefetch = false)
  {
    const auto& title = catalog.items[id];
    auto&       c     = cards[{model.tab, row, id}];
    c.used            = true;
    const char* warmName = row == model.row ? "prefetch-current" : "prefetch-next";
    if(prefetch && c.prefetch)
    {
      c.frame.SetName(warmName);
      return;
    }
    const auto& path  = selected ? title.wide : title.poster;
    if(!c.frame)
    {
      c.frame = View::New();
      c.frame.SetClippingMode(ClippingMode::CLIP_TO_BOUNDING_BOX);
      c.frame.SetBackgroundColor(ColorOf(0x202024));
      c.photo = Photo(path, w, h, false, row);
      c.path  = path;
      c.frame.Add(c.photo);
      canvas.Add(c.frame);
    }
    else
    {
      // Keep the attached visual through portrait/wide changes. ImageView
      // displays its previous visual until the replacement is ready.
      for(auto n = c.frame.GetChildCount(); n > 0; --n)
      {
        auto child = c.frame.GetChildAt(n - 1);
        if(child != c.photo && child != c.logo && child != detailPreview) child.Unparent();
      }
      if(path != c.path)
      {
        images.Bind(c.photo, path, row);
        c.path = path;
      }
      c.frame.RaiseToTop();
    }
    if(!selected && c.logo)
    {
      c.logo.Unparent();
      c.logo.Reset();
    }
    const bool wasPrefetched = c.prefetch;
    c.prefetch = prefetch;
    if(prefetch != wasPrefetched) c.frame.SetVisible(!prefetch);
    if(prefetch)
    {
      // ATTACHED loads the image without drawing a frame or adding overlays.
      c.frame.SetName(warmName);
      Place(c.frame, x, y, w, h, radius);
      Place(c.photo, 0, 0, w, h, radius);
      return;
    }
    const auto  pos      = c.frame.GetCurrentProperty<Vector3>(Actor::Property::POSITION);
    const auto  oldSize  = c.frame.GetCurrentProperty<Vector3>(Actor::Property::SIZE);
    const auto  oldWidth = wasPrefetched ? 0.f : oldSize.x;
    const float opacity  = c.frame.GetCurrentProperty<float>(Actor::Property::OPACITY);
    Place(c.frame, x, y, w, h, radius);
    Place(c.photo, 0, 0, w, h, radius);
    if(title.logo.empty())
    {
      // The shared sample photos are 16:9, including their poster variants.
      // Center-crop them explicitly when reusing the view at a new size.
      const float ratio = (w / h) / (16.f / 9.f);
      const float u = std::min(1.f, ratio), v = std::min(1.f, 1.f / ratio);
      c.photo.SetFittingMode(Ui::Image::FittingMode::FILL);
      c.photo.SetPixelArea(Vector4((1.f - u) * .5f, (1.f - v) * .5f, u, v));
    }
    c.frame.SetName(selected ? "selection" : row == model.row ? "poster"
                                                              : "peek");
    c.frame.SetProperty(Actor::Property::OPACITY, 1.f);
    if(dx)
    {
      // Each step spans one poster, even when a repeat starts before the
      // layout for the previous step has reached the render thread.
      Track(c.frame, Actor::Property::POSITION_X, (x + dx * (w + gap)) * scale, x * scale);
    }
    else if(dy && !oldWidth)
    {
      // Newly exposed posters on the bottom edge must not pass through
      // the row above them. The hero stays below the transparent header.
      const float offset = row < 0 ? 0.f : row > model.row ? 120.f
                                                           : dy * 300.f;
      Track(c.frame, Actor::Property::POSITION_Y, (y + offset) * scale, y * scale);
      Track(c.frame, Actor::Property::OPACITY, .05f, 1.f);
    }
    else if(dy)
    {
      // Recover both axes on a direction change, including an interrupted
      // expansion. A shrinking frame needs the photo to cover it throughout.
      Track(c.frame, Actor::Property::POSITION_X, pos.x, x * scale);
      Track(c.frame, Actor::Property::POSITION_Y, pos.y, y * scale);
      Track(c.frame, Actor::Property::SIZE_WIDTH, oldWidth, w * scale);
      Track(c.frame, Actor::Property::SIZE_HEIGHT, oldSize.y, h * scale);
      Track(c.frame, Actor::Property::OPACITY, opacity, 1.f);
      const float cover = std::max(oldWidth / (w * scale), oldSize.y / (h * scale));
      if(cover > 1.001f)
      {
        // A size animation stretches the poster texture. Scale it uniformly
        // and let the rounded clipping frame crop the excess at both edges.
        Track(c.photo, Actor::Property::SCALE_X, cover, 1.f);
        Track(c.photo, Actor::Property::SCALE_Y, cover, 1.f);
        Track(c.photo, Actor::Property::POSITION_X, (oldWidth - w * scale * cover) * .5f, 0.f);
        Track(c.photo, Actor::Property::POSITION_Y, (oldSize.y - h * scale * cover) * .5f, 0.f);
      }
    }
    parent = c.frame;
    if(selected)
    {
      active     = &c;
      activeSize = Vector3(w, h, radius);
      ArmPreview();
    }
  }

  void ArmPreview()
  {
#ifdef NETFLIX_TV_VIDEO
    if(disableVideo || !active || !focused || !shown || model.focus != BrowseModel::CONTENT || Setting("NETFLIX_TV_AUTOPLAY") == "0") return;
    const auto& clip = catalog.items[model.Selected()].clip;
    if(clip.empty()) return;
    video.Arm(active->frame, clip, activeSize.x * scale, activeSize.y * scale, activeSize.z * scale);
#endif
  }

  bool CanPlay() const
  {
#ifdef NETFLIX_TV_VIDEO
    return !disableVideo && model.Selected() >= 0 && !catalog.items[model.Selected()].trailer.empty();
#else
    return false;
#endif
  }

  void DetailButton(const char* name, const std::string& text, float y, bool selected, float height,
                    float x = 68, float width = 460, float size = 29)
  {
    auto button = View::New();
    button.SetName(name);
    button.SetBackgroundColor(selected ? ColorOf(white) : ColorOf(0x444448, .86f));
    Decorate(button, x, y, width, height, 12);
    LabelAt(text, x, y, width, height, size, selected ? ink : white, true, true);
  }

  void RatingButtons(float y, float height)
  {
    const auto current = model.CurrentRating();
    if(model.action != BrowseModel::LIKE)
    {
      DetailButton("like", (current == Rating::NONE ? "" : "✓  ") + RatingText(current), y, false, height);
      return;
    }
    float x = 68;
    for(auto rating : {Rating::DISLIKE, Rating::LIKE, Rating::LOVE})
    {
      const float width = rating == Rating::DISLIKE ? 240 : (rating == Rating::LIKE ? 146 : 180);
      const auto  text  = (rating == current ? "✓  " : "") + RatingText(rating);
      const bool  hot   = model.ratingCursor == rating;
      DetailButton(hot ? "rating-focus" : "rating-option", text, y, hot, height, x, width, 26);
      x += width + 10;
    }
  }

  void RestoreDetailUi()
  {
    if(detailFade)
    {
      // A key can arrive while the fade is still baking its final opacity.
      detailFade.SetEndAction(Animation::DISCARD);
      detailFade.Clear();
      detailFade.Reset();
    }
    if(detailUi) detailUi.SetProperty(Actor::Property::OPACITY, 1.f);
  }

  void EndDetailPreview()
  {
    if(detailTimer) detailTimer.Stop();
    detailTimer.Reset();
    RestoreDetailUi();
    if(detailPreview)
    {
      video.Stop();
      detailPreview.Unparent();
      detailPreview.Reset();
    }
  }

#ifdef NETFLIX_TV_VIDEO
  bool HideDetailUi()
  {
    if(!detailPreview || !detailUi || detailFade) return false;
    // Count actual playback time. Slow preparation or a failed movie must
    // never hide the controls over a still.
    if(video.PositionMs() - detailInputMs < 3000) return true;
    detailFade = Animation::New(.35f);
    detailFade.AnimateTo(Property(detailUi, Actor::Property::OPACITY), 0.f, AlphaFunction::EASE_OUT);
    detailFade.Play();
    return false;
  }

  void RevealDetailUi()
  {
    RestoreDetailUi();
    detailInputMs = video.PositionMs();
    detailTimer.Start();
  }

  void StartDetailPreview()
  {
    if(!focused || !shown || !CanPlay() || Setting("NETFLIX_TV_AUTOPLAY") == "0") return;
    detailPreview = View::New();
    detailPreview.SetName("detail-video");
    Place(detailPreview, 0, 0, 1920, 1080);
    active->frame.Add(detailPreview);
    detailUi.RaiseToTop();
    // A single muted trailer fills the frame behind the left gradient.
    // Hiding or restoring the UI never reopens it or records watch history.
    video.Play(detailPreview, catalog.items[model.Selected()].trailer, 1920 * scale, 1080 * scale, 0,
               [this](bool)
    { EndDetailPreview(); }, true);
    detailTimer = Timer::New(100);
    detailTimer.TickSignal().Connect(this, &BrowseView::HideDetailUi);
    RevealDetailUi();
    LayoutOffscreen();
  }

  void SetPaused(bool pause)
  {
    video.Pause(pause);
    if(controls) controls.Unparent();
    controls.Reset();
    if(!pause) return;
    controls = View::New();
    controls.SetName("paused");
    Place(controls, 0, 0, 1920, 1080);
    playback.Add(controls);
    parent = controls;
    Fade(0, 650, 1920, 430, false, 0.f, .96f);
    LabelAt("일시정지", 86, 770, 900, 50, 27, 0xdddddd);
    LabelAt(catalog.items[model.Selected()].name, 84, 825, 1630, 90, 54, white, true);
    Progress(86, 930, 1748, video.Percent());
    LabelAt("확인  ·  계속 재생      뒤로  ·  작품 정보", 86, 945, 1350, 60, 27);
#ifdef NETFLIX_TV_AUDIO
    LabelAt(video.Muted() ? "M  ·  음소거 해제" : "M  ·  음소거", 1500, 945, 350, 60, 27, white, false, true);
#endif
    parent = canvas;
    LayoutOffscreen();
  }

  void ShowPlayer()
  {
    const bool opening = !playback;
    if(opening)
    {
      playback = View::New();
      playback.SetName("player");
      playback.SetBackgroundColor(ColorOf(0));
      canvas.Add(playback);
    }
    Place(playback, 0, 0, 1920, 1080);
    playback.RaiseToTop();
    if(opening)
    {
      const int startMs = model.action == BrowseModel::RESTART ? 0 : model.ResumeMs();
      video.Play(playback, catalog.items[model.Selected()].trailer, 1920 * scale, 1080 * scale, startMs, [this](bool played)
      {
        if(played) model.RecordPlayback(100);
        model.Key("Escape");
        Draw();
        if(!played)
        {
          LabelAt("영상을 재생할 수 없습니다.", 560, 646, 950, 54, 27);
          LayoutOffscreen();
        }
      });
      if(!focused || !shown) SetPaused(true);
    }
    else
    {
      video.Resize(1920 * scale, 1080 * scale);
      if(video.Paused()) SetPaused(true);
    }
  }
#endif

  void TitleMark(float x, float bottom, float maxW, float maxH)
  {
    const auto& t = catalog.items[model.Selected()];
    if(t.logo.empty())
      LabelAt(t.name, x, bottom - maxH, maxW, maxH, std::min(maxH * .55f, maxW / 8.f), white, true);
    else
    {
      const float w = std::min(maxW, maxH * t.logoRatio);
      const float h = w / t.logoRatio;
      if(!active->logo) active->logo = Photo(t.logo, w, h, true, model.row);
      if(active->logo.GetParent() != parent)
      {
        if(active->logo.GetParent()) active->logo.Unparent();
        parent.Add(active->logo);
      }
      active->logo.RaiseToTop();
      Place(active->logo, x, bottom - h, w, h);
    }
  }

  void EpisodeList()
  {
    const auto& counts = model.Seasons();
    const auto& choice = model.pendingEpisode;
    const int total = counts[choice.season];
    Box(0, 0, 1920, 1080, ink, 0, .84f).SetName("episode-list");
    Fade(0, 0, 1360, 1080, true, 1.f, 0.f);
    TitleMark(78, 240, 540, 147);
    LabelAt("시즌 및 회차", 78, 298, 530, 64, 36, white, true);
    for(int i = 0; i < static_cast<int>(counts.size()); ++i)
    {
      const float y = 396 + 94 * i;
      const bool current = i == choice.season;
      const bool hot = current && !model.episodeColumn;
      if(current) Box(78, y, 506, 80, hot ? white : 0x383839, 12).SetName("season-selection");
      LabelAt("시즌 " + std::to_string(i + 1), 106, y, 245, 80, 31, hot ? ink : white, current);
      LabelAt("회차 " + std::to_string(counts[i]) + "개", 370, y, 202, 80, 25, hot ? ink : 0xc6c6c6, false, true);
    }
    LabelAt("시즌 " + std::to_string(choice.season + 1), 766, 72, 680, 74, 43, white, true);
    LabelAt(std::to_string(choice.number + 1) + " / " + std::to_string(total), 1554, 72, 207, 74, 28, 0xbdbdbd, false, true);
    const int first = std::clamp(choice.number - 3, 0, std::max(0, total - 7));
    for(int i = first; i < std::min(total, first + 7); ++i)
    {
      const float y = 175 + (i - first) * 110;
      const bool current = i == choice.number;
      const bool hot = current && model.episodeColumn;
      Box(766, y, 1002, 98, hot ? white : current ? 0x393939 : 0x212122, 12, hot ? 1.f : .92f)
        .SetName(hot ? "episode-focus" : "episode-row");
      LabelAt(std::to_string(i + 1) + "화", 804, y, 540, 98, 32, hot ? ink : white, true);
      if(i == model.currentEpisode.number && choice.season == model.currentEpisode.season)
        LabelAt("선택한 회차", 1518, y, 222, 98, 25, hot ? ink : 0xd0d0d0, false, true);
    }
    LabelAt("회차를 선택하면 작품 상세로 돌아갑니다. 재생은 예고편만 지원합니다.", 766, 965, 1090, 54, 24, 0xcfcfcf);
  }

  void Hero(bool detail)
  {
    const auto& title = catalog.items[model.Selected()];
    if(detail)
    {
      OpenCard(model.row, model.Selected(), 0, 0, 1920, 1080, 0, true);
      detailUi = View::New();
      detailUi.SetName("detail-ui");
      Decorate(detailUi, 0, 0, 1920, 1080);
      parent = detailUi;
      if(model.focus == BrowseModel::EPISODE_LIST)
      {
        EpisodeList();
        parent = canvas;
        return;
      }
#ifdef NETFLIX_TV_VIDEO
      if(detailPreview)
      {
        Place(detailPreview, 0, 0, 1920, 1080);
        video.Resize(1920 * scale, 1080 * scale);
        RevealDetailUi();
      }
#endif
      Box(0, 0, 490, 1080, ink, 0, .97f);
      Fade(490, 0, 940, 1080, true, .97f, 0.f);
      Fade(0, 460, 1920, 620, false, 0.f, .48f);
      TitleMark(68, 406, 690, 215);
      LabelAt(title.info, 68, 436, 1100, 52, 28, white, true);
      LabelAt(title.story, 68, 505, 935, 102, 31, 0xeeeeee, false, false, true);
      const bool  playable   = CanPlay();
      const bool  resume     = playable && model.ResumeMs() > 0;
      const bool  series     = !title.episodes.empty();
      const bool  watching   = model.FromWatching();
      const int   count      = 3 + playable + resume + series + watching;
      const float buttonStep = std::min(94.f, std::floor(448.f / count));
      const float height     = buttonStep - (count > 5 ? 10.f : 14.f);
      float       y          = count >= 5 ? 606.f : 640.f;
      if(playable)
      {
        DetailButton("play", resume ? "▶  이어서 재생" : "▶  예고편 재생", y, model.action == BrowseModel::PLAY, height);
        y += buttonStep;
        if(resume)
        {
          DetailButton("restart", "처음부터 재생", y, model.action == BrowseModel::RESTART, height);
          y += buttonStep;
        }
      }
      if(series)
      {
        const auto& choice = model.currentEpisode;
        const auto caption = "시즌 " + std::to_string(choice.season + 1) + " · " + std::to_string(choice.number + 1) + "화     회차 보기";
        DetailButton("episodes", caption, y, model.action == BrowseModel::EPISODES, height);
        y += buttonStep;
      }
      DetailButton("save", model.Saved() ? "✓  찜한 리스트에서 삭제" : "＋  찜한 리스트에 추가", y, model.action == BrowseModel::SAVE, height);
      RatingButtons(y + buttonStep, height);
      DetailButton("remind", model.In(model.User().reminders) ? "✓  알림 해제" : "알림 설정", y + 2 * buttonStep, model.action == BrowseModel::REMIND, height);
      if(watching)
      {
        const bool hidden = model.User().hiddenFromWatching[model.Selected()];
        DetailButton(hidden ? "undo-remove" : "remove-watching", hidden ? "삭제 취소" : "시청 중인 콘텐츠에서 삭제",
                     y + 3 * buttonStep, model.action == BrowseModel::REMOVE_WATCHING, height);
      }
      parent = canvas;
      return;
    }
    Fade(0, 0, 1920, 980, false, 1.f, 1.f, 0, 0x0c3444);
    OpenCard(-1, model.Selected(), margin, 140, 1792, 764, 24, true);
    Fade(0, 0, 1150, 764, true, .58f, 0.f, 24);
    Fade(0, 426, 1792, 338, false, 0.f, .83f, 24);
    LabelAt("N", 32, 499, 34, 48, 34, 0xe50914, true);
    LabelAt("시 리 즈", 67, 501, 180, 45, 20, 0xeeeeee, true);
    TitleMark(32, 664, 545, 121);
    LabelAt(title.info, 32, 685, 1370, 50, 25, white, true);
    parent = canvas;
    ShelfAt(0, 1000, true);
  }

  void MoveShelf(int direction)
  {
    if(dx)
    {
      // Count input relative to this slide. Wrapped columns cannot tell
      // a reversal from a repeat, especially on a two-title shelf.
      slideSteps += direction * dx;
      motion.SetSpeedFactor(slideSteps <= 0 ? -2.f : slideSteps > 1 ? 2.5f
                                                                    : 1.f);
      return;
    }
    const auto& shelf = model.shelves[model.row];
    const int   from  = shelf.Wrap(model.column - direction);
    if(motion)
    {
      // Settle an interrupted vertical move before sliding this row.
      const int goal = model.column;
      model.column   = from;
      Draw();
      model.column = goal;
    }
    if(!active || !shelfRing) return;

    video.Stop();
    slideSteps = 1;
    dx         = direction;
    // Keep the entire outgoing selection in front. On a leftward move a
    // separate portrait of this title emerges from underneath the still.
    retiring.insert(cards.extract(CardKey{model.tab, model.row, shelf.items[from]}));
    ShelfAt(model.row, 202, false);
    active->frame.RaiseToTop();
    shelfRing.RaiseToTop();
    LayoutOffscreen();
    motion.FinishedSignal().Connect(this, &BrowseView::Done);
    motion.Play();
    ScheduleImageLog();
  }

  void ShelfAt(int row, float y, bool peek)
  {
    const auto& shelf = model.shelves[row];
    if(peek) LabelAt(shelf.name, margin, y - 66, 1550, 54, 34, 0x999999, true);
    // At rest the first slot is the wide selection. During a slide the
    // outgoing still stays in front of the moving strip of portraits.
    const int   count = static_cast<int>(shelf.items.size());
    const float pitch = PosterWidth() + gap;
    const int   first = peek ? 0 : model.column + (dx < 0 ? 1 : 0);
    float       x     = dx ? margin + wide + gap - (dx > 0 ? pitch : 0.f) : margin;
    const float limit = 1920.f + (dx < 0 ? pitch : 0.f);
    int slot = 0;
    for(; slot < count && x < limit; ++slot)
    {
      const int   index    = shelf.Wrap(first + slot);
      const int   id       = shelf.items[index];
      const auto& t        = catalog.items[id];
      const bool  selected = !peek && !dx && slot == 0;
      const float w        = selected ? wide : peek ? peekWidth
                                                    : PosterWidth();
      const float h        = peek && catalog.local ? peekWidth * 1.4f : cardHeight;
      OpenCard(row, id, x, y, w, h, 14, selected);
      if(peek)
        Box(0, 0, w, h, ink, 14, .44f);
      else if(selected)
      {
        Fade(0, 222, w, 290, false, 0.f, .90f, 14);
        const bool watching = shelf.kind == ShelfKind::WATCHING;
        TitleMark(30, watching ? 415 : 471, t.logo.empty() ? 600 : 485, 122);
        if(!watching)
        {
          const auto text  = Callout(shelf.kind);
          auto       badge = LabelAt(text, w - 254, 425, 226, 54, text.size() > 24 ? 21 : 23, white, true, true);
          badge.SetCornerRadius(8 * scale);
          badge.SetBackgroundColor(ColorOf(ink, .8f));
        }
      }
      else if(t.logo.empty())
      {
        Fade(0, 260, w, 252, false, 0.f, .95f, 14);
        LabelAt(t.name, 10, 375, w - 20, 110, 29, white, true, true, true);
      }
      if(shelf.kind == ShelfKind::RANKING)
      {
        // Keep the printed mark at the top left of local posters visible.
        Box(w - 92, 0, 72, 84, 0xe50914, 8).SetName("rank");
        LabelAt(std::to_string(index + 1), w - 92, 1, 72, 80, 48, white, true, true).SetName("rank-number");
      }
      if(!peek && shelf.kind == ShelfKind::WATCHING)
      {
        const int percent = model.User().percent[id];
        // Keep the bar legible on bright posters. Only the focused card
        // has a caption, and only actual playback has a saved timestamp.
        const float top = h - (selected ? 78.f : 34.f);
        Box(0, top, w, h - top, ink, 0, .87f);
        Progress(22, top + 13, w - 44, percent);
        if(selected)
        {
          std::string caption = std::to_string(percent) + "% 시청";
          const int seconds = model.ResumeMs() / 1000;
          if(seconds > 0)
            caption += "   ·   " + std::to_string(seconds / 60) + (seconds % 60 < 10 ? ":0" : ":") + std::to_string(seconds % 60) + "부터 이어보기";
          LabelAt(caption, 22, top + 23, w - 44, 50, 24, white, true, true).SetName("watch-position");
        }
      }
      parent = canvas;
      x += w + gap;
    }
    if(model.tab == HOME && !dx)
    {
      // Keep two previous titles and fill the remaining slots ahead. Reuse
      // the same attached ImageView when a poster slides into the viewport.
      const int total  = std::min(count, 9);
      const int behind = std::min(2, total - slot);
      for(int offset = -behind; offset < total - behind; ++offset)
      {
        if(offset >= 0 && offset < slot) continue;
        const int id = shelf.items[shelf.Wrap(first + offset)];
        OpenCard(row, id, 1920.f, y, PosterWidth(), cardHeight, 14, false, true);
      }
    }
  }

  // OffscreenWindow has no Ui Window layout controller. This is also
  // needed when the pause controls appear outside the main Draw pass.
  void LayoutOffscreen()
  {
    if(window) return;
    canvas.Measure(viewport.width, viewport.height);
    canvas.Arrange({canvas.GetRequestedX(), canvas.GetRequestedY(), 1920 * scale, 1080 * scale});
  }

  void Draw(int vertical = 0, bool arrived = false)
  {
    const bool playing = model.focus == BrowseModel::PLAYER;
    if(model.focus != BrowseModel::DETAIL) EndDetailPreview();
    detailUi.Reset();
    if(!playing)
    {
      if(!detailPreview) video.Stop();
      if(playback) playback.Unparent();
      controls.Reset();
      playback.Reset();
    }
    const bool sameShelf = arrived && info && story;
    active               = nullptr;
    // A reversal can reclaim the still and logo before their exit finishes.
    if(vertical < 0) cards.merge(retiring);
    ClearMotion();
    const auto size = viewport;
    if(size.width <= 0 || size.height <= 0) return;
    dy    = vertical;
    scale = std::min(size.width / 1920.f, size.height / 1080.f);
    Place(canvas, (size.width / scale - 1920) / 2, (size.height / scale - 1080) / 2, 1920, 1080);
    parent = canvas;
    if(!dy && !arrived && header)
    {
      header.Unparent();
      heading.Reset();
      header.Reset();
    }
    if(!sameShelf)
    {
      for(auto& view : labels) view.Unparent();
      labels.clear();
      shelfRing.Reset();
      info.Reset();
      story.Reset();
    }
    for(auto& entry : cards)
      entry.second.used = sameShelf && std::get<1>(entry.first) == model.row + 1;
    const bool detail  = model.focus == BrowseModel::DETAIL || model.focus == BrowseModel::EPISODE_LIST || playing;
    const bool picking = model.focus == BrowseModel::PROFILES;
    if(picking)
      ProfilePicker();
    else if(!detail && model.tab == SEARCH)
      SearchPage();
    else if(detail || model.row < 0)
      Hero(detail);
    else
    {
      ShelfAt(model.row, 202, false);
      if(model.focus == BrowseModel::CONTENT) ShelfFocus();
      const auto& t = catalog.items[model.Selected()];
      if(sameShelf)
      {
        info.SetText(t.info.c_str());
        story.SetText(t.story.c_str());
      }
      else
      {
        info  = LabelAt(t.info, margin, 736, 1470, 51, 26, white, true);
        story = LabelAt(t.story, margin, 790, 910, 92, 31, 0xbdbdbd, false, false, true);
        if(model.row + 1 < static_cast<int>(model.shelves.size())) ShelfAt(model.row + 1, 973, true);
      }
    }
    for(auto it = cards.begin(); it != cards.end();)
    {
      if(it->second.used)
      {
        ++it;
        continue;
      }
      auto       v   = it->second.frame;
      const auto row = std::get<1>(it->first);
      if(dy > 0 && row == model.row - 1 && !it->second.prefetch)
      {
        auto pos = v.GetCurrentProperty<Vector3>(Actor::Property::POSITION);
        Track(v, Actor::Property::POSITION_Y, pos.y, pos.y - (row < 0 ? 798 : 771) * scale);
        // Clear() bakes the old animation's target. Override that target
        // with the visible geometry while the card leaves the viewport.
        const auto current = v.GetCurrentProperty<Vector3>(Actor::Property::SIZE);
        if(current.x > 0)
        {
          Track(v, Actor::Property::SIZE_WIDTH, current.x, v.GetRequestedWidth());
          Track(v, Actor::Property::SIZE_HEIGHT, current.y, v.GetRequestedHeight());
        }
        Track(v, Actor::Property::OPACITY, v.GetCurrentProperty<float>(Actor::Property::OPACITY), 0.f);
        retiring.emplace(it->first, std::move(it->second));
      }
      else
        v.Unparent();
      it = cards.erase(it);
    }
    if(!detail && !picking) Header();
#ifdef NETFLIX_TV_VIDEO
    if(playing) ShowPlayer();
#endif
    LayoutOffscreen();
    if(motion)
    {
      motion.FinishedSignal().Connect(this, &BrowseView::Done);
      motion.Play();
    }
    ScheduleImageLog();
  }

  void WindowStateChanged()
  {
    if(!focused || !shown)
    {
      StopTour();
      EndDetailPreview();
#ifdef NETFLIX_TV_VIDEO
      if(playback)
      {
        SetPaused(true);
        return;
      }
#endif
      video.Stop();
    }
    else
      Draw();
  }

  void Focus(Window, bool value)
  {
    focused = value;
    WindowStateChanged();
  }
  void Visibility(Window, bool value)
  {
    shown = value;
    WindowStateChanged();
  }
  void Resize(Window target, Window::WindowSize)
  {
    viewport = target.GetPositionSize();
    Draw();
  }

  void Key(Window, KeyEvent event)
  {
    if(event.GetState() != KeyEvent::DOWN) return;
    std::string key = event.GetKeyName().CStr();
    if(IsKey(event, DALI_KEY_ESCAPE) || IsKey(event, DALI_KEY_BACK)) key = "Escape";
    Dispatch(key);
  }

public:
  void Dispatch(const std::string& key)
  {
    StopTour();
    HandleKey(key);
  }

private:
  void HandleKey(const std::string& key)
  {
    const int  row = model.row, col = model.column, tab = model.tab, cursor = model.cursor;
    const auto focus = model.focus;
#ifdef NETFLIX_TV_VIDEO
    if(focus == BrowseModel::DETAIL && detailFade && key != "Home" && key != "q" && key != "Q")
    {
      // The first key brings back the controls without activating a hidden action.
      RevealDetailUi();
      return;
    }
    if(focus == BrowseModel::PLAYER && (key == "Escape" || key == "BackSpace" || key == "Home") && video.Percent())
      model.RecordPlayback(video.Percent(), video.PositionMs());
#endif
    if(!model.Key(key, CanPlay()))
    {
      video.Stop();
      if(application) application.Quit();
      return;
    }
#ifdef NETFLIX_TV_VIDEO
    if(focus == BrowseModel::PLAYER && model.focus == focus)
    {
      if(focused && shown && (key == "Return" || key == "KP_Enter" || key == "space"))
        SetPaused(!video.Paused());
#ifdef NETFLIX_TV_AUDIO
      if(focused && shown && (key == "m" || key == "M"))
      {
        video.ToggleMute();
        if(video.Paused()) SetPaused(true);
      }
#endif
      return;
    }
#endif
    const bool moved = tab != SEARCH && focus == BrowseModel::CONTENT && model.focus == focus && tab == model.tab && key != "Home";
    if(moved && row == model.row && col == model.column) return;
    if(focus == BrowseModel::MENU && model.focus == focus && cursor == model.cursor) return;
    if(moved && col != model.column && row == model.row)
      MoveShelf(key == "Right" ? 1 : -1);
    else
      Draw(moved ? model.row - row : 0);
#ifdef NETFLIX_TV_VIDEO
    if(focus == BrowseModel::CONTENT && model.focus == BrowseModel::DETAIL) StartDetailPreview();
#endif
  }

private:
  bool                    autoTour;
  Timer                   tour;
  size_t                  step{};
  PositionSize            viewport{};
  Catalog                 catalog;
  BrowseModel             model{catalog};
  ImageTrace              images;
  Timer                   imageTimer;
  Application             application;
  Window                  window;
  float                   scale{1.f};
  int                     dx{}, dy{};
  int                     slideSteps{};
  bool                    focused{true}, shown{true};
  View                    canvas, parent, header, shelfRing;
  Label                   info, story, heading;
  ImageView               search, profile;
  std::vector<View>       labels;
  std::map<CardKey, Card> cards, retiring;
  Card*                   active{};
  Vector3                 activeSize;
  Animation               motion;
  View                    playback, controls;
  View                    detailPreview, detailUi;
  Timer                   detailTimer;
  Animation               detailFade;
  int                     detailInputMs{};
  const bool              disableVideo{Enabled("NETFLIX_TV_NO_VIDEO")};
  VideoPlayer             video;
};
} // namespace NetflixTv
