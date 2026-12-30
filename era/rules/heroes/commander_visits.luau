--!strict
-- What Commanders find on the map: Power Stones, the second lesson of a Witch
-- Hut and a sanctuary that brings a fallen one back.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local W = require("../api/world")
local Commanders = require("./commanders")
local ui = W.ui

local stat, talent = Commanders.stat, Commanders.talent
type Commander = Commanders.Commander
type Lesson = { kind: "rank" | "ability", trait: number }
local function rank(trait: number): Lesson return { kind = "rank", trait = trait } end
local function ability(trait: number): Lesson return { kind = "ability", trait = trait } end

local function sanctuary(e: E.Visited, _: E.VisitedResult)
    local hero, site = assert(e.hero), assert(e.object)
    if site.site ~= C.object.sanctuary then return end
    local c, owner = Commanders.of(hero), hero.owner
    if not c or c.status ~= "dead" or not owner then return end
    if not e.human then
        c.status = "alive"
        Commanders.save(hero, c)
        return
    end

    -- The site always prefers the same offering, including after a refusal.
    local text = T.commander_sanctuary
    local cost = G.measure("cost", 0)
    local gems, crystal = C.resource.gems, C.resource.crystal
    local material = if (site.x + site.y + site.z) % 2 == 1 then gems else crystal
    if owner:resource(material) < cost then material = if material == gems then crystal else gems end
    local portrait = C.creature.paladinA + c.faction
    local free = cost == 0 or owner:resource(material) < cost
    local pictures = {C.picture.creature, 65536 + portrait}
    local question = text.freeRevival()
    if not free then
        if material == gems then
            question = if cost == 1 then text.offerGem() else text.offerGems({ cost = cost })
        else
            question = if cost == 1 then text.offerCrystal() else text.offerCrystals({ cost = cost })
        end
        table.insert(pictures, material)
        table.insert(pictures, cost)
    end
    if not ui:ask(question, pictures) or (not free and not owner:take(material, cost)) then return end
    c.status = "alive"
    Commanders.save(hero, c)
    ui:message(text.revived(), {C.picture.creature, portrait})
end

local function name(c: Commander?, lesson: Lesson): string
    if lesson.kind == "ability" then return Commanders.talentName(lesson.trait, Commanders.enhanced()) end
    local known = if c then c.skills[lesson.trait] else 0
    return Commanders.stats[lesson.trait + 1] .. " " .. tostring(math.min(Commanders.maxRank, known + 1))
end

local function study(c: Commander, lesson: Lesson)
    if lesson.kind == "ability" then
        c.abilities = bit32.bor(c.abilities, bit32.lshift(1, lesson.trait))
        return
    end
    c.skills[lesson.trait] += 1
    if lesson.trait == stat.magic then c.resistanceRank = c.skills[lesson.trait] end
end

-- Witch Huts use the hero's secondary skill to choose a second lesson. Both
-- the preview on the map and the actual visit consult this table.
local lessons = {
    rank(stat.attack), ability(talent.shooting), ability(talent.charge), rank(stat.speed),
    rank(stat.damage), rank(stat.defense), ability(talent.twice), rank(stat.magic),
    rank(stat.health), ability(talent.block), rank(stat.attack), rank(stat.damage),
    ability(talent.stare), rank(stat.speed), ability(talent.shield), ability(talent.flight),
    rank(stat.speed), ability(talent.paralyze), rank(stat.magic), ability(talent.adjacent),
    ability(talent.freeAttack), rank(stat.defense), ability(talent.maximum), ability(talent.unlimited),
    rank(stat.health), ability(talent.fear), ability(talent.pierce), ability(talent.regenerate),
}

-- A hut teaches a rank once. A talent can be learned until it is known.
local function available(c: Commander?, lesson: Lesson, topic: number): boolean
    if not c or c.status ~= "alive" then return false end
    if lesson.kind == "ability" then return not Commanders.has(c.abilities, lesson.trait) end
    return not Commanders.has(c.lessons, topic) and Commanders.canStudy(c, lesson.trait)
