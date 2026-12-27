# Events, quests and texts of maps

Heroes III has no script language. An event is a form with fixed fields: who, when, what is shown, what is given. The
[objects](../../scripts/homm3/clean/project/docs/formats/objects.md) and [maps](../../scripts/homm3/clean/project/docs/formats/maps.md)
pages of the reader guide have the bytes. This page has the text form of all places in which the maker of a map or
campaign says what happens, and what the game does with them.

## The text form

The texts of all maps and campaigns of Complete are in [maps](../../maps/README.md).

`homm3-oracle` writes the records as text and turns the text into the same bytes again:

    homm3-oracle texts Maps/Name.h3m > name.txt                    a map
    homm3-oracle --lod H3bitmap.lod texts Sandro.h3c > sandro.txt  a campaign in an archive
    homm3-oracle compile-texts name.txt New.h3m Maps/Name.h3m      the map with the records of the text
    homm3-oracle check-texts --map Maps --lod H3bitmap.lod         every record there and back
    homm3-oracle doubt-texts --map Maps --lod H3bitmap.lod         what the maps say without effect

A text has one block for each record. `at` says where its bytes lie: in which map of the file, from 0, and at which
offset of the unpacked map. `at campaign` is the header of a campaign. The rest is the record:

    # seer's hut at 25, 10, 0
    at 0 0x529e7
    seer
        wants resources 50 wood, 10000 gold
        last_day 27
        proposal "Shown at the first visit."
        progress "Shown until the hero has it all."
        completed "Asks whether to hand it over."
        reward artifact armageddons_blade

    at 0 0x6bbf5
    timed_events {
        event "Name in the editor" day 8 every 7 for red, blue humans computers
            gives 500 gold, -5 wood
            message "Shown with the gifts."
    }

- Blocks for some of the records are enough. The others stay as they are.
- The parts of a record have a fixed order, the one of the lists below. What is usual is left out: an amount of 0, an
  empty list, an empty text.
- `texts` leaves out objects of which the maker said nothing, such as an artifact without a message. `texts --all` has them
  too. That is how to find the offset of something that shall get a text.
- Creatures, artifacts, spells, skills, heroes, resources and players have the names of the game's own tables, in lower case,
  with `_` for blanks and without apostrophes. The second hero called Lord Haart is `lord_haart_150`. Whatever has no name
  is written as its number, and a number is allowed everywhere.
- A text stands between quotation marks. `\n`, `\r`, `\"` and `\\` are what they are in C, and `\xe4` is a byte. A map does
  not say its code page, so everything that is not plain ASCII is written as a byte.
- `#` begins a comment. A place is `at`, then the squares from the left and from the top, then 1 for underground.

### Records of a map

| record | parts |
|---|---|
| `victory` | `standard`, `artifact A`, `creatures N C`, `resource N R`, `upgrade HALL CASTLE at …`, `grail at …` or `grail anywhere`, `defeat_hero at …`, `capture_town at …`, `defeat_monster at …`, `all_dwellings`, `all_mines`, `transport A at …`, `all_monsters`, `survive DAYS`; then `or_standard`, `computers` |
| `loss` | `standard`, `town at …`, `hero at …`, `last_day N` |
| `rumours { … }` | `rumour "name in the editor" "text"` |
| `timed_events { … }` | `event "name in the editor" day N`, `every N`, `for PLAYERS`, `humans`, `computers`, `gives`, `message` |
| `town_events { … }` | the same, `builds BUILDINGS`, `grows N dwelling_1, …` |
| `biography` | `none` for the game's own, or a text; of heroes on the map, and of the 156 heroes of the game in the header |
| `event for PLAYERS` | `computers`, `once`, the parts of a box |
| `box` | `message`, `guards`, `experience`, `mana`, `morale`, `luck`, `gives`, `primary`, `skills`, `artifacts`, `spells`, `creatures` |
| `artifact`, `scroll SPELL`, `resource N` | `message`, `guards` |
| `monster N MOOD` | `never_flees`, `never_grows`, `identifier`, `message`, `gives`, `artifact` |
| `sign` | a text; also of bottles in the sea |
| `seer` | `wants`, `last_day`, `proposal`, `progress`, `completed`, `reward` |
| `quest_guard` | the same without `reward` |

A quest `wants` one of `level N`, `primary N SKILL, …`, `defeated_hero IDENTIFIER`, `defeated_monster IDENTIFIER`,
`artifacts`, `creatures`, `resources`, `hero`, `player`. A `reward` is `experience N`, `mana N`, `morale N`, `luck N`,
`resource N R`, `primary N SKILL`, `skill LEVEL SKILL`, `artifact`, `spell` or `creatures N C`.

`day` is the day of the game, one more than the stored one. `last_day` of a quest is the stored number, which is the last
day on which the quest can be done; see below. A message or guards are only there if the maker switched them on, so
`message ""` is not the same as no message. In maps of Restoration of Erathia, monsters have no `identifier`, a seer wants
one artifact and has no texts, and events are always for `humans`. `compile-texts` names the line of anything that the map
cannot have.

### Records of a campaign

