--!strict
-- What ends when a Commander leaves or another one takes the place, and what
-- a battle leaves behind.
local C = require("../api/catalog")
local State = require("../api/state")
local W = require("../api/world")
local Careers = require("./careers")
local Commanders = require("./commanders")
local Roster = require("./companion_roster")
local Veterans = require("./commander_veterans")

-- What became of the Commander in the last battle.
local fate = State.hero("commander.fate") :: State.Saved<W.Hero, Roster.Outcome>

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

-- Before the hero gains a level: a fallen Commander learns nothing from the
-- battle. Its artifacts keep what they have learned.
local function settle(hero: W.Hero)
    local last = fate:get(hero)
    if last == Roster.outcome.none then return end
    fate:set(hero, Roster.outcome.none)
    local c = Commanders.alive(hero)
    if not c then return end
    c.spoils = last == Roster.outcome.stood
    if last == Roster.outcome.stood then
        for i: Commanders.Place = Commanders.place.first, Commanders.place.last do
            if c.equipment[i] >= C.item.first and c.battles[i] < 10000 then c.battles[i] += 1 end
        end
    elseif not Commanders.wearing(c, C.item.helmOfImmortality) then
        c.status = "dead"
    end
    Commanders.save(hero, c)
end

return table.freeze({forget = forget, dismiss = dismiss, fate = fate, settle = settle})
