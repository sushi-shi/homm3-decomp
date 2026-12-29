# Recording and replaying a private test game

`record.py play` lets you play a turn at a time in the original ERA 2.306.
Finish the recording on the adventure map. The port then plays those moves
in order and the oracle compares the two games at every move. A later
`replay` starts fresh copies of both games, so a change to the port can be
checked against the same choices.

## Start a game

Follow [the setup instructions](README.md#setting-it-up) once. Run from
the repository root with `ERA_2306` and your staged oracle cache available.
After changing C++ or Luau, rebuild `EraOracle`. Interactive play also
needs a local display and Python with Tk. Check with `python3 -c 'import tkinter'`.
Headless playback and both smoke tests work without Tk.

```sh
python3 era/tests/oracle/record.py play coast
python3 era/tests/oracle/record.py replay coast
```

To repeat a session from a different checkout, run this from the checkout
you want to test. The original recording stays where it is. The current
checkout writes a new private replay directory and runs its own binaries.

```sh
python3 era/tests/oracle/record.py replay coast --from-plays ../h3-era-reference/build/oracle/plays
```

Only replay your own test files. The recorder checks the map, the picture
shown for each choice and the resulting list of moves before comparing
this checkout's port. A changed input stops the replay.

The default game uses the Released preset, seed 2306 and
`A Viking We Shall Go Allied.h3m`. Choose another staged map by its file
name, or use `field` for an open test map or `towns` for the town screens.

```sh
python3 era/tests/oracle/record.py play gate --preset WoG --map towns --seed 91
python3 era/tests/oracle/record.py replay gate --exact-pixels
```

Presets are `Released`, `Era`, `WoG`, `AdvancedClasses` and the small
`core` test configuration. Use `--original` to record or repeat just the
original while the port is being built. Give every new recording a fresh
name. Replay and comparison always create separate results.

Only the preview window receives your explicit clicks. The game itself
stays on the sandbox display. The player reads the game's own 800 × 600
picture and choices through files in a private folder. No desktop
recording, typed text, network connection or sound is involved. Keep the
output private. It contains local game images, script traces and test
saves. The installed games and your normal saves stay outside the writable
test directories.

## Controls

| In the test window | Action |
| --- | --- |
| Adventure map | Left click to select a route, then click again to travel. Click the side controls to open screens. |
| Adventure map | Middle click to center the view or click the radar to go there. |
| Map, window or battle | Right click for information. Shift, Ctrl and Alt modify clicks. |
| Battle | Aim within the hex to choose the attack direction, or use the controls along the bottom. **Finish battle automatically** hands the rest to the game. |
| Town, recruitment, meeting or other window | Click the game controls or choose **Back** to end that screen's list of clicks. |
| Question or list | Use the choices beside the image. Scroll long lists by the scrollbar. Tick boxes can be combined before pressing **OK**. |
| Adventure map | **End turn with computers** runs the other players. **Next day without computers** skips their actions for a quicker test. |
| Adventure map | Choose **Finish recording** after at least one move. |

The initial map setup and menus use the oracle's defaults. Play begins
after the map opens. Each action waits for the game to finish its work
before accepting another click. Chat, free-form text, arbitrary hotkeys,
continuous dragging and manually timed animation are outside this player.
The oracle handles placement and automated combat turns. A manager with
no oracle input handler may close on its own. An ignored click on empty
space can bring back the same prompt without creating a move.

Closing the player during a move or leaving a prompt unanswered for eight
minutes interrupts recording. Inspect the remaining `live/records.txt` if
the game stops. A partial input file alone cannot be replayed as a complete
game.

## Read the comparison

Each run prints its own directory below `build/oracle/plays/NAME/`.
The initial run lives in `recording/` and each repetition under a fresh
`replay-…/`. The two games run one at a time.

| File inside a run | Contents |
| --- | --- |
| `config.json` and `play.txt` | Map fingerprint, settings and generated oracle scenario. |
| `inputs.jsonl` | Numeric choices plus fingerprints of the prompt text and picture before each reply. |
| `moves.json` | The game commands, camera, pointer, window clicks and answers resolved by the original. |
| `original/` and `port/` | Individual records, states and compressed game pictures. |
| `report/changes.tsv.gz` | Named save fields with their original pre-move value and both post-move values. Includes changes the games agree on. |
| `report/differences.tsv` and `report/compared.tsv` | The [oracle reports](README.md#running) for state, draws, dialogs, battles, scripts and visible differences. |
| `pictures/play.tsv` and `pictures/*.png` | Frame pairings and crops of visible differences. |
| `report/pixels.tsv` | The unfiltered count of different RGB565 pixels for each pair and the first mismatch at zero-based x,y. A missing pair has no count. |

Use the move and picture columns of `report/pixels.tsv` to inspect a complete
pair. The command prints the path to a private PNG containing the original,
the port and the exact differences. If only one side took a picture, it
shows that side. Use `--run replay-…` to inspect a repetition.

```sh
python3 era/tests/oracle/record.py show coast move-0001 1
gzip -dc build/oracle/plays/coast/recording/report/changes.tsv.gz | head
```

A normal comparison uses the [oracle's picture criteria](README.md#pictures).
`--exact-pixels` additionally fails on any changed pixel or missing pair.
A nonzero exit can mean a recorded difference, a game stopping, or a stale
recording. Check the first failing move. Both games keep their map open
across actions, so a difference can affect later turns.

The original saves before and after each move and supplies the answers
and random draws for the port. Known mod buttons appear as names such as
`@bank` in `moves.json` because the games give them different numbers.
The initial comparison checks the map start.
The port starts play from the original's first pre-move save, after the
computer heroes have gained their levels. It carries its own state forward
and reads the remaining checkpoints after the last action. This preserves
routes and other state lost on reload. The state report covers what the
oracle can recover from saves.
Unmapped ERM variables are listed separately in the console. During a
fresh replay the first changed prompt, image, map or resolved action
stops the run. A changed screen blocks the reply. If the old prompt matches a saved
picture, a screen mismatch reports that file and the exact bounding box
of changed pixels in the new `live/preview.raw`. For example, recordings
from before the oracle began holding the combat film at frame one can
stop on the results window. Review the change before recording a new game.

## Verification without a person at the controls

The first command checks the protocol and command order with temporary
files. The others run both games in the sandbox. The short route selects
a nearby tile, tries to walk there, inspects the hero and advances one
day. The skirmish uses the oracle's fixed test opponent, defends once
and lets the computer finish. These paths also work with `--original`.

```sh
python3 era/tests/oracle/test_record.py
python3 era/tests/oracle/record.py play route --smoke
python3 era/tests/oracle/record.py replay route
python3 era/tests/oracle/record.py play skirmish --smoke-battle
```
