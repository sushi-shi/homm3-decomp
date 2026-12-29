# ERA and WoG on Complete

The reference is the user's installation of ERA Project English 2.306 (a7e29ec32) with its shipped mods, settings and data. A change to the original distribution starts a new comparison. The port uses the user's game and mod resources at run time. Do not copy game data, profiles, saves or captures into Git.

The implementation has two independent milestones. A playable, measured reference comes first. The Luau branch starts at its recorded commit so a later design choice can always be compared with the first port.

## 1. Finish the reference port

### 1.1 Recover the work and establish what was measured

1. Preserve each unfinished checkout in a separate local commit, including untracked cases. Keep the 23–25 December worktrees and their build products intact. Use a fresh checkout for integration.
2. Start at the combined `era-exact/main` commit `cd9335594`. Its game replay was made with `bdac28c68`. Bring in fixes to reported differences, rematches, the gameplay and picture harnesses, map changes, dialogs and battles, then random maps. Resolve by behavior. In particular, repeat only the fight, charge for preparation once and check Emissaries after the last result.
3. Queue builds and replays at low priority with a two-core limit in total. When running a focused check alongside a long replay, cap each at one core and give them separate checkouts, Wine prefixes and output directories. Work on independent source areas in separate Git worktrees. Never change the user's live settings or installation. Run games with sound off in isolated directories under a virtual display.
4. Distinguish the old reports, current results, inferred behavior and outstanding gaps. The old 61-file report is a baseline. No stale binary or mismatched script pack can certify the combined source.

### 1.2 Close the inventory

