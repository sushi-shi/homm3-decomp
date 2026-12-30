--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")

local function creature(_: E.Configuring, _r: E.ConfiguringResult)
    local dragon = W.game:creature(C.creature.darknessDragon)
    if dragon then dragon:grant(C.trait.returns, true) end
end

-- Several tents heal together. Medicine works out the whole range itself.
local function tents(e: E.HeroNumber, r: E.HeroNumberResult)
    if e.amount > 1 and not G.enabled("medicine") then
        r.value = math.min(1000000, r.value * e.amount)
    end
end

local function auras(_: E.Configuring, _r: E.ConfiguringResult)
    local rules = W.game.rules
    rules:aura(C.creature.supremeArchangel, "morale", 1)
    rules:aura(C.creature.hellBaron, "enemyLuck", 1)
end

local function rematch(e: E.BattleEnded, _r: E.BattleEndedResult)
    e.battle:offerRematch()
end

-- Two people always fight by hand.
local function opening(e: E.Engaging, r: E.EngagingResult)
    if e.people > 0 then r.mode = if e.tutorial or e.people == 2 then "manual" else e.preference end
end

local mine, fireWall, chainLightning = 11, 13, 19
local cure, resurrection, animate, sacrifice = 37, 38, 39, 40
local hypnotize, teleport, obstacle, summon = 60, 63, 64, 66

-- Apply the guild change before any replacement spell sheet.
local function guild(e: E.SpellDefinition, r: E.SpellDefinitionResult)
    if not e.source and e.id == resurrection then r.probability[4] = 0 end -- Necropolis
end

local function captions(e: E.SpellDefinition, r: E.SpellDefinitionResult)
    local id = e.id
    if e.source or id >= 70 then return end
    local caption = r.caption
    -- Direct bolts, Fireball, Inferno, Meteor Shower and Titan's Lightning Bolt.
    if (id >= 15 and id <= 19) or (id >= 21 and id <= 23) or id == 57 then
        caption.aim = "damage"
    elseif id == cure then
        caption.aim = "cure"
    elseif id == resurrection then
        caption.aim = "revive"
    elseif id == animate then
        caption.aim = "animate"
    elseif id == sacrifice then
        caption.aim = "sacrifice"
    elseif id == teleport then
        caption.aim = "teleport"
    elseif id == obstacle then
        caption.aim = "obstacle"
    else
        caption.aim = "plain"
    end

    if G.enabled("advanced_classes") then
        caption.book = "stock"
    elseif id == mine then
        caption.book = "mine"
    elseif id == fireWall then
        caption.book = "damage"
    elseif id == chainLightning then
        caption.book = "chain"
    elseif id == cure then
        caption.book = "heal"
    elseif id == resurrection or id == animate then
        caption.book = "rise"
    elseif id == hypnotize then
        caption.book = "hypnotize"
    elseif id >= summon and not G.enabled("remagic") then
        caption.book = "summon"
    else
        caption.book = if r.damage then "damage" else "plain"
    end
end

return table.freeze({
    creature = creature, tents = tents, auras = auras, opening = opening, rematch = rematch,
    guild = guild, captions = captions,
})
