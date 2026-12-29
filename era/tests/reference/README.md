# Replaying ERA rules

Run this from the repository root after building the host runtime and the
script pack.

```sh
python3 era/tests/replay.py
python3 era/tests/replay.py --wog
python3 era/tests/replay.py --group artillery --group movement
```

The replay uses the compiled Luau runtime and the same pack as the game.
It needs no Windows executable, display, game data or ERM checkout. Override
`--runtime`, `--pack` or `--fixture` for another build. A mismatch prints
the inputs and both results, then the process exits with a nonzero status.
All groups are checked for missing or reordered cases even when replaying
one group. By default each rule runs in its own minimal profile. `--wog`
loads the [WoG preset](../wog.cfg) in launcher order and selects the 4,861
cases whose modules and settings apply, including placement at 100%.

[The capture](era-2.306.tsv) stores a rule name, space-separated numeric
inputs and the values observed in the original runtime. Headers identify
the upstream Git commit, source blobs and column names. Some inputs, such
as the creature's base defense, come from the reference engine's tables.
The replay keeps them separate from the outputs it checks.

| Group | Cases | What was recorded |
| --- | ---: | --- |
| `start` | 1 | All seven resource deltas across First Money on player 0 |
| `rank` | 32 | Enemy of the People ranks at and around fight-value thresholds |
| `effect` | 150 | Effects of 15 achievements at ranks 0 through 9 |
| `specialty` | 28 | Opening spell and friendly flag for each secondary skill |
| `resource` | 308 | Sorcery bonus in map units at eleven levels and four masteries |
| `mysticism` | 68 | Enemy mana after withholding, including low and odd balances |
| `creature` | 1,456 | Four specialty bonuses for each of the 112 original town units at thirteen hero levels |
| `movement` | 17 | Lowest and highest movement charged for stepping onto an artifact |
| `magic` | 100 | Eagle Eye damage limits from the in-game preview function |
| `artillery` | 762 | Efficiency, shot count and damage bounds for six heroes, including other creature specialists |
| `eagle` | 12 | Maximum learnable spell level by Wisdom and Eagle Eye mastery |
| `scroll` | 70 | Scroll eligibility and target allegiance for each spell |
| `investment` | 18 | Town investment resource for all nine towns with and without mithril |
| `companion` | 1,162 | Experience, level and six combat bonuses for 166 henchmen at seven progression points |
| `eligibility` | 60 | Whether any troop can become a henchman, including lone stacks and emissaries |
| `living` | 60 | Round activation and spell index after passing the action roll |
| `earthquake` | 252 | Selected spell for 42 acting stacks and six lists of five scrolls, including duplicates |
| `hex` | 132 | Index chosen within legal battlefield positions at different chances and list lengths |
| `placement` | 288 | Number of accepted rolls for 24 object types at twelve replacement rates |
| `troop` | 1,469 | WoG specialty damage and hit points for 112 town units and the ballista at 13 levels |
| `automatic` | 70 | Spell substitution and automatic casting interval for every spell specialty |
| `counter` | 32 | Eagle Eye counterspell chance for each rank and combination of three artifacts |
| `study` | 1,680 | Scholar eligibility by spell, Wisdom, Scholar rank and prior knowledge |
| `aid` | 830 | First Aid casualties restored for 166 creatures at five combinations of level, skill, equipment, roll and losses |
| `week` | 166 | Weekly bonuses and permission to place the creature on the map |

The 9,223 cases use 14 upstream files including two shared libraries.
First Money runs as a whole script. Most other cases use selected original
functions and their required callees in isolation. Two Living Scrolls
helpers stop short of the graphical battle. The driver records the selected
spell, including the neutral Earthquake retry, and the index into a supplied
list of legal positions. The engine supplies the positions and applies the
spell separately. For Mysticism the driver chooses
the non-interactive flag so the original rule can withhold mana without
showing its notification. The movement driver resets the same hero's
movement before each of 96 original calls per cost and requires two distinct
outcomes. The replay compares those extrema against the set produced by
all 101 port rolls. This checks available outcomes. Probability, trigger
order across mods, the exact random sequence and campaign state require
separate evidence.

