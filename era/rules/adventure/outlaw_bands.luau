--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")
local State = require("../api/state")
local Goods = require("./mission_goods")
local Reborn = require("./reborn_specialties")
local words = T.bounty_hunting
local gold = C.resource.gold
local U = C.creature

-- The color of the outlaws plus one, zero while there are none, and the day
-- from which the next one may come.
local gang = State.game("bounty_hunting.color") :: State.Global<C.Saved>
local due = State.game("bounty_hunting.next_day")
-- The gold for a wanted leader. Nobody pays for a hero at zero.
local price = State.hero("bounty_hunting.price")
-- What a player still has to hear: a new leader's number plus one or, below
-- zero, the color of a gang that founded a kingdom.
local poster = State.player("bounty_hunting.poster") :: State.Saved<W.Player, C.Saved>

local function outlaws(): W.Player?
    return W.game:player(gang:get() - 1)
end

local function wanted(): {W.Hero}
    local list: {W.Hero} = {}
    for _, hero in ipairs(W.game.heroes) do
        if price:get(hero) > 0 then table.insert(list, hero) end
    end
    return list
end

-- One leader at a time, and one more for every 5000 squares.
local function places(): number
    local game = W.game
    return math.clamp(game.size * game.size * game.layers // 5000 + 1, 1, 8)
end

local function post(notice: C.Saved)
    for color = C.color.first, C.color.last do
        local player = W.game:player(color)
        if player then
            poster:set(player,
                if player.alive and (notice > C.saved.none or player.human) then notice else C.saved.none)
        end
    end
end

local function disband()
    for _, hero in ipairs(wanted()) do price:set(hero, 0) end
    gang:set(C.saved.none)
end

-- ------------------------------------------------------------ the windows

type Sheet = {read window: W.Window, read ink: C.TextColor}

-- All windows of the bounties are the same sheet of paper.
local function sheet(): Sheet?
    local window = W.ui:window(300, 440)
    if not window then return nil end
    -- Dark letters on the paper, white ones where the mod's pictures are missing.
    local ground = window:picture(14, 88, "opt725bg.def")
    window:picture(14, 19, "opt725hd.def")
    return {window = window, ink = if ground then C.textColor.ink else C.textColor.primary}
end

local function line(
    paper: Sheet, x: number, y: number, width: number, height: number, text: string, size: C.TextSize
): W.Item
    local item = paper.window:text(x, y, width, height, text)
    item.size = size
    item.color = paper.ink
    return item
end

local function okay(window: W.Window, x: number, y: number)
    local button = window:button(x, y, "opt725ok.def", C.key.enter) or window:okay(x - 10, y + 10)
    button.help = words.close()
    window:wait()
    window:close()
end

-- +-----------------------------+
-- |           Wanted            |
-- | +--------+  name            |
-- | |portrait|  [A] [D] [P] [K] |
-- | +--------+   3   2   1   2  |
-- | [unit]  [unit] [unit] [unit]|
-- |   12      30     8          |
-- |           Bounty            |
-- | (gold)   750 gold    [ OK ] |
-- +-----------------------------+
local function showWanted(hero: W.Hero)
    local paper = sheet()
    if not paper then return end
    local window = paper.window
    line(paper, 20, 111, 260, 20, words.wanted(), C.textSize.large)
    line(paper, 92, 134, 192, 20, hero.name, C.textSize.large).centered = false
    window:outline(27, 144, 60, 66)
    window:picture(28, 145, hero.portrait)
    for stat: C.Primary = C.primary.attack, C.primary.knowledge do
        local x = 91 + 46 * stat
        window:outline(x - 1, 157, 44, 44)
        local picture = window:picture(x, 158, "PSKIL42.def")
        if picture then picture.frame = stat end
        line(paper, x, 199, 42, 20, tostring(hero:primary(stat)), C.textSize.small)
    end
    for _, troop in ipairs(hero.army.troops) do
        if troop.slot > 4 then continue end
        local x = 28 + 62 * (troop.slot - 1)
        window:outline(x - 1, 217, 60, 66)
        local picture = window:picture(x, 218, "TwCrPort.def")
        if picture then picture.frame = troop.creature + 2 end
        line(paper, x, 281, 58, 20, tostring(troop.count), C.textSize.small)
    end
    line(paper, 20, 310, 260, 20, words.bounty(), C.textSize.large)
    line(paper, 90, 330, 120, 20, words.reward({gold = price:get(hero)}), C.textSize.large)
    window:picture(30, 320, "opt725gl.def")
    okay(window, 230, 317)
end

local function showKingdom(color: C.Color)
    local paper = sheet()
    if not paper then return end
    local window = paper.window
    line(paper, 25, 112, 250, 60, words.townTaken(), C.textSize.large)
    window:outline(120, 180, 60, 66)
    local crest = window:picture(121, 181, "CREST58.def")
    if crest then crest.frame = color end
    line(paper, 20, 255, 260, 60, words.newKingdom(), C.textSize.large)
    okay(window, 129, 322)
end

-- The leader on the left and the gold on the right, each with a button. With
-- no room for another hero there is only the gold. True for the leader.
local function choose(hero: W.Hero, captive: boolean, reward: number): boolean
    local paper = sheet()
    if not paper then return false end
    local window = paper.window
    line(paper, 25, 110, 250, 20, words.earned(), C.textSize.large)
    line(paper, 25, 135, 250, 80, if captive then words.chooseReward() else words.collectReward(), C.textSize.medium)
    window:outline(69, 224, 60, 66)
    local face = window:picture(70, 225, hero.portrait)
    if face then face.help = words.leader() end
    window:outline(171, 224, 60, 66)
    local coins = window:picture(172, 225, "BoRes.def")
    if coins then
        coins.frame = gold
        coins.help = words.gold()
    end
    line(paper, 50, 290, 98, 20, hero.name, C.textSize.medium)
    line(paper, 172, 290, 58, 20, tostring(reward), C.textSize.medium)
    local hire: W.Item? = nil
    if captive then
        hire = window:button(73, 317, "opt725sh.def", C.key.none) or window:label(20, 330, 125, words.recruit())
        if hire then hire.help = words.recruit() end
    end
    local take = window:button(if captive then 175 else 124, 317, "opt725sm.def", C.key.enter)
        or window:label(if captive then 155 else 88, 330, 125, words.gold())
    take.help = words.collect()
    local answer = window:wait()
    window:close()
    return answer ~= nil and answer == hire
end

-- ----------------------------------------------------------- a new outlaw

-- The first eight factions each have ten consecutive creatures in the
-- first five tiers. Conflux and the wandering troops, who come after all
-- factions, have gaps.
local extraTroops = {
    {
        U.airElemental, U.earthElemental, U.fireElemental, U.waterElemental, U.goldGolem, U.diamondGolem,
        U.pixie, U.sprite, U.iceElemental, U.stormElemental
    },
    {
        U.sharpshooter, U.halfling, U.peasant, U.boar, U.mummy, U.nomad, U.rogue, U.troll, U.magmaElemental,
        U.energyElemental
    },
}

type Band = {read creature: C.Creature, read count: number}

-- Four stacks for a budget of fight value. Nothing if this game lacks one.
local function muster(day: number): {Band}?
    local budget = day * 1300
    local bands: {Band}, complete = {}, true
    for slot = 1, 4 do
        local group = G.roll(C.faction.first, C.faction.count)
        local place = G.roll(0, 9)
        local id = if group < C.faction.conflux then group * 14 + place else extraTroops[group - 7][place + 1]
        local creature = W.game:creature(id)
        if creature and creature.fightValue <= 0 then
            id = U.rogue
            creature = W.game:creature(id)
        end
        if not creature then complete = false end
        local value = if creature then math.max(1, creature.fightValue) else 1
        local count = math.clamp(budget // (5 - slot) // value, 1, 1000000)
        bands[slot] = {creature = id, count = count}
        budget -= count * value
    end
    return if complete then bands else nil
end

-- A book for whoever knows something, a spell for every three points of
-- Knowledge, enough mana and an artifact for every month.
local function equip(hero: W.Hero, items: number)
    local game = W.game
    local knowledge = hero:primary(C.primary.knowledge)
    local specialty = Reborn.mastered(hero)
    if knowledge > 3 then hero.book = true end
    local specialist = specialty >= C.spell.firstCombatSpell
    if hero.book or specialist then
        if specialist then hero:teach(specialty) end
        local level = math.clamp(math.min(knowledge, hero:skill(C.skill.wisdom) + 2), 2, 5)
        local spells: {number} = {}
        for id = C.spell.firstCombatSpell, C.spell.lastCombatSpell do
            local spell = game:spell(id)
            if spell and not spell.banned and spell.level <= level then table.insert(spells, id) end
        end
        for _ = 1, if #spells > 0 then math.clamp(knowledge // 3 + 1, 1, 70) else 0 do
            hero:teach(spells[G.roll(1, #spells)])
        end
    end
    hero.mana = math.max(hero.mana, knowledge * 10)
    for _ = 1, items do
        local item = game:drawArtifact(G.roll(C.quality.treasure, C.quality.minor))
        if item then hero:equip(item) end
    end
end

-- The leader needs a clear centre and at least six clear neighbours.
--   1 4 7
--   2 @ 8
--   3 6 9
local function camp(): W.Square?
    local game = W.game
    for _ = 1, 30 do
        local x, y = G.roll(1, game.size - 2), G.roll(1, game.size - 2)
        local z = G.roll(C.layer.surface, game.layers - 1)
        local centre, clear = game:square(x, y, z), 0
        if not centre or not centre.clear then continue end
        for dx = -1, 1 do
            for dy = -1, 1 do
                local square = game:square(x + dx, y + dy, z)
                if square and square.clear then clear += 1 end
            end
        end
        if clear >= 7 then return centre end
    end
    return nil
end

-- The gang there is, or the first color that is free.
local function seat(): W.Player?
    local gone = outlaws()
    if gone then return gone end
    for color = C.color.first, C.color.last do
        local player = W.game:player(color)
        if player and player.vacant then return player end
    end
    return nil
end

local function recruit()
    local game = W.game
    local day, color = game.day, seat()
    if not color or #color.heroes >= game.maxHeroes then return end
    if day < 8 or day < due:get() or G.roll(1, 4) ~= 1 then return end
    local reward = G.measure("reward", 0, {rank = (day - 1) // 7 + 1, low = 1})
    local pause = G.measure("duration", 0, {low = 1})
    local pool: {W.Hero} = {}
    for _, hero in ipairs(game.heroes) do
        if hero.idle then table.insert(pool, hero) end
    end
    if #pool == 0 then return end
    local hero = pool[G.roll(1, #pool)]
    local square = camp()
    local bands = if square then muster(day) else nil
    if not square or not bands or not Reborn.renew(hero) then return end
    if color.vacant then
        if not color:enter(127) then return end
        Goods.endow(color, 30, 15, 30000)
    end
    if not hero:enlist(color, square) then return end
    hero:addExperience(math.min(2147483647, day * 300))
    equip(hero, math.min(64, (day - 1) // 28 + 1))
    for slot = 1, 7 do
        local band = bands[slot]
        if band then hero.army:set(slot, band.creature, band.count) else hero.army:set(slot, U.none, 0) end
    end
    hero:rest()
    hero:patrol(10)
    color.deadline = 127
    gang:set(color.color + 1)
    due:set(math.min(2147483647, day + pause))
    price:set(hero, reward)
    post(hero.id + 1)
end

-- -------------------------------------------------------------- the days

-- What a leader's hideout brings the gang and its troops every day.
local function supply(hero: W.Hero, color: W.Player)
    Goods.endow(color, 2, 1, 1000)
    hero:addExperience(300)
    for _, troop in ipairs(hero.army.troops) do
        local creature = W.game:creature(troop.creature)
        if not creature then continue end
        local limit = G.measure("growth", 0, {level = creature.tier, high = 1000000})
        troop.count += math.min(100, G.roll(0, limit))
    end
end

-- Forget leaders who are gone. A gang that holds a town becomes a kingdom
-- like any other. The outlaws there still are.
local function review(): W.Player?
    local color = outlaws()
    for c = C.color.first, C.color.last do
        local player = W.game:player(c)
        local notice = if player then poster:get(player) else C.saved.none
        if not player or notice == C.saved.none then continue end
        local hero = W.game:hero(notice - 1)
        local stale = notice > C.saved.none and (not color or not hero or hero.owner ~= color or price:get(hero) == 0)
        if stale or not player.alive then poster:set(player, C.saved.none) end
    end
    if not color then return nil end
    if #color.towns > 0 then
        for _, hero in ipairs(wanted()) do hero:patrol(C.patrol.anywhere) end
        disband()
        post(-1 - color.color)
        color.deadline = C.deadline.usual
        due:set(W.game.day + 3)
        return nil
    end
    local kept = 0
    for _, hero in ipairs(wanted()) do
        if color.alive and hero.owner == color then kept += 1 else price:set(hero, 0) end
    end
    if kept > 0 then return color end
    post(C.saved.none)
    disband()
    return nil
end

local function contested(player: W.Player, color: W.Player): boolean
    for _, other in ipairs(W.game.players) do
        if other ~= color and other ~= player and not other:allied(player) then return true end
    end
    return false
end

local function morning(e: E.TurnStarted, _: E.TurnStartedResult)
    local player, ui = e.player, W.ui
    if not player or not player.alive then return end
    local color = review()
    if color and player == color then
        for _, hero in ipairs(wanted()) do supply(hero, color) end
    end
    -- Outlaws alone do not keep a scenario from ending.
    if color and not contested(player, color) then
        for _, hero in ipairs(wanted()) do hero:dismiss() end
        disband()
        post(C.saved.none)
        if player.human then ui:message(words.disbanded()) end
        return
    end

    local notice = poster:get(player)
    if notice > C.saved.none then
        local hero = W.game:hero(notice - 1)
        local square = if hero then hero.square else nil
        if hero and square and color and hero.owner == color then
            if player.human then showWanted(hero) end
            player:reveal(square, 3)
            if player.human then ui:look(square, 5000) end
        end
        poster:set(player, C.saved.none)
    elseif notice < C.saved.none and player.human then
        showKingdom(-1 - notice)
        poster:set(player, C.saved.none)
    end
    if player.human and #wanted() < places() then recruit() end

    -- Everybody gets a chance to see a new leader before the gang moves.
    if player ~= outlaws() then return end
    for c = C.color.first, C.color.last do
        local other = W.game:player(c)
        local hero = if other then W.game:hero(poster:get(other) - 1) else nil
        if hero then hero.movement = 0 end
    end
end

-- ------------------------------------------------------------- the reward

-- What the victor can take from a beaten leader.
export type Spoils = number
local spoils = table.freeze({bounty = 1, leader = 2})

-- A beaten leader can enter the service of the victor who caught him.
local function claim(e: E.HeroFought, _: E.HeroFoughtResult)
    local hero, victor = e.hero, e.opponent
    local reward, winner = price:get(hero), if victor then victor.owner else nil
    if reward == 0 or hero.owner or not victor or not winner then return end
    local square = hero.square
    price:set(hero, 0)
    local captive = not e.escaped and square ~= nil and square.clear and hero.available
        and #winner.heroes < W.game.maxHeroes
    local payment = math.min(reward, 2147483647 - math.max(0, winner:resource(gold)))
    local hire = false
    if not winner.human then
        hire = captive and (hero.level > victor.level or hero.level >= 15)
    elseif winner == W.game.current then
        hire = choose(hero, captive, payment)
    elseif winner.present then
        local text = if captive then words.chooseReward() else words.collectReward()
        if captive then
            hire = winner:choose(text, {C.picture.gold, payment, C.picture.hero, hero.id}) == spoils.leader
        else
            winner:message(text, {C.picture.gold, payment})
        end
    end
    if hire and square then
        if #hero.army.troops == 0 then hero.army:set(1, U.rogue, 1) end
        if hero:enlist(winner, square) then
            hero:patrol(C.patrol.anywhere)
            hero.movement = 0
            if winner == W.game.current and winner.present then
                W.ui:sound("telptout.wav")
                hero:select()
            end
            return
        end
    end
    winner:give(gold, payment)
end

return table.freeze({morning = morning, claim = claim})
