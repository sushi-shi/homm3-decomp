--!strict
--@option 724
-- ERA Scripts 724. Each resource has its own credit limit, rate and payment.
local api = require("./api")
local button = require("./text_buttons").say
local say = require("./text_es724").say
local window = require("./window")
local loans = require("./loans")

local function setup(_: api.Scenario, r: api.ScenarioResult)
    r.bank = true
end

local function morning(e: api.Turn, r: api.TurnResult)
    if e.phase == "begin" and e.subject == "summary" and e.lender == "bank"
        and e.player >= 0 and e.players[e.player].human then
        r.walk = "accounts"
    end
end

-- Lines 684 to 686 cut the rate after one digit.
local function percent(divisor: number): string
    return `{100 // divisor},{100 % divisor * 10 // divisor}%`
end
local function text(e: api.TownNote, r: api.TownNoteResult)
    if e.kind == "marketplace" then r.message = say("opt724.tnob") end
end

-- The button of the town screen, bank.btn. It only answers to the left button without a key.
local function buttons(e: api.ScreenControls, r: api.ScreenControlsResult)
    if e.screen ~= "town" then return end
    local one = r.items[r.count]
    one.name, one.sprite = "Bank", "opt724bb.def"
    -- 208: a right click shows nothing.
    one.hint, one.help = button("opt724.button"), ""
    one.x, one.y, one.width, one.height = 163, 412, 64, 21
    r.count += 1
end

local function press(e: api.ScreenCommand, r: api.ScreenCommandResult)
    if e.button == "Bank" and e.device == "left" and not e.down
        and not (e.shift or e.ctrl or e.alt) then r.action, r.panel = "panel", "bank" end
end

local GOLD = 6
local NOTHING = "opt724tr.def"

