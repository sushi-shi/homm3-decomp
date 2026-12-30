--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local W = require("../api/world")
local T = require("../api/text")
local A = require("./class_traits")
local Careers = require("./careers")
local Officers = require("./career_officers")
local Spells = require("./officer_spells")
local Magic = require("./class_magic")
local text = T.advanced_classes.battle
local percent = A.percent
local tell = A.tell

-- A Shield or a Bloodlust that an officer cast serves for one blow.
local function stackOf(s: E.HitStack): W.Stack?
    local battle = W.game.battle
    return if battle then battle:at(s.hex) else nil
end
local function charged(s: E.HitStack, spell: number): boolean
    return s.turns[spell] > 0 and Spells.charged(stackOf(s), spell)
end
local function discharge(s: E.HitStack)
    local stack = stackOf(s)
    if stack then Spells.charge:set(stack, 0) end
end

local function mastery(o: E.Officer, path: number): boolean
    return (o.path == path and o.master) or o.inherited == path
end

local function gift(unit: number, o: E.Officer, town: number): boolean
    return (unit - 174) % 9 == town or bit32.btest(o.second, bit32.lshift(1, town))
end

local function ordinary(e: E.Hit): boolean
    return e.kind == "melee" or e.kind == "shot" or e.kind == "around"
end

