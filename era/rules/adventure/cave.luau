--!strict
local G = require("../api/game")
type Passage = "fork" | "basilisks" | "graves"
type Treasure = "hidden" | "taken"

-- The party may back out or lose and try the same guards again. Treasure
-- belongs to the accepted battle, never to the request to enter a room.
local function challenge(q: G.Use<Passage>): G.Step<nil, G.Fight>
    return {effects={{op="fight", id=q.choice}}}
end

local function basiliskPrize(r: G.Result, treasure: Treasure): G.Step<Treasure, G.Award>?
    if r.outcome ~= "win" or treasure == "taken" then return nil end
    return {save="taken", effects={{op="resource", id="gold", delta=7000}, {op="resource", id="mercury", delta=5}}}
end

local function cryptPrize(r: G.Result, treasure: Treasure): G.Step<Treasure, G.Award>?
    if r.outcome ~= "win" or treasure == "taken" then return nil end
    return {save="taken", effects={{op="resource", id="gold", delta=3000}, {op="resource", id="crystal", delta=5}}}
end

local rooms: G.Rule<nil, Passage> = {initial=nil, use=challenge}
local den: G.Rule<Treasure> = {initial="hidden", result=basiliskPrize}
local crypt: G.Rule<Treasure> = {initial="hidden", result=cryptPrize}
return table.freeze({rooms=rooms, den=den, crypt=crypt})
