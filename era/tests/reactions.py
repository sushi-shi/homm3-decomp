"""Advanced Classes reactions to a blow, spell or spellbook command."""
import re

import advanced
import texts


def mastery_reactions(vm, records, ref):
    script = ref.root / "Mods" / advanced.FOLDER / advanced.SCRIPT
    source = script.read_bytes().decode("latin1")

    def say(key, **values):
        return advanced.drawn(ref.say("AC_Misc." + key, **values).decode("cp1252"))

    with vm.profile("advanced_classes"):
        # ACM_OnAfterAttack, 22595-22683. Even an ineligible tier costs the
        # first roll. The second chooses a subset before the minima apply.
        e = records["BattleStrike"](stage=1, step=6, slayer=1)
        e.teams[0].power = 11
        d = e.impact.target.stack
        e.impact.target.name, e.impact.target.tier, d.count = b"Titans", 6, 2
        d.attack, d.defense, d.speed = 9, 4, 6

        def crush(rolls, losses=(0, 0, 0)):
            with vm.draws(*rolls) as asked:
                r = vm.send_one("advanced_classes", "BattleStrike", e).target
                assert asked == [(0, 99), (0, 6)][:len(rolls)]
            a, b, s = losses
            note = say("crushingBlow", mon="Titans", atk=a, **{"def": b}, spd=s) if any(losses) else b""
            assert (r.attack, r.defense, r.speed, r.cue.message) == (-a, -b, -s, note), (rolls, r.cue.message)

        for rank, count, turns in ((3, 2, 1), (4, 0, 1), (4, 2, 0)):
            e.teams[0].career.skills[14], d.count, e.slayer = rank, count, turns
            crush(())
        e.slayer = 1
        e.impact.target.tier = 5
        crush((0,))
        e.impact.target.tier = 6
        crush((25,))
        for roll, losses in enumerate(((5, 0, 0), (0, 3, 0), (0, 0, 3), (5, 3, 0),
                                       (5, 0, 3), (0, 3, 3), (5, 3, 3))):
            crush((24, roll), losses)
        e.teams[0].career.skills[14] = 5
        d.attack, d.defense, d.speed = 0, 1, 4
        crush((35,))
        crush((34, 0))
        crush((34, 6), (0, 0, 3))
        d.speed = 3
        crush((34,))

        # MR0, 21816-21864. Only a positive absorption spends this stack's ward.
        for rank, shield, limit in ((3, 0, 0), (4, 0, 210), (4, 1, 420), (5, 0, 315), (5, 1, 630)):
            e = records["BattleDamage"]()
            e.hit.step, e.hit.spell = 4, 15
            e.hit.impact.target.stack.side = 1
            team = e.hit.teams[1]
            team.power, team.career.skills[17] = 11, rank
            team.leader.worn[2] = 39 if shield else -1
            for damage, summoned in ((0, 0), (max(1, limit-1), 0), (limit, 0), (limit+1, 0), (650, 1)):
                e.hit.base, e.hit.impact.target.summoned = damage, summoned
                r = vm.send_one("advanced_classes", "BattleDamage", e, damage=damage)
                taken = 0 if summoned else min(limit, damage)
                note = say("Shield block 2", damage=taken) if taken else b""
                assert (r.damage, r.targetMark.write, r.cue.message) == (damage-taken, taken > 0, note)
                assert r.targetMark.value == (2 if taken else 0)
                assert r.cue.sound == (b"CRUSDFND.wav" if taken else b"")
        e.hit.impact.target.summoned = 0
        for e.targetMark, e.hit.spell, e.hit.battle.quick in ((2, 15, 0), (0, 9, 0), (0, 15, 1)):
            r = vm.send_one("advanced_classes", "BattleDamage", e, damage=650)
            assert r.damage == 650 and not r.targetMark.write and not r.cue.message
        # The physical ward and unrelated marks survive the spell.
        e.targetMark, e.hit.battle.quick = 9, 0
        r = vm.send_one("advanced_classes", "BattleDamage", e, damage=650)
        assert r.damage == 20 and r.targetMark.write and r.targetMark.value == 11

        # 27136-27221. Higher ranks amplify the Expert flat damage.
        # The first fifth of the physical blow stays separate.
        e = records["BattleDamage"]()
        hit = e.hit
        hit.step, hit.base, hit.school.cast = 10, 504, 1
        hit.impact.source.stack.side = 1
        hit.impact.target.stack.side = hit.impact.target.stack.controller = 0
        h, foe = hit.teams[1], hit.teams[0]
        h.leader.hero = foe.leader.hero = -1
        h.power = 7

        def burn(expected, *rolls):
            with vm.draws(*rolls) as asked:
                r = vm.send_one("advanced_classes", "BattleDamage", e, damage=99)
                assert asked == [(0, 100)] * len(rolls)
                assert r.damage == expected, (rolls, expected, r.damage)

        burn(100)
        h.leader.hero, hit.school.cast = 1, 0
        burn(100)
        hit.school.cast = 1
        for rank, total in enumerate((255, 305, 355, 405, 450, 481)):
            h.career.skills[14] = rank
            burn(total)
        hit.school.upgrade, h.career.skills[25] = 1, 3
        h.leader.worn[2] = 81
        burn(800)
        foe.leader.hero = 0
        burn(1, 0)
        burn(800, 1)
        foe.career.skills[26] = 4
        for slot, item in enumerate((57, 58, 59, 37, 39, 43)):
            foe.leader.worn[slot] = item
        burn(1, 70)
        burn(450, 71)
        hit.school.guarded = 1
        burn(225, 100)
        # Protection follows the controlled attacker. Resistance follows
        # its current controller. Commander reductions come last.
        hit.impact.target.stack.controller = 1
        burn(400, 100)
        hit.impact.target.stack.controller = 0
        hit.impact.target.stack.unit, foe.officer.golem, foe.officer.magic = 174, 10, 3
        burn(146, 71)
        for base, extra in ((0, 0), (1, 0), (182, 0), (12345, 0), (6, 43), (2147483640, 50)):
            e = records["BattleDamage"]()
            e.hit.step, e.hit.base, e.hit.school.accumulated = 11, base, extra
            r = vm.send_one("advanced_classes", "BattleDamage", e, damage=base)
            expected = min(2147483647, base + extra)
            assert r.damage == expected and r.cue.message == say("Burn Damage", damage=expected)

        # Eagle Eye, 4955-5028 and 15981-15989. Spell and Wisdom checks
        # follow the inclusive roll. The computer learns without gaining Power.
        def watch(rank, roll, learn, power, *, book=1, pieces=(), spell=15, level=1, wisdom=0, known=0, human=1):
            e = records["BattleCast"](step=2, known=known, name=b"Gem")
            e.cast.spell, e.cast.tier = spell, level
            h = e.leader
            h.human, h.career.skills[11], h.career.skills[7] = human, rank, wisdom
            h.worn[0] = book
            for item in pieces:
                h.worn[item] = 1
            with vm.draws(*(() if roll is None else (roll,))) as asked:
                r = vm.send_one("advanced_classes", "BattleCast", e, creature=-1)
                assert asked == ([] if roll is None else [(0, 100)])
            assert (r.learn, r.lessonPower) == (learn, power), (rank, roll, pieces, level, wisdom)
            assert r.notice == (say("Eagle_Eye_Spell", Z1="Gem", value=power) if power else b"")
            e.step = 0
            with vm.draws() as asked:
                r = vm.send_one("advanced_classes", "BattleCast", e, creature=-1)
                assert not r.learn and not r.lessonPower and not r.notice and not asked

        full = (63, 64, 65)
        watch(5, None, 0, 0, book=0)
        watch(0, None, 0, 0, pieces=full[:2])
        for rank, chance in enumerate((40, 55, 65, 75, 100), 1):
            watch(rank, chance, 1, 1)
            if chance < 100:
                watch(rank, chance+1, 0, 0)
        watch(0, 60, 1, 1, pieces=full)
        watch(0, 61, 0, 0, pieces=full)
        watch(1, 100, 1, 2, pieces=full)
        watch(1, 100, 1, 0, pieces=full, human=0)
        watch(1, 86, 1, 2, pieces=full+(63,))
        watch(1, 85, 1, 2, pieces=full+(63,))
        watch(5, 0, 0, 0, known=1)
        watch(5, 0, 0, 0, spell=9)
        for level, spell in ((3, 21), (4, 19), (5, 67)):
            watch(5, 0, 0, 0, spell=spell, level=level, wisdom=level-3)
            watch(5, 0, 1, 1, spell=spell, level=level, wisdom=level-2)

        # 39086-39100. The message prints the signed cost even when the
        # 18-point floor changes how much mana the caster actually spends.
        template = re.search(r"!!VRz2:S\^(%Z1 casts clone[^\^]+)\^;", source)[1]
        for health, mana, left, change in ((1999, 23, 23, 0), (2000, 23, 22, -1), (3999, 23, 22, -1),
                                           (4000, 23, 21, -2), (8000, 19, 18, -4), (0, 15, 18, 0)):
            e = records["BattleCast"](step=6, health=health, name=b"Solmyr")
            e.cast.spell, e.cast.mana, e.order.humanBattle, e.subject.life = 65, mana, True, 1
            r = vm.send_one("advanced_classes", "BattleCast", e, creature=-1, change=records["CastChange"](mana=mana))
            note = advanced.drawn(template.replace("%Z1", "Solmyr").replace("%Y10", str(change)))
            assert (r.change.mana, r.notice) == (left, note), (health, mana, r.notice)
            e.order.humanBattle = False
            r = vm.send_one("advanced_classes", "BattleCast", e, creature=-1, change=records["CastChange"](mana=mana))
            assert r.change.mana == mana and not r.notice

        # 38661 is unreachable in the release. Exercise its text directly
        # alongside the live right-click. Both report the reduction as a magnitude.
        e = records["SpellBook"](view=5, hint=b"Deals 80 damage", ward=38, week=5, area=108)
        e.name, e.power.maximum = b"Solmyr", 101
        h = e.leader
        h.career.skills[25], h.career.path, h.career.level = 3, 2, 5
        h.worn[141] = 1
        stats = dict(Crit1=21, Crit2=140, pierce=30, MR=38)
        assert vm.send("SpellBook", e).pages[0].value == say("Spell_Description_Battle_Log", Z1="Deals 80 damage", **stats)
        # A school week opens the regular cast immediately, so none of
        # its school codes (1, 2, 4, 8) belongs in the extra cast count.
        stats["Crit1"] = 6  # Elemental weeks do not give the week 5 critical bonus.
        e.view, e.force.grand, e.force.special, e.force.expert = 4, 1, 1, 2
        for mana, spent, week, spell in ((94, 0, 37, 0), (95, 0, 38, 19), (95, 1, 39, 19), (94, 0, 40, 0)):
            e.power.mana, e.spent, e.week = mana, spent, week
            e.power.foresight.spell, e.power.foresight.power, e.prophecy = spell, 30 if spell else 0, b"Chain Lightning"
            status = "Disabled" if spent else "Active"
            expected = say("Spell_Book_Description", name="Solmyr", casts=4, chan=int(mana >= 95),
                           rcast=say("Spell_Book_Description_"+status).decode("cp1252"),
                           ArPro="Chain Lightning" if spell else say("Spell_Book_Description_None").decode("cp1252"),
                           damage=e.power.foresight.power, **stats)
            assert vm.send("SpellBook", e).pages[0].value == expected, (mana, spent, spell)
        e.ward = -1
        assert vm.send("SpellBook", e).pages[0].value == expected.replace(b"{38%}", b"{No hostile cast yet}")

        # 25374-25559. Read each assignment and the spell receiving it. In
        # particular 30 and 31 both receive z199720 and 57 is left alone.
        plain = source.split("!?FU(H3_Set_Spell_Descriptions_Orginal);")[1].split("!?")[0]
        strings = texts.strings(script.with_suffix(".ert"))
        writes = re.findall(r"!!VRz(\d+):Sz(\d+);[^\n]*\n!!SN:H\^spell\^/(\d+)/\(SPELL_TEXT_DESCR\)/z\1;", plain)
        expected = {int(spell): advanced.drawn(strings[int(key)]) for _, key, spell in writes}
        assert set(expected) == set(range(10, 70)) - {57}
        assert expected[31] == expected[30] == advanced.drawn(strings[199720])
        expected[31] = advanced.drawn(strings[199721])
        assert b"Protection from Fire" in expected[31]
        for view in (1, 2):
            r = vm.send("SpellBook", records["SpellBook"](view=view))
            assert not r.cost and not any(r.effect)
            for spell in range(70):
                assert r.places[spell] == (spell in expected)
                assert r.text[spell].value == expected.get(spell, b""), (view, spell)

        # Calc_Magic_Strength and Calc_Summoning_Power, 26909 and 27530.
        # Ten Power and just the relevant school, from unskilled through GM.
        for spell, skill, orb, health in (
            (66, 14, 81, (450, 660, 840, 1170, 1605, 2040)),
            (67, 17, 80, (600, 880, 1120, 1560, 2140, 2720)),
            (68, 16, 82, (300, 440, 560, 780, 1070, 1360)),
            (69, 15, 79, (150, 220, 280, 390, 535, 680)),
        ):
            # One hit point per creature exposes the exact pre-division health.
            basic, greater = ((114, 129), (113, 125), (115, 123), (112, 127))[spell - 66]
            e = records["BattleCast"](step=1)
            e.cast.spell, e.cast.mastery, e.order.area = spell, 3, 108
            e.cast.elemental, e.cast.greater = basic, greater
            e.cast.elementalHp = e.cast.greaterHp = 1
            h = e.leader
            h.primary[2] = 10
            for rank, amount in enumerate(health):
                h.career.skills[skill] = rank
                r = vm.send_one("advanced_classes", "BattleCast", e, creature=basic)
                assert (r.quantity, r.creature) == (amount, greater if rank == 5 else basic), (spell, rank)
            h.career.skills[skill] = 4
            for artifact in range(79, 83):
                h.worn[artifact] = 1
                r = vm.send_one("advanced_classes", "BattleCast", e, creature=basic)
                assert r.quantity == (health[4]*5//4 if artifact == orb else health[4]), (spell, artifact)
                h.worn[artifact] = 0
            h.worn[orb] = h.worn[143] = 1
            h.level, e.order.upgrade = 11, 3
            for hero in (87, 88, 129, 130):
                h.hero = hero
                bonus = 155 if hero in (88, 129) else 100
                total = health[4]*5//4*bonus//100*112//100 + 1000
                assert vm.send_one("advanced_classes", "BattleCast", e, creature=basic).quantity == total, (spell, hero)

        # 27018-27032 apply map size before the Trainer. 58 becomes 49,
        # and then 36 with the Trainer enabled.
        e = records["BattleCast"](step=1)
        e.cast.spell, e.cast.elemental, e.cast.elementalHp = 68, 115, 1
        e.order.area, e.order.week, e.order.boosted = 144, 46, True
        e.leader.primary[2], e.leader.career.skills[16] = 10, 5
        assert vm.send_one("advanced_classes", "BattleCast", e, creature=115).quantity == 1980
    with vm.profile("advanced_classes 1"):
        assert vm.send_one("advanced_classes", "BattleCast", e, creature=115).quantity == 1720
