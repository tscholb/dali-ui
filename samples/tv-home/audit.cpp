// SPDX-License-Identifier: Apache-2.0
#include <dali/dali.h>
#include <dali/devel-api/adaptor-framework/image-loading-devel.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include "home-model.h"
namespace TvHome
{
namespace
{
void require(bool ok, const string& msg)
{
  if(!ok) throw std::runtime_error(msg);
}
} //namespace
void exercise(const Library& lib)
{
  Model m(lib);
  auto  check = [&]
  {
    std::set<string> seen;
    for(const auto& n : m.scene())
    {
      require(seen.insert(n.key).second, "duplicate node " + n.key);
      if(n.kind == Kind::Image) require(bool(std::ifstream(lib.root + n.content)), "missing " + n.content);
      require(n.w > 0 && n.h > 0, "invalid geometry");
    }
  };
  for(auto& k : tour())
  {
    require(m.key(k), "unexpected quit");
    check();
  }
  require(m.state() == "0:0:0:-1:0:-1", "tour did not return home");
  for(int t = 0; t < 3; ++t)
  {
    m.key("Home");
    m.key("Up");
    for(int i = 0; i < t; i++) m.key("Right");
    m.key("Down");
    auto rows = m.rails();
    for(auto& items : rows)
    {
      m.key("Down");
      require(m.current() == items.front(), "first card");
      for(size_t i = 1; i < items.size(); i++)
      {
        m.key("Right");
        require(m.current() == items[i], "card navigation");
        check();
      }
      m.key("Right");
      require(m.current() == items.back(), "right edge");
      for(size_t i = 1; i < items.size(); i++) m.key("Left");
    }
  }
  m.key("Home");
  m.key("Down");
  const auto savedId = m.current();
  m.key("Return");
  m.key("Return");
  m.key("Escape");
  require(m.saved.count(savedId), "save");
  m.key("Left");
  for(int i = 0; i < 3; ++i) m.key("Down");
  m.key("Return");
  require(m.favorites && m.current() == savedId, "favorites");
  m.key("Return");
  m.key("Return");
  require(m.saved.empty() && m.row == 0, "unsave");
  check();
  m.key("Home");
  m.key("c");
  m.key("g");
  check();
  size_t        count = 0;
  std::set<int> ids;
  for(auto& n : m.scene())
    if(n.key.rfind("load", 0) == 0)
    {
      ++count;
      ids.insert(n.id);
      require((n.kind == Kind::Gradient) == (lib.get(n.id).role == "gradient"), "gradient selected incorrectly");
    }
  require(count == lib.slots.size() && ids.size() == lib.byId.size(), "asset coverage");
  m.key("c");
  m.key("m");
  m.key("d");
  check();
  m.key("Down");
  m.key("Right");
  check();
  std::cout << "PASS: navigation, tabs, bookmarks, scene keys, gradient replacement and workload coverage\n";
}
// This diagnostic exercises the real DALi adaptor decoder. No window, retained pool or GPU.
void audit(const Library& lib, const string& file)
{
  std::ofstream csv(file);
  require(bool(csv), "Cannot open CSV " + file);
  csv << "path,codec,role,width,height,planes,layout,decoded_bytes,decode_us,gradient_max_alpha_error\n";
  std::map<string, uint64_t> totals;
  std::map<int, uint64_t>    bytes;
  std::map<string, int>      counts;
  uint64_t                   sum = 0, grads = 0;
  int                        worst = 0;
  for(auto& [id, a] : lib.byId)
  {
    std::vector<Dali::PixelBuffer> buf;
    auto                           start = std::chrono::steady_clock::now();
    Dali::LoadImagePlanesFromFile(lib.root + a.path, buf);
    auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start).count();
    require(!buf.empty() && bool(buf[0]), "DALi decode failed: " + a.path);
    require(int(buf[0].GetWidth()) >= a.w && int(buf[0].GetHeight()) >= a.h, "unexpected dimensions: " + a.path);
    uint64_t n = 0;
    string   layout;
    for(auto& p : buf)
    {
      require(bool(p), "empty plane: " + a.path);
      n += p.GetBufferSize();
      if(!layout.empty()) layout += "+";
      layout += std::to_string(p.GetWidth()) + "x" + std::to_string(p.GetHeight()) + "@" + std::to_string(int(p.GetPixelFormat()));
    }
    int err = -1;
    if(a.role == "gradient")
    {
      grads += n;
      require(buf[0].GetPixelFormat() == Dali::Pixel::RGBA8888, "gradient expected RGBA");
      const uint8_t* ptr = buf[0].GetBuffer();
      for(int y = 0; y < a.h; ++y)
        for(int x = 0; x < a.w; ++x)
        {
          float pos   = a.axis == "x" ? (x + .5f) / a.w : (y + .5f) / a.h;
          float t     = std::clamp((pos - a.start) / (a.end - a.start), 0.f, 1.f);
          auto  alpha = int(std::lround(255 * (a.axis == "x" ? 1 - t : t)));
          auto  pixel = ptr + y * buf[0].GetStrideBytes() + x * 4;
          require(!pixel[3] || (pixel[0] == 11 && pixel[1] == 15 && pixel[2] == 23), "non-uniform RGB " + a.path);
          err = std::max(err, std::abs(int(pixel[3]) - alpha));
        }
      worst = std::max(worst, err);
    }
    csv << a.path << ',' << a.format << ',' << a.role << ',' << a.w << ',' << a.h << ',' << buf.size() << ',' << layout << ',' << n << ',' << us << ',' << err << '\n';
    string type = a.format + " / " + std::to_string(buf.size()) + " plane(s)";
    totals[type] += n;
    counts[type]++;
    bytes[id] = n;
    sum += n;
  }
  std::cout << std::fixed << std::setprecision(3);
  for(auto& p : totals) std::cout << p.first << " : " << counts[p.first] << " files, " << p.second / 1048576. << " MiB\n";
  std::cout << "Unique source pixel buffers (sum, not RSS): " << sum / 1048576. << " MiB\nGradient buffers: " << grads / 1048576. << " MiB. Max analytic alpha error: " << worst << "/255\n";
  require(worst <= 1, "gradient does not match the supplied stop metadata");
  Model model(lib);
  for(int i = 0; i < 2; i++)
  {
    model.gradients = i;
    uint64_t      b = 0;
    std::set<int> seen;
    for(auto& e : model.scene())
      if(e.id >= 0 && seen.insert(e.id).second) b += e.kind == Kind::Gradient ? 512 * 4 : bytes.at(e.id);
    std::cout << "Home fixture payload " << (i ? "with 512x1 estimate" : "decoded") << " (excludes UI chrome): " << b / 1048576. << " MiB\n";
  }
}
} //namespace TvHome
