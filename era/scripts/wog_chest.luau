--!strict
--@script 49
--@option 29
-- WoG 29, chests of the first new type.
local api = require("./api")
local cache = require("./adventure_cache")
local say = require("./text_wog_49").say
local material = {[1]=129001, [3]=129002, [4]=129003, [5]=129004}
local spell = {[0]=73,71,45,54}
local resources: {[number]: boolean} = {[2]=true,[5]=true,[7]=true,[9]=true,[12]=true,[15]=true}
local TRAPPED = 0

local function enable(_: api.Coffers, r: api.CoffersResult)
    r.traps = true
end

local function fill(e: api.ChestFill, r: api.ChestFillResult)
    if e.subtype ~= 1 then return end
    r.rolls[0] = 2 + api.draw(0,2)     -- the gold in units of 500
    r.rolls[1] = api.draw(0,99)        -- the chance of 2500 or 3000
    r.rolls[2] = 2 + api.draw(0,3)     -- the resource
    r.rolls[3] = api.draw(0,99)        -- Attack or Spell Power for 2000
    r.rolls[4] = 31 + api.draw(0,3)    -- the skill for more
    r.rolls[5] = api.draw(0,3)         -- the trap
    r.artifacts = true                 -- a treasure, then a minor artifact
end

-- The contents follow from the place: x and y modulo 4 give one of 16 kinds.
local function chest(e: api.AdventureUse, r: api.AdventureUseResult)
    local site = e.offer.visit
    if site.object ~= 101 or site.subtype ~= 1 then return end
    local v = e.cache.rolls
    if v[0] == 0 then r.mode = "refuse"; return end
    local amount = if v[1] < 2 then 6 elseif v[1] > 92 then 5 else v[0]
    if e.cache.wealthy then amount *= 2 end
    local place = (site.y%4)*4 + site.x%4
    local a,b = r.options[0].change,r.options[1].change
    if place == TRAPPED then
        if cache.needRoom(e.cache, r, 2) then return end
        local cloud: string
        if e.cache.mastery[9] == 3 or e.cache.mastery[24] == 3 then
            cloud = say(if e.cache.mastery[24] == 3 then 129010 else 129011)
        else
            a.curses = bit32.lshift(1,v[5])
            cloud = say(129006+v[5])
        end
        cache.give(r)
        a.prize = "artifacts"
        cache.icon(r,0,8,v[6])
        cache.icon(r,1,8,v[7])
        r.text = say(129012,{Z326=cloud})
        return
    elseif not resources[place] then
        -- The dearest upgrade that costs no more than half as much again as the gold.
        local best,slot = 0,-1
        for i = 0,6 do
            local t = site.army[i]
            if t.unit < 0 or t.count <= 0 or e.cache.upgrades[i] < 0 then continue end
            local cost = e.cache.prices[i] * t.count
            if cost > best and cost <= 750*amount then best,slot = cost,i end
        end
        if slot >= 0 then
            cache.choose(r, if best >= 1000 then 2 else 1)
            a.payment.change[6] = 500 * amount
            b.prize, b.prizeId = "upgrade", slot
            cache.icon(r,0,6,500*amount)
            cache.icon(r,1,21,65536*math.min(32767,site.army[slot].count)+e.cache.upgrades[slot])
            r.text = say(129000)
            return
        end
    end
    cache.choose(r, if site.level >= 5 then 2 else 1)
    local resource = if v[2] == 2 then 1 else v[2]
    local skill = if amount <= 2 then 3 elseif amount == 3 then 1
        elseif amount == 4 then (if v[3] < 50 then 0 else 2) else v[4]-31
    a.payment.change[resource] = 2 * amount
    b.primary[skill] = if amount >= 5 then 2 else 1
    cache.icon(r,0,resource,2*amount)
    cache.icon(r,1,31+skill,b.primary[skill])
    r.text = say(129005,{Z326=say(material[resource])})
end

local function curses(e: api.ChestCurse, r: api.ChestCurseResult)
    for i = 0,3 do
        if bit32.btest(e.mask,bit32.lshift(1,i)) then r.spells[i] = spell[i] end
    end
    r.duration = 255
end

return {onCoffers=enable, onChestFill=fill, onAdventureUse=api.at(490,chest), onChestCurse=curses}
