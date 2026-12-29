--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local A = require("./class_traits")
local M = require("./class_machines")
local Magic = require("./class_magic")
local text = T.advanced_classes.battle
local sets = A.sets
local percent = A.percent

local function troop(f: E.Fighter): boolean
    return f.unit >= 0 and not A.siegeUnit(f.unit)
end

local function hybrid(h: E.Adventurer, path: number): boolean
    return h.career.path == path and h.career.level >= 4
end

local function enchant(e: E.BattleStage, r: E.BattleStageResult, scope: "machines" | "army" | "troops",
    side: number, spell: number, turns: number, rank: number, effect: number?)
    for i = 0, #r.casts - 1 do
        local cast = r.casts[i]
        if not cast.enabled then
            cast.enabled = true
            cast.side = side
            cast.spell = spell
            cast.turns = turns
            cast.rank = rank
            cast.effect = effect or 0
            -- The army includes towers. Troops exclude all siege units.
            for slot = 0, #cast.targets - 1 do
                local f = e.stacks[21 * side + slot]
                if f.unit < 0 or f.count == 0 then continue end
                cast.targets[slot] = if scope == "troops" then troop(f)
                    elseif scope == "machines" then M.machine(f.unit) else not M.machine(f.unit)
            end
            return
        end
    end
end

local function amplify(t: E.FighterStats, rate: number)
    t.attack = percent(t.attack, rate)
    t.defense = percent(t.defense, rate)
    t.health = percent(t.health, rate)
    t.low = percent(t.low, rate)
    t.high = percent(t.high, rate)
    t.speed = percent(t.speed, rate)
end

local function slowBy(e: E.BattleStage, side: number): number
    if not e.present[1 - side] then return 0 end
    local enemy = e.leaders[1 - side].worn
    local loss = 0
    if enemy[164] then loss += 1 end
    if enemy[169] then loss += 1 end
    if enemy[168] then loss += 1 end
    return loss
end

