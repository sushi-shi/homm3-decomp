--!strict
--@library
-- WoG script helpers shared across object, economy and battle modules.
local api = require("./api")
local say = require("./text_wog_9000_wog_stdlib").say

-- WOG_GetMaxPrimarySkillValue checks for GEM's prima plugin.
local maxPrimary = if api.profile.gem_fixes ~= nil then 249 else 99

-- Legal guild levels are independent of what a town has built.
local function guildCeiling(faction: number): number
    if faction < 0 or faction > 8 then return 0 end
    if faction == 0 then return 4 end -- Castle
    if faction == 6 or faction == 7 then return 3 end -- Stronghold, Fortress
    return 5
end

-- The original shuffles by drawing a partner from the rest for every place,
-- also for the last one.
type Roll = (number, number) -> number
local function shuffle<T>(list: {T}, roll: Roll?)
    if #list <= 1 then return end
    local draw = roll or api.draw
    for i = 1,#list do
        local j = 1 + draw(i-1,#list-1)
        list[i],list[j] = list[j],list[i]
    end
end

-- WOG_GENERATE_SPELL: shuffle all 70 spells and take the first that fits.
-- Titan's Lightning Bolt belongs to its artifact and is never drawn.
local function spell(accepts: (number) -> boolean, roll: Roll?): number
    local all: {number} = {}
    for id = 0,69 do table.insert(all,id) end
    shuffle(all, roll)
    for _,id in all do
        if id ~= 57 and accepts(id) then return id end
    end
    return -1
end

-- WOG_ShowNewWoGObjectInfo: the name, and whether the site was visited once the player has been there.
local function siteHint(option: number, seen: boolean, visited: boolean): string
    local name = say("wog." .. tostring(option) .. ".objName")
    if not seen then return name end
    return name .. "\n\n" .. say(if visited then "wog.visited" else "wog.notVisited")
end

local function valid(id: number): boolean
    return id >= 0 and id <= 196 and id ~= 122 and id ~= 124 and id ~= 126 and id ~= 128
        and (id < 145 or id > 149) and (id < 160 or id > 163) and (id < 174 or id > 191)
end

local function axis(n: number): number
    return if n < 1 or n > 255 then 255 else n
end

local function seed(value: number, x: number, y: number, z: number): number
    return (value*255*axis(x)*255*axis(y) + (if z < 1 then value else z))%4294967296
end

-- Build the eligible pool once. An empty set can occur with a restricted
-- roster, so the caller can keep the current creature in that case.
local function unit(draw: number, accepts: (number) -> boolean): number
    local pool: {number} = {}
    for id = 0,196 do
        if valid(id) and accepts(id) then table.insert(pool, id) end
    end
    return if #pool == 0 then -1 else pool[1 + draw % #pool]
end

local function replaceable(count: number, custom: boolean, fixed: boolean, disposition: number): boolean
    -- 9000 wog, lines 1902-1912. Only a fixed single creature is
    -- protected by its quantity. Other scripts can leave empty stacks.
    return not custom and not (count == 1 and fixed)
        and disposition ~= 0 and disposition ~= 10
end

local function range(x: number, y: number, z: number, targetX: number, targetY: number, targetZ: number): number?
    return if z == targetZ then (x-targetX)^2 + (y-targetY)^2 else nil
end

return table.freeze({maxPrimary=maxPrimary, guildCeiling=guildCeiling, siteHint=siteHint, seed=seed, shuffle=shuffle, spell=spell, valid=valid, unit=unit, replaceable=replaceable, range=range})
