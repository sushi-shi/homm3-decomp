--!strict
-- WoG Scripts 40. Applied once after starting bonuses and handicaps.
local api = require("./api")

local function firstMoney(event: api.NewGame, result: api.NewGameResult)
    for id, player in event.players do
        if player.occupied then
            local gift = result.bonuses[id]
            gift.wood += 20
            gift.ore += 20
            gift.mercury += 10
            gift.sulfur += 10
            gift.crystal += 10
            gift.gems += 10
            gift.gold += 12000
        end
    end
end

return { onNewGame = firstMoney }
