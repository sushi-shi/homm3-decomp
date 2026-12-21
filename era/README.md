# Luau mods for Complete

Use a separate installation and a separate save directory. The local
profile controls new scenarios and reloads. Changing it during a campaign
can change the rules. Multiplayer, including hot seat, skips all modules.
Manual starts look for `era.cfg` beside the executable. Launcher starts
use the selected profile directory. Without a config in the active location
the game skips the DLL entirely.

The [source inventory](ports.tsv) covers all 286 upstream ERM files in
[ERA Project English 2.306](https://github.com/ERA-Projects/era-project-eng/tree/a7e29ec3258c34e0750dd2654514a0845c085f91).
The launcher exposes 252 independently selectable Luau modules. The counts
differ because the [shared libraries](libraries.md) cover common operations,
some sources supply several rules, and one campaign handler covers 58
portrait scripts. The inventory includes the upstream Git blob for each
source, the primary implementation and notes on its scope. The `ported`
status records that mapping. A module can still have behavior differences,
missing engine support or untested interactions with other modules.

This is a behavioral port to a single-player game API. The game owns live
state and dialogs. Luau owns the rules. Original ERM receivers, executable
patches and third-party binary plugins are outside this interface. Some
dialogs use Complete's controls, some visual and sound effects use a text
message, and AI choices and random draws can differ. The game generates
a 16-bit script roll from two random bytes because the Windows C library
supplies at most 15 bits per draw. These rolls advance the game generator
twice and can change later outcomes compared with earlier builds.

The checks below cover selected mechanics, save/load behavior and
integration. Full campaign and graphical gameplay parity remain unverified.

## Install the ERA resources with Nix

From the repository root, run the following once for your launcher account.

```sh
nix run .#install-era-resources
```

By default this writes `resources` under `H3ERA_HOME`, or under
`$XDG_DATA_HOME/h3era` (normally `~/.local/share/h3era`). An absolute
`H3ERA_RESOURCES` overrides the entire resource path. You can also give
the destination explicitly with `nix run .#install-era-resources -- /absolute/directory`.
Repeated installs compare the managed files against their manifest.
Choose a separate directory if you have edited or added files there.

To use the immutable Nix result directly, start the Rust launcher with

```sh
export H3ERA_RESOURCES="$(nix build .#era-resource-payload --no-link --print-out-paths)"
```

The [derivations](resources.nix) pin a sparse checkout of the mod resources
and the [1.0.5 launcher release](https://github.com/HeroesLauncher/heroeslauncher/releases/tag/1.0.5)
used for the reference interface. Nix reads the launcher's archives without
executing the installer. To build just the UI, use
`nix build .#era-launcher-theme` and set `H3ERA_THEME_DIR` to the absolute
path of the result. The resources include the upstream notices and the
font license. The result contains neither the legacy runtime nor its ERM
scripts or plugins.

Keep your Complete installation selected in the launcher. The game searches
its own `Data`, then its own `Mods`, then the new resource directory for the
WoG and ERA Scripts PACs. The other mods' data, audio, images and language
files remain organized by mod for the rules that use them. Having those
files installed does not activate the mods or their old interfaces.
Vanilla launches omit the resource environment variable. The launcher
converts selected paths to Windows drive paths for Wine.
On Windows you can copy the entire payload to `%LOCALAPPDATA%\H3ERA\resources`.

## Creature rules in WoG

The engine reads the expansion's creature and animation tables for IDs
150 through 196. It uses the expansion portraits and map attacks even
when Complete has a shorter sheet of the same name. Ammunition in the
creature table enables the initial ranged attack. Modules can change
those capabilities, including individual commanders' equipment.

Base abilities work independently of the optional balance modules.
For example, Dracoliches use the Lich death cloud, Supreme Archangels
use Archangel resurrection with two casts, and Hell Barons teleport.
Where the mod describes an ability without specifying its probability
or damage formula, this port reuses the corresponding Complete rule.
That includes blindness, petrification, aging, lightning, death stare
and life drain. These are implementation choices. Their exact rates
and the full set of special abilities remain unverified against WoG.

## Build from the repository root

Use [the game build](../README.md#build) for `H3ERA.EXE`. The game still
uses Visual C++ 6. Build the runtime separately with a C++17 compiler and
[Luau 0.751](https://github.com/luau-lang/luau/releases/tag/0.751)
at `658989e5a686c2983fc47bbf28c20a4733aef232`. Set `LUAU` to its checkout.
On Linux these commands use MinGW for 32-bit Windows.

```sh
cmake -S "$LUAU" -B build/checker -G Ninja -DLUAU_BUILD_TESTS=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build/checker --target Luau.Analyze.CLI
cmake -S era -B build/win32 -G Ninja -DLUAU_SOURCE="$LUAU" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_SYSTEM_PROCESSOR=x86 \
  -DCMAKE_C_COMPILER=i686-w64-mingw32-gcc -DCMAKE_CXX_COMPILER=i686-w64-mingw32-g++ \
  -DCMAKE_RC_COMPILER=i686-w64-mingw32-windres
cmake --build build/win32 --target EraLuau
python3 era/pack.py --analyzer build/checker/luau-analyze \
  --output build/src/Game/era.pack --profile build/src/Game/era.example
cp build/win32/EraLuau.dll build/src/Game/
```

On Nix, select matching MinGW thread headers and libraries if the compiler
wrapper does not include them. On Windows choose a 32-bit generator and use
the host's `luau-analyze.exe`. Scripts are packaged as the exact checked source
bytes. Repackage every time a script changes.

Copy `H3ERA.EXE`, `EraLuau.dll` and `era.pack` beside the game data.
Copy `era.example` to `era.cfg` in that folder, then uncomment desired modules.
Each line names an enabled module and optionally overrides its integer
setting. Example profile with ten skills per hero and five heroes per player:

```text
wog_first_money
es_hero_limit 5
es_secondary_skills 10
es_advanced_stones
quick_savings
```

For WoG units, supply the pinned mod's `hmm35wog.pac` in `Data` or
`Mods/WoG/Data`. It is opened read-only when a profile exists. The game
keeps the original base tables and campaign bitsets, and reads the added
creature rows and animation timings from the expansion. It uses the mod
sprites and matching game sounds. The base engine lacks some special
abilities from the WoG executable. Treat creature tiers, attribute flags
and the fallback projectile as approximations. Use the same archive with
saved games that contain expansion units. No artwork is redistributed.

Order is significant. A duplicate or missing module stops profile loading.
See `era.log` in the working directory for diagnostics. Quick Savings
uses unmodified S and F5 on the adventure map. The English slots are the
weekday, `Quick` and the weekday followed by `_End`. These repeat weekly.
For the Chronicles campaign portraits, supply the matching `Tarnum*.pcx`
resources in Data. The game keeps its existing portraits when unavailable.

## Launcher profiles

The [launcher](../launcher) starts the game in the installed asset directory.
It sets `H3ERA_PROFILE` for that process to an existing absolute Windows
directory such as `C:\Games\Profiles\Campaign`. Wine expects a Windows
drive path too. The game accepts up to 187 bytes in the system code page,
leaving room for a full save name and extension.

- A digital Complete installation supplies eight archives in `Data`.
  The game loads `H3bitmap.lod`, `H3sprite.lod`, `H3ab_bmp.lod` and
  `H3ab_spr.lod` for resources, then reads the video and sound indexes
  in `Video.vid`, `H3ab_ahd.vid`, `Heroes3.snd` and `H3ab_ahd.snd`.
  Launcher profiles use this local media directly. Manual starts still
  look for the original disc.
- A profile holds `era.cfg`, `era.log`, `HiScore.dat`, `Games\` and
  `random_maps\`. The latter two directories are created on demand. A
  vanilla profile omits `era.cfg`, so an adjacent manual config stays
  inactive. The game checks enabled scripts at startup and stops with
  a diagnostic if the runtime, pack or profile cannot load.
- The game holds `playing.lock` in the active profile to prevent another
  session from replacing its settings. Windows and Wine remove this file
  on exit. If a stale lock remains after a power failure, first verify
  the game has stopped before removing it.
- Keep `EraLuau.dll` and `era.pack` alongside `H3ERA.EXE`. Scenarios,
  data archives and mod assets are read from the game installation.
  Launcher sessions share sound, display and other game settings under
  `HKEY_CURRENT_USER\Software\H3ERA`. The original game settings stay
  intact. Network transfers still use the game's `Data` folder.

## Playing with the new rules

- `wog_commanders` requires the WoG creature archive. Set 0 to hire a
  commander for 1,000 gold, 1 to start with one or 6 to also allow six
  skills. Visit an owned town or Shift-click its tavern to hire or revive.
  Shift-click the hero portrait to inspect, equip or dismiss. Use F on
  a commander's turn to cast. Commanders take a separate battlefield
  hex. They keep levels and equipment in the campaign save. Add
  `wog_commander_class` for a class picker, `wog_commander_sanctuary`
  for resurrection and `wog_commander_witch_huts` for lessons.
  `wog_enhanced_commanders` adds faction abilities, improved spells
  and power stones. Generated stones use the standard chest graphic.
- `wog_map_rules` uses bits 0 through 20 for the 21 rules in
  [menu order](scripts/wog_map_rules.luau). Add 2097152 for a picker at
  the start of the map, 4194304 to draw two rules from the selection
  (all if empty) or 8388608 to announce them. A random draw takes
  precedence over the picker. The chosen rules are saved with the map.
  Open the hero's quest log to see them. `wog_skill_text` shows skill
  and artifact descriptions for the active options. Select 1 for compact
  descriptions and 0 for regular text.
- `wog_henchmen` adds a companion taken from the hero's army. Click
  the player crest to select, replace or dismiss. Visit your own town
  to revive a fallen companion. Ctrl-right-click the stack in battle
  to inspect its training. `enhanced_henchmen` selects the enhanced
  experience curve and returns living companions on replacement. Use
  `es_battle_experience` for stack rank effects and right-click the crest
  to manage banners. With `difficulty_henchmen`, Shift-click the crest
  to edit the nine difficulty options. Save applies them to this scenario.
  Escape discards the edits.
- `wog_enhanced_artifacts` grants diplomacy bonuses, health and spell
  effects, weekly upgrades and the Forest Lord set reward.
  `wog_artifact_boost` enables weekly gifts and trades. Right-click a
  qualifying equipped item to toggle its weekly effect, or click the
  town hall to trade a Statesman's Medal. The normal troop capacity
  still applies. `wog_commander_gear` lets heroes equip commander items
  with random primary and secondary bonuses. Reaching Expert this way
  is permanent. Items keep their assigned bonuses across reloads.
- `wog_custom_alliances` offers custom teams before the first turn.
  `wog_transfer_owner` uses Shift and left-click to transfer a town, mine,
  lighthouse, garrison, dwelling or captured mill, wheel or garden. A
  neutral recipient dismisses heroes. Set its value to 0 to skip dwellings.
  `wog_random_hero` lends a wandering stack a temporary leader in a human
  battle if there is an unused colour. Its setting is the percentage
  chance, normally 25. Set 100 for every eligible encounter.
- `wogify` can place enabled WoG landmarks during map setup. Its optional
  integer setting scales the original replacement rates in percent. It
  leaves one source object in each group and requires the destination
  sprite, mask and a clear footprint. Existing WoG Pyramid subtypes are
  recognized even with placement off. `wog_mirror` uses the town-selection
  window, `wog_magic_mushrooms` lends Expert school mastery until Monday,
  `wog_arcane_tower` trades primary points and `wog_alms_house` helps a
  needy hero once. The stock Pyramid remains available. Power Stones for
  enhanced commanders use fixed chances of 10% for eligible resource piles
  and 20% for spell scrolls when object replacement is enabled.
- `wog_adventure_cave` offers one to four passages. The same hero may
  return to study on another day. Hermit lessons persist, while pools and
  altar powers last through the current week. The hero can sell cave
  goods at their original destinations, including books at shrines and
  mandrake roots at Witch Huts. The game places the ten battlefield
  layouts from [cave_layouts](scripts/cave_layouts.luau), skipping blocked
  or occupied hexes. Without the WoG creature archive a Wraith guards
  the ghost chamber.

- `wog_emerald_tower` improves up to twelve species per game. Its monthly
  reset and sacrifice of growth plus half growth follow the release's
  code. The wizard keeps one gem if the hero declines after admission.
  `wog_artificer` can upgrade, exchange or combine equipped items twice a
  day. The second job costs double. With Mithril enabled, the Artificer
  can also buy an item from the backpack.

- `wog_living_skull` takes artifact and spell names or numbers, including
  "scroll" for spell selection and "box" for Pandora's Box. A weekly free
  search, directions, a map reveal and delivery are separate decisions.
  The payment for a delivery stays on the map in a crystal pile labeled
  Mithril. `wog_fishing_well` adds fishing after a magic well's own effect.
  It remembers visited outcomes and resets them each month. Tunnels are
  available on generated maps.

- `wog_summoning_stones` moves one garrison stack or buys a full
  dwelling stock once per day. `wog_palace_of_dreams` deducts 300
  movement on entry and 100 gold per play. `wog_death_chamber`
  places the Undead King's obstacles and troops on the combat grid.
  Defeating him pays gold and, with the respective options, mithril
  and Ghosts.

- `wog_metamorphs` turns Earth Messengers into Metamorphs when the WoG
  creature archive is present. They keep their slot when changing shape
  and copy defeated enemies. `wog_living_scrolls` casts from the five
  miscellaneous slots during a neutral battle. Eligible scroll descriptions
  list their effect. The automatic cast costs no mana.
- `wog_creature_relationships` checks rivalries and training partners in
  each human army in the morning. `wog_cards_of_prophecy` draws a temporary
  stat adjustment per battle. `wog_hourglass` lets an attacking player
  summon Asmodeus when a corresponding campaign hero is unavailable for
  recruitment. His portrait falls back to Xeron.
- `wog_rebalanced_factions` defaults to 7. Add 1 for creature changes,
  2 for hero specialties, blessings and starting skills and 4 for starting
  armies and tavern recruits. Right-click a hero portrait to see the changes
  for that hero. Use Ctrl-right-click when achievements are enabled.
- `wog_neutral_town` uses the WoG creature archive to turn Conflux into
  a neutral faction. Existing Conflux heroes change specialties and their
  recruits change. External dwellings keep the entrance, former ownership
  and walkable squares. An unavailable dwelling image keeps its original
  appearance. Without expansion creatures, Conflux stays unchanged.
- `wog_mithril` displays the balance on a right-click on Kingdom Overview.
  Add 1 for purchases, 2 for piles and campfires and 4 for mills and gardens.
  Right-click a building entrance or Ctrl-click through your own hero. Owned
  towns can buy magical siege terrain. Allied mines and dwellings can be
  upgraded. Stand beside a university, mill, wheel or monolith to enhance it.
  A shrine or Witch Hut must have been visited to reroll its offer.
  Upgraded mine income lasts seven days. The weekly delivery option also
  doubles production from improved mills and wheels.
- `wog_chest` and `wog_chest_ii` add two sets of treasure rewards.
  With `wogify` they can replace ordinary chests. Generated replacements
  keep the map's chest graphic and remember their contents in the save.
  The first type can curse an army until its next battle. The second
  offers mine deeds, skill advances, scrolls and spell points.
- `wog_dragonmaster` changes the Dragon Utopia's forces and gold and
  suppresses guardian morale. Tiers two and three require WoG creatures
  and retain their original guards and rewards without them.

- `wog_warfare` puts Ballistics, Artillery and First Aid in one slot.
  Click the skill name to choose which icon appears. A right-click shows
  all three. `secondary_skills_scrolling` counts them once across pages.
- `wog_field_hospital` adds temporary tents, casts Cure during tent heals
  and lends spells to First Aid specialists during combat. `wog_witch_huts`
  allows learning, upgrading and forgetting a skill. `wog_estates_i` and
  `wog_estates_ii` stack. Click the Expert Estates label to select a daily
  resource when eligible. `wog_rampart_dragons` requires the expanded
  creature table. Without Enhanced Monsters, an upgraded Dragon Cliffs
  or a Hill Fort can exchange Diamond Dragons for Faerie Dragons. With
  Enhanced Monsters the reverse exchange is disabled and the two types
  have separate prices. A Hill Fort can still turn Green Dragons into
  Gold Dragons in either mode. `wog_conflux_growth` lowers weekly tier
  seven growth with a Castle.
- With `wog_dwelling_hint`, right-click allied dwellings to see stocks.
  `wog_no_free_joining` keeps free offers for compliant creatures and the
  player who placed a stack. `wog_no_cartographers` replaces map sellers
  with Covers of Darkness on new maps.

- On the adventure map `quick_savings` binds unmodified S to the weekday
  slot and F5 to Quick. Keyboard focus in chat keeps both keys for typing.
- In a single-player scenario with `easy_cheats`, open chat and enter
  `help` for the aliases. `hero`, `army` and `tile` inspect the current
  selection. `rem` recalls a command, `rep` runs it again and `mouse`
  toggles repeating inspections on map clicks. The game applies cheats
  through its usual handler and keeps its normal cheat tracking. There
  is no command to evaluate arbitrary code or read process memory.

- In combat, move a Grand Elf one hex for a follow-up action. That move
  spends one of its two shots. With a Mighty Gorgon active, Esc toggles
  ranged Death Stare. Hover a target to see predicted damage and kills.
  An injured Arch Devil or Hell Baron can select a living ally to sacrifice.
- Monsters can offer resources after a victory or a peaceful release. Use
  the numbered choices to collect once, skip, or remember a choice. A
  right-click on the minimap restores the question. The default release
  experience follows difficulty. `es_letting_go 70` awards 70% on every
  difficulty before Learning.
- An owned external dwelling offers upgrades to creatures it sells. Its
  dialog uses the normal upgrade controls. A negotiated discount affects
  gold only. On meeting, two heroes with the same owner can exchange
  Scholar experience while both have movement remaining.
- Shift-click a primary skill to spend stored points. Peons converts troops
  from the town garrison to a permanent daily income. Its window asks
  separately about each stack.
- Click the income figure in a town with a Marketplace to open the bank.
  The Leprechaun bank can fund construction, pay a cash advance and
  provide emergency gold. Interest and payments are separate per resource.
  Use `wog_bank` for transfers and simple loans or `wog_bank 0` for transfers
  alone. The Leprechaun bank takes precedence when both provide loans.
  Finishing a loan clears its daily payment, including after the last
  scheduled installment.

- `es_battle_experience` enables stack ranks. Control-click an army slot
  on the hero screen to equip a Warlord's Banner or inspect rank. Control
  plus right-click takes it back. With `wog_banner_orders`, Control-click
  the hero portrait to set, save or recall orders for all equipped banners.
  Orders and experience follow individual stacks in hero and town armies.
  The two rank modifiers require the battle experience module.

- `es_remagic` changes the spell table, including the levels of spells
  on scrolls. Its numeric data is in [remagic_data](scripts/remagic_data.luau).
  Put `ERA Scripts.pac` in Data or Mods/ERA Scripts/Data for updated names
  and descriptions. Without WoG units, the summoning spells apply the same
  hit-point budget to the original elementals. Use a new scenario to see
  the changed starting hero stats.

- `advanced_classes` uses Advanced Classes 1.1 starting armies, skills
  and class points. On the hero screen, press W for points and thresholds,
  A for skill groups or E for the Commander's training. Without a Commander,
  E lists learned Master and Grandmaster skills.
  Reaching a threshold unlocks higher level-up choices. Right-click a
  choice for its effects. The class and higher ranks travel with a hero
  between campaign maps. This profile automatically excludes conflicting
  rules listed in [the module](scripts/advanced_classes.luau), regardless
  of their position in the file. With alternative Necromancy enabled,
  click Necromancy to choose what to raise.

  Enable `wog_commanders` with that profile and install the WoG data to
  recruit Commanders. Choose a role on defeating the first stack and a
  specialization at 30. A battle contributes up to four kills. E also lets
  you finish a deferred choice, review a mastery, solve the obelisk riddle,
  buy a spell for an Arch Mage or Warden, or select a second passive for
  an Arcanist. Unlocks travel between campaign maps in the save. Extra
  strikes use a combined damage roll. The port uses standard game dialogs
  and skips the original custom animations.

  Visit a town with your hero and right-click the Blacksmith for war
  machine upgrades or the Mage Guild for enchantments. Right-click a
  machine on the hero screen to inspect it. Each shop allows one ultimate
  improvement. Skills, equipped machines and resources determine which
  purchases are available.

  Right-click a Marketplace with a visiting hero to open the Market of
  Time. Each 1,000 gold attempt has a one in three chance to remove one
  skill rank. Right-click Kingdom Overview on the adventure map to see
  how each resource has changed since your last turn. The W screen also
  records victories as attacker and enemy heroes defeated.

  Ctrl-click an artifact on the hero screen to see its set, equipped
  pieces and primary bonuses. Each distinct equipped piece counts once.
  A combined artifact replaces the bonuses of the loose pieces. A human
  attacker of level 20 or higher can earn a class artifact on victory.
  Winning with the full set improves its effects up to the hero's level.
  Scouting can uncover treasure, spells and optional fights on an open
  land tile. A Speculum and Spyglass also prepare your army for battle.
  Grandmaster Adventurers gain troops weekly, with a cap for each tier.
  Plunder can refund a step or increase a pickup. The Statesman's Medal
  grants gold for clearing creature banks.

  R on the hero screen opens the spell list. Right-click a spell there
  to inspect its strength and training progress. The Spell Trainer setting
  enables per-hero training and reduces magic strength by 25%. A damage
  rank adds 1% in the pinned 2.306 script (the older readme says 3%).
  The four summoning spells share their training, as do the four elemental
  protections. Recasting a supported buff or curse replaces its previous
  effect, including a weaker or shorter cast. The extra speed step from
  Master Haste and Slow survives dispels. Both training progress and
  ranks carry into the next campaign map.
  Druids can carry buffs from up to three stacks into the next battle if
  the same creatures are still in those slots.

  A specialty can grant extra casts at specific hero levels. The spellbook
  shows eligible spells for that cast and returns to normal next round.
  Master Mages get an extra cast per battle and Grandmasters get one per
  round. Each Monday after the first week, a new Week of Magic applies
  to both armies. Right-click the system button on the adventure map to
  check the current effect. Loading a save keeps that week's result.

- `es_third_class` offers up to three secondary skills and awards one
  primary point directly. It takes precedence over custom primary banking.
  Right-click a choice for its description. Escape accepts the first offer.
  Its optional number sets the chance of a faction and class skill, 20
  percent by default.

- `es_mortal_heroes` replaces a hero after a defeat. Retreating or
  surrendering preserves the hero. Promotions, specialty, spellbook,
  army and skill state are rebuilt before the hero can return. The new
  specialty travels with a campaign crossover hero. A replacement has
  the normal portrait and a generated specialty label.

- `es_bounty_hunting` can add a renegade starting on day eight. The
  notice reveals the area around the hero. Defeating the outlaw offers
  a choice between recruitment and a gold reward if a hero slot and the
  original map square are free. The bounty expires on taking a town.

- `es_achievements` adds fifteen hero achievements. Right-click a portrait
  on the hero or exchange screen to see progress, effects and the hero's
  biography. An achievement starts helping on the next visit. The first
  treasure and collector ranks require three chests and five piles.

- `es_nightly_scouting` plants hidden events at the start and makes one
  placement attempt per player turn from day two. The hero's square and
  four neighbors are searched first. Each Scouting level, Speculum and
  Spyglass adds four squares. A declined offer disappears. An unaffordable
  one stays. Shift-click the portrait to control hired Assassins. With
  commanders enabled, use Ctrl-Shift-click to reach the Assassins.

### Game Enhancement Mod

- `gem_settings` uses the launcher's nine switches. Press the tilde key on
  the adventure map to change them for this save. Right-click a switch for
  help. The individual rules also work with the default switches when the
  settings menu is disabled.
- `gem_orders` assigns Wait to all controlled stacks with Alt-W and Defend
  with Alt-D or Alt-Space. Alt-click the existing Wait and Defend buttons
  for the same orders. The settings control whether orders survive an
  opposing action and whether to skip siege machines.
- `gem_monoliths` shows known links for 1.5 seconds each on Ctrl-right-click
  and restores the original map view. The script only receives visible
  locations.
- `gem_darkness` conceals an area around each of the current player's
  Darkness Dragons at turn end. The radius defaults to two tiles. Current
  sight from heroes and towns still reveals tiles inside the circle.

- `gem_hota` loads combat sprites for each class and sex from
  `Mods/Game Enhancement Mod/Data/gem_hota.pac` when available. It also
  lets a human choose when to use a Dungeon Mana Vortex. Click the
  building to double the visiting hero's spell points, or the garrison
  hero's when no hero is visiting. A computer hero uses only its own
  town's vortex automatically.
- `gem_hints` shows known guards, a visited University's skills, Refugee
  Camp stock and Black Market inventory. Hover over the market for the
  number of offers, then right-click for prices. Camp sightings are
  tracked separately for each team and expire at the end of the week.
  The skill and combination switches add primary skill bonuses and
  ingredient lists to artifact descriptions.
- `gem_spell_research` adds research to the standard Mage Guild scrolls.
  Click to research and right-click for details. The spell button below
  the first column opens help. Right-click it to list eligible spells.
  One paid attempt per town per day costs 1,000 gold and twice the
  spell level in each of mercury, sulfur, crystal and gems. You can
  finish immediately or leave the spell open for later research. Heroes
  cannot learn open spells from the guild. Finishing is free and locks
  the slot. Map-mandated spells stay locked. Tower Libraries remove
  their new scrolls from the available choices. The Conflux Grail still
  grants all eligible spells.
- `gem_town` opens town commands with the tilde key or a right-click on
  the town name. The list depends on the enabled scripts. A visiting
  hero with Advanced Classes can open the two war machine workshops
  and the Time Market here.
- `gem_scripts` lets you hold A and hover over a stack in town to see
  the price, then click to upgrade it. A-click a portrait to upgrade
  its row. **Upgrade all troops** in the town menu asks for the combined
  price of the garrison and visiting army. A shortage cancels the whole
  purchase. On the adventure map, Ctrl-L opens Load Game, Alt-right-click
  shows a route estimate or the selected hero, Shift-click selects a
  different hero of yours and Alt-Shift-click asks to dismiss that hero.
  Right-click the date for local time and the battery level when available.
  In combat, right-click a general or the surrender button for a preview.
  Ctrl-right-click a hero's army slot to reclaim a Warlord's Banner.
  The optional April 1 town shuffle uses a seed stored with the scenario.
- `gem_fixes` lets heroes meeting on the map combine or split artifacts
  from their equipment and backpacks. It verifies space for all pieces
  before changing the hero. The rule also enforces experience caps,
  checks for occupied heroes in the tavern, restores a demolished town's
  upper guild levels on random maps, and changes the Griffin Cliff campaign
  objective to check the player's Griffin Towers. In combat it restores
  the correct defense after revival, applies the expansion morale and luck
  effects, and lets the AI consider Berserk against valid targets.
  Alt-click a hero or town in a list to swap with the first entry.
  Shift-click swaps with the first visible entry.

### Difficulty Mod

Use the launcher to choose a default for each profile. Right-click the
System Options button on the adventure map to adjust the AI and battle
settings for that map. Apply records the changes in the save. You can
reopen the summary immediately and edit again on the next day. Escape
at the top level discards the edits. Opening army changes only run once.

- `difficulty_ai` selects the AI level, optional payday delay, a one-step
  increase on a chosen day, losses, starting troops, spells and gear.
  On payday each computer player collects the daily resources once,
  then its heroes receive experience, mana and movement. Reinforcements
  arrive every other day or daily on Insane. Hell mode starts on day 20.
  Its upgrades use the installed roster. The optional third-upgrade mod
  with monsters numbered 253 and higher is outside this roster.
- `difficulty_neutrals` controls the stack size preset, aggression,
  random size, speed, AI scaling and the initial stat bonus. It takes
  precedence over `wog_neutral_units`. The starting troop compensation
  for computer players uses this size preset.
- `difficulty_guards` includes the final hero battle experience percentage
  in ten-point steps from 10% to 200%. The AI can keep its normal rate.
  It also controls growth past 4,000 creatures, weekly upgrades, stronger
  banks, random leaders, neutral Commanders, spells and victory rewards.
  The game keeps surplus creatures in save data and reduces the surplus
  after a retreat. Turn on `es_battle_experience` for random abilities.
  Up to four distinct entries from the 30-entry table apply to each
  eligible stack for that battle. The extra hits use native damage and
  spell effects. The in-game dialogs use the game's standard artwork.
- `mix_view` controls estimates for Mixed Neutrals. For Henchmen, enable
  `difficulty_henchmen` and Shift-click the hero crest.

### Mixed Neutrals

Enable `mixed_neutrals` before starting a map. Its setting selects
classic formations (0), fewer stacks (1), balanced (2), more stacks (3)
or the custom distribution (4, default). The shipped custom weights are
10/15/20/20/15/10/10 for one through seven stacks. Neutral encounters
keep their original type on the adventure map. The game saves formation
weights and recomputes quantities for a human battle after growth or
losses. A right-click previews the mixed force. Optional `mix_view`
shows the original estimated count (0), exact original count (1), or
the exact mixed force (2).

To change the default scale, aggression, allies, spread or selection
weights, edit [mix_constants.luau](scripts/mix_constants.luau) and rebuild
the pack. A custom `rules[unit]` entry can specify weighted alternatives,
slot types, power shares, copies and level limits. Use `rules[-1]` as
a fallback. The game uses its installed creature roster through ID 196.
Other modules can adjust the resulting `MixSeed`, `MixArmy`, `MixView`
and `MixResult` events.

### Human AI

Enable `human_ai` to rank heroes and plan the AI turn. Its default setting
3 preserves hand-made scenarios (bit 0) and replaces weak starting heroes
on day one (bit 1). The lighter behavior on custom maps skips replacement,
supply runs and automatic equipment changes. The supporting rules are
independently selectable.

* `ai_hiring` sets the daily recruiting target (0 through 8).
* `ai_handicaps` picks mana recovery (0 off, 1 after neutral fights and
  at turn end, 2 after neutral fights). Other defaults live in `ai_settings`.
* `ai_behavior` sets the percent of eligible losses recovered after quick
  combat and enables skill selection, trading and troop conversion.
* `ai_troops` uses upgrade mode 0 through 2. Add 4 to allow visible
  transfers. Towns use the game's own threat assessment and keep a
  seven-day interval between transfers.
* `ai_artifacts` scores equipment and assembles combinations using the
  active recipes and actual free slots.

### Reference differences

The original 2.306 script often makes more specific choices than its
tooltip. Balanced Starting Army starts with 4,000 fight value before
machines. Its shared startup rule selects maps in `random_maps` and
leaves authored and campaign armies unchanged. The Halfling
script comments out the test for incapacitation. This port follows those
two rules. It keeps generated monster stacks in the map's
representable range of 1 to 4,095. Size-limited Cities credits excess AI
recruits to Peons when both are active, fixing a self-comparison and a
stale income key. A released stack grants the stated experience even if
the releasing hero already commands that creature.

Achievement rewards follow the script thresholds and the active hero's
own rank. The Witcher affects enemies, the Slayer cancels the attack
including its approach, and the siege bonus grants one extra catapult
action per round. Quick AI simulation can award ranks, but uses the
game's aggregate combat model for the battle itself.

Nightly Scouting uses game dialogs with exact offer terms. Instructors
require stack experience. A ghost takes the stated mana cost from AI
heroes too. A successful rescue pays for each survivor or allows the
unharmed group to join. The graphical battles and animations need manual
testing in an installation with the game's assets.

Starting a Tyrant game adds an AI only if there is both a free computer
seat and a neutral town. Captured garrisons keep their troops. Hidden
Enemies never replaces a human seat or assigns an occupied deployment
tile. A turn countdown is signed in this game, so the hidden invader's
initial allowance caps at 127. Enemies share their first available team.
The darkness object protects a hero for two calendar days, once per site
per week. Darkness Dragons use the same Visions query as Rogues.
Skeleton guards use the ordinary battle screen and reinforcement calls.
The transformed sites retain their object index and trigger square.

With Sacrifice enabled, Ctrl-click a worn artifact or backpack slot from
the hero or exchange screen. A banner adds movement on the following
mornings. The randomizer uses the 2.306 INI defaults. Set its profile
number to 0, 1, 2 or 3 to choose the starting skill rule. Other rates are
at the top of [the module](scripts/es_randomizer.luau). Restrictions use
the WoG visit table. If an equipment curse needs to displace an artifact,
the item enters the backpack. The curse skips that lock if the pack is
full. A displaced artifact stays in the pack when the seal expires.
Random growth is drawn once, paired by dwelling and saved per creature.

Dragon Towns offers a Castle and third-level Mage Guild to a human hero
after clearing or revisiting a Dragon Utopia. It checks the castle's
blocking mask and at least one open approach from the south. The native
town initializer handles ownership, buildings, spells and garrison.
The new town uses its faction's normal castle appearance. Decorative
stump and log placement is omitted.

Battle Experience uses the limit plus the extra rank-eleven experience,
as in option 736. It updates after an attack resolves, before the next
action. Instant AI versus AI resolution has no attack events. The optional
WoG table supplies per-creature stat bonuses, shots, spell charges,
retaliations and the native creature flags. Extra abilities implemented
by WoG plugins are outside this table reader. Without the table, the game
uses interpolated tier bonuses and 5% health per rank. A merge of two
equipped stacks keeps the destination order and both banners. Each
Control plus right-click takes back a single banner. Individual town slots retain their own experience even when a
defender wins with several surviving stacks.

Headless checks compare selected gameplay outcomes, thresholds and displayed
text. The [reference replay](tests/reference/README.md) includes scalar
observations recorded by the original ERM runtime. UI layout, animations,
sounds and the global order of random draws can still differ.

## Writing a module

`onWorldReady` runs after starting or loading a map. `onBattleSetup`
runs with the armies in place. `onScreenInput` reports the screen,
virtual key (see `keys.luau`), widget, coordinates and current modifiers.
Set `result.consume` to stop the game handling a message. Snapshots live
for one call, so a nested dialog has independent input state. Constants
for game IDs live in `ids.luau` and `game_ids.luau`.

See [the framework and WoG library migration guide](libraries.md) for
operation mappings and examples. `framework.luau` includes the release's number and creature-count
formatters, bit fields, deterministic seed and draw functions and collection
helpers. The caller owns the seed. For example, `seed, result = f.draw(seed,
1, 6)` returns a new seed and one roll from 1 to 6. Use Luau tables,
`table.move`, `table.clone`, closures and typed records for the old variable,
array and pointer APIs. Packages, profiles, assignments and save records
belong to the game host. Scripts have no file-management, code-patching,
native-call or unrestricted process-memory access.

Use a `--!strict` file in [scripts](scripts) that exports named event
functions. See [First Money](scripts/wog_first_money.luau) and
[Advanced Stones](scripts/es_advanced_stones.luau). Each handler gets a
read-only view, the accumulated result for this event, and an optional
profile setting. Game IDs start at zero. Arrays expose their full fixed
range. A library may use `--@library` on the second line. Import package
libraries with `require("./name")`. Use `--@setting 5` for a default of 5.
`api.profile` is a read-only table of enabled module names and integer
settings. It is complete before the first module loads. Test for `nil`
to distinguish a disabled module from an explicit zero setting.

[schema.py](schema.py) generates the [SDK](scripts/api.luau), game records,
VM field descriptions and schema ID. Refresh the checked-in SDK with
`python3 era/schema.py build/era --sdk` after changing the schema, then
rebuild both targets and the package. Keep new input and output types
specific to the event. The VM has no game pointers, filesystem or
arbitrary code loader. The game validates authority and commits changes.
A failed event discards all handlers' result edits. Each enabled module
has its own VM and imports. Keep simulation state in game objects since
VM locals are recreated on load. The native save adapter also provides
stable indexed fields for per-tile and per-entity data. It writes a sorted,
versioned trailer after the recorded events when at least one field is set.
A stock save begins with an empty set of fields. The standard library is restricted and
VM allocations are capped at 8 MiB per module and 128 MiB per profile.
CMake compiles a private copy of Luau 0.751's allocator with 2 and 4 KiB
pages to keep small modules isolated within that budget. Each handler
also has an interrupt budget. Compiler and native function
costs are outside the interrupt budget. Only run trusted local sources.

## Verification without the game UI

```sh
cmake -S era -B build/runtime -G Ninja -DLUAU_SOURCE="$LUAU" -DCMAKE_BUILD_TYPE=Release
cmake --build build/runtime --target EraSpec
python3 era/tests/check.py build/runtime/EraSpec build/src/Game/era.pack
python3 era/tests/replay.py
python3 era/tests/replay.py --wog
python3 era/tests/interactions.py --seed 2306
python3 era/tests/properties.py build/runtime/libEraLuau.so build/src/Game/era.pack \
  "$ERA_2306" --cases 1024 --seed 2306
cmake --build build --target EraIntegration
cp build/src/Game/EraLuau.dll build/src/Game/era.pack build/integration/
cp era/tests/core.cfg build/integration/era.cfg
# Optional integration with the installed game's real statistics and English text
python3 era/tests/traits.py "$H3_DATA/H3bitmap.lod" build/integration/Tables
# Optionally put the WoG archive in build/integration/Tables as well.
(cd build/integration && wine EraIntegration.exe)
```

Start with `replay.py` for a fast comparison against recorded ERM results.
It uses only the native library and the script pack. Add `--group artillery`
to focus on a single rule. The [recording guide](tests/reference/README.md)
covers 9,223 cases in 25 groups from 14 upstream files, including shared
helpers. Use `--wog` to replay the 4,874 applicable cases with the entire
launcher preset loaded. For example, Living Scrolls uses ERM's left-to-right
arithmetic for spell selection, retries Earthquake against neutrals and
draws an index in the actual set of legal battlefield hexes.

When the English game tables are present, [the WoG cases](tests/wog.h)
run with the [launcher preset](tests/wog.cfg). The launcher catalog test
checks the order and settings against this file. The native tests inspect
the actual dialog data before display, step through a Market of Time
purchase, enter and leave nested cave battles, and check effects on real
combat stacks. The same recordings check companion progression, weekly
bonuses and their removal, Scholar eligibility, Eagle Eye counterspells,
First Aid casualties and which spell actually lands in quick combat.
A map with eight objects per row checks placement, preserved
entrances and the next random draw across 32 seeds. The engine coverage
column combines these checks with the other temporary profiles.

[Interaction checks](tests/interactions.py) vary the active scripts, settings,
combat slots and map objects. The default 64 profiles cover every allowed
on/off pairing among the 45 WoG scripts. The suite also tries enhanced
commanders and the second chest script. Reproduce a failure with the same
`--seed`, `--cases` (profiles) and `--rounds` (scenarios per profile).
Add `--release "$ERA_2306"` to sample inputs from the generated tests below.
It checks that disabled listeners leave the initial results intact and
that reversing independent modules and event order preserves results.
`--engine-log FILE` additionally requires a matching native trace in which
every preset handler changed an output. Pair coverage does not exercise
all possible multi-script combinations or every numerical setting.

The separate `properties.py` suite needs `ERA_2306`, a checkout of the pinned
project with its scripts, language and configuration files intact. It verifies
source blob IDs and compares generated inputs with source constants and
independently written Python expectations. These checks complement the
recorded reference cases and cover a wider range of inputs. The
[event cases](tests/event_cases.py) include disabled options, individual
and combined modules, threshold values on either side of a rule change,
and full seven-stack previews with maximum-length names. The game and
runtime must be rebuilt together when a text field changes size.

[The integration test](tests/integration.cpp) links the game objects with a
console entry point and delays media DLL loading. With the optional tables it
also checks combinations of creature, hero and artifact rules, UI text, allied
AI transfers and table restoration across scenarios. The [profile
tests](tests/profiles.h) read synthetic media indexes and restore a
compressed game world with script state from scenario, campaign,
tutorial and Luau autosave slots. With the English tables loaded, the
temporary profile runs the WoG preset plus a three-hero limit through
51 writes and reloads across three slots. The test checks overwrites,
empty and populated ERA state, equipment, map visibility and reversible
week effects. Set `H3ERA_TEST_SEED` to an unsigned decimal seed to choose
a sequence. The default is 2306. These tests run without the game UI.

To check one profile independently, set `H3ERA_PROFILE` as above and run
`EraIntegration.exe --check-profile`. It prints the resolved profile, save
and asset paths and checks the selected modules with the game's Windows
DLL. Add `--check-media` to open the eight installed archive indexes from
the current working directory and check each portrait and map attack
frame through the game loader. For a modded profile with the WoG pack
installed, this tests the expanded sheets against the stock archives.
Exit code 2 indicates invalid arguments or paths, 3 a script or runtime
error, 4 a media error, and 5 missing creature frames.

`EraIntegration.exe --check-save SLOT` also loads an existing save from
that profile's `Games` directory and prints the date, player, resources,
human heroes and towns, and map monster counts. Pass the file name only.
Use a copy in a test profile with the original configuration. The loader
writes to the profile log. Exit code 6 indicates a save or game state error.

## Play through the Linux launcher

[The graphical test](tests/play.py) starts a separate Xvfb display and a
temporary Wine prefix. It creates private profiles and save directories
and links only the media and the English Complete map
`A Viking We Shall Go Allied.h3m` into that directory. It requires Wine,
Xvfb with `xvfb-run`, xdotool, ImageMagick 7, the extracted Linux bundle
and the Windows integration build above. Set `H3_HOME` to the Complete directory
containing `Data` and `Maps`. Use the same build of the game, DLL and script
pack for both. Supply a new output directory for each run.

```sh
python3 era/tests/play.py --assets "$H3_HOME" \
  --resources "$HOME/.local/share/h3era/resources" --app /path/to/H3ERA \
  --probe build/integration/EraIntegration.exe --output build/play-1
```

By default the test plays Vanilla, ERA, WoG and Advanced Classes. Repeat
`--preset WoG` with different preset names to select a subset. It opens
the map and army popups, collects ore, ends the turn, restarts the
launcher, reloads the save, buys Goblins, and lets the AI play. The game
loader checks the resulting saves for movement, inventory, recruitment
cost, garrison, map stacks, class mode and date. The output includes
800×600 game screenshots, diagnostic logs, copied saves and a text report
per save. Add `--week` to continue through day eight, checking daily income,
garrison, hero movement and the first weekly supply of new troops.
The popup check measures appearance and dismissal, then reads the creature
at (82, 30, 0) from the first save. It independently decodes that creature's
portrait from the installed archive and checks each opaque pixel in the
popup. The comparison allows for the game's 16-bit display conversion.

Use `--menus` for a separate one-turn check with TrainerX, map tile hints,
GEM Town, Advanced Classes, WoG commanders, town renaming and Quick Savings.
It opens the class sheet and checks the spacing and alignment of 26 choices
across six dialogs, including commander training, equipment and both pages
of the Alt+F2 roster. In Oslo it types Bergen and checks that both the entry
field and the town caption update. At the Market of Time it opens help by
right-clicking the label, clicks the checkmark to buy one attempt and
compares saves to verify the 1,000 gold charge. Use a separate output
directory for this profile.

To replay the two expanded portrait cases, pass `--test-creature 173` for
Santa Gremlins or `--test-creature 196` for Dracoliches. These runs use
WoG and require `luau-analyze`. The test builds a temporary copy of the
current scripts that fixes the type of wandering monsters during map
conversion. Keep these runs separate from normal preset results. The
shipped pack and personal profiles are untouched. This short scenario
does not establish campaign or full script parity.

The test sets `H3ERA_TRACE_EVENTS=1` for the game and the save reader.
In this mode `--check-save` includes each map stack as
`monster.x.y.z=creature,count` in its output.
You can also set it before launching manually. For each module and event,
the optional trace adds a line to `era.log` on first delivery (`called`) or
first result edit (`changed`). An immediate edit needs only the latter.
Each module is compared with the preceding result in script order. A
failure anywhere in the event discards all its edits and trace entries.
Normal starts retain the usual module and error log.

`game-handlers.tsv` and `reader-handlers.tsv` summarize these observations
separately. A changed result means that the script edited its output. The
game can still reject the edit or a later handler can overwrite it. Use
the saved state and screenshots to check the outcome.

### Which rules actually ran?

Generate fresh traces with the same game, DLL and script pack for each
run. The native integration test uses several temporary profiles, so use
Wine's debug output to capture events across those profiles.

```sh
(cd build/integration && H3ERA_TRACE_EVENTS=1 WINEDEBUG=-all,+debugstr \
  wine EraIntegration.exe >run.log 2>debug.log)
python3 era/tests/properties.py build/runtime/libEraLuau.so build/src/Game/era.pack \
  "$ERA_2306" --cases 1024 --seed 2306 --coverage build/coverage/handlers.tsv \
  --engine-log build/integration/debug.log --play-dir build/play-1
```

The report queries the runtime for each packaged module's event handlers.
Each row shows the strongest observation per source. A dash means no
observed call, `called` means the output stayed the same, and `changed`
means at least one call edited the result. The shipped Human AI settings,
for instance, give no extra income or free travel spells. Those handlers
are expected to leave the result alone.

Both trace inputs are optional. Use a completed `play.py` run with at
least one modded preset for `--play-dir`. Only the `game` column records
the graphical sessions. The `reader` column records subsequent save
inspection. Generated events may supply state that the game never creates.
A call in any column alone cannot establish equivalence to the ERM rule.

For a quick coverage check, run just the property command with
`--coverage build/coverage/handlers.tsv` and omit the two log options.
Look at the `generated` column for input gaps. A handler can implement
multiple rules. Even with every handler reached, check positive and
negative cases separately and add recorded outcomes where possible.

The [ERA-Projects license](licenses/ERA-Projects.txt) covers the upstream mod
sources. The DLL links Luau under its [license](licenses/Luau.txt).
