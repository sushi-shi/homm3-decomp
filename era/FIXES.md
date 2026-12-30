# Fixes of the original rules

ERA, the WoG scripts and the mods that this pack rebuilds have mistakes of
their own. The three presets keep them, so that a game plays as people know
it. The feature `original_fixes` repairs all mistakes in the tables below
together. It is off in every preset. Switch it on in the launcher or pack
with `--enable original_fixes`.

Two other kinds of mistakes are not listed here:

- Mistakes of Heroes III itself are repaired when the game is built with
  [`HOMM3_FIX_BUGS`](../docs/optional-fixes.md).
- Mistakes that this version alone has are repaired without a switch.

A fix belongs to the rule that it repairs, and does nothing when that rule
is off. [PORTING.md](PORTING.md#mistakes-of-the-original) says how to add
one. Changing the switch changes the rules, so a saved game needs the
setting it began with.

## Adventure map and towns

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Haunted house | Pull down all buildings of a town. When the ghosts have left the haunted house, [restore the town](rules/world/demolition.luau) with a right click on it. | The people ask you to get rid of the house and then demand 500 gold for it, and more if you pulled down other buildings that day. | They ask for no money. Experience, army and the limit of the day still count. |
| Mithril of an estate | Bring a hero with Expert Estates to level ten, or let the hero [order Mithril](rules/economy/estates.luau). | One point of Luck finds a bar on 18% of the days, two points on 27%. The original's text promises 10% for each point. The list of this version tells the real chance. | 10% a day for each point of Luck. |

## Screens and settings

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Muted messages | Save a game, mute a report under [Messages](rules/scenario/player_controls.luau) in the System Options and load the saved game. | The report is back until you open that window again. | The report stays muted, whatever the saved game says. |
