--!strict
-- The nine dwellings of the strongest creatures supply towns. One creature a
-- week waits in the window of the best dwelling of a town of its faction, as
-- long as the town's owner holds the dwelling on the map.
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local C = require("../api/catalog")
local Combat = require("../api/combat")
local W = require("../api/world")
local State = require("../api/state")

local game, ui, O, U = W.game, W.ui, C.object, C.creature
local firstHome, homes = C.dwelling.supremeArchangel, 9
-- The town offers the creature beside the best one of each faction.
local neighbors = {
    U.archangel, U.goldDragon, U.greaterTitan, U.archDevil, U.ghostDragon, U.blackDragon, U.ancientBehemoth, U.chaosHydra,
    U.phoenix,
}

-- Who had a place when it was last looked at: nobody or the color of a player
-- plus two. There is none before the first look.
export type LastOwner = number
local lastOwner = table.freeze({
    none = 0, nobody = 1, red = 2, blue = 3, tan = 4, green = 5, orange = 6, purple = 7, teal = 8, pink = 9,
})
-- A dwelling that no hero has visited has no last owner.
local lord = State.object("divine_dwellings.owner") :: State.Saved<W.Object, LastOwner>
local day = State.object("divine_dwellings.captured") :: State.Saved<W.Object, C.Saved>
local stock = State.object("divine_dwellings.stock")
-- Towns ask the dwellings in the order in which they became known.
local place, count = State.object("divine_dwellings.place"), State.game("divine_dwellings.count")
-- The last week in which the creature came to town or the owner changed. A
-- dwelling that changes hands on a Monday brings no second one.
local supplied = State.object("divine_dwellings.supplied")

-- The faction whose towns a dwelling supplies.
local function kind(home: W.Object?): C.Faction?
    if not home or not G.enabled("divine_dwellings") or home.site ~= O.creatureGenerator1 then return nil end
    local number = home.variant - firstHome
    return if number >= 0 and number < homes then number else nil
end

local function week(): number
    return 1 + (game.day - 1) // 7
end

local function mark(home: W.Object): LastOwner
    local owner = home.owner
    return if owner then owner.color + 2 else lastOwner.nobody
end

-- A gift takes the creature along that waits in town. A dwelling without an
-- owner loses it.
local function look(home: W.Object)
    local old: LastOwner, now = lord:get(home), mark(home)
    if old == lastOwner.none then
        count:set(count:get() + 1)
        place:set(home, count:get())
    elseif old ~= now then
        day:set(home, 0)
        if now == lastOwner.nobody or old == lastOwner.nobody then stock:set(home, 0) end
    end
    lord:set(home, now)
end

local function all(): {W.Object}
    local list: {W.Object} = {}
    for _, home in ipairs(game:objects(O.creatureGenerator1)) do
        if kind(home) then table.insert(list, home) end
    end
    return list
end

-- Everybody knows the dwellings that have an owner from the beginning.
local function begin(_: E.MapPrepared, _r: E.MapPreparedResult)
    for _, home in ipairs(all()) do
        if not home.owner then continue end
        look(home)
        stock:set(home, 1)
        supplied:set(home, week())
        local square = home.square
        for color = 0, 7 do
            local player = game:player(color)
            if player and square then player:reveal(square, 1) end
        end
    end
end

local function morning(e: E.TurnStarted, _: E.TurnStartedResult)
    local player = e.player
    if not player or game.weekday ~= C.weekday.monday then return end
    for _, home in ipairs(all()) do
        local owner = home.owner
        local mine = owner ~= nil and owner.color == player.color
        if not mine and lord:get(home) == lastOwner.none then continue end
        look(home)
        if mine and supplied:get(home) ~= week() then
            stock:set(home, 1)
            supplied:set(home, week())
        end
    end
end

local function tell(text: string, home: C.Faction)
    ui:message(text, {C.picture.monster, Combat.eighthOf(home)})
end

local function visit(e: E.Visiting, r: E.VisitingResult)
    local hero, home = e.hero, e.object
    local player, number = if hero then hero.owner else nil, kind(home)
    if not home or not player or not number then return end
    look(home)
    local owner, words = home.owner, T.divine_dwellings
    if owner and owner.color == player.color then
        -- The computer hires here as everywhere. A person does so only on the
        -- day of the capture.
        local captured = day:get(home) == game.day
        if not e.human or captured and (home:recruits(0) or 0) > 0 then return end
        r.handled = true
        tell(if captured then words.nobody() elseif stock:get(home) > 0 then words.waiting() else words.gone(), number)
        return
    end
    if owner and owner:allied(player) then return end
    -- Three of them fight for their home.
    local army = home.guards
    if army then
        for slot = 1, 7 do army:set(slot, Combat.eighthOf(number), if slot % 2 == 0 then 1 else 0) end
    end
    home:setRecruits(0, 1)
end

local function visited(e: E.Visited, _: E.VisitedResult)
    local home = e.object
    local number = kind(home)
    if not home or not number or lord:get(home) == lastOwner.none or lord:get(home) == mark(home) then return end
    lord:set(home, mark(home))
    day:set(home, game.day)
    stock:set(home, 0)
    supplied:set(home, week())
    if e.human and (home:recruits(0) or 0) > 0 then tell(T.divine_dwellings.captured(), number) end
end

-- Only the first dwelling with a creature counts, so each opening of the
-- window offers one.
local function source(town: W.Town, creature: C.Creature): W.Object?
    local owner = town.owner
    local best: W.Object? = nil
    for _, home in ipairs(all()) do
        local number = kind(home)
        if not owner or not number or neighbors[number + 1] ~= creature
            or lord:get(home) == lastOwner.none then continue end
        look(home)
        local holder = home.owner
        if holder and holder.color == owner.color and stock:get(home) > 0
            and (not best or place:get(home) < place:get(best)) then best = home end
    end
    return best
end

local offered = State.game("divine_dwellings.offered") :: State.Global<C.Saved>
local function offer(e: E.Enlisting, r: E.EnlistingResult)
    local home = source(e.town, e.creature)
    offered:set(if home then home.id + 1 else 0)
    if not home then return end
    r.extra = Combat.eighthOf(kind(home) or C.faction.castle)
    r.stock = stock:get(home)
end

local function hired(e: E.Enlisted, _: E.EnlistedResult)
    local at = offered:get() - 1
    local home = if at >= 0 then game:object(at % 256, at // 256 % 256, at // 65536) else nil
    if home then stock:set(home, math.max(0, stock:get(home) - e.count)) end
end

return table.freeze({
    lastOwner = lastOwner,
    holds = function(home: W.Object): boolean return kind(home) ~= nil end,
    begin = begin, morning = morning, visit = visit, visited = visited, offer = offer, hired = hired,
})
