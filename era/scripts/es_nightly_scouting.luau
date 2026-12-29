--!strict
--@option 795
-- ERA Scripts 795
local api = require("./api")
local c = require("./ids").creature
local night = require("./night")
local say = require("./text_es795").say

local offers = require("./night_offers")
local monster = 21

-- Lines 974–1184. A side can strike once per round. Try opponents
-- without replacement and keep the first one with an open landing.
local function action(e: api.BattleAction, r: api.BattleActionResult)
    if e.stage == "round" then
        if e.left[0] ~= 0 then r.left[0].write = true end
        if e.right[0] ~= 0 then r.right[0].write = true end
        return
    end
    if e.stage ~= "ready" or e.battle.placement or e.actor.side < 0 or e.actor.count == 0 then return end
    local right = e.actor.side == 1
    local used = if right then e.right[0] else e.left[0]
    local party = e.raid
    if used ~= 0 or party.idle or party.count == 0 or api.draw(0, 3) ~= 0 then return end
    local choices: {number} = {}
    for i = 0, 20 do
        local enemy = party.targets[i]
        if enemy.generation ~= 0 and enemy.unit ~= c.firstAidTent then table.insert(choices, i) end
    end
    while #choices > 0 do
        local i = 1 + api.draw(0, #choices - 1)
        local slot = choices[i]
        local enemy = party.targets[slot]
        if enemy.count > 0 then
            local raid = r.raid
            raid.strike, raid.slot, raid.unit = true, slot, c.rogue
            raid.hex = enemy.landings[api.draw(0, enemy.count - 1)]
            raid.attack, raid.defense, raid.hp, raid.low, raid.high, raid.speed = 10,10,20,5,7,100
            raid.single, raid.plural = say("es.795.assassins.singName"), say("es.795.assassins.plurName")
            raid.appear, raid.leave = say("es.795.assassins.appear"), say("es.795.assassins.disappear")
            local mark = if right then r.right[0] else r.left[0]
            mark.write, mark.value = true, 1
            return
        end
        choices[i] = choices[#choices]
        table.remove(choices)
    end
end

-- Lines 1242–1289. Bounty settlement may have recruited the loser.
-- Only a still-unowned hero supplies a company to the victor.
local function settlement(e: api.BattleReward, r: api.BattleRewardResult)
    if e.stage ~= "final" or not e.finishHeroes or e.retreated or e.surrendered or not e.defeated
        or e.winner < 0 or e.loser < 0 or e.winner == e.loser or e.followers < 1 then return end
    if not e.interactive or e.simulated then
        r.followers = "enlist"
        return
    end
    r.followers = "offer"
    r.prompt = say("es.795.assassins.capture")
    local name = say(if e.followers == 1 then "es.795.assassins.singName" else "es.795.assassins.plurName")
    r.hints[0] = tostring(e.followers) .. " " .. string.sub(name, 1, 12)
    local room = 2147483647 - math.max(0, e.wallet.resources[6])
    r.payment.change[6] = math.min(room, 200 * e.followers)
end

-- Lines 1192 to 1235. A loose install can lack the button sprite.
-- Only that window's portrait then accepts the Shift-click shortcut.
local function controls(e: api.ScreenControls, r: api.ScreenControlsResult)
    if e.screen ~= "hero" or e.room == 0 then return end
    local button = r.items[0]
    button.name, button.sprite = "assassins", "assasins.def"
    button.x, button.y, button.width, button.height = 522, 430, 52, 36
    button.hint = say("es.795.assassins.plurName")
    button.help = button.hint
    button.replaces, button.optional = "dismissLabel", true
    r.count = 1
end

local function orders(e: api.ScreenCommand, r: api.ScreenCommandResult)
    if e.screen ~= "hero" or e.device ~= "left" or e.hero < 0 then return end
    local party = e.followers
    if e.role == "button" then
        if e.button ~= "assassins" or e.down or e.shift or e.ctrl or e.alt then return end
    elseif e.role ~= "portrait" or not e.down or not e.shift or party.button or party.held then
        return
    end
    local count = party.count
    local ask = party.own and count > 0
    if e.step > 0 then
        if ask and e.reply == 1 then
            r.action, r.pause = "preference", not party.idle
        else
            r.action = "consume"
        end
        return
    end
    r.action = "prompt"
    local prompt = r.prompt
    prompt.kind = if ask then "question" else "notice"
    prompt.count = 1
    -- The normal dialog stores a 16-bit count. The caption carries the
    -- full number even for a detachment larger than 65535.
    local icon = c.rogue + (count % 65536) * 65536
    prompt.pictures[0].kind = monster
    prompt.pictures[0].number = if icon >= 2147483648 then icon - 4294967296 else icon
    local plural = say("es.795.assassins.plurName")
    if count < 1 then
        prompt.text, prompt.caption = say("es.795.assassins.noUnits"), plural
        return
    end
    prompt.caption = tostring(count) .. " " .. (if count == 1 then say("es.795.assassins.singName") else plural)
    prompt.text = say("es.795.assassins.header")
    if ask then
        prompt.text ..= say("es.endl") .. say("es.endl") ..
            say(if party.idle then "es.795.assassins.restrict" else "es.795.assassins.allow")
    end
end

-- Lines 851–861 divide the opposition into equal stacks. The rescued
-- company arrives in the middle after both sides have deployed.
local function rescue(e: api.BattleDeploy, r: api.BattleDeployResult)
    if e.stage ~= "rescue" or e.enemies <= 0 then return end
    r.groups = if e.enemies % 3 == 0 then 3 elseif e.enemies % 2 == 0 then 2 else 1
    r.rescueHex = 94
end

return {onMapScan=night.placement, onMapSite=night.seed,
        onTurn=api.at(2200,night.patrol), onAdventureUse=offers.visit,
        onBattleDeploy=api.at(310, rescue),
        onBattleAction=api.at(2200,action), onBattleReward=api.at(360,settlement),
        onScreenControls=controls, onScreenCommand=orders,
        onDescription=night.description}
