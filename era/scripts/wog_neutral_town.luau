--!strict
--@script 11
--@option 67
-- WoG 67. Neutral Conflux. Needs the expansion creature table.
local api = require("./api")
local ids = require("./ids")
local say = require("./text_wog_11").say
local unit, hero = ids.creature, ids.hero
local base = {138,140,164,194,193,195,168}
local elite = {143,142,166,144,136,172,135}
local levels: {[number]: number} = {}
for i = 1, 7 do levels[base[i]], levels[elite[i]] = i-1, i-1 end

local function setup(e: api.FactionSetup, r: api.FactionSetupResult)
    r.options.neutral = e.expanded
end
local function roster(e: api.TownRoster, r: api.TownRosterResult)
    if e.expanded and e.town == ids.town.conflux then
        r.basic, r.upgrade = base[e.tier+1], elite[e.tier+1]
    end
end

local function creature(e: api.Creature, r: api.CreatureResult)
    local id = e.id
    if not e.expanded or not levels[id] then return end
    r.town, r.tier = ids.town.conflux, levels[id]
    if id == unit.fireMessenger or id == unit.airMessenger then
        local air = id == unit.airMessenger
        r.cost[6] = if air then 300 else 250
        r.fight, r.value, r.growth, r.horde = e.peerFight, e.peerValue, e.peerGrowth, e.peerHorde
        r.speed, r.attack, r.defense = if air then 8 else 5, if air then 10 else 8, 8
        r.minDamage, r.maxDamage = if air then 4 else 3, if air then 6 else 5
        r.hitPoints, r.twice, r.flying, r.morale, r.alive = 30, true, air, true, true
        r.freeAttack, r.mindImmune, r.wide, r.fireImmune = false, false, false, false
        r.breath, r.around, r.shooter, r.noMeleePenalty = false, false, false, false
        r.undead, r.dragon, r.king = false, false, false
    elseif id == 143 then r.growth, r.cost[6] = 14, 90
    elseif id == 138 then r.growth = 14
    elseif id == 140 then r.growth = 7
    elseif id == 144 then r.growth = 4
    elseif id == 193 or id == 136 then r.growth = 3
    elseif id == 168 then r.cost[6], r.cost[1] = 3200, 1
    elseif id == 135 then
        r.hitPoints, r.minDamage, r.speed = 300, 30, 15
        r.cost[6], r.cost[1], r.cost[3] = 5000, 5, 0
        r.fight, r.value = e.peerFight*6//5, e.peerValue*6//5
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "creature" then
        if e.id == unit.fireMessenger then r.text = say("167000")
        elseif e.id == unit.airMessenger then r.text = say("167001") end
    end
end

-- Lines 466 to 481. The names of the specialties stay those of the elementals.
local function champion(e: api.Champion, r: api.ChampionResult)
    if not e.policy.neutral or e.hero < hero.pasis or e.hero > hero.kalt then return end
    r.detail = say(tostring(166874 + e.hero))
    if e.hero == hero.pasis then r.kind, r.target, r.attack, r.defense, r.damage = 4, unit.werewolf, 2, 1, 2
    elseif e.hero == hero.thunar then r.kind, r.target = 0, ids.skill.estates
    elseif e.hero == hero.ignissa then r.kind, r.target = 0, ids.skill.artillery
    elseif e.hero == hero.lacus then r.kind, r.target = 5, 2
    elseif e.hero == hero.monere then r.kind, r.target, r.attack, r.defense, r.damage = 4, unit.sorceress, 3, 3, 3
    elseif e.hero == hero.erdamon then r.kind, r.target = 0, ids.skill.armorer
    elseif e.hero == hero.fiur then r.kind, r.target = 1, unit.airMessenger
    elseif e.hero == hero.kalt then r.kind, r.target = 0, ids.skill.learning end
end

-- Line 475.
local function bonus(e: api.LegacyBonus, r: api.LegacyBonusResult)
    if e.policy.neutral and e.hero == hero.kalt then r.experience += 100 end
end

local function prepare(e: api.HeroStart, r: api.HeroStartResult)
    if e.loading or not e.policy.neutral then return end
    if e.hero == hero.erdamon then
        r.skill[ids.skill.tactics], r.skill[ids.skill.estates] = 0, 0
        r.skill[ids.skill.armorer] = 2
    end
    for i = 0, 6 do
        if r.unit[i] == unit.pixie then r.unit[i] = unit.halfling
        elseif r.unit[i] == unit.airElemental then r.unit[i] = unit.boar
        elseif r.unit[i] == unit.waterElemental then r.unit[i] = unit.fireMessenger end
    end
end

local function recruits(e: api.Recruits, r: api.RecruitsResult)
    if not e.policy.neutral or e.hero < 128 or e.hero > 143 then return end
    r.unit[0],r.low[0],r.high[0] = 138,30,45
    r.unit[1],r.low[1],r.high[1] = 140,2,6
    r.unit[2],r.low[2],r.high[2] = -1,0,0
end

