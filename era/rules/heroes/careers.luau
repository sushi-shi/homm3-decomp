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

local function lasting(name: string, count: number): Row
    local fields: Row = {}
    for i = 0, count - 1 do fields[i] = State.career(name .. "." .. tostring(i)) end
    return table.freeze(fields)
end

return table.freeze({
    -- 1 Master or 2 Grandmaster of each secondary skill, once it is Expert.
    rank = lasting("careers.rank", 28),
    -- The tracks the hero chose: 1 Warrior, 2 Mage, 4 Adventurer or two of them.
    path = State.hero("careers.path"),
    -- The class of the hero's officer and the credits it has earned.
    officer = State.hero("careers.officer"),
    credits = State.hero("careers.credits"),
    -- The hero's Commander: 0 never hired, 1 dismissed, 2 alive, 3 dead, and
    -- one bit for each talent.
    commanderStatus = State.career("commander.status"),
    commanderAbilities = State.career("commander.abilities"),
    -- Rank 0 to 3 of each improvement a hero has given to the war machines.
    machine = row("careers.machine", 24),
    -- What a scout has learned, in percent: spell strength, spell damage, the
    -- chance and the damage of critical spells, the same two of critical blows.
    discoveries = row("careers.discoveries", 6),
    -- One step in so many brings a find, and the gold of all finds.
    scoutLimit = State.hero("careers.scoutLimit"),
    scoutingGold = State.hero("careers.scoutingGold"),
    -- The last day two heroes shared mana, kept by the one with the lower number.
    shared = row("careers.shared", 156),
})
