--!strict
local G = require("../api/game")

export type Catch = "oddity" | "beast" | "chest" | "tunnel"
export type Well = {read month: number, read deck: {read [number]: Catch}, read pending: "none" | Catch}
export type Choice = "cast" | "explore" | Catch
type Offer = G.Step<Well, G.World | G.Fight>

-- Each well has its own monthly deck. Only generated worlds have tunnels.
-- Casting pays the movement. Taking the catch is a separate command.
local function cast(w: Well, month: number, movement: number, generated: boolean): G.Draw<Offer>?
    if movement <= 0 or (w.month == month and w.pending ~= "none") then return nil end
    local deck: {read [number]: Catch} = if month == w.month then w.deck
        elseif generated then {"oddity", "beast", "chest", "tunnel"} else {"oddity", "beast", "chest"}
    if #deck == 0 then return nil end
    local cost: G.Pool = {op = "pool", id = "movement", delta = -math.min(5000, movement)}
    local draw: {G.Weighted<Offer>} = {}
    for i = 1, #deck do
        local rest: {Catch} = {}
        for j = 1, #deck do
            if j ~= i then rest[#rest + 1] = deck[j] end
        end
        draw[i] = {weight = 1, value = {
            save = {month = month, deck = rest, pending = deck[i]},
            effects = {cost},
        }}
    end
    return {draw = draw}
end

local function clear(w: Well): Well
    return {month = w.month, deck = w.deck, pending = "none"}
end

local function fish(q: G.Use<Choice>, w: Well): G.Plan<Well, G.World | G.Fight>?
    local month = (q.day - 1) // 28 + 1
    if (q.choice == "cast" or q.choice == "explore") and q.hero then
        return cast(w, month, q.hero.movement, q.choice == "explore")
    end
    if month ~= w.month or w.pending ~= q.choice then return nil end
    if q.choice == "beast" then
        local battle: Offer = {effects = {{op = "fight", id = "undertow"}}}
        return battle
    end
    local collected: Offer = {save = clear(w)}
    return collected
end

local function settle(r: G.Result, w: Well): G.Step<Well, G.Award>?
    if w.pending ~= "beast" then return nil end
    if r.outcome ~= "win" then return {save = clear(w)} end
    return {save = clear(w), effects = {{op="resource", id="gold", delta=1200}}}
end

local well: G.Rule<Well, Choice> = {initial={month=0, deck={}, pending="none"}, use=fish, result=settle}
return well
