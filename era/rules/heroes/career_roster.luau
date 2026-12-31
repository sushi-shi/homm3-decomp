--!strict
local E = require("../api/events")
local G = require("../api/game")
local C = require("../api/catalog")
local N = require("../api/numbers")
local W = require("../api/world")
local Careers = require("./careers")
local Commanders = require("./commanders")
local A = require("./career_basics")
local S, U, I, H, spells, kinds = C.skill, C.creature, C.item, C.hero, C.spell, C.specialty
local basic, advanced, expert = C.mastery.basic, C.mastery.advanced, C.mastery.expert

type Lesson = {id: C.Skill, rank: C.Mastery}
type Recruits = {slot: number, unit: C.Creature, low: number, high: number}
type Template = {skills: {Lesson}?, book: boolean?, spell: C.Spell?, troops: {Recruits}?}
type Preset = {
    skills: {Lesson}?, spells: {{id: C.Spell, known: boolean}}?, primary: {number}?,
    gear: {C.Item}?, troops: {Recruits}?, grandmaster: C.Skill?,
    ability: Commanders.Talent?,
}

local function skill(id: C.Skill, rank: C.Mastery): Lesson
    return {id = id, rank = rank}
end

local function stack(slot: number, unit: C.Creature, low: number, high: number): Recruits
    return {slot = slot, unit = unit, low = low, high = high}
end

