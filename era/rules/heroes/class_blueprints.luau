--!strict
local C = require("../api/catalog")
local Records = require("./class_records")
local skill = C.skill
local basic, advanced, expert = C.mastery.basic, C.mastery.advanced, C.mastery.expert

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
            grade({15, 0, 15, 0, 0, 0, 6000}, {{skill.leadership, basic}}, 0),
            grade({15, 2, 15, 2, 2, 2, 10000}, {{skill.leadership, advanced}, {skill.wisdom, advanced}}, 10),
            grade({15, 3, 15, 3, 3, 3, 20000},
                {{skill.leadership, expert}, {skill.wisdom, expert}, {skill.logistics, expert}}, 10),
        },
    }, {
        name = "Additional Shot",
        effect = "Additional ballista shots each turn.",
        grades = {
            grade({5, 5, 5, 5, 5, 5, 10000}, {{skill.eagleEye, basic}}, 0),
            grade({5, 5, 5, 5, 5, 5, 15000}, {{skill.eagleEye, advanced}, {skill.archery, advanced}}, 0),
            grade({5, 5, 5, 5, 5, 5, 20000},
                {{skill.eagleEye, expert}, {skill.archery, expert}, {skill.intelligence, expert}}, 10),
        },
    }, {
        name = "Crippling Blow",
        effect = "Ballista hits reduce attack, defense, speed and eventually health.",
        grades = {
            grade({5, 5, 5, 5, 5, 5, 15000}, {{skill.ballistics, basic}}, 0),
            grade({10, 5, 10, 5, 5, 5, 20000}, {{skill.ballistics, advanced}, {skill.scouting, advanced}}, 0),
            grade({15, 5, 15, 5, 5, 5, 30000},
                {{skill.ballistics, expert}, {skill.scouting, expert}, {skill.waterMagic, expert}}, 10),
        },
    }, {
        name = "Supply Cart",
        effect = "Increases movement and first round speed. May restore mana.",
        grades = {
            grade({5, 5, 5, 5, 5, 5, 10000}, {{skill.resistance, basic}}, 0),
            grade({5, 10, 5, 10, 10, 10, 15000}, {{skill.resistance, advanced}, {skill.eagleEye, advanced}}, 10),
            grade({20, 15, 20, 15, 15, 15, 30000},
                {{skill.resistance, expert}, {skill.eagleEye, expert}, {skill.airMagic, expert}}, 25),
        },
    }, {
        name = "Goblin Support",
        effect = "Goblins return with loot or recruits after combat.",
        grades = {
            grade({5, 5, 5, 5, 5, 5, 10000}, {{skill.luck, basic}}, 5),
            grade({10, 10, 10, 10, 10, 10, 15000}, {{skill.luck, advanced}, {skill.earthMagic, advanced}}, 10),
            grade({10, 10, 10, 10, 10, 10, 25000},
                {{skill.luck, expert}, {skill.earthMagic, expert}, {skill.navigation, expert}}, 25),
        },
    }, {
        name = "Enhanced Arrows",
        effect = "Increases damage for troops supplied by the cart.",
        grades = {
            grade({15, 0, 0, 15, 0, 5, 10000}, {{skill.mysticism, basic}}, 0),
            grade({20, 0, 0, 20, 5, 5, 15000},
                {{skill.mysticism, advanced}, {skill.artillery, advanced}}, 10),
            grade({20, 5, 5, 20, 5, 5, 20000},
                {{skill.mysticism, expert}, {skill.artillery, expert}, {skill.pathfinding, expert}}, 25),
        },
    }, {
        name = "Improved Tent",
        effect = "Increases healing. The ultimate tent can heal twice each round.",
        grades = {
            grade({0, 1, 0, 1, 1, 10, 8000}, {{skill.armorer, basic}}, 5),
            grade({0, 2, 0, 2, 2, 10, 10000}, {{skill.armorer, advanced}, {skill.sorcery, advanced}}, 10),
            grade({0, 5, 0, 5, 5, 10, 20000},
                {{skill.armorer, expert}, {skill.sorcery, expert}, {skill.diplomacy, expert}}, 15),
        },
    }, {
        name = "Heal Capacity",
        effect = "Increases tent capacity and rescues more survivors.",
        grades = {
            grade({5, 0, 5, 0, 10, 0, 6000}, {{skill.scholar, basic}}, 10),
            grade({10, 0, 10, 0, 15, 0, 10000}, {{skill.scholar, advanced}, {skill.estates, advanced}}, 10),
            grade({10, 0, 10, 0, 20, 0, 15000},
                {{skill.scholar, expert}, {skill.estates, expert}, {skill.leadership, expert}}, 25),
        },
    }, {
        name = "Treatment",
        effect = "Recover gold for treatment. May grant a permanent improvement.",
        grades = {
            grade({0, 3, 0, 3, 3, 3, 10000}, {{skill.estates, basic}}, 5),
            grade({0, 5, 0, 5, 5, 5, 15000}, {{skill.estates, advanced}, {skill.waterMagic, advanced}}, 10),
            grade({5, 10, 5, 10, 10, 10, 25000},
                {{skill.estates, expert}, {skill.waterMagic, expert}, {skill.luck, expert}}, 25),
        },
    }, {
        name = "Fortification",
        effect = "Improves machine health, defense and efficiency.",
        grades = {
            grade({10, 0, 20, 0, 0, 0, 5000}, {{skill.artillery, basic}}, 0),
            grade({15, 0, 20, 0, 0, 0, 10000},
                {{skill.artillery, advanced}, {skill.learning, advanced}}, 10),
            grade({20, 0, 20, 0, 0, 0, 15000},
                {{skill.artillery, expert}, {skill.learning, expert}, {skill.earthMagic, expert}}, 0),
        },
    }, {
        name = "Maintainability",
        effect = "Recovers lost machines. First grade costs 300 movement per machine.",
        grades = {
            grade({10, 0, 0, 0, 0, 0, 10000}, {}, 0),
            grade({10, 0, 10, 0, 0, 0, 15000}, {{skill.logistics, advanced}, {skill.tactics, advanced}}, 10),
            grade({10, 5, 10, 5, 5, 5, 20000},
                {{skill.logistics, expert}, {skill.tactics, expert}, {skill.scholar, expert}}, 20),
        },
    }, {
        name = "Versatility",
        effect = "Deploys extra machines, especially at creature banks.",
        grades = {
            grade({10, 3, 10, 3, 0, 0, 10000}, {{skill.pathfinding, advanced}}, 0),
            grade({10, 5, 10, 5, 0, 0, 15000}, {{skill.pathfinding, advanced}, {skill.mysticism, advanced}}, 10),
            grade({20, 10, 20, 0, 0, 0, 20000},
                {{skill.pathfinding, expert}, {skill.mysticism, expert}, {skill.archery, expert}}, 25),
        },
    }, {
        name = "Exploding Arrow",
        effect = "Ballista arrows explode, damaging nearby troops.",
        grades = {
            grade({0, 0, 0, 15, 10, 0, 10000}, {{skill.airMagic, basic}}, 0),
            grade({0, 10, 0, 15, 10, 0, 15000}, {{skill.airMagic, advanced}, {skill.offense, advanced}}, 0),
            grade({5, 10, 2, 15, 10, 5, 20000},
                {{skill.airMagic, expert}, {skill.offense, expert}, {skill.eagleEye, expert}}, -10),
        },
    }, {
        name = "Magic Arrow",
        effect = "Adds spell power to ballista damage and enables spell criticals.",
        grades = {
            grade({0, 10, 0, 0, 0, 5, 10000}, {{skill.sorcery, basic}}, 0),
            grade({0, 10, 0, 5, 5, 5, 15000}, {{skill.sorcery, advanced}, {skill.navigation, advanced}}, 0),
            grade({0, 15, 0, 10, 10, 10, 20000},
                {{skill.sorcery, expert}, {skill.navigation, expert}, {skill.ballistics, expert}}, 25),
        },
    }, {
        name = "Spell Trigger",
        effect = "May cast a direct damage spell on the target.",
        grades = {
            grade({0, 10, 0, 10, 10, 10, 5000}, {{skill.diplomacy, basic}}, 0),
            grade({0, 15, 0, 15, 15, 15, 10000}, {{skill.diplomacy, advanced}, {skill.resistance, advanced}}, 0),
            grade({10, 15, 10, 15, 15, 15, 15000},
                {{skill.diplomacy, expert}, {skill.resistance, expert}, {skill.fireMagic, expert}}, 25),
        },
    }, {
        name = "Booby trap",
        effect = "Attackers can trigger a trap when destroying the cart or other machines.",
        grades = {
            grade({15, 0, 10, 5, 0, 0, 10000}, {{skill.offense, basic}}, 10),
            grade({10, 5, 10, 10, 5, 5, 10000}, {{skill.offense, advanced}, {skill.scholar, advanced}}, 15),
            grade({15, 5, 10, 15, 5, 5, 15000},
                {{skill.offense, expert}, {skill.scholar, expert}, {skill.scouting, expert}}, 30),
        },
    }, {
        name = "Replenish SP",
        effect = "Recovers mana after combat. Ultimate level can exceed normal maximum.",
        grades = {
            grade({5, 5, 5, 5, 5, 5, 5000}, {{skill.tactics, basic}}, 5),
            grade({5, 5, 5, 5, 5, 5, 10000}, {{skill.tactics, advanced}, {skill.wisdom, advanced}}, 10),
            grade({5, 10, 5, 10, 10, 10, 20000},
                {{skill.tactics, expert}, {skill.wisdom, expert}, {skill.firstAid, expert}}, 25),
        },
    }, {
        name = "Fire Arrow",
        effect = "Ranged attacks can set enemy stacks on fire.",
        grades = {
            grade({10, 5, 5, 10, 5, 5, 15000}, {{skill.fireMagic, basic}}, 0),
            grade({20, 5, 5, 20, 5, 5, 20000}, {{skill.fireMagic, advanced}, {skill.logistics, advanced}}, 0),
            grade({20, 10, 10, 20, 10, 10, 25000},
                {{skill.fireMagic, expert}, {skill.logistics, expert}, {skill.artillery, expert}}, 0),
        },
    }, {
        name = "Herbalism",
        effect = "Healing removes negative effects and boosts statistics.",
        grades = {
            grade({5, 5, 5, 5, 5, 5, 10000}, {{skill.firstAid, basic}}, 5),
            grade({7, 7, 7, 7, 7, 7, 15000}, {{skill.firstAid, advanced}, {skill.intelligence, advanced}}, 10),
            grade({10, 10, 10, 10, 10, 10, 20000},
                {{skill.firstAid, expert}, {skill.intelligence, expert}, {skill.resistance, expert}}, 25),
        },
    }, {
        name = "Overheal",
        effect = "Healing can increase the original number of creatures.",
        grades = {
            grade({2, 2, 2, 2, 2, 2, 15000}, {{skill.learning, basic}}, 5),
            grade({2, 5, 2, 5, 5, 5, 20000}, {{skill.learning, advanced}, {skill.luck, advanced}}, 10),
            grade({2, 10, 2, 10, 10, 10, 25000},
                {{skill.learning, expert}, {skill.luck, expert}, {skill.mysticism, expert}}, 25),
        },
    }, {
        name = "Life Aura",
        effect = "Increases the health of living troops.",
        grades = {
            grade({0, 5, 10, 5, 5, 5, 15000}, {{skill.waterMagic, basic}}, 0),
            grade({10, 10, 15, 10, 10, 10, 20000},
                {{skill.waterMagic, advanced}, {skill.armorer, advanced}}, 10),
            grade({10, 15, 10, 15, 15, 15, 25000},
                {{skill.waterMagic, expert}, {skill.armorer, expert}, {skill.learning, expert}}, 25),
        },
    }, {
        name = "Shield Enchantment",
        effect = "Protects machines, then the whole army, with shields.",
        grades = {
            grade({0, 3, 0, 2, 2, 5, 6000}, {{skill.earthMagic, basic}}, 5),
            grade({0, 5, 0, 5, 5, 5, 8000}, {{skill.earthMagic, advanced}, {skill.pathfinding, advanced}}, 10),
            grade({0, 7, 0, 7, 7, 10, 15000},
                {{skill.earthMagic, expert}, {skill.pathfinding, expert}, {skill.tactics, expert}}, 15),
        },
    }, {
        name = "Magic Resistance",
        effect = "Protects machines from damaging spells.",
        grades = {
            grade({5, 5, 5, 5, 5, 5, 6000}, {}, 5),
            grade({10, 5, 10, 5, 5, 5, 10000}, {{skill.intelligence, advanced}, {skill.leadership, advanced}}, 10),
            grade({10, 10, 10, 10, 10, 10, 15000},
                {{skill.intelligence, expert}, {skill.leadership, expert}, {skill.estates, expert}}, 20),
        },
    }, {
        name = "Resistance Aura",
        effect = "Machines protect adjacent troops and improve attack and defense.",
        grades = {
            grade({5, 7, 5, 7, 7, 7, 10000}, {{skill.navigation, basic}}, 0),
            grade({10, 10, 10, 10, 10, 10, 15000},
                {{skill.navigation, advanced}, {skill.airMagic, advanced}}, 10),
            grade({10, 5, 10, 5, 5, 5, 20000},
                {{skill.navigation, expert}, {skill.airMagic, expert}, {skill.offense, expert}}, 25),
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
