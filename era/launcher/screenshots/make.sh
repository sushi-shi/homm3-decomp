#!/usr/bin/env bash
# Take the pictures of this folder again.
#
#   era/launcher/screenshots/make.sh "/path/to/Heroes III Complete" [launcher] [wog] [classes] [hd]
#
# Without a name it takes all of them, "hd" only if the installed game has the
# HD mod. Linux with Nix. Build the game, EraLink
# and luau-analyze first, as era/README.md says, and the launcher with cargo.
# HEROES3 names another program than build/linux/Game/heroes3. The installed
# game is only read. Only "hd" shows its HD mod, the others are pictures of the
# rules alone. The game runs without sound in virtual displays of its own.
#
# The scenes are the mod in "scenes". It borrows modules of the shipped rules,
# which a mod cannot do, so it is laid over a copy of them.
set -euo pipefail
cd "$(dirname "$0")/../../.."
root=$PWD here=$PWD/era/launcher/screenshots
complete=$(readlink -f "${1:?the folder of the installed game}"); shift
hdmod=$(find "$complete" -maxdepth 1 -iname _hd3_data)
wanted=" ${*:-launcher wog classes ${hdmod:+hd}} "
game=$(readlink -f "${HEROES3:-build/linux/Game/heroes3}")
linker=build/runtime/EraLink
[ -x $linker ] || linker=build/linux/Era/EraLink
unset PYTHONPATH WAYLAND_DISPLAY
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT

paths() { nix build --no-link --print-out-paths --inputs-from . "${@/#/nixpkgs#}"; }
tools=$(paths xvfb-run xdotool imagemagick oxipng | sed 's|$|/bin|' | paste -sd:)
export PATH="$tools:$PATH"
art=$(nix build .#era-resource-payload --no-link --print-out-paths)
# The installed game without _HD3_Data.
plain=$work/complete
mkdir "$plain"
for part in "$complete"/*; do
    case ${part##*/} in _[Hh][Dd]3_*) ;; *) ln -s "$part" "$plain/" ;; esac
done

# keep FILE NAME [CROP]: the same pixels as a small PNG.
keep() {
    magick "$1" ${3:+-crop "$3" +repage} -strip "PNG24:$here/$2.png"
    oxipng -q -o 4 --strip safe "$here/$2.png"
    echo "era/launcher/screenshots/$2.png"
}

pack() { # PRESET FILE: a pack, with the scenes for a preset
    local rules=$2-rules
    cp -r era/rules "$rules"
    cp -r "$here/scenes/." "$rules/"
    python3 era/pack.py --source "$rules" --preset "$1" --enable picture_scenes \
        --linker $linker --output "$2.pack" --profile "$2.cfg" > /dev/null
}

# play NAME PRESET DISPLAY SCRIPT [GAME]: SCRIPT runs beside the game, whose screen of
# 1280x720 fills the display. "click" and "double" count from the 800x600
# window in its middle. The panel of the adventure map stands at the right edge:
# "hero" and "town" open the first one of its lists. GAME is the folder of
# another installed game than the one without the HD mod.
play() {
    local at=$work/$1 own=$work/$1/own
    mkdir -p "$at/pictures" "$own"
    pack "$2" "$at/era"
    cp "$at/era.cfg" "$own/"
    cat > "$at/run.sh" <<RUN
"$game" /I0 /S0 > "$at/game.log" 2>&1 & game=\$!
key() { xdotool key \$1; sleep \${2:-1}; }
press() {
    xdotool mousemove \$1 \$2; sleep 0.25
    xdotool mousedown 1; sleep 0.08; xdotool mouseup 1; sleep \${3:-1}
}
click() { press \$((240 + \$1)) \$((60 + \$2)) \${3:-1}; }
double() { click \$1 \$2 0.1; click \$1 \$2 \${3:-2}; }
hero() { press 1120 215 0.1; press 1120 215 3; }
town() { press 1250 215 0.1; press 1250 215 3; }
# At its edge the adventure map would scroll.
away() { xdotool mousemove \${1:-1279} \${2:-719}; sleep 0.5; }
take() { import -window root "$at/pictures/\$1.png"; }
sleep 16
$4
kill \$game
RUN
    env SDL_VIDEODRIVER=x11 SDL_AUDIODRIVER=dummy PULSE_SERVER=unix:/nonexistent \
        HOMM3_DATA="${5:-$plain}" HOMM3_USER_DATA="$own" HOMM3_INPUT_RECORD=off \
        H3ERA_PROFILE="$own" H3ERA_PACK="$at/era.pack" H3ERA_RESOURCES="$art" H3ERA_WIDE_BATTLES=1 \
        nice -n 19 xvfb-run -n "$3" -s "-screen 0 1280x720x24" timeout 200 bash "$at/run.sh"
    if grep -n '\.luau\|budget' "$own/era.log"; then echo "$1: the log names an error" >&2; fi
}