-- The game also calls this step for damage previews, before the final
-- kind of blow is known. Only a live hit can spend the Hardened Shield.
local function weigh(e: E.Hit, r: E.HitResult)
    local a, d = e.attacker, e.target
    local x, y = e.sides[a.side], e.sides[d.side]
    local holder = e.sides[a.control]
    if e.preview then
        local item = C.item
        local machine = x.present and e.shooting and a.unit == C.creature.ballista
        local weapon = holder.present and (holder.leader.worn[item.swordOfSharpness] or holder.leader.worn[item.dragonEyeRing])
        local armor = y.present and d.tier == 0 and y.leader.worn[item.mithrilMail]
        if not (machine or weapon or armor) then return end
    end
    if not e.preview and r.damage > 1 and y.present and y.hardened and y.leader.worn[154] then
        A.show(r.shown, 86)
        r.hardened = true
        tell(r.notes, text.hardenedShield())
        r.damage = r.damage // 2
    end
    if r.damage > 0 and y.present and y.leader.worn[147] and d.tier == 0 then
        r.damage = math.max(1, r.damage - e.constant // 2)
    end
    if r.damage > 0 and holder.present then
        if holder.leader.worn[148] and d.health >= 500 then r.damage = A.amount(r.damage + e.constant // 4) end
        if holder.leader.worn[153] and d.dragon then r.damage = A.amount(r.damage + e.constant // 4) end
    end
    if not x.present then return end
    if a.unit == 146 and e.shooting then r.damage = percent(r.damage, x.efficiency) end
    local o, h = x.officer, x.leader
    if not e.preview and e.officer and Magic.officer(a.unit) and gift(a.unit, o, 4) then
        r.track = true
        r.trackPower = o.traits[6]
    end
    if Magic.officer(a.unit) then
        if (o.path == 11 and d.tier >= 6) or (o.path == 21 and not d.living) then
            r.damage = percent(r.damage, 110 + 2 * o.kills)
        end
        if o.path == 12 then
            local share = math.min(50, 7 + o.kills // 7)
            r.damage = A.amount(r.damage + d.count * d.health * share // (if d.health > 5000 then 200 else 100))
        end
        if o.path == 27 then r.damage = percent(r.damage, 100 + x.distance * math.min(5, o.kills // 50 + 1)) end
    end
    local extra = 0
    if not e.shooting and charged(a, 43) then
        extra += (50 + d.count * d.health // 50 + o.magic * o.level * 3) * o.traits[5] // 100
    end
    if h.career.path == A.Explorer and h.career.level == 5 then extra += a.count end
    if e.shooting then
        if h.worn[60] then extra += 4 * h.level end
    else
        if d.living and h.worn[8] then extra += 2 * h.level + 25 end
        if d.undead and h.worn[9] then extra += 2 * h.level + 30 end
    end
    local pieces = A.count(A.sets.Devil, h.worn)
    if pieces >= 3 then extra += 50 end
    if pieces >= 4 then extra += 100 end
    r.damage = A.amount(r.damage + extra)
end

local function cast(r: E.HitResult, id: number, turns: number)
    for i = 0, #r.casts - 1 do
        local effect = r.casts[i]
        if effect.turns == 0 then
            effect.spell = id
            effect.turns = turns
            effect.rank = 3
            return
        end
    end
end

-- A controlled attacker still earns its own commander rewards, but
-- the mana gain goes to the hero whose order opened the attack.
local function rewards(e: E.Hit, r: E.HitResult, dealt: number)
    local a = e.attacker
    local side, acting = e.sides[a.side], e.sides[e.acting]
    local o = side.officer
    if acting.present and gift(a.unit, acting.officer, 2) then
        local level = acting.officer.level
        local base = if level >= 50 then 6 elseif level >= 35 then 4 elseif level >= 20 then 3 else 2
        local gain = percent(base, acting.officer.traits[6])
        r.mana = math.max(0, math.min(gain, acting.maximum - acting.mana))
    end
    if gift(a.unit, o, 5) and dealt > 0 and side.gold < 1000000 then
        local gold = percent(dealt, 80)
        if e.kind == "around" then gold = percent(gold, 80) end
        r.gold = math.min(1000000 - side.gold, percent(gold, o.traits[6]))
    end
    if gift(a.unit, o, 0) and dealt > 0 and side.experience < 10000000 then
        local base = if e.action == "shoot" then dealt // 2 else dealt
        r.experience = A.amount(base * (200 + 5 * o.level) * o.traits[6] // 10000, 10000000 - side.experience)
    end
end

local function absorb(r: E.HitResult, amount: number)
    if amount >= r.damage then
        tell(r.sounds, "CRUSDFND.wav")
        r.damage = 0
        r.blocked = true
    else
        r.damage -= amount
    end
end

local function impact(e: E.Hit, r: E.HitResult)
    local a, d = e.attacker, e.target
    local x, y = e.sides[a.side], e.sides[d.side]
    local acting, holder = e.sides[e.acting], e.sides[a.control]
    local h, o = x.leader, x.officer
    local usual, fought = ordinary(e), e.action ~= "none"
    local attack, chief = e.action == "attack", Magic.officer(a.unit)
    if e.luck == -1 then r.damage = math.max(1, r.damage // 2)
    elseif e.luck > 0 then r.damage = percent(r.damage, e.luck) end
    if e.kind == "behind" then
        if fought and acting.present then r.dealt = math.min(r.damage, d.life) end
        return
    end
    if usual and e.kind ~= "shot" and attack and e.answer and y.present
        and bit32.btest(y.leader.career.path, A.Warrior) and y.leader.career.level == 5 then
        r.damage = r.damage // 2
        tell(r.sounds, "CRUSDFND.wav")
    end
    if usual and attack and x.present then
        local odds = Magic.physicalCritical(h)
        if A.chance(odds.chance) then
            local extra = percent(r.damage, odds.power) - r.damage
            if extra > 0 then
                r.damage += extra
                tell(r.sounds, "slayer.wav")
                tell(r.notes, text.criticalHit({damage = extra}))
            end
        end
    end
    if usual and fought and y.present and not d.summoned and y.leader.career.path == A.Druid
        and y.leader.career.level >= 4 then
        absorb(r, 4 * y.leader.level)
    end
    if usual and charged(d, 27) and not d.summoned then
        local guard = y.officer
        local shield = percent(50 + d.count * d.health // 100 + guard.magic * guard.level * 2, guard.traits[5])
        absorb(r, shield)
        discharge(d)
    end
    if usual and e.kind ~= "shot" and charged(a, 43) and x.present then discharge(a) end
    local dealt = math.min(r.damage, d.life)
    if usual and fought and chief and x.present then rewards(e, r, dealt) end
    if e.kind == "fireball" and not e.aimed and e.acting == d.side then r.blocked = true end
    if fought and acting.present then r.dealt = dealt end

    -- Damage credit precedes the remaining artifact defenses and dodge.
    if usual and fought and y.present and not d.summoned and y.leader.worn[163] then absorb(r, 50) end
    if usual and fought and x.present and not e.quick then
        if h.worn[102] and not d.undead and d.turns[42] < 3 and A.chance(20) then
            cast(r, 42, 2)
            A.show(r.shown, 40)
            tell(r.sounds, "CURSE.wav")
        end
        if h.worn[105] and not d.steadfast and G.roll(0, if e.action == "shoot" then 180 else 130) <= 6 then
            cast(r, 60, 1)
            A.show(r.shown, 21)
            tell(r.sounds, "HYPNOTIZ.wav")
        end
    end
    if y.present and not Magic.officer(d.unit) and not A.siegeUnit(d.unit) and not d.summoned then
        local w = y.leader.worn
        if e.action == "shoot" and (e.kind == "shot" or e.kind == "fireball" or e.kind == "cloud") and w[31] then
            absorb(r, 2 * y.leader.level + 5)
        end
        if attack and e.kind == "melee" and w[25] then absorb(r, 2 * y.leader.level) end
        if attack and e.kind == "melee" and w[16] and r.damage > 1 and A.chance(8) then
            r.damage = r.damage // 2
            tell(r.sounds, "CRUSDFND.wav")
        end
    end
    if e.kind == "melee" and attack and not e.quick and x.present and not d.fireproof and not A.fireproof(d.unit) then
        local pieces = A.count(A.sets.Dragon, h.worn)
        if d.turns[31] == 0 and h.worn[38] and A.chance(50) then
            local fire = G.roll(5, 105) + 2 * h.level
            if pieces >= 4 then fire += 50 end
            if pieces >= 5 then fire += 100 end
            r.damage = A.amount(r.damage + fire * (if h.worn[81] then 2 else 1))
        end
        if (d.turns[31] == 0 or d.rank[31] ~= 3) and pieces == 6 and r.damage >= 4 then
            r.burn = r.damage // 4
            cast(r, 21, if d.side == 0 and e.targetSlot == 0 then 2 else 1)
        end
    end
    if usual and fought and y.present then
        local w = y.leader.worn
        local evade = (if w[97] then 3 else 0) + (if w[69] then 3 else 0)
        if w[97] and w[69] and w[99] then evade = 10 end
        if A.chance(evade) then
            tell(r.sounds, "AIRSHELD.wav")
            r.damage = 0
            r.blocked = true
            tell(r.notes, text.dodge())
        end
    end
    if (e.kind == "melee" or e.kind == "around") and r.damage > 0 and d.living and not A.oneOf(a.unit, {63, 159, 154}) then
        local w = holder.leader.worn
        local rate = 0
        if holder.present and w[55] then rate = if w[54] and w[56] then 5 else 1 end
        if chief and x.present and o.path == 19 then rate += 25 end
        r.drain = percent(r.damage, rate)
    end
    if e.kind == "around" and chief and not e.aimed then
        local rate = if holder.present and holder.leader.hero == C.hero.vey then 2 * holder.leader.level + 73 else 50
        local scaled = percent(r.damage, rate)
        if scaled > 0 then r.damage = scaled end
    end
    if usual and fought and chief and x.present then
        if mastery(o, 3) and A.chance(50) then
            local cut = G.roll(1, 2)
            r.speed = -math.clamp(d.speed - 3, 0, cut)
            r.attack = -math.clamp(d.attack - 1, 0, cut)
        end
        local chance = if x.chance == 0 then 100 else x.chance
        if o.path == 17 and r.damage > 0 and A.chance(chance) then
            local resource = G.roll(0, 5)
            local amount = percent(G.roll(1, 2) + (if o.master then 1 else 0), 100 + o.kills)
            r.goods[resource] = amount
            local finder = if W.game.battle then W.game.battle:player(a.side) else nil
            if finder then
                local total = Careers.goods(resource)
                total:set(finder, math.min(2147483647, total:get(finder) + amount))
            end
            r.chance = math.max(20, chance - 10)
            Officers.chance:set(a.side, r.chance)
            tell(r.notes, text.prospector())
        end
    end
end

local function finishHit(e: E.Hit, r: E.HitResult)
    local a, d = e.attacker, e.target
    local x, y = e.sides[a.side], e.sides[d.side]
    local chief, target = Magic.officer(a.unit), Magic.officer(d.unit)
    local fought = e.action ~= "none"
    r.blocked = e.blocked
    if not ordinary(e) then return end
    if fought and target and e.block then
        local bonus = if y.present and y.leader.hero == C.hero.torosar then y.leader.level // 2 else 0
        if A.chance(30 + bonus) then
            r.damage = percent(r.damage, math.max(5, 50 - bonus))
            tell(r.sounds, "CRUSDFND.wav")
            A.show(r.shown, 84)
        end
    end
    if fought and target and y.present and a.tier >= 6 and y.officer.path == 11 and y.officer.master then
        r.damage = r.damage // 2
    end
    r.spent = e.kind == "shot" and e.action == "shoot" and chief and e.officer and x.present and x.officer.path == 12
    if e.answer and e.kind ~= "shot" and e.action == "attack" and chief and x.present and x.officer.path == 13 then
        r.damage = percent(r.damage, 105 + x.officer.kills)
    end
    if fought and e.guard > 0 and e.guardDistance >= 0 and e.guardDistance <= 2 and y.officer.path == 23 then
        local taken = math.min(e.guard, percent(r.damage, math.max(10, 95 - y.officer.kills // 4)))
        if taken == e.guard and e.saver and y.officer.master then
            r.saved = true
            taken -= 1
            tell(r.notes, text.avengerSurvives())
        end
        r.transfer = taken
        r.damage = 1
        r.absorbed = text.avengerDamage({damage = taken})
    end
    if fought and target and y.present and y.officer.path == 7 and A.chance(A.dodge(d.speed)) then
        tell(r.sounds, "AIRSHELD.wav")
        r.damage = 0
        r.blocked = true
    end
    if e.kind == "shot" and e.action == "shoot" and not e.answer and chief and x.present
        and x.officer.path == 18 and r.damage > 0 then
        r.cloud = true
        r.splash = percent(r.damage // 2, 110 + x.officer.kills)
        for i = 0, #e.neighbors - 1 do
            local f = e.neighbors[i]
            r.spread[i] = f.living and f.stack.side == d.side and f.stack.count > 0
        end
    end
end

local function hit(e: E.Hit, r: E.HitResult)
    if e.part == "indirect" then
        -- During the hero's attack even a moat, stare or reflected spell
        -- counts toward the damage total for the weapon.
        if e.action == "attack" or e.action == "shoot" then r.dealt = math.min(e.damage, e.target.life) end
    elseif e.part == "weigh" then weigh(e, r)
    elseif not e.preview then
        if e.part == "strike" then impact(e, r) else finishHit(e, r) end
    end
end

local resurrection = {85, 82, 80, 78, 75, 65, 45}
local function start(e: E.HitStart, r: E.HitStartResult)
    local a, d, x = e.actor, e.target, e.side
    if not x.present then return end
    local o = x.officer
    local chief = Magic.officer(a.unit)
    if not e.quick and (e.action == "attack" or e.action == "shoot") then
        local strikes = r.strikes
        if chief then
            local path = if e.action == "attack" then 1 else 2
            if (mastery(o, path) or o.inherited == 7) and G.roll(0, 2) == 1 then strikes += 1 end
            if (o.path == 11 or o.path == 21) and A.chance(25) then strikes += 1 end
            if o.path == 17 then strikes += 1 end
            if o.master and A.oneOf(o.path, {7, 17, 27}) then strikes += 1 end
        end
        if (a.unit == C.creature.ballista or not A.siegeUnit(a.unit)) and A.count(A.sets.Devil, x.leader.worn) == 5 and A.chance(25) then
            strikes += 1
        end
        if a.unit == C.creature.ballista and e.action == "shoot" then
            -- The game already grants a second shot at Advanced Artillery.
            local usual = if e.skills[C.skill.artillery] >= 2 then 2 else 1
            strikes += math.max(0, e.trainedShots - usual)
        end
        r.strikes = math.min(20, strikes)
    end
    if not chief then return end
    if e.action == "attack" and e.aimed and gift(a.unit, o, 3) and not d.steadfast and d.turns[34] == 0 and d.rank[34] <= 0 then
        r.charmLimit = percent(a.health + 75 * o.level, o.traits[6])
        if d.count * d.health < r.charmLimit then
            r.influence.spell = 60
            r.influence.turns = 2
            r.influence.rank = 3
            r.cue.message = text.charm({source = e.name, target = e.foe})
            r.cue.sound = "hypnotiz.wav"
            r.cue.effect = 21
            r.cue.delay = 100
        end
    end
    if e.action == "cast" then
        if e.aimed and (a.unit - 174) % 9 == 0 and d.count < d.initial and d.tier >= 0 and d.tier < 7 then
            local chance = resurrection[d.tier + 1] + math.modf((o.traits[5] - 100) / 4)
            if A.chance(chance) then r.resurrect = 7 - d.tier end
        end
    end
    if o.path == 27 and (e.action == "move" or e.action == "attack") then
        r.distance = math.max(0, e.distance - (if e.action == "attack" then 1 else 0))
        Officers.distance:set(a.side, Officers.distance:get(a.side) + r.distance)
    end
end

local function poison(cast: E.AfterCast)
    cast.spell = 71
    cast.rank = 1
    cast.power = 3
end

local function afterOrder(e: E.HitOver, r: E.HitOverResult)
    local a, d = e.acting, e.target
    if d.stack.generation > 0 and (e.action == "attack" or e.action == "shoot") then
        -- Both sides draw before either poison takes effect.
        local attack = e.poison and G.roll(0, 99) < 50
        local answer = e.action == "attack" and e.retaliationPoison and e.answers and d.stack.count > 0
            and not e.freeAttack and G.roll(0, 99) < 50
        if attack and d.living and d.stack.count > 0 then poison(r.attack) end
        if answer and a.living and a.count > 0 then poison(r.answer) end
    end
    if not e.rally or a.count <= 0 then return end
    for i = 0, #e.allies - 1 do
        local ally = e.allies[i]
        if ally.count <= 0 or A.siegeUnit(ally.unit) then continue end
        r.bonuses[i].attack = 4
        r.bonuses[i].defense = 4
        r.bonuses[i].speed = 1
    end
    r.rallyCue.sound = "Heroism.wav"
    r.rallyCue.message = text.generalVictory()
end

local function finish(e: E.HitOver, r: E.HitOverResult)
    if e.phase == "next" then
        afterOrder(e, r)
        return
    end
    if e.before > e.after then
        -- Fill a stack of Skeleton Warriors first, then try Skeletons.
        for _, id in ipairs({C.creature.skeletonWarrior, C.creature.skeleton}) do
            local choices: {number} = {}
            for i = 0, #e.bones - 1 do
                choices[i] = if e.bones[i].unit == id and e.bones[i].room > 0 then 1 else 0
            end
            local slot = A.weighted(choices, #e.bones)
            if slot < 0 then continue end
            local lost = (e.before - e.after) // (if e.shooting then 10 else 5)
            r.slot = slot
            r.raised = math.clamp(percent(lost, e.passive), 1, e.bones[slot].room)
            r.raiseCue.message = text.soulEater({count = r.raised})
            r.raiseCue.sound = "ANIMDEAD.wav"
            r.raiseCue.effect = 4
            r.raiseCue.delay = 100
            break
        end
    end
    if not Magic.officer(e.acting.unit) or not e.side.present then return end
    local o = e.side.officer
    if o.path == 26 then
        r.rally = Magic.officer(e.original) and e.target.stack.life == "fallen" and o.master and e.acting.count > 0
        if (e.action == "move" or e.action == "defend" or e.action == "attack") and A.chance(o.kills // 10 + 20) then
            for i = 0, #e.foes - 1 do
                r.frighten[i] = e.foes[i].count > 0 and e.distance[i] >= 0 and e.distance[i] <= 2
            end
            r.fearCue.sound = "Fear.wav"
            r.fearCue.effect = 15
            r.fearCue.delay = 100
        end
    end
    r.again = o.path == 16 and o.master and e.ready and e.action ~= "none" and e.action ~= "defend"
end

local function prize(e: E.HitPrize, r: E.HitPrizeResult)
    if not e.survived then return end
    if e.gold > 0 then
        r.pay = e.gold
        r.currentPlayer = e.owner < 0
        r.gold = text.bruteGold({gold = e.gold})
    end
    if e.experience > 0 then
        r.award = e.experience
        r.experience = text.paladinExperience({experience = e.experience})
    end
end

return table.freeze({hit = hit, start = start, finish = finish, prize = prize, gift = gift, mastery = mastery})
