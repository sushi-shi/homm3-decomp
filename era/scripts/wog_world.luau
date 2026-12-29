--!strict
--@setting 1151
--@script 78
--@option 140&1 137&2 138&4 165&8 139&16 242&32 143&64 142&128 252&256 248&512 141&1024 196=1 196&2048=0
--@without 196
-- WoG Scripts 78, lines 1292-2020. The parts of WoGification with their own
-- options. The tables of new buildings are in wogify_passes.
local api = require("./api")
local passes = require("./wogify_passes")
local say = require("./text_wog_78").say
local replaceable = require("./wog").replaceable

local stacks, ghosts, artifacts, terrain, scrolls, messages = 16, 32, 64, 128, 256, 512

local function buildings(e: api.ConversionPass, r: api.ConversionPassResult)
    -- Dragon Fly Hives are also replaced without WoG 195.
    if api.profile.wogify == nil then passes.fill(e, r, nil) end
end

local function plan(e: api.WorldPlan, r: api.WorldPlanResult, s: number)
    r.monsters = bit32.btest(s, stacks + ghosts)
    r.artifacts = bit32.btest(s, artifacts)
    r.terrain = bit32.btest(s, terrain)
    r.banners = r.artifacts and e.trained
    r.scrolls = bit32.btest(s, scrolls)
    if bit32.btest(s, messages) then
        local function show(b: api.Box, key: string, image: string)
            b.kind, b.text, b.caption = "line", say(key .. ".top"), say(key .. ".below")
            b.images[0], b.hints[0] = image, say(key .. ".hint")
        end
        show(r.before, "wog.248.before", "wogoption2.bmp")
        show(r.after, "wog.248.after", "wogoption.bmp")
    end
end

local function relics(e: api.MapOptions, r: api.MapOptionsResult, s: number)
    if not bit32.btest(s, artifacts) then return end
    local function enable(id: number)
        if r.artifacts[id] < 0 then r.artifacts[id] = 0 end
    end
    if e.commanders then
        for i = 146, 155 do enable(i) end
    end
    if e.trained then enable(156) else r.artifacts[156] = 1 end
    for _, i in {157, 159, 160} do enable(i) end
    r.artifacts[158] = 1
end

local function quality(e: api.Artifact, r: api.ArtifactResult, s: number)
    if not bit32.btest(s, artifacts) then return end
    if e.id == 155 or e.id == 157 then r.rarity = 3 end
end

-- Artifacts of a class seen since the last replacement, and how often the
-- three artifacts were placed that appear at most twice.
local commander, relic, major, minor, combo, shields, rings, axes = 0, 1, 2, 3, 4, 5, 6, 7

local function start(_: api.WorldItems, r: api.WorldItemsResult)
    r.counters[commander] = api.draw(0, 5)
    r.counters[relic] = api.draw(0, 5)
    r.counters[major] = api.draw(0, 7)
    r.counters[minor] = api.draw(0, 9)
    r.counters[combo] = api.draw(0, 3)
end

