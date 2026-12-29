"""Property checks for the game's mod entry points and option combinations."""
import itertools
import re

import schema


def descriptions(vm, records, rng):
    # Drive the same domains and byte limits as era_rules.cpp::description.
    # Check the target IDs in isolation so a second writer cannot hide a miss.
    groups = {
        "creature": {
            "es_battle_dwarves": [17], "es_cutthroats": [143], "es_demonic_rage": [49],
            "es_devils_sacrifice": [55, 153], "es_flesheaters": [59],
            "es_ghost_block": [60, 61, 170, 171], "es_gnoll_marauders": [99],
            "es_grand_maneuver": [19, 192], "es_halflings": [138], "es_interceptors": [169],
            "es_lizard_warriors": [101], "es_stunning_boars": [140], "wog_metamorphs": [165],
            "wog_piercing_shot": [2, 3], "wog_war_machines_2": [145, 147, 148],
            "wog_enhanced_monsters": None,  # many units, including the expanded roster
        },
        "artifact": {
            "es_armor_of_the_damned": [132], "es_backpack": [70, 71, 98, *range(109, 118), 140],
            "es_bargaining": [66, 67, 68], "es_buckler": [163],
            "es_critical_sorcery": [76, 77, 78, 139], "es_elemental_suppression": [63, 64, 65],
            "es_enhanced_resistance": [57, 58, 59], "es_health_artifacts": [94, 95, 96],
            "es_mana_recovery": [73, 74, 75], "es_nightly_scouting": [52, 53],
        },
        "skill": {
            "advanced_classes": range(28), "es_bargaining": [4], "es_critical_sorcery": [25],
            "es_economy": [13], "es_elemental_suppression": [11], "es_enhanced_resistance": [26],
            "es_experience_exchange": [18], "es_field_repairs": [10, 20, 27],
            "es_land_navigation": [5], "es_mana_recovery": [8], "es_medicine": [27],
            "es_necromancy": [12], "es_nightly_scouting": [3], "es_pathfinding": [0],
            "es_self_education": [21], "es_siege_mastery": [10], "wog_skill_text 1": range(28),
        },
        "singular": {"es_cutthroats": [143], "es_flesheaters": [59],
                     "wog_metamorphs": [165], "wog_piercing_shot": [2]},
        "artifactName": {"es_buckler": [163]},
        "building": {"es_cover_of_darkness": [4]},
    }
    groups["plural"] = groups["singular"]
    kinds = schema.records["Description"]["kind"].names.split()
    sizes = dict(creature=197, singular=197, plural=197, artifact=171, artifactName=171,
                 skill=28, building=9)
    original = b"{Original}\nExisting text"
    for label, modules in groups.items():
        ranks = range(4) if label == "skill" else (0,)
        for module, expected in modules.items():
            with vm.profile(module):
                affected = set()
                for ident, rank in itertools.product(range(sizes[label]), ranks):
                    e = records["Description"](kinds.index(label), ident, rank, -1,
                                               17 if label == "building" else -1,
                                               rng.randrange(2), rng.randrange(5))
                    text = vm.send("Description", e, text=original).text
                    if text == original:
                        continue
                    affected.add(ident)
                    short = label in ("singular", "plural", "artifactName") or (label == "skill" and not rank)
                    assert 0 < len(text) <= (39 if short else 511), (module, label, ident, rank)
                    assert not re.search(rb"@[a-zA-Z0-9_]+@", text), (module, ident, rank)
                assert affected and (expected is None or affected == set(expected)), (module, label, affected)
    for module, kind, target in (("es_remagic", 3, 55), ("es_creature_specialists", 1, 2),
                                  ("wog_specialization", 1, 146)):
        with vm.profile(module):
            for ability in (kind, 2):
                e = records["Description"](kinds.index("specialty"), 6, 0, ability, target)
                text = vm.send("Description", e, text=original).text
                assert (text != original) == (ability == kind) and 0 < len(text) <= 511


