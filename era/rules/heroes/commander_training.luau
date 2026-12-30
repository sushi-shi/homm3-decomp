--!strict
-- How a hero comes by a Commander and what the Commander learns. It starts
-- with the hero or is hired in a town, earns the experience of the hero and
-- chooses a skill at every level.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local Laws = require("../world/laws")
local T = require("../api/text")
local W = require("../api/world")
local Commanders = require("./commanders")
local Service = require("./commander_service")
local Sheet = require("./commander_sheet")
local game, ui = W.game, W.ui

type Commander = Commanders.Commander
local maxValue = 2147483647
local gold = C.resource.gold

-- A lesson of a Paladin counts half again. The same goes for a loss.
local function paladinTraining(earned: number): number
    local bonus = G.measure("reward", math.abs(earned))
    return if earned < 0 then earned - bonus else earned + bonus
end

-- Automatic basic skill choices by hero class, in Attack, Defense,
-- Health, Damage, Magic and Speed order.
local weights: {{number}} = {
    {5, 15, 20, 5, 35, 20}, {13, 35, 5, 20, 7, 20},
    {13, 5, 20, 20, 35, 7}, {35, 13, 7, 20, 5, 20},
    {10, 5, 20, 20, 15, 30}, {30, 15, 35, 10, 5, 5},
    {20, 13, 5, 35, 7, 20}, {10, 15, 30, 20, 5, 20},
    {15, 10, 10, 5, 20, 40}, {5, 10, 15, 20, 10, 40},
    {5, 9, 30, 18, 25, 13}, {20, 5, 20, 30, 10, 15},
    {5, 25, 5, 5, 25, 35}, {20, 15, 10, 5, 30, 20},
    {35, 5, 15, 5, 10, 30}, {35, 30, 5, 5, 10, 15},
    {15, 10, 20, 30, 5, 20}, {30, 20, 20, 15, 5, 10},
}

-- Up to six lessons for the next level: basic skills and, from
-- `Commanders.promotion.talent` on, talents. A pair at the fourth rank opens
-- one talent. "first" is the first of those, which the computer prefers.
local function lessons(c: Commander): ({Commanders.Promotion}, Commanders.Promotion)
    local known: C.Amount, advanced: C.Amount = Commanders.trained(c.skills, C.mastery.basic),
        Commanders.trained(c.skills, C.mastery.advanced)
    local choices: {Commanders.Promotion} = {}
    for i: Commanders.Stat = Commanders.stat.attack, Commanders.stat.speed do
        local rank: C.Mastery = c.skills[i]
        if rank >= Commanders.maxRank then continue end
        local allowed = if rank == C.mastery.none then known < Commanders.limit()
            elseif rank < C.mastery.master then known > rank else rank == C.mastery.master and advanced >= 4
        if allowed then table.insert(choices, i) end
    end
    local first: Commanders.Promotion, id: Commanders.Talent = Commanders.promotion.none, Commanders.talent.pierce
    for a: Commanders.Stat = Commanders.stat.attack, Commanders.stat.magic do
        for b: Commanders.Stat = a + 1, Commanders.stat.speed do
            if c.skills[a] >= C.mastery.master and c.skills[b] >= C.mastery.master
                and not Commanders.has(c.abilities, id) then
                if first < Commanders.promotion.skill then first = Commanders.promotion.talent + id end
                if #choices < 6 then table.insert(choices, Commanders.promotion.talent + id) end
            end
            id += 1
        end
    end
    return choices, first
end

local function automatic(hero: W.Hero, choices: {Commanders.Promotion},
    first: Commanders.Promotion): Commanders.Promotion
    if first >= Commanders.promotion.skill then return first end
    local weight, total: C.Amount = weights[hero.profession + 1], 0
    for _, choice in ipairs(choices) do total += weight[choice + 1] end
    if total == 0 then return Commanders.promotion.none end
    local roll = G.roll(1, total)
    for _, choice in ipairs(choices) do
        roll -= weight[choice + 1]
        if roll <= 0 then return choice end
    end
    return Commanders.promotion.none
end

local function learn(c: Commander, lesson: Commanders.Promotion)
    if lesson >= Commanders.promotion.talent then
        c.abilities = bit32.bor(c.abilities, bit32.lshift(1, lesson - Commanders.promotion.talent))
    elseif lesson >= Commanders.promotion.skill then
        c.skills[lesson] += 1
        if lesson == Commanders.stat.magic and c.resistanceRank < Commanders.maxRank then c.resistanceRank += 1 end
    end
