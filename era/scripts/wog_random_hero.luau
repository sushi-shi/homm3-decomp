--!strict
--@setting 25
-- WoG 72. Set 100 for the always-on Random Neutral Hero variant.
local api = require("./api")

local function leader(e: api.NeutralLeader, r: api.NeutralLeaderResult, percent: number)
    r.lead = e.human and e.wandering and e.vacant and e.roll < percent
end

return {onNeutralLeader = leader}