-- Story templates replace the pair of starting skills as a unit.
local templates: {[C.Hero]: Template} = {
    [H.sylvia :: C.Hero] = {skills = {skill(S.navigation, basic), skill(S.diplomacy, basic)}},
    [H.lordHaart :: C.Hero] = {skills = {skill(S.estates, basic), skill(S.leadership, basic)}},
    [H.sorsha :: C.Hero] = {troops = {stack(2, U.swordsman, 2, 3)}},
    [H.rion :: C.Hero] = {skills = {skill(S.eagleEye, basic), skill(S.firstAid, basic)}},
    [H.adela :: C.Hero] = {skills = {skill(S.waterMagic, basic), skill(S.diplomacy, basic)}},
    [H.cuthbert :: C.Hero] = {skills = {skill(S.wisdom, basic), skill(S.waterMagic, basic)}},
    [H.adelaide :: C.Hero] = {skills = {skill(S.mysticism, basic), skill(S.waterMagic, basic)}},
    [H.ingham :: C.Hero] = {skills = {skill(S.wisdom, basic), skill(S.mysticism, basic)}},
    [H.sanya :: C.Hero] = {skills = {skill(S.wisdom, basic), skill(S.waterMagic, basic)}},
    [H.loynis :: C.Hero] = {skills = {skill(S.wisdom, basic), skill(S.learning, basic)}},
    [H.caitlin :: C.Hero] = {skills = {skill(S.eagleEye, basic), skill(S.learning, basic)}},
    [H.jenova :: C.Hero] = {skills = {skill(S.navigation, basic), skill(S.eagleEye, basic)}},
    [H.kyrre :: C.Hero] = {skills = {skill(S.logistics, basic), skill(S.scouting, basic)}},
    [H.coronius :: C.Hero] = {
        skills = {skill(S.wisdom, expert), skill(S.scholar, basic)}, book = true, spell = spells.iceBolt
    },
    [H.uland :: C.Hero] = {
        skills = {skill(S.wisdom, basic), skill(S.waterMagic, basic)},
        book = true,
        spell = spells.iceBolt,
        troops = {stack(1, U.firstAidTent, 1, 2)},
    },
    [H.gem :: C.Hero] = {
        skills = {skill(S.diplomacy, basic), skill(S.firstAid, basic)}, book = true, spell = spells.airShield
    },
    [H.malcom :: C.Hero] = {skills = {skill(S.wisdom, basic), skill(S.waterMagic, basic)}},
    [H.melodia :: C.Hero] = {
        skills = {skill(S.diplomacy, basic), skill(S.mysticism, basic)}, book = true, spell = spells.bloodlust
    },
    [H.aeris :: C.Hero] = {
        skills = {skill(S.offense, basic), skill(S.armorer, basic)}, book = false,
        troops = {stack(2, U.pegasus, 2, 3)}
    },
    [H.thane :: C.Hero] = {
        skills = {skill(S.scholar, basic), skill(S.sorcery, basic)}, book = true, spell = spells.lightningBolt
    },
    [H.neela :: C.Hero] = {skills = {skill(S.earthMagic, basic), skill(S.armorer, basic)}},
    [H.torosar :: C.Hero] = {skills = {skill(S.archery, basic), skill(S.tactics, basic)}, book = false},
    [H.fafner :: C.Hero] = {skills = {skill(S.luck, basic), skill(S.resistance, basic)}},
    [H.rissa :: C.Hero] = {
        skills = {skill(S.archery, basic), skill(S.airMagic, basic)},
        book = true,
        spell = spells.precision,
        troops = {
            stack(0, U.masterGremlin, 20, 30), stack(1, U.masterGremlin, 20, 30), stack(2, U.masterGremlin, 20, 30)
        },
    },
    [H.iona :: C.Hero] = {
        skills = {skill(S.leadership, basic), skill(S.intelligence, basic)}, troops = {stack(2, U.genie, 1, 1)}
    },
    [H.daremyth :: C.Hero] = {skills = {skill(S.diplomacy, basic), skill(S.learning, basic)}},
    [H.theodorus :: C.Hero] = {
        skills = {skill(S.archery, basic), skill(S.wisdom, basic)},
        book = true,
        spell = spells.airShield,
        troops = {stack(0, U.gremlin, 26, 38), stack(1, U.stoneGolem, 5, 9), stack(2, U.mage, 3, 7)},
    },
    [H.solmyr :: C.Hero] = {skills = {skill(S.wisdom, basic), skill(S.mysticism, basic)}},
    [H.cyra :: C.Hero] = {
        skills = {skill(S.airMagic, basic), skill(S.artillery, basic)},
        troops = {stack(1, U.ballista, 1, 2)}
    },
    [H.aine :: C.Hero] = {skills = {skill(S.diplomacy, basic), skill(S.estates, basic)}},
    [H.fiona :: C.Hero] = {
        skills = {skill(S.scouting, basic), skill(S.learning, basic)}, troops = {stack(2, U.hellHound, 4, 6)}
    },
    [H.rashka :: C.Hero] = {skills = {skill(S.leadership, basic), skill(S.wisdom, basic)}},
    [H.marius :: C.Hero] = {troops = {stack(2, U.demon, 3, 4)}},
    [H.octavia :: C.Hero] = {skills = {skill(S.diplomacy, basic), skill(S.estates, basic)}},
    [H.nymus :: C.Hero] = {troops = {stack(2, U.pitFiend, 2, 2)}},
    [H.xyron :: C.Hero] = {book = true, spell = spells.inferno},
    [H.olema :: C.Hero] = {skills = {skill(S.waterMagic, basic), skill(S.sorcery, basic)}},
    [H.calid :: C.Hero] = {skills = {skill(S.pathfinding, basic), skill(S.diplomacy, basic)}},
    [H.ash :: C.Hero] = {skills = {skill(S.fireMagic, basic), skill(S.tactics, basic)}},
    [H.zydar :: C.Hero] = {book = true, spell = spells.magicArrow},
    [H.xarfax :: C.Hero] = {skills = {skill(S.mysticism, basic), skill(S.fireMagic, basic)}},
    [H.vokial :: C.Hero] = {troops = {stack(2, U.vampire, 2, 3)}},
    [H.moandor :: C.Hero] = {troops = {stack(2, U.lich, 1, 2)}},
    [H.charna :: C.Hero] = {troops = {stack(2, U.wight, 4, 6)}},
    [H.sandro :: C.Hero] = {book = true, spell = spells.magicArrow},
    [H.nimbus :: C.Hero] = {skills = {skill(S.necromancy, basic), skill(S.earthMagic, basic)}},
    [H.thant :: C.Hero] = {book = true, spell = spells.animateDead},
    [H.xsi :: C.Hero] = {skills = {skill(S.necromancy, basic), skill(S.earthMagic, basic)}},
    [H.vidomina :: C.Hero] = {skills = {skill(S.necromancy, basic), skill(S.learning, basic)}},
    [H.nagash :: C.Hero] = {
        skills = {skill(S.logistics, basic), skill(S.necromancy, basic)}, book = true, spell = spells.sorrow
    },
    [H.lorelei :: C.Hero] = {troops = {stack(2, U.harpy, 3, 5)}},
    [H.arlach :: C.Hero] = {skills = {skill(S.offense, basic), skill(S.artillery, basic)}},
    [H.dace :: C.Hero] = {troops = {stack(2, U.minotaur, 1, 1)}},
    [H.ajit :: C.Hero] = {troops = {stack(2, U.beholder, 4, 6)}},
    [H.damacon :: C.Hero] = {
        skills = {skill(S.archery, basic), skill(S.estates, basic)}, troops = {stack(2, U.medusa, 2, 3)}
    },
    [H.gunnar :: C.Hero] = {skills = {skill(S.logistics, basic), skill(S.estates, basic)}},
    [H.alamar :: C.Hero] = {
        skills = {skill(S.wisdom, basic), skill(S.airMagic, basic)}, book = true,
        spell = spells.summonAirElemental
    },
    [H.malekith :: C.Hero] = {book = true, spell = spells.magicArrow},
    [H.jeddite :: C.Hero] = {skills = {skill(S.wisdom, basic), skill(S.earthMagic, basic)}},
    [H.geon :: C.Hero] = {skills = {skill(S.wisdom, basic), skill(S.earthMagic, basic)}},
    [H.deemer :: C.Hero] = {skills = {skill(S.earthMagic, basic), skill(S.intelligence, basic)}},
    [H.sephinroth :: C.Hero] = {skills = {skill(S.estates, advanced)}, book = true, spell = spells.bloodlust},
    [H.darkstorn :: C.Hero] = {skills = {skill(S.earthMagic, basic), skill(S.tactics, basic)}},
    [H.yog :: C.Hero] = {skills = {skill(S.archery, basic), skill(S.offense, basic)}},
    [H.gurnisson :: C.Hero] = {skills = {skill(S.artillery, basic), skill(S.offense, basic)}},
    [H.shiva :: C.Hero] = {troops = {stack(2, U.roc, 1, 1)}},
    [H.krellion :: C.Hero] = {troops = {stack(2, U.ogre, 2, 3)}},
    [H.gird :: C.Hero] = {book = true, spell = spells.iceBolt},
    [H.vey :: C.Hero] = {
        skills = {skill(S.leadership, basic), skill(S.tactics, basic)}, book = true, spell = spells.magicArrow
    },
    [H.dessa :: C.Hero] = {
        skills = {skill(S.logistics, basic), skill(S.scouting, basic)},
        book = true,
        spell = spells.stoneSkin,
        troops = {stack(1, U.firstAidTent, 1, 2)},
    },
    [H.terek :: C.Hero] = {skills = {skill(S.airMagic, basic), skill(S.offense, basic)}},
    [H.zubin :: C.Hero] = {
        skills = {skill(S.airMagic, basic), skill(S.artillery, basic)},
        troops = {stack(1, U.ballista, 1, 2)}
    },
    [H.gundula :: C.Hero] = {skills = {skill(S.scouting, basic), skill(S.eagleEye, basic)}},
    [H.oris :: C.Hero] = {
        skills = {skill(S.wisdom, basic), skill(S.fireMagic, basic)}, book = true, spell = spells.frenzy
    },
    [H.saurug :: C.Hero] = {
        skills = {skill(S.airMagic, basic), skill(S.sorcery, basic)}, book = true,
        spell = spells.lightningBolt
    },
    [H.bron :: C.Hero] = {troops = {stack(2, U.basilisk, 2, 3)}},
    [H.wystan :: C.Hero] = {troops = {stack(2, U.lizardman, 5, 8)}},
    [H.alkin :: C.Hero] = {troops = {stack(2, U.gorgon, 1, 1)}},
    [H.korbac :: C.Hero] = {troops = {stack(2, U.serpentFly, 4, 6)}},
    [H.gerwulf :: C.Hero] = {skills = {skill(S.tactics, basic), skill(S.artillery, basic)}},
    [H.mirlanda :: C.Hero] = {
        skills = {skill(S.fireMagic, basic), skill(S.waterMagic, basic)}, book = true,
        spell = spells.fireShield
    },
    [H.voy :: C.Hero] = {skills = {skill(S.pathfinding, basic), skill(S.navigation, basic)}},
    [H.verdish :: C.Hero] = {skills = {skill(S.firstAid, advanced)}},
    [H.merist :: C.Hero] = {skills = {skill(S.pathfinding, basic), skill(S.logistics, basic)}},
    [H.styg :: C.Hero] = {skills = {skill(S.waterMagic, basic), skill(S.sorcery, basic)}},
    [H.tiva :: C.Hero] = {skills = {skill(S.luck, advanced)}, book = true, spell = spells.fortune},
    [H.thunar :: C.Hero] = {
        skills = {skill(S.earthMagic, advanced)}, book = true, spell = spells.summonEarthElemental
    },
    [H.ignissa :: C.Hero] = {skills = {skill(S.ballistics, basic), skill(S.artillery, basic)}},
    [H.erdamon :: C.Hero] = {troops = {stack(2, U.earthElemental, 1, 1)}},
    [H.fiur :: C.Hero] = {troops = {stack(2, U.fireElemental, 2, 3)}},
    [H.kalt :: C.Hero] = {troops = {stack(2, U.waterElemental, 4, 6)}},
    [H.brissa :: C.Hero] = {skills = {skill(S.luck, basic), skill(S.airMagic, basic)}},
    [H.ciele :: C.Hero] = {skills = {skill(S.waterMagic, basic), skill(S.sorcery, basic)}},
    [H.labetha :: C.Hero] = {
        skills = {skill(S.earthMagic, basic), skill(S.firstAid, basic)},
        troops = {stack(1, U.firstAidTent, 1, 2)}
    },
    [H.inteus :: C.Hero] = {book = true, spell = spells.fireball},
    [H.aenain :: C.Hero] = {
        skills = {skill(S.ballistics, basic), skill(S.tactics, basic)},
        book = true,
        spell = spells.landMine,
        troops = {stack(2, U.airElemental, 5, 7)},
    },
    [H.gelare :: C.Hero] = {skills = {skill(S.learning, expert)}},
    [H.grindan :: C.Hero] = {skills = {skill(S.diplomacy, basic), skill(S.estates, basic)}},
}

