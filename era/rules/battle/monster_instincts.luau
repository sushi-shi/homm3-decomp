--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("../api/numbers")
local c, spell = C.creature, C.spell

type Ward = {spell: number, rank: number}
local wards: {[number]: Ward} = {
    [c.firebird] = {spell = spell.fireShield, rank = 1},
    [c.phoenix] = {spell = spell.fireShield, rank = 1},
    [c.giant] = {spell = spell.protectAir, rank = 2},
    [c.titan] = {spell = spell.protectAir, rank = 2},
    [c.lordOfThunder] = {spell = spell.protectAir, rank = 2},
    [c.thunderbird] = {spell = spell.protectAir, rank = 2},
    [c.devil] = {spell = spell.protectFire, rank = 2},
    [c.archDevil] = {spell = spell.protectFire, rank = 2},
    [c.hellBaron] = {spell = spell.protectFire, rank = 2},
    [c.angel] = {spell = spell.protectWater, rank = 2},
    [c.archangel] = {spell = spell.protectWater, rank = 2},
    [c.supremeArchangel] = {spell = spell.protectWater, rank = 2},
    [c.behemoth] = {spell = spell.protectEarth, rank = 2},
    [c.ancientBehemoth] = {spell = spell.protectEarth, rank = 2},
    [c.ghostBehemoth] = {spell = spell.protectEarth, rank = 2},
    [c.battleDwarf] = {spell = spell.slayer, rank = 3},
    [c.champion] = {spell = spell.shield, rank = 1},
    [c.silverPegasus] = {spell = spell.airShield, rank = 1},
    [c.unicorn] = {spell = spell.magicMirror, rank = 1},
    [c.warUnicorn] = {spell = spell.magicMirror, rank = 1},
}

local function extraCounter(id: number): boolean
    return id == c.behemoth or id == c.ancientBehemoth or id == c.rustDragon or id == c.rogue or id == c.gorynych
end

local function longReach(id: number): boolean
    return id == c.devil or id == c.archDevil or id == c.hellBaron
end

local function perks(e: E.MonsterPerk, r: E.MonsterPerkResult)
    local ward = wards[e.unit]
    if ward then
        r.spell = ward.spell
        r.rank = ward.rank
        r.duration = 2
    end
    if e.unit == c.ghostBehemoth then
        r.counters = 2
    elseif extraCounter(e.unit) then
        r.counters = 1
    elseif longReach(e.unit) then
        r.reach = 30
        r.reachBelow = 30
    elseif e.unit == c.ghost then
        r.decay = true
    end
    if e.trained then
        if e.unit == c.ancientBehemoth or e.unit == c.ghostBehemoth then r.penetration = 40 end
        if e.unit == c.nomad then r.slowImmune = true end
    end
end

local function decay(e: E.TroopLoss, r: E.TroopLossResult)
    if e.unit == c.ghost and e.count > 100 then
        r.lost = e.count - G.measure("growth", e.count, {low = 1, high = e.count, creature = e.unit, quantity = e.count})
    end
end

local fire = table.freeze({spell.landMine, spell.fireWall, spell.fireball, spell.inferno, spell.armageddon, spell.fireShield})
local destructive = table.freeze({spell.iceBolt, spell.frostRing, spell.lightningBolt, spell.chainLightning,
    spell.titanBolt, spell.implosion, spell.meteorShower})

