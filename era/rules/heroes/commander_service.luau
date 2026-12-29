--!strict
-- What ends when a Commander leaves or another one takes the place.
local W = require("../api/world")
local Careers = require("./careers")
local Commanders = require("./commanders")
local Veterans = require("./commander_veterans")

-- The training of a Commander outside of the levels: the class and the
-- credits. A revived Commander keeps them.
local function forget(hero: W.Hero)
    Careers.dismissOfficer(hero)
    Veterans.reset(hero)
end

-- The levels and the artifacts stay in the record.
local function dismiss(hero: W.Hero, c: Commanders.Commander)
    c.status = "absent"
    Commanders.save(hero, c)
end

return table.freeze({forget = forget, dismiss = dismiss})
