#!/usr/bin/env bash
# Make the pictures of this folder again: all of them, or the named ones.
#
#   launcher/screenshots/make.sh
#   launcher/screenshots/make.sh launcher town mirrored-map
#
# "launcher" stands for the three pages of the launcher; every other name is
# a script of tests/game/scripts/shots. Linux with Nix. The folders of the
# installed game and of the HD mod come from ~/.config/homm3/tests.toml
# (docs/hd-testing.md); both are only read.
set -euo pipefail
cd "$(dirname "$0")/../.."

# Script and variant of the suite "shots" (tests/game/suites.toml). A script
# names its pictures itself.
scripts=(
    "adventure-map 1280x720"
    "battle 1280x720"
    "town 1280x720"
    "exchange 1280x720"
    "hero 1280x720"
    "quest-log 1280x720"
    "hero-picker 800x600"
    "spell-book 800x600"
    "mirrored-map mirrored"
    "filters scaled"
)
here=launcher/screenshots
game=build/test-cxx17/src/Game/HEROES3.EXE
wanted=" ${*:-launcher ${scripts[*]%% *}} "

# The tools of another checkout must not get into this build.
unset HOMM3_TOOLCHAIN MSVC_DIR PYTHONPATH HOMM3_OBJDIFF_WRAPPED HOMM3_DIR

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

paths() { nix build --no-link --print-out-paths --inputs-from . "${@/#/nixpkgs#}"; }

# picture FILE NAME: the same pixels as a small PNG.
picture() {
    nix shell --inputs-from . nixpkgs#imagemagick nixpkgs#oxipng -c sh -c '
        magick "$1" -strip "PNG24:$2" && oxipng -q -o 4 --strip safe "$2"' \
        sh "$1" "$here/$2.png"
    echo "$here/$2.png"
}

config() {
    sed -n "s/^$1 *= *\"\(.*\)\".*/\1/p" ~/.config/homm3/tests.toml
}

game_pictures() {
    local script=$1 variant=$2 log=$work/$1.log out file name
    nice -n 19 nix run .#gametest -- try "tests/game/scripts/shots/$script.test" \
        --variant "shots/$variant" --game "$game" --jobs 1 2>&1 | tee "$log" | grep "^$script:"
    out=$(sed -n "s/^$script: ran, output in //p" "$log")
    if [ -z "$out" ]; then
        cat "$log" >&2
        return 1
    fi
    for file in "$out"/*.bmp; do
        name=$(basename "$file" .bmp)
        picture "$file" "${name%.screen}"
    done
}

# The launcher in a virtual display. It sees folders with neutral names, as
# the third page shows them, and nothing of this machine: the game's archives
# are sparse files with the real beginnings, since it wants them writable.
launcher_pictures() {
    local install hd data archive lib bin mesa
    install=$(config install)
    hd=$(dirname "$(config hd-data)")
    cargo build --manifest-path launcher/Cargo.toml --release --locked --offline
    data=$work/Data
    mkdir -p "$data" "$work/pictures" "$work/bin"
    for archive in "$install"/Data/*; do
        head -c 2M "$archive" > "$data/$(basename "$archive")"
        truncate -s "$(stat -c %s "$archive")" "$data/$(basename "$archive")"
    done
    # Nothing is started; the launcher only looks whether there is a Wine.
    printf '#!/bin/sh\nexit 0\n' > "$work/bin/wine"
    chmod +x "$work/bin/wine"
    cat > "$work/steps.sh" <<'STEPS'
/home/player/homm3/launcher/target/release/hd-launcher &
launcher=$!
window=
for _ in $(seq 60); do
    window=$(xdotool search --onlyvisible --name "HoMM3 HD Launcher" | tail -1) && [ -n "$window" ] && break
    sleep 0.5
done
# take NAME [X Y]: click there, take the pointer away, save the window.
take() {
    if [ $# -gt 1 ]; then
        xdotool mousemove --window "$window" "$2" "$3"
        sleep 0.3
        xdotool click 1
    fi
    sleep 0.3
    xdotool mousemove 5 5
    sleep 2
    import -window "$window" "/pictures/$1.png"
}
sleep 3
take launcher
take tweaks 120 157
take launcher-settings 198 157
kill $launcher
STEPS
    mesa=$(paths mesa)
    lib=$(paths libGL libx11 libxcursor libxi libxkbcommon libxrandr vulkan-loader wayland |
        sed 's|$|/lib|' | paste -sd:)
    bin=$(paths xvfb-run xdotool imagemagick | sed 's|$|/bin|' | paste -sd:)
    local complete="/home/player/Games/Heroes III Complete" tree=/home/player/homm3
    local -a files=()
    local name
    for name in "$install"/Maps "$install"/*.[Dd][Ll][Ll] "$install"/Heroes3.exe; do
        files+=(--ro-bind "$name" "$complete/$(basename "$name")")
    done
    nix shell --inputs-from . nixpkgs#bubblewrap -c bwrap \
        --ro-bind /nix/store /nix/store --proc /proc --dev /dev \
        --tmpfs /tmp --perms 1777 --dir /tmp/.X11-unix \
        --ro-bind /run/current-system /run/current-system \
        --ro-bind /etc/fonts /etc/fonts --ro-bind /bin /bin \
        --tmpfs /home --dir /home/player \
        --ro-bind "$work/bin" /home/player/bin --ro-bind "$work/steps.sh" /steps.sh \
        --bind "$work/pictures" /pictures \
        --ro-bind launcher/target/release/hd-launcher $tree/launcher/target/release/hd-launcher \
        --ro-bind "$game" $tree/build/src/Game/HEROES3.EXE \
        --bind "$data" "$complete/Data" "${files[@]}" \
        --ro-bind "$hd/_HD3_Data" "$complete/_HD3_Data" \
        --ro-bind "$hd/HD_LauncherNative.dll" "$complete/HD_LauncherNative.dll" \
        --ro-bind "$hd/HD_VGL2.dll" "$complete/HD_VGL2.dll" \
        --unshare-net --unshare-pid --die-with-parent --clearenv \
        --setenv HOME /home/player \
        --setenv PATH "/home/player/bin:$bin:/run/current-system/sw/bin" \
        --setenv LD_LIBRARY_PATH "$lib" \
        --setenv LIBGL_ALWAYS_SOFTWARE 1 --setenv WGPU_BACKEND gl \
        --setenv __EGL_VENDOR_LIBRARY_DIRS "$mesa/share/glvnd/egl_vendor.d" \
        --setenv LIBGL_DRIVERS_PATH "$mesa/lib/dri" \
        -- xvfb-run -a -s "-screen 0 1920x1080x24" bash /steps.sh
    for name in launcher tweaks launcher-settings; do
        picture "$work/pictures/$name.png" $name
    done
}

nice -n 19 nix run .#check -- --build-only
if [[ $wanted == *" launcher "* ]]; then
    launcher_pictures
fi
for entry in "${scripts[@]}"; do
    if [[ $wanted == *" ${entry% *} "* ]]; then
        game_pictures ${entry% *} ${entry#* }
    fi
done
