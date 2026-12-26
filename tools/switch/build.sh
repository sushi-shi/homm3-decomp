#!/bin/sh
# Builds build/switch/Game/homm3.nro in the image of tools/switch/Dockerfile
# (docs/switch.md). Arguments go to the build step.
set -e
root=$(cd "$(dirname "$0")/../.." && pwd)
docker build -q -t homm3-switch-tools "$root/tools/switch"
exec docker run --rm -v "$root:/src" -w /src homm3-switch-tools sh -e -c '
  export PATH=/opt/devkitpro/devkitA64/bin:/opt/devkitpro/tools/bin:$PATH
  [ -f build/switch/build.ninja ] || cmake --preset switch
  cmake --build --preset switch -- "$@"' build "$@"
