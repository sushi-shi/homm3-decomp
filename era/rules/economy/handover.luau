--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local State = require("../api/state")
local W = require("../api/world")
local Divine = require("../world/divine_dwellings")

-- Who gave a town away, one bit per color. A giver who takes it back is no
-- conqueror. The memory lasts until somebody takes the town by force.
local givers = State.town("transfer_owner.givers")

local function returned(town: W.Town, player: W.Player): boolean
    return bit32.btest(givers:get(town), bit32.lshift(1, player.color))
end

local function captured(e: E.TownCaptured, _: E.TownCapturedResult)
    if e.town and not e.gift then givers:set(e.town, 0) end
end

local kind = C.object
local dwelling: {[C.Object]: boolean} = {[kind.creatureGenerator1] = true, [kind.creatureGenerator4] = true}
local movable: {[C.Object]: boolean} = {
    [kind.town] = true, [kind.mine] = true, [kind.lighthouse] = true, [kind.garrison] = true, [kind.garrison2] = true,
    [kind.creatureGenerator1] = true, [kind.creatureGenerator4] = true,
    -- Harvest Sites. Without that option they fly no flag.
    [kind.mysticalGarden] = true, [kind.waterWheel] = true, [kind.windmill] = true, [kind.warehouse] = true,
}

-- The heroes of a town go with it.
local function giveTown(town: W.Town, giver: W.Player, heir: W.Player?)
    local words, ui = T.transfer_owner, W.ui
    local heroes: {string} = {}
    if town.garrison then table.insert(heroes, words.garrison({hero = town.garrison.name})) end
    if town.visitor then table.insert(heroes, words.visitor({hero = town.visitor.name})) end
    local list = table.concat(heroes, "\n")
    local question = if heir then words.confirmGift({player = heir.name}) .. (if list ~= "" then "\n" .. list else "")
        elseif list ~= "" then words.confirmRelease({heroes = list}) else words.releaseEmpty()
    if not ui:ask(question) or town.owner ~= giver then return end
    if town:transfer(heir) then
        givers:set(town, bit32.bor(givers:get(town), bit32.lshift(1, giver.color)))
    else
        ui:message(words.noRoom())
    end
end

-- What the owner of a dwelling can do with it.
export type Parting = number
local parting = table.freeze({give = 1, divest = 2})

local function click(e: E.Clicked, r: E.ClickedResult)
    local player, place = e.player, e.object
    if not e.shift or e.right or not player or not place then return end
    if not movable[place.site] or place.owner ~= player then return end
    r.handled = true
    local words, ui, town = T.transfer_owner, W.ui, place.town
    if town and (town.decisive or (town.garrison and town.garrison.decisive) or (town.visitor and town.visitor.decisive)) then
        ui:message(words.objective())
        return
    elseif Divine.holds(place) then
        ui:message(words.pledged(), {C.picture.monster, place:unit(0)})
        return
    end
    if dwelling[place.site] and G.enabled("divest_dwellings") then
        local choice: Parting? = ui:pick(words.dwelling(), {words.give(), words.divest()})
        if choice ~= parting.give then
            -- The game's own way to leave a dwelling follows on this click.
            r.handled = choice ~= parting.divest
            return
        end
    end
    local others: {C.Color} = {}
    for _, other in ipairs(W.game.players) do
        if other ~= player then table.insert(others, other.color) end
    end
    local color = ui:flag(words.chooseOwner(), words.release(), others)
    if not color or place.owner ~= player then return end
    local heir = if color >= C.color.first then W.game:player(color) else nil
    if town then giveTown(town, player, heir) else place:claim(heir) end
end

return table.freeze({parting = parting, click = click, captured = captured, returned = returned})
