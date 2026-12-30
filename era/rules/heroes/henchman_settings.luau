--!strict
-- How Henchmen grow on this map, chosen by the player. Nothing changes until
-- the row that applies the choice.
local C = require("../api/catalog")
local E = require("../api/events")
local G = require("../api/game")
local T = require("../api/text")
local W = require("../api/world")
local Ranks = require("../battle/stack_ranks")
local Henchmen = require("./henchmen")
local game, ui = W.game, W.ui
local rate, yes, no = Henchmen.rate, C.flag.yes, C.flag.no

-- The rows of the window. The first six are numbers and the same as in
-- `Henchmen.rate`. Then come the ranks, which are none, with banners that
-- have to be found, or with a banner for everybody, and the places where a
-- fallen Henchman comes back.
export type Row = number
local row = table.freeze({
    victory = 1, random = 2, share = 3, level = 4, day = 5, computer = 6, ranks = 7, places = 8, apply = 9, cancel = 10,
})

local function edit()
    local text, rates = T.henchman_settings, Henchmen.rates()
    local values: {[Henchmen.Rate]: number} = {
        rates.victory, rates.random, rates.share, rates.level, rates.day, rates.computer,
        if rates.ranks then yes else no, if rates.free then yes else no, if rates.anywhere then yes else no,
    }
    local labels = {text.victory(), text.random(), text.share(), text.perLevel(), text.perDay(), text.computer()}
    local marked: Row? = row.apply
    while true do
        local rows: {string} = {}
        for i: Row, label in ipairs(labels) do
            table.insert(rows, label .. "    " .. tostring(values[i])
                .. (if i == row.share or i == row.computer then "%" else ""))
        end
        table.insert(rows, if values[rate.ranks] == no then text.ranksOff()
            elseif values[rate.free] == yes then text.freeBanners() else text.earnedBanners())
        table.insert(rows, if values[rate.anywhere] == yes then text.anywhere() else text.inTown())
        table.insert(rows, text.apply())
        table.insert(rows, text.cancel())
        marked = ui:radio(text.title(), rows, marked or row.apply)
        if not marked or marked == row.cancel then return end
        if marked == row.apply then
            Henchmen.setRates(values)
            return
        elseif marked == row.places then
            values[rate.anywhere] = 1 - values[rate.anywhere]
        elseif marked == row.ranks then
            if not Ranks.lasting() then
                ui:message(text.needRanks())
            elseif values[rate.ranks] == no then
                values[rate.ranks], values[rate.free] = yes, no
            elseif values[rate.free] == no then
                values[rate.free] = yes
            else
                values[rate.ranks], values[rate.free] = no, no
            end
        else
            local limit = Henchmen.limits[marked]
            local line = ui:input(text.enter({limit = limit}), labels[marked], 63)
            local number = if line then tonumber(line) else nil
            if number then values[marked] = math.clamp((math.modf(number)), 0, limit) end
        end
    end
end

-- The last question before a new map begins.
local function ask(_: E.SetupReady, _r: E.SetupReadyResult)
    if G.enabled("henchman_settings") and not game.network then edit() end
end

-- Heroes of the last map of a campaign come with what they had there.
local function arrive(_: E.SetupReady, _r: E.SetupReadyResult)
    for _, hero in ipairs(game.heroes) do Henchmen.trim(hero) end
end

return table.freeze({edit = edit, ask = ask, arrive = arrive})