middle=800x600+240+60
wog() {
    play wog WoG 161 '
click 148 535 2; away; take menu
click 660 75 4; click 90 155 3; click 238 42 2; away; take generation-settings
click 738 572 2; click 660 75 4; click 495 555 10   # Scenario, Begin
key Return 2; key 3 3; away 1000 700; take landmarks
key 1 2; hero; away; take hero
click 425 45 2; away; take commander; key Return 1
double 107 525; click 322 345 2; away; take stack-experience
key Return 1; key Return 1; key Return 1
key 2 4; key Escape 5; away; take battle'
    keep "$work/wog/pictures/landmarks.png" landmarks
    for name in generation-settings hero commander stack-experience; do
        keep "$work/wog/pictures/$name.png" $name $middle
    done
    keep "$work/wog/pictures/menu.png" menu $middle
    keep "$work/wog/pictures/battle.png" battle 924x634+176+44
}

classes() {
    play classes AdvancedClasses 162 '
click 148 535; click 660 75 4; click 660 75 4; click 495 555 9
away; take class-options
click 400 487 8; key Return 1.5; key Return 1.5; key Return 1.5
key 1 2; hero; click 210 252; click 400 398 3; away; take promotion
key Return 2; key w 2; away; take class-points'
    for name in class-options promotion class-points; do
        keep "$work/classes/pictures/$name.png" $name $middle
    done
}

# The same rules with the HD mod, its settings changed to this screen.
hd() {
    local with=$work/with-hd part ini
    [ -n "$hdmod" ] || { echo "hd: no HD mod in $complete" >&2; return 1; }
    mkdir -p "$with/_HD3_Data/Settings"
    for part in "$plain"/*; do ln -s "$(readlink "$part")" "$with/"; done
    for part in "$hdmod"/*; do
        [ "${part##*/}" = Settings ] || ln -s "$part" "$with/_HD3_Data/"
    done
    ini=$hdmod/Settings/sod.ini
    [ -f "$ini" ] || ini="$hdmod/Settings/#default#sod.ini"
    {
        LC_ALL=C sed '/^<\(Graphics\.Resolution\|Graphics\.v2\.Mode\|HD\.QuickCombat\)>/d' "$ini"
        printf '<%s> = %s\r\n' Graphics.Resolution 1280x720 Graphics.v2.Mode 5 HD.QuickCombat 0
    } > "$with/_HD3_Data/Settings/sod.ini"
    play hd WoG 164 '
click 148 535 2; click 660 75 4; click 660 75 4   # Scenario
click 527 112 3; away; take hd-random-map
click 527 112 2; click 527 97 3; click 495 555 10   # Begin
key Return 2; key Return 2; key 3 3; away; take hd-map
key 1 2; hero; away; take hd-hero; key Return 1
town; away; take hd-town; key Escape 2
key 2 4; key Escape 5; away; take hd-battle
key q 3; key Return 10; away; take hd-fight-again' "$with"
    for name in random-map map hero town battle fight-again; do
        keep "$work/hd/pictures/hd-$name.png" hd-$name
    done
}

