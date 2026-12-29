--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local Roster = require("./companion_roster")

local function persistentRanks(): boolean
    return G.enabled("stack_experience") or G.enabled("battle_training") or G.enabled("army_training")
        or G.enabled("basic_ranks") or G.enabled("elite_training") or G.enabled("banner_orders")
end

local function rules(_e: E.HenchRules, r: E.HenchRulesResult)
    if Roster.henchmen() ~= G.feature() then return end
    local s = r.settings
    s.enhanced = G.enabled("enhanced_henchmen") or G.enabled("henchman_settings")
    s.minimum = 0
    s.maximum = 1000
    s.base = 6
    s.random = 4
    s.level = 10
    s.daily = 1
    s.ai = 100
    s.loss = if s.enhanced then 0 else 100
    if s.enhanced then
        s.battlePercent = 5
        s.ranks = persistentRanks()
        s.banners = s.ranks
        s.magic = 10
        s.extra = 30
        s.returnUnit = true
        s.scaled = true
        s.campaign = true
        s.guards = true
    end
end

local function texts(e: E.HenchTexts, r: E.HenchTextsResult)
    if Roster.henchmen() ~= G.feature() then return end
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
    r.decline = "Cancel"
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
    if Roster.henchmen() ~= G.feature() then return end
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

return table.freeze({ rules = rules, texts = texts, enroll = enroll })
