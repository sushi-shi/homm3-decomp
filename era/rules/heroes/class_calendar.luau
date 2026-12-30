--!strict
local E = require("../api/events")
local G = require("../api/game")
local State = require("../api/state")
local T = require("../api/text")
local text = T.advanced_classes.calendar

-- The same forecast serves the Monday announcement and the end-turn shortcut.
local weeks = {
    [0] = {text = text.quiet, icon = 13, item = 0},
    [1] = {text = text.earth, icon = 20, item = 56},
    [2] = {text = text.air, icon = 20, item = 50},
    [3] = {text = text.water, icon = 20, item = 53},
    [4] = {text = text.fire, icon = 20, item = 47},
    [5] = {text = text.criticalChance, icon = 9, item = 19},
    [6] = {text = text.criticalDamage, icon = 9, item = 57},
    [7] = {text = text.weaker, icon = 16, item = 1},
    [8] = {text = text.discount, icon = 34, item = 0},
    [9] = {text = text.doubleArrow, icon = 9, item = 15},
    [10] = {text = text.stronger, icon = 33, item = 0},
    [11] = {text = text.implosion, icon = 9, item = 18},
    [12] = {text = text.earth, icon = 20, item = 56},
    [13] = {text = text.tripleArrow, icon = 9, item = 15},
    [14] = {text = text.air, icon = 20, item = 50},
    [15] = {text = text.quintupleArrow, icon = 9, item = 15},
    [16] = {text = text.water, icon = 20, item = 53},
    [17] = {text = text.lightning, icon = 9, item = 17},
    [18] = {text = text.fire, icon = 20, item = 47},
    [19] = {text = text.iceBolt, icon = 9, item = 16},
    [20] = {text = text.quiet, icon = 13, item = 0},
    [21] = {text = text.fireball, icon = 9, item = 21},
    [22] = {text = text.quiet, icon = 13, item = 0},
    [23] = {text = text.freeFire, icon = 8, item = 86},
    [24] = {text = text.freeAir, icon = 8, item = 87},
    [25] = {text = text.freeEarth, icon = 8, item = 89},
    [26] = {text = text.freeWater, icon = 8, item = 88},
    [27] = {text = text.summons, icon = 9, item = 66},
    [28] = {text = text.block, icon = 9, item = 34},
    [29] = {text = text.slow, icon = 9, item = 54},
    [30] = {text = text.haste, icon = 9, item = 53},
    [31] = {text = text.blessed, icon = 9, item = 41},
    [32] = {text = text.bloodlust, icon = 9, item = 43},
    [33] = {text = text.stoneSkin, icon = 9, item = 46},
    [34] = {text = text.extraCast, icon = 33, item = 0},
    [35] = {text = text.artifactPower, icon = 33, item = 0},
    [36] = {text = text.manaDamage, icon = 34, item = 0},
    [37] = {text = text.repeatFire, icon = 20, item = 47},
    [38] = {text = text.repeatWater, icon = 20, item = 53},
    [39] = {text = text.repeatEarth, icon = 20, item = 56},
    [40] = {text = text.repeatAir, icon = 20, item = 50},
    [41] = {text = text.extraCasts, icon = 33, item = 0},
    [42] = {text = text.power, icon = 33, item = 0},
    [43] = {text = text.schools, icon = 33, item = 0},
    [44] = {text = text.startingMana, icon = 34, item = 0},
    [45] = {text = text.level, icon = 33, item = 0},
    [46] = {text = text.strength, icon = 33, item = 0},
}

-- The week that runs, 0 for an ordinary one.
local current = State.game("advanced_classes.week")

local function forecast(e: E.Turn, r: E.TurnResult)
    if e.phase ~= "begin" or e.subject ~= "summary" or not e.first or e.day <= 1 or e.weekday ~= 1 then
        return
    end
    if e.step == 0 then
        local week = G.roll(0, 46)
        if week == 41 or (week >= 11 and week <= 21 and week % 2 == 1) then
            week = G.roll(week, week + 1)
        end
        -- The published calendar excludes free schools, double summons and counterspell.
        if week == 27 then week = 44 end
        if (week >= 23 and week <= 26) or week == 28 or week == 43 then week = 0 end
        r.forecast.write = true
        r.forecast.week = week
        current:set(week)
        if e.interactive then r.step = 1 end
    elseif e.step == 1 and e.interactive and e.reply == 1 then
        local week = weeks[e.magicWeek]
        r.prompt.kind = "notice"
        r.prompt.count = 1
        r.prompt.pictures[0].kind = week.icon
        r.prompt.pictures[0].number = week.item
        r.prompt.text = week.text()
    end
end

return table.freeze({weeks = weeks, current = current, forecast = forecast})
