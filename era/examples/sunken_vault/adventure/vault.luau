--!strict
local E = require("../api/events")
local V = require("../api/visit")
local State = require("../api/state")
local C = require("../api/catalog")
local words = require("../api/text").sunken_vault

local gold, gems = C.resource.gold, C.resource.gems
local toll, small, large, guards = 750, 3, 7, 12
local offered, won = 1, 2
local vault = State.slots()
local refillDay = vault.counter() -- One date per buoy, shared by all players.

local function describe(site: E.LandmarkView): string
    local ready = refillDay.get(site.state)
    return if ready > site.day then words.empty({day = ready}) else words.full()
end

-- The computer trades surplus gold and never risks its army here.
local function canTrade(funds: number): boolean
    return funds >= toll + 3000
end

local function value(site: E.LandmarkView, visitor: E.Adventure): number
    if refillDay.get(site.state) > site.day then return 0 end
    return if canTrade(visitor.wallet.resources[gold]) then 300 else 0
end

local function visit(e: E.Visit, r: E.VisitResult)
    local ready = refillDay.get(e.state)
    if ready > e.day then
        r.prompt = words.empty({day = ready})
        return
    end

    local funds = e.wallet.resources[gold]
    if e.phase == 0 and e.human then
        V.menu(r, offered, words.offer())
        r.requireArmy = true
        r.choices[0] = words.trade({gold = toll, gems = small})
        r.choices[1] = words.fight({count = guards, gems = large})
        return
    end
    if e.phase == offered and e.choice == 1 then
        V.fight(r, won, C.creature.waterElemental, guards)
        return
    end

    local reward = small
    if e.phase == won and e.victory then
        reward = large
    elseif (e.phase == offered and e.choice == 0) or (not e.human and canTrade(funds)) then
        if funds < toll then
            r.prompt = words.poor({gold = toll})
            return
        end
        r.payment.change[gold] = -toll
    else
        r.reply = "cancel"
        return
    end

    -- The host commits the payment, gems and return date together.
    r.payment.change[gems] = V.credit(e, gems, reward)
    refillDay.set(r.state, e.day + 7)
    r.prompt = words.reward({gems = r.payment.change[gems]})
end

return V.site({
    attach = "buoy",
    name = words.name,
    describe = describe,
    value = value,
    visit = visit,
})
