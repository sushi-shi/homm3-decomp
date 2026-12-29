--!strict
--@builtin
-- ERA System Options. The WoG yes/no prompt, when present, occurs
-- separately after the combat seed has been chosen.
local api = require("./api")
local creature = require("./ids").creature
local spell = require("./ids").spell

-- Spells Description 0x100010B0. Area attacks with no selected victim
-- such as Frost Ring and Death Ripple keep the ordinary cast message.
local hits = {
    [spell.magicArrow] = true, [spell.iceBolt] = true, [spell.lightningBolt] = true,
    [spell.implosion] = true, [spell.chainLightning] = true, [spell.fireball] = true,
    [spell.inferno] = true, [spell.meteorShower] = true, [spell.titansLightningBolt] = true,
}

local function captions(e: api.SpellDefinition, r: api.SpellDefinitionResult)
    local id = e.id
    if id > spell.airElemental then return end
    local c = r.caption
    if hits[id] then c.aim = "damage"
    elseif id == spell.cure then c.aim = "cure"
    elseif id == spell.resurrection then c.aim = "revive"
    elseif id == spell.animateDead then c.aim = "animate"
    elseif id == spell.sacrifice then c.aim = "sacrifice"
    elseif id == spell.teleport then c.aim = "teleport"
    elseif id == spell.removeObstacle then c.aim = "obstacle"
    else c.aim = "plain" end

    -- Advanced Classes restores the ordinary damage line at 0x59BFFD,
    -- including the specialty. ReMagic describes its own summons.
    if api.profile.advanced_classes ~= nil then c.book = "stock"
    elseif id == spell.landMine then c.book = "mine"
    elseif id == spell.fireWall then c.book = "damage"
    elseif id == spell.chainLightning then c.book = "chain"
    elseif id == spell.cure then c.book = "heal"
    elseif id == spell.resurrection or id == spell.animateDead then c.book = "rise"
    elseif id == spell.hypnotize then c.book = "hypnotize"
    elseif id >= spell.fireElemental and api.profile.es_remagic == nil then c.book = "summon"
    else c.book = if r.damage then "damage" else "plain" end
end

local function short(n: number): string
    if n >= 10000000 then return tostring(n // 1000000) .. "M" end
    if n >= 10000 then return tostring(n // 1000) .. "k" end
    return tostring(n)
end

local function interval(lo: number, hi: number): string
    return if lo == hi then short(lo) else short(lo) .. "-" .. short(hi)
end

local function losses(p: api.SpellPreview, damage: number): number
    if damage >= p.total then return p.count end
    return p.count - math.ceil((p.total - damage) / math.max(1, p.health))
end

-- A partial wound must be filled before any new member can return.
local function restored(p: api.SpellPreview): number
    if p.low >= p.start * p.health - p.total then return p.start - p.count end
    return math.max(0, math.ceil((p.low - p.wound) / math.max(1, p.health)))
end

-- SpDescr.txt uses printf fields. Expand a name containing % only once.
local function hint(e: api.ScreenHint, r: api.ScreenHintResult)
    if e.kind ~= "spell" then return end
    local p, fields = e.preview, {} :: {string}
    if p.line == "book" then fields = {tostring(p.low)}
    elseif p.line == "hit" then
        fields = {e.name, p.unit, interval(p.low, p.high), interval(losses(p, p.low), losses(p, p.high)), ""}
    elseif p.line == "rise" then fields = {e.name, p.unit, short(p.low), short(restored(p)), ""}
    elseif p.line == "heal" then fields = {p.unit, short(math.min(p.low, p.wound))}
    elseif p.line == "loss" then fields = {p.unit, short(p.start * p.health - p.total), short(p.start - p.count)}
    elseif p.line == "sacrifice" then
        fields = {p.unit, short(p.low), short(p.start * p.health - p.total), short(restored(p)), short(p.start - p.count)}
    elseif p.line == "raise" then fields = {short(p.low), p.unit}
    else return end
    local at = 0
    local message = string.gsub(p.pattern, "%%([%%sdi])", function(key: string): string
        if key == "%" then return "%" end
        at += 1
        return fields[at] or ""
    end)
    if #message < 480 then r.message = message end
end

-- WoG treats the Supreme Archangel as an Angel and the Hell Baron
-- as a Devil. GEM can replace these defaults and add further auras.
local function auras(e: api.Scenario, r: api.ScenarioResult)
    if not e.expanded then return end
    local a = r.classic.auras
    a[0].unit, a[0].kind, a[0].amount = creature.supremeArchangel, "morale", 1
    a[1].unit, a[1].kind, a[1].amount = creature.hellBaron, "enemyLuck", 1
end

local function opening(e: api.BattlePrepare, r: api.BattlePrepareResult)
    if e.stage ~= "opening" or not (e.leftHuman or e.rightHuman) then return end
    r.mode = if e.tutorial or (e.leftHuman and e.rightHuman) then "manual" else e.preference
end

-- A second local player can ask to play again on any attempt.
local function results(e: api.BattleResult, r: api.BattleResultResult)
    if e.stage == "screen" and e.eligible then r.replay = "offer" end
end

return {
    onScenario = api.at(1000, auras),
    onSpellDefinition = api.at(-500, captions),
    onScreenHint = api.at(-500, hint),
    onBattlePrepare = api.at(500, opening),
    onBattleResult = api.at(500, results),
}
