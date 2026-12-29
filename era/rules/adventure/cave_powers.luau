--!strict
local E = require("../api/events")
local T = require("../api/text")
local C = require("../api/catalog")
local V = require("./quest_visit")
local F = require("./quest_field")
local journal = require("./cave_journal")

local words = T.adventure_cave
local creature = C.creature
local sideSlots = F.sideSlots
local counter, steal, venom, forkedArrow, extraSpell = 1, 2, 4, 8, 16

local function lastDefender(scene: E.BattleScene, unit: number): number
    for i = 2 * sideSlots - 1, sideSlots, -1 do
        local member = scene.members[i]
        if member.generation ~= 0 and member.unit == unit then return i end
    end
    return -1
end

local function hazards(e: E.BattleAction, plan: E.ScenePlan)
    local scene = e.scene
    local layout = 1 + (scene.severity - 1) % 10
    local round = e.battle.round
    local n = 0
    if layout == 3 and scene.severity > 10 and round > 0 then
        local archer = lastDefender(scene, creature.sharpshooter)
        if archer < 0 then return end
        for i, hex in ipairs({63, 148}) do
            F.effect(plan.effects[i - 1], "ground", archer, 0, hex, 13, 1, 1)
        end
    elseif layout == 4 and round == 1 then
        local basilisk = lastDefender(scene, creature.greaterBasilisk)
        if basilisk < 0 then return end
        F.effect(plan.effects[0], "activate", 0, basilisk, 0, 0, 0, 0)
        n = 1
        for i = 0, sideSlots - 1 do
            if scene.members[i].generation ~= 0 then
                F.effect(plan.effects[n], "influence", 0, i, 0, 70, 0, 3)
                n += 1
            end
        end
        plan.focus = basilisk
        plan.redraw = true
        plan.cue.sound = "PARALYZE.wav"
    elseif layout == 7 then
        local mage = lastDefender(scene, creature.archMage)
        if round == 0 then
            if mage >= 0 then F.effect(plan.effects[0], "influence", 0, mage, 0, 34, 3, 3) end
            return
        end
        if round == 1 then
            local sapper = if mage >= 0 then mage else lastDefender(scene, creature.goldGolem)
            if sapper >= 0 then
                for _, hex in ipairs({25, 93, 161}) do
                    F.effect(plan.effects[n], "ground", sapper, 0, hex, 64, 3, 3)
                    n += 1
                end
            end
        end
        if mage >= 0 then
            for i = 0, sideSlots - 1 do
                local member = scene.members[i]
                if member.generation ~= 0 and member.hex >= 0 then
                    F.effect(plan.effects[n], "cast", mage, i, 0, 15, 1, 1)
                    n += 1
                end
            end
        end
    elseif layout == 8 and scene.severity > 10 and round == 1 then
        for i = 0, sideSlots - 1 do
            local member = scene.members[i]
            if member.generation ~= 0 and member.living then
                F.effect(plan.effects[n], "influence", 0, i, 0, 71, 3, 4)
                n += 1
            end
        end
        if n > 0 then plan.message = words.poison() end
    end
end

local function remember(r: E.BattleActionResult, side: number, flags: number)
    local cell = if side == 0 then r.left[0] else r.right[0]
    cell.write = true
    cell.value = flags
end

