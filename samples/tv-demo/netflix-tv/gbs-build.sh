#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
set -euo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd)
app=samples/tv-demo/netflix-tv
gbs_command=(gbs)
if [[ -n ${GBS_CONF:-} ]]; then gbs_command+=(--conf "$(realpath "$GBS_CONF")"); fi
offline=()
base_only=()
textures=()
export_dir=
while (( $# )); do
  case "$1" in
    --offline) offline=(--offline); shift ;;
    --astc|--high-res) textures+=("$1"); shift ;;
    --base-only) base_only=(--base-only); shift ;;
    --export-dir) export_dir=$(realpath -m "$2"); shift 2 ;;
    --help|-h)
      echo "Usage: $0 [--offline] [--base-only | --astc [--high-res]] [--export-dir DIR] [gbs build options, e.g. -A armv7l]"
      echo "NETFLIX_TV_MEDIA selects the private cache. --offline disables media downloads."
      exit 0 ;;
    *) break ;;
  esac
done

# GBS exports Git inputs. Use an isolated, disposable repository without a
# remote, so that private media never enters the developer's Git object store.
stage=$(mktemp -d /tmp/dali-netflix-gbs.XXXXXXXX)
trap 'rm -rf -- "$stage"' EXIT
"$here/download-media.py" "${offline[@]}" "${base_only[@]}" "${textures[@]}" --stage "$stage/private-media"
mkdir -p "$stage/$app" "$stage/samples/tv-demo/tv-home" "$stage/samples/video-view/res" "$stage/packaging"
cp "$here/../../common.cmake" "$stage/samples/"
cp "$here/../"{search-keyboard.h,gpu-memory.h,texture-memory.h,memory.cmake} "$stage/samples/tv-demo/"
cp -R "$here/../tv-home/res" "$stage/samples/tv-demo/tv-home/"
cp "$here/../../video-view/res/"{dali-icon.png,video-02.mp4} "$stage/samples/video-view/res/"
cp "$here/"{CMakeLists.txt,*.h,netflix-tv-example.cpp,com.samsung.dali.netflix-tv.xml,com.samsung.dali.netflix-tv.manifest} "$stage/$app/"
cp "$here/packaging/com.samsung.dali.netflix-tv.spec" "$stage/packaging/"

cd "$stage"
unset GIT_DIR GIT_WORK_TREE GIT_INDEX_FILE GIT_OBJECT_DIRECTORY GIT_ALTERNATE_OBJECT_DIRECTORIES
git init -q
git -c user.name=GBS -c user.email=local@localhost -c commit.gpgsign=false \
    -c core.hooksPath=/dev/null commit -q --allow-empty -m "Empty local GBS base"
if [[ -n "$export_dir" ]]; then
  mkdir -p -m 700 "$export_dir"
  if git -C "$export_dir" rev-parse --git-dir >/dev/null 2>&1; then
    echo "Choose an export directory outside Git." >&2
    exit 1
  fi
  "${gbs_command[@]}" export --include-all --outdir-directly -o "$export_dir"
else
  "${gbs_command[@]}" build --include-all --skip-srcrpm "$@"
fi
