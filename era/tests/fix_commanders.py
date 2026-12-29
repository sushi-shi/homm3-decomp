"""Corrected Commander rules, including exclusions and state visible to a player."""

from advanced import drawn, seen


def _study(vm, records, ref):
    e = records["BattleEstimate"]()
    e.hit.step, e.hit.spell = 6, 15
    own, foe = e.hit.teams
    own.officer.path, own.officer.level, own.mana = 14, 10, 10
    own.officer.traits[5] = 90
    foe.leader.hero = -1
    e.hit.impact.target.stack.unit = -1

    def preview(value):
        # 12120: Magic Arrow scales (20 + level) by 75% before resistance.
        answer = ref.say("AC_Misc.ACM_Com_Buy_Spell_3", Y50=value, Y51=1, Y52=75)
        with vm.draws() as draws:
            r = vm.send("BattleEstimate", e)
        assert not draws
        assert seen(r.help) == seen(drawn(answer.decode("cp1252")))

    foe.career.skills[26] = 1
    preview(22)  # No opposing hero.
    foe.leader.hero = 1
    preview(19)
    preview(19)  # Inspecting the same spell never rerolls resistance.
    e.hit.impact.target.stack.unit = 32
    preview(11)  # Only an explicitly targeted Stone Golem has the extra reduction.
    e.hit.impact.target.stack.unit = -1
    foe.leader.worn[0] = 37
    preview(0)

    own.officer.path, own.officer.traits[5], e.hit.spell = 24, 140, 66
    with vm.draws():
        info = vm.send("BattleEstimate", e).help
    assert b"Summons Fire Elementals" in info and b"19" in info


def _dragonheart(vm, records):
    e = records["BattleRelic"](moment=2, item=159, level=22)

    def summon(ground, magic, roll, expected, chance=90):
        e.terrain, e.magic = ground, magic
        with vm.draws(chance, roll) as ranges:
            r = vm.send("BattleRelic", e, unit=-1, shots=1)
        assert ranges == [(1, 100), (0, 100 if chance <= 90 else 14)]
        assert (r.unit, r.health) == (expected, 2200), (ground, magic, chance, roll)

    # First and last distinct outcomes for every ordinary terrain and
    # every special terrain, including the inclusive endpoint of 100.
    for ground, (first, last) in enumerate(((68, 196), (26, 132), (26, 151), (68, 135), (168, 135),
                                          (26, 132), (82, 135), (82, 135), (26, 132), (26, 132))):
        summon(ground, -1, 0, first)
        summon(ground, -1, 100, last)
    for magic, (first, last) in enumerate(((26, 132), (134, 134), (68, 196), (26, 151), (68, 196),
                                         (134, 132), (26, 132), (82, 135), (135, 135), (134, 134))):
        for ground in (0, 6):
            summon(ground, magic, 0, first)
            summon(ground, magic, 100, last)
    for roll, unit in ((69, 26), (70, 27), (89, 27), (90, 151)):
        summon(2, -1, roll, unit)
    summon(2, 1, 14, 132, 91)
    summon(2, 1, 0, 26, 100)
    e.item = 158
    with vm.draws():
        assert vm.send("BattleRelic", e, unit=-1, shots=1).unit == -1


def _classes(vm, records, ref, flags):
    def text(key, **values):
        return drawn(ref.say("AC_Misc." + key, **values).decode("cp1252"))

    # New hires and changes of faction use the same free spell as the picker.
    e = records["OfficerCareer"](selected=-1)
    for faction, spell in enumerate((37, 27, 17, 21, 39, 15, 43, 53, 69)):
        e.npc.faction = faction
        assert vm.send("OfficerCareer", e).spell == spell
    e.selected = 66
    assert vm.send("OfficerCareer", e).spell == 66

    # 15127 originally asked for class 191 and printed the identifiers.
    for path in (18, 19, 28):
        e = records["BonusTable"](part=1, commanded=True)
        e.side.officer.path = path
        page = vm.send("BonusTable", e).text
        name = ref.say(f"AC_Misc.Commander_Opt_{path}").decode("cp1252")
        assert page[4].value == text("Bonus_Table_Commander_ClassIII", Z5=name)
        if path == 19:
            penalty = 25 if flags & 128 else 0
            assert page[2].value == text("Bonus_Table_Commander_Class", Y90=90, Y91=90, Y92=90-penalty,
                                         Y93=75-penalty, Y86=20)
            assert page[3].value == text("Bonus_Table_Commander_ClassII", Y20=90, z30="+", Y24=1, Y21=90-penalty,
                                         Y22=80-penalty, Y23=60, Y87=5)
            assert page[5].value == text("Com_Battle_Text_19", kills=25)