local function item(e: api.WorldItem, r: api.WorldItemResult)
    local id, class, n = e.id, e.quality, r.counters
    if id < 7 or id == 128 or id >= 141 or e.banned or e.custom then return end
    if id >= 129 then
        n[combo] += 1
        -- The axe is banned everywhere else. Only its option keeps it from the map.
        local banned = bit32.btest(api.profile.wog_artifact_bans or 0, 2^22)
        if n[combo] >= 5 and n[axes] < 2 and not banned then
            r.id = 158
            n[axes] += 1
            n[combo] = 0
        end
        return
    end
    if class == 16 then
        n[relic] += 1
        if n[relic] < 5 then return end
        -- 141 to 143 are only found here: no option takes away the mark that keeps
        -- them from every random choice of the game.
        local pool: {number} = {}
        for _, new in {{141, 13}, {142, 14}, {143, 15}, {159, 23}, {160, 24}} do
            local banned = bit32.btest(api.profile.wog_artifact_bans or 0, 2^new[2])
            if e.available[new[1]] and not banned then table.insert(pool, new[1]) end
        end
        if #pool > 0 then
            r.id = pool[1 + api.draw(0, #pool - 1)]
            n[relic] = 0
        end
        return
    end
    local officers = e.commanders and e.available[146]
    if class == 8 then
        n[major] += 1
        local shield, ring = e.available[157], officers and e.available[155]
        if n[major] >= 8 and (shield or ring) then
            local pick = api.draw(0, if shield and ring then 1 else 0)
            local new, count = 157, shields
            if not shield or pick == 1 then new, count = 155, rings end
            if n[count] < 2 then r.id = new end
            n[count] += 1
            -- After the second one every further major artifact draws again.
            if n[count] <= 2 then n[major] = 0 end
        end
    elseif class == 4 then
        n[minor] += 1
        if n[minor] >= 10 and e.available[156] then
            r.id = 156
            n[minor] = 0
        end
    end
    if r.id >= 0 or not officers then return end
    if class >= 2 and class <= 8 then n[commander] += 1 end
    if n[commander] >= 5 then
        r.id = 146 + api.draw(0, 8)
        -- From now on random minor artifacts can be this one too.
        r.minor = true
        n[commander] = 0
    end
end

local elites: {[number]: {number}} = {
    [13] = {150, 2}, [27] = {151, 2}, [41] = {152, 2}, [55] = {153, 2}, [83] = {155, 2},
    [97] = {156, 2}, [111] = {157, 2}, [131] = {158, 2}, [134] = {133, 1}, [135] = {132, 2},
}
-- Level, highest roll, new unit, divisor of the count
local recruits = {
    {3, 4, 173, 1}, {3, 11, 192, 2},
    {4, 2, 164, 1}, {4, 5, 165, 1}, {4, 8, 166, 1}, {4, 11, 167, 1},
    {5, 2, 169, 1}, {5, 5, 170, 1}, {5, 8, 171, 1}, {5, 15, 194, 1},
    {6, 7, 172, 1}, {6, 15, 168, 2}, {6, 23, 195, 1}, {6, 30, 193, 1},
}

local function stack(e: api.WorldStack, r: api.WorldStackResult, s: number)
    local roll = api.draw(0, 99)
    if roll >= 50 or not replaceable(e.count, e.custom, e.locked, e.mood) or e.unit > 144 then return end
    local function become(unit: number, divisor: number)
        r.unit, r.count = unit, math.max(1, e.count // divisor)
    end
    if e.width < 80 then roll //= 2 end
    local level = e.tier + 1
    if bit32.btest(s, ghosts) and level == 3 and roll >= 12 and roll <= 16 then become(159, 2) end
    if not bit32.btest(s, stacks) then return end
    for _, row in recruits do
        if row[1] == level and roll <= row[2] then
            become(row[3], row[4])
            break
        end
    end
    local elite = elites[e.unit]
    if elite then become(elite[1], elite[2]) end
    local third = api.draw(0, 2)
    if e.unit == 69 then
        if third < 2 then become(154, 2) else become(196, 4) end
    end
end

local grounds = {222, 21, 224, 226, 227, 228, 229, 46, 231}

local function patch(e: api.TerrainPatch, r: api.TerrainPatchResult)
    r.x = api.draw(0, e.width - 4)
    r.y = api.draw(0, e.width - 4)
    r.land = grounds[1 + api.draw(0, 8)]
    r.single = r.land == 21 or r.land == 46
    r.water = 225
end

local function banner(e: api.BankBanner, r: api.BankBannerResult)
    r.banners = api.draw(0, 1) + (if e.object == 25 then 1 else 0)
end

local function scroll(e: api.WorldScroll, r: api.WorldScrollResult)
    -- Standard treasure cannot carry a scroll's custom guards or text.
    if e.spell < 0 or e.level < 1 or e.level > 2 or e.guarded then return end
    if api.draw(0, 1) == 0 then
        local roll = api.draw(0, 99)
        if roll > 94 then
            r.action = "artifact"
        else
            r.action = "chest"
            r.amount = if roll <= 31 then 2 elseif roll <= 63 then 3 else 4
        end
    else
        r.action, r.amount = "gold", 5 + api.draw(0, 5)
    end
end

local function bottle(e: api.LostBottle, r: api.LostBottleResult)
    r.text = if e.message == "" then say("wog.138.lostBottle0") else say("wog.138.lostBottle1", {info = e.message})
end

return {onConversionPass = buildings, onWorldPlan = plan, onWorldItems = start, onWorldItem = item,
        onWorldStack = stack, onTerrainPatch = patch, onBankBanner = banner, onWorldScroll = scroll, onLostBottle = bottle,
        onMapOptions = relics, onArtifact = quality}
