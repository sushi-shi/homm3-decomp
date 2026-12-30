--!strict
-- What a career keeps about a hero, under the names of its saved fields.
-- A rule that needs a hero's training requires this module.
local State = require("../api/state")
local W = require("../api/world")
local G = require("../api/game")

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

local officer, credits = State.hero("careers.officer"), State.hero("careers.credits")
-- The class an Ancient had before, a second passive as a bit for each
-- faction, the spell it chose from 1 and the spells it bought.
local former, second = State.hero("careers.formerOfficer"), State.hero("careers.secondPassive")
local officerSpell, officerBook = State.hero("careers.officerSpell"), row("careers.officerBook", 70)
-- The percentages an Ancient has added to its eight traits, and their sum.
local ancient, ancientTotal = row("careers.ancient", 8), State.hero("careers.ancientTotal")
-- The battles this hero won with each artifact of a Commander.
local gearWins = row("careers.gearWins", 10)
-- Opals of Magic strengthen the spell and the passive of an officer.
local opals = State.hero("careers.opals")

-- One number of a hero under a name of its own, for fields that few rules
-- ask for.
local function one(name: string): State.Saved<W.Hero>
    return State.hero("careers." .. name)
end

-- What a hero has practised with a spell and the rank that practice brought.
local function practice(spell: number): State.Saved<W.Hero> return one("practice." .. tostring(spell)) end
local function mastery(spell: number): State.Saved<W.Hero> return one("mastery." .. tostring(spell)) end

-- What the Prospectors of a player have found of a resource.
local function goods(resource: number): State.Saved<W.Player>
    return State.player("careers.goods." .. tostring(resource))
end

-- A new Commander has neither the class nor the training of the last one.
local function dismissOfficer(hero: W.Hero)
    for _, field in ipairs({officer, credits, former, second, officerSpell, ancientTotal, opals}) do field:set(hero, 0) end
    for i = 0, 7 do ancient[i]:set(hero, 0) end
    for i = 0, 69 do officerBook[i]:set(hero, 0) end
end

-- The spell of the old faction was free. One that was bought stays.
local function changeFaction(hero: W.Hero)
    local spell = officerSpell:get(hero)
    if spell > 0 and G.enabled("advanced_classes") and not officerBook[spell - 1]:on(hero) then
        officerSpell:set(hero, 0)
    end
end

return table.freeze({
    officer = officer, credits = credits, former = former, second = second, officerSpell = officerSpell,
    officerBook = officerBook, ancient = ancient, ancientTotal = ancientTotal, opals = opals, gearWins = gearWins,
    dismissOfficer = dismissOfficer, changeFaction = changeFaction,
    -- 1 Master or 2 Grandmaster of each secondary skill, once it is Expert.
    rank = lasting("careers.rank", 28),
    -- The tracks the hero chose: 1 Warrior, 2 Mage, 4 Adventurer or two of them.
    path = State.hero("careers.path"),
    -- What the hero raises by choice, 0 for the usual creature.
    undead = State.hero("careers.undead"),
    -- Rank 0 to 3 of each improvement a hero has given to the war machines.
    machine = row("careers.machine", 24),
    -- The machines that the hero brought into a battle and that the crew looks
    -- after, a bit for the Ballista, the Ammo Cart and the First Aid Tent.
    brought = State.hero("careers.broughtMachines"),
    -- What a scout has learned, in percent: spell strength, spell damage, the
    -- chance and the damage of critical spells, the same two of critical blows.
    discoveries = row("careers.discoveries", 6),
    one = one, practice = practice, mastery = mastery, goods = goods,
    -- Lessons of machine care and of resistance that are not improvements.
    service = one("service"), resistance = one("resistance"),
    -- The battles won in complete sets of a Warrior, a Mage and an Adventurer.
    setVictories = row("careers.setVictories", 3),
    -- What an Arrow of the Magi and three Rings of the Magi have learned.
    arrowWins = one("arrowWins"), ringWins = one("ringWins"),
    -- One step in so many brings a find, and the gold of all finds.
    scoutLimit = State.hero("careers.scoutLimit"),
    scoutingGold = State.hero("careers.scoutingGold"),
    -- The last day two heroes shared mana, kept by the one with the lower number.
    shared = row("careers.shared", 156),
})
