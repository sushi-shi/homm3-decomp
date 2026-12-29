--!strict
--@library
-- WoG's zcrbank.txt supplies quantities, four encounter weights and
-- prizes. Creature IDs for these ten banks come from the WoG program.
-- The four guard slots are followed by the reward creature.
local api = require("./api")
local rosters: {[number]: {number}} = {
    [11]={22,18,22,18,-1}, [12]={33,29,33,29,-1},
    [13]={164,164,164,164,160}, [14]={165,165,165,165,161},
    [15]={166,166,166,166,162}, [16]={167,167,167,167,163},
    [17]={62,-1,-1,-1,63}, [18]={62,-1,-1,-1,63},
    [19]={37,-1,-1,-1,37}, [20]={73,75,73,75,-1},
}

-- The additional banks ship with WoG. A rare reward gives this amount
-- of each of mercury, sulfur, crystal and gems. A missing encounter has
-- no chance of occurring and no rewards.
type State = {unit: number, size: number, reward: number?, artifact: number?, rare: number?, gold: number?}
type Bank = {
    name: string, first: number?, last: number?, upgrade: number?,
    rewardUnit: number?, levels: {State},
}
local minor, major, relic = 1, 2, 3
local banks: {[number]: Bank} = {
    [21]={name="Beholders' Sanctuary", upgrade=50, levels={
        {unit=74, size=10, artifact=minor, gold=3000}, {unit=74, size=15, artifact=minor, gold=5000},
        {unit=74, size=20, artifact=major, gold=6000}, {unit=74, size=30, artifact=relic, gold=9000},
    }},
    [24]={name="Mansion", levels={
        {unit=63, size=8, artifact=major, rare=2, gold=2500}, {unit=63, size=12, artifact=major, rare=3, gold=5000},
        {unit=63, size=16, artifact=major, rare=4, gold=7500}, {unit=63, size=20, artifact=major, rare=5, gold=10000},
    }},
    [25]={name="Spit", last=3, levels={
        {unit=106, size=4, gold=3000}, {unit=106, size=6, gold=4500},
        {unit=106, size=8, gold=6000}, {unit=106, size=12, gold=9000},
    }},
    [26]={name="Red Tower", upgrade=50, rewardUnit=130, levels={
        {unit=114, size=7, reward=1}, {unit=114, size=14, reward=2},
        {unit=114, size=21, reward=3}, {unit=114, size=28, reward=4},
    }},
    [27]={name="Black Tower", first=1, last=1, levels={
        {unit=26, size=1, artifact=minor, gold=2000}, {unit=27, size=1, artifact=minor, gold=2250},
        {unit=82, size=1, artifact=minor, gold=3500}, {unit=83, size=1, artifact=minor, gold=3750},
    }},
    [28]={name="Ivory Tower", rewardUnit=136, levels={
        {unit=35, size=7, reward=3}, {unit=35, size=10, reward=6},
        {unit=35, size=13, reward=9}, {unit=35, size=16, reward=12},
    }},
    [29]={name="Churchyard", last=5, levels={
        {unit=59, size=15, artifact=minor, gold=2500},
    }},
    [30]={name="Experimental Shop", rewardUnit=40, levels={
        {unit=33, size=8, reward=1}, {unit=33, size=16, reward=2},
        {unit=33, size=24, reward=3}, {unit=33, size=32, reward=4},
    }},
    [31]={name="Wolf Raider Picket", rewardUnit=94, levels={
        {unit=87, size=10, reward=4}, {unit=87, size=15, reward=6},
        {unit=87, size=20, reward=8}, {unit=87, size=30, reward=12},
    }},
}

local function level(bank: Bank, index: number, out: api.MutableGenerationBankState)
    out.upgrade = bank.upgrade or 0
    out.chance, out.rewardUnit, out.rewardCount = 0, -1, 0
    for i = 0, 6 do
        out.units[i], out.counts[i], out.resources[i] = -1, 0, 0
    end
    for i = 0, 3 do out.artifacts[i] = 0 end
    local record = bank.levels[index+1]
    if not record then return end
    out.chance = if #bank.levels == 1 then 100 elseif index == 3 then 10 else 30
    for i = bank.first or 0, bank.last or 4 do
        out.units[i], out.counts[i] = record.unit, record.size
    end
    local rare = record.rare or 0
    out.resources[1], out.resources[3], out.resources[4], out.resources[5] = rare, rare, rare, rare
    out.resources[6] = record.gold or 0
    out.rewardUnit, out.rewardCount = bank.rewardUnit or -1, record.reward or 0
    local item = record.artifact
    if item then out.artifacts[item] = 1 end
end

local function setup(e: api.GenerationBank, r: api.GenerationBankResult)
    r.use, r.name = false, ""
    local bank = banks[e.kind]
    if not e.configured and bank then
        r.use, r.name = true, bank.name
        for i = 0, 3 do level(bank, i, r.states[i]) end
        return
    end
    if not e.loaded then return end
    r.use = true
    local guards = if e.configured then nil else rosters[e.kind]
    for i = 0, 3 do
        local before, after = e.states[i], r.states[i]
        after.chance, after.upgrade = before.chance, before.upgrade
        after.rewardUnit, after.rewardCount = before.rewardUnit, before.rewardCount
        for slot = 0, 6 do
            after.units[slot], after.counts[slot] = before.units[slot], before.counts[slot]
            after.resources[slot] = before.resources[slot]
        end
        for slot = 0, 3 do
            after.artifacts[slot] = before.artifacts[slot]
            if guards and (slot == 0 or before.counts[slot] > 0) then
                after.units[slot] = guards[slot+1]
            end
        end
        if guards and before.rewardCount > 0 then after.rewardUnit = guards[5] end
    end
end

return {setup=setup}
