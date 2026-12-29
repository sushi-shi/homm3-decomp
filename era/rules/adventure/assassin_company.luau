--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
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

local function controls(e: E.ScreenControls, r: E.ScreenControlsResult)
    if e.screen ~= "hero" or r.count >= e.room or r.count >= #r.items then return end
    local button = r.items[r.count]
    r.count += 1
    button.name = "assassins"
    button.sprite = "assasins.def"
    button.hint = words.assassins()
    button.help = words.assassins()
    button.x = 522
    button.y = 430
    button.width = 52
    button.height = 36
    button.replaces = "dismissLabel"
    button.optional = true
end

local function orders(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if e.screen ~= "hero" or e.device ~= "left" or e.hero < 0 then return end
    local p = e.followers
    local clicked = e.role == "button" and e.button == "assassins" and not e.down
        and not e.shift and not e.ctrl and not e.alt
    local shortcut = e.role == "portrait" and e.down and e.shift and not p.button and not p.held
    if not clicked and not shortcut then return end

    local own = p.own and p.count > 0
    if e.step ~= 0 then
        if own and e.reply == 1 then
            r.action = "preference"
            r.pause = not p.idle
        else
            r.action = "consume"
        end
        return
    end
    r.action = "prompt"
    local prompt = r.prompt
    prompt.kind = if own then "question" else "notice"
    prompt.count = 1
    prompt.pictures[0].kind = 21
    prompt.pictures[0].number = C.creature.rogue
    prompt.caption = company(p.count)
    local text = if p.count > 0 then words.ambush() else words.noAssassins()
    if own then text ..= "\n\n" .. (if p.idle then words.resume() else words.suspend()) end
    prompt.text = text
end

return table.freeze({ambush = ambush, capture = capture, controls = controls, orders = orders})
