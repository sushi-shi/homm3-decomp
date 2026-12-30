--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local Site = require("../api/site")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")
local Names = require("./landmark_sites")
local Artifacts = require("../heroes/artifact_kinds")

-- The Battle Academy and the School of Wizardry. Each building has one
-- skill and one artifact or spell of the day. A hero buys one lesson a day
-- in all buildings of a kind.
local skill, item, gold = C.skill, C.item, C.resource.gold
local tuition = 3000
local martial = {
    skill.archery, skill.leadership, skill.luck, skill.siegeBallistics,
    skill.battleTactics, skill.battlefieldBallistics, skill.offense, skill.defense,
}
-- Wisdom and each school of magic have two chances in the daily draw.
local arcane = {
    skill.wisdom, skill.mysticism, skill.eagleEye, skill.schoolOfFireMagic, skill.schoolOfAirMagic,
    skill.schoolOfWaterMagic, skill.schoolOfEarthMagic, skill.magicScholar, skill.intelligence, skill.sorcery,
    skill.wisdom, skill.schoolOfFireMagic, skill.schoolOfAirMagic, skill.schoolOfWaterMagic, skill.schoolOfEarthMagic,
}
local weapons = {
    item.centaursAxe, item.blackshardOfTheDeadKnight, item.greaterGnollsFlail, item.ogresClubOfHavoc,
    item.swordOfHellfire, item.sentinelsShield, item.helmOfTheAlabasterUnicorn, item.skullHelmet,
    item.helmOfTheChaos, item.crownOfTheSupremeMagi, item.armorOfWonder, item.redDragonFlameTongue,
    item.dragonScaleShield, item.dragonScaleArmor, item.bowOfElvenCherrywood, item.goldenBow,
    item.axeOfSmashing, item.mithrilMail, item.swordOfSharpness, item.bowOfSeeking, item.hardenedShield,
}
local spellPrices = {
    700, 300, 500, 400, 100, 400, 2000, 1000, 2000, 2000,
    300, 300, 300, 200, 600, 600, 800, 1000, 2000, 1700,
    700, 600, 1000, 1500, 500, 400, 1700, 500, 300, 800,
    100, 100, 100, 100, 1000, 600, 500, 600, 2000, 1200,
    1500, 600, 500, 500, 700, 600, 400, 600, 1700, 200,
    500, 200, 200, 800, 800, 800, 500, 1800, 1300, 1700,
    300, 800, 1000, 800, 100, 1500, 1200, 1200, 1200, 1200,
}

