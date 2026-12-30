--!strict
-- What a career keeps about a hero, under the names of its saved fields.
-- A rule that needs a hero's training requires this module.
local C = require("../api/catalog")
local State = require("../api/state")
local W = require("../api/world")
local G = require("../api/game")
local Basics = require("./career_basics")
local Records = require("./class_records")

export type Row = {State.Saved<W.Hero>}

-- What a hero raises with Necromancy by choice, none for the usual creature.
export type Raised = number
local raised = table.freeze({none = 0, zombie = 1, wight = 2, vampire = 3, lich = 4, blackKnight = 5})

-- How far a secondary skill has come beyond Expert.
export type Promotion = number
local promotion = table.freeze({none = 0, master = 1, grandmaster = 2})

type Officer = State.Saved<W.Hero, Records.Role>
type Upgrades = {[Records.Upgrade]: State.Saved<W.Hero, Records.Grade>}
type Book = {[C.Spell]: State.Saved<W.Hero, C.Flag>}
type Promotions = {[C.Skill]: State.Saved<W.Hero, Promotion>}
type Count = State.Saved<W.Hero, C.Amount>
type Traits = {[Records.Trait]: Count}
type Discoveries = {[Records.Discovery]: Count}
type Victories = {[Basics.Track]: Count}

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

local officer, credits = State.hero("careers.officer") :: Officer, State.hero("careers.credits") :: Count
-- The class an Ancient had before, a second passive as a bit for each
-- faction, the spell it chose from 1 and the spells it bought.
local former, second = State.hero("careers.formerOfficer") :: Officer, State.hero("careers.secondPassive")
local officerSpell, officerBook = State.hero("careers.officerSpell"), row("careers.officerBook", 70) :: Book
-- The percentages an Ancient has added to its eight traits, and their sum.
local ancient, ancientTotal = row("careers.ancient", 8) :: Traits, State.hero("careers.ancientTotal")
-- The battles this hero won with each artifact of a Commander.
local gearWins = row("careers.gearWins", 10) :: {Count}
-- Opals of Magic strengthen the spell and the passive of an officer.
local opals = State.hero("careers.opals")

-- One number of a hero under a name of its own, for fields that few rules
-- ask for.
local function one(name: string): Count
    return State.hero("careers." .. name)
end

-- What a hero has practised with a spell and the rank that practice brought.
local function practice(spell: C.Spell): Count return one("practice." .. tostring(spell)) end
local function mastery(spell: C.Spell): Count return one("mastery." .. tostring(spell)) end

-- What the Prospectors of a player have found of a resource.
local function goods(resource: C.Resource): State.Saved<W.Player>
    return State.player("careers.goods." .. tostring(resource))
end

-- A new Commander has neither the class nor the training of the last one.
local function dismissOfficer(hero: W.Hero)
    for _, field in ipairs({officer, credits, former, second, officerSpell, ancientTotal, opals}) do
        field:set(hero, C.saved.none)
    end
    for i = Records.trait.attack, Records.trait.aura do ancient[i]:set(hero, C.saved.none) end
    for i = C.spell.first, C.spell.lastCombatSpell do officerBook[i]:set(hero, C.flag.no) end
end

-- The spell of the old faction was free. One that was bought stays.
local function changeFaction(hero: W.Hero)
    local spell = officerSpell:get(hero)
    if spell > C.saved.none and G.enabled("advanced_classes") and not officerBook[spell - 1]:on(hero) then
        officerSpell:set(hero, C.saved.none)
    end
end

return table.freeze({
    raised = raised, promotion = promotion,
    officer = officer, credits = credits, former = former, second = second, officerSpell = officerSpell,
    officerBook = officerBook, ancient = ancient, ancientTotal = ancientTotal, opals = opals, gearWins = gearWins,
    dismissOfficer = dismissOfficer, changeFaction = changeFaction,
    -- Master or Grandmaster of each secondary skill, once it is Expert.
    rank = lasting("careers.rank", C.skill.count) :: Promotions,
    -- What the hero chose, also while the points for it are missing.
    path = State.hero("careers.path") :: State.Saved<W.Hero, Basics.Path>,
    undead = State.hero("careers.undead") :: State.Saved<W.Hero, Raised>,
    -- Each improvement a hero has given to the war machines.
    machine = row("careers.machine", 24) :: Upgrades,
    -- The machines that the hero brought into a battle and that the crew looks
    -- after, a bit for the Ballista, the Ammo Cart and the First Aid Tent.
    brought = State.hero("careers.broughtMachines"),
    -- What a scout has learned, in percent: spell strength, spell damage, the
    -- chance and the damage of critical spells, the same two of critical blows.
    discoveries = row("careers.discoveries", 6) :: Discoveries,
    one = one, practice = practice, mastery = mastery, goods = goods,
    -- Lessons of machine care and of resistance that are not improvements.
    service = one("service"), resistance = one("resistance"),
    -- The battles won in complete sets of a Warrior, a Mage and an Adventurer.
    setVictories = row("careers.setVictories", 3) :: Victories,
    -- What an Arrow of the Magi and three Rings of the Magi have learned.
    arrowWins = one("arrowWins"), ringWins = one("ringWins"),
    -- One step in so many brings a find, and the gold of all finds.
    scoutLimit = State.hero("careers.scoutLimit"),
    scoutingGold = State.hero("careers.scoutingGold"),
    -- The last day two heroes shared mana, kept by the one with the lower number.
    shared = row("careers.shared", C.hero.count) :: {[C.Hero]: Count},
})
