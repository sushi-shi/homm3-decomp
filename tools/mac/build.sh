#!/usr/bin/env bash
# Builds "Heroes III.app" and the two editors on a Mac (docs/porting.md, "The Mac").
#
#   tools/mac/build.sh [--universal] [arguments for the build, such as -j4]
#
# It needs Apple's command line tools (xcode-select --install), CMake and
# Ninja. SDL3 and FFmpeg are built once, from pinned sources, into
# build/mac-libraries and become part of the program, so the application
# needs nothing else on the Mac that runs it. --universal makes a program for
# Apple and Intel processors; without it only this Mac's kind is built.
set -euo pipefail
cd "$(dirname "$0")/../.."

[ "$(uname -s)" = Darwin ] || { echo "build.sh: this builds on a Mac only" >&2; exit 2; }
for tool in cmake ninja clang; do
  command -v "$tool" > /dev/null || { echo "build.sh: $tool is missing" >&2; exit 2; }
done

sdl=3.4.8
sdl_sha256=e9fff7467fb60f037e6708da18b25560649e4c63edc2a69bb871b960d9cbfbba
ffmpeg=8.1
ffmpeg_sha256=b072aed6871998cce9b36e7774033105ca29e33632be5b6347f3206898e0756a
tomlplusplus=3.4.0
tomlplusplus_sha256=8517f65938a4faae9ccf8ebb36631a38c1cadfb5efa85d9a72e15b9e97d25155
imgui=1.93.1
imgui_sha256=ab054563b427b32d3096a1bd975813d355aaabecfeb537f13cfda9d1dedfe2af
export MACOSX_DEPLOYMENT_TARGET=11.0

architectures=("$(uname -m)")
if [ "${1:-}" = --universal ]; then architectures=(arm64 x86_64); shift; fi
kind="$(IFS=-; echo "${architectures[*]}")"
libraries="$PWD/build/mac-libraries/$kind"
work="$PWD/build/mac-libraries/work"

# source URL SHA256: a release unpacked into $work, checked first.
source_of() {
  local file="$work/${1##*/}"
  mkdir -p "$work"
  [ -f "$file" ] || curl -fsSL -o "$file" "$1"
  echo "$2  $file" | shasum -a 256 -c - > /dev/null || { rm -f "$file"; echo "build.sh: $1 is not the pinned file" >&2; exit 1; }
  tar xf "$file" -C "$work"
}

build_sdl() {
  source_of "https://github.com/libsdl-org/SDL/releases/download/release-$sdl/SDL3-$sdl.tar.gz" "$sdl_sha256"
  cmake -S "$work/SDL3-$sdl" -B "$work/sdl-$kind" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$libraries" \
    -DCMAKE_OSX_ARCHITECTURES="$(IFS=';'; echo "${architectures[*]}")" \
    -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF
  cmake --build "$work/sdl-$kind"
  cmake --install "$work/sdl-$kind"
}

# FFmpeg with what the game plays, as in the browser build: Smacker and
# Bink movies with their sound, and the MP3 music. It builds one kind of
# processor at a time; lipo joins them.
build_ffmpeg() {
  source_of "https://ffmpeg.org/releases/ffmpeg-$ffmpeg.tar.xz" "$ffmpeg_sha256"
  local architecture library
  for architecture in "${architectures[@]}"; do
    mkdir -p "$work/ffmpeg-$architecture"
    (
      cd "$work/ffmpeg-$architecture"
      "$work/ffmpeg-$ffmpeg/configure" \
        --prefix="$work/ffmpeg-$architecture/installed" \
        --cc="clang -arch $architecture" --arch="$architecture" --target-os=darwin \
        --enable-cross-compile \
        --disable-everything --disable-programs --disable-doc --disable-debug \
        --disable-network --disable-autodetect --disable-asm \
        --disable-avdevice --disable-avfilter --disable-swscale \
        --enable-static --disable-shared \
        --enable-avcodec --enable-avformat --enable-avutil --enable-swresample \
        --enable-demuxer=smacker,bink,mp3 \
        --enable-decoder=smacker,smackaud,bink,binkaudio_dct,binkaudio_rdft,mp3float,mp3 \
        --enable-parser=mpegaudio \
        --enable-protocol=file
      make -j"$(sysctl -n hw.ncpu)" install
    ) > "$work/ffmpeg-$architecture.log" 2>&1 || { tail -40 "$work/ffmpeg-$architecture.log" >&2; exit 1; }
  done
  mkdir -p "$libraries/lib"
  cp -R "$work/ffmpeg-${architectures[0]}/installed/include" "$libraries/"
  for library in avformat avcodec swresample avutil; do
    local parts=()
    for architecture in "${architectures[@]}"; do
      parts+=("$work/ffmpeg-$architecture/installed/lib/lib$library.a")
    done
    lipo -create "${parts[@]}" -output "$libraries/lib/lib$library.a"
  done
}

# A finished build of the same versions is used again.
stamp="SDL $sdl, FFmpeg $ffmpeg, Dear ImGui $imgui, toml++ $tomlplusplus"
if [ "$(cat "$libraries/versions" 2> /dev/null)" != "$stamp" ]; then
  rm -rf "$libraries"
  mkdir -p "$libraries"
  build_ffmpeg
  build_sdl
  source_of "https://github.com/marzer/tomlplusplus/archive/refs/tags/v$tomlplusplus.tar.gz" "$tomlplusplus_sha256"
  mv "$work/tomlplusplus-$tomlplusplus" "$libraries/tomlplusplus"
  # The editors' dialogs compile Dear ImGui from its source.
  source_of "https://github.com/ocornut/imgui/archive/refs/tags/v$imgui.tar.gz" "$imgui_sha256"
  mv "$work/imgui-$imgui" "$libraries/imgui"
  echo "$stamp" > "$libraries/versions"
fi

cmake --preset mac -DHOMM3_LIBRARIES="$libraries" -DHOMM3_IMGUI="$libraries/imgui" -DHOMM3_TOMLPLUSPLUS="$libraries/tomlplusplus" \
  -DCMAKE_OSX_ARCHITECTURES="$(IFS=';'; echo "${architectures[*]}")"
cmake --build --preset mac "$@"
echo "Built $PWD/build/mac/Game/Heroes III.app"
echo "Built $PWD/build/mac/Editor/Heroes III Map Editor.app"
echo "Built $PWD/build/mac/CampaignEditor/Heroes III Campaign Editor.app"
