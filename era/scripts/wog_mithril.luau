--!strict
--@setting 7
--@script 42
--@option ~149 36&1 170&2 171&4
-- 42 wog - mithril enhancements. A launcher choice includes the balance on Kingdom Overview (149).
-- In the WoG Options window it can be switched off independently of 170 and 171.
-- Its setting is the sum of 1 for the purchases (option 36), 2 for piles and campfires (170) and 4 for windmills
-- and gardens (171).
local api = require("./api")
local changes = require("./changes")
local ids = require("./ids")
local wog = require("./wog")
local randomStream = require("./random_stream")
local draw = require("./framework").draw
local say = require("./text_wog_42").say
local o, res = ids.object, ids.resource

-- Budget five days of the income the computer can actually collect.
local DAILY_GOLD, DAYS = 100, 5

local function setup(_: api.Scenario, r: api.ScenarioResult, setting: number)
    r.mithril = true
    r.mithrilValue = if bit32.btest(setting, 1) then DAILY_GOLD * DAYS else 0
end

-- Computer players keep their bars and receive 100 gold per bar every morning.
local function morning(e: api.Turn, r: api.TurnResult, setting: number)
    if e.phase ~= "begin" or e.subject ~= "summary" or e.player < 0 or e.players[e.player].human
        or not bit32.btest(setting, 1) then return end
    local bars = e.wallet.resources[res.mithril]
    if bars > 0 then
        r.payment.change[res.gold] = math.min(changes.room(e.wallet, r.payment, res.gold), bars * DAILY_GOLD)
    end
end

local function find(e: api.MithrilFind, r: api.MithrilFindResult, setting: number)
    if e.site == "mine" then
        r.doubled = bit32.btest(setting, 1) and e.bonus > 0 and not e.locked
    elseif e.site == "resource" or e.site == "campfire" then
        if not bit32.btest(setting, 2) then return end
        if e.interval > 0 then
            r.interval = e.interval - 1
            return
        end
        local pile = e.site == "resource"
        if pile and (e.guarded or e.resource == res.mithril or e.amount < 2 or e.amount > 9) then return end
        r.bars = e.amount
        if pile and (e.resource == res.gold or e.resource == res.wood or e.resource == res.ore) then
            r.bars = e.amount // 2 + 1
        end
        r.interval = api.draw(0, 35)
    elseif e.site == "mill" or e.site == "wheel" or e.site == "garden" then
        if bit32.btest(setting, 4) and e.site ~= "wheel" and api.draw(1, 12) == 12 then
            r.bars = if e.site == "garden" then 5 else e.amount
        end
        -- Option 171 controls the random replacement. A purchased upgrade
        -- doubles the week's actual reward, whatever its resource.
        r.doubled = e.bonus > 0 and e.site ~= "garden"
        if r.doubled then r.bars *= 2 end
    end
end

local terrains = {o.holyGround, o.cloverField, o.evilFog, o.fieryFields, o.lucidPools, o.magicClouds,
    o.rocklands, o.magicPlains, o.cursedGround}

local function town(e: api.Enhance, r: api.EnhanceResult)
    if not e.owned then return end
    local names = {Z1 = e.name, Y2 = e.balance,
        ["Z-5"] = say(if e.balance == 1 then "wog.36.description.0" else "wog.36.description.1")}
    if e.noTerrain then
        r.action, r.prompt = "refuse", say(136030, names)
        return
    end
    -- Magic Plains and Cursed Ground cost three bars and are offered to those who have them.
    local rows = if e.balance >= 3 then 9 else 7
    r.action, r.prompt, r.title = "terrain", say(if rows == 9 then 136031 else 136032, names), say(136042)
    for i = 1, rows do r.choices[i-1] = say(136032 + i) end
    r.choices[rows] = say(136090)
    if e.choice >= rows then
        r.action = "skip"
    elseif e.choice >= 0 then
        r.price, r.value = if e.choice < 7 then 1 else 3, terrains[1 + e.choice]
    end
end

local function mine(e: api.Enhance, r: api.EnhanceResult)
    if e.existing or not e.allied or e.current < 0 or e.current > 6 then return end
    local price = if e.changing then ({1, 3, 1, 3, 3, 3, 5})[e.current + 1]
        elseif e.current == res.gold then 7 else 4
    if e.balance < price then return end
    r.action, r.value, r.price = "mine", 7, price
    -- When mines change every week, the bars protect the mine and its income stays as it is.
    r.prompt = say("wog.36.mine." .. (if e.changing then "-1" else tostring(e.current)),
        {mineName = e.name, cost = price, number = e.balance})
end

