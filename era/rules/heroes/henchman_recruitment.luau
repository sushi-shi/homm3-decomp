--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local State = require("../api/state")
local W = require("../api/world")
local Roster = require("./companion_roster")

local function persistentRanks(): boolean
    return G.enabled("stack_experience") or G.enabled("battle_training") or G.enabled("army_training")
        or G.enabled("basic_ranks") or G.enabled("elite_training") or G.enabled("banner_orders")
end

-- The first six preferences are amounts, followed by ranks, starting
-- banners and revival anywhere. Ignore unavailable or obsolete settings.
local limits = {1000, 1000, 100, 1000, 1000, 1000, 1, 1, 1}
local function preference(e: E.HenchRules, index: number, fallback: number): number
    local value = e.saved[index]
    return if value >= 0 and value <= limits[index + 1] then value else fallback
end

local function enhanced(): boolean
    return G.enabled("enhanced_henchmen") or G.enabled("henchman_settings")
end

-- A hero of the last campaign map brings the Henchman along. Only an
-- enhanced one stays, and a banner needs troops with ranks. The numbers
-- count from one, so that zero is nobody.
local unit, status = State.career("henchman.unit"), State.career("henchman.status")
local experience, flag = State.career("henchman.experience"), State.career("henchman.banner")
local function arrive(_: E.SetupReady, _r: E.SetupReadyResult)
    for id = 0, 155 do
        local hero = W.game:hero(id)
        if not hero then continue end
        if not enhanced() then
            for _, field in ipairs({unit, status, experience, flag}) do field:set(hero, 0) end
        elseif not persistentRanks() then
            flag:set(hero, 0)
        end
    end
end

local function rules(e: E.HenchRules, r: E.HenchRulesResult)
    local s = r.settings
    s.enhanced = enhanced()
    s.minimum = 0
    s.maximum = 1000
    s.base = 6
    s.random = 4
    s.level = 10
    s.daily = 1
    s.ai = 100
    s.loss = if s.enhanced then 0 else 100
    if s.enhanced then
        s.base = preference(e, 0, s.base)
        s.random = preference(e, 1, s.random)
        s.battlePercent = preference(e, 2, 5)
        s.level = preference(e, 3, s.level)
        s.daily = preference(e, 4, s.daily)
        s.ai = preference(e, 5, s.ai)
        s.ranks = persistentRanks() and preference(e, 6, 1) == 1
        s.banners = s.ranks
        s.free = s.banners and preference(e, 7, 0) == 1
        s.revive = preference(e, 8, 0) == 1
        if s.free and e.day <= 1 then s.startingBanner = 1 end
        s.magic = 10
        s.extra = 30
        s.returnUnit = true
        s.scaled = true
        s.guards = true
    end
end

local function settings(e: E.HenchTexts, menu: E.HenchMenu)
    if not G.enabled("henchman_settings") then return end
    local text = T.henchman_settings
    menu.title = text.title()
    if not e.configuring or e.row == 9 then return end
    local s, values = e.settings, menu.values
    if e.row == -1 then
        values[0] = s.base
        values[1] = s.random
        values[2] = s.battlePercent
        values[3] = s.level
        values[4] = s.daily
        values[5] = s.ai
        values[6] = if s.ranks then 1 else 0
        values[7] = if s.free then 1 else 0
        values[8] = if s.revive then 1 else 0
    else
        for i = 0, #e.values - 1 do values[i] = e.values[i] end
    end
    local labels = {text.victory(), text.random(), text.share(), text.perLevel(), text.perDay(), text.computer()}
    if e.row == 8 then
        menu.action = "save"
        return
    elseif e.row == 7 then
        values[8] = 1 - values[8]
    elseif e.row == 6 then
        if not persistentRanks() then
            menu.warning = text.needRanks()
        elseif values[6] == 0 then
            values[6] = 1
            values[7] = 0
        elseif values[7] == 0 then
            values[7] = 1
        else
            values[6] = 0
            values[7] = 0
        end
    elseif e.row >= 0 then
        menu.action = "edit"
        menu.limit = limits[e.row + 1]
        menu.caption = labels[e.row + 1]
        menu.prompt = text.enter({ limit = menu.limit })
        return
    end
    menu.action = "show"
    for i, label in ipairs(labels) do
        local suffix = if i == 3 or i == 6 then "%" else ""
        menu.rows[i - 1] = label .. "    " .. tostring(values[i - 1]) .. suffix
    end
    menu.rows[6] = if values[6] == 0 then text.ranksOff()
        elseif values[7] == 1 then text.freeBanners() else text.earnedBanners()
    menu.rows[7] = if values[8] == 1 then text.anywhere() else text.inTown()
    menu.rows[8] = text.apply()
    menu.rows[9] = text.cancel()
