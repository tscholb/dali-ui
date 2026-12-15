#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
repo=$(cd "$here/../../.." && pwd)
build=${TV_HOME_BUILD_DIR:-"$here/.cache/build"}
exe="$here/bin/tv-home.example"
if [[ ${1:-} == --help ]]; then
  cat <<'HELP'
From the dali-ui repository root, after building the DALi 3 libraries
  ./samples/tv-demo/tv-home/run.sh --build                  Build and open a 1920x1080 window
  ./samples/tv-demo/tv-home/run.sh --width 1280 --height 720
  ./samples/tv-demo/tv-home/run.sh --compare                Run two tours and log CSV files
  ./samples/tv-demo/tv-home/run.sh --test                   Model checks without a display
  ./samples/tv-demo/tv-home/run.sh --audit decode.csv       Decode the active catalog
  ./samples/tv-demo/tv-home/run.sh --mock mock.csv          Test DALi UI without a display
  ./samples/tv-demo/tv-home/run.sh --scene live.tsv Up Up Right Right Return
Keys    Arrows/Enter/Esc navigate   M stats   G gradient   D size   C load all
        Up twice for tabs   P preload   B tour   Home reset   Q quit   F1 guide
        F2 opens device options, jumps to search results or toggles the art slideshow
        During search, letters enter text. Home returns to the first card.
HELP
  exit 0
fi
if [[ -n ${DESKTOP_PREFIX:-} ]]; then
  export PKG_CONFIG_PATH="$DESKTOP_PREFIX/lib/pkgconfig:$DESKTOP_PREFIX/lib64/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
  export LIBRARY_PATH="$DESKTOP_PREFIX/lib:$DESKTOP_PREFIX/lib64${LIBRARY_PATH:+:$LIBRARY_PATH}"
  export LD_LIBRARY_PATH="$DESKTOP_PREFIX/lib:$DESKTOP_PREFIX/lib64${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi
export TV_HOME_RES=${TV_HOME_RES:-"$here/res"}
export DALI_LOAD_IMAGE_YUV_PLANES=${DALI_LOAD_IMAGE_YUV_PLANES:-1}
export DALI_ENABLE_DECODE_JPEG_TO_YUV_420=${DALI_ENABLE_DECODE_JPEG_TO_YUV_420:-1}
export DALI_ENABLE_DECODE_JPEG_TO_YUV_444=${DALI_ENABLE_DECODE_JPEG_TO_YUV_444:-0}
build_sample() {
  cmake -S "$repo/samples" -B "$build" -DDALI_UI_SAMPLE_LIST=tv-home \
    -DCMAKE_BUILD_TYPE=Release -DTV_HOME_BUILD_MOCK="$2"
  cmake --build "$build" --target "$1" -j "${JOBS:-4}"
}
rebuild=0
if [[ ${1:-} == --build ]]; then rebuild=1; shift; fi
if [[ ${1:-} == --mock ]]; then
  build_sample tv-home-mock ON
  exec "$build/tv-demo/tv-home/tv-home-mock" "${2:-tv-home-mock.csv}"
fi
if [[ ! -x "$exe" || $rebuild == 1 ]]; then
  build_sample tv-home.example OFF
fi
case "${1:-}" in
  --test|--audit) exec "$exe" "$@" ;;
  --scene)
    if [[ $# -lt 2 ]]; then echo 'Use --scene FILE [KEY ...]' >&2; exit 2; fi
    exec "$exe" "$@" ;;
esac
if [[ -z ${DISPLAY:-} && -z ${WAYLAND_DISPLAY:-} ]]; then
  echo 'A graphical session is required. Use --test or --audit for headless checks.' >&2
  exit 2
fi
if [[ -n ${DISPLAY:-} ]] && command -v xdpyinfo >/dev/null && ! xdpyinfo >/dev/null 2>&1; then
  echo "Cannot open DISPLAY=$DISPLAY. Run inside an Ubuntu desktop session with X11/XWayland." >&2
  exit 2
fi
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
