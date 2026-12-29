--!strict
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local Goods = require("./mission_goods")
local words = T.achievements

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

local function target(kind: string, rank: number): number
    local interval = tracks[kind].interval
    if kind == "punisher" or kind == "inquisitor" or kind == "ruffian" then
        return G.measure("limit", interval, {rank = rank, low = 1})
    end
    return interval * rank
end

local function earned(kind: string, progress: number): number
    local rank = 0
    while rank < 9 and progress >= target(kind, rank + 1) do
        rank += 1
    end
    return rank
end

local function active(kind: string, progress: number, computer: boolean, difficulty: number): number
    local rank = earned(kind, progress)
    if rank > 0 and computer then rank += math.max(0, difficulty) end
    return if kind == "inspector" then rank else math.min(rank, 9)
end

local function combatChance(kind: string): boolean
    return kind == "witcher" or kind == "defender" or kind == "invader" or kind == "slayer"
end

local function benefit(kind: string, rank: number): number
    if rank == 0 then return 0 end
    local unit = tracks[kind].bonus
    if kind == "treasure" then return G.measure("reward", unit, {rank = rank}) end
    if combatChance(kind) or kind == "scholar" then
        return G.measure("chance", unit * 100, {rank = rank}) // 100
    end
    return rank * unit
end

local function evaluate(e: E.Achievement, r: E.AchievementResult)
    local kind = e.kind
    local track = tracks[kind]
    local before = earned(kind, e.progress)
    r.progress = math.clamp(e.progress + e.gain, 0, target(kind, 9))
    r.rank = earned(kind, r.progress)
    r.increase = r.rank > before

    -- The action that crosses a threshold resolves at the old rank.
    local previous = active(kind, e.progress, not e.human, e.difficulty)
    r.effect = if kind == "courier" then track.bonus else math.min(4500, benefit(kind, previous))
    r.trigger = combatChance(kind) and e.roll < r.effect
    local notice = track.notice
    r.note = if notice then notice() else ""
    if r.rank == before and not e.detail then return end

    local title = track.title()
    if r.rank < before then
        r.message = words.demotion({achievement = title, hero = e.hero, rank = r.rank})
        return
    end

    r.close = words.close()
    local progress = if r.rank == 9 then words.maximum()
        else words.progress({current = r.progress, target = target(kind, r.rank + 1)})
    local effect = track.benefit({amount = benefit(kind, r.rank)})
    r.goal = words.entry({achievement = title, rank = r.rank, detail = track.goal(), progress = progress})
    r.message = words.entry({achievement = title, rank = r.rank, detail = effect, progress = progress})
    if e.detail then
        r.title = words.panel({hero = e.hero})
        r.hint = words.hint()
    else
        r.title = words.promotion({hero = e.hero})
        r.panel = kind == "treasure" or kind == "collector"
        if r.panel then
            r.captions[0] = if kind == "treasure" then e.hero else "+" .. tostring(track.bonus) .. "%"
            r.captions[1] = if kind == "treasure" then words.rank({rank = r.rank}) else tostring(e.amount)
        end
    end
end

local function open(e: E.ScreenCommand, r: E.ScreenCommandResult)
    if e.screen == "hero" and e.device == "left" and e.role == "questLog"
        and not e.down and e.shift and not e.alt and not e.ctrl then
        r.action = "panel"
        r.panel = "achievements"
    end
end

local function victory(e: E.BattleReward, r: E.BattleRewardResult)
    if e.stage ~= "final" or not e.finishHeroes or e.winner < 0 then return end
    -- Conquest is credited when the town changes hands after the battle.
    if e.fortified and e.side == 1 then
        r.merits[0].kind = "defender"
        r.merits[0].gain = 1
    end
    if e.defeated and e.loser >= 0 and not e.retreated and not e.surrendered then
        r.merits[1].kind = "slayer"
        r.merits[1].gain = 1
    end
end

local function quote(e: E.AdventureQuote, r: E.AdventureQuoteResult)
    if e.goods.kind == "chest" and e.goods.unit > 0 then
        local rank = active("treasure", e.progress, e.computer, e.difficulty)
        r.increase = benefit("treasure", rank) // e.goods.unit
    elseif e.goods.kind == "pile" then
        local rank = active("collector", e.progress, e.computer, e.difficulty)
        local extra = rank % 4
        r.atPickup = rank // 4 + (if extra > 0 and G.roll(0, 3) < extra then 1 else 0)
    end
end

local function mine(e: E.AdventureEnd, r: E.AdventureEndResult)
    local p = e.progress
    local wallet = e.visit.wallet
    if p.previousOwner >= 0 or p.owner ~= wallet.player then return end
    r.merit = "inspector"
    r.gain = 1
    local rank = active("inspector", p.inspector, p.computer, p.difficulty)
    local id = p.resource
    if rank == 0 or id < 0 or id >= 7 then return end
    local amount = math.min(rank * Goods.dailyProduction(id), Goods.room(wallet, id))
    r.change.payment.change[id] = amount
    if amount > 0 and not p.computer then
        r.picture.kind = id
        r.picture.id = amount
        r.text = words.mineSupplies({hero = e.name})
    end
end

local function lesson(e: E.AdventureEnd, r: E.AdventureEndResult)
    local p = e.progress
    if bit32.band(p.flags, bit32.bnot(p.previousFlags)) == 0 then return end
    r.merit = "scholar"
    r.gain = 1
    local rank = active("scholar", p.scholar, p.computer, p.difficulty)
    if rank == 0 or G.roll(0, 9) * 10 >= benefit("scholar", rank) then return end
    local stat = G.roll(0, 3)
    if e.room[stat] < 1 then return end
    r.change.primary[stat] = 1
    r.picture.kind = 31 + stat
    r.picture.id = 1
    if not p.computer then r.text = words.extraLesson({hero = e.name}) end
end

local function visit(e: E.AdventureEnd, r: E.AdventureEndResult)
    if not e.arrived or e.outcome == "cancelled" or e.outcome == "refused" then return end
    local p = e.progress
    local site = e.visit
    local object = site.object
    if object == 101 then
        if site.subtype ~= 0 or not e.collected then return end
        r.merit = "treasure"
    elseif object == 79 then
        if not e.collected then return end
        r.merit = "collector"
    elseif object == 25 then
        if not p.stocked or (not p.empty and e.remaining == object) then return end
        r.merit = "dragonbane"
    elseif object == 16 then
        if site.subtype >= 13 and site.subtype <= 16 then return end
        if not p.stocked or not p.empty or not e.sameObject then return end
        r.merit = "raider"
    elseif object == 88 or object == 89 or object == 90 then
        if not p.book or p.known or not p.learned then return end
        r.merit = "wisdom"
    elseif object == 113 then
        if p.skill < 0 or p.previousSkill ~= 0 or p.mastery == 0 then return end
        r.merit = "witcher"
    elseif object == 53 then
        mine(e, r)
        return
    else
        lesson(e, r)
        return
    end
    r.gain = 1
end

return table.freeze({evaluate = evaluate, open = open, victory = victory, quote = quote, visit = visit})
