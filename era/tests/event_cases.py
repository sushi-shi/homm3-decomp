"""Property checks for the game's mod entry points and option combinations."""
import itertools
import re

import schema
import texts


def grand_elf_upgrades():
    # 53 wog 895,933 sets Sylvan Centaurs immediately. Option 820 line 17
    # selects Sharpshooters before option 997 lines 24–39 read the upgrade.
    for mods, upgrade in (((), None), (("wog_extended_upgrades",), 192),
                          (("es_additional_upgrades",), 137),
                          (("wog_extended_upgrades", "es_additional_upgrades"), 137)):
        for mask in (0, 512):
            yield (f"wog_options {mask}", *mods), upgrade, mask == 512 or upgrade == 192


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
    # option 787, lines 40-58: the texts of WoG's two options follow the new one,
    # and line 27 turns WoG's own recovery off.
    with vm.profile("es_mana_recovery", "wog_mysticism", "wog_mysticism_ii", "wog_skill_text"):
        for rank in range(1, 4):
            e = records["Description"](kinds.index("skill"), 8, rank, -1, -1, 0, 0)
            text = vm.send("Description", e, text=original).text
            assert b"%d%% (minimum of %d)" % (3 * rank, rank) in text
            assert (text.count(b"Learn"), b"-%d0%% to enemy spell points" % (rank + 1) in text) == (rank, True)
        recovery = records["ManaRecovery"](phase=1, mana=1, maximum=200, mysticism=3)
        assert vm.send("ManaRecovery", recovery).mode == 2
        recovery.phase = 2
        assert vm.send("ManaRecovery", recovery, mana=1).mana == 1
    for others, _, centaurs in grand_elf_upgrades():
        with vm.profile("es_grand_maneuver", *others):
            for ident, able in (19, 1), (192, centaurs):
                e = records["Description"](kinds.index("creature"), ident, 0, -1, -1, 0, 0)
                assert (vm.send("Description", e, text=original).text != original) == able, (others, ident)
    # WoG option 39 projects the current specialty on HeroSheet.
    for module, kind, target in ("es_remagic", 3, 55), ("es_creature_specialists", 1, 2):
        with vm.profile(module):
            for ability in (kind, 2):
                e = records["Description"](kinds.index("specialty"), 6, 0, ability, target)
                text = vm.send("Description", e, text=original).text
                assert (text != original) == (ability == kind) and 0 < len(text) <= 511
    with vm.profile("es_creature_specialists"):
        # Conversion changes the description only when the new specialty takes effect.
        for hero, ability in ((128, 4), (6, 1)):
            chosen = vm.send("Champion", records["Champion"](hero=hero, ability=ability, subject=115), kind=-1)
            if ability == 4:
                assert chosen.kind == 1 and chosen.afterMap
            e = records["Description"](kinds.index("specialty"), hero, 0, 1, 115)
            text = vm.send("Description", e, text=original).text
            assert b"attack skill for every odd level" in text
            assert b"defense skill for every even level" in text
            if ability == 4:
                assert text == chosen.detail
                e.ability = 4
                assert vm.send("Description", e, text=original).text == original
        for level, attack, defense in ((1, 1, 0), (2, 1, 1), (3, 2, 1)):
            r = vm.send("CreatureSpecialty", records["CreatureSpecialty"](level, 115, False))
            assert (r.attack, r.defense) == (attack, defense)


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
                assert bool(r.name) == (i in ids) and (r.name or not r.hint), (module, i)
                if i in ids:
                    assert i not in labels
                    labels[i] = (r.name, r.hint)
    # A combined profile must preserve the identity of each visit.
    with vm.profile(*("wog_" + name for name in sites)):
        for i in range(1, 100):
            r = vm.send("Landmark", records["Landmark"](i))
            assert (r.name, r.hint) == labels.get(i, (b"", b""))
    # What the script of option 198 asks for, lines 16 to 27 of "41 wog - rebalanced factions.erm".
    flags = dict(conflux_growth="conflux", eagle_eye_i="eagle", eagle_eye_ii="eagle",
                 estates_i="estates", estates_ii="estatesII", learning_ii="learning",
                 resistance_i="resistance", resistance_ii="resistanceII",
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
    # Line 16 switches option 189 off when option 67 is on.
    with vm.profile("wog_conflux_growth", "wog_neutral_town"):
        assert not vm.send("TownRoster", records["TownRoster"](8, 6, 1), basic=-1, upgrade=-1).castleReduction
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
                                 ("wog_warfare", (2, 3), (75, 75))):
        with vm.profile(module):
            for unit in range(145, 150):
                r = vm.send("Creature", records["Creature"](id=unit),
                            hitPoints=75, minDamage=2, maxDamage=3)
                assert (r.minDamage, r.maxDamage) == (damage if unit == 146 else (2, 3))
                assert r.hitPoints == (life[unit-147] if unit in (147, 148) else 75)
    with vm.profile("mixed_neutrals"):
        for i in range(9):
            # Difficulty applies this proposal only after the player confirms the map options.
            r = vm.send("Creature", records["Creature"](id=150+i, expanded=True), town=-1, mixTown=-1)
            assert (r.mixTown, r.town) == (i, -1)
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


