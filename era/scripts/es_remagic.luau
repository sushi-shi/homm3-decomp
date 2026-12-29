--!strict
--@option 726
-- ERA Scripts 726
local api = require("./api")
local data = require("./remagic_data")
local say = require("./text_es726").say
local spells = require("./ids").spell

local function setup(_: api.Scenario, r: api.ScenarioResult)
    r.remagic = true
end

local function spell(e: api.SpellDefinition, r: api.SpellDefinitionResult)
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
    if e.kind == "specialty" and e.ability == 3 and e.subject == 55 then r.text = say("es.726.slayerSpec") end
end

local function hero(e: api.HeroPreset, r: api.HeroPresetResult)
    local h = data.heroes[e.hero]
    if h then
        for i = 0, 3 do r.primary[i] = h.primary[i] end
        r.mana = h.mana
    end
end

-- Lines 337 and 349. The ordinary movement threshold still gates the cast.
local function travel(e: api.AdventureMagic, r: api.AdventureMagicResult)
    if e.purpose == "movement" and e.spell == spells.townPortal and e.human then
        r.movement = e.maxMobility * e.effect // 100
    end
end

local function quantity(cast: api.CastContext, r: {quantity: number, creature: number})
    local effect = cast.effect[cast.mastery]
    if cast.spell == spells.quicksand and cast.hero >= 0 then
        -- The free second set uses Advanced for any learned Earth Magic.
        local extra = if bit32.btest(cast.terrain, 8) then 3 elseif cast.schools[3] > 0 then 2 else 0
        r.quantity += cast.effect[extra]
    elseif cast.spell == spells.forceField and effect > 0 then
        r.quantity = math.min(127, cast.factor + cast.power // effect)
    elseif cast.spell >= spells.fireElemental and cast.spell <= spells.airElemental and cast.messengerHp > 0 then
        local total = cast.power * cast.factor + effect
        if cast.orb then total = total * 3 // 2 end
        -- Line 273 ends at the semicolon before F1. Round a positive
        -- quotient up for spare HP, then enforce the minimum on line 278.
        r.quantity = math.max(1, (total + cast.messengerHp - 1) // cast.messengerHp)
        r.creature = cast.messenger
    end
end

local function cast(e: api.BattleCast, r: api.BattleCastResult)
    if e.step == "quantity" then quantity(e.cast, r) end
end

local function estimate(e: api.BattleEstimate, r: api.BattleEstimateResult)
    if e.hit.step == "quantity" then quantity(e.cast, r) end
end

local function slayer(e: api.BattleDamage, r: api.BattleDamageResult)
    if e.hit.step ~= "impact" or e.hit.slayer <= 0 then return end
    local hit = e.hit.impact
    if hit.kind ~= "melee" and hit.kind ~= "shot" then return end
    local hp = hit.target.stack.health
    if hp <= 0 or r.damage >= hit.target.hp then return end
    local remaining = (hit.target.hp - r.damage) % hp
    local percent = e.hit.slayer + (if e.hit.caster.spellSpecialty == spells.slayer then 10 else 0)
    if remaining > 0 and remaining * 100 // hp <= percent then
        r.damage += remaining
        r.cue.message = say(if hit.source.stack.count == 1 then "es.726.slayer0" else "es.726.slayer1",
            {mon = hit.source.name})
        r.cue.sound, r.cue.effect, r.cue.delay = "SLAYER.wav", 28, 100
    end
end

return {
    onScenario = setup, onDescription = description, onSpellDefinition = spell, onHeroPreset = api.at(-726, hero),
    onAdventureMagic = api.at(726, travel), onBattleCast = api.at(726, cast), onBattleEstimate = api.at(726, estimate),
    onBattleDamage = api.at(-310, slayer),
}