local scoutingMessages = {text.scoutAttack, text.scoutDefense, text.scoutHealth, text.scoutSpeed}
local function field(e: E.BattleStage, r: E.BattleStageResult, side: number)
    local h, o = e.leaders[side], e.officers[side]
    local w, s = h.worn, h.career.skills
    local scouting, bonus = 0, 0
    if e.human and w[52] and w[53] and s[3] > 0 then
        scouting = G.roll(1, 4)
        bonus = if scouting == 3 then G.roll(3, 7) + h.level // 7
            elseif scouting == 4 then G.roll(1, 2) + h.level // 20 else G.roll(1, 4) + h.level // 10
        if e.shown then
            r.dialogs[side].text = scoutingMessages[scouting]({hero = e.names[side], bonus = bonus})
        end
    end
    local aid = 100 + 2 * s[27]
    if h.specialty == 27 then aid += (h.level + 10) // 15 + 1 end
    local power = if A.count(sets.Soldier, w) >= 2 then 105 else 100
    if bit32.btest(h.career.path, A.Warrior) and h.career.level >= 4 then
        power += if h.career.path ~= A.Warrior then 10 elseif h.career.level == 5 then 20 else 15
    end
    local angels = if e.human then A.count(sets.Angels, w) else 0
    local slow = slowBy(e, side)
    local life = 100
    if w[94] then life += 2 end
    if w[95] then life += 4 end
    if w[96] then life += 6 end
    for i = 0, 20 do
        local at = 21 * side + i
        local f, t = e.stacks[at], r.stacks[at]
        if f.unit < 0 then continue end
        if troop(f) and f.count > 0 then
            if scouting == 1 then t.attack += bonus
            elseif scouting == 2 then t.defense += bonus
            elseif scouting == 3 then t.health += math.max(1, percent(t.health, bonus))
            elseif scouting == 4 then t.speed += bonus end
            if s[27] > 0 then t.health = math.max(t.health + 1, percent(t.health, aid)) end
        end
        if t.high > 0 and power > 100 then t.high = math.max(t.high + 1, percent(t.high, power)) end
        if f.unit == 146 and f.count > 0 and e.specialtyUnit[side] == 146 then
            t.low += h.level // 8
            t.high += h.level // 8
        end
        if i == e.officerSlot[side] and A.passive(o, 7) then
            local rate = percent(25, o.traits[6])
            t.attack += percent(h.primary[0], rate) - (if o.faction == 7 then h.primary[0] // 2 else 0)
            t.defense += percent(h.primary[1], rate) - (if o.faction == 7 then h.primary[1] // 2 else 0)
        end
        if not troop(f) then continue end
        if angels >= 5 and f.count > 0 then
            t.health = percent(t.health, if angels == 5 then 105 else 120)
            t.speed += angels - 4
        end
        t.speed -= math.clamp(t.speed - 3, 0, slow)
        if w[162] and f.count > 0 then t.high += 1 end
        if w[167] then t.health = percent(t.health, 110) end
        if w[103] and f.living then t.health += 2 end
        if w[104] and f.undead then
            t.attack += 1
            t.defense += 1
            t.speed += 1
        end
        if w[13] and (f.tier == 0 or f.tier == 1) then t.health += f.tier + 1 end
        if life > 100 and f.living then t.health = percent(t.health, life) end
    end
    if w[15] then
        local turns = if e.tactics and e.toggle[side] and s[19] > 0 then 2 else 1
        enchant(e, r, "troops", side, 36, turns, 3)
    end
end

local function commander(h: E.Adventurer, o: E.Officer, t: E.FighterStats)
    local v = o.traits
    if t.casts > 0 then t.casts -= 1 end
    if A.enabled(A.WeakOfficers) then
        t.attack -= h.primary[0] - h.primary[0] // 4
        t.defense -= h.primary[1] - h.primary[1] // 4
    end
    t.attack = percent(t.attack, v[0])
    t.defense = percent(t.defense, v[1])
    t.speed = math.max(1, percent(t.speed, v[4]) + o.constant)
    t.low = percent(t.low, v[2])
    t.high = percent(t.high, v[2])
    t.health = math.max(1, percent(t.health, v[3]))
    if A.officerShoots(o.path) then
        t.shooter = true
        t.shots = 24
    end
    if A.oneOf(o.path, {4, 14, 24}) then t.casts += 1 end
    if A.oneOf(o.path, {8, 18, 28}) then
        t.undead = true
        t.steady = true
    end
    if o.path == 9 then
        t.circling = false
        t.shooter = false
        t.shots = 0
    end
    if o.path == 16 and o.master then t.steady = true end
end

local function deployment(e: E.BattleStage, r: E.BattleStageResult, side: number)
    local second = e.stage == "second"
    local h, o = e.leaders[side], e.officers[side]
    local s = h.career.skills
    local pace = 0
    if s[0] > 0 then pace = if h.specialty == 0 then h.level // 15 + 2 else 1 end
    if s[2] == 4 or (not second and s[2] == 5) then pace += 1 end
    local supply = if h.worn[5] then M.gradeValue(e.plans[side].levels[3], 1, 1, 2) else 0
    local rank = s[19]
    local skill = A.rankValue(19, rank)
    local speed = Magic.skillAt(rank, 0, 1, 1, 2, 2)
    local damage = if rank == 5 then 1 else 0
    if rank > 0 and (h.hero == C.hero.gerwulf or h.hero == C.hero.lacus) then
        skill += h.level // 7
        if h.level >= 10 then damage += 1 end
        if h.level >= 20 then speed += 1 end
    end
    for i = 0, 20 do
        local at = 21 * side + i
        local f, t = e.stacks[at], r.stacks[at]
        if not troop(f) then continue end
        local mobile = not f.summoned and f.count > 0
        local shoot = hybrid(h, A.Hunter) and not f.summoned and not Magic.officer(f.unit) and f.shooter
        -- Round two removes only the opening speed bonuses. The Hunter's
        -- first-shot bonus is removed after pace and before the cart bonus.
        if second then
            if mobile then t.speed -= pace end
            if shoot and t.speed > 50 then t.speed -= 50 end
            if mobile then t.speed -= supply end
            t.speed = math.max(1, t.speed)
            continue
        end
        if mobile then t.speed += pace end
        if rank > 0 and f.count > 0 then
            t.speed += speed
            t.attack += skill
            t.defense += skill
            t.high += damage
        end
        if i <= 10 and h.career.path == A.Warrior and h.career.level == 5
            and ((f.unit >= 174 + 9 * side and f.unit <= 182 + 9 * side) or f.hex == 20 + 10 * side) then
            amplify(t, 120)
        end
        if shoot then t.speed += 50 end
        if i == e.officerSlot[side] and Magic.officer(f.unit) and f.count > 0 then commander(h, o, t) end
        if mobile then t.speed += supply end
    end
end

local function siege(e: E.BattleStage, r: E.BattleStageResult, side: number)
    local rank = e.leaders[side].career.skills[10]
    if rank == 0 then return end
    for i = side * 21, side * 21 + 20 do
        local f, t = e.stacks[i], r.stacks[i]
        if f.unit < 0 then continue end
        if M.machine(f.unit) and f.count > 0 then t.health = percent(t.health, 100 + A.rankValue(10, rank)) end
        if e.fort > 0 then t.attack += Magic.skillAt(rank, 2, 3, 4, 6, 8) end
        if f.shooter then t.high += Magic.skillAt(rank, 1, 1, 2, 2, 3) end
    end
end

local taughtHealth = {1, 1, 2, 3, 4, 5, 7}
local taughtDamage = {1, 1, 1, 2, 2, 2, 3}
local function treatment(f: E.Fighter, t: E.FighterStats)
    t.attack += f.treated[0]
    t.defense += f.treated[1]
    t.speed += f.treated[4]
    if f.tier >= 0 and f.tier < 7 then
        t.health += f.treated[2] * taughtHealth[f.tier + 1]
        local bonus = f.treated[3] * taughtDamage[f.tier + 1]
        t.low += bonus
        t.high += bonus
    end
end

local function firstRound(e: E.BattleStage, r: E.BattleStageResult, side: number)
    local h, o = e.leaders[side], e.officers[side]
    local levels = e.plans[side].levels
    local led, commanded = e.present[side], e.officerSlot[side] >= 0
    local enemy = 1 - side
    local foe = e.officers[enemy]
    local warcry = e.present[enemy] and hybrid(e.leaders[enemy], A.Battlemage)
    local peace = e.officerSlot[enemy] >= 0 and A.passive(foe, 8)
    local rate = math.clamp(99 - foe.level // 5 - foe.traits[6] // 20, 1, 100)
    local function complete(set: typeof(sets.Battle)): boolean
        return led and e.human and A.count(set, h.worn) == #set.items
    end
    local battle = complete(sets.Battle)
    local total = 1
    local tent = false
    local slowest: E.FighterStats? = nil
    for i = 0, 20 do
        local at = 21 * side + i
        local f, t = e.stacks[at], r.stacks[at]
        if f.unit < 0 then continue end
        if f.unit == 147 then tent = true end
        if f.count > 0 and (f.unit < 146 or f.unit > 149) then total += f.count * t.health end
        if led and f.count > 0 then
            if f.unit == 146 then t.health += A.rankValue(20, h.career.skills[20]) end
            if levels[8] == 3 then treatment(f, t) end
        end
        if troop(f) and f.count > 0 and warcry then t.health = math.max(1, percent(t.health, 90)) end
        if commanded and i <= 10 and f.count > 0 then
            if (f.unit == 147 and A.passive(o, 1)) or (f.unit == 146 and A.passive(o, 6)) then
                t.health += percent(o.level * 15, o.traits[6])
            end
            if f.unit == 146 and A.passive(o, 6) then
                local bonus = percent(o.level // 9 + 1, o.traits[6])
                t.low += bonus
                t.high += bonus
            end
        end
        if troop(f) and f.count > 0 and peace then
            if t.health > 3 then t.health = math.max(1, percent(t.health, rate)) end
            if t.low > 2 then t.low = math.max(1, percent(t.low, rate)) end
            if t.high > 3 then t.high = math.max(t.low, percent(t.high, rate)) end
        end
        if commanded and e.defenderHuman and o.faction == 8 and o.magic > 0 and f.unit == 182 + 9 * side then
            t.casts = math.max(0, t.casts - o.magic + 1)
        end
        if (e.ai[side] or not led) and Magic.officer(f.unit) then t.casts = 0 end
        if not troop(f) then continue end
        if battle and f.count > 0 then t.health += 5 end
        if i <= 10 and f.count > 0 and t.speed > 1 and (not slowest or t.speed < slowest.speed) then slowest = t end
        if led and h.worn[100] then
            t.low += 1
            t.high += 1
        end
    end
    if warcry then A.tell(r.notes, text.warCry({hero = e.names[enemy]})) end
    if peace then A.tell(r.notes, text.astralSpirit({reduction = 100 - rate})) end
    if not led then return end
    if tent then
        local budget = total // 50 + Magic.skillAt(h.career.skills[27], 100, 250, 400, 600, 1000)
        if levels[7] > 0 then
            budget = (budget + M.gradeValue(levels[7], 300, 600, 1000)) * M.gradeValue(levels[7], 110, 115, 125) // 100
        end
        if e.aided[side] and A.passive(o, 1) then budget += percent(o.level * 30, o.traits[6]) end
        r.budget[side] = A.amount(budget)
        r.saveBudget[side] = side == 0 and r.budget[side] > 0
    end
    if hybrid(h, A.Hunter) then A.tell(r.notes, text.firstShot({hero = e.names[side]})) end
    if complete(sets.Light) then enchant(e, r, "troops", side, 41, 50, 1) end
    if complete(sets.Basilisk) then
        enchant(e, r, "troops", enemy, 71, 2, 1)
        r.sound = "POISON.wav"
    end
    if complete(sets.Dark) then enchant(e, r, "troops", enemy, 42, 50, 1) end
    if complete(sets.Veil) then enchant(e, r, "troops", side, G.roll(30, 33), 50, 1) end
    if complete(sets.Pegasus) and slowest then slowest.speed += 5 end
end

local function machineBuffs(e: E.BattleStage, r: E.BattleStageResult, side: number)
    local h = e.leaders[side]
    local levels = e.plans[side].levels
    local rate = M.output(h, e.plans[side]).efficiency
    for i = 0, 20 do
        local at = side * 21 + i
        local f, t = e.stacks[at], r.stacks[at]
        if f.unit < 0 then continue end
        if M.machine(f.unit) then t.health = percent(t.health, rate) end
        if h.worn[50] and i <= 10 and f.hex == 20 + 10 * side then amplify(t, 115) end
        if levels[9] > 0 and M.machine(f.unit) then
            t.defense += M.gradeValue(levels[9], 5, 10, 20)
            t.health += M.gradeValue(levels[9], 250, 500, 1000)
        end
        if h.worn[5] and levels[5] > 0 and not A.oneOf(f.unit, {145, 147, 148, 149}) then
            if levels[5] == 3 then t.low += 3 end
            t.high += levels[5]
        end
        if h.worn[6] and levels[20] > 0 and f.living then
            t.health = math.max(t.health + 1, percent(t.health, 100 + 5 * levels[20]))
        end
    end
    local shields = levels[21]
    if shields > 0 then
        local pick = if shields == 3 then 0 else G.roll(27, 29)
        for id = 27, 29 do
            local effect = if id == 29 then 33 else 66
            if shields == 3 or (shields == 1) == (id == pick) then
                enchant(e, r, "machines", side, id, 99, 3, effect)
            end
            if shields == 3 then enchant(e, r, "army", side, id, 1, 3, effect) end
        end
    end
    if levels[23] == 3 then
        for i = 18 * side, 18 * side + 17 do
            if e.beside[i] >= 0 then
                r.auras[i].bonus = rate // 25
                r.auras[i].glow = 20
            end
        end
    end
end

local function stage(e: E.BattleStage, r: E.BattleStageResult)
    for side = 0, 1 do
        if e.stage == "first" then
            firstRound(e, r, side)
        elseif not e.present[side] then
            if e.stage == "field" and e.present[1 - side] then
                local slow = slowBy(e, side)
                for i = side * 21, side * 21 + 20 do
                    local t = r.stacks[i]
                    if troop(e.stacks[i]) then t.speed -= math.clamp(t.speed - 3, 0, slow) end
                end
            end
        elseif e.stage == "field" then
            field(e, r, side)
        elseif e.stage == "ready" then
            -- Deployment can add casters after the initial field bonuses.
            if e.leaders[side].worn[C.item.slavasRingOfPower] then
                for i = 21 * side, 21 * side + 20 do
                    local t = r.stacks[i]
                    if t.casts > 0 then t.casts += 1 end
                end
            end
        elseif e.stage == "visible" then
            local seen = e.foresight[side]
            if seen.spell > 0 and e.shown and e.leaders[side].human then
                local dialog = r.dialogs[side]
                dialog.text = T.advanced_classes.magic.vision({
                    hero = e.names[side], spell = G.name("spell", seen.spell), bonus = seen.power,
                })
                dialog.picture = 9
                dialog.item = seen.spell
            end
        elseif e.stage == "deployed" or e.stage == "second" then
            deployment(e, r, side)
        elseif e.stage == "opening" then
            siege(e, r, side)
        elseif e.stage == "last" then
            machineBuffs(e, r, side)
        end
    end
end

return table.freeze({stage = stage})
