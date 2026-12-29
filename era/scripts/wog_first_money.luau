--!strict
--@script 38
--@option 40
-- WoG Scripts 40. Applied once after starting bonuses and handicaps.
local api = require("./api")

local function firstMoney(event: api.NewGame, result: api.NewGameResult)
    -- OW:R writes all eight colors, including the unused player records that
    -- are still carried in the saved game.
    for id in event.players do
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

return { onNewGame = firstMoney }
