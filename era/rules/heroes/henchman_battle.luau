--!strict
-- The Henchman on the battlefield. It stands in front of the troops of its
-- hero and belongs to no place of the army.
--
--      attacker           defender
--     |  . 20            30 .  |     the second row, in front of the first
--     |                31 30   |     stack. Behind walls a wide one has its
--                                    front on 30
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")
local Ranks = require("../battle/stack_ranks")
local Talents = require("../battle/talent_numbers")
local Training = require("../battle/troop_training")
local Growth = require("./henchman_growth")
local Henchmen = require("./henchmen")
local Recruitment = require("./henchman_recruitment")
local Roster = require("./companion_roster")
local game, ui = W.game, W.ui

type Henchman = Henchmen.Henchman
-- What its spells deal in addition, and how often a Santa Gremlin brings its
-- friends, see talent_actions.luau.
local magic, guards = State.stack("henchman.magic"), State.stack("henchmen.guards")
-- What became of it, and the experience of the hero when the battle began.
local fate, before = State.hero("henchman.fate") :: State.Saved<W.Hero, Roster.Outcome>,
    State.hero("henchman.heroExperience")
-- A Henchman may attract one dead soul.
local most = 2

-- In a creature bank the third stack of the guards holds the second hex, and
-- the attacker starts in the middle.
local function place(battle: W.Battle, side: C.Side, wide: boolean): C.Hex
    if side == C.side.defender then return if battle.fort > C.fort.none and wide then 31 else 30 end
    local other = battle:at(2)
    return if other and other.side == C.side.defender then 25 else 20
end

-- More Tactics than the enemy hero make it faster if nobody arranges troops.
local function tactics(battle: W.Battle, side: C.Side, hero: W.Hero): number
    if not G.enabled("forced_march") then return 0 end
    local enemy = battle:hero(1 - side)
    return hero:skill(C.skill.battleTactics) - (if enemy then enemy:skill(C.skill.battleTactics) else C.mastery.none)
end

local function outfit(stack: W.Stack, h: Henchman, n: Growth.Numbers)
    local low, high = stack.minDamage + n.low, stack.maxDamage + n.high
    stack.attack += n.attack
    stack.defense += n.defense
    stack.maxDamage = high
    stack.minDamage = low
    stack.speed += n.speed
    stack.health += n.health
    if n.casts > 0 then stack.casts += n.casts end
    magic:set(stack, n.magic)
    guards:set(stack, n.guards)
    -- Disguise does nothing in a battle. It colors the number of the stack.
    stack:affect(C.spell.disguise, 1000, C.mastery.none)
    Ranks.join(stack, n.training, if Henchmen.rates().ranks then h.order else Training.order.none)
    Talents.abilities(stack)
end

local function deploy(e: E.BattleSetup, _: E.BattleSetupResult)
    local battle = e.battle
    for side: C.Side = C.side.attacker, C.side.defender do
        Henchmen.post:set(side, C.saved.none)
        local hero = battle:hero(side)
        local h, owner = Henchmen.of(hero), if hero then hero.owner else nil
        if not hero or not h or not owner then continue end
        if not owner.human then Recruitment.appoint(battle, side, hero, h) end
        local kind = if h.status == "active" then game:creature(h.unit) else nil
        local n = if kind then Growth.measure(hero, h, tactics(battle, side, hero)) else nil
        if not kind or not n then continue end
        local stack = battle:summon(side, h.unit, 1, place(battle, side, kind:is(C.trait.doubleWide)))
        if not stack then continue end
        Henchmen.post:set(side, stack.id)
        before:set(hero, hero.experience)
        outfit(stack, h, n)
    end
end

local function limit(e: E.Ordered, _: E.OrderedResult)
    for side = C.side.attacker, C.side.defender do
        local stack = Henchmen.stack(e.battle, side)
        if not stack or stack.count <= most then continue end
        stack.count = most
        stack.wound = 0
    end
end

local function cast(e: E.Damaging, r: E.DamagingResult)
    if e.source and magic:on(e.source) then r.amount += magic:get(e.source) end
end

-- ------------------------------------------------ what the player sees

-- The hero whose Henchman stands on a hex, with the record.
local function serving(hex: C.Hex): (W.Hero?, Henchman?)
    local battle = game.battle
    local stack = if battle then battle:at(hex) else nil
    local hero = if stack and Henchmen.leads(stack) then stack.owner else nil
    return hero, Henchmen.of(hero)
end

local function hint(e: E.Describing, r: E.DescribingResult)
    local hero, h = serving(e.slot)
    local n = if hero and h and h.unit >= C.creature.first then Growth.measure(hero, h, 0) else nil
    if n then r.text ..= " " .. T.henchmen.hint({level = n.level}) end
end

-- The right button shows the creature, with Ctrl its sheet.
local function examine(e: E.Clicked, r: E.ClickedResult)
    local hero, h = serving(e.slot)
    if not hero or not h or h.unit < C.creature.first then return end
    r.handled = true
    ui:message(Growth.sheet(hero, h, false), {C.picture.monster, h.unit})
end

-- ------------------------------------------------------- after a battle

-- The survivors still stand. If the battle is fought again this is undone.
local function decide(e: E.BattleEnded, _: E.BattleEndedResult)
    for side = C.side.attacker, C.side.defender do
        local stack, hero = Henchmen.stack(e.battle, side), e.battle:hero(side)
        if stack and hero then fate:set(hero, if stack.alive then Roster.outcome.stood else Roster.outcome.fell) end
    end
end

-- Both heroes come here, also one who has fled or fallen.
local function settle(e: E.HeroFought, _: E.HeroFoughtResult)
    local hero = e.hero
    local last = if hero.guest then Roster.outcome.none else fate:get(hero)
    if last == Roster.outcome.none then return end
    fate:set(hero, Roster.outcome.none)
    local h = Henchmen.of(hero)
    if not h or h.status ~= "active" then return end
    if last == Roster.outcome.stood then
        Growth.learn(hero, h, math.max(0, hero.experience - before:get(hero)), e.player ~= nil and e.player.human)
    else
        h.status = "dead"
        if Henchmen.rates().ranks then h.training = 0 end
    end
    Henchmen.save(hero, h)
end

return table.freeze({
    deploy = deploy, limit = limit, cast = cast, hint = hint, examine = examine, decide = decide, settle = settle,
})
