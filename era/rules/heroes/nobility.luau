--!strict
-- A noble draws recruits to the town they stay in, once a week. An
-- Adventurer who conquers a town takes gold and draws recruits there.
local C = require("../api/catalog")
local E = require("../api/events")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")
local A = require("./class_traits")
local item, building = C.item, C.building
local words = T.advanced_classes.adventure

-- How many come: by the rank of a noble, and to an Adventurer of the fourth
-- and of the fifth level who has conquered the town.
export type Company = number
local company = table.freeze({
    basic = 1, advanced = 2, expert = 3, master = 4, grandmaster = 5, plunder = 6, greatPlunder = 7,
})
-- For each of them the recruits of the seven tiers.
local growth: {[Company]: {number}} = {
    {6, 4, 3, 2, 1, 0, 0},
    {9, 5, 4, 3, 2, 1, 0},
    {14, 6, 5, 4, 3, 2, 1},
    {20, 10, 6, 5, 4, 3, 1},
    {25, 15, 10, 8, 6, 4, 2},
    {40, 30, 25, 20, 15, 10, 2},
    {80, 40, 35, 30, 25, 15, 4},
}

-- The first day of the next levy, and of the next offer after a refusal, or
-- `C.saved.none`.
local nextLevy = State.hero("nobility.next")
local declinedUntil = State.hero("nobility.declined")
local nextPlunder = State.town("nobility.plunder")

type Recruits = {read dwelling: C.TownDwelling, read unit: C.Creature, read count: number}

-- Who comes to the best dwelling of each tier. A noble's own gifts and
-- clothes count for a levy.
local function levy(town: W.Town, row: Company, noble: W.Hero?): {Recruits}
    local found: {Recruits} = {}
    local sash, vestments = false, false
    if noble then
        sash = noble:wears(item.ambassadorsSash)
        vestments = sash and noble:wears(item.statesmansMedal) and noble:wears(item.diplomatsRing)
    end
    for tier = C.townDwelling.first, C.townDwelling.tier7 do
        local dwelling = tier + C.townDwelling.upgraded1
        if not town:has(building.dwelling0Upg + tier) then
            dwelling = tier
            if not town:has(building.dwelling0 + tier) then continue end
        end
        local unit = town:unit(dwelling) or C.creature.none
        if unit < C.creature.first then continue end
        local n = growth[row][tier + 1]
        if noble then
            if noble.specialty == C.specialty.secondarySkill and noble.specialtySubject == C.skill.navigation then
                n = A.percent(n, 100 + 3 * noble.level)
            end
            if sash then n += 6 - tier end
            if vestments then n += math.max(1, 6 - tier) end
        end
        n = math.min(n, 1000, 32767 - (town:recruits(dwelling) or 0))
        if n > 0 then table.insert(found, {dwelling = dwelling, unit = unit, count = n}) end
    end
    return found
end

local function settle(town: W.Town, found: {Recruits})
    for _, one in ipairs(found) do
        town:setRecruits(one.dwelling, (town:recruits(one.dwelling) or 0) + one.count)
    end
end

local function monday(): number
    return W.game.day + 8 - W.game.weekday
end

-- Any click in the town asks. After a refusal only the fort asks again
-- before the next week.
local function invite(hero: W.Hero?, town: W.Town, fort: boolean)
    local owner = if hero then hero.owner else nil
    if not hero or not owner or not owner.human then return end
    local rank: C.Mastery, day = hero:rank(C.skill.navigation), W.game.day
    if rank == C.mastery.none or day < nextLevy:get(hero) then return end
    if not fort and day < declinedUntil:get(hero) then return end
    local found = levy(town, rank, hero)
    if #found == 0 then return end
    local pictures: {number} = {}
    for _, one in ipairs(found) do
        table.insert(pictures, C.picture.monster)
        table.insert(pictures, one.unit + 65536 * one.count)
    end
    if owner:ask(words.inviteRecruits({hero = hero.name}), pictures) then
        settle(town, found)
        nextLevy:set(hero, monday())
        declinedUntil:set(hero, C.saved.none)
    else
        declinedUntil:set(hero, monday())
    end
    W.ui:refresh()
end

local places = {building = true, scenery = true, garrison = true, visitor = true, garrisonSlot = true, visitorSlot = true}

local function click(e: E.Clicked, _: E.ClickedResult)
    local town = e.town
    if not town or not places[e.item] then return end
    local fort = e.item == "building" and e.slot >= building.fort and e.slot <= building.castle
    invite(town.visitor, town, fort)
    invite(town.garrison, town, fort)
end

local function townOf(hero: W.Hero, owner: W.Player): W.Town?
    for _, town in ipairs(W.game.towns) do
        local lord = town.owner
        if town.x == hero.x and town.y == hero.y and town.z == hero.z and lord and lord:allied(owner) then return town end
    end
    return nil
end

-- A hero leaves a town of the own side. A refusal is forgotten with that,
-- and a computer's noble leaves recruits behind unasked.
local function depart(e: E.Stepping, _: E.SteppingResult)
    local hero = e.hero
    local owner = if hero then hero.owner else nil
    if not hero or not owner then return end
    if owner.human then
        if declinedUntil:get(hero) > C.saved.none and townOf(hero, owner) then declinedUntil:set(hero, C.saved.none) end
        return
    end
    local rank: C.Mastery = hero:rank(C.skill.navigation)
    if rank == C.mastery.none or W.game.day < nextLevy:get(hero) then return end
    local town = townOf(hero, owner)
    local lord = if town then town.owner else nil
    if not town or not lord or lord.human then return end
    local found = levy(town, rank, hero)
    if #found == 0 then return end
    settle(town, found)
    nextLevy:set(hero, monday())
    declinedUntil:set(hero, C.saved.none)
end

local function plunder(e: E.TownCaptured, _: E.TownCapturedResult)
    local hero, town, former, incoming = e.hero, e.town, e.former, e.incoming
    if not hero or not town or not incoming or e.gift then return end
    if former and former:allied(incoming) then return end
    local day = W.game.day
    if day < nextPlunder:get(town) then return end
    local career = A.following(hero)
    if career.path ~= A.path.explorer or career.level < C.mastery.master then return end
    local row: Company = if career.level == C.mastery.grandmaster then company.greatPlunder else company.plunder
    local gold = if row == company.greatPlunder then 15000 else 8000
    nextPlunder:set(town, day + 14)
    settle(town, levy(town, row, nil))
    incoming:give(C.resource.gold, gold)
    incoming:message(words.drawRecruits({hero = hero.name, gold = gold}))
end

return table.freeze({click = click, depart = depart, plunder = plunder})
