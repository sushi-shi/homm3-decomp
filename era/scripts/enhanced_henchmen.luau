--!strict
--@disables wog_henchmen
--@script 29
--@option (49)
-- Enhanced Henchmen replaces the base WoG rules: its script has the name of WoG's.
local h = require("./henchmen").handlers(true)
return {onHenchRules=h.onHenchRules,onHenchTexts=h.onHenchTexts,onHenchSelect=h.onHenchSelect,
        onHenchStats=h.onHenchStats,onHenchReward=h.onHenchReward}
