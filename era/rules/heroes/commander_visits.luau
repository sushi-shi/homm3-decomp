--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local Roster = require("./companion_roster")
local Traits = require("./commander_traits")

local stat = Traits.stat
local talent = Traits.talent
local sanctuarySite, chest, witchHut = 80, 101, 113
local monsterPicture = 21

local function sanctuary(e: E.AdventureUse, r: E.AdventureUseResult)
    local visit = e.offer.visit
    if visit.object ~= sanctuarySite or e.companion.status ~= "dead" then return end
    local yes = r.options[0]
    r.mode = if visit.human then "confirm" else "give"
    r.pick = 1
    yes.id = 1
    yes.change.training = "revive"
    if not visit.human then return end

    -- The site always prefers the same offering, including after a refusal.
    local text = T.commander_sanctuary
    local cost = G.measure("cost", 0)
    local gems, crystal = C.resource.gems, C.resource.crystal
    local material = if (visit.x + visit.y + visit.z) % 2 == 1 then gems else crystal
    if visit.wallet.resources[material] < cost then
        material = if material == gems then crystal else gems
    end
    local portrait = C.creature.paladinA + e.companion.faction
    r.pictures[0].kind = monsterPicture
    r.pictures[0].id = 65536 + portrait
    if cost == 0 or visit.wallet.resources[material] < cost then
        r.text = text.freeRevival()
    else
        if material == gems then
            r.text = if cost == 1 then text.offerGem() else text.offerGems({ cost = cost })
        else
            r.text = if cost == 1 then text.offerCrystal() else text.offerCrystals({ cost = cost })
        end
        r.pictures[1].kind = material
        r.pictures[1].id = cost
        yes.change.payment.change[material] = -cost
    end
    yes.after = text.revived()
    yes.receipt.kind = monsterPicture
    yes.receipt.id = portrait
end

type Lesson = { kind: "rank" | "ability", trait: number }
local function rank(id: number): Lesson
    return { kind = "rank", trait = id }
end
local function ability(id: number): Lesson
    return { kind = "ability", trait = id }
end

local function canStudy(c: E.CompanionLesson, id: number): boolean
    return c.skills[id] < c.maxRank and (c.skills[id] > 0 or Traits.trained(c.skills, 1) < c.limit)
end

local function name(c: E.CompanionLesson, lesson: Lesson): string
    if lesson.kind == "ability" then return Traits.talentName(lesson.trait, c.enhanced) end
    local limit = if c.status == "disabled" then Traits.maxRank else c.maxRank
    return Traits.stats[lesson.trait + 1] .. " " .. tostring(math.min(limit, c.skills[lesson.trait] + 1))
end

local function available(c: E.CompanionLesson, lesson: Lesson, topic: number): boolean
    if c.status ~= "alive" then return false end
    if lesson.kind == "ability" then return not Traits.has(c.abilities, lesson.trait) end
    return not Traits.has(c.lessons, topic) and canStudy(c, lesson.trait)
end

local function apply(change: E.AdventureChange, lesson: Lesson)
    change.training = lesson.kind
    change.trait = lesson.trait
end

-- Witch Huts use the hero's secondary skill ID to choose a second lesson.
-- Both the map preview and the actual visit consult this table.
local lessons = {
    rank(stat.attack), ability(talent.shooting), ability(talent.charge), rank(stat.speed),
    rank(stat.damage), rank(stat.defense), ability(talent.twice), rank(stat.magic),
    rank(stat.health), ability(talent.block), rank(stat.attack), rank(stat.damage),
    ability(talent.stare), rank(stat.speed), ability(talent.shield), ability(talent.flight),
    rank(stat.speed), ability(talent.paralyze), rank(stat.magic), ability(talent.adjacent),
    ability(talent.freeAttack), rank(stat.defense), ability(talent.maximum), ability(talent.unlimited),
    rank(stat.health), ability(talent.fear), ability(talent.pierce), ability(talent.regenerate),
}

local function lessonAt(offer: E.AdventureOffer): Lesson?
    if offer.visit.object ~= witchHut or offer.lesson.kind ~= "secondary" then return nil end
    return lessons[offer.lesson.topic + 1]