-- Presets patch the first instance before any map-specific overrides.
-- Rank zero removes the skill, and a false known flag forgets the spell.
local presets: {[C.Hero]: Preset} = {
    [H.sylvia :: C.Hero] = {skills = {skill(S.learning, 0), skill(S.leadership, 0), skill(S.diplomacy, basic)}},
    [H.lordHaart :: C.Hero] = {ability = Commanders.talent.regenerate},
    [H.sorsha :: C.Hero] = {troops = {stack(2, U.swordsman, 2, 3)}},
    [H.rion :: C.Hero] = {skills = {skill(S.eagleEye, basic), skill(S.wisdom, 0)}},
    [H.adela :: C.Hero] = {skills = {skill(S.waterMagic, basic), skill(S.wisdom, 0), skill(S.leadership, 0)}},
    [H.cuthbert :: C.Hero] = {skills = {skill(S.estates, 0), skill(S.waterMagic, basic)}},
    [H.adelaide :: C.Hero] = {
        skills = {skill(S.mysticism, basic), skill(S.waterMagic, basic), skill(S.wisdom, 0)},
        primary = {0, 0, 2, 3}
    },
    [H.ingham :: C.Hero] = {troops = {stack(2, U.monk, 1, 1)}},
    [H.sanya :: C.Hero] = {skills = {skill(S.eagleEye, 0), skill(S.waterMagic, basic)}},
    [H.caitlin :: C.Hero] = {
        skills = {skill(S.wisdom, 0), skill(S.intelligence, 0), skill(S.eagleEye, basic), skill(S.learning, basic)}
    },
    [H.ufretin :: C.Hero] = {troops = {stack(2, U.centaur, 15, 15)}},
    [H.jenova :: C.Hero] = {skills = {skill(S.eagleEye, basic), skill(S.navigation, basic), skill(S.archery, 0)}},
    [H.ryland :: C.Hero] = {troops = {stack(2, U.dendroidGuard, 1, 1)}},
    [H.ivor :: C.Hero] = {troops = {stack(2, U.woodElf, 4, 6)}},
    [H.kyrre :: C.Hero] = {skills = {skill(S.scouting, basic), skill(S.archery, 0)}},
    [H.coronius :: C.Hero] = {
        skills = {skill(S.wisdom, expert)},
        spells = {{id = spells.slayer, known = false}, {id = spells.iceBolt, known = true}}
    },
    [H.uland :: C.Hero] = {
        skills = {skill(S.wisdom, basic), skill(S.ballistics, 0), skill(S.waterMagic, basic)},
        spells = {{id = spells.cure, known = true}},
        primary = {0, 2, 3, 2},
        gear = {I.firstAidTent},
    },
    [H.gem :: C.Hero] = {skills = {skill(S.firstAid, basic), skill(S.diplomacy, basic), skill(S.wisdom, 0)}},
    [H.malcom :: C.Hero] = {skills = {skill(S.eagleEye, 0), skill(S.waterMagic, basic)}},
    [H.melodia :: C.Hero] = {
        skills = {skill(S.wisdom, 0), skill(S.diplomacy, basic)},
        spells = {{id = spells.fortune, known = false}, {id = spells.bloodlust, known = true}},
    },
    [H.aeris :: C.Hero] = {
        skills = {skill(S.offense, basic), skill(S.wisdom, 0), skill(S.armorer, basic), skill(S.scouting, 0)},
        troops = {stack(2, U.pegasus, 2, 3)},
    },
    [H.thane :: C.Hero] = {
        skills = {skill(S.scholar, basic), skill(S.sorcery, basic)},
        spells = {{id = spells.magicArrow, known = false}, {id = spells.lightningBolt, known = true}},
    },
    [H.neela :: C.Hero] = {skills = {skill(S.earthMagic, basic), skill(S.scholar, 0)}},
    [H.torosar :: C.Hero] = {
        skills = {skill(S.archery, basic), skill(S.mysticism, 0)}, ability = Commanders.talent.block
    },
    [H.fafner :: C.Hero] = {skills = {skill(S.scholar, 0), skill(S.luck, basic)}},
    [H.rissa :: C.Hero] = {
        skills = {
            skill(S.mysticism, 0), skill(S.offense, 0), skill(S.archery, basic),
            skill(S.airMagic, basic)
        },
        primary = {0, 1, 1, 2},
        troops = {
            stack(0, U.masterGremlin, 20, 30), stack(1, U.masterGremlin, 30, 40), stack(2, U.masterGremlin, 30, 40)
        },
    },
    [H.iona :: C.Hero] = {
        skills = {skill(S.scholar, 0), skill(S.leadership, basic)}, troops = {stack(2, U.genie, 1, 1)}
    },
    [H.astral :: C.Hero] = {primary = {0, 0, 4, 3}},
    [H.serena :: C.Hero] = {skills = {skill(S.eagleEye, 0), skill(S.airMagic, basic)}},
    [H.daremyth :: C.Hero] = {
        skills = {skill(S.wisdom, 0), skill(S.intelligence, 0), skill(S.diplomacy, basic), skill(S.learning, basic)}
    },
    [H.solmyr :: C.Hero] = {skills = {skill(S.mysticism, basic), skill(S.wisdom, basic), skill(S.sorcery, 0)}},
    [H.cyra :: C.Hero] = {
        skills = {
            skill(S.airMagic, basic), skill(S.leadership, 0), skill(S.wisdom, 0),
            skill(S.artillery, basic), skill(S.diplomacy, 0)
        },
        gear = {I.ballista},
    },
    [H.aine :: C.Hero] = {
        skills = {
            skill(S.leadership, 0), skill(S.wisdom, 0), skill(S.scholar, 0), skill(S.estates, basic),
            skill(S.diplomacy, basic)
        },
    },
    [H.fiona :: C.Hero] = {
        skills = {skill(S.learning, basic), skill(S.scouting, basic)}, troops = {stack(2, U.hellHound, 4, 6)}
    },
    [H.rashka :: C.Hero] = {skills = {skill(S.scholar, 0), skill(S.leadership, basic)}},
    [H.marius :: C.Hero] = {troops = {stack(2, U.demon, 3, 4)}},
    [H.octavia :: C.Hero] = {
        skills = {skill(S.scholar, 0), skill(S.offense, 0), skill(S.estates, basic), skill(S.diplomacy, basic)}
    },
    [H.nymus :: C.Hero] = {troops = {stack(2, U.pitFiend, 2, 2)}},
    [H.xyron :: C.Hero] = {primary = {1, 1, 1, 2}},
    [H.calid :: C.Hero] = {
        skills = {skill(S.wisdom, 0), skill(S.pathfinding, basic), skill(S.diplomacy, basic), skill(S.learning, 0)}
    },
    [H.ash :: C.Hero] = {
        skills = {
            skill(S.fireMagic, basic), skill(S.tactics, basic), skill(S.wisdom, 0),
            skill(S.eagleEye, 0)
        }
    },
    [H.zydar :: C.Hero] = {spells = {{id = spells.magicArrow, known = true}, {id = spells.stoneSkin, known = false}}},
    [H.xarfax :: C.Hero] = {
        skills = {
            skill(S.fireMagic, basic), skill(S.leadership, 0), skill(S.mysticism, basic),
            skill(S.wisdom, 0)
        }
    },
    [H.vokial :: C.Hero] = {troops = {stack(2, U.vampire, 2, 3)}},
    [H.moandor :: C.Hero] = {troops = {stack(2, U.lich, 1, 1)}},
    [H.charna :: C.Hero] = {troops = {stack(2, U.wight, 4, 6)}},
    [H.sandro :: C.Hero] = {
        spells = {{id = spells.magicArrow, known = true}, {id = spells.slow, known = false}}
    },
    [H.nimbus :: C.Hero] = {skills = {skill(S.eagleEye, 0), skill(S.earthMagic, basic)}},
    [H.thant :: C.Hero] = {
        spells = {{id = spells.animateDead, known = true}, {id = spells.stoneSkin, known = false}}
    },
    [H.xsi :: C.Hero] = {skills = {skill(S.earthMagic, basic), skill(S.learning, 0)}},
    [H.vidomina :: C.Hero] = {skills = {skill(S.necromancy, basic), skill(S.learning, basic)}},
    [H.nagash :: C.Hero] = {skills = {skill(S.logistics, basic), skill(S.learning, 0), skill(S.intelligence, 0)}},
    [H.lorelei :: C.Hero] = {troops = {stack(2, U.harpy, 3, 5)}},
    [H.arlach :: C.Hero] = {gear = {I.ballista, I.ammoCart, I.firstAidTent}},
    [H.dace :: C.Hero] = {troops = {stack(2, U.minotaur, 1, 1)}},
    [H.ajit :: C.Hero] = {troops = {stack(2, U.beholder, 4, 6)}},
    [H.damacon :: C.Hero] = {
        skills = {skill(S.estates, basic), skill(S.archery, basic), skill(S.offense, 0)},
        troops = {stack(2, U.medusa, 2, 3)}
    },
    [H.gunnar :: C.Hero] = {skills = {skill(S.estates, basic), skill(S.tactics, 0)}},
    [H.alamar :: C.Hero] = {
        skills = {skill(S.scholar, 0), skill(S.airMagic, basic)},
        spells = {{id = spells.summonAirElemental, known = true}, {id = spells.resurrection, known = false}},
        primary = {0, 1, 2, 2},
    },
    [H.malekith :: C.Hero] = {
        spells = {{id = spells.magicArrow, known = true}, {id = spells.bloodlust, known = false}}
    },
    [H.jeddite :: C.Hero] = {
        skills = {skill(S.wisdom, basic), skill(S.earthMagic, basic)}, primary = {0, 0, 2, 3}
    },
    [H.geon :: C.Hero] = {skills = {skill(S.eagleEye, 0), skill(S.earthMagic, basic)}},
    [H.deemer :: C.Hero] = {
        skills = {
            skill(S.earthMagic, basic), skill(S.intelligence, basic), skill(S.wisdom, 0),
            skill(S.scouting, 0)
        }
    },
    [H.sephinroth :: C.Hero] = {
        skills = {skill(S.estates, advanced), skill(S.wisdom, 0), skill(S.intelligence, 0), skill(S.scouting, 0)},
        spells = {{id = spells.bloodlust, known = true}, {id = spells.protectionFromAir, known = false}},
    },
    [H.darkstorn :: C.Hero] = {
        skills = {
            skill(S.earthMagic, basic), skill(S.learning, 0), skill(S.tactics, basic),
            skill(S.wisdom, 0)
        }
    },
    [H.yog :: C.Hero] = {skills = {skill(S.archery, basic), skill(S.ballistics, 0)}},
    [H.gurnisson :: C.Hero] = {skills = {skill(S.artillery, basic), skill(S.offense, basic)}},
    [H.shiva :: C.Hero] = {troops = {stack(2, U.roc, 1, 1)}},
    [H.krellion :: C.Hero] = {troops = {stack(2, U.ogre, 2, 3)}},
    [H.gird :: C.Hero] = {spells = {{id = spells.iceBolt, known = true}, {id = spells.bloodlust, known = false}}},
    [H.vey :: C.Hero] = {
        skills = {skill(S.tactics, basic), skill(S.wisdom, 0)}, ability = Commanders.talent.adjacent
    },
    [H.dessa :: C.Hero] = {skills = {skill(S.scouting, basic), skill(S.wisdom, 0)}, gear = {I.firstAidTent}},
    [H.terek :: C.Hero] = {
        skills = {
            skill(S.airMagic, basic), skill(S.tactics, 0), skill(S.offense, basic),
            skill(S.wisdom, 0)
        }
    },
    [H.zubin :: C.Hero] = {skills = {skill(S.airMagic, basic), skill(S.wisdom, 0)}, gear = {I.ballista}},
    [H.gundula :: C.Hero] = {
        skills = {skill(S.wisdom, 0), skill(S.scouting, basic), skill(S.offense, 0), skill(S.eagleEye, basic)}
    },
    [H.oris :: C.Hero] = {
        skills = {skill(S.eagleEye, 0), skill(S.fireMagic, basic)},
        spells = {{id = spells.protectionFromAir, known = false}, {id = spells.frenzy, known = true}},
        primary = {1, 1, 1, 2},
    },
    [H.saurug :: C.Hero] = {
        skills = {
            skill(S.wisdom, 0), skill(S.resistance, 0), skill(S.airMagic, basic),
            skill(S.sorcery, basic)
        },
        spells = {{id = spells.bloodlust, known = false}, {id = spells.lightningBolt, known = true}},
    },
    [H.bron :: C.Hero] = {troops = {stack(3, U.basilisk, 2, 3)}},
    [H.wystan :: C.Hero] = {troops = {stack(3, U.lizardman, 5, 8)}},
    [H.alkin :: C.Hero] = {troops = {stack(3, U.gorgon, 1, 1)}},
    [H.korbac :: C.Hero] = {troops = {stack(3, U.serpentFly, 4, 6)}},
    [H.gerwulf :: C.Hero] = {skills = {skill(S.armorer, 0), skill(S.tactics, basic)}},
    [H.mirlanda :: C.Hero] = {
        skills = {skill(S.fireMagic, basic), skill(S.waterMagic, basic), skill(S.wisdom, 0)},
        spells = {{id = spells.fireShield, known = true}},
    },
    [H.voy :: C.Hero] = {skills = {skill(S.navigation, basic), skill(S.pathfinding, basic), skill(S.wisdom, 0)}},
    [H.verdish :: C.Hero] = {skills = {skill(S.firstAid, advanced), skill(S.wisdom, 0)}},
    [H.merist :: C.Hero] = {
        skills = {skill(S.wisdom, 0), skill(S.learning, 0), skill(S.pathfinding, basic), skill(S.logistics, basic)}
    },
    [H.styg :: C.Hero] = {
        skills = {skill(S.waterMagic, basic), skill(S.wisdom, 0)},
        spells = {{id = spells.frostRing, known = true}, {id = spells.shield, known = false}},
    },
    [H.tiva :: C.Hero] = {
        skills = {skill(S.luck, advanced), skill(S.eagleEye, 0), skill(S.wisdom, 0)},
        spells = {{id = spells.stoneSkin, known = false}},
        primary = {1, 1, 2, 2},
    },
    [H.thunar :: C.Hero] = {
        skills = {skill(S.estates, 0), skill(S.tactics, 0), skill(S.earthMagic, advanced)},
        spells = {{id = spells.summonEarthElemental, known = true}},
        primary = {0, 0, 1, 3},
        gear = {I.spellBook},
    },
    [H.ignissa :: C.Hero] = {skills = {skill(S.ballistics, basic), skill(S.offense, 0)}, primary = {0, 0, 1, 1}},
    [H.erdamon :: C.Hero] = {troops = {stack(2, U.earthElemental, 1, 1)}},
    [H.fiur :: C.Hero] = {troops = {stack(2, U.fireElemental, 2, 3)}},
    [H.kalt :: C.Hero] = {troops = {stack(2, U.waterElemental, 4, 6)}},
    [H.brissa :: C.Hero] = {skills = {skill(S.luck, basic), skill(S.wisdom, 0)}},
    [H.ciele :: C.Hero] = {skills = {skill(S.sorcery, basic), skill(S.wisdom, 0)}, primary = {0, 0, 2, 2}},
    [H.labetha :: C.Hero] = {skills = {skill(S.firstAid, basic), skill(S.wisdom, 0)}, gear = {I.firstAidTent}},
    [H.inteus :: C.Hero] = {
        spells = {{id = spells.bloodlust, known = false}, {id = spells.fireball, known = true}}
    },
    [H.aenain :: C.Hero] = {
        skills = {
            skill(S.wisdom, 0), skill(S.airMagic, 0), skill(S.tactics, basic),
            skill(S.ballistics, basic)
        },
        primary = {2, 1, 1, 1},
        troops = {stack(2, U.airElemental, 5, 7)},
    },
    [H.gelare :: C.Hero] = {skills = {skill(S.wisdom, 0), skill(S.waterMagic, 0), skill(S.learning, expert)}},
    [H.grindan :: C.Hero] = {
        skills = {
            skill(S.wisdom, 0), skill(S.earthMagic, 0), skill(S.diplomacy, basic),
            skill(S.estates, basic)
        }
    },
    [H.adrienne :: C.Hero] = {grandmaster = S.fireMagic},
}

