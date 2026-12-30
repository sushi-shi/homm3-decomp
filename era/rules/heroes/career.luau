--!strict
-- A career for the plain rules: whoever has learned enough for the Warrior, the
-- Mage or the Adventurer can become one, or for two of them what joins both.
-- Skills at Expert then count as Master or Grandmaster.
local C = require("../api/catalog")
local E = require("../api/events")
local Id = require("../api/ids")
local State = require("../api/state")
local T = require("../api/text")
local W = require("../api/world")
local Basics = require("./career_basics")
local weights = require("./weights")
local text, mastery = T.careers, C.mastery

-- What a hero can become, in the order of the rows below.
export type Career = number
local career = table.freeze({none = 0, warrior = 1, mage = 2, adventurer = 3, battlemage = 4, hunter = 5, druid = 6})
-- The columns of the points.
export type Axis = number
local axis = table.freeze({warrior = 1, mage = 2, adventurer = 3})

type Path = {read axes: {Axis}, read name: () -> string}
local paths: {[Career]: Path} = {
    {axes = {axis.warrior}, name = text.warrior},
    {axes = {axis.mage}, name = text.mage},
    {axes = {axis.adventurer}, name = text.adventurer},
    {axes = {axis.warrior, axis.mage}, name = text.battlemage},
    {axes = {axis.warrior, axis.adventurer}, name = text.hunter},
    {axes = {axis.mage, axis.adventurer}, name = text.druid},
}
local master, grandmaster = 35, 58

local chosen = State.hero("career.choice") :: State.Saved<W.Hero, Career>

-- What the learned skills say for each axis. A Badge of Courage adds a point.
local function scores(hero: W.Hero): {[Axis]: number}
    local badge: C.Amount = if hero:equipped(C.item.badgeOfCourage) > 0 then 1 else 0
    local totals = {badge, badge, badge}
    for i, name in ipairs(Id.skills) do
        local rank, row = hero:skill(i - 1), weights[name]
        if rank <= mastery.none then continue end
        for axis = axis.warrior, axis.adventurer do
            totals[axis] += row[axis]
            if rank >= mastery.expert and row[Basics.column.path] == 2 ^ (axis - 1) then totals[axis] += 2 end
        end
    end
    return totals
end

-- A career goes on only to one that contains it.
local function open(hero: W.Hero): {Career}
    local rows: {Career}, score = {}, scores(hero)
    local now = chosen:get(hero)
    for row, path in ipairs(paths) do
        local fits = row ~= now
        for _, axis in ipairs(if now > career.none then paths[now].axes else {}) do
            fits = fits and table.find(path.axes, axis) ~= nil
        end
        for _, axis in ipairs(path.axes) do fits = fits and score[axis] >= master end
        if fits then table.insert(rows, row) end
    end
    return rows
end

-- HeroNumber "rank". Whoever loses the points loses the rank until they are back.
local function rank(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero = e.hero
    if not hero or hero.guest or not hero.owner then return end
    local now = chosen:get(hero)
    if now == career.none then return end
    local score, active: C.Amount, best: C.Amount = scores(hero), 0, 0
    for _, axis in ipairs(paths[now].axes) do
        if score[axis] >= master then
            best = math.max(best, score[axis])
            active += 1
        end
    end
    if active > 0 then
        r.value = math.max(r.value, if active == 1 and best >= grandmaster then mastery.grandmaster else mastery.master)
    end
end

local function offer(e: E.HeroServices, r: E.HeroServicesResult)
    if e.hero and #open(e.hero) > 0 then r.title = text.offer() end
end

local function choose(e: E.ServiceChosen, _: E.ServiceChosenResult)
    local hero = e.hero
    if not hero then return end
    local rows, names, now = open(hero), {} :: {string}, chosen:get(hero)
    if #rows == 0 then return end
    for _, row in ipairs(rows) do table.insert(names, paths[row].name()) end
    local title = if now > career.none then text.advance({hero = hero.name, career = paths[now].name()})
        else text.choose({hero = hero.name})
    local pick = W.ui:pick(title, names)
    if pick then chosen:set(hero, rows[pick]) end
end

-- The computer takes the first career that is open.
local function rivals(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if not player or player.human then return end
    for _, hero in ipairs(player.allHeroes) do
        local rows = open(hero)
        if #rows > 0 then chosen:set(hero, rows[1]) end
    end
end

return table.freeze({rank = rank, offer = offer, choose = choose, rivals = rivals})