* Check [the 286-source index](ports.tsv) against the release. Use [the trigger ledgers](parity) and the original scripts to follow handlers through engine callers, state application, failure paths and dependencies. Include interactions, settings that ship disabled, and uncommon AI, neutral, multiplayer-disabled and hot seat paths.
* Generate the [event and module report](README.md#is-every-original-trigger-accounted-for) and follow each changed call from the game through the host and the subscribing scripts. Review [plugins](parity/plugins.tsv) and [hooks](parity/hooks.tsv) separately. A listed script alone says nothing about code in a plugin. Identify any missing player-facing behavior, its switch and its shipped default. Keep the visible quirks of the release and mark reproduced bugs. Distinguish a dormant rule, a service with no shipped user, and an implementation gap.
* Compare odds at both sides of each threshold, resource and experience changes, prices and limits, eligible heroes, action order where it changes an outcome, timing, persistent state, labels, choices, responses and pictures. Use the actual release in preference to a tooltip. Make discrepancies reproducible with a named case.
* Keep [accepted differences](parity/accepted.tsv) narrow. Explain the original, port, impact and exact case. Reassess visible differences, accidental state reuse, undefined behavior and broad exclusions. Never mark an unplayed case as equal. Keep the unmodified game's behavior with the corresponding feature off.

#### Review entries the recordings miss

1. Read `compared.tsv` from the gameplay, picture, bank, hot-seat and large-map runs. Join on the mod, original script path, source line and trigger. Check for duplicate keys and use the union of the named cases. Distinguish the file's opening instructions on line zero from a function or event.
2. Follow every remaining entry through the released script, the receiver or plugin that implements it, the engine call and the Luau handler. Check the order in which options, map settings, AI ownership, saved values and callbacks change the result. Name the test and assertion when a port test covers the same behavior. Keep declarations, unreachable code and accepted differences separate.
3. For each suspected difference, run the smallest real case that could distinguish the two outcomes. Include controls on either side of the boundary. For example, cast the same adventure summon with no Fire Magic and with Basic Fire Magic, check mana and the new stack, and compare the spellbook. For a retry, compare the state at the beginning of both attempts as well as the final result.
4. Keep a reproducible release bug in the reference, with an `Original bug:` comment at the responsible code and a test. Give unsafe or indeterminate inputs a bounded outcome and record the precise exception. Repeat the affected cases and the combined runs. Keep unresolved defects and interpretation questions visible until the evidence settles them.
5. Check every assigned key exactly once, including entries later reached by new cases. Report original execution and evidence from the port separately. A passing test that calls one handler directly cannot prove that the original reached it in play. The private validation package keeps the per-entry notes and their sources beside the recordings.

### 1.3 Finish game integration

| Area | Work to execute | Evidence for completion |
| --- | --- | --- |
| Rules | Reconcile script and host changes, unit abilities, AI, commanders, classes, mixed settings, battle preparation, retries and end-of-battle effects. Preserve the order of interacting rules. | Original event recordings, boundary cases, native tests and error-path checks. |
| Configuration | Map all 314 control rows for 299 WoG options to modules and settings in both directions. Keep unnumbered rules. Apply edits when a map starts, show read-only settings during play, store the active rules with the game, load old saves safely and select current settings for a new campaign scenario. | Change, save, change again, load, then start a new scenario. Test legacy and truncated records, conflicting settings and hot seat. |
| Menus and language | Finish menu list, notifications, wallpapers, credits, help articles and F1, System Options, ten skills, language selection, text lookup, restart and JSON export. Do not open links or access the network during automated tests. | Compare states and pictures using the same preset. Exercise localized long text, filters, disabled options and valid fallbacks. |
| Battle | Verify quick combat and spell choices, speeds, replay, Q/A/L, health bars, creature information, stack experience and the spell and turn panels under the release's display conditions. | Replay the same fight, inspect counts before and after the retry, compare visible controls at 800×600 and check the wide layout separately. |
| Map files | Load protected and WoG editor maps, handle larger sizes and counts, versioned saves, independent monolith pools, objects, Emissaries, custom shrines, universities and markets. Warn before opening maps with unsupported custom scripts. | Round-trip both legacy and extended saves and exercise boundaries on one and two levels. Verify effects of visits, weekly resets, carried bonuses and losses. |
| Heroes Chronicles | Start each embedded map with its actual briefing and bonus. Check the recipient, carried heroes and progress after a victory save. | Run all eight `chronicle_hc1` through `chronicle_hc8` groups with the supplied campaigns installed. Require 115 starts, including both routes through each choice and HC8’s last map without a bonus. Check both sides of each applicable victory and loss condition on copies of the live scenario state. Check the conquest enemy count separately. Restore the original state before recording a day-one victory for carryover. Model the companion recruitment in Clash of the Dragons. Track early victories or discarded objectives as specific findings. |
| Generator | Apply ERA terrain, templates, obstacles, allowed kinds, limits, treasures, town and hero choices and Generation Settings. Avoid a second conversion. | Run two seeds for each of the 42 combinations of size, levels and water. Check the sequence of random choices, compare decompressed maps, and explain each permitted metadata difference. Count an interrupted original separately. |
| Launcher | Use released defaults. Recognize in-game edits without overwriting them, retain independently enabled modules, expose supported display options, explain combinations and keep vanilla profiles isolated. | Build the launcher, run its tests against the same pack and game and exercise launch, restart and profile hand-off in test storage. |
| Verification | Make automated event replay, pixel checks and opt-in reproduction of player sessions usable. Keep recordings private to the test profile. | Replay in both games and report the first divergent input, state or frame. Show skipped or unsupported cases separately. |

Existing ERM, Delphi and Windows plugins serve as behavioral evidence. The target is the behavior of the supplied release. General execution of arbitrary third-party binaries, custom ERM programs or a private HD mod requires separate compatibility work.

Two failure paths already have safety checks in the reference. A failed
quick save cannot replace a good slot or announce success. A river search
that exhausts its predecessor chain stops before writing outside the map.
Keep the failure reports and use the checks in `checkFailedSave` and
`random_maps.py --seeds 2 --verify-river-fault`. The latter requires a
matching original interruption and checks only the available prefix on
that seed. Count these protections separately from new Luau corrections.

Use the [large map procedure](tests/oracle/README.md#random-maps) to
follow one completed 252×252 two-level map into both games. Run the core
and released profiles. Compare opening saves, the first day of all seven
computer players and the same turns after loading. Check artifacts named in
quests, the hero level cap, positions, changes of ownership, options, fights
and saved movements. An equal number of random draws alone cannot establish
that the players saw the same result.

### 1.4 Build and verify

1. Follow [the build guide](README.md#build-from-the-repository-root). Generate the SDK and schema, strictly check the Luau pack and load each module, presets and the combined profile. Build native and Win32 runtimes from the same schema with pinned Luau 0.751. Build the VC6 game, integration executable and comparison game. Check the C++17 game and types too. Preserve the disabled path. Rebuild consumers of changed interfaces.
2. Use [the native and script checks](README.md#verification-without-the-game-ui). Run the recorded rule checks alone and with WoG, interaction cases, seeded properties, special groups for new behavior, save checks and the launcher. Keep logs, seeds, revisions and counts. Use targeted repetitions to diagnose changes, then a combined verification.
3. Follow [the comparison guide](tests/oracle/README.md). Stage the user's original read-only, isolate profiles, disable sound and networking. Reuse an original recording only if its inputs match. Run gameplay files, pictures and map cases. For every failure distinguish a port defect, invalid case, harness limitation, or documented intentional difference. Fix the source of a difference and replay its case. Do not widen picture tolerances or masks to obtain a pass.
4. For the freeze, record the exact Git revision, source and binary identities, run counts, accepted differences and any unverified capability. Check a fresh installation with the supplied data and a disposable profile. A failed build, unclassified replay, omitted feature or unexplained visible difference keeps the reference open. Keep a reproducible snapshot available for the next milestone.

#### Reference checks in execution order

Use the repository root as the working directory. Keep each revision's
reports in a fresh directory. In these examples `$report` is the output path,
`$ERA_2306` is the supplied release and `$ERA_ORACLE_TRACE_DIR` is a fresh
directory for the listeners called by this revision.

1. With the DLL and pack built together, configure with the three pinned executable paths and warnings as errors. Build `Heroes3 MapEditor CampaignEditor EraIntegration EraOracle EraGenerator EraHotseat` under VC6. Use another build directory with `HOMM3_CXX17=ON` for the three programs and `EngineTypeChecks EditorTypeChecks`. Check the pictures came from the corresponding installed executables. The shared map generator and resource library reach both editors.
2. Run the following inventory and compatibility checks. Startup tries matched files, mismatched and missing files, an empty profile and a missing profile.

```sh
python3 -m unittest discover -s era/tests/oracle
python3 era/parity.py "$ERA_2306" --routes build/era/routes.tsv
python3 era/tests/oracle/stage.py "$ERA_2306" --check-plugins
python3 era/bugs.py --json > build/era/markers.json
python3 era/measure.py --json build/era/reference.json
python3 era/tests/deadtest.py
python3 era/tests/startup.py
```

3. Run all native groups with the eight campaigns and listener traces enabled. Save the game log and each group's checks. Run the four sets of scenario files, then the rule and interaction checks with the same pack and trace directory. Check which handlers ran in the game and which were reached only by a generated input. A notification that only caches a setting may have no output.
4. Generate the 84 standard maps followed by the WoG, dwelling and bank extensions. Use the actual 252-square two-level map from that run to exercise the first day and reload with both sets of options. Check the river fault separately.

```sh
python3 era/tests/oracle/baseline.py "$report" --run --jobs 2 --summary "$report/summary.json"
python3 era/tests/properties.py build/runtime/libEraLuau.so build/src/Game/era.pack "$ERA_2306" \
  --cases 1024 --seed 2306 --jobs 2 --coverage build/coverage/handlers.tsv \
  --engine-log build/integration/debug.log --oracle-dir "$ERA_ORACLE_TRACE_DIR"
python3 era/tests/oracle/random_maps.py --seeds 2 --verify-river-fault --summary "$report/generated/map.json"
python3 era/tests/oracle/random_maps.py --wog-objects 36-1-dry-1 --summary "$report/generated/extensions.json"
python3 era/tests/oracle/random_maps.py --dwellings 36-1-dry-1 --summary "$report/generated/dwellings.json"
python3 era/tests/oracle/random_maps.py --banks 36-1-dry-1 --summary "$report/generated/custom-banks.json"
python3 era/tests/oracle/oracle.py --outcomes --jobs 1 --report "$report/large" era/tests/oracle/large/*.txt
python3 era/tests/oracle/wide_battle.py
```

5. Capture and replay a walk and a battle with `record.py`. Test the launcher including its normally ignored live game checks. Build the distributable archive and verify its checksums before using that copy for the [graphical checks](README.md#play-through-the-linux-launcher). Exercise credits twice, menus, the release preset, all four ordinary presets, loading three saves from each, advancing through weekly growth and the two extra creatures. Record the compile and test logs, build and resource identities, original inputs, frame and listener evidence, and the precise limits of each claim.

## 2. Simplify the rules in Luau

### 2.0 Fix defects in the release

The reference reproduces known ERA and WoG mistakes where they affect the player. Preserve the reference as the comparison build. Fix confirmed defects on the Luau branch, including those outside the first scripts being migrated.

1. Before branching, run `python3 era/bugs.py --json` on the frozen commit. Preserve that inventory with the commit ID. A marker points to a source line or an item in a parity table. Two markers can describe the same defect. Group those under one change and keep the original locations. Review uncertain intent against the original script, receiver, prose and observed choices. Separate an unused service from a rule that was meant to run and could never fire.
2. Write down a minimal case and observable result for each fix. Show the triggering condition in the frozen implementation. Check the corrected boundary and the adjacent case where behavior should stay the same. Reproduce the problem with a real game case where it depends on dialog order, ownership, persistent state or another mod. Retain the original case so it can still be played against the release.
3. Sort by consequences. Address save loss, unauthorized transfers between players, persistent combat effects, broken control flow and crashes first. Then address selection and arithmetic, stale per-hero and per-town values, AI and human discrepancies, turn order, omissions, displayed chances, wording and decoration. For example, option 763 must roll independently per town, count only the available heroes, and change ownership only after finding a free slot. Instructor should show a valid choice without an ERM error.
4. Keep the fix with the rule that owns the decision. Use one script calculation for effects and explanations. The engine validates requests, cancels cleanly on failure, and handles memory, save formats and rendering. Check compatibility when a saved state crosses the change and preserve Complete with mods disabled.
5. Link the original markers, the intended outcome, the change and its regression check. Record explicit reasons for a marker that is duplicate, already corrected by the release, deliberately dormant or still inconclusive. Keep unresolved defects visible. An entire family of differences cannot be waived by changing a picture mask, ignoring every roll or silently updating expected results.
6. Re-run the affected cases and compare outcomes with the frozen branch. Classify each changed value as a documented fix or an unexpected difference. Exercise the same fix through the launcher, disabled profiles and saved games where relevant. Report fixes separately from compatibility and framework adoption.

### Following an ERA defect into the Luau edition

Each marker records one observation in the frozen sources. A fix can have
several markers, for example the implementation, an on-screen description
and a row in the script inventory. Count the resulting issues separately.

On the reference commit generate a JSON dictionary mapping a name such as
`factions-7` to an exact `id` from `era/bugs.py --json`. Keep the topic and
number stable for review. Run `python3 era/fixes.py --freeze assignment.json
--folder ../h3-era-luau/era/fixes`. The output is created once. Its commit
and digest identify the original observations after the code is reorganized.

In the Luau checkout, write one UTF-8 table per topic under `era/fixes`.
The tab-separated columns, in order, are

* `issue` — a lowercase local name such as `independent-town-rolls`.
* `markers` — space-separated local numbers. Use `-` only for an additional
  fix discovered after the freeze.
* `status` — `fixed` for a correction in the Luau edition, `guarded` for
  safety checks already in the reference, `dormant` for unused code,
  `intentional` for behavior confirmed to be intended, `duplicate` for
  evidence of an issue owned in a different topic, or `open` for work
  remaining or missing evidence.
* `before` and `after` — the observable old and new results. For a duplicate
  put the owning `topic/issue` in `after`.
* `reason` — the evidence for the decision, including why a dormant or
  intentional behavior needs no change. A dormant condition blocking an
  intended feature still needs a fix.
* `check` — a regression check in the form `path#case` for each fix or guard.
  Use a repository-relative test file and the exact spelling of the case,
  assertion label or function in that file.
  For other decisions give the check or evidence that supports the status.

Use `python3 era/fixes.py --topic factions --list` while working. Run
`python3 era/fixes.py --against ../h3-era-reference` on the integrated
branch. Unknown, multiply assigned or omitted observations, broken issue
links and open issues fail this check. Run the linked tests and playback
separately. The table checks ownership and evidence references only.

### 2.1 Agree on observable contracts

Measure the reference at the freeze. Count distinct game-to-rule entry points and call sites per subsystem, rule-specific C++ files and lines, script modules and events, and state persisted outside the save format. Locate the highest concentration of rule ordering in engine code. Use these measurements to find work, never to justify a semantic regression.

After building Heroes3 with VC6 and Ninja, run `python3 era/measure.py --json build/era/reference.json` in the reference checkout. In the new checkout build the same targets, then pass the first file to `--baseline` and use `--json build/era/luau.json`. The counters include direct x86 calls and tail jumps from linked game objects to named ERA functions. They exclude inlining, indirect dispatch, compiler unwind routines, template targets and ERA's internal calls. Overloads share the same readable caller label. The JSON also retains decorated target names. Source counts are physical lines in linked ERA translation units and pack files, excluding the generated SDK. Event declarations, observed dispatch and saved field identifiers are different measures. Use the runtime coverage report for observed dispatch.

Keep engine-owned identity, authority, resource management, drawing, persistence and state mutation in the host. Choose a small set of recurring gameplay events for lifecycle, turns, adventure interactions, battle phases, actions and results. Carry typed, bounded data for the acting player, objects, conditions and outcomes. Never expose raw pointers or executable offsets. Use the existing Luau type checker at packaging time and check requests at the runtime boundary too.

The JSON `sites` list retains the source path, decorated caller, decorated
target and count together. A comparison with a prior list adds `changes`
with both counts, including a zero for an added or retired call. Review
both sides of a rename or move. A smaller total alone cannot show that a
decision has moved out of the game.

### 2.2 Migrate one end-to-end feature at a time

1. Make module registration, setting defaults, order, state ownership and event subscriptions explicit. Retain the identity of profiles and saved rules. Define how a failed rule reports its name and event and what happens to other subscribers.
2. Move rule selection, calculations, priority, conditional ordering, text and effect requests into ordinary typed Luau. Reuse shared functions for real repeated behavior. Start with a simple turn or adventure event and a multi-rule battle path. Prove a new rule can register, be switched off and be tested without adding a rule-specific host entry point.
3. For each family, replace repeated dispatch sequences with a single event and typed results. Keep validation and actual game changes in the engine. Cover AI, cancellation, retries, nested events, ordering and load boundaries. Remove redundant hooks, dead wrappers, special cases and stale generated declarations once all callers have moved.
4. Keep a small example mod and author instructions covering the event, inputs, defaults, state, deterministic randomness, result validation, failure reporting and tests. Generate interface documentation and keep it consistent with the type declarations.
5. Record each deliberate difference from the frozen branch with an example, old result, new result, rationale and check. Allowed simplification of accidental equalities does not authorize silently missing rules, altered odds, data loss or changes to unmodded play.

### 2.3 Work through the engine in this order

1. **Module loading and ordering.** Follow the profile through `era/vm/runtime.cpp`, the launcher and the active profile in a version 43 save. Existing module names, option bits, exclusions, zero settings and saved order are inputs. Allow a module to specify an order for one event independently of its other listeners. Keep a deterministic tie break and show the effective order through the runtime. Reject invalid declarations at load time with the module name. Check reordered profiles, a disabled dependency, repeated subscriptions and a malformed mod.
2. **Communication with the game.** Extend the generated Luau types, C++ records, VM field metadata and compatibility check together. Keep script access scoped to the current event. For operations shared by several rules expose typed queries and requests, such as selecting a hero in the acting player's army or changing a resource by an amount. Enforce ownership, ranges, valid slots, available stock and costs on the engine side. A bad request must leave the game in a valid state and identify the responsible mod. Exercise a nested dialog or fight before reusing a snapshot.
3. **Day and turn changes.** Trace `firstDay` and `newDay` in `era_world.cpp` and `startTurn` and `endTurn` in `era_rules.cpp`. Separate once per map, once per date and once per player. Have scripts choose the relevant days, players, heroes and order. Start with a recurring resource or army rule, then move the other consumers of that same request. Check the first day, Monday and a month boundary, an intervening AI or hot seat turn, a hero lost during the night and the next campaign map. Use the calendar, treasury, computer and saved-turn cases.
4. **Visits and decisions.** Trace the visit from `events.cpp` into the object rule, the dialog, payment and persistent state. Put eligibility, price, prompt, repeat-visit policy and reward in Luau. Share a host operation where two objects take the same action. Exercise rejection, cancellation, insufficient funds, a full backpack or army, AI decisions and returning to the site after loading. Start with shrines and markets. Keep drawing, resource ownership, collision tests and map mutations in the game.
5. **Combat.** In `advManager::DoCombat` identify what runs once before a battle, once per attempt, at each action and once after the final result. Keep native lifetimes, restoration and the fight loop in the engine. Let the rules select the order of offers, effects and rewards. Check supplies, bribes and cards before a rematch, summons and commander abilities inside it, and training, bounty, machines and Emissaries afterwards. Exercise manual, quick, computer-only and hot seat combat, a retreat, a surrender and a rejected replay. Compare the saved army, gold, inventory, experience and commander's state after each.
6. **Map and table rules.** Move reusable defaults, eligibility and calculations from the generator and creature setup to typed data and functions. Keep the map file format, geometry, archive lookup, bounds and application of the resulting tables native. Verify base and custom dwellings, banks, a changed distribution, both levels of a large map, control dependencies and release seeds. Compare rendered choices as well as saved generated maps.
7. **Finish each migration.** Trace every previous caller and remove unused rule-specific code, state and declarations. Keep a working check for a script written outside the shipped set. Demonstrate its installation, selection, failure and removal. Rebuild the strict SDK, both engines and the actual launcher pack. Report which engine entry points remain and why. Keep a focused check for each bug deliberately fixed on the Luau branch, including the blank Instructor prompt if changed.

### 2.4 Compare outcomes

Give the reference and Luau branches matching inputs. Use constant low, middle and high choices, short deterministic sequences for retry loops, and threshold checks for probabilities. Compare final armies, gold, skills and experience, available actions, dialogs and persistent state. Diagnose the first event that differs. Keep draw order as a diagnostic where equality is no longer required. Verify cross-save behavior and a disabled profile. Repeat the combined build and test matrix, report changes to engine entry points and scripts and retain both branches.

### 2.5 Order, state and shared operations

Use the following implementation sequence on the second branch. Keep a
runnable build after each part.

| Change | Mechanism | Required check |
|---|---|---|
| Event order | Give an exported listener an optional explicit priority. Resolve ties by the existing numbered-module and profile order. Preserve the setting passed as the third argument. Expose both the listener name and its chosen order to tests. | Two modules exchange order on one event and keep their old order on the next. Exercise zero, a missing dependency, duplicate keys and a malformed priority. |
| Event delivery | Accumulated numeric and display results still flow from one subscriber to the next. For actions needing a fresh view, finish one script invocation before applying its validated requests and taking the next snapshot. No VM frame holds a pointer into game memory. | Reject a malformed batch without partially changing the game. Identify the module and event, continue with later listeners, and confirm that nested delivery sees the correct player. |
| Player and hero changes | Use resource and stack operations shared by rewards, charges, upkeep and growth. Compute a signed delta in the script. Check the recipient, current owner, affordability, slot identity, integer bounds and complete cost before applying anything. | Try one unaffordable item in a payment involving two resources. Reject a change to a slot whose occupant moved. Save and reload a successful request, then disable its rule for a new map. |
| Persisted rule state | Preserve the numbers and meaning of the fields that belong to previous saves. Give new persistent data an explicit scope and stable key. The host owns the storage, expiry and serialization. | Read a version 43 reference save under a different launcher selection. Check two players' values, an empty slot, a transfer, a campaign transition and a new map. |
| Rule libraries | Keep the event declaration near the public module. Move arithmetic, decisions, descriptions and schedules into strict Luau libraries with callers in the actual game. Generate the same typed contract for packaging and the VM. | Type check the pack, then run a small independent mod using only the public surface. Verify it works with old scripts present in both orders. |

#### Where to remove the existing dispatch sequences

* In `era_world.cpp`, separate day one, subsequent Mondays and every day.
  Use the day, elapsed weeks and a description of the affected object as
  inputs. Keep shape placement, occupied tiles and bounds native. Use
  recurring market stock and Leadership growth to check reusable operations.
* In `era_rules.cpp`, preserve the distinction between the first player
  of the day and the first human player. Process the economy before allies
  pass on their income. Reacquire the hero after a night encounter. Treat
  ending a turn, clicking a button and confirming that click separately.
* In `events.cpp`, follow the object type, hero, location and human or AI
  visitor through the visit and the dialog response. A script can decline an
  object, handle it or allow the normal visit. Do not retain a cell or hero
  across combat or a replacement. Prove cancellation leaves the price,
  inventory and visit record alone.
* In `advManager::DoCombat`, give a battle and an attempt different
  lifetimes. Account separately for setup, first deployment, the result
  screen, retry and final rewards. Reuse the same result for payouts,
  achievements and explanatory text. A rejected replay cannot claim the
  same bounty twice.
* In `combatManager::LoadArmies`, distinguish the position chosen by a
  rule from the engine's check that the hex is free and the unit fits.
  Keep alive, fallen, summoned and absent stacks distinct. Run the
  ordering check for neutral guards with and without permanent ranks.

Compare the emitted calls and the actual source before and after each
migration. Moving a block to a different C++ file, inlining a predicate or
turning a set of bespoke callbacks into one switch still leaves the same
decisions in C++. Record the decisions a mod can now change from Luau,
the retired host entry points and the native services that remain.
