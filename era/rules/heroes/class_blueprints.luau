--!strict
local C = require("../api/catalog")
local Records = require("./class_records")

-- The pages of a shop. The last one has the upgrades that need all machines,
-- which the hero screen tells of at the Catapult.
export type Machine = number
local machine = table.freeze({ballista = 0, ammoCart = 1, firstAidTent = 2, all = 3})

-- A skill and the rank that it takes.
export type Need = typeof({C.skill.wisdom :: C.Skill, C.mastery.expert :: C.Mastery})
export type Grade = {
    price: {C.Amount},
    needs: {Need},
    efficiency: number,
}
export type Blueprint = {
    name: string,
    effect: string,
    grades: {Grade},
}

-- Price order is wood, mercury, ore, sulfur, crystal, gems, gold.
local function grade(price: {C.Amount}, needs: {Need}, efficiency: number): Grade
    return {price = price, needs = needs, efficiency = efficiency}
end

-- The two shops each have four pages of three upgrades. The plan stores
-- their levels by the numbers of `Records.upgrade`, which are the order here.
local designs: {Blueprint} = {
    {
        name = "Artificial Glory",
        effect = "Ballista morale and extra actions in the opening round.",
        grades = {
            grade({15, 0, 15, 0, 0, 0, 6000}, {{6, 1}}, 0),
            grade({15, 2, 15, 2, 2, 2, 10000}, {{6, 2}, {7, 2}}, 10),
            grade({15, 3, 15, 3, 3, 3, 20000}, {{6, 3}, {7, 3}, {2, 3}}, 10),
        },
    }, {
        name = "Additional Shot",
        effect = "Additional ballista shots each turn.",
        grades = {
            grade({5, 5, 5, 5, 5, 5, 10000}, {{11, 1}}, 0),
            grade({5, 5, 5, 5, 5, 5, 15000}, {{11, 2}, {1, 2}}, 0),
            grade({5, 5, 5, 5, 5, 5, 20000}, {{11, 3}, {1, 3}, {24, 3}}, 10),
        },
    }, {
        name = "Crippling Blow",
        effect = "Ballista hits reduce attack, defense, speed and eventually health.",
        grades = {
            grade({5, 5, 5, 5, 5, 5, 15000}, {{10, 1}}, 0),
            grade({10, 5, 10, 5, 5, 5, 20000}, {{10, 2}, {3, 2}}, 0),
            grade({15, 5, 15, 5, 5, 5, 30000}, {{10, 3}, {3, 3}, {16, 3}}, 10),
        },
    }, {
        name = "Supply Cart",
        effect = "Increases movement and first round speed. May restore mana.",
        grades = {
            grade({5, 5, 5, 5, 5, 5, 10000}, {{26, 1}}, 0),
            grade({5, 10, 5, 10, 10, 10, 15000}, {{26, 2}, {11, 2}}, 10),
            grade({20, 15, 20, 15, 15, 15, 30000}, {{26, 3}, {11, 3}, {15, 3}}, 25),
        },
    }, {
        name = "Goblin Support",
        effect = "Goblins return with loot or recruits after combat.",
        grades = {
            grade({5, 5, 5, 5, 5, 5, 10000}, {{9, 1}}, 5),
            grade({10, 10, 10, 10, 10, 10, 15000}, {{9, 2}, {17, 2}}, 10),
            grade({10, 10, 10, 10, 10, 10, 25000}, {{9, 3}, {17, 3}, {5, 3}}, 25),
        },
    }, {
        name = "Enhanced Arrows",
        effect = "Increases damage for troops supplied by the cart.",
        grades = {
            grade({15, 0, 0, 15, 0, 5, 10000}, {{8, 1}}, 0),
            grade({20, 0, 0, 20, 5, 5, 15000}, {{8, 2}, {20, 2}}, 10),
            grade({20, 5, 5, 20, 5, 5, 20000}, {{8, 3}, {20, 3}, {0, 3}}, 25),
        },
    }, {
        name = "Improved Tent",
        effect = "Increases healing. The ultimate tent can heal twice each round.",
        grades = {
            grade({0, 1, 0, 1, 1, 10, 8000}, {{23, 1}}, 5),
            grade({0, 2, 0, 2, 2, 10, 10000}, {{23, 2}, {25, 2}}, 10),
            grade({0, 5, 0, 5, 5, 10, 20000}, {{23, 3}, {25, 3}, {4, 3}}, 15),
        },
    }, {
        name = "Heal Capacity",
        effect = "Increases tent capacity and rescues more survivors.",
        grades = {
            grade({5, 0, 5, 0, 10, 0, 6000}, {{18, 1}}, 10),
            grade({10, 0, 10, 0, 15, 0, 10000}, {{18, 2}, {13, 2}}, 10),
            grade({10, 0, 10, 0, 20, 0, 15000}, {{18, 3}, {13, 3}, {6, 3}}, 25),
        },
    }, {
        name = "Treatment",
        effect = "Recover gold for treatment. May grant a permanent improvement.",
        grades = {
            grade({0, 3, 0, 3, 3, 3, 10000}, {{13, 1}}, 5),
            grade({0, 5, 0, 5, 5, 5, 15000}, {{13, 2}, {16, 2}}, 10),
            grade({5, 10, 5, 10, 10, 10, 25000}, {{13, 3}, {16, 3}, {9, 3}}, 25),
        },
    }, {
        name = "Fortification",
        effect = "Improves machine health, defense and efficiency.",
        grades = {
            grade({10, 0, 20, 0, 0, 0, 5000}, {{20, 1}}, 0),
            grade({15, 0, 20, 0, 0, 0, 10000}, {{20, 2}, {21, 2}}, 10),
            grade({20, 0, 20, 0, 0, 0, 15000}, {{20, 3}, {21, 3}, {17, 3}}, 0),
        },
    }, {
        name = "Maintainability",
        effect = "Recovers lost machines. First grade costs 300 movement per machine.",
        grades = {
            grade({10, 0, 0, 0, 0, 0, 10000}, {}, 0),
            grade({10, 0, 10, 0, 0, 0, 15000}, {{2, 2}, {19, 2}}, 10),
            grade({10, 5, 10, 5, 5, 5, 20000}, {{2, 3}, {19, 3}, {18, 3}}, 20),
        },
    }, {
        name = "Versatility",
        effect = "Deploys extra machines, especially at creature banks.",
        grades = {
            grade({10, 3, 10, 3, 0, 0, 10000}, {{0, 2}}, 0),
            grade({10, 5, 10, 5, 0, 0, 15000}, {{0, 2}, {8, 2}}, 10),
            grade({20, 10, 20, 0, 0, 0, 20000}, {{0, 3}, {8, 3}, {1, 3}}, 25),
        },
    }, {
        name = "Exploding Arrow",
        effect = "Ballista arrows explode, damaging nearby troops.",
        grades = {
            grade({0, 0, 0, 15, 10, 0, 10000}, {{15, 1}}, 0),
            grade({0, 10, 0, 15, 10, 0, 15000}, {{15, 2}, {22, 2}}, 0),
            grade({5, 10, 2, 15, 10, 5, 20000}, {{15, 3}, {22, 3}, {11, 3}}, -10),
        },
    }, {
        name = "Magic Arrow",
        effect = "Adds spell power to ballista damage and enables spell criticals.",
        grades = {
            grade({0, 10, 0, 0, 0, 5, 10000}, {{25, 1}}, 0),
            grade({0, 10, 0, 5, 5, 5, 15000}, {{25, 2}, {5, 2}}, 0),
            grade({0, 15, 0, 10, 10, 10, 20000}, {{25, 3}, {5, 3}, {10, 3}}, 25),
        },
    }, {
        name = "Spell Trigger",
        effect = "May cast a direct damage spell on the target.",
        grades = {
            grade({0, 10, 0, 10, 10, 10, 5000}, {{4, 1}}, 0),
            grade({0, 15, 0, 15, 15, 15, 10000}, {{4, 2}, {26, 2}}, 0),
            grade({10, 15, 10, 15, 15, 15, 15000}, {{4, 3}, {26, 3}, {14, 3}}, 25),
        },
    }, {
        name = "Booby trap",
        effect = "Attackers can trigger a trap when destroying the cart or other machines.",
        grades = {
            grade({15, 0, 10, 5, 0, 0, 10000}, {{22, 1}}, 10),
            grade({10, 5, 10, 10, 5, 5, 10000}, {{22, 2}, {18, 2}}, 15),
            grade({15, 5, 10, 15, 5, 5, 15000}, {{22, 3}, {18, 3}, {3, 3}}, 30),
        },
    }, {
        name = "Replenish SP",
        effect = "Recovers mana after combat. Ultimate level can exceed normal maximum.",
        grades = {
            grade({5, 5, 5, 5, 5, 5, 5000}, {{19, 1}}, 5),
            grade({5, 5, 5, 5, 5, 5, 10000}, {{19, 2}, {7, 2}}, 10),
            grade({5, 10, 5, 10, 10, 10, 20000}, {{19, 3}, {7, 3}, {27, 3}}, 25),
        },
    }, {
        name = "Fire Arrow",
        effect = "Ranged attacks can set enemy stacks on fire.",
        grades = {
            grade({10, 5, 5, 10, 5, 5, 15000}, {{14, 1}}, 0),
            grade({20, 5, 5, 20, 5, 5, 20000}, {{14, 2}, {2, 2}}, 0),
            grade({20, 10, 10, 20, 10, 10, 25000}, {{14, 3}, {2, 3}, {20, 3}}, 0),
        },
    }, {
        name = "Herbalism",
        effect = "Healing removes negative effects and boosts statistics.",
        grades = {
            grade({5, 5, 5, 5, 5, 5, 10000}, {{27, 1}}, 5),
            grade({7, 7, 7, 7, 7, 7, 15000}, {{27, 2}, {24, 2}}, 10),
            grade({10, 10, 10, 10, 10, 10, 20000}, {{27, 3}, {24, 3}, {26, 3}}, 25),
        },
    }, {
        name = "Overheal",
        effect = "Healing can increase the original number of creatures.",
        grades = {
            grade({2, 2, 2, 2, 2, 2, 15000}, {{21, 1}}, 5),
            grade({2, 5, 2, 5, 5, 5, 20000}, {{21, 2}, {9, 2}}, 10),
            grade({2, 10, 2, 10, 10, 10, 25000}, {{21, 3}, {9, 3}, {8, 3}}, 25),
        },
    }, {
        name = "Life Aura",
        effect = "Increases the health of living troops.",
        grades = {
            grade({0, 5, 10, 5, 5, 5, 15000}, {{16, 1}}, 0),
            grade({10, 10, 15, 10, 10, 10, 20000}, {{16, 2}, {23, 2}}, 10),
            grade({10, 15, 10, 15, 15, 15, 25000}, {{16, 3}, {23, 3}, {21, 3}}, 25),
        },
    }, {
        name = "Shield Enchantment",
        effect = "Protects machines, then the whole army, with shields.",
        grades = {
            grade({0, 3, 0, 2, 2, 5, 6000}, {{17, 1}}, 5),
            grade({0, 5, 0, 5, 5, 5, 8000}, {{17, 2}, {0, 2}}, 10),
            grade({0, 7, 0, 7, 7, 10, 15000}, {{17, 3}, {0, 3}, {19, 3}}, 15),
        },
    }, {
        name = "Magic Resistance",
        effect = "Protects machines from damaging spells.",
        grades = {
            grade({5, 5, 5, 5, 5, 5, 6000}, {}, 5),
            grade({10, 5, 10, 5, 5, 5, 10000}, {{24, 2}, {6, 2}}, 10),
            grade({10, 10, 10, 10, 10, 10, 15000}, {{24, 3}, {6, 3}, {13, 3}}, 20),
        },
    }, {
        name = "Resistance Aura",
        effect = "Machines protect adjacent troops and improve attack and defense.",
        grades = {
            grade({5, 7, 5, 7, 7, 7, 10000}, {{5, 1}}, 0),
            grade({10, 10, 10, 10, 10, 10, 15000}, {{5, 2}, {15, 2}}, 10),
            grade({10, 5, 10, 5, 5, 5, 20000}, {{5, 3}, {15, 3}, {22, 3}}, 25),
        },
    },
}

local function design(id: Records.Upgrade): Blueprint
    return designs[id + 1]
end

local function trained(hero: Records.Adventurer, upgrade: Grade): boolean
    for _, need in ipairs(upgrade.needs) do
        if hero.career.skills[need[1]] < need[2] then return false end
    end
    return true
end

return table.freeze({machine = machine, design = design, trained = trained})
