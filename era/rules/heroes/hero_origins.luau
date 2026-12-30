--!strict
-- Where heroes come from. Each faction has two classes, one of might and then
-- one of magic, and the game numbers the classes and their heroes in the order
-- of the factions. The heroes of the campaigns stand behind them all in no
-- order.
local C = require("../api/catalog")

type Classed = {read profession: C.Profession}

-- The faction that the class of a hero belongs to.
local function home(hero: Classed): C.Faction
    return hero.profession // 2
end
local function magician(hero: Classed): boolean
    return hero.profession % 2 == 1
end

-- A rule that prepares a game has only the number of a hero.
local perClass = 8
local function ofCampaign(id: C.Hero): boolean
    return id >= C.hero.sirMullich
end
local function professionOf(id: C.Hero): C.Profession
    return if ofCampaign(id) then C.profession.none else id // perClass
end
local function factionOf(id: C.Hero): C.Faction
    return if ofCampaign(id) then C.faction.neutral else id // (2 * perClass)
end
-- The first and the last hero of a faction.
local function heroesOf(faction: C.Faction): (C.Hero, C.Hero)
    local first = 2 * perClass * faction
    return first, first + 2 * perClass - 1
end

-- Three factions are good, three are evil and the others take no part.
export type Alignment = "good" | "evil" | "neutral"
local function alignment(faction: C.Faction): Alignment
    if faction < C.faction.castle or faction >= C.faction.stronghold then return "neutral" end
    return if faction < C.faction.inferno then "good" else "evil"
end

-- The kinds of a specialty that make one line of creatures stronger.
local function leadsCreatures(kind: C.Specialty): boolean
    return kind == C.specialty.creature or kind == C.specialty.creatureUniversal or kind == C.specialty.creatureUpgrade
end

return table.freeze({
    home = home, magician = magician, ofCampaign = ofCampaign, professionOf = professionOf, factionOf = factionOf,
    heroesOf = heroesOf, alignment = alignment, leadsCreatures = leadsCreatures,
})
