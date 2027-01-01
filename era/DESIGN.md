# The rule interface

This page describes the interface between the game and its rules, what is
built of it and why it looks like this. [AUTHORING.md](AUTHORING.md) teaches
it to an author. [PORTING.md](PORTING.md) says how a mechanic moves to it,
and [port.tsv](port.tsv) records where each event of the first version went.

## Why there is a new one

A rule could only read a snapshot record and fill in a result record. So
every mechanic needed its own pair of records and a C++ file that built
one and interpreted the other. The interface grew with every mechanic, and
nobody could add a mechanic without C++.

| | 29 December 2026, before | 30 December 2026 |
| --- | ---: | ---: |
| Events of the old kind | 313 | 1, the window of the developer tools |
| Hooks | 0 | 91 |
| Members of the handles, without the switches and limits | 0 | 732 |
| Lines of C++ in `src/Game/era_*.cpp` | 93,000 | 48,600 |
| Lines of Luau in `era/rules` | 32,600 | 46,200 |

The C++ now holds the hooks, the members of the handles and the engine
features named [below](#what-does-not-become-a-hook), and nine files that
still carry a mechanic ([engine.tsv](engine.tsv)).

## The contract

1. **A hook says what happened and hands over handles.** A handle is a
   hero, a town, a player, a map object, a battle stack. The handler
   reads what it needs from the handle.
2. **A rule changes the game with commands.** The engine checks each
   command when it is issued and applies it at once. A command that the
   game cannot carry out returns `false`. A malformed one ends the handler
   and is logged.
3. **A handler may wait.** It can ask a question, open a dialog or start
   a battle and continue with the answer. No phases, steps or memos.
4. **A hint or an estimate may read and cannot change anything.** The
   engine refuses commands and random draws there.
5. **State is saved by name.** A rule names a field, such as
   `vault.visits`, for the game, a player, a hero, a town, a map square,
   an army slot or the current battle. Handles are not saved.
6. **Mechanics share through Luau.** A rule that needs another mechanic's
   state requires that mechanic's library. The engine copies nothing from
   one rule into another rule's event.
7. **The engine knows no mechanic by name.** Commander, Henchman, stack
   experience, Mithril, careers and officers are libraries over handles,
   saved fields, dialogs and battle commands. WoG gets no private entry.
8. **Order is stated**, see the next section. A random draw happens where
   the script asks for it.

## The order of listeners

1. Listeners of one hook run from the highest priority to the lowest.
   Without one it is 0. Listeners of equal priority run by the name of
   their feature, those of one feature in the order of its list. The order
   of the profile does not matter.
2. Each listener starts with the result as the ones before it have left it,
   and sees every change they made to the game.
3. Where a rule can take the place of what the game does, the first one that
   sets `handled` takes it, and the rest are not asked: `Visiting`,
   `Taking`, `SpellCasting`, `Clicked`, `KeyPressed`, `Performing`.
4. A listener that fails is logged and its result is dropped. Commands that
   it had already issued stay. The rest run.
5. `MapRead`, `MapPrepared`, `DayStarted`, `TurnStarted` and `TurnEnded` have
   steps of the game between their listeners, and the priority is the place
   among them. The steps and their numbers stand in `beginMap`, `newDay`
   and `startTurn`.
6. A hook for two sides runs for the attacker first, then for the defender.
   `HeroFought` runs for the victor first.

## Hooks

Every hook of the interface has a row here, or the build stops. Add one
only for an occasion or a kind of number that no row covers.
[schema.py](schema.py) explains the fields. A hook marked *asks* reads and
cannot change anything.

| Scenario and time | When |
| --- | --- |
| `Configuring` | The switches and limits of the engine are set, and the rows and texts of its tables. There is no map yet. Also after a load |
| `MapRead` | The map is read and nothing on it is drawn |
| `SetupReady` | Everybody has heroes and towns. The last moment to ask how to play |
| `MapPrepared` | The whole map is in place, before the first day |
| `Ready` | The place to change the game's tables for this scenario. Also after a load |
| `WeekDrawn` | The creature of the week is drawn, nothing has grown |
| `WeekStarted` | Towns and sites have grown for the week |
| `WeekAnnounced` | *Asks* for the text and the picture that tell a person of the week |
| `DayStarted` | A day dawns |
| `TurnStarted`, `TurnEnded` | A player's turn |
| `Autosaving` | The game saves at the end of a turn. A rule can name the file |
| `PlayerLost` | A player is out of the game |

| The map | When |
| --- | --- |
| `Stepping` | A hero is about to take a step |
| `Visiting`, `Visited` | A hero comes to an object, before and after the game's own visit or that of a rule in its place |
| `Crossing` | A hero is about to go through a gate, a monolith or a whirlpool |
| `Taking` | A hero picks up an artifact, a pile or a campfire that nobody guards any more, or opens a chest |
| `Looking` | *Asks* for the text of an object under the mouse or the right button |
| `Weighing` | *Asks* what a visit is worth to a computer's hero |
| `BandArrived` | A wandering band reaches open ground or stops beside an entrance on a `marchTo` order |
| `BandStrikes` | A band that wanders attacks a hero |
| `HeroesMeet`, `HeroesMet` | Two heroes of a team, before and after they trade |
| `SpellCasting` | A person's hero casts a spell on the map |

| Heroes and towns | When |
| --- | --- |
| `HeroTroops` | *Asks* for the troops of a hero for a tavern |
| `HeroOffered` | A hero takes a place in a tavern |
| `HeroLeft` | A hero leaves the service of a player, whatever the reason |
| `ExperienceEarned` | A hero is given experience |
| `Learned` | The game looks whether a hero has reached another level |
| `LevelGained` | A hero has reached a level, and nothing of it is given |
| `LevelOffered` | The primary skill of a level is drawn, the secondary skills come next. A rule can choose |
| `LevelSettled` | The level is done |
| `HeroText` | *Asks* for the words of a class or a specialty |
| `HeroServices`, `ServiceChosen` | The menu behind the experience icon, and a row of it chosen |
| `Equipped` | A hero has put on an artifact or taken it off |
| `TownCaptured` | A town is about to change hands |
| `Constructing`, `Constructed` | A town is about to pay for a building, and has paid for it |
| `Enlisting`, `Enlisted` | The window of a dwelling opens, and what was hired there |
| `TrainingOffered` | *Asks* what a creature can be trained into in a town |

| Numbers, all *ask* | What |
| --- | --- |
| `HeroNumber` | Forty-four numbers of a hero, from movement to necromancy |
| `TownNumber` | Income, growth, worth of a conquest |
| `ObjectNumber` | The yield of a mine, the growth of a band, whether it flees or joins and what its window says of that, whether a gate is open, the lesson of a Learning Stone |
| `StackNumber` | Nineteen numbers of a stack, from its morale and luck to its resistance |
| `SpellNumber` | Cost, damage, extent and duration of a spell, what it summons, and whether a hero can cast it now |
| `TroopStats` | What a hero makes of a kind of creature |

| Fights | When |
| --- | --- |
| `Engaging` | Two armies are about to fight: by hand, quickly, on paper or not at all |
| `HeroFights` | Both armies are complete. For each hero |
| `Looting` | The victor has the artifacts of a defeated hero |
| `VictoryExperience` | *Asks* for the experience that a victory brings |
| `HeroFought` | The fight is over and settled. For each hero |

| In a battle | When |
| --- | --- |
| `StackFormed` | A stack has the numbers of its creature and its hero, or has changed its shape |
| `BattleSetup` | Both armies stand on the field |
| `FieldChosen` | *Asks* for the picture and the magical ground of the field |
| `FieldLaid` | The field is about to get its obstacles |
| `BattleStarted` | The tactics phase is over, nobody has acted |
| `RoundStarted` | Every round, the first included |
| `StackEntered` | A summons, a clone or a reinforcement arrives |
| `StackReady`, `StackTurn` | A stack's turn comes up, and it acts |
| `Ordering`, `Aiming`, `Ordered` | An order can be taken back, can only be aimed, is carried out |
| `Proposing`, `Performing` | *Asks* for a special order, and carries it out |
| `Attacking`, `Attacked` | One blow or volley |
| `Struck` | A blow or a shot has cost a stack health, one beside its target too |
| `TowerShot` | A tower of a town shoots |
| `Damaging` | The damage to one stack. Sometimes it only *asks* |
| `Landing` | Damage reaches a stack, which may hold it off |
| `Regenerating` | The first creature of a stack gets health back as its turn begins |
| `TroopsLost` | Creatures of a stack have died |
| `SpellReaches` | An enemy's spell is about to strike the stack it was aimed at |
| `SpellTook`, `SpellLeft` | A spell lies on a stack from now on, or is about to leave it |
| `SpellPicture` | *Asks* for the picture of a spell that is being cast |
| `SpellCast` | A spell has been cast |
| `BattleEnded` | The battle is decided, the survivors still stand |

| Screens | When |
| --- | --- |
| `ScreenOpened` | A screen is being put together |
| `ScreenClosed` | The player leaves the town screen |
| `Clicked`, `KeyPressed` | Before the game acts on a click or a key |
| `Describing` | *Asks* for the line or the box that explains an item |
| `CountShown` | *Asks* for the marks above the number of a troop or a stack |
| `CreatureShown`, `Inspecting` | The larger window of a creature opens, and a person asks for more than it tells |
| `Splitting` | *Asks* for a line about both parts of a troop that a player splits |
| `Dismissing` | The troops of a place are about to be dismissed |

### Around a fight

`HeroFights` and `HeroFought` are the only pair around a fight. They run in
a battle and also when the game works a fight between computers out on paper,
where no battle hook runs.

```text
 Engaging - HeroFights - HeroFights - [ BattleSetup ... BattleEnded ] - HeroFought - HeroFought
            attacker     defender       only in a real battle           victor       beaten
```

Everything a fight changes for its length is done in the first and undone in
the second. The victor hears of the end first. A beaten hero hears of it when
all that the fight brings is paid, and has left the map by then. A hero who
leads one side for this fight only is a `guest`: rules can read and equip
one, but whatever would touch the map's hero of that number is refused.

## Handles

[world.py](world.py) is the whole list. The game's dispatch, the runtime's
handles and the Luau types are generated from it.

| Handle | Reads | Changes |
| --- | --- | --- |
| Game | Calendar, players, towns, heroes, objects by kind, tables, texts, random draws, saved fields | Teams, the merchants' wares, a leader for a band, a sale, the saved game |
| Rules | Switches and limits of the engine, what towns breed | The same, speeds, traits and auras of creatures, how heroes begin and what they specialize in. None of it is saved |
| Player | Color, team, resources, towns, heroes, tavern, what is explored | Resources, view, joining the game. Messages and questions to that person |
| Town | Faction, buildings, dwellings, garrison, visitor, conditions of the map | Buildings, stock, owner, faction, troops and heroes for hire |
| Hero | Stats, skills, spells, specialty, artifacts, army, place, movement, mana | All of these, travel, service, a fight |
| Piece | An artifact that a hero wears or carries | Wear, stow, pass on, remove |
| Object | Kind, owner, contents by one set of names, guards, dwelling, bank | Contents, owner, replacement, a band's temper and way |
| Square | Terrain, magic, what covers it | A new object, a gate |
| Army, Troop | The seven places | Add, set, move, turn into another creature |
| Creature, Artifact, Skill, Spell | A row of the game's tables | Growth, health, price, quality and bans, saved with the game |
| Battle | Sides, heroes, field, round, targets of a spell | Obstacles, summons, spells, pictures, a rematch |
| Stack | Creature, count, numbers, effects, orders | All of these, damage, healing, blows, shape |
| UI, Window, Button, Item | | Messages, questions, lists, windows and buttons of a rule |

* A property has the same name on every handle: `id` is the number that
  a saved field belongs to, for a player the `color`. `square` is where the
  thing is, `x`, `y` and `z` its place in numbers. `owner` is a player.
* A count by a number is a `query`, such as `town:recruits(dwelling)`, and
  its command has `set` before it.
* There is one member for one thing. Before adding one, look for it on the
  other handles too: `player:sees(square)` answers what
  `square:seen(player)` would.
* C++ takes the numbers of a choice from the generated `era_choices.h`. An
  enum of the game's own has them as its values, so a choice that changes
  cannot leave a wrong number behind.

## What does not become a hook

- **Content tables.** Creature rows, bank levels, hero start data and similar
  tables are read from the feature definitions.
- **Engine features.** The developer tools, the map generator's windows and
  the interface options stay C++ behind a switch. [switches.tsv](switches.tsv)
  lists every switch and tells which of them still hide a mechanic.

## What is left

[engine.tsv](engine.tsv) has a row for each file `src/Game/era*.cpp`. It says
what the file is, judged by its content and not by its name:

| Kind | Files | Lines | What it is |
| --- | --- | --- | --- |
| general | 72 | 25,957 | The hooks, the members of the handles, saved fields, limits |
| feature | 54 | 22,107 | Windows, help, translation, the map generator, developer tools |
| mechanic | 9 | 2,851 | Gameplay that by [PORTING.md](PORTING.md) should be a rule |

The rows of `era_sites.cpp` and `era_repairs.cpp` name small pieces of gameplay
in files of another kind. A change that adds, moves or removes code of these
files updates the rows and this table.

1. The files of kind `mechanic`. Their rows name the hook or the member that
   each one waits for.
2. The calls from engine files into `Era::`, which the hook points replace.

No event of [port.tsv](port.tsv) and no switch of [switches.tsv](switches.tsv)
is open any more. Progress is measured by what is left. Feature counts say
nothing about it.