def initial_options(vm, ref, records, rng):
    for setting in range(16):
        for source in ("wog_neutral_units", "difficulty_neutrals"):
            with vm.profile(f"{source} {setting}", "wog_war_machines_3"):
                for loading in range(2):
                    e = records["Scenario"](loading=loading)
                    r = vm.send("Scenario", e, portrait=-1, maxHeroes=8, maxSkills=8)
                    # The Difficulty Mod turns 235 on from its third bank level.
                    level = min(setting & 7, 6)
                    expected = ((bool(setting & 4), bool(setting & 8)) if source == "wog_neutral_units"
                                else (level > 0, level >= 2))
                    strength = records["MapScan"](stage=schema.siteStage.names.split().index("strength"))
                    strength.options.neutrals = -1
                    scan = vm.send_one(source, "MapScan", strength)
                    assert r.upgradedTent and (bool(scan.count), r.guardGrowth) == expected
                    if scan.count:
                        assert (scan.kinds[0], scan.compare) == (54, 154)
        with vm.profile(f"wog_hero_bars {setting & 3}", f"wog_message_settings {setting}",
                        "wog_signs", "wog_quick_combat"):
            r = vm.send("MapOptions")
            assert r.messages and r.muted == setting
            prep=records["BattlePrepare"](stage=2, leftHuman=1, show=1)
            assert vm.send_one("wog_quick_combat","BattlePrepare",prep).mode == 5
            prep.show=0
            assert not vm.send_one("wog_quick_combat","BattlePrepare",prep).mode
            for spells in range(2):
                bar = vm.send("HeroBar", records["HeroBar"](spells=spells, points=700, visited=spells, name=b"Gem"))
                shown = bool(setting & (2 if spells else 1))
                assert bar.text.startswith(b"Gem's remaining") == shown
                assert bar.label == (b"700 Movement Points" if shown and not spells else b"")
            assert vm.send("SignPost").title == b"Enter new message for Sign Post"
            menu = vm.send("MessageMenu")
            assert not menu.none and menu.title == b"Message Disabling"
            assert b"Quick Combat" in menu.rows[2].value
    for bitset in range(16):
        scripts = ("wog_sorcery", "wog_cards_of_prophecy", "wog_quick_combat", "wog_bank")
        selected = [s for i,s in enumerate(scripts) if bitset & 1 << i]
        with vm.profile("wog_message_settings", *selected):
            menu = vm.send("MessageMenu")
            assert bool(menu.title) == bool(selected)
            assert menu.none.startswith(b"{Message Disabling}") == (not selected)
            assert [bool(line.value) for line in menu.rows] == [s in selected for s in scripts]
    with vm.profile("advanced_classes"):
        for loading in range(2):
            r = vm.send("Scenario", records["Scenario"](loading=loading), disableEagleEye=True,
                        portrait=-1, maxHeroes=8, maxSkills=8)
            assert r.advanced and not r.disableEagleEye and (r.moraleTop, r.moraleRoll, r.badMoraleRoll) == (6, 33, 10)

    # Individual world switches, the default, and all options together.
    # Dwellings, elite dwellings, banks and hives have their own event.
    switches = {4: "monsters", 5: "monsters", 6: "artifacts", 7: "terrain", 8: "scrolls"}
    for setting in (0, 127, 1023, *(1 << i for i in range(10))):
        with vm.profile(f"wog_world {setting}"):
            for trained, commanders in itertools.product(range(2), repeat=2):
                r = vm.send("WorldPlan", records["WorldPlan"](trained))
                on = {name for bit, name in switches.items() if setting & 1 << bit}
                assert {name for name in switches.values() if getattr(r, name)} == on
                assert r.banners == (trained and "artifacts" in on)
                # Option 248, lines 556 to 574 of "78 wog - wogify.erm".
                for box, key, image in (r.before, "before", b"wogoption2.bmp"), (r.after, "after", b"wogoption.bmp"):
                    parts = [box.text, box.caption, box.hints[0].value, box.images[0].value]
                    assert parts == ([ref.say(f"wog.248.{key}.{part}") for part in ("top", "below", "hint")] + [image]
                                     if setting & 512 else [b""] * 4)
                e = records["MapOptions"](True, trained, commanders)
                out = records["MapOptionsResult"]()
                expected = [rng.randrange(-1, 2) for _ in out.artifacts]
                out.artifacts[:] = expected
                if setting & 64:
                    # The program bans 141 to 143 from the start (0x44CCCB), and no script lifts that.
                    for i in range(146 if commanders else 156, 161):
                        expected[i] = max(0, expected[i])
                    if not trained:
                        expected[156] = 1
                    # "53 wog - map options.erm" line 434 bans the axe always. WoGification alone places it.
                    expected[158] = 1
                assert list(vm.send("MapOptions", e, out).artifacts) == expected

    with vm.profile("es_mana_recovery", "wog_enhanced_artifacts", "wog_hourglass", "wog_world 64"):
        for i in range(171):
            price = rng.randint(1, 9999)
            r = vm.send("Artifact", records["Artifact"](i), cost=price, rarity=0, spell=-1)
            assert r.cost == {73: 1000, 74: 2000, 75: 3000, 85: 2 * price,
                              103: 5000, 104: 4000}.get(i, price)
            if i in (75, 85):
                assert r.rarity == 2
            if i in (103, 104, 155, 157):
                assert r.rarity == 3
    # Lines 81 to 98 and 20126 to 20231: the places, the classes and 1000 more for each. What a piece
    # gives comes when the hero puts it on (ensembles).
    source = next(p for p in ref.sources("advanced_classes") if p.name == "advanced classes skills.erm").read_text("latin1")
    table = {kind: {int(i): int(value) for i, value in re.findall(rf"^!#UN:A(\d+)(?:/0 A\1)?/{kind}/(\d+);", source, re.M)}
             for kind in (2, 3)}
    assert len(table[2]) == 10 and len(table[3]) == 27
    # 20170 names 49 in place of the Bag and 116 in place of the Purse.
    assert table[3][49] == table[3][116] == 4 and 117 not in table[3]
    # The Badge keeps its own earlier change at 20148.
    table[3][117] = table[3][116]
    with vm.profile("advanced_classes"):
        for i in range(171):
            price, rarity = rng.randint(0, 9999), rng.randrange(6)
            r = vm.send("Artifact", records["Artifact"](i), cost=price, rarity=rarity, spell=-1)
            assert (r.cost, r.slot) == (price + 1000, table[2].get(i, 0)) and not any(r.stats)
            assert r.rarity == (table[3][i].bit_length() - 1 if i in table[3] else rarity), i
            assert r.stowDuplicate == (2 if 86 <= i <= 89 else int(i in (*range(45, 52), 63, 64, 65, 164, 165))), i


