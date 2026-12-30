--!strict
-- What the achievements of a hero have in common: how far each has come, the
-- rank that it gives and the windows that tell of it.
local C = require("../api/catalog")
local G = require("../api/game")
local State = require("../api/state")
local W = require("../api/world")
local words = require("../api/text").achievements

export type Kind = "treasure" | "collector" | "dragonbane" | "raider" | "wisdom" | "inspector" | "punisher"
    | "inquisitor" | "ruffian" | "courier" | "witcher" | "defender" | "invader" | "slayer" | "scholar"
-- In the order of their pictures, opt7600.def to opt76014.def.
local kinds: {Kind} = {
    "treasure", "collector", "dragonbane", "raider", "wisdom", "inspector", "punisher",
    "inquisitor", "ruffian", "courier", "witcher", "defender", "invader", "slayer", "scholar",
}
local scores: {[string]: State.Saved<W.Hero>} = {}
for _, kind in ipairs(kinds) do scores[kind] = State.hero("achievements." .. kind) end

local highest = 9

-- The four camps of Emissaries among the creature banks: Martial Spirit,
-- Pacification, Magicians and Legends.
local function emissaryCamp(bank: C.Bank): boolean
    return bank >= C.bank.martialSpirit and bank <= C.bank.legends
end
local haste = C.fate.hastened

type Track = {
    interval: number,
    bonus: number,
    title: () -> string,
    goal: () -> string,
    benefit: ({amount: number}) -> string,
    notice: (() -> string)?,
}

local tracks: {[string]: Track} = {
    treasure = {
        interval = 3, bonus = 500, title = words.treasureHunter,
        goal = words.treasureHunterGoal, benefit = words.treasureHunterBenefit,
    },
    collector = {
        interval = 5, bonus = 25, title = words.collector,
        goal = words.collectorGoal, benefit = words.collectorBenefit,
    },
    dragonbane = {
        interval = 1, bonus = 1, title = words.dragonbane, notice = words.dragonbaneNotice,
        goal = words.dragonbaneGoal, benefit = words.dragonbaneBenefit,
    },
    raider = {
        interval = 3, bonus = 1, title = words.raider,
        goal = words.raiderGoal, benefit = words.raiderBenefit,
    },
    wisdom = {
        interval = 3, bonus = 1, title = words.wisdomSeeker,
        goal = words.wisdomSeekerGoal, benefit = words.wisdomSeekerBenefit,
    },
    inspector = {
        interval = 2, bonus = 1, title = words.inspector,
        goal = words.inspectorGoal, benefit = words.inspectorBenefit,
    },
    punisher = {
        interval = 20000, bonus = 2, title = words.punisher, notice = words.punisherNotice,
        goal = words.punisherGoal, benefit = words.punisherBenefit,
    },
    inquisitor = {
        interval = 20000, bonus = 2, title = words.inquisitor, notice = words.inquisitorNotice,
        goal = words.inquisitorGoal, benefit = words.inquisitorBenefit,
    },
    ruffian = {
        interval = 20000, bonus = 2, title = words.ruffian, notice = words.ruffianNotice,
        goal = words.ruffianGoal, benefit = words.ruffianBenefit,
    },
    courier = {
        interval = 1, bonus = 200, title = words.courier,
        goal = words.courierGoal, benefit = words.courierBenefit,
    },
    witcher = {
        interval = 1, bonus = 10, title = words.witcher, notice = words.witcherNotice,
        goal = words.witcherGoal, benefit = words.witcherBenefit,
    },
    defender = {
        interval = 1, bonus = 5, title = words.defender, notice = words.defenderNotice,
        goal = words.defenderGoal, benefit = words.defenderBenefit,
    },
    invader = {
        interval = 2, bonus = 10, title = words.invader, notice = words.invaderNotice,
        goal = words.invaderGoal, benefit = words.invaderBenefit,
    },
    slayer = {
        interval = 2, bonus = 1, title = words.slayer, notice = words.slayerNotice,
        goal = words.slayerGoal, benefit = words.slayerBenefit,
    },
    scholar = {
        interval = 3, bonus = 10, title = words.scholar,
        goal = words.scholarGoal, benefit = words.scholarBenefit,
    },
}

local function target(kind: Kind, rank: number): number
    local interval = tracks[kind].interval
    if kind == "punisher" or kind == "inquisitor" or kind == "ruffian" then
        return G.measure("limit", interval, {rank = rank, low = 1})
    end
    return interval * rank
end

local function earned(kind: Kind, score: number): number
    local rank = 0
    while rank < highest and score >= target(kind, rank + 1) do rank += 1 end
    return rank
end

-- The rank that counts now. Heroes of the computer gain some with the difficulty.
local function rankOf(hero: W.Hero, kind: Kind): number
    local rank = earned(kind, scores[kind]:get(hero))
    local owner = hero.owner
    if rank > 0 and owner and not owner.human then rank += math.max(0, W.game.difficulty) end
    return if kind == "inspector" then rank else math.min(rank, highest)
end

local function byChance(kind: Kind): boolean
    return kind == "witcher" or kind == "defender" or kind == "invader" or kind == "slayer" or kind == "scholar"
end

local function benefit(kind: Kind, rank: number): number
    if rank == 0 then return 0 end
    local unit = tracks[kind].bonus
    if kind == "treasure" then return G.measure("reward", unit, {rank = rank}) end
    if byChance(kind) then return G.measure("chance", unit * 100, {rank = rank}) // 100 end
    return rank * unit
end