`scenario`, or `scenario_of_many` in a campaign with more than eight regions, has `after` with the numbers of the maps to win
before, `colour`, `difficulty`, `region`, `prologue` and `epilogue` as `video N music N "text"`, `keeps` with what heroes
take along (`experience`, `primary_skills`, `secondary_skills`, `spells`, `artifacts`), the `creatures` and `artifacts` they
can take, and one of:

- `start PLAYER bonus { … }` with `spell`, `creatures`, `building`, `artifact`, `scroll`, `primary`, `skill` and `resource`;
- `start heroes_of_map { PLAYER MAP }`;
- `start hero { PLAYER HERO }`.

A bonus is `for` a hero, or for `strongest_hero` or `generated_hero`.

## Checked

On 25 December 2026, with Complete's 160 maps and the 28 campaigns in its two archives: 273 maps, 37,023,997 unpacked
bytes. Each record is read into its type, written as text, read from the text and written into the map again. Every map
comes back byte for byte. The packed bytes differ, because gzip packs in another way. The same holds for the 2,341 maps
(many of them the same) of the other editions at hand: Restoration of Erathia, Armageddon's Blade, The Shadow of Death and
Complete in several languages. Campaigns of the Heroes Chronicles have version 7, which Complete does not read either.

| record | in the 273 maps | with something in them |
|---|---:|---:|
| timed events, rumours, conditions of victory and loss | 273 each | |
| events on the map | 821 | 821 |
| signs and bottles | 528 | 508 |
| monsters | 20,975 | 519 |
| seers' huts | 414 | 409 |
| quest guards | 194 | 194 |
| events of towns | 2,250 | 191 |
| artifacts, scrolls and resources | 47,722 | 257 |
| Pandora's boxes | 75 | 75 |
| biographies | 2,415 | 57 |
| maps of campaigns | 113 | 113 |

No map has bytes in the reserved places, a flag other than 0 and 1, or a text longer than the game reads.

## What the game does otherwise than the map says

- **A quest ends one day early.** The editor stores its last day counted from 0 and the game compares it with a turn counted
  from 1 (`type_quest::deadline_expired`). Timed events also count from 0, and for them the game adds the day when it reads
  the map. A quest with the first day as its last is over before anybody can do it. No map of the game has a quest with a
  last day.
- **Some quests do not tell their last day.** A quest for resources never names it. Quests for artifacts and creatures name
  it at the first visit and leave it out of the reminder.
- **`or_standard` does nothing for four goals.** For an artifact, the Grail and a transport the game decides by itself: the
  standard victory counts unless one player is alone on the map, or the map is on a list of its campaigns. For a hero to
  beat it always counts. The editor does not offer the choice there and writes a fixed value.
- Three campaign maps get another goal than the one they say (`NewSMapHeader::Read`): the third of `festival`, the third of
  `fool` and the first of `fire`.
- The names of rumours and timed events are read and thrown away.
- A place in a condition is the square on which one enters. A town object lies two squares further right, a hero one.
  A hero who visits a town is on the entrance of the town.

## Doubts about the maps

`doubt-texts` lists what follows from the game's rules alone: events for nobody or after the last day of the map, messages
that no human player gets, quests for heroes and monsters that are not there, empty lists, levels that the map does not
allow, rewards without a quest and quests without a reward, conditions about places with nothing there. Whether an artifact
or a creature can be had is not looked at.

It has 90 lines for the 273 maps. 63 are messages for the computer, mostly "comp" or "Troops", and tell nothing new. A
doubt is a question, not a verdict. Two of the others are jokes of the maker, both in "Pandora's Box":

- Melpomene, the Muse of Tragedy, at 25, 10 takes 50 wood, 50 ore, 25 of each other resource and 10,000 gold, promises
  Armageddon's Blade, and gives nothing. A rumour of the map says that she "will try to trick you into giving her resources
  in return for a fictional sword", and an event west of her house warns of her.
- Thalia, the Muse of Comedy, at 102, 69 asks for level 30 and then laughs at whoever expects something for it.

The rest look like slips:

- Two seers take what they want without any text and give nothing: at 39, 68 in the first map of `Sandro.h3c` 12 griffins, at
  80, 35 in the second map of `fool.h3c` wood, mercury, ore and sulfur.
- "Back For Revenge": the event at 95, 54 with 20 gold dragons is for teal and pink. Only the computer can play them, and the
  event leaves the computer out.
- "Myth and Legend": the story of Hera, eight events of the town at 73, 57, is for blue, whom only the computer can play.
- `Evil1.h3c`, third map: the event "Ending", which tells that all is lost, comes on day 85. The map is lost when day 84 has
  passed, before the events of the day.
- `Secret.h3c`, third map: "Computer Resources" is for human players and for all colours but the only human one, so the
  computer never gets its daily resources. `Good1.h3c`, `Secret1.h3c`, `Final.h3c` and `fire.h3c` have the same in a town.
  In "Tovar's Fortress" such an event is for teal and pink, who are not on the map.
- `fool.h3c`, third map: the event at 94, 97 with 12,800 experience is for four colours that only the computer can play, and
  leaves the computer out.

No map has a quest for a hero or monster that is not on it, or a condition about a place with nothing there.
