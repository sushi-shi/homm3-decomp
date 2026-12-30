--!strict
local C = require("../api/catalog")
local Site = require("../api/site")
local State = require("../api/state")
local W = require("../api/world")
local words = require("../api/text").mirror

-- The day a computer's hero last came to a town through a mirror.
local function arrival(town: W.Town): State.Saved<W.Hero>
    return State.hero("mirror.town" .. tostring(town.id))
end

-- An own town with waiting recruits comes first. A town the hero already
-- reached today is no reason to travel again.
local function destination(hero: W.Hero): W.Town?
    local owner = hero.owner
    if not owner or hero.sailing then return nil end
    local best: W.Town? = nil
    local most = -1
    for _, town in ipairs(W.game.towns) do
        local lord = town.owner
        if not lord or town.visitor or not owner:allied(lord) or arrival(town):get(hero) == W.game.day then continue end
        local score = 0
        if lord == owner then
            score = 1
            for level = 0, 6 do
                if (town:recruits(level) or 0) > 0 or (town:recruits(level + C.townDwelling.upgraded1) or 0) > 0 then
                    score += level + 1
                end
            end
        end
        if score > most then best, most = town, score end
    end
    return best
end

local function visit(hero: W.Hero, _: W.Object, owner: W.Player): boolean
    if owner.human then return hero:townPortal() end
    local town = destination(hero)
    if not town or not hero:townPortal(town) then return false end
    arrival(town):set(hero, W.game.day)
    return true
end

return Site.define("mirror", {{
    subtype = C.landmark.mirror, name = words.name, hint = words.hint, visit = visit,
    worth = function(hero: W.Hero, _: W.Object): number
        return if destination(hero) then 450 else 0
    end,
}})
