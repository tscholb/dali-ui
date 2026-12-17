// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <array>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "sample-titles.h"

namespace NetflixTv
{
struct Title
{
  const char* image;
  const char* name;
  const char* info;
  const char* story;
  const char* callout{""};
  int         seasons{0};
};

inline constexpr Title titles[] = {
  {"cover0.jpg", "궤도 너머", "SF 모험   ·   2026   ·   시즌 1개   ·   12+", "지구와 교신이 끊긴 밤, 궤도 정거장에 오래전 실종된 비행사의 신호가 도착한다.", "새 시즌", 1},
  {"cover1.jpg", "네온 시티", "범죄 스릴러   ·   2026   ·   1시간 54분   ·   15+", "서울의 마지막 심야버스에 탄 형사. 종점에 도착하기 전에 사라진 목격자를 찾아야 한다.", "인기 급상승"},
  {"cover2.jpg", "작은 야생", "자연 다큐멘터리   ·   2025   ·   시즌 2개   ·   전체관람가", "낙엽 한 장 아래에서 시작된 모험. 우리 발밑에 숨은 작은 생명들의 사계절을 만난다.", "영화제 수상작", 2},
  {"show0.jpg", "비가 그친 서울", "로맨스   ·   2026   ·   1시간 48분   ·   12+", "오래된 사진관에 맡겨진 필름 한 통. 마지막 사진에 담긴 두 사람이 십 년 만에 재회한다."},
  {"show1.jpg", "가을의 온도", "드라마   ·   2025   ·   시즌 1개   ·   12+", "고향 온실을 물려받은 자매가 서로의 비밀을 알아 가며 마지막 가을을 준비한다.", "", 1},
  {"show2.jpg", "라스트 랩", "스포츠   ·   2025   ·   2시간 3분   ·   12+", "은퇴를 앞둔 베테랑과 첫 출전의 신인이 한 팀으로 마지막 레이스에 나선다."},
  {"show3.jpg", "모모의 숲", "가족 모험   ·   2026   ·   1시간 26분   ·   전체관람가", "잃어버린 길을 찾기 위해 모모는 밤마다 모습을 바꾸는 숲으로 들어간다."},
  {"show4.jpg", "달빛 연서", "로맨스   ·   2026   ·   시즌 1개   ·   15+", "달이 차오를 때마다 백 년 전에서 편지가 온다. 이번에는 답장을 보낼 수 있을까?", "", 1},
  {"show5.jpg", "북극의 밤", "자연 다큐멘터리   ·   2025   ·   시즌 1개   ·   전체관람가", "여섯 달의 어둠을 견디는 북극의 생명들. 얼음 위에 첫 빛이 돌아오는 날까지 함께한다.", "", 1},
  {"show6.jpg", "블루 노트", "음악 드라마   ·   2025   ·   1시간 45분   ·   12+", "재즈 바의 마지막 공연을 앞두고 헤어졌던 밴드가 낡은 무대에 다시 모인다."},
  {"show7.jpg", "그라운드", "스포츠   ·   2026   ·   시즌 1개   ·   12+", "해체 위기의 축구부가 동네 사람들의 응원을 등에 업고 전국 대회에 도전한다.", "", 1},
  {"show8.jpg", "푸른 행성", "자연 다큐멘터리   ·   2026   ·   1시간 37분   ·   전체관람가", "한 방울의 물을 따라 산꼭대기에서 대양의 심연까지 여행한다."}};

// Keep the public sample self-contained. Private media only replaces complete
// slots, so an absent file can never put another title's logo on a still.
struct Artwork
{
  std::string name, info, story;
  std::string wide, poster, logo, clip, trailer;
  float       logoRatio{1.f};
  std::string callout{};
  bool        movie{false};
  std::vector<int> episodes{}; // Episode counts in season order.
};

inline std::string Setting(const char* name)
{
  const char* value = std::getenv(name);
  return value ? value : "";
}

inline std::string MediaDirectory()
{
#ifdef NETFLIX_TV_BUNDLED_MEDIA
  if(!std::getenv("NETFLIX_TV_MEDIA")) return std::string(RESOURCES_DIR) + "netflix";
#endif
  return Setting("NETFLIX_TV_MEDIA");
}

inline bool Enabled(const char* name)
{
  const auto mode = Setting(name);
  if(mode == "1") return true;
  if(!mode.empty() && mode != "0") throw std::runtime_error(std::string(name) + " must be 0 or 1");
  return false;
}

struct Catalog
{
  std::vector<Artwork> items;
  bool                 local{false};
  bool                 scaledSamples{false};
  bool                 astc{Enabled("NETFLIX_TV_ASTC")};
  bool                 tvWide{false};
  std::string          icons{std::string(RESOURCES_DIR) + "ui/"};

