--!strict
--@script 67
--@option 11
-- WoG 11 (script 67). Two slot machines at 100 gold a game, up to 100 games a visit.
-- Each spin has its own sequence. A replay uses the same location, week,
-- visit and spin number, without changing any other part of the game.
-- memo[1]: 1000 for the artifacts + the game, then the wheels and the prize.
local api = require("./api")
local actions = require("./visit_actions")
local school = require("./academies")
local seedFor = require("./framework").seedFor
local stream = require("./random_stream")
local say = require("./text_wog_67").say
local PALACE, GOLD, ART = 33, 6, 8
local WHEEL = 1000
type Roll = (number, number) -> number

local function sequence(e: api.Visit, game: number): Roll
    local visit = e.state[0] + (if game <= 1 then 1 else 0)
    return stream.new(seedFor({e.seed, e.x, e.y, e.z, e.week, visit, game}))
end

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == PALACE then r.name = say(111001) end
end

local function go(r: api.VisitResult, phase: number) r.action, r.phase = "again", phase end

local function artifacts(e: api.Visit, roll: Roll): ({number}, number)
    local pool: {number}, wheels: {number} = {}, {}
    for id = 7, 160 do
        if not e.banned[id] and e.rarity[id] > 1 and id ~= 144 and id ~= 145 then table.insert(pool, id) end
    end
    if #pool == 0 then return pool, 0 end
    for i = 1, 3 do
        -- Half of the relics give way to another draw, which may be a relic again.
        for _ = 1, 2 do
            wheels[i] = pool[1+roll(0, #pool-1)]
            if e.rarity[wheels[i]] ~= 16 or roll(0, 1) == 0 then break end
        end
    end
    return wheels, #pool
end

local function play(e: api.Visit, r: api.VisitResult, machine: number, game: number)
    if machine < 0 or machine > 1 or game < 1 or game > 100 or e.wallet.resources[GOLD] < 100 then return end
    local roll = sequence(e, game)
    local art = machine == 1
    local wheels: {number} = {}
    local odds = 15
    if art then
        local size
        wheels, size = artifacts(e, roll)
        if size == 0 then return end
        odds = math.clamp(8-size//100, 4, 8)
    else
        for i = 1, 3 do wheels[i] = roll(0, if e.mithril then 7 else 6) end
    end
    if game == 1 then r.state[0] = e.state[0]+1 end
    r.payment.change[GOLD] = -100
    if roll(0, odds) == 0 then wheels[1] = wheels[3] end
    if roll(0, odds) == 0 then wheels[2] = wheels[1] end
    if roll(0, odds) == 0 then wheels[3] = wheels[2] end
    local won, prize = wheels[1] == wheels[2] and wheels[1] == wheels[3], 0
    if won and art then
        r.artifact, r.stow, prize = wheels[1], true, 1
    elseif won then
        prize = if wheels[1] == GOLD then e.day*100+4000+roll(0, 100) else e.day//7+4+roll(0, 4)
        r.payment.change[wheels[1]] += prize
    end
    r.memo[1] = machine*1000+game
    r.memo[2] = (wheels[1]*WHEEL+wheels[2])*WHEEL+wheels[3]
    r.memo[3] = prize
    go(r, 5)
    if not e.human and game < 100 and e.wallet.resources[GOLD] + r.payment.change[GOLD] >= 100 and roll(0, 1) == 1 then
        r.phase = 4
    end
end

local function result(e: api.Visit, r: api.VisitResult)
    local art, prize = e.memo[1] >= 1000, e.memo[3]
    r.action, r.phase = "ask", 6
    r.prompt = say(if art then (if prize > 0 then 111019 else 111020) else (if prize > 0 then 111014 else 111015))
    for i, w in {e.memo[2]//(WHEEL*WHEEL), e.memo[2]//WHEEL%WHEEL, e.memo[2]%WHEEL} do
        local p = r.pictures[i-1]
        if art then
            p.kind, p.id, r.choices[i-1] = ART, w, say(111018)
        else
            p.kind, p.id = w, if i == 2 then prize else 0
        end
    end
end

local function visit(e: api.Visit, r: api.VisitResult)
    local phase = e.phase
    if phase == 0 then
        go(r, 1)
        if e.human then
            school.show(r, say(111002,{Z1=e.heroName}), {4,0}, {4,0})
            r.pictures[2].kind, r.pictures[2].id = 4, 0
        end
    elseif phase == 1 then
        if e.movement <= 300 then
            if e.human then
                r.prompt = say(111003,{Z1=e.heroName})
                go(r, 8)
            end
            return
        end
        r.movement = e.movement-300
        if e.human then
            r.action, r.phase = "choose", 2
            school.show(r, say(111008), {ART,79}, {ART,112})
            r.choices[0], r.choices[1], r.choices[3], r.choices[4] = say(111006), say(111004), say(111007), say(111005)
        elseif e.wallet.resources[GOLD] >= 100 then
            local roll = sequence(e, 0)
            if roll(0, 1) == 1 then
                r.memo[1] = 1000 * roll(0, 1)
                go(r, 4)
            end
        end
    elseif phase == 2 and e.human then
        if e.choice ~= 0 and e.choice ~= 1 then return end
        r.memo[1] = if e.choice == 0 then 1000 else 0
        school.ask(r, 3, say(111009), {36,100})
    elseif (phase == 3 or phase == 6) and e.human then
        if e.choice ~= 0 and e.choice ~= 1 then return end
        local machine, game = e.memo[1]//1000, e.memo[1]%1000
        go(r, 8)
        if e.choice ~= 0 and e.wallet.resources[GOLD] >= 100 and game < 100 then
            play(e, r, machine, game+1)
            return
        end
        if e.choice == 0 then return end
        if e.wallet.resources[GOLD] < 100 then
            r.prompt = say(if phase == 3 then 111010 elseif machine == 1 then 111021 else 111016,
                {Z1=e.heroName, V1=e.wallet.resources[GOLD]})
        else
            r.prompt = say(if machine == 1 then 111022 else 111017)
        end
    elseif phase == 4 and not e.human then
        play(e, r, e.memo[1]//1000, e.memo[1]%1000+1)
    elseif phase == 5 and e.human then
        result(e, r)
    elseif phase == 8 then
        school.show(r, say(111013), {ART,117}, {ART,116})
        r.pictures[2].kind, r.pictures[2].id = ART, 115
        for i = 0, 2 do r.choices[i], r.choices[i+3] = say(111011), say(111012) end
    end
end
return {onLandmark=register,onVisit=actions.site(PALACE, visit)}
