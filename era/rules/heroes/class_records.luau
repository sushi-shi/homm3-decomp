--!strict
-- What the formulas of the advanced classes take about a hero, see
-- class_facts.luau. The lists count from 0.

export type Career = {
    path: number, level: number,
    skills: {number}, -- the ranks 0 to 5 of the 28 secondary skills
}

export type Adventurer = {
    hero: number, profession: number, level: number, human: boolean,
    specialty: number,      -- a secondary skill, -1 for another kind
    spellSpecialty: number, -- a spell, -1 for another kind
    career: Career,
    worn: {boolean},        -- by artifact
    discoveries: {number}, primary: {number}, points: {number},
    commander: number, kills: number,
    victories: {number},
}

-- The improvements of the war machines, 0 to 3 each.
export type Engineering = {levels: {number}, maintained: number, resisted: number}

-- The class of a Commander with its eight traits in percent, attack, defense,
-- damage, health, speed, spell, passive and aura.
export type Officer = {
    path: number, kills: number, maximum: number, master: boolean, level: number,
    magic: number, faction: number, traits: {number}, constant: number, dwarf: number, golem: number,
    inherited: number, -- the class an Ancient had before
    second: number,    -- further passive abilities as bits by town
    total: number, spell: number, hero: number, experienceLevel: number, reserve: boolean,
}

export type Foresight = {spell: number, power: number}
export type SpellPower = {mana: number, maximum: number, arrows: number, rings: number, foresight: Foresight}

return table.freeze({})
