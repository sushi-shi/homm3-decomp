--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local Roster = require("./companion_roster")

local m = C.creature
local maxValue = 2147483647
local banners = {
    "Health", "Attack", "Defense", "Damage", "Speed", "Experience", "Piercing", "Blocking", "Retaliation",
}

local reserve = {12250, 21000, 26250, 28000, 26250, 21000, 12250, 14700}
local function rankCurve(unit: number, level: number): (number, number)
    local elite = (unit >= m.azureDragon and unit <= m.rustDragon)
        or (unit >= m.supremeArchangel and unit <= m.sacredPhoenix) or unit == m.dracolich
    local tier = if elite then 8 else math.clamp(level + 1, 1, 7)
    local maximum = if tier == 8 then 147000 else tier * 17500
    local rate = math.max(20, 55 - 5 * tier)
    return maximum + reserve[tier], maximum * rate // 100
end

-- Enhanced training uses single precision before dropping the fractional
-- part of the strength. Round a positive number to 24 significant bits.
local function single(value: number): number
    local fraction, exponent = math.frexp(value)
    local scaled = fraction * 16777216
    local whole = math.floor(scaled)
    if scaled - whole > 0.5 or (scaled - whole == 0.5 and whole % 2 == 1) then whole += 1 end
    return math.ldexp(whole, exponent - 24)
end

local function growth(base: number, extra: number, percent: number): number
    local total = math.modf((base + extra) * percent / 100)
    return math.clamp(total - base, 0, 1000000)
end

local function describe(e: E.HenchStats, r: E.HenchStatsResult)
    local text = T.henchmen
    local n = e.npc
    local xp = r.experience
    local info = text.sheet({
        level = r.level, experience = xp, battle = n.experience, bonus = xp - n.experience,
        rate = r.requirement, remaining = r.requirement - xp % r.requirement,
        attack = e.attack + r.attack, defense = e.defense + r.defense, health = e.health + r.health,
        low = e.low + r.low, high = e.high + r.high, speed = e.speed + r.speed,
    })
    if e.settings.ranks then
        local enhanced = T.enhanced_henchmen
        if not e.settings.banners then
            info ..= "\n" .. enhanced.rank({ rank = e.rank })
        elseif n.banner < 0 then
            info ..= "\n" .. enhanced.rankWithoutBanner({ rank = e.rank })
        else
            info ..= "\n" .. enhanced.rankWithBanner({ rank = e.rank, banner = banners[n.banner + 1] })
        end
    end
    if n.status == "dead" then info ..= "\n" .. text.fallen() end
    if e.offer then info ..= "\n\n" .. text.replace() end
    r.hint = text.hint({ level = r.level })
    r.revive = text.revive({ level = r.level, gold = r.price })
    r.info = info
end

local function stats(e: E.HenchStats, r: E.HenchStatsResult)
    local n, s = e.npc, e.settings
    if n.unit < 0 or Roster.henchmen() ~= G.feature() then return end
    local fight = if e.fight >= 13 then e.fight elseif e.ai >= 13 then e.ai else 650
    local strength = if s.scaled then math.floor(single(single(fight) ^ single(0.6))) else fight
    local rate = G.measure("limit", strength, { low = 3 })
    local xp = math.clamp(n.experience + math.max(0, e.level - 1) * s.level
        + math.max(0, e.day - 1) * s.daily, 0, maxValue)
    r.level = xp // rate + 1
    r.experience = xp
    r.requirement = rate
    r.price = if e.human then G.measure("cost", math.max(0, e.gold), { level = r.level }) else 0
    local damage = 100 + xp * 100 // rate
    r.attack = growth(e.attack, xp // 250, 100 + xp // 25)
    r.defense = growth(e.defense, xp // 250, 100 + xp // 25)
    r.low = growth(e.low, 1, damage)
    r.high = growth(e.high, 2, damage)
    r.health = G.measure("health", growth(e.health, 0, damage), { high = 1000000 })
    local tactics = e.tactics
    if e.deploying then
        tactics = if e.tacticsSpeed then e.tactics - e.enemyTactics else 0
        -- Begin in front of the first stack. In a bank, defender stack
        -- three holds hex 2 and the attacker starts in the center.
        if e.side == 1 then
            r.hex = if e.fortified and e.wide then 31 else 30
        else
            r.hex = if e.defenderAtTwo then 25 else 20
        end
        r.troopLimit = 2 -- A Henchman may attract one dead soul.
    end
    r.speed = math.min(99, growth(e.speed, xp // 1000, 100 + xp // 50) + math.max(0, tactics))
    if s.extra > 0 and e.spells > 0 then
        r.bonusCasts = math.min(1000000, math.max(0, e.knowledge - 1) // s.extra)
    end
    r.bonusDamage = math.min(maxValue, math.max(0, e.power - 1) * s.magic)
    r.guards = if s.guards and n.unit == m.santaGremlin then math.min(1000000, r.level) else 1
    if s.ranks then
        local cap = rankCurve(n.unit, e.tier)
        r.stackXP = math.clamp(n.stackXP * (if e.human then 1 else e.difficulty + 1), 0, cap)
    end
    describe(e, r)
end

local function reward(e: E.HenchReward, r: E.HenchRewardResult)
    local s, n = e.settings, r.npc
    if n.unit < 0 or Roster.henchmen() ~= G.feature() then return end
    if not e.alive then
        n.status = "dead"
        if s.ranks then n.stackXP = 0 end
        return
    end
    if n.status ~= "active" or (s.enhanced and e.gain == 0) then return end
    local award = if s.enhanced and s.battlePercent > 0 then G.measure("reward", e.gain) else 0
    local share = award * s.battlePercent // 100
    local xp = math.clamp(s.base + G.roll(0, s.random) + share + e.level * s.perLevel, s.minimum, s.maximum)
    n.experience = math.min(maxValue, n.experience + xp * (if e.human then 100 else s.ai) // 100)
    if not s.ranks then return end

    local cap, perBattle = rankCurve(n.unit, e.tier)
    local skeleton = n.unit == m.skeleton or n.unit == m.skeletonWarrior
    local points = math.min(perBattle, if skeleton then e.gain // 2 else e.gain)
    if s.banners and n.banner == 5 then points += points // 2 end
    n.stackXP = math.min(cap, n.stackXP + points)
end

return table.freeze({ stats = stats, reward = reward })
