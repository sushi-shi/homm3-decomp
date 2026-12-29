--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local T = require("../api/text")
local U = C.creature
local names = T.foundation.banks

-- The spreadsheet has stack sizes, chances and prizes. The first two
-- columns here alternate in its four guard slots, the third is the prize.
local rosters: {[number]: {number}?} = {
    [11] = {U.dendroidGuard, U.woodElf, -1},
    [12] = {U.ironGolem, U.masterGremlin, -1},
    [13] = {U.fireMessenger, U.fireMessenger, U.emissaryOfWar},
    [14] = {U.earthMessenger, U.earthMessenger, U.emissaryOfPeace},
    [15] = {U.airMessenger, U.airMessenger, U.emissaryOfMana},
    [16] = {U.waterMessenger, U.waterMessenger, U.emissaryOfLore},
    [17] = {U.vampire, -1, U.vampireLord},
    [18] = {U.vampire, -1, U.vampireLord},
    [19] = {U.masterGenie, -1, U.masterGenie},
    [20] = {U.harpyHag, U.evilEye, -1},
}

type Level = {count: number, unit: number?, gold: number?, rare: number?, troops: number?, tier: number?}
type Site = {
    name: () -> string, unit: number?, prize: number?, first: number?, last: number?,
    upgrade: number?, defenders: {number}?, open: boolean?, levels: {Level},
}

local minor, major, relic = 1, 2, 3
local sites: {[number]: Site?} = {
    [21] = {
        name = names.sanctuary, unit = U.beholder, upgrade = 50,
        levels = {
            {count = 10, gold = 3000, tier = minor}, {count = 15, gold = 5000, tier = minor},
            {count = 20, gold = 6000, tier = major}, {count = 30, gold = 9000, tier = relic},
        },
    },
    [24] = {
        name = names.mansion, unit = U.vampireLord,
        levels = {
            {count = 8, gold = 2500, rare = 2, tier = major}, {count = 12, gold = 5000, rare = 3, tier = major},
            {count = 16, gold = 7500, rare = 4, tier = major}, {count = 20, gold = 10000, rare = 5, tier = major},
        },
    },
    [25] = {
        name = names.spit, unit = U.basilisk, last = 3, defenders = {100, 87, 8, 178, 15, 185, 172},
        levels = {
            {count = 4, gold = 3000}, {count = 6, gold = 4500},
            {count = 8, gold = 6000}, {count = 12, gold = 9000},
        },
    },
    [26] = {
        name = names.redTower, unit = U.fireElemental, prize = U.firebird, upgrade = 50,
        levels = {
            {count = 7, troops = 1}, {count = 14, troops = 2},
            {count = 21, troops = 3}, {count = 28, troops = 4},
        },
    },
    [27] = {
        name = names.blackTower, first = 1, last = 1, open = true,
        levels = {
            {count = 1, unit = U.greenDragon, gold = 2000, tier = minor},
            {count = 1, unit = U.goldDragon, gold = 2250, tier = minor},
            {count = 1, unit = U.redDragon, gold = 3500, tier = minor},
            {count = 1, unit = U.blackDragon, gold = 3750, tier = minor},
        },
    },
    [28] = {
        name = names.ivoryTower, unit = U.archMage, prize = U.enchanter,
        levels = {
            {count = 7, troops = 3}, {count = 10, troops = 6},
            {count = 13, troops = 9}, {count = 16, troops = 12},
        },
    },
    [29] = {
        name = names.churchyard, unit = U.zombie, last = 5, defenders = {15, 185, 172, 2, 8, 178, 100},
        levels = {{count = 15, gold = 2500, tier = minor}},
    },
    [30] = {
        name = names.shop, unit = U.ironGolem, prize = U.giant,
        levels = {
            {count = 8, troops = 1}, {count = 16, troops = 2},
            {count = 24, troops = 3}, {count = 32, troops = 4},
        },
    },
    [31] = {
        name = names.picket, unit = U.wolfRaider, prize = U.cyclops,
        levels = {
            {count = 10, troops = 4}, {count = 15, troops = 6},
            {count = 20, troops = 8}, {count = 30, troops = 12},
        },
    },
}

local rares = {C.resource.mercury, C.resource.sulfur, C.resource.crystal, C.resource.gems}
local function load(e: E.BankDefinition, r: E.BankDefinitionResult)
    local roster = rosters[e.kind]
    if roster then
        if not e.named then return end
        for i = 0, #r.levels - 1 do
            local level = r.levels[i]
            for slot = 0, 3 do
                local guard = level.guards[slot]
                local unit = roster[slot % 2 + 1]
                if unit < 0 then guard.count = 0 end
                guard.unit = if guard.count > 0 then unit else -1
            end
            if roster[3] < 0 then level.troops = 0 end
            if level.troops > 0 then level.rewardUnit = roster[3] end
        end
        r.install = true
        return
    end

    local site = sites[e.kind]
    if not site then return end
    r.name = site.name()
    r.surrounded = not site.open
    local defenders = site.defenders
    if defenders then
        for slot, hex in ipairs(defenders) do r.defenders[slot - 1] = hex end
    end
    for i, loot in ipairs(site.levels) do
        local level = r.levels[i - 1]
        level.chance = if #site.levels == 1 then 100 elseif i == 4 then 10 else 30
        level.upgrade = site.upgrade or 0
        for slot = site.first or 0, site.last or 4 do
            level.guards[slot].unit = loot.unit or site.unit or -1
            level.guards[slot].count = loot.count
        end
        level.rewardUnit = site.prize or -1
        level.troops = loot.troops or 0
        level.resources[C.resource.gold] = loot.gold or 0
        for _, resource in ipairs(rares) do level.resources[resource] = loot.rare or 0 end
        local tier = loot.tier
        if tier then level.artifacts[tier] = 1 end
    end
    r.install = true
end

return table.freeze({load = load})
