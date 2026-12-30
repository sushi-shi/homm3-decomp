--!strict
-- What the contracts with the rogues of the Adventure Cave do to their
-- victims overnight. The rogues sign them in cave_rogues.
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")

local game, ui, words = W.game, W.ui, T.adventure_cave
-- The hero who pays for an ambush plus one, the artifact that a thief took,
-- and the square of a lost mine plus one. 0 for none.
local buyer, stolen = State.hero("adventure_cave.buyer") :: State.Saved<W.Hero, C.Saved>,
    State.hero("adventure_cave.stolen") :: State.Saved<W.Hero, C.Item>
local robbed = State.player("adventure_cave.robbed") :: State.Saved<W.Player, C.Saved>

local function ambush(hero: W.Hero)
    local payer = game:hero(buyer:get(hero) - 1)
    -- The battle may be fought again, but the order holds only once.
    buyer:set(hero, C.saved.none)
    ui:message(words.ambush({customer = if payer then payer.name else "", hero = hero.name}))
    hero:fight(C.creature.rogue, 210)
end

local function theft(hero: W.Hero)
    local artifact = stolen:get(hero)
    stolen:set(hero, C.saved.none)
    ui:message(words.theft({artifact = G.name("artifact", artifact), hero = hero.name}), {C.picture.artifact, artifact})
end

local function morning(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if not player then return end
    for _, hero in ipairs(player.allHeroes) do
        if hero.owner == player and buyer:on(hero) then ambush(hero) end
        if hero.owner == player and stolen:on(hero) then theft(hero) end
    end
    if not robbed:on(player) then return end
    local at = robbed:get(player) - 1
    robbed:set(player, C.saved.none)
    ui:message(words.mineSeized())
    local mine = game:square(at % 256, at // 256 % 256, at // 65536)
    if mine then ui:look(mine, 0) end
end

return table.freeze({morning = morning})
