--!strict
local Combat = require("../api/combat")
local C = require("../api/catalog")
local W = require("../api/world")
local c, skill, item = C.creature, C.skill, C.item

-- A battle that the game works out on paper has no activations, spell targets
-- or special orders and strikes no single blow. A side whose troops or hero
-- have something to do there needs a real one, also between computers.
local function wearing(artifact: number)
    return Combat.played(function(hero: W.Hero?): boolean
        return hero ~= nil and hero:equipped(artifact) > 0
    end)
end
local function learned(id: number)
    return Combat.played(function(hero: W.Hero?): boolean
        return hero ~= nil and hero:skill(id) > C.mastery.none
    end)
end

return table.freeze({
    monsters = Combat.played(function(): boolean return true end),
    intercept = Combat.tactical({c.warZealot}),
    transform = Combat.tactical({c.earthMessenger}),
    pierce = Combat.tactical({c.lightCrossbowman, c.heavyCrossbowman}),
    boars = Combat.tactical({c.boar}),
    club = wearing(item.ogresClubOfHavoc),
    dwarves = Combat.tactical({c.battleDwarf}),
    zombies = Combat.tactical({c.zombieLord}),
    cowl = wearing(item.vampiresCowl),
    flies = Combat.tactical({c.dragonFly}),
    sorcery = learned(skill.sorcery),
    resistance = learned(skill.magicResistance),
    surcoat = wearing(item.surcoatOfCounterpoise),
    spirits = Combat.tactical({c.ghost, c.wight, c.wraith}),
    bows = Combat.tactical({c.arcticSharpshooter, c.lavaSharpshooter}),
    demons = Combat.tactical({c.dualHornedDemon}),
    rogues = Combat.tactical({c.rogue}),
    sharpshooters = Combat.tactical({c.sharpshooter}),
    cavaliers = Combat.tactical({c.cavalier}),
    scorpicores = Combat.tactical({c.scorpicore}),
    sultans = Combat.tactical({c.efreetSultan}),
})
