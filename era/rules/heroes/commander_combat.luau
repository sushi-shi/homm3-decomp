--!strict
local E = require("../api/events")
local G = require("../api/game")
local Traits = require("./commanders")

local talent, class = Traits.talent, Traits.class

-- A bank captain has ordinary talents and no hero. An officer trained in
-- Advanced Classes resolves blocking, healing and resistance in that career.
local function talents(bits: number, owned: boolean, enhanced: boolean, r: E.CommanderStatsResult)
    local classes = G.enabled("advanced_classes")
    local officer = owned and classes
    local function has(id: number): boolean
        return Traits.has(bits, id)
    end
    r.shots = 24
    r.spellRank = 2
    r.mixedSummons = enhanced or (not owned and G.enabled("enhanced_commanders"))
    r.penetration = if has(talent.pierce) then (if classes then 25 else 50) else 0
    r.fear = has(talent.fear)
    r.freeAttack = has(talent.freeAttack)
    r.counters = if has(talent.unlimited) then 1000 else 0
    r.adjacent = has(talent.adjacent)
    if has(talent.shield) then
        r.ward = if enhanced then "mirror" else "fireShield"
        r.wardRounds = 1000
        r.wardMastery = 3
    end
    r.intercept = owned and has(talent.block)
    r.block = if not officer and has(talent.block) then 30 else 0
    r.twice = has(talent.twice)
    r.paralyze = if has(talent.paralyze) then 50 else 0
    r.heal = owned and has(talent.regenerate)
    r.regeneration = not officer and has(talent.regenerate)
    r.absorb = if officer then 0 else r.resistance
    r.deathStare = has(talent.stare)
    r.poison = enhanced and r.deathStare
    r.charge = has(talent.charge)
    r.flight = has(talent.flight)
end

local intelligence = {125, 150, 200}
local function restore(e: E.CommanderAction, r: E.CommanderActionResult)
    if e.faction ~= class.guardian or e.hero < 0 or G.enabled("advanced_classes") then return end
    local lost = e.previous - e.mana
    if lost <= 0 then
        r.remember = true
        return
    end
    local capacity = e.knowledge * 10 * (intelligence[e.intelligence] or 100) // 100
    if e.mana >= capacity then return end
    local share = lost * (20 + (e.level + 1) * 5) // 100
    r.restore = math.min(capacity - e.mana, math.max(1, math.min(share, lost * 90 // 100)), 32767)
    r.remember = true
end

local function turn(e: E.CommanderAction, r: E.CommanderActionResult)
    if not G.enabled("enhanced_commanders") or G.enabled("advanced_classes") then return end
    -- This belongs to the individual stack, including its last spent charge.
    if e.faction == class.guardian then
        r.spell = 48 -- Prayer
    elseif e.faction == class.spirit then
        r.spell = 66
        r.through = 69 -- Summon a random elemental
    end
end

local function strike(e: E.CommanderAction, r: E.CommanderActionResult)
    local kills = (e.level + 1) // math.max(1, e.tier + 1)
    if not e.enhanced then
        if not e.paralyzed then r.kills = math.min(kills, e.count) end
    elseif not G.enabled("advanced_classes") then
        -- With Advanced Classes poison resolves after the action instead.
        if e.paralyzed or kills > 0 then r.poison = 50 end
        r.clearEffect = true
    end
end

local function react(e: E.CommanderAction, r: E.CommanderActionResult)
    if e.phase == "round" then
        restore(e, r)
    elseif e.phase == "turn" then
        turn(e, r)
    elseif e.phase == "strike" then
        strike(e, r)
    end
end

-- The engine still asks for these while it puts Commanders on the field.
local function rules(e: E.CommanderRules, r: E.CommanderRulesResult)
    r.enabled = true
    r.enhanced = Traits.enhanced()
    r.guards = true
    r.resurrect = r.enhanced
    r.maxLevel, r.maxRank, r.limit = Traits.maxLevel, Traits.maxRank, Traits.limit()
    r.starts = Traits.starts()
    if e.starting and r.starts then
        r.startingFaction = e.faction
        if r.enhanced then r.initialAbilities = Traits.innate(e.faction) end
    end
end

return table.freeze({ rules = rules, talents = talents, action = react, react = react })
