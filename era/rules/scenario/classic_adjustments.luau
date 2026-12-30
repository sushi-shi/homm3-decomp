--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Combat = require("../api/combat")
local W = require("../api/world")
local controls = require("./enhancement_controls")
local State = require("../api/state")
local Buildings = require("../economy/building_kinds")

-- A Darkness Dragon, or what it was trained into, hides the way of its hero.
local function darkness(e: E.TurnEnded, _: E.TurnEndedResult)
    local game, player = W.game, e.player
    local dragon = game:creature(C.creature.darknessDragon)
    if not player or not dragon then return end
    local elder = dragon.upgrade
    for _, hero in ipairs(player.heroes) do
        local square = hero.square
        local army = hero.army
        if not square or not army then continue end
        if army:count(dragon.id) > 0 or (elder and army:count(elder.id) > 0) then
            player:shroud(square, G.measure("power", 0, {high = game.size}))
        end
    end
end

local function repairs(_: E.Configuring, _r: E.ConfiguringResult)
    local game = W.game
    local rules = game.rules
    -- Griffin Cliff, the third scenario of the first campaign, asks for
    -- every Griffin Tower. Towers of an ally do not count.
    if game.campaignNumber == C.campaign.good1 and game.chapter == 3 then
        rules.dwellingGoal = C.dwelling.griffin + 1
    end
    if game.generated then rules.levelCap = G.measure("limit", 0, {high = 74}) end
end

-- The band beside a treasure that has to be beaten first.
local treasures: {[C.Object]: boolean} = {
    [C.object.artifact] = true, [C.object.blackBox] = true, [C.object.scholar] = true, [C.object.spellScroll] = true,
}
local around = {{-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}, {-1, -1}, {0, -1}, {1, -1}}
local function guardian(object: W.Object): W.Object?
    if not treasures[object.kind] then return nil end
    for _, step in ipairs(around) do
        local square = W.game:square(object.x + step[1], object.y + step[2], object.z)
        local band = if square then square.object else nil
        if band and band.kind == C.object.monster then return band end
    end
    return nil
end

local function guarded(e: E.Visiting, r: E.VisitingResult)
    local hero, object = e.hero, e.object
    local band = if object then guardian(object) else nil
    if not hero or not object or not band then return end
    local owner, kind, x, y, z = hero.owner, object.kind, object.x, object.y, object.z
    hero:meet(band)
    -- A beaten hero has left, and the treasure may be gone.
    local left = W.game:object(x, y, z)
    if hero.owner ~= owner or not left or left.kind ~= kind then r.handled = true end
end

local function sword(e: E.Looking, r: E.LookingResult)
    if e.object and guardian(e.object) then r.fight = true end
end

-- A band of 4,095 is a mistake of the map, and so is an empty one.
local function repairBands()
    for _, band in ipairs(W.game:objects(C.object.monster)) do
        if band.amount == 4095 then
            band:remove()
        elseif band.amount < 1 then
            band.amount = 1
        end
    end
end

local function firstBands(_: E.DayStarted, _r: E.DayStartedResult)
    if W.game.day == 1 then repairBands() end
end

local function dailyBands(_: E.TurnStarted, _r: E.TurnStartedResult)
    if W.game.day > 1 then repairBands() end
end

-- A Commander who shoots strikes at full strength when ordered to strike.
local lowered = State.stack("bow.lowered") :: State.Saved<W.Stack, C.Creature>
local function lowerBow(e: E.Ordering, r: E.OrderingResult)
    local stack = e.stack
    if r.cancel or not stack or not Combat.commander(stack.creature)
        or not stack:is(C.trait.shootingArmy) then return end
    stack:mark(C.trait.shootingArmy, false)
    lowered:set(stack, stack.creature)
end

local function raiseBow(e: E.Ordered, _r: E.OrderedResult)
    local stack = e.stack
    if not stack or lowered:get(stack) == 0 then return end
    if lowered:get(stack) == stack.creature then stack:mark(C.trait.shootingArmy, true) end
    lowered:set(stack, 0)
end

-- A war machine counts for little in the price of a surrender.
local function ransom(e: E.HeroNumber, r: E.HeroNumberResult)
    if not W.game:machine(e.id) or G.enabled("machine_stock") then return end
    r.value = G.measure("cost", 0, {high = 100})
end

-- Machines and stacks that have lost their wits do not strike back.
local function ready(e: E.StackNumber, r: E.StackNumberResult)
    if e.stack:is(C.trait.catapult) or e.stack.disabled then r.value = C.reply.no end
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
    if not target or battle:human(battle.control) or (r.spell ~= C.spell.spontaneousCombustion and r.spell ~= C.spell.fireblast
        and r.spell ~= C.spell.meteorShower) then return end
    local rank = battle:mastery(battle.control, C.spell.berserk, target)
    if rank < 0 then return end
    local chance = G.measure("chance", 0, {rank = rank})
    if chance > 0 and G.roll(1, 10000) <= chance then r.spell = C.spell.berserk end
end

local function battles(e: E.Engaging, r: E.EngagingResult)
    if e.people == 0 and not e.tutorial and not e.remote then r.play = true end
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

-- A town of a generated map that fell to another faction can build the whole
-- guild of its own one again, and has new spells there.
local function rebuilt(e: E.Constructed, _: E.ConstructedResult)
    local town = e.town
    local owner = town.owner
    if e.building ~= C.building.villageHall or not W.game.generated or not owner or not owner.present then return end
    for level = 4, controls.guildLimit(town.faction) do town:permit(Buildings.guildFor(level)) end
    town:drawSpells()
end

-- A wide creature told to walk to where its back half stands keeps its turn.
local function idle(e: E.Ordering, r: E.OrderingResult)
    local stack = e.stack
    if stack and stack.front ~= stack.hex and e.hex == stack.hex then r.cancel = true end
end

return table.freeze({
    idle = idle,
    rebuilt = rebuilt,
    firstBands = firstBands, dailyBands = dailyBands, lowerBow = lowerBow, raiseBow = raiseBow, ransom = ransom,
    darkness = darkness, repairs = repairs,
    auras = auras,  tactics = tactics, ready = ready,
    guarded = guarded, sword = sword, battles = battles, keymaster = keymaster, guildCount = guildCount,
})
