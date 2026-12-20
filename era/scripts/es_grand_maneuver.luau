--!strict
-- ERA Scripts 997
local api = require("./api")
local c = require("./ids").creature
local text = require("./english").es997
local function eligible(id: number): boolean
    return id == c.grandElf or id == c.sylvanCentaur
end

local function move(e: api.Maneuver, r: api.ManeuverResult)
    if e.human and e.distance == 1 and e.twice and e.shooter and not e.spent and eligible(e.creature) then
        r.extra = true
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "creature" and eligible(e.id) then r.text ..= text.desc end
end
return { onManeuver = move, onDescription = describe }