def mixed_rosters(vm, records, rng, cases):
    # A full title and seven stacks can take 751 bytes, even though each
    # name fits its 83-byte input field. No line may disappear on right click.
    with vm.profile("mixed_neutrals", "mix_view 2"):
        for i in range(max(8, cases)):
            n = 7 if i == 0 else rng.randrange(1, 8)
            size = 83 if i == 0 else rng.randrange(1, 84)
            name = b"H" * size
            e = records["MixView"](unit=0, count=4095, name=name)
            lines = [b"{" + name + b"}", b""]
            for j in sorted(rng.sample(range(7), n)):
                e.units[j] = j
                e.names[j].value = bytes([65+j]) * size
                e.counts[j] = 2147483647 if i == 0 else rng.randint(1, 4095)
                # "mix - main.erm" 204: FormatQuantity with 5 characters and 4 digits.
                count = b"2.14G" if i == 0 else b"%d" % e.counts[j]
                lines.append(count + b" " + e.names[j].value)
            r = vm.send("MixView", e)
            assert r.exact and not r.single and r.text == b"\n".join(lines)
            assert not vm.send("MixView", e, hide=True).text
            e.hint = True
            hint = vm.send("MixView", e)
            # Line 244: the shares of all seven slots; without any the count is 0.
            assert not hint.exact and hint.text == b"A few (1-4) " + name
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
        for santa, slot, hp, shots in itertools.product((172, 173), (-1, 0, 6), (1, 74, 75), (0, 1, 24)):
            e = records["Retinue"](santa, 1, slot, hp, shots)
            r = vm.send("Retinue", e)
            assert (r.hp, r.shots) == ((2, int(shots > 0)) if santa == 173 and slot == -1 and hp < 75 else (0, 0))
        for unit, count, magic in itertools.product((172, 173), (0, 1, 100, 429496729, 429496730), (15, 16)):
            hit = records["DamageContext"](spell=magic, base=25, selection=-1)
            hit.impact.source.stack.unit, hit.impact.source.stack.count = unit, count
            ice = unit == 173 and count > 0 and magic == 16
            expected = min(2147483647, count * 5) if ice else 25
            e = records["BattleDamage"](hit=hit)
            assert vm.send_one("ac_santa_guards", "BattleDamage", e, damage=25).damage == expected
            assert vm.send("BattleEstimate", records["BattleEstimate"](hit=hit), damage=25).damage == expected
            e.hit.selection = magic
            assert vm.send_one("ac_santa_guards", "BattleDamage", e, damage=25).damage == 25
        for start, cap in ((799, None), (800, 80), (14999, 1499), (15000, 750), (15001, 750), (50000, 2500)):
            for gain in ((0, 80, 5000) if cap is None else (0, cap-1, cap, cap+1, 5000)):
                e = records["SkeletonGain"]()
                e.start[0], e.finish[0] = start, start + gain
                r = vm.send("SkeletonGain", e)
                assert list(r.remove) == [0 if cap is None else max(0, gain-cap)] + [0]*6
        e = records["SkeletonGain"]()
        # A lost stack offsets some gain. Neither the survivor nor the lost slot pays.
        e.start[:] = (500, 300, 100, 0, 0, 0, 0)
        e.finish[:] = (500, 300, 0, 50, 60, 170, 0)
        assert list(vm.send("SkeletonGain", e).remove) == [0, 0, 0, 50, 40, 0, 0]
        # The total can exceed signed 32 bits even though each stack fits.
        e.start[:] = (2000000000, 1000000000, 0, 0, 0, 0, 0)
        e.finish[:] = (2000000000, 1200000000, 0, 0, 0, 0, 0)
        assert list(vm.send("SkeletonGain", e).remove) == [0, 50000000, 0, 0, 0, 0, 0]

    with vm.profile("es_cutthroats", "es_death_stare", "es_halflings", "wog_tactics"):
        for unit, alive, target, morale in itertools.product((142, 143), range(2), range(2), range(2)):
            e = records["BattleStrike"](stage=3)
            actor = e.impact.source
            actor.stack.unit, actor.active, actor.morale, actor.hp = unit, 1, morale, alive
            actor.name, e.impact.target.hp = b"The 10% Club", target
            r = vm.send_one("es_cutthroats", "BattleStrike", e)
            assert r.extraTurn == bool(r.source.cue.message) == (unit == 143 and alive and not target and not morale)
            if r.extraTurn:
                assert actor.name in r.source.cue.message
                assert (r.source.cue.effect, r.source.cue.delay, r.source.cue.sound) == (20, 100, b"MIRTH.wav")
            e.ambush = 1
            r = vm.send_one("es_cutthroats", "BattleStrike", e)
            assert not r.extraTurn and not r.source.cue.message
            e.ambush, e.stage = 0, 1
            assert not vm.send_one("es_cutthroats", "BattleStrike", e).extraTurn
        for unit in range(197):
            assert vm.send("BattleMode", records["BattleMode"](unit)).toggle  # option 995, lines 275-299
            for indirect in range(2):
                e = records["BattleDamage"]()
                e.hit.step, e.hit.base = 2, 10
                e.hit.impact.target.stack.unit = unit
                e.hit.impact.direct = not indirect
                r = vm.send_one("es_halflings", "BattleDamage", e, damage=10)
                evade = unit == 138 and indirect
                assert r.damage == (0 if evade else 10) and not r.stop
                assert bool(r.cue.message) == bool(r.cue.effect) == evade
        for rank in range(4):
            r = vm.send("FieldTactics", records["FieldTactics"](rank))
            assert r.replace and r.speed == rank