  std::string Icon(const std::string& name) const
  {
    return icons + name + (astc ? ".astc" : ".png");
  }

  explicit Catalog(const std::string& root = MediaDirectory())
  : items(std::size(titles))
  {
    if(astc)
    {
      if(root.empty() || !Setting("NETFLIX_TV_ART").empty())
        throw std::runtime_error("ASTC requires the full local catalog and NETFLIX_TV_ART unset");
      icons = root + "/astc/ui/";
      if(!std::ifstream(Icon("nav-search")) || !std::ifstream(Icon("nav-smile")))
        throw std::runtime_error("Missing ASTC icons. Run download-media.py --offline --astc");
    }
    if(root.empty())
    {
      for(size_t i = 0; i < items.size(); ++i)
      {
        const auto&       t    = titles[i];
        const std::string path = std::string(RESOURCES_DIR) + "media/" + t.image;
        items[i]               = {t.name, t.info, t.story, path, path, {}, {}, {}, 1.f, t.callout};
        items[i].movie         = !t.seasons;
        items[i].episodes.assign(t.seasons, 8);
      }
    }
    else
    {
      // A 12-title install or a custom artwork directory keeps its own sizes.
      tvWide = !Enabled("NETFLIX_TV_HIGH_RES") && Setting("NETFLIX_TV_ART").empty() &&
               (astc || std::ifstream(root + "/samples/art.tsv").good());
      LoadLocal(root);
    }

    AddSamples();
    if(local) LoadSampleArt(root);
    UseSampleVideo();
  }

private:
  void SetImages(Artwork& item, const std::string& directory, const std::string& key) const
  {
    const char* extension = astc ? ".astc" : ".webp";
    item.wide             = directory + (tvWide ? "tv-wide/" : "") + key + "-wide" + extension;
    item.poster           = directory + key + "-poster" + extension;
    item.logo             = directory + key + "-logo" + extension;
  }

  void LoadLocal(const std::string& root)
  {
    std::ifstream input(root + "/titles.tsv");
    std::string   line;
    size_t        slot = 0;
    while(std::getline(input, line))
    {
      if(line.empty() || line.front() == '#') continue;
      if(slot >= items.size()) throw std::runtime_error("Too many titles in titles.tsv");
      auto&              item = items[slot++];
      std::istringstream fields(line);
      std::string        id;
      int                w{}, h{};
      if(!std::getline(fields, id, '\t') || id.empty() || id.find_first_not_of("0123456789") != std::string::npos ||
         !std::getline(fields, item.name, '\t') || !std::getline(fields, item.info, '\t') ||
         !std::getline(fields, item.story, '\t') || !(fields >> w >> h) || w <= 0 || h <= 0)
        throw std::runtime_error("Invalid titles.tsv slot " + std::to_string(slot));
      // Optional seventh column. Keep the six-column local catalog valid.
      if(fields.peek() == '\t')
      {
        fields.get();
        std::getline(fields, item.callout, '\r');
      }
      // Match the original releases by ID. A replacement catalog must not
      // inherit another series' episodes just because it uses the same slot.
      if(id == "81040344") item.episodes = {9, 7, 6};
      else if(id == "80200575") item.episodes = {8, 8, 6};
      else if(id == "81061734") item.episodes = {10, 8, 8};
      else if(id == "81256675") item.episodes = {6, 6};
      else if(id == "80074220") item.episodes = {8, 10, 8, 7};
      else if(id == "81653386") item.episodes = {12, 12, 14};
      item.movie = item.episodes.empty() && item.info.find("시즌") == std::string::npos;
      const std::string base = root + "/" + id;
      SetImages(item, root + (astc ? "/astc/" : "/"), id);
      item.logoRatio         = float(w) / h;
      for(const auto* path : {&item.wide, &item.poster, &item.logo})
        if(!std::ifstream(*path).good())
          throw std::runtime_error("Missing " + *path + ". Prepare with download-media.py --offline" +
                                   (astc ? (tvWide ? " --astc" : " --astc --high-res") : ""));
      if(std::ifstream(base + ".mp4").good()) item.clip = base + ".mp4";
      if(std::ifstream(base + "-trailer.mp4").good()) item.trailer = base + "-trailer.mp4";
    }
    if(slot != items.size()) throw std::runtime_error("Expected 12 slots in " + root + "/titles.tsv");
    local = true;
  }

