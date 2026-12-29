--!strict
--@script 53
--@option everywhere 182 -advanced_classes -secondary_skills_scrolling
-- WoG 182. A click on the experience of a hero shows the skills that have no place on the screen.
-- With Shift the shown skills move on by one place, with Ctrl every hidden skill is offered one.
local api = require("./api")
local say = require("./text_wog_53").say
local war = {10, 20, 27}

local function picture(skill: number, level: number): number
    return (skill+1)*3 + level - 1
end

local function hidden(e: api.HiddenSkill, skill: number): boolean
    return e.level[skill] > 0 and e.order[skill] == 0
end

local function list(e: api.HiddenSkill, r: api.HiddenSkillResult)
    local all: {number} = {}
    for skill = 0, 27 do
        if hidden(e, skill) then table.insert(all, picture(skill, e.level[skill])) end
    end
    local title = say(125022, {Z3 = e.hero})
    if #all == 0 then
        r.text = say(125027, {Z1 = title})
        return
    end
    local pages = (#all+7)//8
    r.text = if pages == 1 then title else say(125023+e.step, {Z1 = title, ["Y-29"] = pages})
    r.more = e.step+1 < pages
    for i = 0, 7 do r.pictures[i] = all[e.step*8+i+1] or -1 end
end

-- Lines 1118-1145: the first eight are taken away and given again behind the others, the last
-- of them first. Others are only on the screen with the mod 10SSkills.
local function rotate(e: api.HiddenSkill, r: api.HiddenSkillResult)
    local first = math.min(e.count, 8)
    for skill = 0, 27 do
        local place = e.order[skill]
        if place > first then r.order[skill] = place - first
        elseif place > 0 then r.order[skill] = e.count - first + place%first + 1 end
    end
end

local function swap(e: api.HiddenSkill, r: api.HiddenSkillResult)
    r.text = say(125021)
    local skill = e.step
    if not hidden(e, skill) or e.slot > 8 then return end
    -- A second skill of war machines stays hidden while one of them is shown.
    if api.profile.wog_warfare ~= nil and table.find(war, skill) then
        for _, other in war do
            if e.level[other] > 0 and e.order[other] > 0 then return end
        end
    end
    r.found = true
    local place = if e.count == 0 or e.count >= 8 then e.slot else e.count+1
    for other = 0, 27 do
        if e.level[other] > 0 and e.order[other] == place then r.other = other end
    end
    r.pictures[0] = picture(skill, e.level[skill])
    if r.other >= 0 then
        r.pictures[1] = picture(r.other, e.level[r.other])
        r.text = say(125028, {["Z-1"] = e.names[skill], ["Z-2"] = e.names[r.other]})
    else
        r.text = say(125029, {["Z-1"] = e.names[skill], Y9 = place})
    end
end

local function click(e: api.HiddenSkill, r: api.HiddenSkillResult)
    if e.click == "list" then list(e, r) elseif e.click == "rotate" then rotate(e, r) else swap(e, r) end
end

return { onHiddenSkill = click }