def landmarks_and_factions(vm, records, rng):
    sites = {
        "potion_fountains": [2, 30, 48], "mysterious_dwelling": [3], "junk_merchant": [8],
        "death_chamber": [15], "transformation_altar": [20], "summoning_stones": [21],
        "forgotten_shrine": [22], "battle_academy": [32], "palace_of_dreams": [33],
        "fishing_well": [49], "living_skull": [50], "market_of_time": [51],
        "artificer": [52], "adventure_cave": [57], "school_of_wizardry": [62],
        "emerald_tower": [65],
    }
    labels = {}
    for module, ids in sites.items():
        with vm.profile("wog_" + module):
            for i in range(1, 100):
                r = vm.send("Landmark", records["Landmark"](i))
                assert bool(r.name) == bool(r.hint) == (i in ids), (module, i)
                if i in ids:
                    assert i not in labels
                    labels[i] = (r.name, r.hint)
    # A combined profile must preserve the identity of each visit.
    with vm.profile(*("wog_" + name for name in sites)):
        for i in range(1, 100):
            r = vm.send("Landmark", records["Landmark"](i))
            assert (r.name, r.hint) == labels.get(i, (b"", b""))
    flags = dict(conflux_growth="conflux", eagle_eye_i="eagle", eagle_eye_ii="eagle",
                 estates_i="estates", estates_ii="estatesII", learning_i="learning",
                 resistance_i="resistance", resistance_ii="resistanceII", scouting_i="rogues",
                 specialization="specialty")
    for module, field in flags.items():
        with vm.profile("wog_" + module):
            for expanded in range(2):
                r = records["FactionSetupResult"]()
                for key in schema.records["FactionPolicy"]:
                    setattr(r.options, key, int(key != field and rng.randrange(2)))
                expected = records["FactionSetupResult"].from_buffer_copy(r)
                setattr(expected.options, field, 1)
                result = vm.send("FactionSetup", records["FactionSetup"](expanded), r)
                assert bytes(result) == bytes(expected), (module, expanded)
    with vm.profile("wog_conflux_growth", "wog_rampart_dragons"):
        for town, tier, expanded in itertools.product(range(9), range(7), range(2)):
            e = records["TownRoster"](town, tier, expanded)
            r = vm.send("TownRoster", e, basic=-1, upgrade=-1)
            dragons = town == 1 and tier == 6 and expanded
            assert (r.basic, r.upgrade) == ((134, 151) if dragons else (-1, -1))
            assert r.castleReduction == bool(dragons or (town == 8 and tier == 6))
    for module in ("wog_chest", "wog_chest_ii"):
        with vm.profile(module):
            for kind in range(8):
                r = vm.send("Coffers", records["Coffers"](kind))
                assert (r.traps, r.scrolls) == (module == "wog_chest", module == "wog_chest_ii")


