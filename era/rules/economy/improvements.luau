--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local words = require("../api/text").mithril
local material = C.resource

local function enable(_e: E.Scenario, r: E.ScenarioResult)
    r.mithril, r.mithrilValue = true, 500
end

local function find(e: E.MithrilFind, r: E.MithrilFindResult)
    if e.site == "mine" then
        r.doubled = e.bonus > 0 and not e.locked
    elseif e.site == "resource" or e.site == "campfire" then
        if e.interval > 0 then
            r.interval = e.interval - 1
            return
        end
        if e.amount <= 0 or e.guarded or e.resource == material.mithril then return end
        local pile = e.site == "resource"
        if pile and (e.amount < 2 or e.amount > 9) then return end
        if pile and (e.resource == material.gold or e.resource == material.ore or e.resource == material.wood) then
            r.bars = G.measure("reward", e.amount, {low = 1, high = 524287})
        else
            r.bars = e.amount
        end
        r.interval = G.roll(0, 35)
    else
        if e.site ~= "wheel" and G.roll(1, 12) == 12 then
            r.bars = if e.site == "garden" then G.measure("growth", 0, {low = 1, high = 1000000}) else e.amount
        end
        r.doubled = e.bonus > 0 and e.site ~= "garden"
        if r.doubled then r.bars *= 2 end
    end
end

local grounds = {
    {kind = 227, name = words.holyGround()}, {kind = 222, name = words.clover()},
    {kind = 224, name = words.evilFog()}, {kind = 226, name = words.fire()},
    {kind = 228, name = words.pools()}, {kind = 229, name = words.clouds()},
    {kind = 231, name = words.rocks()}, {kind = 46, name = words.plains()},
    {kind = 21, name = words.cursed()},
}

local function terrain(e: E.Enhance, r: E.EnhanceResult)
    if not e.owned then return end
    if e.noTerrain then
        r.action, r.prompt = "refuse", words.terrainLocked()
        return
    end
    local count = if e.balance >= 3 then #grounds else 7
    if e.choice >= count then return end
    r.action = "terrain"
    if e.choice < 0 then
        r.prompt, r.title = words.chooseTerrain({town = e.name}), words.terrainTitle()
        for i = 1, count do
            local args = {terrain = grounds[i].name}
            r.choices[i - 1] = if i <= 7 then words.cheapTerrain(args) else words.costlyTerrain(args)
        end
        r.choices[count] = words.keepTerrain()
    else
        r.price = if e.choice < 7 then 1 else 3
        r.value = grounds[e.choice + 1].kind
    end
end

-- Keep the offered lesson stable across repeat visits and declined purchases.
-- Split products at 16 bits so all intermediates fit Luau's exact integer range.
local function multiply(a: number, b: number): number
    local low = bit32.band(a, 65535) * b
    local high = bit32.rshift(a, 16) * bit32.band(b, 65535)
    return (low + high * 65536) % 4294967296
end

local function selectLesson(roll: number, count: number): number
    local value = multiply(bit32.bxor(roll, bit32.rshift(roll, 16)), 0x7feb352d)
    value = multiply(bit32.bxor(value, bit32.rshift(value, 15)), 0x846ca68b)
    value = bit32.bxor(value, bit32.rshift(value, 16))
    return value * count // 4294967296
end

local function price(level: number, evolved: boolean): number
    return G.measure("cost", 0, {rank = if evolved then 1 else 0, level = level, low = 1, high = 7})
end

