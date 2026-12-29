--!strict
local E = require("../api/events")
local words = require("../api/text").custom_alliances

local colors = {words.red(), words.blue(), words.tan(), words.green(),
    words.orange(), words.purple(), words.teal(), words.pink()}

local function arrange(e: E.Alliances, r: E.AlliancesResult)
    local free = 0
    for i = 0, #e.active - 1 do
        r.teams[i] = if e.active[i] then e.teams[i] else -1
        if e.active[i] and r.teams[i] < 0 then free += 1 end
    end
    if e.step == "start" then
        if free < 2 then return end
        r.ask, r.title = "one", words.arrange()
        r.options[0], r.options[1] = words.keep(), words.freeForAll()
        for i = 2, free - 1 do
            r.options[i] = words.form({count = i})
        end
        return
    end
    if e.step ~= "team" or e.answer == 0 then return end
    if e.round == 0 then
        r.total = if e.answer == 1 then free else e.answer
        r.left = r.total
    else
        r.total, r.left = e.total, e.left
        local chosen: {number} = {}
        for i = 0, #e.active - 1 do
            if e.active[i] and r.teams[i] < 0 and bit32.extract(e.answer, i) == 1 then
                table.insert(chosen, i)
            end
        end
        if #chosen > 0 and free - #chosen >= r.left - 1 then
            for _, seat in ipairs(chosen) do r.teams[seat] = r.total - r.left end
            free -= #chosen
            r.left -= 1
        end
    end

    -- Leave a player for every remaining team. The last team and a set
    -- of singletons have no more decisions to make.
    if r.left > 1 and free > r.left then
        r.ask = "some"
        r.round = r.total - r.left + 1
        r.title = words.chooseMembers({limit = free - r.left + 1, team = r.round})
        for i = 0, #e.active - 1 do
            if e.active[i] and r.teams[i] < 0 then
                local option = {color = colors[i + 1]}
                r.options[i] = if e.human[i] then words.human(option) else words.computer(option)
            end
        end
        return
    end

    local nextTeam = r.total - r.left
    for i = 0, #e.active - 1 do
        if e.active[i] and r.teams[i] < 0 then
            r.teams[i] = nextTeam
            if r.left > 1 then nextTeam += 1 end
        end
    end
    local summary = ""
    for team = 0, r.total - 1 do
        local members: {string} = {}
        for i = 0, #e.active - 1 do
            if e.active[i] and r.teams[i] == team then
                local color = colors[i + 1]
                table.insert(members, if e.human[i] then words.human({color = color}) else color)
            end
        end
        summary ..= words.team({number = team + 1}) .. "   " .. table.concat(members, ", ") .. "\n"
    end
    r.ask, r.title = "confirm", words.confirm({teams = summary})
end

return table.freeze({arrange = arrange})
