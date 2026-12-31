--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local N = require("../api/numbers")
local W = require("../api/world")
local words = require("../api/text").dwelling_hint

-- A dwelling trains the troops of a visitor into the creatures that live
-- there. The local price is quoted per hundred gold before bargaining.
local function train(e: E.HeroNumber, r: E.HeroNumberResult)
    local hero = e.hero
    local owner = if hero then hero.owner else nil
    if not hero or not owner then return end
    r.value = if owner.human
        then math.clamp(G.measure("cost", 100, {level = W.game.difficulty}) - hero.bargain, 0, 300) else 0
end

-- A right click on a dwelling of the player's side tells of its recruits.
-- With Shift it looks beneath a hero in the doorway.
-- Who owns a dwelling of the player's team and what waits there for hire, in
-- pairs of pictures. Nothing for any other place.
local function recruits(place: W.Object, player: W.Player): (string?, {number})
    local site, pictures: {number} = place.site, {}
    if site ~= C.object.creatureGenerator1 and site ~= C.object.creatureGenerator4 then return nil, pictures end
    local lord = place.owner
    if not lord or not player:allied(lord) then return nil, pictures end
    for slot = 0, 3 do
        local unit, count = place:unit(slot), place:recruits(slot)
        if unit < 0 or count < 0 then continue end
        table.insert(pictures, C.picture.monster)
        table.insert(pictures, N.crowd(unit, math.min(count, 32767)))
    end
    return if #pictures > 0 then words.owner({owner = lord.banner, site = place.name}) else nil, pictures
end

local function stock(e: E.Looking, r: E.LookingResult)
    local place, player = e.object, e.player
    if not place or not player then return end
    if place.kind ~= place.site and not (W.ui:pressed(C.key.leftShift) or W.ui:pressed(C.key.rightShift)) then return end
    local text, pictures = recruits(place, player)
    if not text then return end
    for i = 1, #pictures // 2 do
        r.pictures[i - 1].kind, r.pictures[i - 1].number = pictures[2 * i - 1], pictures[2 * i]
    end
    r.text = text
end

return table.freeze({recruits = recruits, train = train, stock = stock})
