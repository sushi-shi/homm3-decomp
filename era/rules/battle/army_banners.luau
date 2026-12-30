--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local N = require("../api/numbers")
local W = require("../api/world")
local State = require("../api/state")
local Reports = require("./rank_report")
local Training = require("./troop_training")
type Saved = State.Saved<W.Hero, Training.Order>

local ui = W.ui
local banners, order = Training.banners, Training.banner
-- What a player can choose for all banners: one of the nine orders, or these.
type Choice = number
local choice = table.freeze({save = 10, recall = 11, cancel = 12})

-- The order that the banner in each place had when the player saved them.
local saved: {Saved} = {}
for slot = 1, 7 do saved[slot] = State.hero("banner_orders.saved." .. tostring(slot)) end

local function refusal(row: Reports.Phrase): string
    return W.game:cell("zcrexp.txt", row, Reports.column.text :: Reports.Column) or ""
end

-- One banner goes back to its hero. The last one takes its order along.
local function take(hero: W.Hero, slot: number): boolean
    for _, troop in ipairs(hero.army.troops) do
        local count = banners:get(troop)
        if troop.slot ~= slot or count < 1 then continue end
        if not hero:stow(C.item.warlordsBanner) then return false end
        banners:set(troop, count - 1)
        if count == 1 then order:set(troop, Training.order.none) end
        return true
    end
    return false
end

-- Ctrl with a click on the hero gives one order to all banners. A stack
-- without a banner has no order, and saving forgets its place.
local function orders(e: E.Clicked, r: E.ClickedResult)
    local hero = e.hero
    if not hero or not e.player or hero.owner ~= e.player then return end
    r.handled = true
    local text, bearers = T.banner_orders, {} :: {W.Troop}
    for _, troop in ipairs(hero.army.troops) do
        if banners:on(troop) then table.insert(bearers, troop) end
    end
    if #bearers == 0 then
        ui:message(text.unequipped({hero = hero.name}), {C.picture.artifact, C.item.warlordsBanner})
        return
    end
    local row: Choice? = ui:radio(text.choose({hero = hero.name}), {
        text.health(), text.attack(), text.defense(), text.damage(), text.speed(), text.training(),
        text.piercing(), text.guard(), text.response(), text.save(), text.recall(), text.cancel(),
    }, choice.cancel)
    if not row or row == choice.cancel then return end
    if row == choice.save then
        for _, field in ipairs(saved) do field:set(hero, Training.order.none) end
    end
    for _, troop in ipairs(bearers) do
        local kept = saved[troop.slot]
        if row == choice.save then
            kept:set(hero, order:get(troop))
        elseif row ~= choice.recall then
            order:set(troop, row)
        elseif kept:on(hero) then
            order:set(troop, kept:get(hero))
        end
    end
    ui:refresh()
end

-- The banner that hangs on the mouse pointer goes to the stack that the
-- player clicks. A stack can bear one kind of order only, so a second banner
-- comes just with other troops.
local function hoist(e: E.Clicked, r: E.ClickedResult)
    local hero, held = e.hero, ui.held
    if held < C.item.first or not hero or hero.owner ~= e.player then return end
    r.handled = true
    if held ~= C.item.warlordsBanner then
        ui:message(refusal(Reports.phrase.wrongArtifact))
        return
    end
    for _, troop in ipairs(hero.army.troops) do
        if troop.slot ~= e.slot + 1 then continue end
        if banners:on(troop) then
            ui:message(refusal(Reports.phrase.bannerThere))
        elseif ui:release() then
            banners:set(troop, 1)
            order:set(troop, Training.order.health)
            ui:refresh()
        end
        return
    end
end

-- Ctrl with a right click on a stack takes one of its banners off.
local function takeOne(e: E.Clicked, r: E.ClickedResult)
    local hero = e.hero
    if not hero or hero.owner ~= e.player or not take(hero, e.slot + 1) then return end
    r.handled = true
    ui:sound("Button.wav")
    ui:refresh()
end

-- Whoever is dismissed leaves all banners behind. Without room for them, or
-- without a hero, the troops stay.
local function release(e: E.Dismissing, r: E.DismissingResult)
    local troop = e.troop
    local count = banners:get(troop)
    if count < 1 then return end
    local hero = troop.hero
    if not hero or hero.packRoom < count then
        r.refused = true
        return
    end
    for _ = 1, count do hero:stow(C.item.warlordsBanner) end
    banners:set(troop, 0)
    order:set(troop, Training.order.none)
end

-- Draw only from the surviving stacks that came with the army.
local function fortune(e: E.RoundStarted, _: E.RoundStartedResult)
    local battle = e.battle
    if battle.round ~= 1 then return end
    for side = C.side.attacker, C.side.defender do
        local hero = battle:hero(side)
        local luck = if hero then hero:skill(C.skill.luck) else 0
        if luck < 1 then continue end
        local troops: {W.Stack} = {}
        for _, stack in ipairs(battle:stacks(side)) do
            if stack.alive and stack.slot > C.row.none and stack.control == side then table.insert(troops, stack) end
        end
        table.sort(troops, function(a: W.Stack, b: W.Stack) return a.slot < b.slot end)
        local count = #troops
        if count == 0 then continue end
        local draws = G.measure("limit", count, {rank = luck, high = count})
        local chance = G.measure("chance", 0, {rank = luck})
        for _ = 1, draws do
            local pick = 1 + G.roll(0, count - 1)
            local stack = troops[pick]
            troops[pick] = troops[count]
            count -= 1
            if N.succeeds(chance) then
                stack.attack += 2
                stack.defense += 2
                if stack:accepts(C.spell.fortune, side) then stack:affect(C.spell.fortune, 100, C.mastery.none, hero) end
            end
        end
    end
end

return table.freeze({take = take, orders = orders, hoist = hoist, takeOne = takeOne, release = release, fortune = fortune})
