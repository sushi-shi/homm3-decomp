--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local State = require("../api/state")
local W = require("../api/world")

-- One assignment per artifact type for the entire map. A place on the body
-- records a separate loan whenever a copy is worn there.
local words = T.commander_gear
local I, wear = C.item, C.wear

-- The primary skills that a piece raises, one bit for each.
export type Raised = number
local raised = table.freeze({attack = 1, defense = 2, power = 4, knowledge = 8, powerAndKnowledge = 12, all = 15})

local pieces = {
    { id = I.axeOfSmashing, slot = wear.rightHand, primary = raised.attack,
        attribute = words.attack, effect = words.axe },
    { id = I.mithrilMail, slot = wear.torso, primary = raised.defense,
        attribute = words.defense, effect = words.mail },
    { id = I.swordOfSharpness, slot = wear.rightHand, primary = raised.attack,
        attribute = words.attack, effect = words.sword },
    { id = I.helmOfImmortality, slot = wear.head, primary = raised.defense,
        attribute = words.defense, effect = words.helm },
    { id = I.pendantOfSorcery, slot = wear.neck, primary = raised.power,
        attribute = words.power, effect = words.pendant },
    { id = I.bootsOfHaste, slot = wear.feet, primary = raised.knowledge,
        attribute = words.knowledge, effect = words.boots },
    { id = I.bowOfSeeking, slot = wear.leftHand, primary = raised.attack,
        attribute = words.attack, effect = words.bow },
    { id = I.dragonEyeRing, slot = wear.finger, primary = raised.powerAndKnowledge,
        attribute = words.powerAndKnowledge, effect = words.dragonEye },
    { id = I.hardenedShield, slot = wear.leftHand, primary = raised.defense,
        attribute = words.defense, effect = words.shield },
    { id = I.slavasRingOfPower, slot = wear.finger, primary = raised.all,
        attribute = words.allPrimarySkills, effect = words.ring },
}

type Piece = {id: C.Item, slot: C.Wear, primary: Raised, attribute: () -> string, effect: () -> string}

-- The bonus, zero for a piece that got none, and the skill plus one.
local function drawn(kind: string, i: number): State.Global
    return State.game("commander_gear." .. kind .. "." .. tostring(i))
end

-- The skill plus one that the hero owes to the artifact in a place, or
-- `C.saved.none`.
local function loan(place: C.Place): State.Saved<W.Hero>
    return State.hero("commander_gear.loan." .. tostring(place))
end

local function prepare(piece: Piece, value: number, lesson: C.Skill)
    local row = W.game:artifact(piece.id)
    if not row then return end
    row.kind = piece.slot
    if not row.banned then row.disabled = false end
    for stat = C.primary.attack, C.primary.knowledge do
        if bit32.btest(piece.primary, bit32.lshift(1, stat)) then row:strengthen(stat, value) end
    end
    local text = words.hero({ artifact = G.name("artifact", piece.id), bonus = value, stat = piece.attribute() })
    local topic = if lesson >= C.skill.first then W.game:skill(lesson) else nil
    if topic then text ..= " " .. words.skill({ skill = topic.name }) end
    row.description = text .. "\n\n" .. words.commander({ effect = piece.effect() })
end

local function draw(_: E.MapPrepared, _r: E.MapPreparedResult)
    local game = W.game
    if not game:artifact(I.axeOfSmashing) then return end
    local pool: {C.Skill} = {}
    for id = C.skill.first, C.skill.last do
        local topic = game:skill(id)
        local machine = id == C.skill.siegeBallistics or id == C.skill.battlefieldBallistics or id == C.skill.firstAid
        if topic and not topic.banned and not (machine and G.enabled("warfare")) then table.insert(pool, id) end
    end
    for i, piece in ipairs(pieces) do
        -- A map can leave fewer than ten skills. The other pieces only grant
        -- their primary bonus.
        local value, lesson = G.roll(1, 5), C.skill.none
        if #pool > 0 then
            local chosen = G.roll(0, #pool - 1) + 1
            lesson = pool[chosen]
            pool[chosen] = pool[#pool]
            table.remove(pool)
        end
        -- A part of a set cannot move to another place.
        local row = game:artifact(piece.id)
        if not row or ((row.set >= 0 or row.part >= 0) and row.kind ~= piece.slot) then continue end
        drawn("bonus", i):set(value)
        drawn("skill", i):set(lesson + 1)
        prepare(piece, value, lesson)
    end
end

local function restore(_: E.Ready, _r: E.ReadyResult)
    for i, piece in ipairs(pieces) do
        local value = drawn("bonus", i):get()
        if value > 0 then prepare(piece, value, drawn("skill", i):get() - 1) end
    end
end

-- Expert mastery is a lesson for good. Every other rank goes with the artifact.
local function lend(e: E.Equipped, _: E.EquippedResult)
    local hero = e.hero
    if hero.guest then return end
    local debt = loan(e.place)
    local skill = debt:get(hero) - 1
    if e.on then
        skill = C.skill.none
        for i, piece in ipairs(pieces) do
            if piece.id == e.artifact then skill = drawn("skill", i):get() - 1 end
        end
    end
    debt:set(hero, C.saved.none)
    if skill < C.skill.first then return end
    local rank = hero:skill(skill)
    if rank >= C.mastery.expert or (rank == C.mastery.none and not e.on) then return end
    if e.on and rank < C.mastery.advanced then debt:set(hero, skill + 1) end
    hero:setSkill(skill, if e.on then rank + 1 else rank - 1, true)
    W.ui:refresh()
end

return table.freeze({ draw = draw, restore = restore, lend = lend })