local specialties: {[C.Hero]: {kind: C.Specialty, target: number}} = {
    [H.lordHaart :: C.Hero] = {kind = kinds.spell, target = spells.visions},
    [H.sanya :: C.Hero] = {kind = kinds.secondarySkill, target = S.waterMagic},
    [H.coronius :: C.Hero] = {kind = kinds.secondarySkill, target = S.wisdom},
    [H.malcom :: C.Hero] = {kind = kinds.secondarySkill, target = S.waterMagic},
    [H.melodia :: C.Hero] = {kind = kinds.secondarySkill, target = S.diplomacy},
    [H.thane :: C.Hero] = {kind = kinds.secondarySkill, target = S.scholar},
    [H.torosar :: C.Hero] = {kind = kinds.spell, target = spells.visions},
    [H.rissa :: C.Hero] = {kind = kinds.creature, target = U.gremlin},
    [H.serena :: C.Hero] = {kind = kinds.secondarySkill, target = S.airMagic},
    [H.daremyth :: C.Hero] = {kind = kinds.secondarySkill, target = S.diplomacy},
    [H.fiona :: C.Hero] = {kind = kinds.secondarySkill, target = S.scouting},
    [H.xyron :: C.Hero] = {kind = kinds.spell, target = spells.inferno},
    [H.calid :: C.Hero] = {kind = kinds.secondarySkill, target = S.pathfinding},
    [H.xarfax :: C.Hero] = {kind = kinds.spell, target = spells.titansLightningBolt},
    [H.clavius :: C.Hero] = {kind = kinds.secondarySkill, target = S.offense},
    [H.nimbus :: C.Hero] = {kind = kinds.secondarySkill, target = S.earthMagic},
    [H.vidomina :: C.Hero] = {kind = kinds.secondarySkill, target = S.learning},
    [H.damacon :: C.Hero] = {kind = kinds.creature, target = U.medusa},
    [H.alamar :: C.Hero] = {kind = kinds.spell, target = spells.summonAirElemental},
    [H.geon :: C.Hero] = {kind = kinds.secondarySkill, target = S.earthMagic},
    [H.sephinroth :: C.Hero] = {kind = kinds.secondarySkill, target = S.estates},
    [H.vey :: C.Hero] = {kind = kinds.spell, target = spells.visions},
    [H.gundula :: C.Hero] = {kind = kinds.secondarySkill, target = S.scouting},
    [H.oris :: C.Hero] = {kind = kinds.secondarySkill, target = S.fireMagic},
    [H.saurug :: C.Hero] = {kind = kinds.spell, target = spells.lightningBolt},
    [H.gerwulf :: C.Hero] = {kind = kinds.secondarySkill, target = S.tactics},
    [H.merist :: C.Hero] = {kind = kinds.secondarySkill, target = S.pathfinding},
    [H.tiva :: C.Hero] = {kind = kinds.secondarySkill, target = S.luck},
    [H.pasis :: C.Hero] = {kind = kinds.spell, target = spells.visions},
    [H.thunar :: C.Hero] = {kind = kinds.spell, target = spells.summonEarthElemental},
    [H.ignissa :: C.Hero] = {kind = kinds.creature, target = U.firebird},
    [H.lacus :: C.Hero] = {kind = kinds.secondarySkill, target = S.tactics},
    [H.monere :: C.Hero] = {kind = kinds.creature, target = U.psychicElemental},
    [H.erdamon :: C.Hero] = {kind = kinds.creature, target = U.earthElemental},
    [H.fiur :: C.Hero] = {kind = kinds.creature, target = U.fireElemental},
    [H.kalt :: C.Hero] = {kind = kinds.creature, target = U.waterElemental},
    [H.inteus :: C.Hero] = {kind = kinds.spell, target = spells.fireball},
    [H.aenain :: C.Hero] = {kind = kinds.creature, target = U.airElemental},
    [H.gelare :: C.Hero] = {kind = kinds.secondarySkill, target = S.learning},
    [H.adrienne :: C.Hero] = {kind = kinds.secondarySkill, target = S.fireMagic},
    [H.catherine :: C.Hero] = {kind = kinds.creature, target = U.swordsman},
    [H.kilgor :: C.Hero] = {kind = kinds.creature, target = U.behemoth},
    [H.lordHaartLich :: C.Hero] = {kind = kinds.creature, target = U.blackKnight},
    [H.roland :: C.Hero] = {kind = kinds.creature, target = U.swordsman},
    [H.xeron :: C.Hero] = {kind = kinds.creature, target = U.devil},
}

