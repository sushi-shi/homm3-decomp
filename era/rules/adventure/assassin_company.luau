--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local State = require("../api/state")
local W = require("../api/world")
local Goods = require("./mission_goods")
local words = T.night_patrols

local function ambush(e: E.BattleAction, r: E.BattleActionResult)
    if e.stage == "round" then
        if e.left[0] ~= 0 then r.left[0].write = true end
        if e.right[0] ~= 0 then r.right[0].write = true end
        return
    end
    if e.stage ~= "ready" or e.battle.placement or e.actor.side < 0
        or e.actor.count == 0 or e.raid.count == 0 or e.raid.idle then return end
    local right = e.actor.side == 1
    local struck = if right then e.right[0] else e.left[0]
    if struck ~= 0 then return end

    local targets: {number} = {}
    for i = 0, #e.raid.targets - 1 do
        local enemy = e.raid.targets[i]
        if enemy.generation ~= 0 and enemy.unit ~= C.creature.firstAidTent and enemy.count > 0 then
            table.insert(targets, i)
        end
    end
    if #targets == 0 or G.roll(0, 3) ~= 0 then return end

    local order = r.raid
    order.strike = true
    order.slot = targets[G.roll(0, #targets - 1) + 1]
    order.unit = C.creature.rogue
    local enemy = e.raid.targets[order.slot]
    order.hex = enemy.landings[G.roll(0, enemy.count - 1)]
    order.attack = 10
    order.defense = 10
    order.hp = 20
    order.low = 5
    order.high = 7
    order.speed = 100
    order.freeAttack = true
    order.noMorale = true
    order.noLuck = true
    order.fireImmune = true
    order.antiMagic = 10
    order.mastery = 3
    order.sound = "CLONE"
    order.leaveEffect = 50
    order.leaveDelay = 40
    order.single = words.assassin()
    order.plural = words.assassins()
    order.appear = words.strike()
    order.leave = words.vanish()
    -- Mark this side only when the temporary army has been placed.
    local mark = if right then r.right[0] else r.left[0]
    mark.write = true
    mark.value = 1
end

local function company(count: number): string
    return if count == 1 then words.single({count = count}) else words.company({count = count})
end

-- Bounties are settled first. A hired outlaw keeps the company.
local function capture(e: E.BattleReward, r: E.BattleRewardResult)
    if e.stage ~= "final" or not e.finishHeroes or not e.defeated or e.retreated or e.surrendered
        or e.winner < 0 or e.loser < 0 or e.winner == e.loser or e.followers < 1 then return end
    if not e.interactive or e.simulated then
        r.followers = "enlist"
        return
    end
    r.followers = "offer"
    r.followerUnit = C.creature.rogue
    r.prompt = words.ransom()
    r.hints[0] = company(e.followers)
    local ransom = G.measure("reward", 0)
    local gold = C.resource.gold
    r.payment.change[gold] = math.min(Goods.room(e.wallet, gold), e.followers * ransom)
end

-- The assassins who follow a hero, and whether they hold still in battles.
local hired, resting = State.hero("night_patrols.company"), State.hero("night_patrols.resting")

local function controls(_: E.ScreenOpened, _r: E.ScreenOpenedResult)
    local button = W.ui:button("assassins", "assasins.def", 522, 430)
    if not button then return end
    button.hint = words.assassins()
    button.help = words.assassins()
    button.covers = "dismiss"
end

local function orders(e: E.Clicked, r: E.ClickedResult)
    local hero, ui = e.hero, W.ui
    if not hero or (e.item == "portrait" and ui.held >= 0) then return end
    r.handled = true
    local count = hired:get(hero)
    local picture, caption = {C.picture.creature, C.creature.rogue}, {company(count)}
    local text = if count > 0 then words.ambush() else words.noAssassins()
    if count == 0 or hero.owner ~= e.player then
        ui:message(text, picture, caption)
        return
    end
    local idle = resting:get(hero) ~= 0
    text ..= "\n\n" .. (if idle then words.resume() else words.suspend())
    if ui:ask(text, picture, caption) then resting:set(hero, if idle then 0 else 1) end
end

return table.freeze({ambush = ambush, capture = capture, controls = controls, orders = orders})
