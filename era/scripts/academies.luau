--!strict
--@library
-- What the Battle Academy (62) and the School of Wizardry (50) have in common:
-- payment and the lesson in the secondary skill of the day.
local api = require("./api")
local FEE = 3000

type Values = {[string]: string | number}
type Texts = {
    say: (key: string | number, values: Values?) -> string,
    poor: number, no: number, tutor: number, expert: number, fresh: number, basic: number, advanced: number,
    done: number, title: number, improve: number, skill: number,
    quiet: boolean, loss: boolean,
}

local actions = require("./visit_actions")
local show, ask = actions.show, actions.ask

local function pay(e: api.Visit, r: api.VisitResult, price: number, poor: string): boolean
    if e.wallet.resources[6] < price then
        if e.human then r.prompt = poor end
        return false
    end
    r.payment.change[6] = -price
    r.personal[0] = e.day
    return true
end

-- Schools and mushrooms may improve a known skill even at the limit.
local function full(e: api.Visit, skill: number): boolean
    return e.freeSlots <= 0 and e.mastery[skill] == 0
end

local function fullMessage(): string
    return api.translated("wog.site.full_skills", true) or "All secondary skill slots are filled."
end

local function eligible(rank: number, atLimit: boolean, gold: number): boolean
    return rank < 3 and (rank > 0 or not atLimit) and gold >= FEE
end

local function canStudy(e: api.Visit, skill: number): boolean
    return eligible(e.mastery[skill], e.freeSlots <= 0, e.wallet.resources[6])
end

local function canTrain(level: number): boolean
    return level < 99
end

-- Price the best available lesson like a Power School. The computer's
-- primary training is free. Shopping and the actual draw wait for arrival.
local function estimate(site: number, first: number): api.Handler<api.AdventureQuery, api.AdventureQueryResult>
    return function(e: api.AdventureQuery, r: api.AdventureQueryResult, _setting: number)
        if e.purpose ~= "value" or e.landmark.site ~= site then return end
        r.handled = true
        if e.landmark.personal[0] == e.landmark.day then return end
        local offer = e.offer
        local fee = 0
        if not canTrain(offer.primary[first]) and not canTrain(offer.primary[first+1]) then
            local subject = offer.lesson
            if subject.kind ~= "secondary" or not eligible(subject.mastery, subject.full, offer.visit.wallet.resources[6]) then
                return
            end
            fee = FEE
        end
        local worth = (offer.experienceIncrement * offer.experienceValue - fee * offer.goldValue) / 10000
        -- The route search can multiply the estimate by 100.
        r.value = math.clamp(math.floor(worth), 0, 21474836)
    end
end

local function study(e: api.Visit, r: api.VisitResult, skill: number): boolean
    if not canStudy(e, skill) or not pay(e, r, FEE, "") then return false end
    r.skill, r.rank = skill, e.mastery[skill]+1
    return true
end

type Primary = {free: number, low: number, good: number, high: number, done: number}

-- The Academy charges from the first point. The School waives one point.
-- Keep the offered level through the price question so a nested change
-- cannot silently buy a different lesson or charge a different price.
local function train(e: api.Visit, r: api.VisitResult, stat: number, text: Primary, t: Texts)
    local level = e.base[stat]
    local first = if stat < 2 then 0 else 1
    local price = 500 * math.max(0, level - first)
    local picture = {31+stat, 1}
    if e.phase == 4 then
        if e.choice == 0 then r.prompt = t.say(t.no); return end
        if e.memo[1] ~= level or e.personal[0] == e.day then r.reply = "refuse"; return end
    elseif price > 0 then
        local prompt = if level < 10 then text.low elseif level < 25 then text.good else text.high
        ask(r, 4, t.say(prompt, {Y2=price}), picture, {6, price})
        r.memo[0], r.memo[1] = stat, level
        return
    end
    if not pay(e, r, price, t.say(t.poor)) then return end
    r.power[stat] = 1
    show(r, t.say(if price == 0 then text.free else text.done), picture)
end

-- Phases 20 and 21. Check capacity before offering a paid lesson.
local function tutor(e: api.Visit, r: api.VisitResult, skill: number, t: Texts)
    local say, rank = t.say, e.mastery[skill]
    local name: Values = {Z1=api.name("skill", skill)}
    local picture = {20, 3*skill+2+math.min(rank+1, 3)}
    if full(e, skill) then r.prompt = fullMessage(); return end
    if e.phase < 20 then
        r.memo[0], r.memo[1] = skill, rank
        ask(r, 20, say(t.tutor, name), {20, 3*skill+5})
        r.choices[0] = api.name("skill", skill) .. say(t.title)
        r.choices[3] = say(t.improve) .. api.name("skill", skill) .. say(t.skill)
        return
    elseif e.choice == 0 then
        if e.phase > 20 or rank < 3 or not t.quiet then r.prompt = say(t.no) end
        return
    elseif e.memo[0] ~= skill or e.memo[1] ~= rank or e.personal[0] == e.day then
        r.reply = "refuse"
        return
    elseif e.phase == 20 then
        if rank == 3 then show(r, say(t.expert, name), picture); return end
        local text = if rank == 0 then t.fresh elseif rank == 1 then t.basic else t.advanced
        ask(r, 21, say(text, name), picture, {6, FEE})
        return
    end
    if not study(e, r, skill) then r.prompt = say(t.poor); return end
    if t.loss then
        show(r, say(t.done, name), {6, -100000-FEE}, picture)
    else
        show(r, say(t.done, name), picture)
    end
end

return table.freeze({show=show, ask=ask, pay=pay, train=train, tutor=tutor, canStudy=canStudy, study=study,
    canTrain=canTrain, estimate=estimate, full=full, fullMessage=fullMessage})
