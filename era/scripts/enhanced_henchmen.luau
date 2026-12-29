--!strict
-- Enhanced Henchmen replaces the base WoG rules when both profiles are enabled.
local h = require("./henchmen").handlers(true)
return {onHenchRules=h.onHenchRules,onHenchSelect=h.onHenchSelect,
        onHenchStats=h.onHenchStats,onHenchReward=h.onHenchReward}
