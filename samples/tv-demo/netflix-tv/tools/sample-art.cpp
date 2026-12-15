// SPDX-License-Identifier: Apache-2.0
// Host-only workload generator. No downloaded artwork is copied into the fixtures.
#include <algorithm>
#include <cstdint>
#include <future>
#include <iostream>
#include <random>
#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <webp/encode.h>
#include "../catalog.h"

namespace
{
struct Target
{
  int w, h, bytes;
};

void Lettering(cairo_t* cr, const std::string& text, int w, int h, bool logo, int id)
{
  cairo_select_font_face(cr, id % 3 ? "Noto Sans CJK KR" : "Noto Serif CJK KR", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
  cairo_set_font_size(cr, 80);
  cairo_text_extents_t ext;
  cairo_text_extents(cr, text.c_str(), &ext);
  if(ext.width <= 0 || ext.height <= 0) throw std::runtime_error("No glyphs in title");
  const double scale = std::min(w * .89 / ext.width, h * (logo ? .86 : .16) / ext.height);
  cairo_translate(cr, w * .5, h * (logo ? .50 : .815));
  cairo_scale(cr, scale, scale);
  cairo_move_to(cr, -ext.width * .5 - ext.x_bearing, -ext.height * .5 - ext.y_bearing);
  cairo_text_path(cr, text.c_str());
  cairo_set_line_width(cr, 3.0);
  cairo_set_source_rgba(cr, 0, 0, 0, .72);
  cairo_stroke_preserve(cr);
  cairo_set_source_rgb(cr, 1, id % 4 ? 1 : .84, id % 4 ? 1 : .54);
  cairo_fill(cr);
}

void Render(const NetflixTv::Artwork& item, const std::string& dest, Target size, int id, int role)
{
  const auto [w, h, bytes] = size;
  const bool logo = role == 2;
  std::vector<uint32_t> pixels(w * h);
  if(!logo)
  {
    auto* image = gdk_pixbuf_new_from_file((role ? item.wide : item.poster).c_str(), nullptr);
    if(!image) throw std::runtime_error("Cannot read TV Home fixture");
    const int    sw = gdk_pixbuf_get_width(image), sh = gdk_pixbuf_get_height(image);
    const double scale = std::max(double(w) / sw, double(h) / sh) * (1. + (id % 5) * .018);
    const double x = (w - sw * scale) * (.38 + (id % 7) * .04);
    const double y = (h - sh * scale) * .5;
    auto* scaled = gdk_pixbuf_new(GDK_COLORSPACE_RGB, false, 8, w, h);
    gdk_pixbuf_scale(image, scaled, 0, 0, w, h, x, y, scale, scale, GDK_INTERP_BILINEAR);
    g_object_unref(image);
    // A small, reproducible luminance grain keeps upscaled JPEGs from
    // compressing like a flat placeholder at the measured WebP sizes.
    std::mt19937 rng(id + role * 4096);
    for(int row = 0; row < h; ++row)
    {
      auto* p = gdk_pixbuf_get_pixels(scaled) + row * gdk_pixbuf_get_rowstride(scaled);
      double fade = role ? 1.0 : std::clamp((1.06 - double(row) / h) * 1.9, .10, 1.);
      for(int col = 0; col < w; ++col, p += 3)
      {
        const int grain = int(rng() % 23) - 11;
        auto component = [&](int i) { return uint32_t(std::clamp(int(p[i] * fade) + grain, 0, 255)); };
        pixels[row * w + col] = 0xff000000u | component(0) << 16 | component(1) << 8 | component(2);
      }
    }
    g_object_unref(scaled);
  }
  if(role != 1)
  {
    auto* surface = cairo_image_surface_create_for_data(reinterpret_cast<unsigned char*>(pixels.data()), CAIRO_FORMAT_ARGB32, w, h, w * 4);
    auto* cr = cairo_create(surface);
    Lettering(cr, item.name, w, h, logo, id);
    cairo_surface_flush(surface);
    const auto status = cairo_status(cr);
    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    if(status != CAIRO_STATUS_SUCCESS) throw std::runtime_error(cairo_status_to_string(status));
  }

  WebPConfig config;
  WebPPicture picture;
  if(!WebPConfigInit(&config) || !WebPPictureInit(&picture)) throw std::runtime_error("libwebp version mismatch");
  config.method = 3;
  config.target_size = bytes;
  config.pass = 7;
  picture.width = w;
  picture.height = h;
  picture.use_argb = 1;
  // Cairo stores premultiplied ARGB. WebP takes straight alpha.
  if(logo)
  {
    std::mt19937 grain(id);
    for(auto& v : pixels)
    {
      auto a = v >> 24;
      if(!a) continue;
      auto channel = [&](unsigned shift) { return (((v >> shift) & 255) * 255 / a) << shift; };
      // Slightly textured ink, keeping the transparent background untouched.
      const auto ink = std::min(a, 255u - unsigned(grain() % 32));
      v = (ink << 24) | channel(16) | channel(8) | channel(0);
    }
  }
  picture.argb = pixels.data();
  picture.argb_stride = w;
  std::ofstream file(dest, std::ios::binary);
  picture.custom_ptr = &file;
  picture.writer = [](const uint8_t* data, size_t length, const WebPPicture* pic) -> int {
    return static_cast<std::ofstream*>(pic->custom_ptr)->write(reinterpret_cast<const char*>(data), length).good();
  };
  const bool ok = WebPEncode(&config, &picture);
  WebPPictureFree(&picture);
  file.close();
  if(!ok || !file) throw std::runtime_error("Cannot encode " + dest);
}
} // namespace

int main(int argc, char** argv)
try
{
  if(argc != 2) throw std::runtime_error("Expected a new output directory");
  std::array<std::vector<Target>, 3> targets;
  int role;
  Target t;
  while(std::cin >> role >> t.w >> t.h >> t.bytes)
  {
    if(t.w < 1 || t.h < 1 || t.w > 4096 || t.h > 2160 || t.bytes <= 0) throw std::runtime_error("Bad target");
    targets.at(role).push_back(t);
  }
  for(const auto& group : targets)
    if(group.empty()) throw std::runtime_error("Empty target group");
  const NetflixTv::Catalog catalog("");
  const auto first = std::size(NetflixTv::titles);
  const std::string root = std::string(argv[1]) + "/";
  std::ofstream manifest(root + "art.tsv");
  std::vector<std::future<void>> workers;
  constexpr int jobs = 6;
  for(int i = 0; i < jobs; ++i)
    workers.emplace_back(std::async(std::launch::async, [&, i] {
      for(size_t id = first + i; id < catalog.items.size(); id += jobs)
      {
        const char* suffix[] = {"-poster.webp", "-wide.webp", "-logo.webp"};
        for(int k = 0; k < 3; ++k)
        {
          const auto& group = targets[k];
          Render(catalog.items[id], root + std::to_string(id) + suffix[k], group[(id - first) % group.size()], id, k);
        }
      }
    }));
  for(auto& work : workers) work.get();
  for(size_t id = first; id < catalog.items.size(); ++id)
  {
    const auto& logo = targets[2][(id - first) % targets[2].size()];
    manifest << id << '\t' << catalog.items[id].name << '\t' << logo.w << '\t' << logo.h << '\n';
  }
  manifest.close();
  if(!manifest) throw std::runtime_error("Cannot write art.tsv");
  return 0;
}
catch(const std::exception& e)
{
  std::cerr << e.what() << '\n';
  return 1;
}
