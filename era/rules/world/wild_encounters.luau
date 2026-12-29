--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local U = C.creature
local Draw = require("./world_draws")

local mapFeatures = {"wild_monsters", "wild_ghosts", "wild_relics", "enchanted_terrain", "scroll_treasure"}
local monsterFeatures = {"wild_monsters", "wild_ghosts"}

local function plan(e: E.WorldPlan, r: E.WorldPlanResult)
    if not Draw.owns(mapFeatures) then return end
    r.monsters = G.enabled("wild_monsters") or G.enabled("wild_ghosts")
    r.artifacts = G.enabled("wild_relics")
    if G.enabled("enchanted_terrain") then r.patches = math.min(256, e.width // 9) end
    r.banners = r.artifacts and e.trained and not G.enabled("no_banners")
    r.scrolls = G.enabled("scroll_treasure")
end

local recruits: {[number]: {number}} = {
    [3] = {U.santaGremlin, U.sylvanCentaur},
    [4] = {U.fireMessenger, U.earthMessenger, U.airMessenger, U.waterMessenger},
    [5] = {U.warZealot, U.arcticSharpshooter, U.lavaSharpshooter, U.werewolf},
    [6] = {U.nightmare, U.gorynych, U.hellSteed, U.sorceress},
}

local function replace(e: E.WorldStack, r: E.WorldStackResult, unit: number, promotion: number)
    r.unit = unit
    r.mood = 10 -- Newly placed bands can flee and grow but never join.
    if promotion == 0 then
        r.count = math.min(4095, e.count)
    else
        r.count = G.measure("power", e.count, {
            of = if unit == U.ghost then "wild_ghosts" else "wild_monsters",
            rank = promotion, level = e.tier + 1, low = 1, high = 4095, creature = unit, quantity = e.count,
        })
    end
end

local function stacks(e: E.WorldStack, r: E.WorldStackResult)
    if not Draw.owns(monsterFeatures) or e.custom or e.locked or e.mood == 0 or e.mood == 10
        or e.unit > U.troll or e.count <= 0 then return end
    local monsters = G.enabled("wild_monsters")
    local ghosts = e.tier == 2 and G.enabled("wild_ghosts")
    if not monsters and not ghosts then return end

    local ticket = G.roll(0, 9999)
    local remaining = if monsters then G.measure("chance", 0, {of = "wild_monsters"}) else 0
    if ticket < remaining then
        local elite = Draw.elite(e.unit)
        if elite then
            if e.unit == U.ghostDragon and Draw.succeeds("wild_monsters", 0, 7, U.dracolich) then
                replace(e, r, U.dracolich, 2)
            else
                replace(e, r, elite, 1)
            end
            return
        elseif e.unit == U.faerieDragon then
            replace(e, r, U.crystalDragon, 0)
            return
        elseif e.unit == U.rustDragon then
            replace(e, r, U.azureDragon, 1)
            return
        end
    end

    -- Ghosts spend the same ticket as the tier-three recruits. Their own
    -- share stays available if a map lowers the ordinary monster ceiling.
    local weight = if e.width < 80 then 2 else 1
    local choices = recruits[e.tier + 1]
    if choices and remaining > 0 and (ghosts or ticket < remaining) then
        for _, unit in ipairs(choices) do
            local chance = G.measure("chance", 0, {
                of = "wild_monsters", level = e.tier + 1, creature = unit, quantity = 1,
            })
            local share = math.min(remaining, weight * chance)
            if ticket < share then
                replace(e, r, unit, if unit == U.sylvanCentaur or unit == U.gorynych then 1 else 0)
                return
            end
            ticket -= share
            remaining -= share
        end
    end
    if ghosts and ticket < weight * G.measure("chance", 0, {of = "wild_ghosts"}) then
        replace(e, r, U.ghost, 1)
    end
end

local fields = {222, 21, 224, 226, 227, 228, 229, 46, 231}
local function grounds(e: E.TerrainPatch, r: E.TerrainPatchResult)
    if e.width < 4 then return end
    r.x = G.roll(0, math.min(255, e.width - 4))
    r.y = G.roll(1, math.min(255, e.width - 1))
    r.land = fields[1 + G.roll(0, #fields - 1)]
    r.single = r.land == 21 or r.land == 46
    r.water = 225
end

local function scroll(e: E.WorldScroll, r: E.WorldScrollResult)
    if e.spell < 0 or e.level < 1 or e.guarded or e.level > G.measure("limit", 0, {high = 5}) then return end
    local rank = Draw.prizeRank(5)
    if rank == 0 then return end
    if rank == 1 then
        r.action = "gold"
        local base = G.roll(0, 5) * 100
        local gold = G.measure("reward", base, {rank = rank, level = e.level, low = 100, high = 1000000})
        r.amount = math.min(4095, gold // 100)
    else
        r.action = if rank == 5 then "artifact" else "chest"
        -- Even an artifact chest needs a purse when the map bans every item.
        r.amount = G.measure("reward", 0, {rank = rank, level = e.level, low = 500, high = 7500}) // 500
    end
end

local function bottle(e: E.LostBottle, r: E.LostBottleResult)
    r.text = if e.message == "" then T.wild_banks.emptyBottle() else T.wild_banks.note({message = e.message})
end

return table.freeze({plan = plan, stacks = stacks, grounds = grounds, scroll = scroll, bottle = bottle})