For a WoG creature specialty, the driver supplies the creature table
values in place of a live stack. It runs the original exclusions, bonus
function and conversion of fractional hit points to an integer. Spell
specialties use the original spell table and a temporary hero. The
counterspell check supplies the defending hero directly, reads the
equipped artifacts in ERM and tries all 100 percent rolls in Luau.

The Scholar check runs the counting pass on one possible spell, including
the map ban and the hero's spellbook. The port receives a successful
research roll. For First Aid the recorder supplies the roll, runs the
original healing calculation and checks one damaged stack. It stops
before changing the battlefield or displaying a message. The native tests
exercise the slot search, equipment check and actual stack update.

The capture ran with a creature table in which the Santa Gremlin (173) had
the fight value 300, the value 300 and the growth 16. The `crtraits.txt` of
the released WoG mod, and the released game when it runs, have 500, 200 and 1.
Its eight rows in `companion` and `week` were computed again from the table of
the release with the original functions (`29 wog - henchmen.erm`,
`58 wog - week of monsters.erm` line 385); the same calculation gives all
1,162 recorded `companion` rows.

## Check the engine handoff

The [native integration suite](../integration.cpp) includes an integer
table generated from the same capture. It calls game code for the startup
grant, pickups, mana withholding and restoration, creature bonuses, artifact
movement, opening attacks and spell intervals on the Complete hero roster.
The [WoG tests](../wog.h) compare the loaded creature tables with the
original companion and monster week results.
They give the attacker mixed scrolls, check which spell actually affected
the target, and check that trying to remove a missing obstacle consumes
the attempt. Build and run the suite using the
[verification instructions](../../README.md#verification-without-the-game-ui).
The extended cases run when the game tables are present. Failures point to
a line in the capture.

If the fast replay passes and a native check fails, inspect the event's
caller, eligibility checks, units and application of the result. For
example, a pickup must carry its entrance flag and map gold piles store
hundreds of gold. The native artillery check seeds the game RNG, draws
within the captured limits, restores the seed and measures the target's
lost hit points. It also checks a missing machine, a protected opponent,
lethal damage, and a second shot when the extra artifact is installed.

## Refresh the reference on Linux

This optional step runs the original software. Use the English Complete
installation with `A Viking We Shall Go Allied.h3m` and a trusted local Git
checkout of [ERA Project English 2.306](https://github.com/ERA-Projects/era-project-eng/tree/a7e29ec3258c34e0750dd2654514a0845c085f91).
Keep the checkout at the pinned revision with its scripts present. A sparse
checkout needs the startup blobs available locally. The recorder can also
read installed data from `--resources`. It needs Git, Wine with 32-bit
support, Bubblewrap, xvfb-run, xdotool and the standard shell utilities.

```sh
python3 era/tests/reference/capture.py "$ERA_2306" "$H3_HOME" \
  --output build/recorded.tsv
python3 era/tests/replay.py --fixture build/recorded.tsv
diff -u era/tests/reference/era-2.306.tsv build/recorded.tsv
```

The recorder creates a temporary game directory and Wine prefix, stages
the pinned runtime and selected scripts, and mounts the required media
read-only or copies it into the temporary directory. Bubblewrap isolates
the process from the network and user profile. The virtual display selects
one scenario so ERA initializes its event table. The recorder exits at the
end of the initialization trigger before the first turn. This startup runs
once for the batch. The output path must be new.

To add a rule, select its original function and dependencies in
[suite.py](suite.py), declare the inputs and expected output fields, and
add a deterministic case list. Use [drivers.erm.in](drivers.erm.in) to set
up state, call the original rule and return values in v711 onward. Increment
v710 only after checking that the input was accepted. Keep game formulas
out of the driver. Implement the corresponding event in [replay.py](../replay.py)
and exercise the production C++ path for any new engine behavior. Regenerate
twice and compare the files before updating the tracked data. Keep only the
numeric observations and authored test code in Git.
