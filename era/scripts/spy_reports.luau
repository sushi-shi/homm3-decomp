--!strict
--@library
-- Reports use only the authorized pages of this mission. Every row and
-- every placeholder starts empty, including missing spells at each level.
local api = require("./api")
local box = require("./box")
local say = require("./text_wog_20").say
local notice = require("./text").bind({
    ["wog.58.hiddenTreasury"] = "Your spy could not learn what the enemy has in the treasury.",
})

local function inventory(header: number, names: { read [number]: string }, count: number): string
    local items: {string} = {}
    for i = 0, count - 1 do
        if names[i] ~= "" then table.insert(items, names[i]) end
    end
    local list = if #items == 0 then say("wog.none") else table.concat(items, say("wog.comma"))
    return say(header) .. "\n" .. list .. say("wog.period")
end

local function guild(p: api.TownSurvey): string
    local lines = {say(158065)}
    local extra = if p.library then 1 else 0
    for level = 0, p.guild - 1 do
        local values: {[string]: string | number} = {}
        for slot = 0, 4 - level + extra do
            local spell = p.spells[level * 6 + slot]
            values["Z" .. (slot + 2)] = if spell == "" then say("wog.none") else spell
        end
        table.insert(lines, say(158075 + 2 * level + extra, values))
    end
    return table.concat(lines, "\n")
end

local function page(e: api.HeroAssignment, r: api.HeroAssignmentResult)
    local p = e.survey
    local v = p.values
    if p.kind == "treasury" then
        if p.revealed then
            local values: {[string]: string | number} = {}
            for i = 0, 7 do values["V" .. (2200 + i)] = v[i] end
            r.box.text = say(158063, values)
        else
            r.box.text = notice("wog.58.hiddenTreasury")
        end
    elseif p.kind == "building" then
        local b = p.building
        if b == 20 or b == 27 or b == 28 or b == 29 then return end
        r.box.text = say(158064, {Z775=e.name})
        box.picture(r.box, 0, 22 + e.town, b)
    elseif p.kind == "guild" then
        r.box.text = guild(p)
    elseif p.kind == "garrison" or p.kind == "visitor" then
        r.box.text = say(if p.kind == "garrison" then 158066 else 158069, {
            Z775=p.name, Vl=v[0], Vm=v[1], Vn=v[2], Vo=v[3], Vp=v[4],
        })
        r.follow[0] = inventory(158067, p.skills, 28)
        r.follow[1] = inventory(158068, p.items, 19)
    else
        return
    end
    r.box.kind = "message"
end

local function receipt(e: api.HeroAssignment, r: api.HeroAssignmentResult)
    local result, target = r.outcome, e.target
    if result.note == 0 then return end
    r.box.kind = "message"
    r.box.text = say(result.note, {
        Y3 = if target.action == "garrison" then result.left else result.amount,
        Y4 = target.index + 1,
    })
    if result.note == 158053 then
        box.picture(r.box, 0, target.index, result.amount)
    elseif result.note == 158057 then
        box.picture(r.box, 0, 21, target.units[result.slot])
    elseif result.note == 158061 then
        box.picture(r.box, 0, 22 + target.town, result.demolish)
    elseif result.note == 158087 then
        box.picture(r.box, 0, 8, 1)
        box.picture(r.box, 1, 9, target.spell)
    end
end

return { page = page, receipt = receipt }
