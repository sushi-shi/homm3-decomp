--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")

local function banner(e: E.MapOptions, r: E.MapOptionsResult)
    local item = C.item.warlordsBanner
    if e.trained and r.artifacts[item] < 0 then r.artifacts[item] = 0 end
end

local function creature(e: E.Creature, r: E.CreatureResult)
    if e.id == C.creature.darknessDragon then r.returnAfterAttack = true end
end

local function magic(e: E.MonsterPerk, r: E.MonsterPerkResult)
    local unit, c = e.unit, C.creature
    if unit == c.diamondDragon or unit == c.darknessDragon then
        r.spellImmune = true
        r.massThreshold = 100
    elseif unit == c.emissaryOfWar or unit == c.emissaryOfPeace
        or unit == c.emissaryOfMana or unit == c.emissaryOfLore then
        r.spellImmune = true
    elseif unit == c.dracolich then
        r.innateResistance = 20
    elseif unit == c.soulEaterA or unit == c.soulEaterD then
        r.revivalTier = 5
    end
end

local function tents(e: E.FirstAid, r: E.FirstAidResult)
    -- Medicine quotes a complete healing range for the stack.
    if e.tents > 1 and not G.enabled("medicine") then
        r.maxHeal = math.min(1000000, r.maxHeal * e.tents)
    end
end

local function auras(e: E.Scenario, r: E.ScenarioResult)
    if not e.expanded then return end
    local angel = r.classic.auras[0]
    angel.unit = C.creature.supremeArchangel
    angel.kind = "morale"
    angel.amount = 1
    local baron = r.classic.auras[1]
    baron.unit = C.creature.hellBaron
    baron.kind = "enemyLuck"
    baron.amount = 1
end

local function opening(e: E.BattlePrepare, r: E.BattlePrepareResult)
    if e.stage ~= "opening" or not (e.leftHuman or e.rightHuman) then return end
    r.mode = if e.tutorial or (e.leftHuman and e.rightHuman) then "manual" else e.preference
end

local function results(e: E.BattleResult, r: E.BattleResultResult)
    if e.stage == "screen" and e.eligible then r.replay = "offer" end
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

    if (G.provider("careers") ~= nil) then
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

local function amount(n: number): string
    if n >= 10000000 then return tostring(n // 1000000) .. "M" end
    if n >= 10000 then return tostring(n // 1000) .. "k" end
    return tostring(n)
end

local function interval(low: number, high: number): string
    return if low == high then amount(low) else amount(low) .. "-" .. amount(high)
end

local function casualties(p: E.SpellPreview, damage: number): number
    if damage >= p.total then return p.count end
    return p.count - math.ceil((p.total - damage) / math.max(1, p.health))
end

local function preview(e: E.ScreenHint): {string}?
    local p = e.preview
    local lost = p.start - p.count
    local wounds = p.start * p.health - p.total
    -- Heal the top creature's wound before counting anyone raised.
    local raised = if p.low >= wounds then lost else math.ceil(math.max(0, p.low - p.wound) / math.max(1, p.health))
    if p.line == "book" then
        return {tostring(p.low)}
    elseif p.line == "hit" then
        return {e.name, p.unit, interval(p.low, p.high), interval(casualties(p, p.low), casualties(p, p.high))}
    elseif p.line == "rise" then
        return {e.name, p.unit, amount(p.low), amount(raised)}
    elseif p.line == "heal" then
        return {p.unit, amount(math.min(p.low, p.wound))}
    elseif p.line == "loss" then
        return {p.unit, amount(wounds), amount(lost)}
    elseif p.line == "sacrifice" then
        return {p.unit, amount(p.low), amount(wounds), amount(raised), amount(lost)}
    elseif p.line == "raise" then
        return {amount(p.low), p.unit}
    end
    return nil
end

local function hint(e: E.ScreenHint, r: E.ScreenHintResult)
    if e.kind ~= "spell" then return end
    local fields = preview(e)
    if not fields then return end
    -- Expand placeholders in the template only. Names may contain literal percent signs.
    local pattern = e.preview.pattern
    local index, at = 1, 1
    local message = ""
    while at <= #pattern do
        local first = string.find(pattern, "%", at, true)
        if not first then
            message ..= string.sub(pattern, at)
            break
        end
        message ..= string.sub(pattern, at, first - 1)
        local token = string.sub(pattern, first + 1, first + 1)
        if token == "s" or token == "d" or token == "i" then
            message ..= fields[index] or ""
            index += 1
            at = first + 2
        else
            message ..= "%"
            at = first + (if token == "%" then 2 else 1)
        end
    end
    if #message < 480 then r.message = message end
end

return table.freeze({
    banner = banner, creature = creature, magic = magic, tents = tents, auras = auras, opening = opening,
    results = results, guild = guild, captions = captions, hint = hint,
})