end

-- Whether the experience reaches so many levels further.
local function due(c: Commander, levels: number): boolean
    local level = c.level + levels
    if level > Commanders.maxLevel then return false end
    local threshold = Commanders.nextLevel(level - 1)
    return threshold > 0 and c.experience >= threshold
end

-- A person sees the Commander with the next level and picks. One who sends the
-- Commander away keeps that level for the next owner of the record.
local function train(hero: W.Hero, c: Commander, asking: boolean)
    local many = false
    while due(c, 1) do
        local choices, first = lessons(c)
        local pick: Commanders.Promotion = Commanders.promotion.none
        if asking then
            many = many or due(c, 4)
            c.level += 1
            local answer = Sheet.promotion(hero, c, choices, many)
            c.level -= 1
            if answer.dismissed then
                c.level += 1
                Service.dismiss(hero, c)
                return
            end
            asking = not answer.skip
            pick = if asking then answer.choice else automatic(hero, choices, first)
        else
            pick = automatic(hero, choices, first)
        end
        c.level += 1
        learn(c, pick)
        Commanders.save(hero, c)
    end
end

-- The first of all experience has its bonus in every class system.
local function credit(hero: W.Hero, c: Commander, amount: number, initial: boolean): number
    local classes = G.enabled("advanced_classes")
    if c.faction == Commanders.class.paladin and (initial or not classes) then amount = paladinTraining(amount) end
    c.experience = math.clamp(c.experience + amount, 0, maxValue)
    if not c.spoils or c.faction ~= Commanders.class.brute then return 0 end
    c.spoils = false
    return if classes then 0 else math.max(0, amount // 2)
end

local function learned(e: E.Learned, _: E.LearnedResult)
    local hero = assert(e.hero)
    Service.settle(hero)
    if e.gained == 0 and Commanders.kept:get(hero) == Commanders.record.none then return end
    local c = Commanders.alive(hero)
    if not c then return end
    local owner = hero.owner
    if e.gained ~= 0 or c.spoils then
        local pay = credit(hero, c, e.gained, false)
        Commanders.save(hero, c)
        if owner and pay > 0 then
            pay = math.min(pay, maxValue - owner:resource(gold))
            if owner:give(gold, pay) then
                ui:found(game:cell("znpc00.txt", Commanders.line.bodiesSold, Commanders.column.text) or "", gold, pay)
            end
        end
    end
    train(hero, c, not e.setup and owner ~= nil and owner.present)
end

-- Every hero has a record from the start, also those who wait for a tavern.
local function found(_e: E.MapRead, _: E.MapReadResult)
    if not Commanders.starts() then return end
    for _, hero in ipairs(game.heroes) do
        if Commanders.kept:get(hero) ~= Commanders.record.none then continue end
        local c = Commanders.fresh(hero)
        if hero.experience ~= 0 then credit(hero, c, hero.experience, true) end
        Commanders.save(hero, c)
        train(hero, c, false)
    end
end

local function restored(e: E.Ready, _: E.ReadyResult)
    if not e.loading or not Commanders.starts() then return end
    for _, hero in ipairs(game.heroes) do
        if Commanders.kept:get(hero) == Commanders.record.none then Commanders.save(hero, Commanders.fresh(hero)) end
    end
end

-- The specialties of the heroes teach their Commanders once the map is ready.
local function gifts(_e: E.MapPrepared, _: E.MapPreparedResult)
    for _, hero in ipairs(game.heroes) do
        local gift = Commanders.gifts(hero)
        local c = if gift ~= 0 then Commanders.of(hero) else nil
        if c then
            c.abilities = bit32.bor(c.abilities, gift)
            Commanders.save(hero, c)
        end
    end
end

-- The list of the classes for a new Commander. The last but one keeps the
-- class that goes with the hero.
export type ClassRow = number
local classRow = table.freeze({
    paladin = 1, hierophant = 2, guardian = 3, succubus = 4, soulEater = 5, brute = 6, ogre = 7, shaman = 8, spirit = 9,
    automatic = 10, cancel = 11,
})
-- What comes of it, a class or this.
export type ClassChoice = number
local classChoice = table.freeze({automatic = 9})

local function chooseClass(): ClassChoice?
    local text = T.commander_class
    local rows: {string} = {}
    for faction: Commanders.Class = Commanders.class.paladin, Commanders.class.spirit do
        table.insert(rows, assert(game:creature(C.creature.paladinA + faction)).name)
    end
    table.insert(rows, text.automatic())
    table.insert(rows, text.cancel())
    local row: ClassRow? = ui:radio(text.title(), rows, classRow.paladin)
    return if row and row <= classRow.automatic then row - 1 else nil
end

-- A town of the hero's side hires a Commander or revives the fallen one. True
-- when it had something to offer, whatever the player answered.
local function offer(hero: W.Hero, town: W.Town, asking: boolean): boolean
    local owner, c = hero.owner, Commanders.read(hero)
    if not Commanders.enabled() or not owner or c.status == "alive" or town.owner ~= owner then return false end
    local text = T.commanders
    local hiring = c.status == "absent"
    if hiring then c = Commanders.none(hero.profession // 2) end
    local portrait = {C.picture.monster, C.creature.paladinA + c.faction}
    if not hiring then
        local guild = math.min(c.level // 10, 3)
        local built = 0
        while built < 5 and town:has(C.building.mageGuild1 + built) do built += 1 end
        if built < guild then
            if asking then
                ui:message(game:cell("znpc00.txt", Commanders.line.needsGuild + guild, Commanders.column.text) or "",
                    portrait)
            end
            return true
        end
    end

    local cost: C.Amount = if hiring then 1000 else G.measure("cost", 0, {level = c.level + 1})
    if owner:resource(gold) < cost then
        if asking then
            ui:message(if hiring then text.needHireGold({gold = cost}) else text.needRevivalGold({gold = cost}),
                {gold, cost})
        end
        return true
    end
    if not hiring then
        if asking then
            local pictures = if cost > 0 then {gold, cost, portrait[1], portrait[2]} else portrait
            if not ui:ask(if cost > 0 then text.revive({gold = cost}) else text.freeRevival(), pictures) then return true end
        end
        if cost > 0 and not owner:take(gold, cost) then return true end
        c.status = "alive"
        Commanders.save(hero, c)
        return true
    end

    if asking and not ui:ask(text.hire({gold = cost}), {gold, cost}) then return true end
    if asking and Commanders.chosen() then
        local class: ClassChoice? = chooseClass()
        if not class then return true end
        if class < classChoice.automatic then c.faction = class end
    elseif Commanders.enhanced() and not Commanders.chosen() then
        c.faction = town.faction
    end
    if not owner:take(gold, cost) then return true end
    c.status = "alive"
    c.abilities = bit32.bor(Commanders.gifts(hero), if Commanders.enhanced() then Commanders.innate(c.faction) else 0)
    if Laws.holds("heroExperience") then
        c.experience = if c.faction == Commanders.class.paladin then math.clamp(paladinTraining(5000), 0, maxValue) else 5000
    end
    Service.forget(hero)
    Commanders.save(hero, c)
    return true
end

local function arrive(e: E.Visiting, _: E.VisitingResult)
    local hero, object = assert(e.hero), assert(e.object)
    local town = object.town
    if town then offer(hero, town, e.human) end
end

-- A click on the tavern with Shift asks again for the hero in the town.
local function tavern(e: E.Clicked, r: E.ClickedResult)
    local town = assert(e.town)
    local hero = town.visitor or town.garrison
    if hero and offer(hero, town, true) then r.handled = true end
end

-- The Commanders of the computer put on what their heroes carry, in the order
-- of the pack and never a second piece of a kind.
local function dress(e: E.Visited, _: E.VisitedResult)
    local hero = assert(e.hero)
    if e.human or not hero.owner or #hero.pack == 0 then return end
    local c = Commanders.alive(hero)
    if not c then return end
    local changed, place: Commanders.Place = false, Commanders.place.first
    for _, piece in ipairs(hero.pack) do
        local item = piece.artifact
        if not Commanders.wearable(item) or Commanders.wearing(c, item) then continue end
        while place < Commanders.place.full and c.equipment[place] >= C.item.first do place += 1 end
        if place == Commanders.place.full then break end
        if piece:remove() then
            c.equipment[place], c.battles[place] = item, 0
            changed = true
        end
    end
    if changed then Commanders.save(hero, c) end
end

return table.freeze({
    learned = learned, found = found, restored = restored, gifts = gifts, arrive = arrive, tavern = tavern, dress = dress,
})