-- What an achievement does for this hero now, 0 for nothing.
local function effect(hero: W.Hero?, kind: Kind): number
    return if hero and hero.owner then benefit(kind, rankOf(hero, kind)) else 0
end

local function notice(kind: Kind): string
    local text = tracks[kind].notice
    return if text then text() else ""
end

-- One roll in a hundred against the chance that an achievement gives.
local function strikes(hero: W.Hero?, kind: Kind): boolean
    local chance = effect(hero, kind)
    return chance > 0 and G.roll(0, 99) < chance
end

type Card = {picture: string, rank: number, text: string, goal: string}

local function card(hero: W.Hero, index: number): Card
    local kind = kinds[index]
    local track, score = tracks[kind], scores[kind]:get(hero)
    local rank = earned(kind, score)
    local state = if rank == highest then words.maximum()
        else words.progress({current = score, target = target(kind, rank + 1)})
    return {
        picture = "opt760" .. tostring(index - 1) .. ".def", rank = rank,
        text = words.entry({achievement = track.title(), rank = rank, progress = state,
            detail = track.benefit({amount = benefit(kind, rank)})}),
        goal = words.entry({achievement = track.title(), rank = rank, progress = state, detail = track.goal()}),
    }
end

local function write(window: W.Window, number: C.Control, text: string)
    local item = window:part(number)
    if item then item.text = text end
end

local function frame(window: W.Window, number: C.Control, index: C.Frame)
    local item = window:part(number)
    if item then item.frame = index end
end

-- The windows, by their numbers in the files opt760_1.txt and opt760_2.txt.
export type Dialog = number
local dialog = table.freeze({board = 79, award = 79})
-- The items of the board. The pictures and their ranks go on from the first.
export type BoardPart = number
local boardPart = table.freeze({okay = 1, line = 2, heading = 4, advice = 5, pictures = 10, ranks = 30})
-- The items of the window for a new rank.
export type AwardPart = number
local awardPart = table.freeze({heading = 4, portrait = 5, story = 7, sign = 8, grade = 9})

-- +--------------------------------------+
-- |        Achievements of hero          |
-- |  [1]   [2]   [3]   [4]   [5]         |   the pictures, highest rank first,
-- |  [6]   [7]   [8]   [9]   [10]        |   each with its rank below
-- |  [11]  [12]  [13]  [14]  [15]        |
-- |  text of the picture under     [ OK ]|
-- |  the mouse                           |
-- +--------------------------------------+
-- A click on a picture changes between what an achievement gives and what it
-- takes to earn it.
local function board(hero: W.Hero)
    local window = W.ui:layout("opt760_1.txt", dialog.board, false)
    if not window then return end
    local cards: {Card} = {}
    for rank = highest, 0, -1 do
        for index = 1, #kinds do
            local one = card(hero, index)
            if one.rank == rank then table.insert(cards, one) end
        end
    end
    write(window, boardPart.heading, words.panel({hero = hero.name}))
    write(window, boardPart.advice, words.hint())
    local goals = false
    local function label()
        for place, one in ipairs(cards) do
            local item = window:part(boardPart.pictures + place - 1)
            if item then item.hint = if goals then one.goal else one.text end
        end
    end
    for place, one in ipairs(cards) do
        local item = window:part(boardPart.pictures + place - 1)
        if not item then continue end
        item.clickable = true
        if one.rank > 0 then
            item.picture = one.picture
            frame(window, boardPart.ranks + place - 1, one.rank)
        end
    end
    label()
    while true do
        local item = window:wait()
        if not item or item == window:part(boardPart.okay) then break end
        for place, one in ipairs(cards) do
            if item == window:part(boardPart.pictures + place - 1) then
                goals = not goals
                label()
                write(window, boardPart.line, if goals then one.goal else one.text)
                break
            end
        end
    end
    window:close()
end

local function award(hero: W.Hero, one: Card)
    local heading, portrait, text, picture, rank =
        awardPart.heading, awardPart.portrait, awardPart.story, awardPart.sign, awardPart.grade
    local title = words.promotion({hero = hero.name})
    local window = W.ui:layout("opt760_2.txt", dialog.award, false)
    if not window then
        W.ui:message("{" .. title .. "}\n\n" .. one.text)
        return
    end
    write(window, heading, title)
    write(window, text, one.text)
    local face, sign = window:part(portrait), window:part(picture)
    if face then face.picture = hero.portrait end
    if sign then sign.picture = one.picture end
    frame(window, rank, one.rank)
    window:wait()
    window:close()
end

-- A find on the map, which does not stop the player.
export type Find = {read resource: C.Resource, read amount: number}

-- A deed counts after it has had its effect, so the one that earns a rank
-- still resolves at the old one.
local function credit(hero: W.Hero, kind: Kind, gain: number, human: boolean, find: Find?)
    local field = scores[kind]
    local before = earned(kind, field:get(hero))
    field:set(hero, math.clamp(field:get(hero) + gain, 0, target(kind, highest)))
    if earned(kind, field:get(hero)) <= before then return end
    if kind == "wisdom" then hero:improve(C.primary.knowledge, 1)
    elseif kind == "courier" then hero:afflict(haste, tracks.courier.bonus, 999, true) end
    if not human then return end
    local one = card(hero, table.find(kinds, kind) or 1)
    if find then W.ui:found(one.text, find.resource, find.amount) else award(hero, one) end
end

return table.freeze({
    credit = credit, effect = effect, rankOf = rankOf, strikes = strikes, notice = notice, board = board,
    emissaryCamp = emissaryCamp,
})