type Upgrade = "mine" | "upgrade" | "shrine" | "skill" | "study" | "mill" | "reveal" | "lighthouse"
local mines = {1, 3, 1, 3, 3, 3, 5}
local function offer(e: E.Enhance, r: E.EnhanceResult)
    if e.balance < 1 then return end
    local function quote(action: Upgrade, amount: number, project: string)
        if amount > e.balance then return end
        r.action, r.price = action, amount
        r.prompt = if amount == 1 then words.buyForOne({balance = e.balance, project = project})
            else words.buyForMany({balance = e.balance, price = amount, project = project})
    end
    local object = e.object
    if object == 98 then
        terrain(e, r)
    elseif object == 53 then
        if e.existing or not e.allied or e.current < 0 or e.current >= #mines then return end
        r.value = 7
        if e.changing then
            quote("mine", mines[e.current + 1], words.protectMine())
        else
            quote("mine", if e.current == material.gold then 7 else 4, words.boostMine())
        end
    elseif object == 17 or object == 20 then
        if not e.allied or e.options == 0 then return end
        if object == 17 then
            quote("upgrade", price(e.level + 1, e.evolved), words.upgradeDwelling({
                current = G.name("units", e.current), target = G.name("units", e.target),
            }))
        elseif e.subtype == 0 and e.current == C.creature.airElemental then
            quote("upgrade", 4, words.upgradeConflux())
        end
    elseif object == 87 then
        if e.owned and not e.existing then quote("lighthouse", 3, words.buildLighthouse()) end
    elseif e.nearHero then
        if object == 112 or object == 109 then
            if not e.existing then quote("mill", 5, words.boostYield()) end
        elseif object == 104 then
            if not e.existing then quote("study", 4, words.improveUniversity()) end
        elseif object == 43 or object == 45 then
            quote("reveal", 1, words.revealExits())
        elseif object == 113 then
            if e.visited and e.options > 0 and e.current >= 0 then
                r.value = selectLesson(e.roll, e.options)
                quote("skill", 2, words.changeSkill({skill = G.name("skill", e.current)}))
            end
        elseif object >= 88 and object <= 90 and e.visited and e.level >= 1 and e.level <= 3 then
            local choices: {number} = {}
            for spell = 0, #e.allowed - 1 do
                if spell ~= 57 and spell ~= e.current and e.allowed[spell] then table.insert(choices, spell) end
            end
            if #choices == 0 then return end
            r.value = choices[selectLesson(e.roll, #choices) + 1]
            quote("shrine", e.level, words.changeSpell({level = e.level}))
        end
    end
end

local function study(e: E.University, r: E.UniversityResult)
    for i = 0, #e.offered - 1 do
        local id = e.offered[i]
        if id < 0 or id >= #e.skill or e.skill[id] ~= 1 or id == r.first then continue end
        if r.first < 0 then
            r.first = id
        else
            r.second = id
            break
        end
    end
    if r.first < 0 then return end
    r.price = 3000
    local cost = {gold = r.price}
    r.prompt = if e.gold < r.price then words.lessonCost(cost) else words.buyLesson(cost)
    r.lesson[0] = words.learned({skill = G.name("skill", r.first)})
    if r.second >= 0 then
        r.choice = words.chooseSkill()
        r.lesson[1] = words.learned({skill = G.name("skill", r.second)})
    end
end

local function balance(e: E.MithrilInfo, r: E.MithrilInfoResult)
    r.notice = if e.balance == 1 then words.oneBar() else words.manyBars({balance = e.balance})
    local first, further = "", ""
    for level = 1, 7 do
        first ..= " " .. tostring(price(level, false))
        further ..= " " .. tostring(price(level, true))
    end
    r.prices = words.prices({first = first, further = further})
end

local function hint(e: E.AdventureLook, r: E.AdventureLookResult)
    if e.phase ~= "prefix" or not e.improved then return end
    if e.object == 53 and not e.popup then
        r.prefix = (if e.locked then words.protectedMine() else words.doubleYield()) .. " "
    elseif e.object == 104 then
        r.prefix = words.advanced() .. " "
    elseif e.object == 112 or e.object == 109 then
        r.prefix = words.doubleYield() .. " "
    end
end

return table.freeze({enable = enable, find = find, offer = offer, study = study, balance = balance, hint = hint})
