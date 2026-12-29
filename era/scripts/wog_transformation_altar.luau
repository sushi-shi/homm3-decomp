--!strict
--@script 64
--@option 14
-- WoG 14. Once a week an altar turns the whole army into creatures of the
-- same tier. Mana buys the chance of the faction the hero asks for.
local api = require("./api")
local actions = require("./visit_actions")
local box = require("./box")
local wog = require("./wog")
local say = require("./text_wog_64").say
local town = require("./text_wog_46").say
local c = require("./ids").creature
local site, rampart, seventh = 20, 1, 6

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == site then r.name, r.weekly = say("wog.14.objName"), true end
end

local function hint(e: api.LandmarkView): string?
    if e.site == site then return wog.siteHint(14, e.seen, e.state[0] == e.week) end
    return nil
end

local function eligible(e: api.Visit, unit: number): boolean
    return unit >= 0 and (unit < c.ghost or unit > c.emissaryOfLore)
        and (not e.expanded or e.fight[unit] <= e.fight[c.darknessDragon])
end

-- Both numbers are drawn for every tier.
local function wild(tier: number): number
    api.draw(1, 2)
    local third = api.draw(1, 3)
    if tier == 4 then return ({c.arcticSharpshooter, c.lavaSharpshooter, c.goldGolem})[third] end
    if tier == 5 then return ({c.enchanter, c.sorceress, c.diamondGolem})[third] end
    return ({[0]=c.halfling, c.rogue, c.mummy, c.sharpshooter, [6]=c.gorynych, [7]=c.faerieDragon})[tier]
end

local function destination(faction: number, chance: number): number
    if chance == 0 then return api.draw(-1, 8) end
    if api.draw(1, 100) <= chance then return faction end
    -- Skip the requested faction on a miss so the advertised odds are exact.
    local other = api.draw(-1, 7)
    return if other < faction then other else other + 1
end

local function transform(e: api.Visit, r: api.VisitResult, faction: number, chance: number): boolean
    local changed = false
    for i = 0, 6 do
        local troop = e.troops[i]
        local kind, tier = troop.unit, troop.level
        if not eligible(e, kind) or (chance > 0 and e.faction[kind] == faction) then continue end
        if tier >= seventh and e.expanded and e.fight[kind] >= e.fight[c.bloodDragon] then tier = 7 end
        local goal = destination(faction, chance)
        local new
        if goal < 0 then new = wild(tier)
        elseif tier == 7 then new = c.supremeArchangel + goal
        elseif goal == rampart and tier == seventh and api.profile.wog_rampart_dragons then new = c.greenDragon
        else new = e.basic[7*goal + tier] end
        if new >= 0 and new ~= kind and e.costs[new] >= 0 then
            r.stacks[i].kind, r.stacks[i].unit, changed = "convert", new, true
        end
    end
    return changed
end

local function finish(e: api.Visit, r: api.VisitResult, faction: number, chance: number)
    local changed = transform(e, r, faction, chance)
    r.state[0], r.closed = e.week, true
    if not e.human then return end
    r.sound, r.memo[1] = "TELPTOUT.wav", if changed then 1 else 0
    r.action, r.phase = "again", 6
end

local function investments(mana: number): {number}
    local m = math.clamp(mana, 0, 100)
    return {m, m*3//4, m*66//100, m//2, m*33//100, m//4, m//10, 0}
end

local function visit(e: api.Visit, r: api.VisitResult)
    if e.phase == 0 then
        r.seen = true
        if e.state[0] == e.week then r.prompt = say(114005); return end
        local ready = false
        for i = 0, 6 do ready = ready or eligible(e, e.troops[i].unit) end
        if not ready then r.prompt = say("wog.14.noMon"); return end
        if e.human then
            -- Lines 147–149 repair a negative spell point total before
            -- asking for the investment, even if the hero then leaves.
            r.mana = math.clamp(e.mana, 0, 32767)
            r.prompt, r.action, r.phase = say(114004), "again", 1
        else
            finish(e, r, e.town, 100)
        end
    elseif e.phase == 1 then
        local cost = investments(e.mana)
        local rows: {string} = {}
        for i = 1, 7 do
            rows[i] = if cost[1] == 100 then say(114033 + i)
                else say(114013 + i, {["Y-" .. tostring(19+i)] = cost[i]})
        end
        rows[8], rows[9] = say(114021), say(114022)
        for i, amount in cost do actions.key(r, i-1, amount) end
        box.radio(r.box, say(114013), rows, 8)
        r.action, r.phase = "box", 2
    elseif e.phase == 2 then
        if e.choice < 0 or e.choice > 7 then r.reply = "cancel"; return end
        local mana = actions.selected(e)
        if mana < 0 or mana > math.min(100, e.mana) then r.reply = "refuse"; return end
        r.memo[0] = mana
        r.action, r.phase = "again", if mana > 0 then 3 else 5
    elseif e.phase == 3 then
        local rows: {string} = {}
        for i = 0, 8 do rows[i+1] = town(132011 + i) end
        rows[10], rows[11] = say(114032), say(114022)
        box.radio(r.box, say(114033), rows, 0)
        r.action, r.phase = "box", 4
    elseif e.phase == 4 then
        local mana = e.memo[0]
        if e.choice < 0 or e.choice > 9 then r.reply = "cancel"; return end
        if mana < 1 or mana > math.min(100, e.mana) then r.reply = "refuse"; return end
        r.mana = e.mana - mana
        finish(e, r, if e.choice == 9 then -1 else e.choice, mana)
    elseif e.phase == 6 then
        box.images(r.box, say(114006) .. say(if e.memo[1] == 1 then 114007 else "wog.14.noChange"),
            {"script14.jpg"}, {say("wog.14.objName")})
        r.action, r.phase = "box", 7
    elseif e.phase == 5 then
        finish(e, r, -1, 0)
    end
end
return {onLandmark=register, onAdventureQuery=actions.hint(hint), onVisit=actions.site(site, visit)}