# The launcher sees folders with neutral names and nothing of this machine. The
# archives of the game are sparse files with the real beginnings, which is what
# it looks at.
launcher() {
    local at=$work/launcher data=$work/launcher/Data tree=/home/player/ERA there="/home/player/Games/Heroes III Complete"
    local mesa lib file
    mkdir -p "$data" "$at/pictures" "$at/era"
    for file in "$complete"/Data/*; do
        head -c 2M "$file" > "$data/$(basename "$file")"
        truncate -s "$(stat -Lc %s "$file")" "$data/$(basename "$file")"
    done
    cp "$game" "$at/era/heroes3"
    python3 era/pack.py --linker $linker --output "$at/era/era.pack" --profile "$at/era.example" > /dev/null
    cat > "$at/steps.sh" <<'STEPS'
/home/player/ERA/era-launcher & launcher=$!
for _ in $(seq 60); do
    window=$(xdotool search --onlyvisible --name "ERA Launcher" | tail -1) && [ -n "$window" ] && break
    sleep 0.5
done
press() { xdotool mousemove --window "$window" "$1" "$2"; sleep 0.3; xdotool click 1; sleep 0.8; }
take() { xdotool mousemove 1500 900; sleep 1.5; import -window "$window" "/pictures/$1.png"; }
sleep 3
xdotool windowfocus "$window"
press 350 54; take launcher
press 528 54; press 200 110; xdotool type commander; sleep 1; press 200 354; take scripts
press 625 54; xdotool mousemove --window "$window" 270 400; xdotool click --repeat 15 --delay 60 5; sleep 1; take installation
kill $launcher
STEPS
    mesa=$(paths mesa | head -1)
    lib=$(paths libGL libx11 libxcursor libxi libxkbcommon libxrandr vulkan-loader wayland | sed 's|$|/lib|' | paste -sd:)
    nix shell --inputs-from . nixpkgs#bubblewrap -c bwrap \
        --ro-bind /nix/store /nix/store --proc /proc --dev /dev --tmpfs /tmp --perms 1777 --dir /tmp/.X11-unix \
        --ro-bind /run/current-system /run/current-system --ro-bind /etc/fonts /etc/fonts --ro-bind /bin /bin \
        --tmpfs /home --dir /home/player --ro-bind "$at/steps.sh" /steps.sh \
        --bind "$at/pictures" /pictures --bind "$at/era" $tree \
        --ro-bind era/launcher/target/release/era-launcher $tree/era-launcher --bind "$data" "$there/Data" \
        --ro-bind "$complete/Maps" "$there/Maps" \
        --unshare-net --unshare-pid --die-with-parent --clearenv --setenv HOME /home/player \
        --setenv H3ERA_RESOURCES "$art" --setenv HOMM3_DATA "$there" \
        --setenv PATH "$tools:/run/current-system/sw/bin" --setenv LD_LIBRARY_PATH "$lib" \
        --setenv LIBGL_ALWAYS_SOFTWARE 1 --setenv WGPU_BACKEND gl \
        --setenv __EGL_VENDOR_LIBRARY_DIRS "$mesa/share/glvnd/egl_vendor.d" --setenv LIBGL_DRIVERS_PATH "$mesa/lib/dri" \
        -- timeout 90 xvfb-run -n 163 -s "-screen 0 1920x1080x24" bash /steps.sh > "$at/log" 2>&1
    for name in launcher scripts installation; do keep "$at/pictures/$name.png" $name; done
}

# Each has a display and a player's folder of its own, so they run side by side.
jobs=()
for part in launcher wog classes hd; do
    [[ $wanted == *" $part "* ]] && { $part & jobs+=($!); }
done
status=0
for job in "${jobs[@]}"; do wait "$job" || status=1; done
exit $status