-- By the numbers of the heroes, from 1.
local pictures: {C.SpecialtyPicture} = {
    0, 160, 161, 3, 274, 162, 6, 164, 8, 9, 10, 11,
    163, 305, 14, 15, 16, 169, 15, 172, 20, 170, 173, 23,
    304, 25, 26, 8, 305, 295, 30, 171, 178, 301, 179, 16,
    276, 182, 177, 39, 40, 41, 292, 295, 180, 45, 46, 15,
    302, 190, 188, 185, 15, 186, 6, 189, 26, 57, 41, 10,
    300, 338, 62, 317, 193, 195, 196, 194, 197, 69, 102, 192,
    72, 73, 62, 296, 76, 77, 298, 156, 201, 6, 205, 202,
    204, 23, 206, 200, 308, 41, 62, 91, 296, 73, 4, 77,
    214, 6, 211, 213, 209, 212, 102, 210, 62, 281, 23, 46,
    108, 302, 145, 315, 219, 216, 217, 16, 220, 218, 303, 221,
    10, 41, 3, 8, 300, 62, 26, 299, 282, 322, 232, 303,
    231, 230, 229, 228, 136, 46, 138, 77, 140, 227, 298, 15,
    144, 145, 162, 147, 148, 215, 197, 151, 162, 151, 212, 191,
}

