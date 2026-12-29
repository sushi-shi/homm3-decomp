--!strict
--@setting 25
--@script 6
--@option 72
-- WoG 72. A hero of a player who is not in the game may lead wild creatures
-- against a human player. 100 makes one appear every time.
local api = require("./api")
local conf = require("./difficulty_options")
local rules = require("./neutral")

-- Lines 43 to 92. The Difficulty Mod's switch for a random hero (its option
-- Random_Neutral_Hero) turns the chance into a certainty.
local function leader(e: api.NeutralLeader, r: api.NeutralLeaderResult, percent: number)
    rules.leader(r, percent >= 100 or bit32.btest(conf.guards(e.options), 32))
end

return {onNeutralLeader = leader}