end

local function texts(e: E.HenchTexts, r: E.HenchTextsResult)
    settings(e, r.menu)
    if e.configuring then return end
    local text = T.henchmen
    local banner = T.enhanced_henchmen
    local help = text.help({ health = G.measure("health", 0, { high = 1000000 }) })
    if e.settings.revive then help ..= " " .. T.henchman_settings.reviveHint() end
    if e.settings.banners then help ..= " " .. banner.bannerHint() end
    if G.enabled("henchman_settings") then help ..= " " .. T.henchman_settings.growthHint() end
    r.help = help
    r.cannot = text.cannotRecruit()
    r.ask = text.offerRecruit()
    r.choose = text.choose()
    r.dismiss = text.dismiss()
    r.decline = T.henchman_settings.cancel()
    r.poor = text.needRevivalGold()
    if not e.settings.banners then return end
    r.title = banner.bannerTitle()
    r.give = banner.giveBanner()
    r.none = banner.noBanner()
    r.effects[0] = banner.health()
    r.effects[1] = banner.attack()
    r.effects[2] = banner.defense()
    r.effects[3] = banner.damage()
    r.effects[4] = banner.speed()
    r.effects[5] = banner.experience()
    r.effects[6] = banner.piercing()
    r.effects[7] = banner.blocking()
    r.effects[8] = banner.retaliation()
    r.effects[9] = banner.returnBanner()
    r.effects[10] = r.decline
end

-- Choose the best shooter once. A veteran keeps their identity even when
-- the army changes and a fallen recruit waits for revival in town.
local function appoint(e: E.HenchSelect, r: E.HenchSelectResult)
    local n = r.npc
    if n.status == "new" then
        local bestShots, bestFight = -1, -1
        local function consider(unit: number, shots: number, fight: number)
            if Roster.eligible(unit) and (shots > bestShots or (shots == bestShots and fight > bestFight)) then
                n.unit = unit
                bestShots = shots
                bestFight = fight
            end
        end
        for i = 0, #e.troops - 1 do
            local troop = e.troops[i]
            if troop.count > 0 then consider(troop.unit, e.shots[i], troop.fight) end
        end
        if bestShots == -1 and bestFight == -1 then
            for i = 0, #e.field - 1 do
                local troop = e.field[i]
                consider(troop.unit, troop.shots, troop.fight)
            end
        end
        if bestShots > -1 or bestFight > -1 then n.status = "active" end
    end
    if n.status == "active" and e.settings.banners and n.banner < 0 and e.hasBanner then
        n.banner = G.roll(0, 8)
        r.banner = true
    end
end

local function enroll(e: E.HenchSelect, r: E.HenchSelectResult)
    local n = r.npc
    local s = e.settings
    if e.slot == -2 then
        n.unit = -1
        n.status = "declined"
        n.experience = 0
        n.stackXP = 0
        n.banner = if e.npc.status == "new" then e.npc.banner else -1
        return
    end
    if not e.human then
        appoint(e, r)
        return
    end

    local left = 0
    for i = 0, #e.troops - 1 do
        local troop = e.troops[i]
        if troop.unit >= 0 and troop.count > 0 then left += troop.count end
    end
    local returning = s.returnUnit and e.npc.status == "active"
    if left < 2 and not e.empty and not returning then return end
    for i = 0, #e.troops - 1 do
        r.slots[i] = Roster.eligible(e.troops[i].unit) and e.troops[i].count > 0
    end
    if e.slot < 0 or not r.slots[e.slot] then return end
    local candidate = e.troops[e.slot]
    r.remove = e.slot
    n.unit = candidate.unit
    n.status = "active"
    n.experience -= n.experience * s.loss // 100
    n.stackXP = if s.ranks then math.min(candidate.experience, 1000000) else 0
    if returning then r.give = e.npc.unit end
end

return table.freeze({arrive = arrive,  rules = rules, texts = texts, enroll = enroll })
