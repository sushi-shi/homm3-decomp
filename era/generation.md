# Random maps and the scenario picker

A profile can change map rules before the first turn. Start with a copy of
your profile and a new random map. The original game and network games
skip these rules. Hot seat games use them.

## Limit Arenas per zone

Save this module as `arena_limit.luau` in a folder for additional scripts.
Use the [pack instructions](AUTHORING.md) to add that folder. Put
`arena_limit 2` in the copy of `era.cfg`. Open **Generation Settings**,
select the Learning page and check the Arena row.

```luau
--!strict
--@setting 2
--@range 0 32
--@option -
local api = require("./api")
local arena = require("./ids").object.arena

local function limit(e: api.GenerationRow, r: api.GenerationRowResult, setting: number)
    if e.kind ~= arena or e.variant ~= 0 then return end
    r.install = true
    r.values.zoneLimit = setting
    r.values.density = 60
end

return {onGenerationRow = limit}
```

The example supplies a default cap of two Arenas per zone and a draw
weight of 60. A weight describes a share of the current draw. The
generator still checks the value range, placement and zone. Setting
`arena_limit 0` keeps the module active and disables the Arena by
giving it a zero limit. Reset an existing row in the dialog if a
previous profile choice overrides this default.

The [engine rules](scripts/engine_generation.luau) use priority 300.
An ordinary handler runs later and reads the accumulated result.
Use `api.at` if you need a specific priority. Equal priorities use the
module number, then profile order. An invalid result discards all fields
from that listener. Look for its module and event in `era.log`.

## Choose a query

All indices refer to the game's zero-based IDs. See the [typed
SDK](scripts/api.luau) for the full input and result of each handler.
Queries have no access to the game or script random streams.

| Handler | Use it to change |
| --- | --- |
| `onGenerationProfile` | Common limits, special heroes, additional picture counts and excluded object types. A blocked type stays excluded even after preset and dice changes. |
| `onGenerationRow` | Type defaults at variant `-1`, then individual variants. A WoG object may appear in the dialog even when its script option keeps it off the map. |
| `onGenerationEdit` | The settings page and limits in modes `edit`, `generate` and `roll`. In roll mode the host previews seven private generator words and consumes five plus `extraRolls`. |
| `onGenerationHeroes` | The shared roster for generated maps and their previews. |
| `onGenerationSeat` | Legal towns and remembered town, hero and bonus for a player. |
| `onGenerationSelection` | Per-color hero lists and duplicate choices. A live selection wins over a remembered hero. Authored maps use their own restrictions. |
| `onGenerationSpells` | Scroll and Pandora's Box eligibility on dry and water maps. Level six is the travel scroll. Level seven excludes water travel from dry maps. |
| `onGenerationTemplate` | Object pictures, terrain and interaction masks used by generation, authored map templates and export. |
| `onGenerationRoster` | The game's 47 additional creatures and 21 additional single-creature dwellings. |
| `onGenerationDwelling` | Up to four residents and a portrait, after the [JSON overrides](README.md#adding-a-dwelling). |
| `onGenerationBank` | Four weighted guard and reward states. `configured` is false when building expansion defaults and true after overrides. |
| `onCreatureDefaults` | The tiers used by generation and the base traits seen by scenario handlers. Only the scenario uses ammunition and shooter changes. |
| `onGenerationOffer` | Dwelling prices after the main towns are placed. Index zero is neutral, then town IDs plus one. A price of `-1` excludes that alignment. |

## What survives a restart

Structural changes to the creature, dwelling and bank tables require a
restart. A language change alone updates their names. New objects need
available creatures and usable pictures. The game stores extra dwelling
and bank subtypes sparsely through ID 32767.

The selected profile supplies the map's rules. Generation Settings saves
changes to `RMG_CustomizeObjectsProperties.ini`. The selection checkbox
uses `MapSelection.ini` and restores player choices only on the first
random map setup in that window. Both files live in the active profile.
Profile changes release the previous generator and its cached lists.

Starting a generated map carries the selected scripts and raw options
into a new scenario runtime. A version 43 save restores the saved
selection, even when the menu now lists different scripts. Starting an
authored map or the next campaign chapter uses its own launch settings.

## Check a mod

The [generation properties](tests/pregame.py) cover limits, settings
rolls, hero masks, bank states and per-zone prices. The [private
extension test](tests/extensions/generation_order) changes Arena density
twice, reverses module order and rejects an invalid edit. Run the
[extension checks](README.md#test-additional-listeners-in-a-private-pack)
with `--only generation_order` to exercise the game and profile files.
