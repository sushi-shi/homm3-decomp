"""Regressions for corrected Advanced Classes rules."""


def fix_mastery(vm, records, ref):
    with vm.profile("advanced_classes"):
        # A King grants one class point per 25 kills. Keep the chosen
        # Warrior class through loss, reacquisition and demotion.
        sheet = records["HeroSheet"](view=5, id=0, limit=8, level=1)
        career = sheet.career
        career.commander, career.wait, career.chosen = 16, True, 1
        for points, level, announce in ((35, 4, True), (35, 4, False), (34, 0, False),
                                         (35, 4, True), (58, 5, True), (57, 4, False)):
            career.kills = points * 25
            result = vm.send("HeroSheet", sheet, pages=1).career
            assert result.chosen == 1 and result.path == int(level > 0) and result.level == level
            assert bool(result.promoted) == announce
            career.path, career.standing = result.path, result.level
        career.chosen = 3
        assert vm.send("HeroSheet", sheet, pages=1).career.promoted

        for spell, result in ((43, (9, 0, 0, 0)), (46, (0, 5, 0, 0)), (53, (0, 0, 1, 0)),
                              (54, (0, 0, -1, 0)), (24, (0, 0, 0, -1)), (25, (0, 0, 0, 1))):
            effect = records["BattleCast"](step=4)
            effect.cast.spell, effect.cast.effect[3] = spell, 9
            pulse = vm.send_one("advanced_classes", "BattleCast", effect, creature=-1).bonus
            assert (pulse.attack, pulse.defense, pulse.speed, pulse.morale) == result

        for health, tier, increase in ((10, 0, 5), (11, 6, 6)):
            effect = records["BattleCast"](step=4, health=health, tier=tier)
            effect.cast.spell = 12
            pulse = vm.send_one("advanced_classes", "BattleCast", effect, creature=-1).bonus
            assert (pulse.health, pulse.damage) == (increase, tier+2)

        def reaction(side):
            event = records["BattleDamage"]()
            hit = event.hit
            hit.step = 13
            hit.battle.controller = side
            hit.physical.order, hit.physical.aimed = 1, True
            aim = hit.impact
            aim.direct, aim.source.active = True, True
            aim.source.stack.side = aim.source.stack.controller = side
            aim.target.stack.side = aim.target.stack.controller = 1-side
            aim.target.hp = 100
            return event

        def strike(event, damage=100):
            event.hit.base = damage
            return vm.send_one("advanced_classes", "BattleDamage", event, damage=damage)

        for side in (0, 1):
            # Two creatures survive with three HP missing. Adding three points
            # restores the top creature, without inventing a third survivor.
            event = reaction(side)
            hit, source = event.hit, event.hit.impact.source
            source.stack.health, source.stack.initial, source.stack.count = 10, 5, 2
            source.hp, source.maximum = 17, 50
            hit.physical.reaction.pool = 100
            own = hit.teams[side]
            own.power = 10
            for damage, rank, heal in ((20, 5, 2), (30, 5, 3), (99, 5, 9), (100, 4, 10),
                                       (100, 5, 25), (1000, 5, 33)):
                own.career.skills[17] = rank
                result = strike(event, damage).physical.reaction
                assert result.leech and result.healing == heal
            hit.physical.reaction.pool = 0
            assert not strike(event).physical.reaction.leech

            # Stone Skin alternates on live hits. A spent magic charge and
            # both crippling bits survive consuming the physical Shield.
            event = reaction(side)
            hit = event.hit
            enemy = hit.teams[1-side]
            enemy.power, enemy.career.skills[17] = 4, 4
            for spell in (27, 46):
                hit.physical.reaction.casts[1-side].battle[spell] = True
                hit.physical.target.turns[spell] = 1
            event.targetMark = 14
            result = strike(event, 200)
            assert result.damage == 60 and result.targetMark.write and result.targetMark.value == 31
            assert result.physical.defense == 0
            event.targetMark = result.targetMark.value
            result = strike(event, 200)
            assert result.damage == 200 and result.targetMark.write and result.targetMark.value == 15
            assert result.physical.defense == 1
            event.targetMark = 0
            result = strike(event, 140)
            assert result.damage == 0 and result.stop and result.targetMark.value == 17

            # The initial attacker wears Frenzy. The retaliator is covered
            # by Counterstrike. Only its direct response uses the two rules.
            event = reaction(side)
            hit, impact = event.hit, event.hit.impact
            owner, foe = hit.teams[side], hit.teams[1-side]
            owner.power, owner.career.skills[15] = 15, 4
            foe.power, foe.career.skills[14] = 10, 4
            hit.physical.source.turns[58], hit.physical.source.rank[58] = 5, 3
            hit.physical.target.turns[56] = 2
            hit.physical.reaction.casts[side].battle[58] = True
            for kind, role, direct in ((0, 0, True), (0, 1, True), (2, 2, False), (1, 2, True)):
                impact.kind, impact.role, impact.direct = kind, role, direct
                with vm.draws() as asked:
                    assert strike(event).damage == 100
                    assert not asked
            impact.direct = True
            for impact.kind, impact.role in ((0, 2), (2, 3)):
                for roll, damage in ((21, 0), (22, 115)):
                    with vm.draws(roll) as asked:
                        result = strike(event)
                        assert result.damage == damage and result.stop == (roll == 21)
                        assert asked == [(0, 99)]

            # The actual controller supplies Air Magic. Test the exact
            # chance on the primary target of a melee or ranged attack.
            event = reaction(side)
            hit, impact = event.hit, event.hit.impact
            impact.source.stack.side = 1-side
            hit.physical.source.turns[60] = 3
            hero = hit.teams[side]
            hero.power = 6
            for rank, chance in ((4, 26), (5, 46)):
                hero.career.skills[15] = rank
                for impact.kind, hit.physical.order in ((0, 1), (2, 1), (1, 2), (3, 2), (4, 2)):
                    for roll in (chance-1, chance):
                        with vm.draws(roll) as asked:
                            assert strike(event).physical.blind == (roll < chance)
                            assert asked == [(0, 99)]
            for rank, direct, answer, controller, turns in (
                    (3, True, False, side, 3), (4, False, False, side, 3), (4, True, True, side, 3),
                    (4, True, False, 1-side, 3), (4, True, False, side, 0)):
                hero.career.skills[15] = rank
                impact.direct, impact.role = direct, 2 if answer else 0
                hit.battle.controller, hit.physical.source.turns[60] = controller, turns
                with vm.draws() as asked:
                    assert not strike(event).physical.blind
                    assert not asked

    # A human first selects a class or defers it. Only the responding
    # subscriber may accept that selection for the same live subject.
    with vm.profile("advanced_classes 16"):
        e = records["HeroCommand"](view=5, control=3, hero=0, name=b"Orrin", level=30, limit=8,
                                   owner=0, viewer=0, held=-1, skill=-1, interactive=True)
        e.career.human, e.career.commander, e.career.kills = True, 16, 58*25
        def choose():
            return vm.send_one("advanced_classes", "HeroCommand", e)
        question = choose()
        assert question.action == 8 and question.prompt and question.count == 10 and question.cancel == 9
        paths = [1, 2, 4, 3, 5, 6, 0, 0, 0, 0]
        delays = [0]*6 + [2, 5, 1000, 1]
        assert [row.path for row in question.choices] == paths
        assert [row.delay for row in question.choices] == delays
        assert all(row.label for row in question.choices)
        e.phase = 2
        for i, (path, delay) in enumerate(zip(paths, delays)):
            e.amount = i + 1
            reply = choose()
            assert reply.action == 9 and reply.delay == delay
            assert reply.career.chosen == reply.career.path == path
            assert reply.career.level == (5 if path in (1, 2, 4) else 4 if path else 0)
        e.amount = 11
        assert choose().action == 0
        e.amount, e.career.wait = 1, True
        assert choose().action == 0
        e.phase, e.amount, e.career.wait, e.interactive = 0, 0, False, False
        quiet = choose()
        assert quiet.action == 9 and not quiet.career.chosen and not quiet.count
        e.career.human = False
        automatic = choose()
        assert automatic.action == 9 and automatic.career.chosen == 6 and not automatic.count
        e.view, e.control = 0, 0
        assert choose().action == 0

    # A preference uses the same rank thresholds as the actual raising table.
    with vm.profile("advanced_classes 4"):
        e = records["HeroCommand"](view=6, control=0, skill=12, value=56, interactive=True)
        for rank in range(1, 6):
            e.mastery, e.phase, e.amount = rank, 0, 0
            offer = vm.send_one("advanced_classes", "HeroCommand", e)
            assert (offer.action, offer.count, offer.cancel) == (8, 7, 6)
            assert offer.prompt and b"(default)" in offer.choices[0].label
            assert b"Black Knights" in offer.choices[5].label and offer.choices[6].label == b"Cancel"
            e.phase = 2
            for index in range(6):
                e.amount = index + 1
                reply = vm.send_one("advanced_classes", "HeroCommand", e)
                assert reply.action == 6 and bytes(reply.choices) == bytes(offer.choices)
                expected = index if rank >= min(5, index + 2) else 0
                assert reply.amount == expected
            e.amount = 7
            assert vm.send_one("advanced_classes", "HeroCommand", e).action == 0
        e.phase, e.amount, e.interactive = 0, 0, False
        assert vm.send_one("advanced_classes", "HeroCommand", e).action == 0
    with vm.profile("advanced_classes"):
        e.interactive = True
        assert vm.send_one("advanced_classes", "HeroCommand", e).action == 0

    # A town guild can refill mana between the ordinary increment and
    # the Advanced Classes supplement. Neither step removes an overfill.
    with vm.profile("advanced_classes"):
        e = records["ManaRecovery"](maximum=101, level=11, phase=1)
        assert vm.send("ManaRecovery", e).mode == 3
        for rank in range(6):
            rules = vm.send("SkillRules", records["SkillRules"](rank=rank))
            e.mysticism, e.flat, e.percent = rank, rules.skill[8], rules.manaPercent
            base = 1 + (0, 5, 10, 15, 20, 25)[rank] + 101*(0, 5, 6, 7, 8, 10)[rank]//100
            for specialist in (0, 1):
                e.specialist = specialist
                e.phase = 3
                assert vm.send("ManaRecovery", e).rate == int(not rank or specialist)
                e.phase = 5
                assert vm.send("ManaRecovery", e).rate == base + 1 + 5*specialist
                e.phase = 4
                for e.mana in (0, 90, 101, 105):
                    expected = max(e.mana, min(101, e.mana + base + int(rank > 0) + 5*specialist))
                    assert vm.send("ManaRecovery", e, mana=e.mana).mana == expected
        e = records["ManaRecovery"](maximum=500, level=4, phase=3, charm=1, talisman=1, orb=1, well=1,
                                     supply=20, mysticism=1, flat=5, percent=5)
        assert vm.send("ManaRecovery", e).rate == 6
        e.phase = 4
        assert vm.send("ManaRecovery", e).mana == 358
        e.phase = 5
        assert vm.send("ManaRecovery", e).rate == 370
        for e.phase in (0, 2):
            assert not vm.send("ManaRecovery", e).mode
