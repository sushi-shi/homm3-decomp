--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local State = require("../api/state")
local W = require("../api/world")
local words = require("../api/text").obelisk_runes

local flight, waterWalk, lastMapSpell = C.spell.flight, C.spell.waterWalk, C.spell.portal
-- The spell of each rune, 0 for a bare obelisk.
local rune = State.object("obelisk_runes.spell") :: State.Saved<W.Object, C.Spell>

local function carve(_: E.MapPrepared, _: E.MapPreparedResult)
    local spells: {number} = {}
    for id = C.spell.skuttleBoat, lastMapSpell do
        local one = W.game:spell(id)
        if one and one.sold then table.insert(spells, id) end
    end
    if #spells == 0 then return end
    for _, stone in ipairs(W.game:objects(C.object.obelisk)) do rune:set(stone, spells[1 + G.roll(0, #spells - 1)]) end
end

-- The rune comes after the puzzle.
local function read(e: E.Visited, _: E.VisitedResult)
    local hero, stone = e.hero, e.object
    if not hero or not stone or stone.site ~= C.object.obelisk then return end
    local spell = rune:get(stone)
    if spell == C.spell.summonBoat then return end
    if e.human then
        if W.ui:ask(words.cast({spell = G.name("spell", spell)}), {C.picture.spell, spell}) then hero:cast(spell) end
    elseif spell == flight or spell == waterWalk then
        hero:cast(spell)
    else
        -- The computer has no use for the others and takes their power.
        hero.mana = math.min(32767, hero.mana + 10)
    end
end

-- Whoever has seen the puzzle there knows the rune.
local function inspect(e: E.Looking, r: E.LookingResult)
    local stone, player = e.object, e.player
    if not e.popup or not stone or not player or stone.site ~= C.object.obelisk or not stone:known(player) then return end
    local spell = rune:get(stone)
    if spell == C.spell.summonBoat then return end
    r.text = words.rune({hint = e.text, spell = G.name("spell", spell)})
    r.pictures[0].kind, r.pictures[0].number = C.picture.spell, spell
end

return table.freeze({carve = carve, read = read, inspect = inspect})