end

local function hint(e: E.Looking, r: E.LookingResult)
    local hut, player = assert(e.object), e.player
    if hut.kind ~= C.object.witchHut or not player or not hut:known(player) or not Commanders.enabled() then return end
    local topic = hut.lesson
    local lesson = lessons[topic + 1]
    if not lesson then return end
    local c = Commanders.of(e.hero)
    local words = T.commander_witch_huts
    local subject = name(c, lesson)
    if not available(c, lesson, topic) then subject = words.unavailable({ lesson = subject }) end
    if e.popup then
        r.text ..= "\n" .. words.popup({ commanderLesson = subject, heroLesson = G.name("skill", topic) })
    elseif #r.text + #subject < 240 then
        r.text ..= " / " .. words.hint({ lesson = subject })
    end
end

local function teach(e: E.Visited, _: E.VisitedResult)
    local hero, hut = assert(e.hero), assert(e.object)
    if hut.site ~= C.object.witchHut then return end
    local topic = hut.lesson
    local lesson = lessons[topic + 1]
    local c = Commanders.alive(hero)
    if not lesson or not c or not available(c, lesson, topic) then return end
    if e.human and not ui:ask(T.commander_witch_huts.learn({ lesson = name(c, lesson) })) then return end
    study(c, lesson)
    if lesson.kind == "rank" then c.lessons = bit32.bor(c.lessons, bit32.lshift(1, topic)) end
    Commanders.save(hero, c)
end

local gains = {1, 2, 2, 1}
local boosts = {stat.magic, stat.attack, stat.defense, stat.speed}
local skillPairs = {
    {stat.attack, stat.damage}, {stat.defense, stat.health}, {stat.magic, stat.speed},
}

local function stoneLesson(c: Commander, kind: number): Lesson?
    local pool: {number} = {}
    if kind == 0 then
        for id = 0, 14 do
            if not Commanders.has(c.abilities, id) then table.insert(pool, id) end
        end
    else
        -- Prefer the weaker eligible skill. A full roster may still improve
        -- the known member of a pair when the weaker skill is unknown.
        local lowest = Commanders.maxRank
        for _, id in ipairs(skillPairs[kind]) do
            if not Commanders.canStudy(c, id) or c.skills[id] > lowest then continue end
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

local firstStone, lastStone = 7, 10
local function stone(e: E.Visiting, r: E.VisitingResult)
    local hero, site = assert(e.hero), assert(e.object)
    local kind = site.subtype - firstStone
    if site.kind ~= C.object.treasureChest or site.subtype < firstStone or site.subtype > lastStone or not Commanders.enabled() then return end
    r.handled = true
    local function tell(text: string)
        if e.human then ui:message(text) end
    end
    local c = Commanders.alive(hero)
    if not c then
        tell(T.commanders.stoneNeedsCommander())
        return
    end
    local result: string
    if not Commanders.enhanced() then
        if c.stones[kind] >= 100000 then
            tell(T.commanders.stoneExhausted())
            return
        end
        local points = math.min(gains[kind + 1], 100000 - c.stones[kind])
        c.stones[kind] += points
        result = T.commanders.stoneGain({ points = points, stat = Commanders.stats[boosts[kind + 1] + 1] })
    else
        local text = T.enhanced_commanders
        local lesson = stoneLesson(c, kind)
        if not lesson then
            tell(text.stoneMastered())
            return
        end
        local subject, personal = name(c, lesson), Commanders.name(hero)
        study(c, lesson)
        result = if personal ~= "" then text.stoneLesson({ commander = personal, lesson = subject })
            else text.stoneLessonUnnamed({ lesson = subject })
    end
    Commanders.save(hero, c)
    -- The stone lies there until the player has read what it did.
    tell(result)
    site:remove()
end

return table.freeze({ sanctuary = sanctuary, hint = hint, teach = teach, stone = stone })