-- A vulnerability multiplies the damage that immunity and resistance left.
local function exposure(e: E.Damaging, r: E.DamagingResult)
    local target = e.target
    if e.spell < 0 or not target then return end
    local ghost = target.creature == c.ghost
    if not ghost and target.creature ~= c.mummy then return end
    if table.find(fire, e.spell) or (ghost and table.find(destructive, e.spell)) then
        r.amount = N.bounded(r.amount * G.measure("power", 100, {high = 1000}) // 100)
    end
end

-- Positive factors give spell power per attacker. Negative factors divide
-- the stack size. Spells without a factor use the duration for their rank.
type Reaction = {spell: number, chance: number, factor: number?, living: boolean?, hold: boolean?}
local blows: {[number]: Reaction} = {
    [c.walkingDead] = {spell = spell.disease, chance = 20, living = true},
    [c.redDragon] = {spell = spell.fireball, chance = 20, factor = 1, hold = true},
    [c.azureDragon] = {spell = spell.iceBolt, chance = 20, factor = 4, hold = true},
    [c.crystalDragon] = {spell = spell.magicArrow, chance = 20, factor = 6, hold = true},
    [c.giant] = {spell = spell.lightningBolt, chance = 20, factor = 1, hold = true},
    [c.blackDragon] = {spell = spell.acidBreath, chance = 20, hold = true},
    [c.wyvern] = {spell = spell.poison, chance = 20, living = true, hold = true},
    [c.boneDragon] = {spell = spell.sorrow, chance = 20, hold = true},
}
local shots: {[number]: Reaction} = {
    [c.beholder] = {spell = spell.weakness, chance = 10},
    [c.evilEye] = {spell = spell.weakness, chance = 20},
    [c.lizardman] = {spell = spell.disease, chance = 10, living = true},
    [c.lizardWarrior] = {spell = spell.disease, chance = 20, living = true},
    [c.arcticSharpshooter] = {spell = spell.dispelHelpful, chance = 100},
    [c.lavaSharpshooter] = {spell = spell.fireball, chance = 100, factor = -2},
}
local mummy: Reaction = {spell = spell.curse, chance = 100}

local function react(e: E.Instinct, r: E.InstinctResult, reaction: Reaction?)
    if not reaction or (reaction.living and not e.living) then return end
    if reaction.chance < 100 and G.roll(1, 100) > reaction.chance then return end
    local factor = reaction.factor or 0
    r.spell = reaction.spell
    r.rank = 1
    r.hold = reaction.hold == true
    r.by = if factor ~= 0 or reaction.spell == spell.acidBreath or reaction.spell == spell.dispelHelpful
        then "attacker" else "touch"
    if factor > 0 then
        r.power = N.bounded(e.count * factor)
    elseif factor < 0 then
        r.power = math.max(1, e.count // -factor)
    else
        r.power = G.measure("duration", 1, {rank = 1, low = 1, high = 255})
    end
    if e.unit == c.blackDragon then
        -- Acid needs to lower defense first. At zero defense the only
        -- remaining check before damage is spell resistance.
        r.watch = "defense"
        if e.defense <= 0 then r.by = "resist" end
        r.damage = N.bounded(e.count * 15)
    elseif e.unit == c.wyvern then
        r.damage = N.bounded(e.count * 10)
        r.effect = C.effect.deathRipple
    elseif e.unit == c.mummy then
        r.note = T.enhanced_monsters.curse()
    end
end

local elements = table.freeze({
    {base = c.airElemental, upgrade = c.stormElemental, boon = spell.haste, shield = spell.airShield},
    {base = c.fireElemental, upgrade = c.energyElemental, boon = spell.bloodlust, shield = spell.fireShield},
    {base = c.waterElemental, upgrade = c.iceElemental, boon = spell.bless, shield = spell.magicMirror},
    {base = c.earthElemental, upgrade = c.magmaElemental, boon = spell.stoneSkin, shield = spell.shield},
})

local function activate(e: E.Instinct, r: E.InstinctResult)
    if (e.unit == c.hydra or e.unit == c.chaosHydra) and e.wounds > 0 and N.succeeds(G.measure("chance", 0)) then
        r.heal = G.measure("health", 10, {creature = e.unit, quantity = e.count, high = math.min(1000, e.wounds)})
        r.note = T.enhanced_monsters.healed({health = r.heal})
    elseif e.unit == c.troll and e.count < e.initial then
        r.revive = 1
        r.wound = G.roll(1, 30)
    else
        for _, element in ipairs(elements) do
            if e.unit ~= element.base and e.unit ~= element.upgrade then continue end
            local roll = G.roll(1, 100)
            if roll > 30 then return end
            r.by = "touch"
            r.spell = if roll <= 15 then element.boon else element.shield
            r.rank = if e.unit == element.base then 1 else 2
            r.power = G.measure("duration", 1, {rank = r.rank, low = 1, high = if r.spell == spell.airShield then 3 else 255})
            return
        end
    end
end

local function instincts(e: E.Instinct, r: E.InstinctResult)
    if e.count <= 0 then return end
    if e.step == "aim" then
        if e.unit == c.boar and G.roll(1, 100) <= 30 then
            r.spell = spell.frenzy
            r.power = 1
            r.rank = 1
            r.by = "touch"
        end
    elseif e.step == "rest" then
        activate(e, r)
    elseif e.step == "shot" then
        react(e, r, shots[e.unit])
    elseif e.step == "answer" or e.step == "blow" then
        react(e, r, blows[e.unit])
    elseif e.step == "curse" and e.unit == c.mummy then
        react(e, r, mummy)
    end
end

local function special(id: number): string
    local hint = T.enhanced_monsters
    if id == c.wight then return hint.chill() end
    if id == c.wraith or id == c.manticore then return hint.paralyze() end
    if id == c.greenDragon then return hint.poison() end
    if id == c.goldDragon then return hint.petrify() end
    if id == c.ghostDragon then return hint.ethereal() end
    if id == c.hydra or id == c.chaosHydra then return hint.regenerate() end
    if id == c.ghost then return hint.decay() end
    if id == c.boar then return hint.frenzy() end
    if id == c.mummy then return hint.mummy() end
    if id == c.troll then return hint.troll() end
    if extraCounter(id) then return hint.extraRetaliation() end
    if id == c.ghostBehemoth then return hint.twoRetaliations() end
    if longReach(id) then return hint.reach() end
    return ""
end

local function describe(e: E.Description, r: E.DescriptionResult)
    if e.kind ~= "creature" then return end
    local text = r.text
    local hint = T.enhanced_monsters
    local blow, shot, ward = blows[e.id], shots[e.id], wards[e.id]
    if blow then text ..= " " .. hint.melee({chance = blow.chance, spell = G.name("spell", blow.spell)}) end
    if shot then text ..= " " .. hint.ranged({chance = shot.chance, spell = G.name("spell", shot.spell)}) end
    if ward then text ..= " " .. G.name("spell", ward.spell) .. "." end
    for _, element in ipairs(elements) do
        if e.id == element.base or e.id == element.upgrade then
            text ..= " " .. hint.elemental({boon = G.name("spell", element.boon), shield = G.name("spell", element.shield)})
        end
    end
    local extra = special(e.id)
    if extra ~= "" then text ..= " " .. extra end
    r.text = text
end

return table.freeze({perks = perks, decay = decay, exposure = exposure, instincts = instincts, describe = describe})