local function template(_: E.Configuring, _r: E.ConfiguringResult)
    local rules = W.game.rules
    for id = 0, H.last do
        rules:admit(id)
        local hero = templates[id]
        if not hero then continue end
        if hero.skills then
            local first, second = hero.skills[1], hero.skills[2]
            rules:openSkills(id, if first then first.id else -1, if first then first.rank else 0,
                if second then second.id else -1, if second then second.rank else 0)
        end
        if hero.book ~= nil then rules:openBook(id, hero.book, hero.spell or -1) end
        for _, troop in ipairs(hero.troops or {}) do
            rules:openTroops(id, troop.slot + 1, troop.unit, troop.low, troop.high)
        end
    end
end

-- The settings of the map follow, so its own skills, troops and spells for
-- a hero win.
local function preset(_: E.MapRead, _r: E.MapReadResult)
    for _, hero in ipairs(W.game.heroes) do
        local change = presets[hero.id]
        if not change then continue end
        for _, lesson in ipairs(change.skills or {}) do hero:setSkill(lesson.id, lesson.rank) end
        if not G.enabled("remagic") then
            for _, spell in ipairs(change.spells or {}) do
                if spell.known then hero:teach(spell.id) else hero:forget(spell.id) end
            end
            for i, value in ipairs(change.primary or {}) do hero:setPrimary(i - 1, value) end
        end
        for _, id in ipairs(change.gear or {}) do
            if not hero:wears(id) then hero:equip(id) end
        end
        if change.grandmaster then Careers.rank[change.grandmaster]:set(hero, Careers.promotion.grandmaster) end
        local chief = if change.ability then Commanders.of(hero) else nil
        if chief then
            chief.abilities = N.with(chief.abilities, assert(change.ability))
            Commanders.save(hero, chief)
        end
        for _, troop in ipairs(change.troops or {}) do
            hero.army:set(troop.slot + 1, troop.unit, G.roll(troop.low, troop.high))
        end
    end
