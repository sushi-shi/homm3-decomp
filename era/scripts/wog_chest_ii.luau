--!strict
--@script 47
--@option 31
-- WoG 31. The deed to a free mine, two tomes of knowledge, or gold and a scroll.
local api = require("./api")
local cache = require("./adventure_cache")
local wog = require("./wog")
local say = require("./text_wog_47").say
local MAGIC_ARROW = 15
-- Scrolls the original never calls living in this chest.
local still: {[number]: boolean} = {[24]=true,[25]=true,[26]=true,[35]=true,[38]=true,[39]=true,[40]=true}

local function enable(_: api.Coffers, r: api.CoffersResult)
    r.scrolls = true
end

local function fill(e: api.ChestFill, r: api.ChestFillResult)
    if e.subtype ~= 5 then return end
    r.rolls[0] = 1 + api.draw(0,4)         -- what the chest holds
    r.rolls[1] = 1 + api.draw(0,9)         -- the chance of a better scroll
    for tier = 1,5 do
        local found = wog.spell(function(id: number): boolean return e.level[id] == tier end)
        r.rolls[1+tier] = if found < 0 then MAGIC_ARROW else found
    end
    r.rolls[7] = if e.mines > 0 then 1 + api.draw(0,e.mines-1) else 0
    r.rolls[8] = api.draw(0,6)             -- the gold
    -- Two skills of the first version. Nothing reads them any more.
    api.draw(0,27)
    api.draw(0,27)
end

local function tomes(e: api.AdventureUse, r: api.AdventureUseResult): boolean
    local c = e.cache
    local pool: {number} = {}
    for id = 0,27 do
        if (c.mastery[id]==1 or c.mastery[id]==2) and (c.warfare==0 or id~=20 and id~=27) then
            table.insert(pool,id)
        end
    end
    if #pool < 2 then return false end
    wog.shuffle(pool)
    cache.choose(r, if e.offer.visit.human then 1 else 2-api.draw(0,1))
    local values: {[string]: string | number} = {}
    for i = 0,1 do
        local id = pool[#pool-i]
        local item = r.options[i]
        item.change.prize,item.change.prizeId = "skill",id
        item.after = say(131024,{Z4=e.name,Z3=c.skillNames[id]})
        cache.icon(r,i,20,3*id+3+c.mastery[id])
        values["Z"..(1+i)] = c.skillNames[id]
        values["Z"..(6+i)] = say(if c.mastery[id] == 1 then 131005 else 131006)
    end
    r.text = say(131009,values)
    return true
end

local function scroll(e: api.AdventureUse, r: api.AdventureUseResult)
    local site, c = e.offer.visit, e.cache
    local tier = math.clamp(site.level//10+1,1,5)
    local chance = c.rolls[1]+site.level%5
    if tier < 5 and chance >= 10 then tier += 1 end
    if tier < 5 and chance >= 14 then tier += 1 end
    local spell = c.rolls[1+tier]
    local gold = 100*c.rolls[8]+300
    if c.wealthy then gold *= 2 end
    local living = api.profile.wog_living_scrolls ~= nil and spell >= 10 and spell < 65 and not still[spell]
    local values = {Y5=gold,Y3=30*tier,Z1=c.spellNames[tier-1],Z2=say(if living then 131002 else 131001)}
    cache.choose(r, if site.human then 1 elseif c.available < 1 then 2 else 2-api.draw(0,1))
    r.text = say(131003,values)
    local a,b = r.options[0],r.options[1]
    a.change.payment.change[6], b.change.payment.change[6] = gold, gold
    a.change.prize,a.change.prizeId = "scroll",spell
    if c.available < 1 then a.denied = c.full end
    cache.icon(r,0,9,spell)
    if site.human then
        b.change.mana,b.after = 30*tier,say(131004,values)
        cache.icon(r,1,35,30*tier)
    else
        b.change.experience = 1500
        cache.icon(r,1,17,1500)
    end
end

local function chest(e: api.AdventureUse, r: api.AdventureUseResult)
    local site, c = e.offer.visit, e.cache
    if site.object ~= 101 or site.subtype ~= 5 then return end
    local fate = c.rolls[0]
    if fate == 1 then
        if c.mine >= 0 then
            cache.give(r)
            local a = r.options[0].change
            a.prize,a.prizeId = "mine",c.mine
            cache.icon(r,0,c.mineKind,c.mineIncome)
            r.text = say(131025,{Z1=c.mineName})
            return
        end
        fate = 2
    end
    if (fate == 2 or fate == 3) and tomes(e,r) then return end
    if fate >= 2 then scroll(e,r) else r.mode = "refuse" end
end

return {onCoffers=enable, onChestFill=fill, onAdventureUse=api.at(470,chest)}