end

local function hint(e: E.AdventureQuery, r: E.AdventureQueryResult)
    if not e.offer.used or (e.purpose ~= "popup" and e.purpose ~= "hint") then return end
    local lesson = lessonAt(e.offer)
    if not lesson or not Roster.commanders() then return end
    local c = e.companion
    local words = T.commander_witch_huts
    local subject = name(c, lesson)
    if c.status ~= "disabled" and not available(c, lesson, e.offer.lesson.topic) then
        subject = words.unavailable({ lesson = subject })
    end
    local text = e.hint
    if e.purpose == "popup" then
        text ..= "\n" .. words.popup({ commanderLesson = subject, heroLesson = e.offer.lesson.name })
    else
        text ..= " / " .. words.hint({ lesson = subject })
        if #text >= 248 then return end
    end
    r.hint = text
    r.handled = true
end

local function teach(e: E.AdventureUse, r: E.AdventureUseResult)
    local lesson = lessonAt(e.offer)
    if not lesson or not available(e.companion, lesson, e.offer.lesson.topic) then return end
    r.mode = if e.offer.visit.human then "confirm" else "give"
    r.pick = 1
    r.options[0].id = 1
    apply(r.options[0].change, lesson)
    if e.offer.visit.human then
        r.text = T.commander_witch_huts.learn({ lesson = name(e.companion, lesson) })
    end
end

local gains = {1, 2, 2, 1}
local boosts = {stat.magic, stat.attack, stat.defense, stat.speed}
local skillPairs = {
    {stat.attack, stat.damage}, {stat.defense, stat.health}, {stat.magic, stat.speed},
}

local function stoneLesson(c: E.CompanionLesson, kind: number): Lesson?
    local pool: {number} = {}
    if kind == 0 then
        for id = 0, 14 do
            if not Traits.has(c.abilities, id) then table.insert(pool, id) end
        end
    else
        -- Prefer the weaker eligible skill. A full roster may still improve
        -- the known member of a pair when the weaker skill is unknown.
        local lowest = c.maxRank
        for _, id in ipairs(skillPairs[kind]) do
            if not canStudy(c, id) or c.skills[id] > lowest then continue end
            if c.skills[id] < lowest then
                table.clear(pool)
                lowest = c.skills[id]
            end
            table.insert(pool, id)
        end
    end
    if #pool == 0 then return nil end
    local selected = pool[G.roll(0, #pool - 1) + 1]
    return if kind == 0 then ability(selected) else rank(selected)
end

local function stone(e: E.AdventureUse, r: E.AdventureUseResult)
    local site = e.offer.visit
    local c = e.companion
    local kind = site.subtype - 7
    if site.object ~= chest or kind < 0 or kind > 3 or c.status == "disabled" then return end
    if Roster.commanders() ~= G.feature() then return end
    r.mode = "refuse"
    if c.status ~= "alive" then
        r.text = T.commanders.stoneNeedsCommander()
        return
    end

    local change = r.options[0].change
    if not c.enhanced then
        if c.stones[kind] >= 100000 then
            r.text = T.commanders.stoneExhausted()
            return
        end
        change.training = "boost"
        change.trait = kind
        change.points = math.min(gains[kind + 1], 100000 - c.stones[kind])
        change.mark = "stone"
        r.text = T.commanders.stoneGain({ points = change.points, stat = Traits.stats[boosts[kind + 1] + 1] })
    else
        local text = T.enhanced_commanders
        local lesson = stoneLesson(c, kind)
        if not lesson then
            r.text = text.stoneMastered()
            return
        end
        apply(change, lesson)
        change.mark = "spentStone"
        local subject = name(c, lesson)
        r.text = if c.name ~= "" then text.stoneLesson({ commander = c.name, lesson = subject })
            else text.stoneLessonUnnamed({ lesson = subject })
    end
    r.mode = "give"
    r.pick = 1
    r.options[0].id = 1
end

return table.freeze({ sanctuary = sanctuary, hint = hint, teach = teach, stone = stone })
