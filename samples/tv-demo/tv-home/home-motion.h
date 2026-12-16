// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <dali-ui-foundation/dali-ui-foundation.h>
#include <dali/public-api/animation/key-frames.h>
#include <cmath>
#include "home-model.h"

namespace TvHome
{
struct Node
{
  Element        spec;
  Dali::Ui::View view;
};

// One animation owns the shelf transforms. A new key takes over at the
// rendered position. No detached image or older batch of exits is queued.
class HomeMotion : public Dali::ConnectionTracker
{
  using Animation = Dali::Animation;
  using View      = Dali::Ui::View;
  using Vector3   = Dali::Vector3;
  using Actor     = Dali::Actor;

public:
  bool Running() const
  {
    return bool(animation);
  }
  const std::vector<Node>& Exiting() const
  {
    return exiting;
  }
  void RaiseExits()
  {
    for(auto& n : exiting) n.view.RaiseToTop();
  }

  void Begin(const Model& model, const Scene& scene, const std::map<string, Node>& current, float scale, bool resized, const string& key)
  {
    updating = resized || !key.empty();
    if(!updating) return; // A HUD timer tick must not rewind an animation.
    interrupted = Running();
    if(animation)
    {
      animation.Clear();
      animation.Reset();
      Release();
    }
    slide   = Vector3::ZERO;
    enabled = !resized && model.motion && !model.help && model.tab == tab &&
              (key == "Left" || key == "Right" || key == "Up" || key == "Down" ||
               key == "Return" || key == "KP_Enter" || key == "space");
    const bool vertical = model.row != row;
    const int  oldRow   = row;
    row                 = model.row;
    tab                 = model.tab;
    if(!enabled || model.panel != Panel::None || model.dialog >= 0) return;
    // Measure travel using matching, visible tiles only. A warm image is
    // parked at y=0 behind the opaque base, never the origin of a scroll.
    for(const auto& e : scene)
    {
      if(e.flow != Flow::Shelf || e.kind != Kind::Image) continue;
      auto it = current.find(e.key);
      if(it == current.end() || it->second.spec.flow != Flow::Shelf) continue;
      const auto& old   = it->second.spec;
      const float delta = vertical ? e.y - old.y : e.x - old.x;
      if(std::abs(delta) < 64.f) continue;
      if(!vertical && key != "Left" && key != "Right") continue;
      slide = vertical ? Vector3(0, delta * scale, 0) : Vector3(delta * scale, 0, 0);
      break;
    }
    // Some tab landing pages have no tiles in common with their first shelf.
    if(vertical && slide == Vector3::ZERO && (oldRow >= Model::FirstShelf || row >= Model::FirstShelf))
      slide.y = (key == "Up" ? 300.f : -300.f) * scale;
  }

  void Place(View view, const Element& e, const Element* previous, const Vector3& target, bool attached)
  {
    if(!updating && !attached) return;
    const bool    moving = enabled && updating && e.flow == Flow::Shelf;
    const bool    shared = previous && previous->flow == Flow::Shelf;
    const Vector3 zoom(e.zoom, e.zoom, 1.f);
    if(moving)
    {
      Vector3 start    = target - slide;
      Vector3 fromZoom = Vector3::ONE;
      if(shared && (!interrupted || view.GetCurrentProperty<Vector3>(Actor::Property::SIZE).x > 0.f))
      {
        // The requested layout is updated independently below. Use the
        // current transform so a fast reversal cannot jump to the old target.
        start    = view.GetCurrentProperty<Vector3>(Actor::Property::POSITION);
        fromZoom = view.GetCurrentProperty<Vector3>(Actor::Property::SCALE);
      }
      if(std::abs(start.x - target.x) > .51f || std::abs(start.y - target.y) > .51f)
        Track(view, Actor::Property::POSITION, start, target);
      if(fromZoom != zoom) Track(view, Actor::Property::SCALE, fromZoom, zoom);
      if(!shared && (e.zoom > 1.f || slide != Vector3::ZERO))
        Track(view, Actor::Property::OPACITY, .05f, 1.f);
      else if(interrupted && shared)
      {
        const float alpha = view.GetCurrentProperty<float>(Actor::Property::OPACITY);
        if(alpha < .999f) Track(view, Actor::Property::OPACITY, alpha, 1.f);
      }
    }
    if(!previous || previous->zoom != e.zoom || interrupted)
      view.SetProperty(Actor::Property::SCALE, zoom);
    if(interrupted && shared && !moving)
    {
      view.SetProperty(Actor::Property::POSITION, target);
      view.SetProperty(Actor::Property::OPACITY, 1.f);
    }
  }

  void Remove(Node& node, bool immediate)
  {
    // The solid focus frame would shine through a fading photo.
    if(!updating || !enabled || immediate || slide == Vector3::ZERO || node.spec.flow != Flow::Shelf || node.spec.focusFrame)
    {
      node.view.Unparent();
      return;
    }
    const auto pos = node.view.GetCurrentProperty<Vector3>(Actor::Property::POSITION);
    Track(node.view, Actor::Property::POSITION, pos, pos + slide);
    Track(node.view, Actor::Property::OPACITY, node.view.GetCurrentProperty<float>(Actor::Property::OPACITY), 0.f);
    exiting.push_back(std::move(node));
  }

  void Play()
  {
    if(updating && animation)
    {
      animation.FinishedSignal().Connect(this, &HomeMotion::Finish);
      animation.Play();
    }
  }

private:
  template<class T>
  void Track(View view, Dali::Property::Index index, const T& from, const T& to)
  {
    if(!animation)
    {
      animation = Animation::New(slide == Vector3::ZERO ? .16f : .24f);
      animation.SetEndAction(Animation::BAKE_FINAL);
    }
    auto frames = Dali::KeyFrames::New();
    frames.Add(0.f, from);
    frames.Add(1.f, to);
    animation.AnimateBetween(Dali::Property(view, index), frames, Dali::AlphaFunction::EASE_OUT);
  }
  void Release()
  {
    for(auto& n : exiting) n.view.Unparent();
    exiting.clear();
  }
  void Finish(Animation done)
  {
    if(done != animation) return;
    animation.Reset();
    Release();
  }
  Animation         animation;
  std::vector<Node> exiting;
  Vector3           slide = Vector3::ZERO;
  int               tab = -1, row = Model::Featured;
  bool              enabled = false, updating = false, interrupted = false;
};
} // namespace TvHome
