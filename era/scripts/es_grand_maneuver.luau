--!strict
--@option 997
-- ERA Scripts 997
local api = require("./api")
local engine = require("./wog_engine")
local c = require("./ids").creature
local say = require("./text_es997").say
-- Option 820 changes the Grand Elf upgrade from Sylvan Centaur to Sharpshooter
-- before 997 checks it. Option 9 also allows Centaurs independently.
local function centaurs(): boolean
    return engine.on(engine.option.centaurs)
        or (api.profile.wog_extended_upgrades ~= nil and api.profile.es_additional_upgrades == nil)
end
local function eligible(id: number): boolean
    return id == c.grandElf or (id == c.sylvanCentaur and centaurs())
end

local function move(e: api.Maneuver, r: api.ManeuverResult)
    if e.human and e.distance == 1 and e.twice and e.shooter and not e.spent and eligible(e.creature) then
        r.extra = true
    end
end

local function describe(e: api.Description, r: api.DescriptionResult)
    if e.kind == "creature" and eligible(e.id) then r.text ..= say("es.997.desc") end
end
return { onManeuver = move, onDescription = describe }
