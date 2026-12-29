--!strict
--@option 794
-- ERA Scripts 794 by Archer30 and Algor. Before the first day a window asks who
-- sees the whole map. The people are marked, and the computer players can be
-- marked too.
local api = require("./api")
local say = require("./text_es794").say

local function ask(e: api.NewGame, r: api.NewGameResult)
    r.title = say("es.794.title")
    for id, player in e.players do
        if not player.occupied then continue end
        r.rows[id] = say("es.794.opt", {player = e.names[id], colour = e.colors[id]})
        r.reveal[id] = player.human
    end
end

return { onNewGame = ask }