local function spellTier(): number
    return (W.game.day * 11 // 7) % 4 + 1
end

local function primaryCost(stat: C.Primary, base: number): number
    return G.measure("cost", 0, {rank = math.max(0, base - Names.minimum(stat))})
end

local function primaryGain(): number
    return G.measure("power", 0, {low = 1, high = 99})
end

type Words = typeof(T.battle_academy)
type Course = {text: string, price: number, score: number, buy: () -> boolean, last: boolean}

local function school(feature: string, subtype: C.Landmark, magic: boolean, words: Words)
    -- One plus the number of today's skill, spell or artifact in a building.
    local todaysSkill = State.object(feature .. ".skill") :: State.Saved<W.Object, C.Saved>
    local todaysStock = State.object(feature .. ".stock") :: State.Saved<W.Object, C.Saved>
    local studied = State.hero(feature .. ".studied")
    local copied = State.hero("school_of_wizardry.copied")
    local first: C.Primary = if magic then C.primary.power else C.primary.attack
    local wizardry = T.school_of_wizardry

    local function restock(_: E.DayStarted, _: E.DayStartedResult)
        local stock: {number} = {}
        if magic then
            local tier = spellTier()
            for id = 0, #spellPrices - 1 do
                local one = W.game:spell(id)
                if one and one.sold and one.level == tier then table.insert(stock, id) end
            end
        else
            for _, id in ipairs(weapons) do
                local one = W.game:artifact(id)
                if one and not one.banned and not one.disabled then table.insert(stock, id) end
            end
        end
        local skills = if magic then arcane else martial
        for _, place in ipairs(W.game:objects(C.object.pyramid)) do
            if place.subtype ~= subtype then continue end
            todaysSkill:set(place, 1 + skills[1 + G.roll(0, #skills - 1)])
            todaysStock:set(place, if #stock > 0 then 1 + stock[1 + G.roll(0, #stock - 1)] else 0)
        end
    end

    local function spent(hero: W.Hero, _: W.Object): string?
        if studied:get(hero) == W.game.day then return words.lessonTaken() end
        return if magic and copied:get(hero) == W.game.day then wizardry.copying() else nil
    end

    -- The computer estimates the cheapest training it can still take.
    local function worth(hero: W.Hero, place: W.Object): number
        local owner = hero.owner
        if not owner then return 0 end
        local fee = Names.maxInt
        local gain = primaryGain()
        for stat = first, first + 1 do
            local base = hero:base(stat)
            if base <= 99 - gain then fee = math.min(fee, primaryCost(stat, base)) end
        end
        local id = todaysSkill:get(place) - 1
        if id >= 0 then
            local rank = hero:skill(id)
            if rank < C.mastery.expert and (rank > 0 or hero.freeSkills > 0) then
                fee = math.min(fee, tuition)
            end
        end
        if fee == Names.maxInt or fee > owner:resource(gold) then return 0 end
        local value = hero.levelStep * hero.experienceWorth - fee * owner:worth(gold)
        return math.clamp(value // 10000, 0, Names.maxInt // 100)
    end

    local function courses(hero: W.Hero, place: W.Object, owner: W.Player): {Course}
        local list: {Course} = {}
        local purse = owner:resource(gold)
        local book = hero.book
        local wisdom = hero:skill(skill.wisdom)

        local function offer(name: string, price: number, score: number, last: boolean, buy: () -> boolean)
            local quote = if purse < price then words.shortOfGold({gold = price, lesson = name})
                elseif price ~= 0 then words.priced({gold = price, lesson = name})
                else words.freeLesson({lesson = name})
            table.insert(list, {
                text = quote, price = price, score = if purse < price then 0 else score, buy = buy, last = last,
            })
        end

        if magic and not book then
            offer(wizardry.buySpellbook(), 250, 100, false, function() return hero:equip(item.spellbook) end)
        end
        if not spent(hero, place) then
            local gain = primaryGain()
            for stat = first, first + 1 do
                local base = hero:base(stat)
                if math.max(base, hero:primary(stat)) > 99 - gain then continue end
                local cost = primaryCost(stat, base)
                offer(words.train({points = gain, skill = Names.primary[stat + 1]}), cost,
                    math.max(5, 90 - cost // 100), true, function() return hero:improve(stat, gain) end)
            end
            local id = todaysSkill:get(place) - 1
            local rank: C.Mastery = if id >= 0 then hero:skill(id) else C.mastery.expert
            if rank < C.mastery.expert and (rank > 0 or hero.freeSkills > 0) then
                local title = if Names.machine(id) and G.enabled("warfare") then words.warfare() else G.name("skill", id)
                local name = if rank == 0 then words.basic({skill = title})
                    elseif rank == C.mastery.basic then words.advanced({skill = title})
                    else words.expert({skill = title})
                offer(name, tuition, 75 + rank, true, function() return hero:setSkill(id, rank + 1) end)
            end
            local stock: C.Id = todaysStock:get(place) - 1
            if magic then
                local spell = if stock >= 0 then W.game:spell(stock) else nil
                if spell and spell.sold and book and not hero:knows(stock) and wisdom + 2 >= spellTier() then
                    offer(wizardry.learn({spell = G.name("spell", stock)}), G.measure("cost", spellPrices[stock + 1]),
                        70, true, function() return hero:teach(stock) end)
                end
            else
                local artifact = if stock >= 0 then W.game:artifact(stock) else nil
                if artifact and not artifact.banned and not artifact.disabled and hero.packRoom > 0 then
                    local price = if Artifacts.added(stock) then 15000 else G.measure("cost", artifact.price)
                    if price < Names.maxInt then
                        offer(G.name("artifact", stock), price, 40, true, function() return hero:equip(stock) end)
                    end
                end
            end
        end
        if magic and studied:get(hero) ~= W.game.day and book and wisdom >= C.mastery.expert then
            -- A packed scroll goes before a worn one with the same spell.
            local listed: {[number]: boolean} = {}
            for _, items in ipairs({hero.pack, hero.worn}) do
                for _, scroll in ipairs(items) do
                    local id = scroll.spell
                    local spell = if scroll.artifact == item.spellScroll then W.game:spell(id) else nil
                    if not spell or listed[id] or hero:knows(id) or not spell.sold then continue end
                    listed[id] = true
                    offer(wizardry.copy({spell = G.name("spell", id)}), spellPrices[id + 1], 95, false, function()
                        copied:set(hero, W.game.day)
                        return scroll:remove() and hero:teach(id)
                    end)
                end
            end
        end
        return list
    end

    local function choose(list: {Course}, human: boolean): Course?
        if human then
            local rows: {string} = {}
            for _, one in ipairs(list) do table.insert(rows, one.text) end
            local row = W.ui:pick(words.chooseLesson(), rows)
            return if row then list[row] else nil
        end
        local best: Course? = nil
        for _, one in ipairs(list) do
            if one.score > (if best then best.score else 0) then best = one end
        end
        return best
    end

    -- The book and copied scrolls leave the choice of further lessons.
    local function visit(hero: W.Hero, place: W.Object, owner: W.Player): boolean
        local human = owner.human
        local again = false
        while true do
            local list = courses(hero, place, owner)
            if #list == 0 then
                if again then return true end
                if studied:get(hero) == W.game.day then return Site.refuse(words.dailyLimit()) end
                if magic and copied:get(hero) == W.game.day then return Site.refuse(wizardry.noScrolls()) end
                return Site.refuse(words.noLessons())
            end
            local course = choose(list, human)
            if not course then return human end
            if owner:resource(gold) < course.price then return Site.refuse(words.cannotAfford()) end
            if not course.buy() then return false end
            owner:take(gold, course.price)
            W.ui:refresh()
            if course.last then
                studied:set(hero, W.game.day)
                W.ui:message(course.text)
                return true
            end
            again = true
        end
    end

    local site = Site.define(feature, {{
        subtype = subtype, name = words.name, hint = words.hint, spent = spent, worth = worth, visit = visit,
    }})
    return table.freeze({look = site.look, weigh = site.weigh, visit = site.visit, restock = restock})
end

return table.freeze({school = school})
