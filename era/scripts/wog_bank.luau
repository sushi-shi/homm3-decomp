--!strict
--@setting 1
--@script 73
--@option always 105=setting
-- WoG 105 (script 73). The marketplace sends resources to other players and, with
-- the option, lends some. The Leprechaun bank owns lending when both are enabled.
local api = require("./api")
local changes = require("./changes")
local say = require("./text_wog_73").say
local GOLD = 6
local TOWN, MARKET, FLAG, BAD_LUCK = 22, 14, 10, 13

local function setup(_: api.Scenario, r: api.ScenarioResult, loans: number)
    r.transfers, r.smallLoans = true, loans ~= 0
end

local function morning(e: api.Turn, r: api.TurnResult)
    if e.phase == "begin" and e.subject == "summary" and e.lender == "loans"
        and e.player >= 0 and e.players[e.player].human then
        r.walk = "accounts"
    end
end

local function collect(e: api.Account, r: api.AccountResult)
    if e.lender ~= "loans" then return end
    r.post = true
    if e.resource < 0 or e.debt == 0 then return end
    -- Line 257 skips collection even when a Conflux has left the player below zero.
    local pay = math.min(e.wallet.resources[e.resource] // 2, e.debt)
    if pay <= 0 or not changes.pay(e.wallet, r.payment, e.resource, pay) then return end
    local function some(amount: number): string
        return `{amount} ` .. "{~>smalres.def:0:" .. e.resource .. "}"
    end
    r.notice = say("wog.105.loan.name") .. say("wog.endl") ..
        if pay == e.debt then say("wog.105.loan.paid", {taken=some(pay)})
        else say("wog.105.loan.collector", {taken=some(pay), owe=some(e.debt - pay)})
end

local function hint(e: api.TownNote, r: api.TownNoteResult)
    if e.kind ~= "income" then return end
    r.message = say("wog.105.transfer.hint")
    if e.lender == "loans" then r.message ..= " " .. say("wog.105.loan.hint") end
end

local function picture(r: api.BankVisitResult, slot: number, kind: number, id: number)
    r.pictures[slot].kind, r.pictures[slot].id = kind, id
end

local function finish(r: api.BankVisitResult, prompt: string)
    r.action, r.prompt = "finish", prompt
end

-- WOG_105_LeaveMarketMessage
local function leave(e: api.BankVisit, r: api.BankVisitResult, prompt: string)
    finish(r, prompt)
    picture(r, 0, TOWN+e.faction, MARKET)
end

type Question = "message" | "menu" | "resources" | "players" | "number"
type Step = "menu" | "resource" | "recipient" | "amount" | "all" | "borrow" | "terms" | "loan"
local function go(r: api.BankVisitResult, action: Question, phase: Step, prompt: string, title: string?)
    r.action, r.phase, r.prompt, r.title = action, phase, prompt, title or ""
end

local function visit(e: api.BankVisit, r: api.BankVisitResult)
    r.claimed = true
    local stock = e.wallet.resources
    local endl = say("wog.endl")
    local trade = say("wog.105.transfer.name") .. endl .. endl
    local loan = say("wog.105.loan.name") .. endl
    local kept = trade .. say("wog.105.transfer.cancel")
    local function named(kind: number): {[string]: string | number}
        return {resource=e.resources[kind], max=stock[kind]}
    end
    local function limit(kind: number): number
        return if kind == GOLD then (e.day+49)*100 else e.day//14 + 5
    end
    local function recipient(kind: number)
        go(r, "players", "recipient", trade .. say("wog.105.transfer.to", named(kind)))
    end
    local kinds, first = 0, -1
    for i = 7, 0, -1 do
        if stock[i] > 0 then kinds, first = kinds+1, i end
    end
    local kind = e.resource
    if e.phase == "start" then
        if not e.market then
            leave(e, r, say("wog.105.no_market"))
        elseif kinds == 0 and not e.lending then
            finish(r, trade .. say("wog.105.transfer.no_resources"))
            picture(r, 0, BAD_LUCK, 1)
        else
            go(r, "menu", "menu", say("wog.105.greeting"))
            local count = 0
            local function item(key: string)
                r.options[count] = say(key)
                count += 1
            end
            if e.lending then item("wog.105.borrow") end
            if kinds > 0 then
                item("wog.105.transfer_one")
                item("wog.105.transfer_all")
            end
            item("wog.105.cancel")
        end
    elseif e.phase == "menu" then
        local choice = e.choice - (if e.lending then 1 else 0)
        if kinds > 0 and choice == 0 then
            if kinds > 1 then
                go(r, "resources", "resource", trade .. say("wog.105.transfer.select"))
                for i = 0, 7 do r.offers[i] = math.max(0, stock[i]) end
            else
                recipient(first)
            end
        elseif kinds > 0 and choice == 1 then
            go(r, "players", "all", trade .. say("wog.105.transfer.all"))
        elseif e.lending and e.choice == 0 then
            if e.debt > 0 then
                leave(e, r, say("wog.105.loan.name") .. say("wog.105.loan.debt"))
                picture(r, 1, e.debtKind, e.debt)
            else
                go(r, "resources", "borrow", loan .. say("wog.105.loan.choice"))
                for i = 0, if e.mithril then 7 else 6 do r.offers[i] = limit(i) end
            end
        end
    elseif e.phase == "resource" then
        if e.choice < 0 then leave(e, r, kept) else recipient(e.choice) end
    elseif e.phase == "recipient" or e.phase == "amount" then
        if e.choice < 0 then
            leave(e, r, kept)
        elseif e.phase == "amount" and e.amount > 0 then
            local amount, to = math.max(0, math.min(e.amount, stock[kind])), e.recipient
            if amount == 0 then
                leave(e, r, kept)
                return
            end
            r.transfer.enabled, r.transfer.to, r.transfer.amount[kind] = true, to, amount
            finish(r, trade .. say("wog.105.transfer.confirm_one",
                {resource=`{amount} ` .. "{~>smalres.def:0:" .. kind .. "}", name=e.names[to]}))
            picture(r, 0, kind, amount)
            picture(r, 1, FLAG, to)
        else
            go(r, "number", "amount", say("wog.105.transfer.input", named(kind)), say("wog.105.transfer.name"))
        end
    elseif e.phase == "all" then
        if e.choice < 0 then
            leave(e, r, kept)
        else
            r.transfer.enabled, r.transfer.to = true, e.recipient
            -- Shortfalls from older saves always stay with the borrower.
            for i = 0, 7 do r.transfer.amount[i] = math.max(0, stock[i]) end
            finish(r, trade .. say("wog.105.transfer.confirm_all", {name=e.names[e.recipient]}))
            picture(r, 0, FLAG, e.recipient)
        end
    elseif e.phase == "borrow" then
        if e.choice < 0 then return end
        kind = e.choice
        go(r, "message", "terms", loan .. say("wog.105.loan.offer",
            {resource=e.resources[kind], max=`{limit(kind)} ` .. "{~>smalres.def:0:" .. kind .. "}"}))
        picture(r, 0, kind, limit(kind))
    elseif e.phase == "loan" and e.choice < 0 then
        leave(e, r, loan .. say("wog.105.loan.cancel"))
    elseif e.phase == "loan" and e.amount > 0 and e.amount <= limit(kind) then
        r.receive, r.debt = e.amount, e.amount*30//100 + e.amount
        finish(r, loan .. say("wog.105.loan.confirm"))
        picture(r, 0, kind, e.amount)
    elseif e.phase == "loan" and e.amount > 0 then
        go(r, "message", "terms", loan .. say("wog.105.loan.limit", {resource=e.resources[kind]}))
        picture(r, 0, kind, limit(kind))
    else
        go(r, "number", "loan", say("wog.105.loan.input", {resource=e.resources[kind], max=limit(kind)}),
            say("wog.105.loan.name"))
    end
end

return {onScenario=setup, onTurn=api.at(2900, morning), onAccount=collect, onTownNote=hint, onBankVisit=visit}
