--!strict
local E = require("./events")

export type Action = (E.TurnActor, E.TurnActorResult) -> ()
export type Pass = {
    read run: Action,
    read each: ("hero" | "town")?,
    read weekday: number?,
    read when: ((E.Turn) -> boolean)?,
}
export type Plan = {
    read time: ("day" | "firstPlayer" | "player")?,
    read fromDay: number?,
    read passes: {Pass},
}

-- One schedule belongs to one feature. It can describe several plans at
-- different priorities. Registration order is private to this module and
-- gets rebuilt identically for the opening call and the actor callbacks.
local function schedule()
    local actions: {Action} = {}

    local function bind(run: Action, towns: boolean)
        table.insert(actions, run)
        local token = #actions
        return function(r: E.TurnResult)
            local batch = r.actors
            assert(batch.count < #batch.passes, "too many passes in one turn request")
            r.walk = "actors"
            local pass = batch.passes[batch.count]
            pass.token = token
            pass.towns = towns
            batch.count += 1
        end
    end

    local function plan(def: Plan)
        local add: {(E.TurnResult) -> ()} = {}
        for i, pass in ipairs(def.passes) do
            add[i] = bind(pass.run, pass.each == "town")
        end
        local time = def.time or "player"
        return function(e: E.Turn, r: E.TurnResult)
            if e.subject ~= "summary" or e.afterActors or e.step ~= 0 or e.day < (def.fromDay or 1) then return end
            if time == "day" then
                if e.phase ~= "day" then return end
            elseif e.phase ~= "begin" or (time == "firstPlayer" and not e.first) then
                return
            end
            for i, pass in ipairs(def.passes) do
                if pass.weekday and pass.weekday ~= e.weekday then continue end
                local when = pass.when
                if not when or when(e) then add[i](r) end
            end
            if r.actors.count > 0 and time ~= "player" then r.actors.scope = "all" end
        end
    end

    local function apply(e: E.TurnActor, r: E.TurnActorResult)
        local run = actions[e.token]
        assert(run, "unknown scheduled action")
        run(e, r)
    end

    return table.freeze({
        plan = plan, apply = apply,
        heroes = function(run: Action) return bind(run, false) end,
        towns = function(run: Action) return bind(run, true) end,
    })
end

local function reinforce(e: E.TurnActor, r: E.TurnActorResult, slot: number, amount: number)
    local stack = e.army[slot]
    if stack.count <= 0 or amount <= 0 then return end
    r.action = "supply"
    r.troops[slot] = math.min(r.troops[slot] + amount, 2147483647 - stack.count)
end

-- Merge into an existing stack before asking for the first free slot.
local function join(e: E.TurnActor, r: E.TurnActorResult, unit: number, count: number): boolean
    if count <= 0 then return false end
    local empty = -1
    for i = 0, #e.army - 1 do
        local group = e.army[i]
        if group.count > 0 and group.unit == unit then
            if count > 2147483647 - group.count - r.troops[i] then return false end
            reinforce(e, r, i, count)
            return true
        end
        if group.count == 0 and empty < 0 then empty = i end
    end
    if empty < 0 or r.join.count > 0 then return false end
    r.action = "supply"
    r.slot = empty
    r.join.unit = unit
    r.join.count = count
    return true
end

return table.freeze({schedule = schedule, join = join, reinforce = reinforce})
