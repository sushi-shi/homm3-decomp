--!strict
--@script 63
--@option 15
-- WoG 15 (script 63). Every hero may once buy seven stacks from its homeland,
-- the stronger the longer the game lasts or the higher the hero's level is.
local api = require("./api")
local actions = require("./visit_actions")
local school = require("./academies")
local say = require("./text_wog_63").say
local GOLD = 6

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 3 then r.name = say(115000) end
end

local function hint(e: api.LandmarkView): string?
    if e.site == 3 then return say(if e.personal[0] == 1 then 115001 else 115000) end
    return nil
end

-- Line 58.
local function offer(e: api.Visit, r: api.VisitResult)
    local level, age = e.level//3, e.day//7//2
    local best = math.clamp(math.max(level, age), 0, 6)
    local elite = if level < age then e.day//7%2 else level%3
    local price, stacks = 0, 0
    for i = 0, 6 do
        local tier, upgraded = api.draw(0,best), api.draw(0,1)
        if tier == best and elite == 0 then upgraded = 0 end
        price += e.costs[e.roster[tier+7*upgraded]]*(17-2*tier-upgraded)
        stacks = stacks*14 + tier+7*upgraded
    end
    school.ask(r, 1, say(115003,{Z141=e.heroName, Y4=price}), {GOLD,price})
    r.memo[0], r.memo[1] = stacks, price
end

local function visit(e: api.Visit, r: api.VisitResult)
    if not e.human then
        local unit = e.troops[5].unit
        if unit == -1 then unit = api.draw(159, 173) end
        if e.personal[0] == 1 or e.health[unit] <= 0 or e.costs[unit] < 0 then return end
        -- A purchase by a player halves the strength for the whole map, once.
        local count = math.max(1, (if e.daily == 0 then 300 else 150) // e.health[unit])
        if unit > 159 and unit < 164 then count = 1 end
        -- Prefer a separate stack, even in the last slot. With no opening
        -- the sixth slot already contains the species that set the price.
        local destination = 5
        for slot = 0, 6 do
            if e.troops[slot].unit == -1 then
                destination = slot
                break
            end
        end
        local current, order = e.troops[destination], r.stacks[destination]
        if current.count > 2147483647 - count then return end
        if current.unit < 0 then
            order.kind, order.unit, order.count = "recruit", unit, count
        else
            order.kind, order.count = "adjust", count
        end
        r.payment.change[GOLD] = -math.min(math.max(0, e.wallet.resources[GOLD]), e.costs[unit]*count)
        r.personal[0] = 1
    elseif e.phase == 0 then
        if e.personal[0] == 1 then r.prompt = say(115002,{Z141=e.heroName}); return end
        offer(e, r)
    elseif e.choice == 0 then
        r.prompt = say(115004)
    else
        local stacks, price = e.memo[0], e.memo[1]
        if e.wallet.resources[GOLD] < price then
            school.show(r, say(115005,{Y4=price}), {GOLD,price})
            return
        end
        for i = 6, 0, -1 do
            local kind = stacks%14
            stacks //= 14
            r.hire[i], r.hired[i] = e.roster[kind], 17-2*(kind%7)-kind//7
        end
        r.payment.change[GOLD], r.personal[0], r.daily = -price, 1, 1
    end
end
return {onLandmark=register, onAdventureQuery=actions.hint(hint), onVisit=actions.site(3, visit)}
