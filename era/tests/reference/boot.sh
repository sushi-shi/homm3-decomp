#!/bin/sh
# Runs only in the recorder's private namespace.
set -eu
chmod 700 "$XDG_RUNTIME_DIR"
if [ "$#" = 0 ]; then
    exec xvfb-run -a -s "-screen 0 800x600x16 -nolisten tcp" /bin/sh /work/boot.sh batch
fi

wineboot -i
trap 'wineserver -k || true' EXIT
timeout -k 2 45 wine explorer /desktop=Reference,800x600 h3era.exe /S0 /I0 &
pid=$!
for i in $(seq 1 200); do
    if grep -q '^Window' probe.txt 2>/dev/null; then break; fi
    if ! kill -0 "$pid" 2>/dev/null; then wait "$pid"; exit 1; fi
    sleep .1
done
# Select New Game, Single Scenario and the only staged map. The original
# runtime registers named ERM triggers here. The Lua batch exits from PI,
# before the first turn or any gameplay inputs.
sleep 3.5
xdotool key n
sleep 1.6
xdotool key s
sleep 1.6
xdotool mousemove 487 552
sleep .1
xdotool mousedown 1
sleep .15
xdotool mouseup 1
wait "$pid"
grep -q '^Done ' probe.txt
