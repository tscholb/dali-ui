#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
build=${TV_HOME_BUILD_DIR:-"$here/.cache/build"}
exe="$here/bin/tv-home.example"
if [[ ${1:-} == --help ]]; then
  cat <<'HELP'
From the dali-ui repository root, after building the DALi 3 libraries
  ./samples/tv-demo/tv-home/run.sh --build                  Build and open a 1920x1080 window
  ./samples/tv-demo/tv-home/run.sh --width 1280 --height 720
  ./samples/tv-demo/tv-home/run.sh --compare                Run two tours and log CSV files
  ./samples/tv-demo/tv-home/run.sh --memory-log          Log GPU and texture diagnostics
  ./samples/tv-demo/tv-home/run.sh --test                   Model checks without a display
  ./samples/tv-demo/tv-home/run.sh --audit decode.csv       Decode the active catalog
  ./samples/tv-demo/tv-home/run.sh --mock mock.csv          Test DALi UI without a display
  ./samples/tv-demo/tv-home/run.sh --measure [--mock] [--uhd] [--immediate] [--tabs|--gaming|--gaming-cancel|--gaming-cycle] [--keep-tabs]
  ./samples/tv-demo/tv-home/run.sh --measure --gaming --game-entry=overlay --mock
        --game-entry=overlay|window|plain|solo|off|legacy (default overlay, window opens a second 1920x1080 window)
        --game-layers=0|1|2|4|8 (default 1), --game-shared repeats the first artwork
        --game-blur[=0|0.25|0.5|1] (off by default, bare flag uses full resolution)
        TV_HOME_RESULTS selects a directory for the new per-run folder outside the checkout.
  ./samples/tv-demo/tv-home/run.sh --scene live.tsv Up Up Right Right Return
Keys    Arrows/Enter/Esc navigate   M stats   G gradient   D size   C load all
        V keep visited tab views attached but hidden (--keep-tabs at startup)
        --measure --tabs runs two round trips across all six tabs
        --measure --gaming-cancel compares the Game tab before setup and after Escape
        --measure --gaming-cycle also reopens setup, completes it and restores tab focus
        E fit unshared guide previews only (D takes priority)
        T toggle motion   R release old rows immediately or after scrolling
        Up twice for tabs   P preload   B tour   Home reset   Q quit   F1 guide
        F2 edits apps, shows guide details or device options, selects search results or toggles slides
        F3 guide, hold F3 for 1 s or press F4 for channels. Left for categories, F2 favourite.
        F5 multi view: select another source. Enter opens tools, Down changes source.
        PIP tools include size, position and swap. Esc goes back. F5 exits multi view.
        F6 game bar on HDMI console or PC with Game Mode on/auto. Hold Play/Pause for 1 s.
        F7 enter Gaming Hub directly. Right + Enter skips first-use setup.
        For You: Down past the last row for media preferences, Continue Playing and Watch Later.
        Page Up/Down change channels. In the list, Enter tunes and Esc returns without tuning.
        Home app strip: F2, Up, Enter to preview usage order. Choose Done or Undo.
        Installed app: F2 or hold Enter for lock and simulated reinstall. Demo PIN 1234.
        USB media: Up Up Left Left Enter Down Down Enter. Up from the grid for filters.
        USB photos: F2 to select, Enter to mark, F2 to send to My Photos. Esc cancels.
        Art: Up for mat controls, Enter saves, Esc cancels. Recent resumes, History lists.
        Profiles: Up Up Left Left Left Left Enter. Down to edit, + to add a profile.
        In search and profile names, letters enter text. F2 confirms a name, Home returns home.
HELP
  exit 0
fi
source "$here/../run-common.sh"
export TV_HOME_RES=${TV_HOME_RES:-"$here/res"}
export DALI_LOAD_IMAGE_YUV_PLANES=${DALI_LOAD_IMAGE_YUV_PLANES:-1}
export DALI_ENABLE_DECODE_JPEG_TO_YUV_420=${DALI_ENABLE_DECODE_JPEG_TO_YUV_420:-1}
export DALI_ENABLE_DECODE_JPEG_TO_YUV_444=${DALI_ENABLE_DECODE_JPEG_TO_YUV_444:-0}
rebuild=0
if [[ ${1:-} == --build ]]; then rebuild=1; shift; fi
game_option() {
  case "$1" in
    --game-entry=*) export TV_HOME_GAME_ENTRY="${1#*=}" ;;
    --game-layers=*) export TV_HOME_GAME_LAYERS="${1#*=}" ;;
    --game-shared) export TV_HOME_GAME_SHARED=1 ;;
    --game-blur) export TV_HOME_GAME_BLUR=1 ;;
    --game-blur=*) export TV_HOME_GAME_BLUR="${1#*=}" ;;
    *) echo "Unknown game option: $1" >&2; exit 2 ;;
  esac
}
while [[ ${1:-} == --memory-log || ${1:-} == --keep-tabs || ${1:-} == --game-* ]]; do
  case "$1" in
    --memory-log) export TV_HOME_MEMORY_LOG=1 ;;
    --keep-tabs) export TV_HOME_KEEP_TABS=1 ;;
    --game-*) game_option "$1" ;;
  esac
  shift
