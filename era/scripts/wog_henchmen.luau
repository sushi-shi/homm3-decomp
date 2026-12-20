--!strict
-- WoG 49, base rules.
local h = require("./henchmen").handlers(false)
return {onHenchRules=h.onHenchRules,onHenchSelect=h.onHenchSelect,
        onHenchStats=h.onHenchStats,onHenchReward=h.onHenchReward}