local function dwelling(e: api.Enhance, r: api.EnhanceResult)
    if not e.allied or e.options == 0 then return end
    if e.object == o.creatureGenerator4 then
        local cost = 4
        if e.subtype ~= 0 or e.current ~= ids.creature.airElemental or e.balance < cost then return end
        r.action, r.price = "upgrade", cost
        r.prompt = say("wog.36.dwelling.elementalConflux", {number = e.balance})
        return
    end
    local price = (if e.level <= 3 then 1 elseif e.level <= 5 then 2 else 3) * (if e.evolved then 2 else 1)
    if e.balance < price then return end
    r.action, r.price = "upgrade", price
    r.prompt = say(if price == 1 then "wog.36.dwelling.0" else "wog.36.dwelling.1", {objName = e.name,
        monName = api.name("units", e.current), upgMonName = api.name("units", e.target),
        cost = price, number = e.balance})
end

local function upgrade(e: api.Enhance, r: api.EnhanceResult, action: "lighthouse" | "mill" | "study", price: number)
    if e.existing or e.balance < price then return end
    r.action, r.price = action, price
    r.prompt = say("wog.36.upgrade." .. tostring(e.object), {number = e.balance, cost = price})
end

local function enhance(e: api.Enhance, r: api.EnhanceResult, setting: number)
    if not bit32.btest(setting, 1) or e.balance < 1 then return end
    local site = e.object
    if site == o.mine then
        mine(e, r)
    elseif site == o.town then
        town(e, r)
    elseif site == o.creatureGenerator1 or site == o.creatureGenerator4 then
        dwelling(e, r)
    elseif site == o.shipyard then
        if e.owned then upgrade(e, r, "lighthouse", 3) end
    elseif not e.nearHero then
        return
    elseif site == o.windmill or site == o.waterWheel then
        upgrade(e, r, "mill", 5)
    elseif site == o.university then
        upgrade(e, r, "study", 4)
    elseif site == o.monolithOneWayEntrance or site == o.monolithTwoWay then
        r.action, r.price = "reveal", 1
        r.prompt = say(136051, {Z1 = say(if site == o.monolithTwoWay then 136048 else 136047), Z2 = e.name,
            Z3 = say("wog.who" .. (if e.female then "1" else "0")), Y2 = e.balance})
    elseif site == o.witchHut then
        if not e.visited or e.options < 1 or e.current < 0 or e.balance < 2 then return end
        r.action, r.price = "skill", 2
        r.prompt = say("wog.36.upgrade.113", {skillName = api.name("skill", e.current), number = e.balance, cost = 2})
        local _, index = draw(e.roll, 0, e.options - 1)
        r.value = index
    elseif site >= o.shrineOfMagicIncantation and site <= o.shrineOfMagicThought then
        if not e.visited or e.level < 1 or e.level > 3 or e.balance < e.level then return end
        -- The local shuffle follows the shrine's coordinates and purchase count.
        -- An empty pool and a declined offer leave the game's next roll intact.
        local spell = wog.spell(function(id) return e.allowed[id] and id ~= e.current end,
            randomStream.new(e.roll))
        if spell < 0 then return end
        r.action, r.price, r.value = "shrine", e.level, spell
        r.prompt = say(136026 + e.level,
            {Z1 = if e.current >= 0 then api.name("spell", e.current) else "", Y2 = e.balance})
    end
end

local function study(e: api.University, r: api.UniversityResult, setting: number)
    if not bit32.btest(setting, 1) then return end
    for i = 0, 3 do
        local skill = e.offered[i]
        if skill >= 0 and e.skill[skill] == 1 then
            if r.first < 0 then
                r.first = skill
            else
                r.second = skill
                break
            end
        end
    end
    -- A computer player gets both lessons and pays nothing.
    if not e.human or r.first < 0 then return end
    r.price = 3000
    r.prompt = say(if e.gold >= r.price then 136063 else 136062)
    r.lesson[0] = say(136065, {Z1 = api.name("skill", r.first)})
    if r.second >= 0 then
        r.lesson[1] = say(136065, {Z1 = api.name("skill", r.second)})
        r.choice = say(136064, {Z1 = api.name("skill", r.first), Z2 = api.name("skill", r.second)})
    end
end

local function balance(e: api.MithrilInfo, r: api.MithrilInfoResult, setting: number)
    r.notice = say("wog.36.description.msg", {number = e.balance,
        name = say(if e.balance <= 1 then "wog.36.description.0" else "wog.36.description.1")})
    if bit32.btest(setting, 1) then
        r.notice ..= say("wog.36.description.question")
        r.prices = say("wog.36.description.std")
    end
end

-- The mine loses its word when the week is over, the other places keep it.
local function hint(e: api.AdventureLook, r: api.AdventureLookResult, setting: number)
    if e.phase ~= "prefix" or not e.improved or not bit32.btest(setting, 1) then return end
    if e.object == o.mine then
        if e.popup then return end
        r.prefix = say(if e.locked then "wog.36.mine.upgrade1" else "wog.36.mine.upgrade0")
    elseif e.object == o.university or e.object == o.windmill or e.object == o.waterWheel then
        r.prefix = say("wog.36.hint." .. tostring(e.object))
    end
end

return {onScenario=setup, onTurn=api.at(2501, morning), onMithrilFind=find, onEnhance=enhance, onUniversity=study, onMithrilInfo=balance,
    onAdventureLook=hint}
