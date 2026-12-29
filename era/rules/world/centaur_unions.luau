--!strict
local E = require("../api/events")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")

local elf, captain, centaur = C.creature.grandElf, C.creature.centaurCaptain, C.creature.sylvanCentaur
local pictures = C.picture

-- They start without experience. A stack that carries banners keeps both.
local function change(army: W.Army, troop: W.Troop, count: number)
    if troop.free then army:set(troop.slot, centaur, count) else troop:become(centaur) end
end

-- A click with Ctrl on Grand Elves or Centaur Captains in the hero window.
-- Every pair becomes one Sylvan Centaur. If the clicked stack has creatures
-- to spare, all its partners turn into centaurs where they stand, else the
-- stack itself does.
local function unite(e: E.Clicked, r: E.ClickedResult)
    local hero = e.hero
    local army, owner = if hero then hero.army else nil, if hero then hero.owner else nil
    if not army or not owner or not owner.present or not W.game:creature(centaur) then return end
    local chosen: W.Troop?, partners: {W.Troop} = nil, {}
    for _, troop in ipairs(army.troops) do
        if troop.slot == e.slot + 1 then chosen = troop end
    end
    if not chosen or chosen.creature ~= elf and chosen.creature ~= captain then return end
    local other = if chosen.creature == elf then captain else elf
    local pairs = 0
    for _, troop in ipairs(army.troops) do
        if troop.creature == other then
            table.insert(partners, troop)
            -- Nobody else could carry the banners of a stack that is gone.
            if not troop.free and pairs + troop.count <= chosen.count then return end
            pairs = math.min(chosen.count, pairs + troop.count)
        end
    end
    if pairs == 0 then return end
    if not W.ui:ask(T.sylvan_centaurs.unite(), {
        pictures.creature, captain, pictures.creature, elf, pictures.creature, centaur,
    }) then return end
    r.handled = true
    if pairs < chosen.count then
        chosen.count -= pairs
        for _, troop in ipairs(partners) do change(army, troop, troop.count) end
    else
        local left = pairs
        for _, troop in ipairs(partners) do
            local used = math.min(left, troop.count)
            left -= used
            troop.count -= used
        end
        change(army, chosen, pairs)
    end
    W.ui:refresh()
end

-- The computer's Grand Elves need no partner. Heroes without an owner are
-- changed as well.
local function morning(_: E.TurnStarted, _r: E.TurnStartedResult)
    if not W.game:creature(centaur) then return end
    for _, hero in ipairs(W.game.heroes) do
        local owner, army = hero.owner, hero.army
        if owner and owner.human or not army then continue end
        for _, troop in ipairs(army.troops) do
            if troop.creature == elf then troop:become(centaur) end
        end
    end
end

return table.freeze({unite = unite, morning = morning})