-- ES_724_PrepareDlg, lines 276 to 538. Page -1 has the standard loans of every
-- resource, 0 to 6 the seven loans for one, 7 to 11 a targeted loan.
type Order = "cancel" | "page" | "cash" | "repay" | "target"
local function office(e: api.BankOffice, answer: api.BankOfficeResult)
    local r, page = answer.view, e.page
    local main, targeted = page < 0, page > 6
    answer.claimed = true
    answer.clerk = if e.clerk == 0 then api.draw(0, 10) + 1 else e.clerk
    local function bind(item: number, order: Order, line: number?, row: number?)
        local control = answer.buttons[answer.count]
        control.item, control.order, control.line, control.row = item, order, line or 0, row or 0
        answer.count += 1
    end
    if main then bind(9, "cancel") else bind(9, "page", -1) end
    if targeted then bind(115, "target", page - 7) end
    local welcome = say("opt724.h008", {ClerkName = say("opt724.cnm" .. (answer.clerk - 1)), CityName = e.name})
    local empty = say("opt724.tfil")
    local function hints(first: number, count: number, head: number, words: string)
        for i = first, first + count - 1 do window.hint(r, i, words) end
        if head > 0 then window.hint(r, head, words) end
    end
    local function option(item: number, sprite: string, on: boolean)
        window.sprite(r, item, sprite)
        window.enable(r, item, on)
    end

    window.text(r, 7, say("opt724.t007", {CityName = e.name}))
    window.text(r, 8, welcome)
    hints(1, 7, 8, welcome)
    window.sprite(r, 9, if main then "opt724ex.def" else "opt724re.def")
    window.hint(r, 9, say(if main then "opt724.h09x" else "opt724.h09a"))
    window.frame(r, 10, if targeted then page - 4 else 0)
    window.hint(r, 10, say(if targeted then "opt724.h030" else "opt724.h010"))
    window.hint(r, 20, say("opt724.h020"))
    window.hint(r, 30, say("opt724.h030"))
    window.hint(r, 115, say("opt724.h115"))
    option(115, if targeted then "opt724ok.def" else NOTHING, targeted)

    -- The debts and what a payment that is missed costs.
    hints(220, 7, 21, say("opt724.h22x"))
    hints(230, 7, 22, say("opt724.h23x"))
    hints(240, 6, 23, say("opt724.h24x"))
    window.hint(r, 246, say("opt724.h246"))
    for i = 0, 6 do
        local debt, due = e.book.lines[i].debt, e.book.lines[i].due
        local able = e.offers.cash[i].payoff > 0
        if able then bind(200+i, "repay", i) end
        window.enable(r, 200+i, able)
        window.hint(r, 200+i, say(if able then "opt724.h20x" elseif debt > 0 then "opt724.h20a" else "opt724.h20n"))
        window.text(r, 220+i, if debt > 0 then debt else empty)
        window.text(r, 230+i, if debt > 0 and due > 0 then due else empty)
        window.text(r, 240+i, say(if i == 0 or i == 2 then "opt724.t240" elseif i == GOLD then "opt724.t246" else "opt724.t241"))
    end

    -- The loans: their amounts, daily payments and the rate or the whole debt.
    window.frame(r, 13, if main then 2 else 3)
    hints(100, 7, 0, say(if main then "opt724.h10x" elseif targeted then "opt724.h030" else "opt724.h10a"))
    hints(120, 7, 11, say("opt724.h12x"))
    hints(130, 7, 12, say("opt724.h13x"))
    hints(140, 7, 13, say(if main then "opt724.h14x" else "opt724.h14a"))
    local row = 0
    local function offer(kind: number, on: boolean, amount: string, daily: string, last: string)
        option(100+row, "opt724c" .. kind .. ".def", on)
        window.text(r, 120+row, amount)
        window.text(r, 130+row, daily)
        window.text(r, 140+row, last)
        row += 1
    end
    for i = 0, 6 do
        if main then
            local rows = e.offers.cash[i].rows
            local last = 6
            while last > 0 and rows[last].receive == 0 do last -= 1 end
            local least, most = rows[0], rows[last]
            if most.receive <= 0 then
                offer(i, false, empty, empty, empty)
                continue
            end
            local amount, daily = tostring(most.receive), tostring(most.daily)
            if i == GOLD then
                amount, daily = ".. " .. amount, ".. " .. daily
            else
                if most.receive > least.receive then amount = `{least.receive} .. {amount}` end
                if most.daily > least.daily then daily = `{least.daily} .. {daily}` end
            end
            offer(i, true, amount, daily, percent(e.book.lines[i].divisor))
            bind(100+i, "page", i)
            continue
        end
        local loan = if targeted then e.offers.targets[page-7].rows[i] else e.offers.cash[page].rows[i]
        if loan.receive > 0 then
            if not targeted then bind(100+i, "cash", page, i) end
            offer(if targeted then i else page, true, tostring(loan.receive), tostring(loan.daily), tostring(loan.owe))
        elseif not targeted then
            offer(page, false, empty, empty, empty)
        end
    end
    while row < 7 do
        option(100+row, NOTHING, false)
        for column = 120, 140, 10 do window.text(r, column+row, empty) end
        row += 1
    end

    -- The targeted loans are only on the first page.
    local sprites = {[0] = "opt724c7.def", "opt724c8.def", "opt7247" .. e.faction .. ".def", "opt724c9.def", "opt724cm.def"}
    for i = 0, 4 do
        local open = main and e.offers.targets[i].ready
        option(107+i, if main then sprites[i] else NOTHING, open)
        if open then bind(107+i, "page", 7+i) end
        window.hint(r, 107+i, say("opt724.h" .. (107+i)))
    end
    option(30, if main then "opt724tm.def" else NOTHING, main)
end

-- ES_724_Notification, lines 650 to 680. The numbers are the resource, the old
-- and the new divisor.
local function notice(e: api.Window, r: api.WindowResult)
    if e.action == "open" then
        local before, after = e.values[1], e.values[2]
        window.sprite(r, 20, "opt724c" .. e.values[0] .. ".def")
        window.text(r, 11, say(if before < after then "opt724.mr01" else "opt724.mr02"))
        -- The translated connectors share the full row with both rates.
        window.place(r, 12, 22, 186, 48, 20)
        window.place(r, 13, 70, 184, 56, 20)
        window.place(r, 14, 126, 186, 44, 20)
        window.place(r, 15, 170, 184, 56, 20)
        window.place(r, 16, 226, 186, 16, 20)
        window.text(r, 12, say("opt724.mr12"))
        window.text(r, 13, percent(before))
        window.text(r, 14, say("opt724.mr14"))
        window.text(r, 15, percent(after))
        window.text(r, 16, say("opt724.mr16"))
        for item = 13, 15, 2 do window.color(r, item, if before < after then 15 else 27) end
    elseif e.action == "release" and (e.item == 20 or e.item == 21) then
        r.close = "accept"
    end
end

local function answer(e: api.Window, r: api.WindowResult)
    if e.window == "bankRate" then
        notice(e, r)
    end
end
return { onTownNote = text, onScenario = setup, onTurn = api.at(1100, morning), onAccount = loans.collect,
    onLoanBook = loans.offers, onBankOffice = office,
    onScreenControls = buttons, onScreenCommand = press, onWindow = answer }
