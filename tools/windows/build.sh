#!/usr/bin/env bash
# Builds "Heroes III.exe" for 64-bit Windows on a Mac (docs/porting.md,
# "Windows"). On Linux `nix build .#windows` does the same.
#
#   tools/windows/build.sh [arguments for the build, such as -j4]
#
# It needs CMake and Ninja. The compiler, llvm-mingw, is fetched, and SDL3 and
# FFmpeg are built once, from pinned sources, into build/windows-libraries.
# They become part of the program, which needs nothing else.
set -euo pipefail
cd "$(dirname "$0")/../.."

[ "$(uname -s)" = Darwin ] || { echo "build.sh: this builds on a Mac only" >&2; exit 2; }
for tool in cmake ninja make; do
  command -v "$tool" > /dev/null || { echo "build.sh: $tool is missing" >&2; exit 2; }
done

mingw=20261215
mingw_sha256=b4351e7d29b9b0a706802a29e9006b0c617e06608d8d781d521d463c783bf46c
sdl=3.4.8
sdl_sha256=e9fff7467fb60f037e6708da18b25560649e4c63edc2a69bb871b960d9cbfbba
ffmpeg=8.1
ffmpeg_sha256=b072aed6871998cce9b36e7774033105ca29e33632be5b6347f3206898e0756a
tomlplusplus=3.4.0
tomlplusplus_sha256=8517f65938a4faae9ccf8ebb36631a38c1cadfb5efa85d9a72e15b9e97d25155
imgui=1.93.1
imgui_sha256=ab054563b427b32d3096a1bd975813d355aaabecfeb537f13cfda9d1dedfe2af
target=x86_64-w64-mingw32
libraries="$PWD/build/windows-libraries"
work="$libraries/work"
toolchain="$work/llvm-mingw-$mingw-ucrt-macos-universal"
export PATH="$toolchain/bin:$PATH"

# source_of URL SHA256: a release unpacked into $work, checked first.
source_of() {
  local file="$work/${1##*/}"
  mkdir -p "$work"
  [ -f "$file" ] || curl -fsSL -o "$file" "$1"
  echo "$2  $file" | shasum -a 256 -c - > /dev/null || { rm -f "$file"; echo "build.sh: $1 is not the pinned file" >&2; exit 1; }
  tar xf "$file" -C "$work"
}

build_sdl() {
  source_of "https://github.com/libsdl-org/SDL/releases/download/release-$sdl/SDL3-$sdl.tar.gz" "$sdl_sha256"
  cmake -S "$work/SDL3-$sdl" -B "$work/sdl" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$libraries" -DCMAKE_TOOLCHAIN_FILE="$PWD/cmake/mingw-w64.cmake" \
    -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF
  cmake --build "$work/sdl"
  cmake --install "$work/sdl"
}

# FFmpeg with what the game plays, as on the Mac.
build_ffmpeg() {
  source_of "https://ffmpeg.org/releases/ffmpeg-$ffmpeg.tar.xz" "$ffmpeg_sha256"
  mkdir -p "$work/ffmpeg"
  (
    cd "$work/ffmpeg"
    "$work/ffmpeg-$ffmpeg/configure" \
      --prefix="$libraries" --cc=$target-clang --cxx=$target-clang++ \
      --ar=llvm-ar --ranlib=llvm-ranlib --nm=llvm-nm --strip=llvm-strip --windres=$target-windres \
      --arch=x86_64 --target-os=mingw32 --enable-cross-compile \
      --disable-everything --disable-programs --disable-doc --disable-debug \
      --disable-network --disable-autodetect --disable-asm \
      --disable-avdevice --disable-avfilter --disable-swscale \
      --enable-static --disable-shared \
      --enable-avcodec --enable-avformat --enable-avutil --enable-swresample \
      --enable-demuxer=smacker,bink,mp3 \
      --enable-decoder=smacker,smackaud,bink,binkaudio_dct,binkaudio_rdft,mp3float,mp3 \
      --enable-parser=mpegaudio --enable-protocol=file
    make -j"$(sysctl -n hw.ncpu)" install
  ) > "$work/ffmpeg.log" 2>&1 || { tail -40 "$work/ffmpeg.log" >&2; exit 1; }
}

# A finished build of the same versions is used again.
stamp="llvm-mingw $mingw, SDL $sdl, FFmpeg $ffmpeg, Dear ImGui $imgui, toml++ $tomlplusplus"
if [ "$(cat "$libraries/versions" 2> /dev/null)" != "$stamp" ]; then
  rm -rf "$libraries"
  mkdir -p "$libraries"
  source_of "https://github.com/mstorsjo/llvm-mingw/releases/download/$mingw/llvm-mingw-$mingw-ucrt-macos-universal.tar.xz" "$mingw_sha256"
  build_ffmpeg
  build_sdl
  source_of "https://github.com/marzer/tomlplusplus/archive/refs/tags/v$tomlplusplus.tar.gz" "$tomlplusplus_sha256"
  mv "$work/tomlplusplus-$tomlplusplus" "$libraries/tomlplusplus"
  # The editors' dialogs compile Dear ImGui from its source.
  source_of "https://github.com/ocornut/imgui/archive/refs/tags/v$imgui.tar.gz" "$imgui_sha256"
  mv "$work/imgui-$imgui" "$libraries/imgui"
  echo "$stamp" > "$libraries/versions"
fi

cmake -S . -B build/windows -G Ninja -DHOMM3_PLATFORM=Windows -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake -DCMAKE_PREFIX_PATH="$libraries" \
  -DHOMM3_IMGUI="$libraries/imgui" -DHOMM3_TOMLPLUSPLUS="$libraries/tomlplusplus"
cmake --build build/windows "$@"
echo "Built $PWD/build/windows/Game/Heroes III.exe"
echo "Built $PWD/build/windows/Editor/Heroes III Map Editor.exe"
echo "Built $PWD/build/windows/CampaignEditor/Heroes III Campaign Editor.exe"
echo "The licences in $PWD/build/windows/licences belong to the game and the editors"
