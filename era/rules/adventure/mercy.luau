--!strict
-- Whoever lets a fleeing band go learns from it.
local E = require("../api/events")
local W = require("../api/world")
local Bands = require("./departed_bands")

local most = 2147483647

local function release(e: E.Visited, _: E.VisitedResult)
    local hero, band = e.hero, Bands.departed(e)
    if not hero or not band or not band.fled then return end
    local health = math.min(most, band.count * band.creature.health)
    local lesson = math.min(hero:experienceFrom(health), most - hero.experience)
    local gain = lesson * (5 - W.game.difficulty) // 5
    if gain > 0 then hero:addExperience(gain) end
end

return table.freeze({release = release, meet = Bands.meet})