-- Lines 65 to 213. A dwelling: its site, the site and creature that take its place, the same for the
-- upgraded creature, and where the new object goes: "move" shifts its right end from the old entrance.
-- The six signs stand for squares around that entrance. "+" becomes free, "#" gets a stump.
--
--     345
--     0D2     D is square 1
type Exchange = {
    site: number, unit: number, move: number, squares: string,
    upSite: number, upUnit: number, upMove: number, upSquares: string,
}
local function exchange(site: number, creature: number, move: number, squares: string,
        upSite: number, upUnit: number, upMove: number, upSquares: string): Exchange
    return {site = site, unit = creature, move = move, squares = squares,
        upSite = upSite, upUnit = upUnit, upMove = upMove, upSquares = upSquares}
end
local exchanges: {[number]: Exchange} = {
    -- Conflux dwellings
    [59] = exchange(73, 138, 0, "......", 78, 143, 0, "......"),
    [69] = exchange(75, 140, 0, "...++.", 77, 142, 0, "......"),
    [7] = exchange(75, 140, 0, "...++.", 77, 142, 0, "......"),
    [72] = exchange(16, 164, 1, "..+...", 7, 166, 1, "..+..."),
    [47] = exchange(16, 164, 1, "..+...", 7, 166, 1, "..+..."),
    [71] = exchange(98, 194, 0, "......", 79, 144, 0, "...+.."),
    [16] = exchange(98, 194, 0, "......", 79, 144, 0, "...+.."),
    [70] = exchange(97, 193, 0, "..+...", 66, 136, 0, "......"),
    [13] = exchange(97, 193, 0, "..+...", 66, 136, 0, "......"),
    [60] = exchange(99, 195, 1, "..++++", 92, 172, 0, "......"),
    [61] = exchange(91, 168, 1, "..+...", 65, 135, 0, "......"),
    -- Neutral dwellings. Natural Calamity stays, for its messengers change every week.
    [73] = exchange(59, 118, 0, "......", 59, 119, 0, "......"),
    [78] = exchange(59, 118, 0, "......", 59, 119, 0, "......"),
    [75] = exchange(69, 112, 0, "...##.", 69, 127, 0, "...##."),
    [77] = exchange(69, 112, 0, "......", 69, 127, 0, "......"),
    [98] = exchange(71, 114, 0, "......", 71, 129, 0, "......"),
    [79] = exchange(71, 114, 0, "...#..", 71, 129, 0, "...#.."),
    [97] = exchange(70, 113, 1, "+.....", 70, 125, 1, "+....."),
    [66] = exchange(70, 113, 0, "......", 70, 125, 0, "......"),
    [99] = exchange(60, 120, 0, "..####", 60, 121, 0, "..####"),
    [92] = exchange(60, 120, 1, "+.....", 60, 121, 1, "+....."),
    [91] = exchange(61, 130, 0, "..#...", 61, 131, 0, "..#..."),
    [65] = exchange(61, 130, 0, "......", 61, 131, 0, "......"),
}

-- Lines 60 to 209. Each search can find dwellings created in an earlier
-- pass. The original draws their upgrade rolls before checking the marker.
local sources = {59,69,7,72,47,71,16,70,13,60,61,73,78,75,77,98,79,97,66,99,92,91,65}

local function order(e: api.SettlementOrder, r: api.SettlementOrderResult)
    if not e.policy.neutral then return end
    -- T19 chooses how many times FU6100 consumes a number of the game.
    for _ = 1, api.drawApart(1,20) do api.draw(0,99) end
    for i = 1, #sources do r.sites[i-1] = sources[i] end
end

-- Both forms of a dwelling use the same tier. Reverse conversions
-- restore the original Conflux troops rather than the neutral roster.
local confluxLevels: {[number]: number} = {[118]=0, [112]=1, [115]=2, [114]=3, [113]=4, [120]=5, [130]=6}

-- Lines 248 to 342
local function convert(e: api.Settlement, r: api.SettlementResult)
    local change = exchanges[e.site]
    if not e.policy.neutral or not change then return end
    local roll = api.draw(0, 3)
    if not e.policy.dwellings then roll = 0 end
    local upgraded = roll == 3
    r.site = if upgraded then change.upSite else change.site
    r.unit = if upgraded then change.upUnit else change.unit
    local squares = if upgraded then change.upSquares else change.squares
    r.move = if upgraded then change.upMove else change.move
    for i = 0, 5 do
        local sign = string.sub(squares, i+1, i+1)
        r.squares[i] = if sign == "+" then "free" elseif sign == "#" then "stump" else "keep"
    end
    local level = levels[change.unit] or confluxLevels[change.unit]
    r.guards = level > 3
end

local chain: {[number]: number} = {
    [118]=119, [112]=127, [115]=123, [114]=129, [113]=125, [120]=121,
    [130]=131,
}
-- The new town pairs are explicit MA:U entries too (lines 367-373).
for i = 1, 7 do chain[base[i]] = elite[i] end
local function fort(e: api.HillFort, r: api.HillFortResult)
    if not e.mapSetup and e.policy.neutral and chain[e.creature] then r.upgrade = chain[e.creature] end
end

return {onFactionSetup=setup, onDescription=describe, onTownRoster=roster, onCreature=creature, onChampion=champion,
    onLegacyBonus=bonus, onHeroStart=prepare, onRecruits=recruits, onSettlementOrder=order,
    onSettlement=convert, onHillFort=fort}
