--!strict
-- What a career keeps about a hero, under the names of its saved fields.
-- A rule that needs a hero's training requires this module.
local State = require("../api/state")
local W = require("../api/world")

export type Row = {State.Saved<W.Hero>}

-- Numbered fields, such as "careers.machine.0" to "careers.machine.23".
local function row(name: string, count: number): Row
    local fields: Row = {}
    for i = 0, count - 1 do fields[i] = State.hero(name .. "." .. tostring(i)) end
    return table.freeze(fields)
end

return table.freeze({
    -- Rank 0 to 3 of each improvement a hero has given to the war machines.
    machine = row("careers.machine", 24),
    -- The last day two heroes shared mana, kept by the one with the lower number.
    shared = row("careers.shared", 156),
})