def weekly_and_map_rules(vm, ref, records, rng, cases):
    with vm.profile("es_bounty_hunting"):
        for _ in range(cases):
            e = records["RogueDay"]()
            e.tier[:] = [rng.randrange(-1, 8) for _ in range(7)]
            bounds = [max(0, 4-tier) for tier in e.tier if tier >= 0]
            gains = [rng.randint(0, high) for high in bounds]
            with vm.draws() as early:
                r = vm.send("RogueDay", e)
            assert not early and not any(r.increase)
            assert r.experience == 300 and r.grant.gold == 1000
            assert r.grant.wood == r.grant.ore == 2
            assert r.grant.mercury == r.grant.crystal == r.grant.gems == r.grant.sulfur == 1
            e.phase = 1
            with vm.draws(*gains) as ranges:
                r = vm.send("RogueDay", e)
            assert ranges == [(0, high) for high in bounds]
            assert not r.experience and not r.grant.gold
            assert [gain for tier, gain in zip(e.tier, r.increase) if tier >= 0] == gains
    with vm.profile("es_randomizer"):
        for human, difficulty, effect in itertools.product(range(2), range(5), range(22, 61)):
            # Lines 75 to 101: the chance, one of 39 effects, and five of them replaced.
            threshold = [240, 300, 390, 480, 600][difficulty] if human else 300
            kind = {36: 2, 38: 61, 27: 6, 49: 10, 35: 4}.get(effect, effect)
            for roll in (threshold-1, threshold):
                e = records["Hindrance"](human, difficulty)
                with vm.draws(roll, *[effect] * (roll < threshold)) as ranges:
                    r = vm.send("Hindrance", e)
                assert ranges == [(0, 999), (22, 60)][:len(ranges)]
                if roll == threshold:
                    assert not any(bytes(r))
                else:
                    # "HEx16:Yy1/y2/999/1": the locked slot is any (-1), the losses have an amount.
                    assert (r.kind, r.value, r.days) == (kind, {2: -1, 6: 3, 10: 50, 4: 50}.get(kind, 0), 999)
    with vm.profile("wog_emerald_tower"):
        for i in range(1, 77):
            e = records["SpeciesTitle"](id=i)
            gained = rng.sample(range(1, 12), rng.randrange(12))
            e.gained[:len(gained)] = gained
            r = vm.send("SpeciesTitle", e)
            # Every ability of the script has a line, and more than one sentence in some.
            assert r.prefix == ref.say(str(144053 + i))
            lines = [ref.say("wog.44.ability.%d" % id) + ref.say("wog.period") for id in gained]
            assert r.details == (b"{" + ref.say("wog.44.objName") + b"}" + ref.say("wog.colon") + b"".join(lines)
                                 if gained else b"")
    with vm.profile("wog_hourglass"):
        for win, stat, power, empty, escaped in itertools.product(
                range(2), (94, 95), (0, 1, 2, 249, 250), range(2), range(2)):
            # "72 wog - hourglass of asmodeus.erm" 206 to 265.
            e = records["Offering"](win, escaped and not win, stat, power, power, empty, 0, b"Orrin")
            r = vm.send("Offering", e)
            assert r.increase == (win and stat < 95)
            assert r.forfeit == (not win and not escaped) and r.imps == 3 * bool(empty or r.forfeit)
            assert r.cost + r.surrenderItem == 1 and r.cost == (2 <= power <= 249)
            assert r.devils == 3 * r.surrenderItem and r.notice