  void AddSamples()
  {
    // The first slots always refer to the original catalog. Append metadata
    // only, leaving decoding to the visible ImageViews. Use separate paths
    // for wide stills and posters, as in the local catalog.
    constexpr int themes   = std::size(sampleThemes);
    constexpr int variants = sampleThemes[0].names.size();
    const auto    root     = std::string(RESOURCES_DIR) + "media/";
    items.reserve(items.size() + themes * variants);
    for(int edition = 0; edition < variants; ++edition)
    {
      for(int i = 0; i < themes; ++i)
      {
        // Change the order each round without repeating a still in a round.
        const int   index  = (i * (edition % 2 ? 5 : 3) + 9 + edition * 7) % themes;
        const auto& theme  = sampleThemes[index];
        const bool  film   = (index + edition) % 2;
        const int   year   = 2026 - (index + edition * 3) % 9;
        const int   seasons = film ? 0 : 1 + (index + edition / 2) % 4;
        const auto  length = film ? "영화   ·   " + std::to_string(90 + (index * 7 + edition) % 46) + "분"
                                  : "시즌 " + std::to_string(seasons) + "개";
        Artwork     item;
        item.name   = theme.names[edition];
        item.movie  = film;
        item.episodes.assign(seasons, 8);
        item.info   = std::string(theme.genre) + "   ·   " + std::to_string(year) + "   ·   " + length + "   ·   12+";
        item.story  = film ? theme.filmStory : theme.seriesStory;
        item.wide   = root + "show" + std::to_string(index + themes * (edition % 3)) + ".jpg";
        item.poster = root + "live" + std::to_string(index + themes * (edition / 3 % 2)) + ".jpg";
        items.push_back(std::move(item));
      }
    }
  }

  void LoadSampleArt(const std::string& root)
  {
    const auto dir = Setting("NETFLIX_TV_ART");
    if(dir == "off") return;
    const auto base = (dir.empty() ? root + "/samples" : dir) + "/";
    std::ifstream input(base + "art.tsv");
    if(!input && dir.empty() && !astc) return; // Original 12-title installs remain usable.
    if(!input) throw std::runtime_error("Missing " + base + "art.tsv");
    // Only read metadata at startup. The full file check runs under --test.
    std::string line;
    for(size_t id = std::size(titles); id < items.size(); ++id)
    {
      auto& item = items[id];
      int width{}, height{};
      const auto prefix = std::to_string(id) + "\t" + item.name + "\t";
      if(!std::getline(input, line) || line.compare(0, prefix.size(), prefix) != 0 ||
         !(std::istringstream(line.substr(prefix.size())) >> width >> height) ||
         width <= 0 || height <= 0 || width > 4096 || height > 2160)
        throw std::runtime_error("Invalid art.tsv for sample " + std::to_string(id));
      if(dir.empty())
        SetImages(item, root + (astc ? "/astc/" : "/"), "samples/" + std::to_string(id));
      else
        SetImages(item, base, std::to_string(id));
      item.logoRatio = float(width) / height;
    }
    if(std::getline(input, line)) throw std::runtime_error("Extra entries in art.tsv");
    scaledSamples = true;
  }

  void UseSampleVideo()
  {
#ifdef NETFLIX_TV_VIDEO
    if(Setting("NETFLIX_TV_SAMPLE_VIDEO") != "1") return;
    for(auto& item : items)
    {
      if(item.clip.empty()) item.clip = TV_SAMPLE_CLIP;
      if(item.trailer.empty()) item.trailer = TV_SAMPLE_CLIP;
    }
#endif
  }
};
} // namespace NetflixTv
