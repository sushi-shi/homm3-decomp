# Writing a landmark visit

Use [`onAdventureUse`](README.md#adventure-visits) for one offer with a
fixed set of outcomes. Use `onVisit` when the next decision depends on
an earlier answer, purchase, search or battle. For example, the
[School of Wizardry](scripts/wog_school_of_wizardry.luau) can sell a
spellbook and then let the visitor copy several scrolls. A visitor who
declines the next spell keeps the book.

## Ask for a price, then settle once

The [private test pack](tests/extensions/landmark_order) uses an invented
bridge on a Pyramid tile with subtype 91. Its test places the tile. Naming
a subtype in `onLandmark` does not add a map object or supply its art.
This example offers a 15-gold passage once per hero per day.

```luau
--!strict
local api = require("./api")
local actions = require("./visit_actions")
local GOLD, TOLL = 6, 15

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 91 then r.name = "The toll bridge" end
end

local function cross(e: api.Visit, r: api.VisitResult)
    if e.personal[0] == e.day or e.wallet.resources[GOLD] < TOLL then
        r.reply, r.seen = "refuse", true
        return
    end
    if e.human and e.phase == 0 then
        actions.ask(r, 1, "Pay 15 gold to gain 100 movement points?")
        actions.key(r, 1, 40)
        return
    end
    if e.human and (e.choice ~= 1 or actions.selected(e) ~= 40) then
        r.reply = "cancel"
        return
    end
    r.payment.change[GOLD] = -TOLL
    r.movement = e.movement + 100
    r.personal[0] = e.day
end

return {onLandmark=register, onVisit=actions.site(91, cross)}
```

`actions.site` passes unrelated sites to the next listener and claims
this one. Once a listener claims an offer, it owns all answers. A later
`pass` is an error. `refuse` may mark a Pyramid as seen. `cancel` stops
the sequence. Neither commits a draft payment or closes the site.

`ask` uses 1 for yes and 0 for no. Menus count rows from zero. Use
`actions.key` to attach a durable subject to a row, with its source slot
when applicable. `actions.selected` returns that subject even if filtering
moves it. A confirmation with no new key preserves the last selection.

## Continue after an award

The [School](scripts/wog_school_of_wizardry.luau) returns the selected
scroll and the spell it teaches in the same step. The next step reads
the new balance, spellbook and inventory.

```luau
r.tear.slot, r.tear.worn = source.slot, source.worn
r.spell = spell
r.payment.change[GOLD] = -price
r.memo[0] = spell + 1
actions.again(r, 13)
```

Write wallet changes as signed amounts. Supply the final value for movement
or mana. Return `again` to commit these changes and continue. The default
`finish` commits and ends the visit. Keep pending choices in `memo`. Saved
`state` belongs to the tile, while `personal` follows the hero across all
landmarks of that subtype. Coordinate use of these shared fields with
other scripts targeting the same site.

Only ask questions of human visitors. A computer makes its choice in the
visit handler. For route planning, share the eligibility and pricing code
with a read-only `onAdventureQuery` handler as the
[two schools](scripts/academies.luau) do. An estimate must consume no
draws. If a battle or question changes the visitor, owner, day or entrance,
the host stops that offer. Recheck each quoted subject and price against
the new snapshot before accepting it.
