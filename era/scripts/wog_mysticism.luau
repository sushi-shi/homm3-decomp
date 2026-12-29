--!strict
--@script 43
--@option 35
-- WoG 35. Forecasts are available with Week of Monsters enabled.
local api = require("./api")
local calendar = require("./calendar")
local maxGuild = require("./adventure_spells").maximum
local say = require("./text_wog_43").say

-- Runs before the hero's normal recovery of 1 + rank.
local function replenish(e: api.ManaRecovery, r: api.ManaRecoveryResult)
    -- ERA Scripts 787 replaces the normal refill, including this adjustment.
    if (e.phase ~= "before" and e.phase ~= "rules") or api.profile.es_mana_recovery ~= nil then return end
    r.mode = "adjust"
    local rank = e.mysticism
    if e.phase ~= "before" or rank == 0 or e.maximum <= 0 or e.mana >= e.maximum then return end
    local extra = e.maximum*rank//20-1-rank
    if e.specialist then extra += e.maximum*e.level//200 end
    if not e.human then extra *= 2 end
    r.mana = math.clamp(e.mana+extra,1,e.maximum)
end

local function command(event: api.ScreenCommand, r: api.ScreenCommandResult)
    if event.device ~= "right" or not event.down then return end
    local enemy = event.screen == "adventure" and event.role == "enemyHero"
    local guild = event.screen == "town" and event.role == "guild"
    if not enemy and not guild then return end
    local e = event.sight
    local sex = if e.female then "1" else "0"
    local who,whose = say("wog.who"..sex),say("wog.whose"..sex)
    if guild then
        local maximum = maxGuild(e.town)
        if e.rank < 2 or e.guild < 1 or e.guild >= maximum or e.mana < 0 then return end
        r.inspect.movement,r.inspect.mana,r.inspect.levels = true,e.mana,maximum
        r.notice = say("wog.35.mageGuild.question",
            {heroName=e.hero,townName=e.subject,who=who,whose=whose,whom=say("wog.whom"..sex)})
    else
        if e.rank < 3 or e.mana < 5 or e.dist2 >= (e.radius+1)^2 then return end
        r.inspect.mana = 5
        r.notice = say("wog.35.distanceView",{heroName=e.hero,targetHeroName=e.subject,who0=who,whose0=whose,
            whose1=say(if e.subjectFemale then "wog.whose1" else "wog.whose0"),cost=5})
    end
    r.action = "inspect"
end

-- Pick the first seer in the owner's roster without touching either stream.
-- A report draws its monster from the map stream, then its two phrases apart.
local function forecast(e: api.CalendarPlan, r: api.CalendarPlanResult)
    if e.phase == "seer" then
        if e.weekday ~= 2 then return end
        r.reader = -1
        for slot = 0,7 do
            if e.ranks[slot] > 0 then r.reader = slot+1; return end
        end
        return
    end
    if e.phase ~= "sample" then return end
    calendar.sample(e,r)
    local story = e.story
    if not story.requested then return end
    local sex = if story.female then "1" else "0"
    local way = "wog.35.method."..api.drawApart(0,4)
    local method = say(way,{kind=say("wog.35.kind."..api.drawApart(0,32)),monName=api.name("unit",r.subtype),
        who=say("wog.who"..sex),whose=say("wog.whose"..sex)})
    r.message = if story.forecast ~= ""
        then say("wog.35.prediction",{method=method,heroName=story.hero,whom=say("wog.whom"..sex),
            nextWeekName=story.forecast})
        else say("wog.35.mageGuild.answer",{method=method,heroName=story.hero})
end

return {onManaRecovery=api.at(43,replenish), onScreenCommand=api.at(430,command),
    onCalendarPlan=forecast}
