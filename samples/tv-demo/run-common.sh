# SPDX-License-Identifier: Apache-2.0
# Sourced by the two sample launchers.
if [[ -n ${DESKTOP_PREFIX:-} ]]; then
  export PKG_CONFIG_PATH="$DESKTOP_PREFIX/lib/pkgconfig:$DESKTOP_PREFIX/lib64/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
  export LIBRARY_PATH="$DESKTOP_PREFIX/lib:$DESKTOP_PREFIX/lib64${LIBRARY_PATH:+:$LIBRARY_PATH}"
  export LD_LIBRARY_PATH="$DESKTOP_PREFIX/lib:$DESKTOP_PREFIX/lib64${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi

tv_demo_build() {
  local app=$1 build_dir=$2 mock_option=$3 mock_enabled=$4 samples_dir target
  samples_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
  target="$app.example"
  if [[ $mock_enabled == ON ]]; then target="$app-mock"; fi
  cmake -S "$samples_dir" -B "$build_dir" "-DDALI_UI_SAMPLE_LIST=$app" \
    -DCMAKE_BUILD_TYPE=Release "-D$mock_option=$mock_enabled"
  cmake --build "$build_dir" --target "$target" -j "${JOBS:-4}"
}

tv_demo_check_display() {
  if [[ -z ${DISPLAY:-} && -z ${WAYLAND_DISPLAY:-} ]]; then
    echo 'A graphical session is required. Use --test or --mock for headless checks.' >&2
    exit 2
  fi
  if [[ -n ${DISPLAY:-} ]] && command -v xdpyinfo >/dev/null && ! xdpyinfo >/dev/null 2>&1; then
    echo "Cannot open DISPLAY=$DISPLAY. Run inside an Ubuntu desktop session with X11/XWayland." >&2
    exit 2
  fi
}