def _bonuses(vm, records):
    e = records["BonusTable"](commanded=True, area=72, battles=17, heroes=8, chambers=3, spells=154, minutes=47)
    e.side.leader.level = 20
    e.found[2] = 330
    for extra, wand, pendant in ((0, False, False), (5, True, False), (15, True, True)):
        e.side.leader.worn[141], e.side.leader.worn[150] = wand, pendant
        with vm.draws() as draws:
            fields = vm.send("BonusTable", e).text
        assert not draws
        assert f"Magic Pierce: {{{extra}%}}".encode() in fields[1].value
        assert b"Battles won: {17}" in fields[2].value and b"Heroes killed: {8}" in fields[2].value
        assert b"Time played (min): {47}" in fields[2].value
        assert b"Brute Commander: {330 Gold}" in fields[11].value
        for item, missing in ((2, b"Arenas"), (2, b"Battle Commanders"), (2, b"Raid Bosses"),
                              (6, b"Melee damage to attacks"), (11, b"Battle Commanders")):
            assert missing not in fields[item].value and b"<unused>" not in fields[item].value


def _hut(vm, records, ref):
    def hint(e):
        return vm.send_one("wog_commander_witch_huts","AdventureQuery",e).hint
    def hut(skill, enhanced):
        e = records["AdventureQuery"](purpose=1, hint=b"Witch Hut")
        e.offer.visit.object = 113
        e.offer.lesson.kind, e.offer.lesson.topic = 2, skill
        e.companion.enhanced = enhanced
        assert not hint(e)
        e.offer.used = True
        return e
    for enhanced in (False, True):
        for lesson in (12, 14):
            key = "wog.66.spec" + str(lesson) + ("a" if enhanced else "")
            name = ref.say(key)
            e = hut(lesson,enhanced)
            assert name in hint(e)
            e.purpose = 2
            assert name in hint(e)
            for purpose in (0, 3, 4):
                e.purpose = purpose
                assert not hint(e)
    for skill, stat in ((0, 0), (5, 1), (8, 2), (4, 3), (7, 4), (3, 5)):
        for old in range(6):
            e = hut(skill,False)
            e.purpose = 2
            e.companion.skills[stat] = old
            frame = f"[dlg_npc2.def:0:{stat*6+min(old+1, 5)}]".encode()
            assert frame in hint(e)
            v = records["AdventureUse"]()
            v.offer.visit.object, v.offer.visit.human = 113, True
            v.offer.lesson.kind, v.offer.lesson.topic = 2, skill
            v.companion.status, v.companion.limit, v.companion.skills[stat] = 1, 4, old
            r = vm.send_one("wog_commander_witch_huts", "AdventureUse", v)
            if old == 5:
                assert not r.mode
            else:
                change = r.options[0].change
                assert r.mode == 4 and frame in r.text and change.training == 1 and change.trait == stat
    for faction in range(9):
        v = records["AdventureUse"]()
        v.offer.visit.object, v.offer.visit.human = 80, True
        v.companion.status, v.companion.faction = 2, faction
        with vm.draws(1):
            r = vm.send_one("wog_commander_sanctuary","AdventureUse",v)
        assert r.pictures[0].id == 65536 + 174 + faction and r.options[0].change.training == 4
        assert [(o.receipt.kind,o.receipt.id) for o in r.options] == [(21,174+faction)] * 2
        for state in (0, 1, 3):
            v.companion.status = state
            with vm.draws():
                assert not vm.send_one("wog_commander_sanctuary","AdventureUse",v).mode


