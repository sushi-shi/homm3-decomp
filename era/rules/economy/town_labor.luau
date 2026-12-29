--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local W = require("../api/world")
local State = require("../api/state")
local words = T.workforce

-- The gold that former troops earn a town each day, whoever rules it.
local wages = State.town("workforce.wages")
local most = 2147483647

local function earned(town: W.Town, amount: number)
    wages:set(town, math.min(most, wages:get(town) + amount))
end

-- Recruits a computer town has no room for go to work. Dwelling Limits
-- calls this for each dwelling.
local function retire(town: W.Town, unit: W.Creature, count: number)
    if unit.fightValue <= 0 or count <= 0 then return end
    earned(town, G.measure("growth", unit.fightValue, {of = "workforce", rank = W.game.difficulty, quantity = count}))
end

local function number(e: E.TownNumber, r: E.TownNumberResult)
    if e.what == "income" and e.town then r.value = math.min(most, r.value + wages:get(e.town)) end
end

local function button(e: E.ScreenControls, r: E.ScreenControlsResult)
    if e.screen ~= "town" or r.count >= #r.items then return end
    local control = r.items[r.count]
    control.name = "Labor"
    control.sprite = "peons.def"
    control.hint = words.hint()
    control.help = words.help()
    control.x = 214
    control.y = 434
    control.width = 18
    control.height = 18
    control.optional = true
    r.count += 1
end

-- The visitor can offer troops only when nobody defends the town. A hero
-- must keep a stack.
local function hire(town: W.Town, owner: W.Player)
    local ui, now = W.ui, wages:get(town)
    local lord: W.Hero? = town.garrison
    local army = if lord then lord.army else town.army
    if not army or #army.troops == 0 then
        lord = town.visitor
        army = if lord and lord.owner == owner then lord.army else nil
    end
    local troops = if army then army.troops else {}
    local rows: {string}, choices: {{troop: W.Troop, pay: number}} = {}, {}
    if #troops >= 2 or not lord then
        for _, troop in ipairs(troops) do
            local unit, count = W.game:creature(troop.creature), troop.count
            if not unit or unit.fightValue <= 0 or not troop.free then continue end
            local pay = G.measure("reward", unit.fightValue, {creature = unit.id, quantity = count})
            if pay < 1 or pay > most - now then continue end
            table.insert(choices, {troop = troop, pay = pay})
            table.insert(rows, words.offer({count = count, units = G.name("units", unit.id), wages = pay}))
        end
    end
    if #rows == 0 then
        ui:message(words.noGroup({wages = now}))
        return
    end
    local marked = ui:check(words.confirm({wages = now}), rows)
    if #marked == 0 then return end
    if lord and #marked == #troops then
        ui:message(words.keepTroops())
        return
    end
    local total = 0
    for _, row in ipairs(marked) do total += choices[row].pay end
    if total > most - now then return end
    for _, row in ipairs(marked) do choices[row].troop.count = 0 end
    earned(town, total)
    ui:refresh()
end

local function open(town: W.Town?, owner: W.Player?): boolean
    if not town or not owner then return false end
    if town.owner == owner then hire(town, owner) end
    return true
end

local function press(e: E.Clicked, r: E.ClickedResult)
    r.handled = open(e.town, e.player)
end

local function shortcut(e: E.KeyPressed, r: E.KeyPressedResult)
    r.handled = open(e.town, e.player)
end

return table.freeze({button = button, press = press, shortcut = shortcut, number = number, retire = retire})
