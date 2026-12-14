// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>
namespace TvHome
{
using std::string;
struct Asset
{
  int    slot{}, id{};
  string path;
  int    w{}, h{};
  string format, role;
  int    still{};
  string axis;
  float  start{}, end{};
};
struct Library
{
  string               root;
  std::vector<Asset>   slots;
  std::map<int, Asset> byId;
  std::array<int, 3>   covers{{-1, -1, -1}};
  int                  shadeX{-1}, shadeY{-1};
  explicit Library(string root);
  const Asset& get(int id) const
  {
    return byId.at(id);
  }
};
enum class Kind
{
  Box,
  Label,
  Image,
  Gradient
};
struct Element
{
  string   key;
  Kind     kind;
  float    x, y, w, h;
  string   content;
  unsigned color = 0xffffff;
  float    alpha = 1;
  int      font  = 0;
  bool     bold = false, center = false;
  float    radius   = 0;
  int      id       = -1;
  int      desiredW = 0, desiredH = 0;
};
using Scene = std::vector<Element>;
struct Stats
{
  int    ready{}, total{}, textures{}, pending{};
  double pixelMiB{}, rssMiB{};
};
struct Model
{
  const Library& lib;
  explicit Model(const Library& library)
  : lib(library)
  {
  }
  int                           tab = 0, row = 0, col = 0, side = -1, hero = 0, dialog = -1, app = -1;
  bool                          gradients = false, all = false, fit = false, hud = false, favorites = false;
  std::set<int>                 saved;
  int                           current() const;
  bool                          key(string k);
  std::vector<std::vector<int>> rails() const;
  Scene                         scene(const Stats& stats = {}, float scale = 1.0f) const;
  string                        state() const;
};
string                     title(int index);
double                     rssMiB();
void                       writeScene(const Library&, const Scene&, const string&);
void                       exercise(const Library&);
void                       audit(const Library&, const string& file);
const std::vector<string>& tour();
} // namespace TvHome
