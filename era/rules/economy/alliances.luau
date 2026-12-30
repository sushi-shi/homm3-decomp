--!strict
local C = require("../api/catalog")
local E = require("../api/events")
local W = require("../api/world")
local words = require("../api/text").custom_alliances

local colors = {words.red(), words.blue(), words.tan(), words.green(),
    words.orange(), words.purple(), words.teal(), words.pink()}

-- The first rows of the question. More teams follow, one row for each number.
export type Arrangement = number
local arrangement = table.freeze({keep = 1, freeForAll = 2, twoTeams = 3})

-- The team of each color.
type Teams = {[C.Color]: C.Team}

local function label(seat: W.Player): string
    local option = {color = colors[seat.color + 1]}
    return if seat.human then words.human(option) else words.computer(option)
end

-- Ask for the members of one team after the other, as long as there is a
-- choice: a player is left for every team to come. Nothing when the person
-- leaves all boxes empty.
local function choose(seats: {W.Player}, count: number): Teams?
    local teams: Teams = {}
    local free = seats
    local left = count
    while left > 1 and #free > left do
        local rows: {string} = {}
        for _, seat in ipairs(free) do table.insert(rows, label(seat)) end
        local limit = #free - left + 1
        local marked = W.ui:check(words.chooseMembers({limit = limit, team = count - left + 1}), rows)
        if #marked == 0 then return nil end
        if #marked > limit then continue end
        local rest: {W.Player} = {}
        for row, seat in ipairs(free) do
            if table.find(marked, row) then teams[seat.color] = count - left else table.insert(rest, seat) end
        end
        free = rest
        left -= 1
    end
    -- The last team takes everybody left, or each of them is a team.
    local team = count - left
    for _, seat in ipairs(free) do
        teams[seat.color] = team
        if left > 1 then team += 1 end
    end
    return teams
end

local function review(seats: {W.Player}, teams: Teams, count: number): string
    local summary = ""
    for team = 0, count - 1 do
        local members: {string} = {}
        for _, seat in ipairs(seats) do
            if teams[seat.color] == team then
                table.insert(members, if seat.human then label(seat) else colors[seat.color + 1])
            end
        end
        summary ..= words.team({number = team + 1}) .. "   " .. table.concat(members, ", ") .. "\n"
    end
    return words.confirm({teams = summary})
end

local function arrange(_: E.SetupReady, _: E.SetupReadyResult)
    local game, ui = W.game, W.ui
    local seats = game.players
    if #seats < 2 then return end
    local rows = {words.keep(), words.freeForAll()}
    for count = 2, #seats - 1 do table.insert(rows, words.form({count = count})) end
    while true do
        local choice: Arrangement? = ui:pick(words.arrange(), rows)
        if not choice or choice == arrangement.keep then return end
        local count = if choice == arrangement.freeForAll then #seats else choice - 1
        local teams = choose(seats, count)
        if not teams then return end
        local all: {C.Team} = {}
        for color = C.color.first, C.color.last do table.insert(all, teams[color] or C.team.none) end
        if not game:canAlly(all) then
            ui:message(words.conflict())
        elseif ui:ask(review(seats, teams, count)) then
            game:setTeams(all)
            return
        end
    end
end

return table.freeze({arrangement = arrangement, arrange = arrange})
