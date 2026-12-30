--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")
local Hex = require("../api/hex")
local N = require("../api/numbers")

-- Every skeleton on the map lies on an artifact.
local function burial(_: E.MapPrepared, _: E.MapPreparedResult)
    for _, grave in ipairs(W.game:objects(C.object.deadGuy)) do
        local roll = G.roll(1, 100)
        local quality = if roll <= 50 then C.quality.treasure
            elseif roll <= 85 then C.quality.minor else C.quality.major
        local id = W.game:drawArtifact(quality)
        local artifact = if id then W.game:artifact(id) else nil
        if artifact and artifact.quality == quality then grave.artifact = artifact.id end
    end
end

-- ------------------------------------------------------------ the guard

-- The artifact of the skeleton whose guard a hero fights, plus one.
local prize = State.hero("skeleton_artifacts.prize") :: State.Saved<W.Hero, C.Saved>
-- Marks the guard among the stacks of a battle.
local guard = State.stack("skeleton_artifacts.guard")
local warrior = C.creature.skeletonWarrior

type Powers = {read twice: boolean, read around: boolean, read text: string}

-- The better the prize, the more its guard can do.
local function powers(artifact: C.Item): Powers
    local item, text = W.game:artifact(artifact), T.skeleton_artifacts
    local quality: C.Quality = if item then item.quality else C.quality.special
    local twice, around = quality == C.quality.minor or quality == C.quality.major, quality == C.quality.major
    local list = text.powers()
    if twice then list ..= " " .. text.twice() end
    if around then list ..= " " .. text.area() end
    return {twice = twice, around = around, text = list}
end

-- The skeleton gives up its treasure only to a hero who beats the guard.
local function challenge(e: E.Visiting, r: E.VisitingResult)
    local hero, object, ui = e.hero, e.object, W.ui
    if not hero or not object or object.site ~= C.object.deadGuy or object.artifact < 0 then return end
    if not W.game:creature(warrior) then return end
    local artifact, text = object.artifact, T.skeleton_artifacts
    r.handled = true
    if hero.packRoom == 0 then
        if e.human then ui:message(text.full()) end
        return
    end
    if e.human and not ui:ask(text.challenge({powers = powers(artifact).text}),
        {C.picture.monster, N.crowd(warrior, 1), C.picture.artifact, artifact}) then return end
    prize:set(hero, artifact + 1)
    local won = hero:fight(warrior, 1)
    prize:set(hero, 0)
    r.handled = not won
end

local function sentinel(e: E.BattleSetup, _: E.BattleSetupResult)
    local battle, game = e.battle, W.game
    local hero = battle:hero(C.side.attacker)
    local artifact = if hero then prize:get(hero) - 1 else C.item.none
    local stack, plain = battle:stacks(C.side.defender)[1], game:creature(warrior)
    if artifact < 0 or not stack or not plain or stack.creature ~= warrior then return end
    local scale = G.measure("power", 100, {rank = game.day, level = game.difficulty, low = 100, high = 10000})
    local able = powers(artifact)
    guard:mark(stack, true)
    -- The guard's rank stays on top, but no home ground helps it.
    local ground = if stack.native then 1 else 0
    stack.attack += scale // 10 - plain.attack - ground
    stack.defense += scale // 10 - plain.defense - ground
    stack.speed += math.min(4 * scale // 100, 30) - plain.speed - ground
    stack.health += 3 * scale - plain.health
    stack.maxDamage += scale - plain.maxDamage
    stack.minDamage += scale // 2 - plain.minDamage
    stack.replies = 3 * scale // 100
    stack.casts = math.min(3 * scale // 100, 5)
    stack:mark(C.trait.freeAttack, true)
    stack:mark(C.trait.twoAttacks, able.twice)
    stack:mark(C.trait.multiHeaded, able.around)
    stack.powers ..= " " .. able.text
end

-- A free hex as near as possible, at most ten away.
local function near(battle: W.Battle, hex: number): number?
    for steps = 1, 10 do
        local choices: {number} = {}
        for _, other in ipairs(Hex.within(hex, steps)) do
            if Hex.distance(hex, other) == steps and battle:free(other) then table.insert(choices, other) end
        end
        if #choices > 0 then return choices[G.roll(1, #choices)] end
    end
    return nil
end

-- Before the guard acts, one skeleton rises for every five points of health
-- it has left. They can do what the guard can.
local function reinforce(e: E.StackTurn, _: E.StackTurnResult)
    local battle, stack = e.battle, e.stack
    if not guard:on(stack) or stack.casts <= 0 then return end
    local count = (stack.health - stack.wound) // 5
    local hex = if count > 0 then near(battle, stack.hex) else nil
    if not hex then return end
    local risen = battle:summon(stack.side, C.creature.skeleton, count, hex)
    if not risen then return end
    stack.casts -= 1
    for _, trait in ipairs({C.trait.freeAttack, C.trait.twoAttacks, C.trait.multiHeaded}) do
        if stack:is(trait) then risen:mark(trait, true) end
    end
    risen.powers = stack.powers
    if battle.quick then return end
    W.ui:log(T.skeleton_artifacts.reinforce())
    W.ui:sound("ANIMDEAD.82m")
    risen:show(C.effect.drainLife)
end

return table.freeze({ burial = burial, challenge = challenge, sentinel = sentinel, reinforce = reinforce })
