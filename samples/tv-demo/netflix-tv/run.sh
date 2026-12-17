#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
build=${NETFLIX_TV_BUILD_DIR:-"$here/.cache/build"}
exe="$here/bin/netflix-tv.example"
if [[ ${1:-} == --help ]]; then
  cat <<'HELP'
From the dali-ui repository root, after building the DALi 3 libraries
  ./samples/tv-demo/netflix-tv/run.sh --build       Build and open a 1920x1080 window
  ./samples/tv-demo/netflix-tv/run.sh --prepare --build --test   Restore all media and verify the app
  ./samples/tv-demo/netflix-tv/run.sh --astc --build --test      Use the full local ASTC catalog
  ./samples/tv-demo/netflix-tv/run.sh --high-res --astc --test   Compare original 1279x585 ASTC 6x6 stills
  ./samples/tv-demo/netflix-tv/run.sh --prepare --astc --build  Restore media, encode ASTC and open
  ./samples/tv-demo/netflix-tv/run.sh --test        Check navigation without a display
  ./samples/tv-demo/netflix-tv/run.sh --mock        Check images and focus in a test window
  ./samples/tv-demo/netflix-tv/run.sh --image-audit  List attached artwork for each settled position
  ./samples/tv-demo/netflix-tv/run.sh --image-log --build   Trace static image requests and bound textures
  ./samples/tv-demo/netflix-tv/run.sh --memory-log   Log GPU counters and estimated texture payload each second
  --empty runs just the window. --no-image skips artwork. --no-video disables previews and playback.
  Each isolation flag enables --memory-log. Run a fresh process for each comparison.
  NETFLIX_TV_ART selects generated sample artwork. Use off to compare with shared JPEGs.
  ./samples/tv-demo/netflix-tv/run.sh --build --tour   Run the remote demo, then stay interactive
  Press any key to take control. The tour uses a test clip for synthetic titles.
  Add --sample-video before --build to use the test clip on missing titles.
  NETFLIX_TV_MEDIA points to a local titles.tsv directory.
  Full catalog defaults to 957x504 WebP wides. --high-res selects the original 1279x585 wides.
  --astc selects compressed textures on an ASTC-capable GPU (8x8 wides or 6x6 with --high-res).
  --underlay is available only on the installed Tizen MMPlayer binary. See GBS.ko.md.
  <ID>.mp4 is a silent preview. <ID>-trailer.mp4 plays with audio when available.
  NETFLIX_TV_AUDIO=0 starts muted. Trailer audio uses libswresample and PulseAudio.
  NETFLIX_TV_AUTOPLAY=0 disables both card and detail previews.
  On details, the controls fade after 3 seconds of trailer playback. Press a key to reveal them.
Keys    Arrows navigate   Enter opens details   Up/Down selects a detail action
        Enter plays or resumes   Enter or Space toggles pause   M toggles mute   Esc returns to details
        After a partial trailer, choose Resume or Start Over on its detail page
        From Home, Esc then Left opens the search tab with Enter. Left twice selects profiles.
        Search with arrows + Enter. Tab focuses results. Delete resets filters.
        Esc goes back or exits from the menu   Home resets navigation   Q quits outside search
HELP
  exit 0
fi
source "$here/../run-common.sh"
if [[ ${NETFLIX_TV_UNDERLAY:-0} == 1 || " $* " == *" --underlay "* ]]; then
  echo 'Use --underlay on the Tizen MMPlayer binary. The desktop launcher uses FFmpeg.' >&2
  exit 2
fi
prepare=0
textures=()
rebuild=0
args=()
for arg in "$@"; do
  case "$arg" in
    --build) rebuild=1 ;;
    --prepare) prepare=1 ;;
    --astc) export NETFLIX_TV_ASTC=1 ;;
    --high-res) export NETFLIX_TV_HIGH_RES=1 ;;
    --sample-video) export NETFLIX_TV_SAMPLE_VIDEO=1 ;;
    --image-log) export NETFLIX_TV_IMAGE_LOG=1 ;;
    --memory-log) export NETFLIX_TV_MEMORY_LOG=1 ;;
    --empty) export NETFLIX_TV_EMPTY=1 ;;
    --no-image) export NETFLIX_TV_NO_IMAGE=1 ;;
    --no-video) export NETFLIX_TV_NO_VIDEO=1 ;;
    *) args+=("$arg") ;;
  esac
done
set -- "${args[@]}"
if [[ ${NETFLIX_TV_ASTC:-0} == 1 ]]; then
  textures=(--astc)
  if [[ ${NETFLIX_TV_HIGH_RES:-0} == 1 ]]; then textures+=(--high-res); fi
fi
if (( prepare || ${#textures[@]} )) || [[ ${NETFLIX_TV_HIGH_RES:-0} == 1 ]]; then
  NETFLIX_TV_MEDIA=$("$here/download-media.py" --print-dir)
  export NETFLIX_TV_MEDIA
fi
if (( prepare )); then
  "$here/download-media.py" "${textures[@]}" >&2
elif [[ ${NETFLIX_TV_EMPTY:-0} == 1 ]]; then
  : # A blank window needs no installed catalog.
elif (( ${#textures[@]} )); then
  # Do not read the entire media cache before a launch-time measurement.
  # A pre-upgrade manifest only contains the original 6x6 wides.
  wide_pattern='"astc/tv-wide/'
  if [[ ${NETFLIX_TV_HIGH_RES:-0} == 1 ]]; then wide_pattern='"astc/samples/[0-9]+-wide\.astc"'; fi
  if ! grep -qE "$wide_pattern" "$NETFLIX_TV_MEDIA/.astc.sha256" 2>/dev/null; then
    "$here/download-media.py" --offline "${textures[@]}" >&2
  fi
elif [[ -n ${NETFLIX_TV_MEDIA:-} && -z ${NETFLIX_TV_ART:-} && ${NETFLIX_TV_HIGH_RES:-0} != 1 &&
        -f "$NETFLIX_TV_MEDIA/.sample-art.sha256" && ! -f "$NETFLIX_TV_MEDIA/.tv-wide.sha256" ]]; then
  "$here/download-media.py" --offline >&2
fi
if [[ ${1:-} == --mock || ${1:-} == --image-audit ]]; then
  tv_demo_build netflix-tv "$build" NETFLIX_TV_BUILD_MOCK ON >&2
  if [[ $1 == --image-audit ]]; then
    if [[ ${NETFLIX_TV_EMPTY:-0} == 1 || ${NETFLIX_TV_NO_IMAGE:-0} == 1 ]]; then
      echo 'Image audit needs an image-enabled scene.' >&2
      exit 2
    fi
    NETFLIX_TV_IMAGE_AUDIT=1 NETFLIX_TV_AUTOPLAY=0 "$build/tv-demo/netflix-tv/netflix-tv-mock" | grep '^ART,'
    exit
  fi
  exec "$build/tv-demo/netflix-tv/netflix-tv-mock"
fi
if [[ ! -x "$exe" || $rebuild == 1 ]]; then
  tv_demo_build netflix-tv "$build" NETFLIX_TV_BUILD_MOCK OFF
fi
if [[ ${1:-} == --test ]]; then exec "$exe" --test; fi
tv_demo_check_display
options=()
if [[ ${1:-} == --tour ]]; then
  options+=(--tour)
  shift
  if [[ -z ${NETFLIX_TV_MEDIA:-} ]]; then export NETFLIX_TV_SAMPLE_VIDEO=1; fi
fi
if [[ $# -eq 0 ]]; then set -- --width 1920 --height 1080; fi
exec "$exe" "${options[@]}" "$@"
