#!/bin/sh
# Builds build/switch/Game/homm3.nro in the image of tools/switch/Dockerfile
# (docs/switch.md).
#
# usage: tools/switch/build.sh [--title NAME] [--icon FILE] [-DOPTION=VALUE]... [build arguments]
#
#   --title NAME   the title in the homebrew menu
#   --icon FILE    its icon, a 256x256 baseline JPEG
#   -DOPTION=VALUE a CMake option without blanks, as -DHOMM3_SMOOTH_MAP=ON
#
# Later builds keep them all; an empty title or icon ("") brings the default
# back.
# The other arguments go to the build step.
set -e
root=$(cd "$(dirname "$0")/../.." && pwd)
configure=
title_set= title= icon_set= icon= options=
while [ $# -gt 0 ]; do
  case $1 in
    --title | --icon)
      [ $# -ge 2 ] || { echo "$1 needs a value" >&2; exit 2; }
      configure=1
      if [ "$1" = --title ]; then title_set=1 title=$2; else icon_set=1 icon=$2; fi
      shift 2 ;;
    -D*=*) configure=1 options="$options $1"; shift ;;
    *) break ;;
  esac
done
# The container sees the checkout only, so the icon is copied into the build.
if [ -n "$icon" ]; then
  [ -f "$icon" ] || { echo "no such file: $icon" >&2; exit 1; }
  mkdir -p "$root/build/switch"
  cp "$icon" "$root/build/switch/icon.jpg"
  icon=/src/build/switch/icon.jpg
fi
docker build -q -t homm3-switch-tools "$root/tools/switch"
exec docker run --rm -v "$root:/src" -w /src \
  -e configure="$configure" -e title_set="$title_set" -e title="$title" \
  -e icon_set="$icon_set" -e icon="$icon" -e options="$options" homm3-switch-tools sh -e -c '
  export PATH=/opt/devkitpro/devkitA64/bin:/opt/devkitpro/tools/bin:$PATH
  if [ -n "$configure" ] || [ ! -f build/switch/build.ninja ]; then
    cmake --preset switch ${title_set:+"-DHOMM3_TITLE=$title"} ${icon_set:+"-DHOMM3_ICON=$icon"} $options
  fi
  cmake --build --preset switch -- "$@"' build "$@"
