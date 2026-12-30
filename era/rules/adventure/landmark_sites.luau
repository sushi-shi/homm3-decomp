--!strict
local C = require("../api/catalog")
local Kinds = require("../heroes/skill_kinds")

-- Words and limits that the buildings of WoG share.
local function minimum(stat: C.Primary): number
    return if Kinds.might(stat) then 0 else 1
end

return table.freeze({
    primary = table.freeze({"Attack", "Defense", "Spell Power", "Knowledge"}),
    goods = table.freeze({"wood", "mercury", "ore", "sulfur", "crystal", "gems", "gold", "mithril"}),
    towns = table.freeze({"Castle", "Rampart", "Tower", "Inferno", "Necropolis", "Dungeon",
        "Stronghold", "Fortress", "Conflux", "Neutral"}),
    maxInt = 2147483647,
    -- The least a primary skill can be without artifacts.
    minimum = minimum,
    machine = Kinds.machine,
})
