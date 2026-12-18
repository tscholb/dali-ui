// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "home-model.h"

namespace TvHome
{
inline constexpr const char* apps[]            = {"nova+", "PLAY", "Flick", "MUSE", "ON AIR", "WAVE", "pop!", "KIDS", "arena", "CINE", "SONA", "day.", "LOOP"};
inline constexpr const char* deviceNames[]     = {"TV 방송", "셋톱박스", "게임 콘솔", "PC", "USB 저장장치", "홈 기기", "화면 공유", "연결 가이드", "노트북", "미디어 플레이어"};
inline constexpr const char* ports[]           = {"안테나", "HDMI 1", "HDMI 2", "HDMI 3", "USB 1", "스마트 홈", "무선 연결", "도움말"};
inline constexpr const char* deviceIcons[]     = {"live", "box", "game", "inputs", "usb", "home", "cast", "info", "inputs", "play"};
inline constexpr const char* channels[]        = {"NOVA TV", "ON AIR", "CINE 24", "PLAY TV", "MUSE", "WAVE"};
inline constexpr const char* genres[]          = {"전체", "영화", "스포츠", "음악", "자연", "키즈"};
inline constexpr const char* serviceNames[]    = {"키친 스튜디오", "홈 트레이닝", "키즈 라운지", "워크스페이스", "홈 기기", "노래방"};
inline constexpr const char* serviceIcons[]    = {"cook", "fitness", "smile", "inputs", "home", "music"};
inline constexpr int         dailyPromos[]     = {4, 1, 3, 2, 5};
inline constexpr const char* mediaItems[] = {"선호 서비스", "이어보기", "나중에 보기", "자녀 보호", "미리보기 소리"};
static_assert(std::size(mediaItems) == Model::MediaCount);
inline constexpr const char* gameOptions[]     = {"게임 등급 잠금", "맞춤 추천", "게임 취향", "오디오", "음악 플레이어"};
inline constexpr const char* gameTypes[]       = {"전체", "스포츠", "모험", "레이싱"};
inline constexpr const char* gameOptionIcons[] = {"check", "smile", "game", "speaker", "music"};
inline constexpr const char* bluetoothDevices[] = {"NOVA 헤드폰", "거실 사운드바", "무선 스피커"};
inline constexpr const char* controls[]        = {"전체 설정", "밝기", "화면 모드", "음향 모드", "소리 출력", "블루투스", "네트워크", "취침 예약", "게임 모드", "자막", "화면 선명도", "색온도", "눈 보호 모드", "고객지원"};
inline constexpr const char* controlIcons[]    = {"gear", "sun", "inputs", "sound", "speaker", "bluetooth", "wifi", "clock", "game", "cc", "stack", "art", "heart", "info"};
inline constexpr const char* tips[]            = {
  "", "화면의 밝기를 조절합니다.", "시청할 영상에 맞는 화면을 고릅니다.", "콘텐츠에 맞는 음향 효과를 고릅니다.",
  "소리를 재생할 기기를 선택합니다.", "블루투스 기기를 선택하고 연결합니다.", "TV를 연결할 네트워크를 선택합니다.",
  "자동으로 꺼질 시간을 설정합니다.", "게임 중 화면의 지연을 줄입니다.", "표시할 자막 언어를 선택합니다.",
  "빠른 움직임을 부드럽게 표현합니다.", "화면 색을 따뜻하거나 차갑게 바꿉니다.", "눈의 피로를 줄이는 화면을 켭니다.", ""};
struct SettingsGroup
{
  const char*      title;
  const char*      icon;
  std::vector<int> items;
};
inline const SettingsGroup settingsGroups[] = {
  {"화면", "inputs", {2, 1, 10, 11, 12}}, {"음향", "sound", {3, 4}}, {"연결", "wifi", {6, 5}}, {"고급 기능", "game", {8}}, {"일반 및 개인정보", "gear", {7, 9}}, {"고객지원", "info", {}}};
inline constexpr const char*     libraryFilters[] = {"추천 앱", "설치된 앱", "업데이트"};
inline constexpr const char*     collections[]    = {"오늘의 전시", "바다와 대지", "빛과 도시"};
inline constexpr const char*     dailyActions[]   = {"레시피 저장", "운동 시작", "재생 목록에 추가", "PC 연결", "조명 켜기", "반주 시작"};
inline constexpr const char*     dailyUndo[]      = {"저장 취소", "운동 종료", "재생 목록에서 삭제", "연결 해제", "조명 끄기", "반주 종료"};
inline constexpr const char*     hours[]          = {"20:00", "20:30", "21:00", "21:30"};
inline constexpr const char*     prompts[]        = {"오늘 볼 영화 추천해 줘", "신나는 음악이 듣고 싶어", "아이와 볼 만한 작품은?", "자연 다큐를 보여 줘", "스포츠 채널 찾아 줘", "여행 프로그램 추천해 줘"};
inline constexpr const char32_t* promptQueries[]  = {U"가을", U"MUSE", U"모모", U"푸른", U"그라운드", U"기행"};
static_assert(std::size(prompts) == std::size(promptQueries));
} // namespace TvHome