done
if [[ ${1:-} == --measure ]]; then
  shift
  width=1920
  export TV_HOME_MEASURE_IMMEDIATE=0 TV_HOME_MEASURE_TABS=0 TV_HOME_MEASURE_GAMING=0
  runtime=window
  for option in "$@"; do
    case "$option" in
      --mock) runtime=mock ;;
      --uhd) width=3840 ;;
      --immediate) export TV_HOME_MEASURE_IMMEDIATE=1 ;;
      --tabs) export TV_HOME_MEASURE_TABS=1 ;;
      --gaming|--gaming-cancel|--gaming-cycle)
        if [[ $TV_HOME_MEASURE_GAMING != 0 ]]; then echo 'Choose one gaming route.' >&2; exit 2; fi
        if [[ $option == --gaming-* ]]; then export TV_HOME_MEASURE_GAMING=${option#--gaming-}
        else export TV_HOME_MEASURE_GAMING=1; fi ;;
      --game-*) game_option "$option" ;;
      --keep-tabs) export TV_HOME_KEEP_TABS=1 ;;
      *) echo 'Use --measure [--mock] [--uhd] [--immediate] [--tabs|--gaming|--gaming-cancel|--gaming-cycle] [--game-entry=MODE] [--game-layers=N] [--game-shared] [--game-blur[=FACTOR]] [--keep-tabs]' >&2; exit 2 ;;
    esac
  done
  if [[ $TV_HOME_MEASURE_TABS == 1 && $TV_HOME_MEASURE_GAMING != 0 ]]; then
    echo 'Choose one measurement route.' >&2
    exit 2
  fi
  if [[ $runtime == mock ]]; then
    tv_demo_build tv-home "$build" TV_HOME_BUILD_MOCK ON
  else
    if [[ ! -x "$exe" || $rebuild == 1 ]]; then
      tv_demo_build tv-home "$build" TV_HOME_BUILD_MOCK OFF
    fi
    tv_demo_check_display
  fi
  umask 077
  default_results=${TMPDIR:-/tmp}
  if [[ -n ${TV_HOME_BUILD_DIR:-} && -d "$build/../results" ]]; then
    default_results=$(cd "$build/../results" && pwd)
  fi
  results=${TV_HOME_RESULTS:-$default_results}
  mkdir -p "$results"
  folder=$(mktemp -d "$results/tv-home-measure.XXXXXXXX")
  report="$folder/$runtime.csv"
  echo "Measurement CSV: $report"
  if [[ $runtime == mock ]]; then
    exec "$build/tv-demo/tv-home/tv-home-mock" --measure "$report" "$width"
  fi
  export TV_HOME_MEASURE="$report"
  exec "$exe" --width "$width" --height "$((width * 9 / 16))"
fi
if [[ ${1:-} == --mock ]]; then
  shift
  report=""
  for option in "$@"; do
    case "$option" in
      --game-*) game_option "$option" ;;
      *) if [[ -n $report || $option == --* ]]; then echo 'Use --mock [FILE] [--game-* options]' >&2; exit 2; fi
         report=$option ;;
    esac
  done
  tv_demo_build tv-home "$build" TV_HOME_BUILD_MOCK ON
  exec "$build/tv-demo/tv-home/tv-home-mock" "${report:-tv-home-mock.csv}"
fi
if [[ ! -x "$exe" || $rebuild == 1 ]]; then
  tv_demo_build tv-home "$build" TV_HOME_BUILD_MOCK OFF
fi
case "${1:-}" in
  --test|--audit) exec "$exe" "$@" ;;
  --scene)
    if [[ $# -lt 2 ]]; then echo 'Use --scene FILE [KEY ...]' >&2; exit 2; fi
    exec "$exe" "$@" ;;
esac
tv_demo_check_display
if [[ ${1:-} == --compare ]]; then
  shift
  folder=$(mktemp -d "$PWD/tv-home-ab.XXXXXX")
  echo "A/B logs in $folder"
  for variant in raster linear; do
    flags=""
    if [[ $variant == linear ]]; then flags=g; fi
    TV_HOME_CSV="$folder/$variant.csv" TV_HOME_MODES="$flags" TV_HOME_TOUR=1 \
        "$exe" --width 1920 --height 1080 "$@"
    test -s "$folder/$variant.csv"
  done
  exit
fi
if [[ $# -eq 0 ]]; then set -- --width 1920 --height 1080; fi
exec "$exe" "$@"
