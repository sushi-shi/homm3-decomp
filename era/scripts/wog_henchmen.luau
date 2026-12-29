--!strict
--@script 29
--@option 49
-- WoG 49, base rules.
local h = require("./henchmen").handlers(false)
return {onHenchRules=h.onHenchRules,onHenchTexts=h.onHenchTexts,onHenchSelect=h.onHenchSelect,
        onHenchStats=h.onHenchStats,onHenchReward=h.onHenchReward}