def _equipment(vm, records):
    e = records["CommanderStats"]()
    e.npc.status = 1
    e.npc.equipment[:] = (146, 147, 148, 150, 151, 154)
    e.npc.battles[:] = (5, 6, 8, 9, 10, 11)
    r = vm.send("CommanderStats", e, spell=-1, additional=-1)
    assert [(g.row, g.first, g.second, g.third) for g in r.gear] == [
        (226, 5, 6, 1), (227, 18, 19, 1), (228, 20, 21, 1),
        (230, 1, 2, 1), (231, 2, 3, 10), (234, 6, 7, 1),
    ]
    assert (r.attack, r.defense, r.hp, r.low, r.high) == (10, 11, 47, 7, 14)
    e.npc.equipment[:] = (149, 152, 153, 155, -1, -1)
    e.npc.battles[:] = (0,) * 6
    for owned, wins, row, digits in (
        (True, 0, 244, (25, 0, 0)), (True, 24, 244, (1, 0, 0)), (True, 25, 245, (0, 0, 0)),
        (False, 4, 246, (1, 21, 46)), (False, 5, 247, (20, 45, 0)), (False, 24, 247, (1, 26, 0)),
        (False, 25, 248, (25, 0, 0)), (False, 49, 248, (1, 0, 0)), (False, 50, 249, (0, 0, 0))
    ):
        e.npc.battles[1] = wins
        e.npc.abilities = 4 + 16 * owned
        r = vm.send("CommanderStats", e, spell=-1, additional=-1)
        assert [g.row for g in r.gear] == [229, row, 233, 235, 0, 0]
        g = r.gear[1]
        assert (g.first, g.second, g.third) == digits
        assert r.low == r.high
        assert r.ranged == (owned or wins >= 5)
        assert r.overWalls == (owned or wins >= 25)
        assert r.longShot == (wins >= (25 if owned else 50))


def _views(vm, records):
    modules = ("wog_commanders", "wog_enhanced_commanders", "wog_war_machines_2")
    # AC supersedes both enhancements, even in a hand-written profile that
    # asks for all four modules. Test both actual combinations in either order.
    for ac in (False, True):
        selected = modules + (("advanced_classes",) if ac else ())
        listeners = [("wog_commanders", 400)] + (
            [("advanced_classes", 370)] if ac else
            [("wog_enhanced_commanders", 390), ("wog_war_machines_2", 380)])
        for profile in (selected, selected[::-1]):
            with vm.profile(*profile):
                assert vm.order("CommanderStats") == listeners
                e = records["CommanderStats"](enhanced=not ac)
                e.npc.status = e.officer.level = 1
                e.npc.faction = e.officer.faction = 2
                e.officer.path = 11
                e.officer.traits[:] = [100] * 8
                # Enhanced replaces Precision with Prayer. AC changes the
                # visible and deployed spell only, retaining the base elsewhere.
                spells = (44, 17, 17, 44, 44) if ac else (48,) * 5
                for context, spell in enumerate(spells):
                    e.context = context
                    with vm.draws():
                        r = vm.send("CommanderStats", e, spell=-1, additional=-1)
                    assert (r.spell, r.slayer) == (spell, ac and context == 2), (profile, context)
                    assert not r.closeShot and not r.bless and not r.prayer
                e.npc.faction = e.officer.faction = 1
                e.context = 2
                tent = b"" if ac else b"Provides an additional First Aid Tent"
                assert vm.send("CommanderStats", e).classText == tent
                e.officer.level = 0
                assert not vm.send("CommanderStats", e).slayer


def fix_commanders(vm, records, ref):
    _views(vm, records)
    with vm.profile("wog_commanders", "wog_commander_witch_huts", "wog_commander_sanctuary"):
        _hut(vm, records, ref)
        _equipment(vm, records)
    for profile in ((), ("wog_enhanced_commanders",), ("wog_commander_class",), ("advanced_classes",)):
        with vm.profile(*profile):
            assert not vm.send("CommanderRules", limit=4).enabled
    for mode in (0, 1, 6, 7):
        with vm.profile(f"wog_commanders {mode}", "wog_commander_class"):
            rules = vm.send("CommanderRules", limit=4)
            assert rules.enabled and rules.choose and rules.starts == (mode not in (0, 7))
            assert rules.limit == (6 if mode >= 6 else 4)
    for flags in (0, 128):
        with vm.profile("wog_commanders", f"advanced_classes {flags}"):
            _classes(vm, records, ref, flags)
    with vm.profile():
        _dragonheart(vm, records)
    with vm.profile("wog_commanders", "advanced_classes"):
        _study(vm, records, ref)
        _bonuses(vm, records)
