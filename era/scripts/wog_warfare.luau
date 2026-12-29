--!strict
--@script 14
--@option 193
-- WoG 193. Ballistics, Artillery and First Aid share one level and one skill slot.
local api = require("./api")
local say = require("./text_wog_14").say
local s = require("./ids").skill
local skills = {s.ballistics, s.artillery, s.firstAid}
local profile = api.profile :: {[string]: number?}

local function group(e: api.Warfare, r: api.WarfareResult)
    local level = math.max(e.mastery[0], e.mastery[1], e.mastery[2])
    local icon = if e.current > 0 then e.current else s.artillery
    if e.change == "set" then
        -- Line 832 sets the icon only when w48 was empty. A new hero may
        -- still have a choice remembered from before the reset.
        if e.current == 0 then icon = e.skill end
        level = e.level
    elseif e.change == "cycle" then
        icon = skills[(table.find(skills, icon) or 1) % 3 + 1]
    elseif e.change == "choose" then
        icon = e.skill
    elseif e.change == "initialize" then
        icon = s.artillery
    end
    r.level = level
    r.representative = if level > 0 then icon else -1
end

local function offer(e: api.HeroLevel, r: api.HeroLevelResult)
    if e.phase ~= "enter" then return end
    local rank = math.max(e.ranks[s.ballistics], e.ranks[s.artillery], e.ranks[s.firstAid])
    r.action = "warfare"
    r.representative = if rank == 0 then skills[api.draw(0, 2)+1]
        elseif e.representative > 0 then e.representative else s.artillery
end

-- A yellow name marks a skill that another option improves.
local machines = profile.wog_war_machines_1 ~= nil or profile.wog_war_machines_2 ~= nil
local names: {[number]: string} = {}
local function name(skill: number, key: string, better: boolean)
    names[skill] = if better then "{" .. say(key) .. "}" else say(key)
end
name(s.ballistics, "164039", machines)
name(s.artillery, "164040", profile.wog_artillery ~= nil)
name(s.firstAid, "164041", profile.wog_war_machines_1 ~= nil or profile.wog_first_aid ~= nil
    or profile.wog_field_hospital ~= nil)

local function description(e: api.Description, r: api.DescriptionResult)
    if e.kind == "skill" and e.rank == 0 and names[e.id] then r.text = names[e.id] end
end

local function explain(_: api.WarfareText, r: api.WarfareTextResult)
    r.text = say(if (profile.wog_skill_text or 0) ~= 0 then "164045" else "164046")
end

return {onHeroLevel=api.at(560, offer),onWarfare=group, onDescription=description, onWarfareText=explain}