def ai_economy(vm, records, rng, cases):
    maximum = 2147483647
    with vm.profile("human_ai 0", "ai_behavior"):
        # A Dendroid Guard specialist protects Guards and Soldiers.
        e = records["AISacrifice"](specialty=22, specialtyUpgrade=23, demonHP=35)
        for t in e.army:
            t.unit = -1
        e.army[0] = records["AITroop"](51, 2, 45, 4, 3, 1, -1)
        e.army[1] = records["AITroop"](22, 1, 55, 4, 1, 1, 23)
        assert vm.send("AISacrifice", e, slot=-1).slot == -1
        e.army[1] = records["AITroop"](23, 1, 65, 4, 1, 1, -1)
        assert vm.send("AISacrifice", e, slot=-1).slot == -1
        e.specialty = e.specialtyUpgrade = -1
        for pits, expected in ((1, (-1, 0, 0)), (2, (1, 1, 1))):
            e.army[0].count = pits
            r = vm.send("AISacrifice", e, slot=-1)
            assert (r.slot, r.demons, r.count) == expected
        # One Pit Lord can take five Pikemen instead of a fraction of a Soldier.
        e.army[0].count = 1
        e.army[2] = records["AITroop"](0, 10, 10, 0, 0, 1, 1)
        r = vm.send("AISacrifice", e, slot=-1)
        assert (r.slot, r.demons, r.count) == (2, 1, 5)
        for i in range(3, 7):
            e.army[i] = records["AITroop"](13, 1, 250, 6, 0, 1, -1)
        assert vm.send("AISacrifice", e, slot=-1).slot == -1
        e.army[2].count = 5
        assert vm.send("AISacrifice", e, slot=-1).slot == 2
        for prev, spent, visits in itertools.product((2, 1000), (0, 1, 2), range(4)):
            e = records["AIPassage"](prev, prev-spent, visits)
            r = vm.send("AIPassage", e)
            assert r.visits == (visits+1 if spent == 1 else 0)
            assert r.stop == (spent == 1 and visits >= 2)
        for i in range(max(2, cases)):
            e = records["Turn"](phase=4 if i%2 else 1, player=5)
            e.wallet.player, e.players[5].alive = 5, True
            e.players[5].tyrant = i%2
            cap = (120, 80, 120, 80, 80, 80)
            funds = e.wallet.resources
            funds[:6] = [rng.randrange(limit - 2, 2 * limit) for limit in cap]
            funds[6] = maximum-1 if i == 1 else rng.randrange(10000)
            delta = vm.send_one("ai_behavior", "Turn", e).payment.change
            proceeds = 0
            for j, limit in enumerate(cap):
                assert funds[j] + delta[j] == (min(limit, funds[j]) if e.phase == 4 else funds[j])
                proceeds -= delta[j] * (75 if j in (0, 2) else 150)
            assert funds[6] + delta[6] == min(maximum, funds[6]+proceeds) and not delta[7]
            e.players[5].human = True
            assert not any(vm.send_one("ai_behavior", "Turn", e).payment.change)

            e = records["ArmyRecovery"]()
            for j in range(7):
                old, now = e.original[j], e.survivors[j]
                old.unit = now.unit = j*2
                old.tier = now.tier = j
                old.count = rng.randint(1, 5000)
                now.count = rng.randrange(old.count + 1)
            # A slot whose creature changed gets nothing back, a werewolf does.
            e.survivors[5].unit, e.survivors[6].unit = 100, 194
            r = vm.send_one("ai_behavior","ArmyRecovery",e)
            for j, (old, now) in enumerate(zip(e.original, e.survivors)):
                lost = old.count - now.count
                recoverable = lost * (2+j) // (3+j) if j < 3 else lost
                assert r.restore[j] == (0 if j == 5 else recoverable)
    for setting in (0, 1, 50, 99, 100):
        with vm.profile("human_ai", f"ai_behavior {setting}"):
            e = records["ArmyRecovery"]()
            for j in range(7):
                e.original[j].unit = e.survivors[j].unit = -1
            e.original[3].unit, e.original[3].tier, e.original[3].count = 6, 3, 77
            assert list(vm.send_one("ai_behavior","ArmyRecovery",e).restore) == [0, 0, 0, 77 * setting // 100, 0, 0, 0]
    with vm.profile("human_ai", "ai_behavior 84"):
        # Behavior.erm 123-127. The tier adjustment leaves 75 eligible.
        # At 84%, the single-precision products are 62.999996 and 21.
        e = records["ArmyRecovery"]()
        e.original[0].unit, e.original[0].tier, e.original[0].count = 2, 1, 100
        e.original[1].unit, e.original[1].tier, e.original[1].count = 6, 3, 25
        e.survivors[0].unit = e.survivors[1].unit = -1
        assert list(vm.send_one("ai_behavior","ArmyRecovery",e).restore) == [62, 21, 0, 0, 0, 0, 0]
    for mode in range(3):
        with vm.profile(f"ai_troops {mode}"):
            # The upgrade mode applies in either direction.
            e = records["AILink"](0, 1, -1, 1, mode)
            r = vm.send("AILink", e)
            assert (r.join, r.improve, r.pay) == (mode > 0, False, mode == 2)
            # Equal stacks join without a price. A promotion can apply to
            # the entire receiver or only the incoming creatures.
            for unit, upgrade, base, target in itertools.product((1,), (-1, 9), (-1, 0), (-1, 0, 1, 9)):
                e = records["AILink"](unit, upgrade, base, target, mode)
                r = vm.send("AILink", e)
                improve = target == 0 == base and mode > 0
                promotes = improve or (target == upgrade == 9 and mode > 0)
                assert r.join == (target == 1 or promotes)
                assert (r.improve, r.pay) == (improve, promotes and mode == 2)
    with vm.profile("ai_artifacts"):
        for item, night, battle in itertools.product((70, 72, 98), range(2), range(2)):
            e = records["AIItem"](id=item, cost=15000, day=1, night=night, battle=battle, combination=-1, piece=-1)
            e.worn[:] = [-1] * 19
            r = vm.send("AIItem", e)
            morning = item == 72
            assert r.swap and not r.collect
            assert r.worth == (0 if battle or night == morning else 15000 if morning else 90000)
    with vm.profile("human_ai"):
        for _ in range(cases):
            e = records["AIHero"]()
            e.candidate.id, e.candidate.level = rng.randrange(156), rng.randint(1, 74)
            p = e.candidate.primary
            p[:] = [rng.randrange(1, 40) for _ in range(4)]
            base = vm.send("AIHero", e)
            # Raising Attack and Defense by two adds three each. Spell Power
            # always adds one. Knowledge has diminishing returns beyond 18.
            for j, step in enumerate((2, 2, 1, 2)):
                p[j] += step
                r = vm.send("AIHero", e)
                p[j] -= step
                gain = (3, 3, 1, 1 if p[3] >= 18 else 2)[j]
                assert base.worth + gain == r.worth


def class_progression(vm, ref, records, rng, cases):
    from advanced import drawn
    names = texts.strings(ref.root / "Mods/Advanced Classes Mod/Data/s/advanced classes skills.ert")
    # ES Bargaining and Pathfinding have only three ordinary rank texts.
    with vm.profile("advanced_classes", "es_bargaining", "es_pathfinding"):
        for skill in (0, 4):
            for rank in (4, 5):
                e = records["Description"](9, skill, rank, -1, -1)
                assert vm.send("Description", e).text == drawn(names[189697+3*skill+rank])
    with vm.profile("advanced_classes"):
        for hero in range(156):
            e = records["HeroTemplate"](hero)
            out = records["HeroTemplateResult"](spell=-1, expansion=False, special=True)
            out.skills[:] = [-1, -1]
            out.unit[:] = [-1]*3
            r = vm.send("HeroTemplate", e, out)
            assert r.expansion and not r.special
            assert all(lo <= hi for lo, hi in zip(r.low, r.high))
            assert r.book or r.spell == -1
            if hero in (3, 4):
                assert tuple(r.skills) == ((5, 4) if hero == 3 else (13, 6))
                assert tuple(r.ranks) == (1, 1)
            elif hero == 5:
                assert (r.unit[2], r.low[2], r.high[2]) == (6, 2, 3)

        # AC 1861 and 1935 give the same base label at every rank. Keep
        # only the descriptions distinct, including the two First Aid gaps.
        for skill in range(28):
            label = vm.send("Description", records["Description"](2, skill, 0, -1, -1)).text
            assert label == drawn(names[199100+skill])
            for rank in range(1, 6):
                e = records["Description"](2 if rank <= 3 else 9, skill, rank, -1, -1)
                text = vm.send("Description", e).text
                key = (189499 if rank <= 3 else 189699 if skill == 27 else 189697) + 3*skill + rank
                assert text == drawn(names[key]) and 0 < len(text) <= 511, (skill, rank, key)
        for surface in range(13):
            for level in (-1, 0, 1, 7, 30):
                result = records["TerrainCostResult"]()
                result.cost[:] = [175, 150, 125, 100]
                prices = vm.send("TerrainCost", records["TerrainCost"](surface, level), result)
                expert = 95 - level//2 if level >= 0 and surface in (3, 4, 5, 7) else 100
                assert tuple(prices.cost) == (175, 150, 125, expert)

        for limit in (8, 9, 10, 28):
            for hero in (0, 3, 25, 155):
                e = records["HeroSheet"](view=5, id=hero, level=30, limit=limit)
                e.career.human, e.career.commander, e.career.wait = True, 16, True
                for i in rng.sample(range(28), 8):
                    e.ranks[i] = rng.randrange(1, 6)
                r = vm.send("HeroSheet", e, pages=1).career
                assert list(r.thresholds) == ([10, 20, 35, 58] if limit < 10 else [20, 30, 45, 72])
                for kills in (24, 25, 49, 50):
                    e.career.kills = kills
                    again = vm.send("HeroSheet", e, pages=1).career
                    assert [b-a for a, b in zip(r.points, again.points)] == [kills//25]*3
        # A level offers the ranks of the class held before it.
        e = records["HeroSheet"](view=5, id=0, level=30, limit=8)
        e.career.human = e.career.wait = True
        e.ranks[22], e.ranks[25], e.ranks[23] = 3, 3, 4
        assert not any(vm.send("HeroSheet", e, pages=1).career.permitted)
        e.career.path, e.career.standing = 1, 4
        assert [i for i, ok in enumerate(vm.send("HeroSheet", e, pages=1).career.permitted) if ok] == [22]
        e.career.standing = 5
        assert [i for i, ok in enumerate(vm.send("HeroSheet", e, pages=1).career.permitted) if ok] == [22, 23]

        # Badge points and class sets both accept one or more worn copies.
        e = records["HeroSheet"](view=5, id=0, level=30, limit=8)
        e.career.wait = True
        base = vm.send("HeroSheet", e, pages=1).career
        e.career.equipped[163] = e.career.equipped[168] = 1
        for copies in (0, 1, 2):
            e.career.equipped[49] = e.career.equipped[165] = copies
            r = vm.send("HeroSheet", e, pages=1).career
            badge = int(copies > 0)
            assert [b-a for a, b in zip(base.points, r.points)] == [badge, badge + (5 if copies else 0), badge]
            assert r.shares[8] == badge

        # "advanced classes skills.erm" 7555 (a guest), 7716 (computer), 8489.
        guest = {1: (6, 4, 3, 2, 1, 0, 0), 2: (9, 5, 4, 3, 2, 1, 0), 3: (14, 6, 5, 4, 3, 2, 1),
                 4: (20, 10, 6, 5, 4, 3, 1), 5: (25, 15, 10, 8, 6, 4, 2)}
        for rank, occasion, items, special in itertools.product(range(6), range(3), range(8), range(2)):
            e = records["Nobility"](occasion=occasion, name=b"Loynis")
            e.units[:] = [0, 2, 4, -1, 8, 10, 12]
            h = e.leader
            h.level, h.specialty = 11, 5 if special else -1
            h.career.skills[5] = rank
            h.career.path, h.career.level = 4, rank
            for i in range(3):
                h.worn[66 + i] = items >> i & 1
            r = vm.send("Nobility", e)
            if occasion == 2:
                want = {4: (40, 30, 25, 20, 15, 10, 2), 5: (80, 40, 35, 30, 25, 15, 4)}.get(rank, (0,) * 7)
                assert r.gold == {4: 8000, 5: 15000}.get(rank, 0) and bool(r.text) == (rank >= 4)
            else:
                want = guest.get(rank, (0,) * 7)
                assert not r.gold and bool(r.text) == (rank > 0 and occasion == 0)
                if rank and not occasion:
                    want = [n * 133 // 100 if special else n for n in want]
                    if items & 4:
                        want = [n + 6 - i for i, n in enumerate(want)]
                        if items == 7:
                            want = [n + (6, 5, 4, 3, 2, 1, 1)[i] for i, n in enumerate(want)]
            assert list(r.bonus) == [0 if i == 3 else n for i, n in enumerate(want)], (rank, occasion, items, special)
        def quote(contents):
            event = records["AdventureQuote"](classes=1, month=1)
            event.visit.object = 101
            event.goods.kind, event.goods.resource, event.goods.unit = 1, 6, 500
            event.goods.quantity, event.goods.limit = contents, 15
            return event

        for rank, items, contents, twice in itertools.product(range(6), range(8), range(16), range(2)):
            # An earlier listener may already have doubled the chest.
            before = min(15, contents << twice)
            e = quote(before)
            e.leader.career.skills[5] = rank
            for i in range(3):
                e.leader.worn[66 + i] = items >> i & 1
            r = vm.send_one("advanced_classes", "AdventureQuote", e)
            if not rank:
                assert not r.increase and not r.prompt
                continue
            n = min(15, before + (0, 1, 1, 2, 2, 3)[rank] + (items >> 1 & 1) + (items == 7))
            assert r.increase == n - before
            assert str((n - before) * 500).encode() in r.prompt

        # The three distinct pieces grant the ring and set bonuses together.
        town = records["Nobility"](occasion=0, name=b"Loynis")
        chest = quote(2)
        town.units[:] = [0] + [-1] * 6
        for e in (town, chest):
            e.leader.career.skills[5] = 1
            e.leader.worn[66:69] = [1, 1, 1]
        assert vm.send("Nobility", town).bonus[0] == 18
        assert vm.send_one("advanced_classes", "AdventureQuote", chest).increase == 3

        # 36643, 36692 and 36777: what three classes begin a battle with.
        for path, master in itertools.product(range(30), range(2)):
            t = records["CommanderStats"](context=2)
            t.npc.status = t.officer.level = 1
            t.officer.path, t.officer.master = path, master
            r = vm.send("CommanderStats", t)
            assert (r.slayer, r.bless, r.prayer, r.closeShot) == (path == 11, *[path == 21 and master]*2, path == 12 and master)
