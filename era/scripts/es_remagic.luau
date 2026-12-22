--!strict
-- ERA Scripts 726
local api = require("./api")
local data = require("./remagic_data")
local text = require("./english").es726

local function setup(_: api.Scenario, r: api.ScenarioResult)
    r.remagic = true
end

local function spell(e: api.Spell, r: api.SpellResult)
    local row = data.spells[e.id]
    r.level, r.schools, r.power = row.level, row.schools, row.power
    for i = 0, 3 do
        r.cost[i], r.effect[i], r.value[i] = row.cost[i], row.effect[i], row.value[i]
    end
    for i = 0, 8 do r.probability[i] = row.probability[i] end
    if e.id == 11 or e.id == 13 then r.damage = true end
    r.text = "remagic"
end

local function description(e: api.Description, r: api.DescriptionResult)
    if e.kind == "specialty" and e.ability == 3 and e.subject == 55 then r.text = text.slayerSpec end
end

local function hero(e: api.HeroSetup, r: api.HeroSetupResult)
    local h = data.heroes[e.id]
    if h then
        for i = 0, 3 do r.primary[i] = h.primary[i] end
        r.mana = h.mana
    end
end

local function cast(e: api.CastEffect, r: api.CastEffectResult)
    if e.spell == 9 then
        r.quantity = e.power * e.effect // 100
    elseif e.spell == 10 then
        r.quantity += if e.mastery == 0 then 4 else 6
    elseif e.spell == 12 and e.effect > 0 then
        r.quantity = math.min(127, e.factor + e.power // e.effect)
    elseif e.spell >= 66 and e.spell <= 69 and e.messengerHp > 0 then
        local total = e.power * e.factor + e.effect
        if e.orb then total = total * 3 // 2 end
        r.quantity = math.max(1, math.ceil(total / e.messengerHp))
        r.creature = e.messenger
    end
end

local function slayer(e: api.Damage, r: api.DamageResult)
    if e.indirect or e.slayer == 0 or e.unitHp == 0 or r.damage >= e.targetHp then return end
    local health = (e.targetHp - r.damage) % e.unitHp
    local percent = e.slayer + (if e.slayerSpecialist then 10 else 0)
    if health > 0 and health * 100 // e.unitHp <= percent then r.damage += health end
end

return { onScenario = setup, onDescription = description, onSpell = spell, onHeroSetup = hero, onCastEffect = cast, onDamage = slayer }
