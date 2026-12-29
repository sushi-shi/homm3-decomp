--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local W = require("../api/world")

-- A Darkness Dragon, or what it was trained into, hides the way of its hero.
local function darkness(e: E.TurnEnded, _: E.TurnEndedResult)
    local game, player = W.game, e.player
    local dragon = game:creature(C.creature.darknessDragon)
    if not player or not dragon then return end
    local elder = dragon.upgrade
    for _, hero in ipairs(player.heroes) do
        local square = game:square(hero.x, hero.y, hero.z)
        local army = hero.army
        if not square or not army then continue end
        if army:count(dragon.id) > 0 or (elder and army:count(elder.id) > 0) then
            player:shroud(square, G.measure("power", 0, {high = game.size}))
        end
    end
end

local function alternatives(_e: E.EngineOptions, r: E.EngineOptionsResult)
    -- On a corpse, these units can move instead of raising the dead.
    r.moveInstead[C.creature.pitLord] = true
    r.moveInstead[C.creature.archangel] = true
    r.moveInstead[C.creature.supremeArchangel] = true
end

local function repairs(_: E.Configuring, _r: E.ConfiguringResult)
    local game = W.game
    local rules = game.rules
    -- Griffin Cliff, the third scenario of the first campaign, asks for
    -- every Griffin Tower. Towers of an ally do not count.
    if game.campaignNumber == 0 and game.chapter == 3 then rules.dwellingGoal = 26 end
    if game.generated then rules.levelCap = G.measure("limit", 0, {high = 74}) end
    if not G.enabled("machine_stock") then
        rules.machinePrice = G.measure("cost", 0, {high = 100})
    end
end

local function combat(_e: E.Creature, r: E.CreatureResult)
    r.combat.readyReplies = true
    r.combat.damageFloor = 4
    r.combat.throughLevel = 867
end

local function auras(_: E.Configuring, _r: E.ConfiguringResult)
    local rules = W.game.rules
    local normal = G.measure("power", 0, {high = 5})
    local promoted = G.measure("power", 0, {rank = 1, high = 5})
    local unit = C.creature
    rules:aura(unit.supremeArchangel, "morale", promoted)
    rules:aura(unit.hellBaron, "enemyLuck", promoted)
    rules:aura(unit.bloodDragon, "enemyMorale", promoted)
    rules:aura(unit.dracolich, "enemyMorale", normal)
    rules:aura(unit.ghostBehemoth, "luck", promoted)
end

local function tactics(e: E.Aiming, r: E.AimingResult)
    local battle, target = e.battle, e.target
    if not target or battle:human(battle.control) or (r.spell ~= C.spell.fireball and r.spell ~= C.spell.inferno
        and r.spell ~= C.spell.meteorShower) then return end
    local rank = battle:mastery(battle.control, C.spell.berserk, target)
    if rank < 0 then return end
    local chance = G.measure("chance", 0, {rank = rank})
    if chance > 0 and G.roll(1, 10000) <= chance then r.spell = C.spell.berserk end
end

local function battles(e: E.BattlePrepare, r: E.BattlePrepareResult)
    if e.stage == "route" and not e.leftHuman and not e.rightHuman and not e.tutorial and not e.remote then
        r.route = "play"
    end
end

local function keymaster(e: E.Looking, r: E.LookingResult)
    local thing, player = e.object, e.player
    if not thing or not player or (thing.kind ~= C.object.borderGuard and thing.kind ~= C.object.borderGate) then return end
    r.text ..= (if e.popup then "\n\n" else " ")
        .. (if player:passage(thing.subtype) then T.gem_fixes.visitedTent() else T.gem_fixes.unvisitedTent())
end

local function guildCount(e: E.Describing, r: E.DescribingResult)
    local levels = 5
    r.text = T.gem_fixes.guilds({count = math.clamp(e.slot, 0, levels), maximum = levels})
end

return table.freeze({
    darkness = darkness, repairs = repairs, alternatives = alternatives,
    auras = auras,  tactics = tactics, combat = combat,
    battles = battles, keymaster = keymaster, guildCount = guildCount,
})