-- Cell zero carries the side's powers from the round event to its other
-- combat hooks. The first spell of the opening round spends the extra cast.
local function powers(e: E.BattleAction, r: E.BattleActionResult)
    local round = e.battle.round
    for side = 0, 1 do
        local study = e.scene.study[side]
        local flags = 0
        if study.lessons[1] >= 3 then flags += counter end
        if study.lessons[3] >= 3 then flags += steal end
        if bit32.band(study.altars, 1) ~= 0 then flags += venom end
        if bit32.band(study.altars, 2) ~= 0 then flags += forkedArrow end
        if round == 0 and study.lessons[2] >= 3 then flags += extraSpell end
        local previous = if side == 0 then e.left[0] else e.right[0]
        if flags ~= previous then remember(r, side, flags) end

        local vitality = round == 0 and bit32.band(study.altars, 4) ~= 0
        local gain = round > 0 and round <= 20 and bit32.band(study.altars, 8) ~= 0
        if not vitality and not gain and (round ~= 0 or study.pools == 0) then continue end
        local group = r.scene.groups[side]
        if gain then
            group.attack = 2
            group.defense = 2
            group.speed = 2
        end
        if round == 0 then
            for i, spell in ipairs(journal.spells) do
                if bit32.extract(study.pools, i - 1) ~= 0 then
                    local blessing = group.spells[i - 1]
                    blessing.spell = spell
                    blessing.rank = 3
                    blessing.power = 255
                end
            end
        end
        for slot = 0, sideSlots - 1 do
            local member = e.scene.members[side * sideSlots + slot]
            if member.generation == 0 then continue end
            group.units[slot] = true
            if vitality and member.tier == 0 and member.health > 0 and member.health <= 1073741823 then
                group.health[slot] = 2 * member.health
            end
        end
    end
end

local function strike(e: E.BattleStrike, r: E.BattleStrikeResult)
    if e.stage ~= "contact" or not e.acting or e.battle.placement then return end
    local source, target = e.impact.source, e.impact.target
    if target.hp <= 0 or source.stack.side < 0 or target.stack.side < 0 then return end
    local attack = if source.stack.side == 0 then e.left[0] else e.right[0]
    local defense = if target.stack.side == 0 then e.left[0] else e.right[0]
    if bit32.band(attack, steal) ~= 0 and (target.flying or target.shooting) then
        r.target.ground = target.flying
        r.target.disarm = target.shooting
        r.target.cue.message = words.voodoo({target = target.name})
        r.target.cue.sound = "SACRIF1.wav"
        r.target.cue.effect = C.effect.sacrificeSlay
        r.target.cue.delay = 100
    end
    local unit = target.stack.unit
    if bit32.band(defense, counter) ~= 0 and target.retaliations < 5000 and unit ~= creature.notUsed2
        and (unit < creature.catapult or unit > creature.arrowTowers) then
        r.target.restoreAnswer = true
    end
end

local function echo(e: E.BattleAction, r: E.BattleActionResult, side: number)
    local hex = e.battle.hex
    if hex < 0 or hex >= 187 then return end
    for i = 0, sideSlots - 1 do
        local member = e.scene.members[(1 - side) * sideSlots + i]
        if member.generation == 0 or member.generation == e.target.generation
            or member.hex < 0 or member.hex >= 187 or member.hex == hex then continue end
        r.scene.echo[i] = true
        r.scene.loan = math.clamp(32767 - e.scene.mana, 0, 100)
    end
end

local function battle(e: E.BattleAction, r: E.BattleActionResult)
    if e.battle.placement then return end
    if e.stage == "round" then
        powers(e, r)
        return
    elseif e.stage == "environment" then
        if e.scene.site == V.sites.cave and e.scene.severity > 0 then hazards(e, r.scene) end
        return
    end
    local side = e.battle.controller
    if side < 0 then return end
    local flags = if side == 0 then e.left[0] else e.right[0]
    if e.stage == "spent" and e.scene.spent and bit32.band(flags, extraSpell) ~= 0 then
        remember(r, side, flags - extraSpell)
        r.scene.refresh = true
    elseif e.stage == "aimed" and e.spell == 15 and bit32.band(flags, forkedArrow) ~= 0 then
        echo(e, r, side)
    elseif e.stage == "before" and bit32.band(flags, venom) ~= 0 and (e.order == "melee" or e.order == "shoot")
        and e.target.generation ~= 0 and e.target.side >= 0 and e.target.slot >= 0 then
        local slot = e.target.side * sideSlots + e.target.slot
        local member = e.scene.members[slot]
        if member.generation == e.target.generation and member.living then
            F.effect(r.scene.effects[0], "influence", 0, slot, 0, 71, 1, 3)
        end
    end
end

return table.freeze({battle = battle, strike = strike})