def creature_tables(vm, records, rng, cases):
    # The WoG stack IDs include war machines and the second table above the
    # last Complete creature. Test the surrounding unchanged slots as well.
    bonuses = dict(battle_dwarves=17, cutthroats=143, flesheaters=59, gnoll_marauders=99,
                   halflings=138, interceptors=169, lizard_warriors=101, stunning_boars=140)
    for name, target in bonuses.items():
        with vm.profile("es_" + name):
            for i in range(197):
                value = rng.randrange(100, 30000)
                e = records["Creature"](id=i, expanded=True)
                r = vm.send("Creature", e, morale=True, fight=value)
                expected = value + value * (10 if target == 140 else 5) // 100
                assert r.fight == (expected if target == i else value)
                assert r.morale == (i != target or target != 143)

    with vm.profile("es_devils_sacrifice", "es_ghost_block", "wog_piercing_shot"):
        for i in range(max(197, cases)):
            unit = i % 197
            hp, shots, spells = rng.randrange(12, 400), rng.randrange(30), rng.randrange(4)
            e = records["Creature"](id=unit, expanded=True)
            r = vm.send("Creature", e, hitPoints=hp, shots=shots, casts=spells, attack=7,
                        defense=9, minDamage=3, maxDamage=5, twice=True)
            assert r.casts == spells + {55: 1, 153: 2}.get(unit, 0)
            assert r.hitPoints == {60: 2 * (hp // 3), 61: 5 * (hp // 6)}.get(unit, hp)
            stats = (r.attack, r.defense, r.maxDamage, r.shots, r.twice)
            assert stats == ((9, 10, 7, shots // 2, 0) if unit == 3 else (7, 9, 5, shots, 1))
    for module, damage, life in (("advanced_classes", (3, 5), (150, 150)),
                                 ("wog_war_machines_2", (4, 6), (150, 150)),
                                 ("wog_warfare", (2, 3), (750, 75))):
        with vm.profile(module):
            for unit in range(145, 150):
                r = vm.send("Creature", records["Creature"](id=unit),
                            hitPoints=75, minDamage=2, maxDamage=3)
                assert (r.minDamage, r.maxDamage) == (damage if unit == 146 else (2, 3))
                assert r.hitPoints == (life[unit-147] if unit in (147, 148) else 75)
    with vm.profile("mixed_neutrals"):
        for i in range(9):
            r = vm.send("Creature", records["Creature"](id=150+i, expanded=True), town=-1)
            assert r.town == i
    for setting in (0, 1, 7):
        with vm.profile(f"wog_rebalanced_factions {setting}"):
            for neutral, shots in itertools.product(range(2), (0, 9, 10, 11, 24)):
                e = records["Creature"](id=138)
                e.policy.neutral = neutral
                r = vm.send("Creature", e, defense=2, speed=5, shots=shots, maxDamage=3)
                enabled = setting & 1 and not neutral
                assert (r.defense, r.speed, r.shots, r.maxDamage) == (
                    (4, 6, max(0, shots-10), 2) if enabled else (2, 5, shots, 3))
            for neutral, rampart, unit in itertools.product(range(2), range(2), (29, 138, 133, 134, 135)):
                e = records["HillFort"](creature=unit)
                e.policy.neutral, e.policy.rampart = neutral, rampart
                r = vm.send("HillFort", e, upgrade=-1)
                options = {29: 138, 138: 29}
                if not rampart:
                    options.update({133: 134, 134: 135, 135: 133})
                upgrade = options.get(unit, -1) if setting & 1 and not neutral else -1
                assert (r.upgrade, r.free) == (upgrade, upgrade in (133, 134, 135))
            for specialty in range(2):
                e = records["Champion"](hero=17)
                e.policy.specialty = specialty
                r = vm.send("Champion", e, kind=-1, alternate=-1, upgrade=-1)
                assert (r.kind, r.alternate, r.upgrade) == (
                    (6, 16, 17) if setting & 2 and not specialty else (-1, -1, -1))
    with vm.profile("wog_neutral_town"):
        for hero, neutral in itertools.product(range(156), range(2)):
            e = records["Recruits"](hero=hero, day=1)
            e.policy.neutral = neutral
            r = vm.send("Recruits", e)
            if neutral and 128 <= hero <= 143:
                assert list(zip(r.unit, r.low, r.high)) == [(138, 30, 45), (140, 2, 6), (-1, 0, 0)]
            else:
                assert not any(bytes(r))


def initial_options(vm, records, rng):
    for setting in range(16):
        for source in ("wog_neutral_units", "difficulty_neutrals"):
            with vm.profile(f"{source} {setting}", "wog_war_machines_3"):
                for loading in range(2):
                    e = records["Scenario"](loading=loading)
                    r = vm.send("Scenario", e, portrait=-1, maxHeroes=8, maxSkills=8)
                    expected = ((bool(setting & 4), bool(setting & 8)) if source == "wog_neutral_units"
                                else (setting != 0, True))
                    assert r.upgradedTent and (r.wildStacks, r.guardGrowth) == expected
        with vm.profile(f"wog_hero_bars {setting & 3}", f"wog_message_settings {setting}",
                        "wog_signs", "wog_quick_combat"):
            r = vm.send("MapOptions")
            assert r.movement == bool(setting & 1) and r.mana == bool(setting & 2)
            assert r.signs and r.quickChoice and r.messages and r.muted == setting
    with vm.profile("advanced_classes"):
        for loading in range(2):
            r = vm.send("Scenario", records["Scenario"](loading=loading), disableEagleEye=True,
                        portrait=-1, maxHeroes=8, maxSkills=8)
            assert r.advanced and not r.disableEagleEye and (r.moraleMin, r.moraleMax) == (-10, 6)

    # Individual world switches, the default, and all options together.
    switches = ("dwellings", "elite", "banks", "hives", "creatures", "ghosts", "artifacts",
                "terrain", "scrolls", "announce")
    for setting in (0, 127, 1023, *(1 << i for i in range(len(switches)))):
        with vm.profile(f"wog_world {setting}"):
            for expanded, trained, commanders in itertools.product(range(2), repeat=3):
                r = vm.send("WorldPlan", records["WorldPlan"](expanded, trained, commanders))
                for i, key in enumerate(switches):
                    available = expanded or key in ("hives", "terrain", "scrolls", "announce")
                    assert getattr(r, key) == bool(available and setting & (1 << i))
                e = records["MapOptions"](True, trained, commanders)
                out = records["MapOptionsResult"]()
                expected = [rng.randrange(-1, 2) for _ in out.artifacts]
                out.artifacts[:] = expected
                if setting & 64:
                    for i in range(141, 161):
                        if i <= 143 or (commanders and 146 <= i <= 155) or i >= 156:
                            expected[i] = max(0, expected[i])
                    if not trained:
                        expected[156] = 1
                assert list(vm.send("MapOptions", e, out).artifacts) == expected

    with vm.profile("es_mana_recovery", "wog_enhanced_artifacts", "wog_hourglass", "wog_world 64"):
        for i in range(171):
            price = rng.randint(1, 9999)
            r = vm.send("Artifact", records["Artifact"](i), cost=price, rarity=0, spell=-1)
            assert r.cost == {73: 1000, 74: 2000, 75: 3000, 85: 2 * price,
                              103: 5000, 104: 4000}.get(i, price)
            if i in (75, 85) or 146 <= i <= 154:
                assert r.rarity == 2
            if i in (103, 104, 155, 157):
                assert r.rarity == 3
    with vm.profile("advanced_classes"):
        for i, delta in ((135, (3, 3, 2, 2)), (161, (1, 1, 1, 1)), (162, (6, -3, -3, -3)),
                         (167, (-1, -1, -1, -1)), (168, (0, 0, 0, 0)), (170, (0, 0, 3, 3))):
            start = [rng.randint(-5, 5) for _ in range(4)]
            out = records["ArtifactResult"](spell=-1)
            out.stats[:] = start
            r = vm.send("Artifact", records["Artifact"](i), out)
            assert list(r.stats) == [a+b for a, b in zip(start, delta)]


def mixed_rosters(vm, records, rng, cases):
    # A full title and seven stacks can take 751 bytes, even though each
    # name fits its 83-byte input field. No line may disappear on right click.
    with vm.profile("mixed_neutrals", "mix_view 2"):
        for i in range(max(8, cases)):
            n = 7 if i == 0 else rng.randrange(1, 8)
            size = 83 if i == 0 else rng.randrange(1, 84)
            name = b"H" * size
            e = records["MixView"](0, 4095, 100, False, name)
            lines = [b"{" + name + b"}", b""]
            for j in sorted(rng.sample(range(7), n)):
                e.units[j] = j
                e.names[j].value = bytes([65+j]) * size
                e.counts[j] = 2147483647 if i == 0 else rng.randint(1, 4095)
                lines.append(b"%d %s" % (e.counts[j], e.names[j].value))
            r = vm.send("MixView", e)
            assert r.exact and not r.single and r.text == b"\n".join(lines)
            assert not vm.send("MixView", e, hide=True).text
            e.hint = True
            hint = vm.send("MixView", e)
            assert not hint.exact and hint.text.endswith(b" " + name) and b"\n" not in hint.text
    with vm.profile("mixed_neutrals"):
        for i in range(max(8, cases)):
            # Full survival, a complete loss and partial retreats. Multiples
            # of the starting count avoid rounding the reference strength.
            n = rng.randint(1, 2047)
            e = records["MixResult"](count=2*n)
            for j, power in enumerate((5, 15)):
                for army in (e.original, e.survivors):
                    army[j].unit, army[j].fight, army[j].count = j, power, n
            assert vm.send("MixResult", e).count == 2*n
            e.survivors[0].count = e.survivors[1].count = n//2
            assert vm.send("MixResult", e).count == 2*(n//2)
            e.survivors[0].count = e.survivors[1].count = 0
            assert not vm.send("MixResult", e).count


def stack_abilities(vm, records, rng):
    with vm.profile("ac_ballista_blind", "ac_santa_guards", "ac_necromancy_limit"):
        for unit, hero, blind in itertools.product((145, 146, 147), (-1, 0, 155), (0, 1, 99)):
            e = records["FiringEffect"](unit, 0, hero, blind)
            assert vm.send("FiringEffect", e).preserveBlind == (unit == 146 and hero >= 0 and blind > 0)
        for santa, neutral, hp, shots in itertools.product((172, 173), range(2), (1, 74, 75), (0, 1, 24)):
            e = records["Retinue"](santa, 1, neutral, hp, shots)
            r = vm.send("Retinue", e)
            assert (r.hp, r.shots) == ((2, int(shots > 0)) if santa == 173 and neutral and hp < 75 else (0, 0))
        for unit, count, magic in itertools.product((172, 173), (0, 1, 100, 429496729, 429496730), (15, 16)):
            e = records["StackSpell"](unit, count, magic, 25)
            r = vm.send("StackSpell", e, spell=-1, damage=25)
            ice = unit == 173 and count > 0
            assert r.spell == (16 if ice else -1)
            assert r.damage == (min(2147483647, count * 5) if ice and magic == 16 else 25)
        for initial in (799, 800, 14999, 15000, 15001, 50000):
            for unit, active, attack, skill in itertools.product((55, 56, 57), range(2), range(2), (0, 3)):
                surviving = rng.randint(0, initial)
                e = records["RaiseArmy"](0, skill, unit, initial, surviving, active, attack)
                gain = 2 * initial
                r = vm.send("RaiseArmy", e, gain=gain)
                if active and attack and skill and unit in (56, 57) and initial >= 800 and initial != 15000:
                    assert surviving + r.gain == initial + initial // (20 if initial > 15000 else 10)
                    assert vm.send("RaiseArmy", e, gain=1).gain == 1
                else:
                    assert r.gain == gain

    with vm.profile("es_cutthroats", "es_death_stare", "es_halflings", "wog_tactics"):
        for unit, alive, target, morale in itertools.product((142, 143), range(2), range(2), range(2)):
            e = records["AfterMelee"](unit, 0, alive, target, morale)
            r = vm.send("AfterMelee", e)
            assert r.anotherTurn == bool(r.notice) == (unit == 143 and alive and not target and not morale)
        for unit in range(197):
            assert vm.send("BattleMode", records["BattleMode"](unit)).toggle == (unit == 103)
            for indirect in range(2):
                e = records["Damage"](defender=unit, indirect=indirect, original=10, unitHp=4)
                r = vm.send("Damage", e, damage=10)
                assert r.evade == bool(r.blockLog) == (unit == 138 and indirect)
        for rank in range(4):
            r = vm.send("FieldTactics", records["FieldTactics"](rank))
            assert r.replace and r.speed == rank

    with vm.profile("wog_piercing_shot"):
        for value in range(101):
            for unit, divisor, flat in ((2, 10, 0), (3, 5, 3)):
                for aimed in range(2):
                    e = records["Defense"](0, unit, value, aimed)
                    defense = max(0, value - flat - value // divisor) if aimed else value
                    expected = defense - flat - int((defense - flat) / divisor)
                    assert vm.send("Defense", e, value=value).value == expected
    with vm.profile("wog_enhanced_monsters"):
        for roll, count in itertools.product(range(100), (1, 2)):
            e = records["MonsterRecovery"](144, count, 2, roll)
            r = vm.send("MonsterRecovery", e, spell=-1)
            assert r.revive == (count == 1) and r.wound == (1 + roll % 31 if count == 1 else 0)
            for unit in (110, 111):
                e.unit = unit
                assert vm.send("MonsterRecovery", e, spell=-1).healing == (20 if unit == 110 else 30)


def weekly_and_map_rules(vm, records, rng, cases):
    with vm.profile("difficulty_guards", "difficulty_neutrals 2"):
        for day, guard in itertools.product((1, 8, 15), (0, 1, 2, 4, 8, 64, 256, 512, 839)):
            e = records["ChallengeWeek"](records["Challenge"](day, 0, guard))
            r = vm.send("ChallengeWeek", e)
            army_flags = 4 | (8 | 256 if day == 1 else 1 | 2 | 64)
            assert r.armies == bool(guard & army_flags)
            assert r.banks == (day == 1 and bool(guard & 512))
            assert r.upgrade == (day > 1 and bool(guard & 64))
    with vm.profile("es_bounty_hunting"):
        for _ in range(cases):
            e = records["RogueDay"]()
            e.tier[:] = [rng.randrange(-1, 8) for _ in range(7)]
            e.rolls[:] = [rng.randrange(60) for _ in range(7)]
            r = vm.send("RogueDay", e)
            assert r.experience == 300 and r.grant.gold == 1000
            assert r.grant.wood == r.grant.ore == 2
            assert r.grant.mercury == r.grant.crystal == r.grant.gems == r.grant.sulfur == 1
            for tier, roll, gain in zip(e.tier, e.rolls, r.increase):
                assert gain == (roll % (5 - tier) if 0 <= tier < 4 else 0)
    with vm.profile("es_randomizer"):
        for human, difficulty, effect in itertools.product(range(2), range(5), range(22, 61)):
            threshold = [240, 300, 390, 480, 600][difficulty] if human else 300
            for roll in (threshold-1, threshold):
                e = records["Hindrance"](human, difficulty, roll, effect)
                r = vm.send("Hindrance", e)
                if roll == threshold:
                    assert not any(bytes(r))
                else:
                    assert r.duration == 999 and r.lock == (effect == 36)
                    assert r.mana == (3 if effect == 27 else 0)
                    assert r.movement == (50 if effect == 49 else 0)
                    assert r.gold == (50 if effect == 35 else 0)
                    assert any(r.unavailable) == (effect not in (27, 35, 36, 49))
                    if effect == 38:
                        assert r.unavailable[0] == 49
    with vm.profile("wog_emerald_tower"):
        for i in range(1, 77):
            e = records["SpeciesTitle"](id=i)
            e.acquired[:] = [rng.randrange(2) for _ in e.acquired]
            r = vm.send("SpeciesTitle", e)
            assert r.prefix and len(r.details.split(b", ") if r.details else []) == sum(e.acquired)
    with vm.profile("wog_hourglass"):
        for win, stat, power, empty in itertools.product(range(2), (94, 95), (0, 1, 2, 249, 250), range(2)):
            e = records["Offering"](win, stat, power, empty)
            r = vm.send("Offering", e)
            assert r.increase == (win and stat < 95) and r.imps == 3 * empty
            assert r.cost + r.surrenderItem == 1 and r.cost == (2 <= power <= 249)
            assert r.devils == 3 * r.surrenderItem and r.notice


def ai_economy(vm, records, rng, cases):
    maximum = 2147483647
    with vm.profile("ai_behavior"):
        for prev, spent, visits in itertools.product((2, 1000), (0, 1, 2), range(4)):
            e = records["AIPassage"](prev, prev-spent, visits)
            r = vm.send("AIPassage", e)
            assert r.visits == (min(visits+1, 3) if spent == 1 else 0)
            assert r.stop == (spent == 1 and visits >= 2)
        for i in range(max(2, cases)):
            e = records["AITreasury"](phase=i%2)
            cap = (120, 80, 120, 80, 80, 80)
            e.funds[:6] = [rng.randrange(limit - 2, 2 * limit) for limit in cap]
            e.funds[6] = maximum-1 if i == 1 else rng.randrange(10000)
            r = records["AITreasuryResult"]()
            r.funds[:] = e.funds[:]
            vm.send("AITreasury", e, r)
            proceeds = 0
            for j, limit in enumerate(cap):
                assert r.funds[j] == (min(limit, e.funds[j]) if e.phase else e.funds[j])
                proceeds += (e.funds[j] - r.funds[j]) * (75 if j in (0, 2) else 150)
            assert r.funds[6] == min(maximum, e.funds[6]+proceeds)

            e = records["AIRecovery"](recover=rng.choice((0, 1, 50, 99, 100)))
            out = records["AIRecoveryResult"]()
            for j in range(7):
                old, now = e.original[j], e.survivors[j]
                old.unit = now.unit = out.units[j] = j*2
                old.tier = now.tier = j
                old.count = rng.randint(1, 5000)
                now.count = out.counts[j] = rng.randrange(old.count + 1)
            r = vm.send("AIRecovery", e, out)
            for j, (old, now) in enumerate(zip(e.original, e.survivors)):
                lost = old.count - now.count
                recoverable = lost * (2+j) // (3+j) if j < 3 else lost
                assert r.units[j] == old.unit
                assert r.counts[j] == now.count + recoverable * e.recover // 100
    with vm.profile("ai_troops"):
        for level, hero, last, stack in itertools.product((1, 2, 3, 6), range(2), range(2), (0, 1, 11)):
            e = records["AILink"](unit=1, count=stack, level=level, upgrade=-1, base=0,
                                  upgrades=2, hero=hero, last=last)
            e.targets[:] = [-1] * 7
            # Existing compatible stacks take priority over an empty earlier slot.
            e.targets[5], e.size[5] = 0, maximum-4
            r = vm.send("AILink", e, slot=-1, unit=-1)
            available = max(0, stack - int(level < 3 or (hero and last)))
            assert r.count == min(4, available)
            assert (r.slot, r.unit, r.pay) == ((5, 1, True) if available else (-1, -1, False))
            e.targets[5], e.size[5] = -1, 0
            r = vm.send("AILink", e, slot=-1, unit=-1)
            assert r.count == available and r.slot == (0 if available else -1) and not r.pay
    with vm.profile("ai_artifacts"):
        for item, phase in itertools.product((70, 72, 98), range(3)):
            e = records["AIItem"](id=item, cost=15000, day=1, phase=phase, combination=-1, piece=-1)
            e.worn[:] = [-1] * 19
            r = vm.send("AIItem", e)
            assert r.trade and r.keep and r.sale == 6000
            assert r.worth == ((15000 if phase == 0 else 0) if item == 72 else (90000 if phase == 1 else 0))
    with vm.profile("human_ai"):
        for _ in range(cases):
            e = records["AIHero"](hero=rng.randrange(156), level=rng.randint(1, 74))
            e.primary[:] = [rng.randrange(1, 40) for _ in range(4)]
            base = vm.send("AIHero", e)
            # Raising Attack and Defense by two adds three each. Spell Power
            # always adds one. Knowledge has diminishing returns beyond 18.
            for j, step in enumerate((2, 2, 1, 2)):
                e.primary[j] += step
                r = vm.send("AIHero", e)
                e.primary[j] -= step
                gain = (3, 3, 1, 1 if e.primary[3] >= 18 else 2)[j]
                assert base.specialty == r.specialty and base.worth + gain == r.worth


def class_progression(vm, records, rng, cases):
    with vm.profile("advanced_classes"):
        for hero in range(156):
            e = records["HeroTemplate"](hero)
            out = records["HeroTemplateResult"](spell=-1)
            out.skills[:] = [-1, -1]
            out.unit[:] = [-1]*3
            r = vm.send("HeroTemplate", e, out)
            assert all(lo <= hi for lo, hi in zip(r.low, r.high))
            assert r.book or r.spell == -1
            if hero in (3, 4):
                assert tuple(r.skills) == ((5, 4) if hero == 3 else (13, 6))
                assert tuple(r.ranks) == (1, 1)
            elif hero == 5:
                assert (r.unit[2], r.low[2], r.high[2]) == (6, 2, 3)

        for skill, rank in itertools.product(range(28), range(1, 6)):
            text = vm.send("SkillStudy", records["SkillStudy"](skill, rank)).text
            assert text and len(text) <= 511
            if rank <= 3:
                e = records["Description"](2, skill, rank, -1, -1)
                assert text == vm.send("Description", e).text
        for surface in range(13):
            result = records["TerrainCostResult"]()
            result.cost[:] = [175, 150, 125, 100]
            prices = vm.send("TerrainCost", records["TerrainCost"](surface), result)
            assert tuple(prices.cost) == (175, 150, 115 if surface == 4 else 125, 100)

        for limit in (8, 9, 10, 28):
            for hero in (0, 3, 25, 155):
                e = records["CareerReview"](hero=hero, level=30, human=True, limit=limit,
                                            commander=16, answer=-1, wait=True)
                for i in rng.sample(range(28), 8):
                    e.skills[i] = rng.randrange(1, 6)
                r = vm.send("CareerReview", e)
                assert list(r.thresholds) == ([10, 20, 35, 58] if limit < 10 else [20, 30, 45, 72])
                for kills in (24, 25, 49, 50):
                    e.kills = kills
                    again = vm.send("CareerReview", e)
                    assert [b-a for a, b in zip(r.points, again.points)] == [kills//25]*3
        for hero, level in itertools.product((24, 25, 26), range(48, 52)):
            e = records["CareerLevel"](hero, 3, level, True, limit=8)
            e.roll[:] = [rng.randrange(32768) for _ in range(6)]
            r = vm.send("CareerLevel", e)
            assert r.power == (2 if hero == 25 and level == 50 else 0)

        for rank, enemy, again in itertools.product(range(6), range(2), range(2)):
            e = records["Nobility"](week=2, last=1+again, enemy=enemy)
            e.units[:] = [0, 2, 4, -1, 8, 10, 12]
            e.leader.career.skills[5] = rank
            e.leader.career.path, e.leader.career.level = 4, rank
            r = vm.send("Nobility", e)
            assert not r.bonus[3]
            if enemy:
                assert r.plunder == (rank >= 4) and r.gold == {4: 8000, 5: 15000}.get(rank, 0)
                assert r.bonus[6] == {4: 2, 5: 4}.get(rank, 0)
            else:
                assert not r.plunder and not r.gold
                assert r.bonus[0] == (0 if again else [0, 6, 9, 14, 20, 25][rank])

        for won, lost, grade in itertools.product(range(2), range(8), range(4)):
            e = records["EquipmentCare"](won=won, lost=lost, day=1)
            e.plan.levels[10] = grade
            r = vm.send("EquipmentCare", e, unit=-1, artifact=-1)
            restored = lost if won and grade else 0
            assert r.restore == restored
            assert r.cost == (300 * bin(restored).count("1") if grade == 1 else 0)
            assert r.improved == (2 * bin(restored).count("1") if grade == 3 else 0)

        for i in range(cases):
            level = rng.randint(1, 75)
            e = records["OfficerStrike"](health=10, before=1000, damage=rng.randint(0, 2000),
                                         shooting=i%2, living=True)
            e.targetHP = max(0, e.before - e.damage)
            e.officer.level, e.officer.faction = level, 0
            e.officer.traits[6] = 100
            e.officer.path = 9
            e.rolls[0] = rng.randrange(100)
            r = vm.send("OfficerStrike", e, raised=-1)
            effective = min(e.before, e.damage) // (2 if e.shooting else 1)
            assert r.experience == effective*(200 + 5*level)//100
            assert r.kill == (e.rolls[0] < 33)

            t = records["OfficerTraining"](speed=rng.randrange(10), resistance=rng.randrange(101))
            t.officer.level, t.officer.spell = level, -1
            t.officer.traits[:] = [100] * len(t.officer.traits)
            t.leader.hero, t.leader.level = 4, level
            result = records["OfficerTrainingResult"]()
            s = result.stats
            s.hp, s.speed, s.resistance, s.casts = 75, 12, 35, 3
            s.low, s.high, s.power = 2, 5, 4
            r = vm.send("OfficerTraining", t, result)
            assert (r.stats.hp, r.stats.speed, r.stats.casts) == (75, 12+t.speed, 2)
            assert r.stats.resistance == min(100, 35+t.resistance)
            assert r.regenerate == 5+level//2
