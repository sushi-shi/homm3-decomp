--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Site = require("./site_codes")
local A = require("./site_offers")
local W = require("../api/world")
local journal = require("./cave_journal")

local deed, tomes, scroll = 1, 2, 3

local function enable(_e: E.Coffers, r: E.CoffersResult)
    r.scrolls = true
end

local function fill(e: E.ChestFill, r: E.ChestFillResult)
    if e.subtype ~= 5 then return end
    local seed = r.rolls
    local claim = G.measure("chance", 0)
    local books = claim + (10000 - claim) // 2
    local roll = A.percentile(claim, books)
    seed[0] = if roll <= claim and e.mines > 0 then deed elseif roll <= books then tomes else scroll
    if seed[0] == deed then seed[7] = G.roll(1, e.mines) end

    -- The same seed determines the pair of books and any scroll tier bonus.
    seed[1] = G.roll(1, 65535)
    for tier = 1, 5 do
        local spells: {number} = {}
        for id = 0, #e.level - 1 do
            if id ~= 57 and e.level[id] == tier then table.insert(spells, id) end
        end
        seed[1 + tier] = if #spells > 0 then spells[1 + G.roll(0, #spells - 1)] else -1
    end
    -- A wealthy visitor can double the stored reward.
    seed[8] = G.measure("reward", 100 * G.roll(0, 6), {high = 2147483647 // 2})
end

local function study(cache: E.AdventureCache, r: E.AdventureUseResult, index: number, skill: number): string
    local option = r.options[index]
    local rank, name = cache.mastery[skill], cache.skillNames[skill]
    local text = T.deed_chests
    option.change.prize = "skill"
    option.change.prizeId = skill
    option.after = text.studied({skill = name})
    A.picture(r.pictures[index], A.skill, 3 * skill + 3 + rank)
    return if rank == 1 then text.advanced({skill = name}) else text.expert({skill = name})
end

local function offerTomes(cache: E.AdventureCache, r: E.AdventureUseResult): boolean
    local skills: {number} = {}
    for id = 0, #cache.mastery - 1 do
        local rank = cache.mastery[id]
        if rank < 1 or rank >= 3 then continue end
        local machine = id == C.skill.artillery or id == C.skill.firstAid or id == C.skill.ballistics
        if machine and cache.warfare ~= 0 and id ~= cache.warfare then continue end
        table.insert(skills, id)
    end
    local count = #skills
    if count < 2 then return false end
    -- Select distinct skills without consuming another map draw.
    local seed = cache.rolls[1]
    local first = seed % count
    local second = (first + 1 + (seed // count) % (count - 1)) % count
    local a, b = skills[1 + first], skills[1 + second]
    A.prizes(r, if cache.mastery[b] > cache.mastery[a] then 2 else 1)
    local left = study(cache, r, 0, a)
    local right = study(cache, r, 1, b)
    r.text = T.deed_chests.chooseTome({first = left, second = right})
    return true
end

local function documents(e: E.AdventureUse, r: E.AdventureUseResult)
    local visit, cache = e.offer.visit, e.cache
    if visit.object ~= Site.chest or visit.subtype ~= 5 then return end
    local seed = cache.rolls
    if seed[0] == 0 then
        r.mode = "refuse"
        return
    end
    if seed[0] == deed and cache.mine >= 0 then
        local change = A.offer(r, "give")
        change.mark = "cache"
        change.prize = "mine"
        change.prizeId = cache.mine
        A.picture(r.pictures[0], cache.mineKind, cache.mineIncome)
        r.text = T.deed_chests.claim({mine = cache.mineName})
        return
    end
    if seed[0] ~= scroll and offerTomes(cache, r) then return end

    local chance = 1 + seed[1] % 10 + visit.level % 5
    local bonus = if chance >= 14 then 2 elseif chance >= 10 then 1 else 0
    local tier = math.clamp(visit.level // 10 + 1 + bonus, 1, 5)
    local gold = seed[8] * (if journal.mastered(W.game:hero(visit.hero), journal.wealth) then 2 else 1)
    local mana = G.measure("power", 0, {level = tier, high = 32767})
    -- The mana alternative keeps the full tier even if no scroll qualifies.
    local rank = tier
    while rank > 0 and (seed[1 + rank] < 0 or cache.spellNames[rank - 1] == "") do rank -= 1 end
    local first = A.offer(r, "give")
    first.mark = "cache"
    first.payment.change[C.resource.gold] = gold
    A.picture(r.pictures[1], A.mana, mana)
    if rank == 0 or cache.available < 1 then
        first.mana = mana
        A.picture(r.pictures[0], C.resource.gold, gold)
        r.text = T.deed_chests.gainMana({gold = gold, mana = mana})
        return
    end

    A.prizes(r, 1)
    first.prize = "scroll"
    first.prizeId = seed[1 + rank]
    local second = r.options[1].change
    second.payment.change[C.resource.gold] = gold
    second.mana = mana
    A.picture(r.pictures[0], A.spell, first.prizeId)
    r.text = T.deed_chests.chooseScroll({gold = gold, spell = cache.spellNames[rank - 1], mana = mana})
end

return table.freeze({ enable = enable, fill = fill, documents = documents })
