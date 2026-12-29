--!strict
local E = require("../api/events")
local V = require("../api/visit")
local C = require("../api/catalog")
local words = require("../api/text").sunken_vault

local gold, gems = C.resource.gold, C.resource.gems
local toll, small, large, guards = 750, 3, 7, 12
local offered, won = 1, 2
local refillDay = 0 -- One date per well, shared by all players.

local function describe(site: E.LandmarkView): string
    local ready = site.state[refillDay]
    return if ready > site.day then words.empty({day = ready}) else words.full()
end

local function visit(e: E.Visit, r: E.VisitResult)
    local ready = e.state[refillDay]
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

    -- The computer trades surplus gold and never risks its army here.
    local reward = small
    if e.phase == won and e.victory then
        reward = large
    elseif (e.phase == offered and e.choice == 0) or (not e.human and funds >= toll + 3000) then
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
    r.state[refillDay] = e.day + 7
    r.prompt = words.reward({gems = r.payment.change[gems]})
end

return V.site({
    id = V.sites.well,
    name = words.name,
    attach = "well",
    describe = describe,
    visit = visit,
})
