--!strict
--@script 30
--@option 202
-- WoG 202. A hero with Eagle Eye may stop a helpful spell of the other side.
-- The three artifacts together add a further 20 points.
local api = require("./api")
local say = require("./text_wog_30").say

local function chance(e: api.CounterSpell, side: number): number
    if e.ranks[side] == 0 then return 0 end
    local n = 10*e.ranks[side]
    if e.bird[side] then n += 5 end
    if e.watchman[side] then n += 10 end
    if e.emblem[side] then n += 15 end
    if e.bird[side] and e.watchman[side] and e.emblem[side] then n += 20 end
    return n
end

local function counter(e: api.CounterSpell, r: api.CounterSpellResult)
    local chances = {[0]=chance(e, 0), chance(e, 1)}
    if chances[0] == 0 and chances[1] == 0 then return end
    -- The original also draws when only the caster's own hero knows the skill.
    r.cancel = api.draw(0, 99) < chances[1-e.caster]
    if r.cancel then r.log = say("wog.202.battleLog", {hero=e.hero, victim=e.victim}) end
end
local function setup(_: api.FactionSetup, r: api.FactionSetupResult)
    r.options.eagle = true
end

return {onFactionSetup=setup, onCounterSpell=counter}