end

local function champions(_: E.Configuring, _r: E.ConfiguringResult)
    local rules = W.game.rules
    for i, picture in ipairs(pictures) do
        local hero = i - 1
        local change = specialties[hero]
        if change then rules:specialty(hero, change.kind, change.target, U.none, U.none, 0, 0, 0) end
        rules:specialtyPicture(hero, picture)
    end
end

local intervals = {16, 15, 13, 12, 10, 7, 5}
local function specialist(level: number, tier: number, attack: number, defense: number)
    local grade = math.clamp(tier, 0, 6) + 1
    local experience = math.max(1, level)
    local function bonus(stat: number): number
        local growth = math.modf(experience * stat / (20 * grade))
        return A.amount(experience // 7 + 2 + growth, 1000)
    end
    return {
        attack = bonus(attack), defense = bonus(defense),
        damage = experience // intervals[grade], health = experience + 9,
    }
end

local function specialty(e: E.TroopStats, r: E.TroopStatsResult)
    local hero, creature = assert(e.hero), assert(e.creature)
    if not e.specialty or hero.specialty ~= kinds.creature or creature:is(C.trait.siegeWeapon)
        or G.enabled("creature_specialists") then
        return
    end
    r.replaced = true
    -- Upgrades inherit the specialty's original tier and combat skills.
    if hero.specialtySubject == U.firebird then
        r.health += math.clamp(2 * hero.level - 52, 0, 10000000)
        return
    end
    local original = assert(W.game:creature(hero.specialtySubject))
    local training = specialist(hero.level, original.tier - 1, original.attack, original.defense)
    local damage = math.min(1000, training.damage)
    r.attack += training.attack
    r.defense += training.defense
    r.low += damage
    r.high += damage
    r.health += math.min(10000000, A.percent(r.health, training.health))
    r.speed += 1
end

return table.freeze({
    template = template, preset = preset, champions = champions, specialty = specialty,
    specialist = specialist,
})
