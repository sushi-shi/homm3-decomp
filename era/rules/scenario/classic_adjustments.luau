--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local controls = require("./enhancement_controls")

local function darkness(e: E.TravelShroud, r: E.TravelShroudResult)
    for i = 0, #e.units - 1 do
        local unit = e.units[i]
        if unit == C.creature.darknessDragon or (unit >= 0 and unit == e.upgrades[C.creature.darknessDragon]) then
            r.radius = G.measure("power", 0, {high = math.clamp(e.width, 0, 255)})
            return
        end
    end
end

local function alternatives(_e: E.EngineOptions, r: E.EngineOptionsResult)
    -- On a corpse, these units can move instead of raising the dead.
    r.moveInstead[C.creature.pitLord] = true
    r.moveInstead[C.creature.archangel] = true
    r.moveInstead[C.creature.supremeArchangel] = true
end

local function confirmation(e: E.ScreenControls, r: E.ScreenControlsResult)
    if e.screen ~= "dialog" then return end
    -- Space already swaps town heroes or advances the placement queue.
    local sprite = string.lower(e.sprite)
    if sprite == "tsbtns.def" or sprite == "icm012.def" or sprite == "icm012q.def" then return end
    r.confirmSpace = true
end

local function repairs(e: E.Scenario, r: E.ScenarioResult)
    -- Griffin Cliff keeps the same campaign slot in every language.
    if e.campaignId == 0 and e.scenario == 3 then
        r.dwellingGoal.personal = true
        r.dwellingGoal.kind = 17
        r.dwellingGoal.subtype = 25
    end
    if r.searchDistance <= 4096 then r.searchDistance = 32000 end
    local classic = r.classic
    classic.equipment = true
    classic.oneNotice = true
    classic.ownerCheck = true
    classic.limit = if e.generated then G.measure("limit", 0, {high = 74}) else 0
    classic.clearDefense = true
    classic.shipCombat = true
    classic.overflow = true
    classic.speed = 9
    classic.replay = 3
    classic.cheats = true -- The game still applies the scenario ban and network rules.
    classic.commanderMelee = true
    classic.foreignTown = true
    classic.swapBounds = true
    classic.skipTactics = true
    classic.archRepairs = true
    classic.buildingHints = true
    classic.freeBlockedDoor = true
    classic.corruptQuantity = 4095
    classic.minimumQuantity = 1
    if not G.enabled("machine_stock") then
        classic.warMachinePrice = G.measure("cost", 0, {high = 100})
    end
end

local function combat(_e: E.Creature, r: E.CreatureResult)
    r.combat.readyReplies = true
    r.combat.damageFloor = 4
    r.combat.throughLevel = 867
end

type Influence = "morale" | "enemyMorale" | "luck" | "enemyLuck"
local function aura(row: E.CreatureAura, unit: number, kind: Influence, amount: number)
    row.unit = unit
    row.kind = kind
    row.amount = amount
end

local function auras(_: E.Scenario, r: E.ScenarioResult)
    r.classic.replaceOmens = true
    local normal = G.measure("power", 0, {high = 5})
    local promoted = G.measure("power", 0, {rank = 1, high = 5})
    local rows = r.classic.auras
    local unit = C.creature
    aura(rows[0], unit.supremeArchangel, "morale", promoted)
    aura(rows[1], unit.hellBaron, "enemyLuck", promoted)
    aura(rows[2], unit.bloodDragon, "enemyMorale", promoted)
    aura(rows[3], unit.dracolich, "enemyMorale", normal)
    aura(rows[4], unit.ghostBehemoth, "luck", promoted)
end

local function assembly(e: E.ArtifactWork, r: E.ArtifactWorkResult)
    local worn = 19
    r.packFirst = e.slot >= worn
    if e.split then
        r.complete = e.items[e.slot] == e.product
        r.selected[e.slot] = r.complete
        return
    end
    -- Prefer the clicked slot, then components from the same inventory.
    local slots: {[number]: number} = {}
    for i = 0, #e.items - 1 do
        local id = e.items[i]
        if id < 0 or not e.parts[id] then continue end
        local best = slots[id]
        if best == nil or i == e.slot
            or (best ~= e.slot and (best >= worn) ~= r.packFirst and (i >= worn) == r.packFirst) then
            slots[id] = i
        end
    end
    for id = 0, #e.parts - 1 do
        if not e.parts[id] then continue end
        local slot = slots[id]
        if slot == nil then return end
        r.selected[slot] = true
    end
    r.complete = r.selected[e.slot]
end

local function tactics(e: E.TacticalSpell, r: E.TacticalSpellResult)
    local fireball, inferno, meteorShower = 21, 22, 23
    if not e.known or not e.valid or e.mana < e.price
        or (e.spell ~= fireball and e.spell ~= inferno and e.spell ~= meteorShower) then return end
    local chance = G.measure("chance", 0, {rank = e.fire})
    if chance > 0 then r.berserk = G.roll(1, 10000) <= chance end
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

local function guildCount(e: E.ScreenHint, r: E.ScreenHintResult)
    if e.kind == "guildCount" then
        local levels = 5
        r.message = T.gem_fixes.guilds({count = math.clamp(e.available, 0, levels), maximum = levels})
    end
end

local function restoreGuild(e: E.GuildRestoration, r: E.GuildRestorationResult)
    if e.generated then r.level = controls.guildLimit(e.faction) end
end

local function walk(e: E.StackWalk, r: E.StackWalkResult)
    if e.wide and e.start == e.goal then r.cancel = true end
end

return table.freeze({
    darkness = darkness, repairs = repairs, alternatives = alternatives, confirmation = confirmation,
    auras = auras, assembly = assembly, tactics = tactics, combat = combat,
    battles = battles, keymaster = keymaster, guildCount = guildCount, restoreGuild = restoreGuild, walk = walk,
})
