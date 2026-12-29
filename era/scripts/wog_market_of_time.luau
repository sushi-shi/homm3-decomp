--!strict
--@script 69
--@option 109
-- WoG 109. The Market of Time takes 2000 gold and 500 movement for a skill.
local api = require("./api")
local scan = require("./site_scan")
local actions = require("./visit_actions")
local box = require("./box")
local ids = require("./ids")
local say = require("./text_wog_69").say
local object = ids.object
local price, moves, perPage = 2000, 500, 8
local skillIcon = 20

local function register(e: api.Landmark, r: api.LandmarkResult)
    if e.id == 51 then r.name = say("wog.109.objName") end
end

-- Before WoGification, one object in ten of these kinds becomes a market. This
-- needs WoG 195 but not its frequency, and no object of a kind is spared.
local function replace(e: api.MapSite, r: api.MapSiteResult)
    if api.profile.wogify ~= nil and (e.object == object.marlettoTower or e.object == object.rallyFlag or
        e.object == object.creatureBank and (e.subtype == 2 or e.subtype == 3)) and
        api.draw(0, 9) == 0 then
        r.action = "market"
    end
end

-- With WoG 193 only the one of the three machine skills that stands for them.
local function known(e: api.Visit): {number}
    local list: {number} = {}
    for skill = 0, 27 do
        local machine = skill == ids.skill.ballistics or skill == ids.skill.artillery or skill == ids.skill.firstAid
        if e.mastery[skill] > 0 and not (machine and e.warfare > 0 and skill ~= e.warfare) then
            table.insert(list, skill)
        end
    end
    return list
end

-- Phases: 0 the welcome, 1 the checks and the first page, 10 and up the page
-- that was open, 100 and up the skill whose question was open.
local function visit(e: api.Visit, r: api.VisitResult)
    if not e.human then r.reply = "refuse"; return end
    if e.phase == 0 then
        r.action, r.phase, r.prompt = "again", 1, say("wog.109.title", {gold = price})
        return
    end
    local list = known(e)
    if e.phase >= 100 then
        local skill = e.phase - 100
        if e.choice == 0 then r.reply = "cancel"; return end
        if actions.selected(e) ~= skill or not table.find(list, skill) then r.reply = "refuse"; return end
        if e.movement < moves then r.reply, r.prompt = "refuse", say("wog.109.noMoves"); return end
        -- The original asks first and looks into the purse afterwards.
        if e.wallet.resources[6] < price then r.reply, r.prompt = "refuse", say("wog.109.noMoney"); return end
        r.skill, r.rank = skill, 0
        r.payment.change[6], r.movement = -price, e.movement - moves
        return
    end
    local open = e.phase - 10
    if open >= 0 and e.choice >= 0 then
        local skill = actions.selected(e)
        if not table.find(list, skill) then r.reply = "refuse"; return end
        r.action, r.phase, r.prompt = "ask", 100 + skill, say("wog.109.forget", {gold = price})
        r.pictures[0].kind, r.pictures[0].id = skillIcon, skill * 3 + e.mastery[skill] + 2
        return
    end
    if open < 0 then
        if e.movement < moves then r.prompt = say("wog.109.noMoves"); return end
        if #list == 0 then r.prompt = say("wog.109.noSkills", {name = e.heroName}); return end
    end
    -- Cancel leads to the next eight skills, at most twice.
    local page = math.max(open + 1, 0)
    if page > 2 or page > 0 and #list <= page * perPage then r.reply = "cancel"; return end
    r.action, r.phase = "box", 10 + page
    box.pick(r.box, say("wog.109.choice"))
    for i = 0, perPage - 1 do
        local skill = list[page * perPage + i + 1]
        if skill then
            actions.picture(r, i, skillIcon, skill * 3 + e.mastery[skill] + 2, skill)
        end
    end
end
return {
    onLandmark=register,
    onMapScan=scan.only("replace", {object.marlettoTower, object.rallyFlag, object.creatureBank}),
    onMapSite=replace,
    onVisit=actions.site(51, visit),
}
