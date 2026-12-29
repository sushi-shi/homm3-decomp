"""Corrected spell rules, including cases with distinct opposing heroes."""


import schema


def fix_casting(vm, records):
    with vm.profile("advanced_classes"):
        _specialists(vm, records)
        _cast_bonuses(vm, records)
        _extra_casts(vm, records)
        _spell_hits(vm, records)
    with vm.profile("advanced_classes 9"):
        _spell_training(vm, records)
        e = records["SpellBook"](area=108)
        e.leader.human = True
        e.progress[52], e.progress[55], e.upgrade[55] = 4, 17, 2
        text = vm.send("SpellBook", e).text[55].value
        assert b"+2 Attack casts:17" in text, text


def _specialists(vm, records):
    # Uland (Cure) does not gain a specialist cast. Facing him should
    # never affect the other hero's spell or level divisor.
    for spell, levels in ((17, 10), (18, 16), (38, 12), (39, 12)):
        for side in range(2):
            for learned in (False, True):
                for i in range(2):
                    e = _order(records, 0, step=8, side=i)
                    e.cast.hero = e.leader.hero = 1 + i
                    e.leader.level = levels * 2 + 1 if i == side else 17
                    e.leader.spellSpecialty = spell if i == side else 37
                    e.known = learned or i != side
                    r = vm.send_one("advanced_classes", "BattleCast", e, creature=-1)
                    assert r.force.expert == 2 * (learned and i == side)


def _order(records, spell, step=6, side=0):
    e = records["BattleCast"](step=step)
    e.battle.controller = e.order.side = side
    e.cast.spell, e.order.area, e.order.humanBattle = spell, 108, True
    e.leader.human = True
    return e


def _cast_bonuses(vm, records):
    for side in range(2):
        for spell, pieces, power, effect in (
                (38, (103, 13, 22, 25, 9), 50, 0), (39, (104, 14, 20, 26, 8), 45, 0),
                (36, (57, 58, 59), 0, 8), (43, (7, 16, 100, 28), 0, 4), (48, (31, 32, 33, 34, 35), 0, 2)):
            for owner in range(2):
                e = _order(records, spell, side=side)
                heroes = [records["Adventurer"](hero=i, human=True) for i in range(2)]
                for piece in pieces:
                    heroes[owner].worn[piece] = 1
                e.leader = heroes[side]
                change = records["CastChange"](factor=power)
                r = vm.send_one("advanced_classes", "BattleCast", e, creature=-1, change=change).change
                owns = side == owner
                assert r.factor == (power * 3 // 2 if owns else power)
                assert r.mirror == (owns and spell == 36)
                # Item 57 adds five strength. Magic Mirror scales by 7 + strength // 4.
                expected = effect if owns else (7 if spell == 36 else 0)
                assert r.effect == expected, (side, owner, spell, r.effect, expected)

    # A specialist with enough mana may pay the quoted extra cost. The
    # dialog disappears in automatic and quick combat and at exact double.
    e = _order(records, 15, step=5)
    e.cast.factor, e.cast.effect[0], e.order.costs[0] = 10, 10, 5
    e.leader.primary[2] = 8
    for specialty in (8, 24):
        e.leader.specialty = specialty
        for mana, auto, quick in ((10, 0, 0), (11, 0, 0), (11, 1, 0), (11, 0, 1)):
            e.cast.mana, e.order.automatic, e.battle.quick = mana, auto, quick
            r = vm.send_one("advanced_classes", "BattleCast", e, creature=-1)
            if mana > 10 and not auto and not quick:
                assert r.charge == 5 and b"22" in r.prompt
            else:
                assert not r.charge and not r.prompt

    e = _order(records, 53)
    e.leader.primary[2] = 35
    for specialty in (8, 24):
        e.leader.specialty = specialty
        for e.battle.quick in (False, True):
            r = vm.send_one("advanced_classes", "BattleCast", e, creature=-1, change=records["CastChange"](effect=2))
            assert r.change.effect == 3
    # Terek's specialty applies once, even across consecutive casts.
    e.leader.level, e.leader.spellSpecialty, e.battle.quick = 25, 53, False
    for _ in range(2):
        r = vm.send_one("advanced_classes", "BattleCast", e, creature=-1, change=records["CastChange"](effect=2))
        assert r.change.effect == 6

    # The battle adjusts type only on an Expert cast. Adventure summons
    # keep the basic creature or a messenger from an earlier listener.
    e = _order(records, 66, step=1)
    e.cast.elemental, e.cast.elementalHp, e.leader.primary[2] = 114, 35, 10
    e.cast.greater, e.cast.greaterHp, e.cast.mastery = 129, 41, 3
    r = vm.send_one("advanced_classes", "BattleCast", e, creature=114)
    assert (r.quantity, r.creature) == (13, 114)  # 450 HP
    e.order.officer.inherited = 5
    r = vm.send_one("advanced_classes", "BattleCast", e, creature=114)
    assert (r.quantity, r.creature) == (22, 114)  # 750 HP
    e.leader.career.skills[14] = 5
    r = vm.send_one("advanced_classes", "BattleCast", e, creature=164)
    assert (r.quantity, r.creature) == (58, 129)  # 2340 HP
    estimate = records["BattleEstimate"](cast=e.cast, leader=e.leader, order=e.order)
    estimate.hit.step = 3
    for unit, expected in ((114, 67), (164, 24)):
        estimate.cast.messenger, estimate.cast.messengerHp = 164, 100
        r = vm.send("BattleEstimate", estimate, creature=unit)
        assert (r.quantity, r.creature) == (expected, unit)


def _extra_casts(vm, records):
    # A hero with a general grant and a spell-specific one gets them in order.
    e = _order(records, 41, step=7)
    e.order.spent = True
    e.leader.spellSpecialty = 19
    r = records["BattleCastResult"](creature=-1)
    r.practice.state.force[0].special = r.practice.state.force[0].expert = 1
    vm.send_one("advanced_classes", "BattleCast", e, r)
    assert r.finish.recast and not r.practice.state.force[0].special and r.practice.state.force[0].expert == 1
    assert not any(r.finish.closed)
    r = vm.send_one("advanced_classes", "BattleCast", e, creature=-1, practice=r.practice)
    assert r.finish.recast and not r.practice.state.force[0].expert
    assert [i for i in range(10, 70) if not r.finish.closed[i]] == [19]
    assert not vm.send_one("advanced_classes", "BattleCast", e, creature=-1, practice=r.practice).finish.recast

    e.order.week, e.order.elemental = 38, True
    r = records["BattleCastResult"](creature=-1)
    r.practice.state.force[0].master = True
    vm.send_one("advanced_classes", "BattleCast", e, r)
    assert r.finish.recast and r.practice.state.force[0].casts == 1 and r.practice.state.force[0].master
    assert len([n for n in r.finish.messages if n.text]) == 1

    # A defending Master of Fire with Power 5 has a 35% chance,
    # even after control has passed to the attacker.
    e = _order(records, 64, step=7, side=1)
    e.order.spent, e.battle.controller = True, 0
    e.leader.career.skills[14], e.leader.primary[2] = 4, 5
    for roll in (34, 35):
        with vm.draws(roll) as asked:
            r = vm.send_one("advanced_classes", "BattleCast", e, creature=-1)
        assert asked == [(0, 99)] and r.finish.recast == (roll == 34)


def _spell_training(vm, records):
    e = _order(records, 66, step=1)
    e.order.area, e.leader.primary[2], e.order.officer.inherited = 72, 10, 5
    e.cast.elemental, e.cast.elementalHp = 114, 35
    # Strength 20 becomes 22 for the map size and then 16 with the Trainer.
    assert vm.send_one("advanced_classes", "BattleCast", e, creature=114).quantity == 630 // 35

    e = _order(records, 28)
    e.cast.mastery = 1
    h = e.leader
    h.hero, h.profession, h.worn[76] = 0, 0, 1
    # No school, a warrior with a Collar. The quota is one, the chance
    # starts at zero. Three learned Air Shields always improve protection.
    for points, rolls, learns in ((0, [0], False), (65, [49], True), (65, [50], False),
                                  (115, [99], True), (115, [29, 99], True), (115, [30], False)):
        h.points[1] = points
        e.battle.quick = len(rolls) == 2 or rolls == [30]
        r = records["BattleCastResult"](creature=-1)
        r.change.effect = 80
        r.practice.upgrade[28] = 3
        with vm.draws(*rolls) as asked:
            vm.send_one("advanced_classes", "BattleCast", e, r)
        assert asked == [(0, 99)] * len(rolls)
        assert (r.change.effect, r.change.lesson, r.practice.progress[28]) == (77, learns, int(learns))

    # Research on a defeated stack uses the same strict threshold.
    end = _order(records, 15, step=7)
    end.leader, end.order.spent, end.name = h, True, b"Magic Arrow"
    end.leader.level = 10
    end.order.hitSpell, end.subject.life, end.tier = 15, 2, 2
    for points, rolls in ((0, [0]), (65, [50]), (65, [49, 0, 0]), (115, [99, 0, 0])):
        end.leader.points[1] = points
        with vm.draws(*rolls) as asked:
            r = vm.send_one("advanced_classes", "BattleCast", end, creature=-1)
        assert asked == [(0, 99)] + ([(0, 10), (0, 3)] if len(rolls) == 3 else [])
        assert r.practice.progress[15] == int(len(rolls) == 3)

    # Each school uses the same shared progression where appropriate.
    e.battle.quick = False
    h.points[1] = 0
    for spell, track, bonus in ((30, 30, -10), (32, 30, -10), (55, 55, 3), (67, 66, 3), (69, 66, 3)):
        e.cast.spell = spell
        r = records["BattleCastResult"](creature=-1)
        r.change.effect = 50
        r.practice.upgrade[track] = 3
        with vm.draws(99):
            vm.send_one("advanced_classes", "BattleCast", e, r)
        assert r.change.effect == 50 + bonus and not r.change.lesson

    # The Fire Mage's second strike step uses the actual caster's equipment,
    # spell training and Foresight. Another side's orb cannot boost this cast.
    fire = records["BattleStrike"](stage=1, step=1)
    fire.impact.source.stack.side = 1
    fire.teams[0].leader.worn[0] = 81
    mage = fire.teams[1]
    mage.power, mage.officer.traits[5], mage.leader.worn[0] = 20, 100, 127
    fire.quote.spell, fire.quote.factor, fire.quote.upgrade = 21, 10, 3
    fire.quote.power.foresight.spell, fire.quote.power.foresight.power = 21, 7
    r = vm.send_one("advanced_classes", "BattleStrike", fire)
    assert (r.area.spell, r.area.quantity) == (21, 30 + 100 + 35 + 3 + 7 - 60)

    sheet = records["SpellBook"](terrain=2, area=108)
    sheet.leader.career.skills[25] = 3
    sheet.upgrade[11] = sheet.upgrade[13] = 2
    with vm.draws() as rolls:
        values = vm.send("SpellBook", sheet)
    assert not rolls and (values.effect[11], values.effect[13]) == (100, 70)
    assert values.rank[11] == values.rank[13] == values.rank[15] == 3
    assert values.places[11] == values.places[13] == 8 and values.places[15] == 9
    sheet.view = 3
    price = vm.send("SpellBook", sheet)
    assert price.cost == values.cost == 3 and not any(price.effect) and not any(price.places)
    for e.cast.spell, current in ((11, 125), (13, 80)):
        r = records["BattleCastResult"](creature=-1)
        r.change.effect = current
        r.practice.upgrade[e.cast.spell] = 2
        with vm.draws(0):
            vm.send_one("advanced_classes", "BattleCast", e, r)
        assert r.change.effect == current


def _spell_hits(vm, records):
    actions = schema.hitOrder.names.split()
    e = records["DamageContext"](step=5, spell=15, base=100)
    e.battle.controller = 0
    m, actor, victim = e.school, e.impact.source.stack, e.impact.target.stack
    m.order, actor.unit, victim.side = actions.index("cast"), 174, 1
    own, foe = e.teams
    own.mana = m.power.mana = 100
    own.discoveries[3] = 75  # 125% ordinary critical plus 75%.
    foe.leader.hero = 2
    for team in e.teams:
        team.leader.worn[:] = [-1] * 19
    o = own.officer
    o.level, o.magic = 20, 3
    o.traits[5] = o.traits[6] = 100

    def hit(*rolls, amount=100):
        with vm.draws(*rolls) as asked:
            r = records["BattleDamageResult"](damage=amount)
            r.school.burn = -1
            vm.send_one("advanced_classes", "BattleDamage", records["BattleDamage"](hit=e), r)
        assert asked == [(0, 99)] * len(rolls)
        return r

    def preview():
        with vm.draws():
            return vm.send("BattleEstimate", records["BattleEstimate"](hit=e), damage=100).damage

    # (60 + 20) * 120% * 75%. Roll zero cannot resist without Resistance.
    for number in (0, 1):
        own.leader.hero = number
        r = hit(0, 99)
        assert (r.damage, r.school.cost) == (72, 4)
    foe.career.skills[26] = 1
    assert hit(9, 99).damage == 0
    assert hit(10, 99).damage == 64
    foe.career.skills[26] = 0
    foe.leader.hero = -1
    assert hit(99).damage == 72
    foe.leader.hero = 2
    own.leader.hero = -1
    r = hit()
    assert (r.damage, r.school.cost) == (100, 0)
    own.leader.hero = 1
    o.master = True
    for path, chance in ((4, 30), (14, 20)):
        o.path = path
        # A hero gets the officer's bonus once. A commander gets it twice.
        own.human, m.order = True, actions.index("hero")
        assert hit(chance // 2 - 1).damage == 200 and hit(chance // 2).damage == 100
        own.human, m.order = False, actions.index("cast")
        r = hit(99, chance-1)
        assert (r.damage, r.cue.effect) == (144, 82)
        r = hit(99, chance)
        assert (r.damage, r.cue.effect) == (72, 0)
    o.master = False

    actor.unit, m.aim.count, m.aim.health = 179, 1, 100
    foe.leader.worn[0] = 37
    for m.aim.side, gold in ((1, 22), (0, 72)):
        r = hit(99, 99, 99)
        assert (r.school.gold, r.damage) == (gold, 22)
    assert preview() == 22
    m.aim.count = 0
    # The controller supplies the commander bonus and pays once across targets.
    actor.side = 1
    r = hit(99, 99)
    assert (r.damage, r.school.cost) == (22, 4)
    m.paid = True
    assert hit(99, 99).school.cost == 0
    actor.side = 0

    # A critical hero spell is available to Orrin too.
    m.order, own.human, own.discoveries[2] = actions.index("hero"), True, 10
    foe.leader.worn[0] = -1
    for number in (0, 1):
        own.leader.hero = number
        assert hit(9).damage == 200 and hit(10).damage == 100
    # Preview the mean of a weekly bonus without drawing it or a critical.
    m.week, e.spell = 17, 17
    assert preview() == 160
    m.week, e.spell, m.order = 0, 15, actions.index("none")
    own.career.path = 3
    for m.opening, n in ((False, 100), (True, 300), (False, 100)):
        for victim.slot in (0, 1):
            assert hit().damage == n

    # Only the victim's protection applies. A commander may replace the
    # incoming damage with a percentage of the basic value first.
    m.order = actions.index("attack")
    own.leader.worn[0] = 37
    for e.spell in (11, 13, 15, 25, 26, 57):
        assert hit().damage == 100
        foe.leader.worn[0] = 39
        assert hit().damage == 50
        foe.leader.worn[1] = 43
        assert hit().damage == 0
        foe.leader.worn[0] = foe.leader.worn[1] = -1
    foe.leader.worn[0] = 39
    victim.unit, e.base, foe.officer.magic = 183, 200, 1
    assert hit().damage == 130

    # Small repeat hits should do their base damage. Larger hits double,
    # then quadruple when the longer marker is present.
    own.leader.worn[0] = -1
    victim.side, victim.slot, victim.unit, e.spell, foe.career.skills[14] = 0, 0, 0, 13, 4
    for turns, multiplier in ((0, 1), (5, 2), (6, 4)):
        m.wall = turns
        assert hit(amount=10).damage == 10
        r = hit(amount=11)
        assert r.damage == 11 * multiplier
        if turns:
            assert r.cue.sound == (b"FIREBALL.wav" if turns > 5 else b"ExplosionMine.wav")
            assert r.school.influence.turns == 15

    # Adventurer's Fidelity adds to crit chance. No producer records a
    # growing lucky-strike bonus. School week 43 is disabled at the draw.
    m.order, m.week, e.spell, victim.unit, victim.side = actions.index("hero"), 0, 15, 0, 1
    own.discoveries[2], own.human = 0, True
    own.leader.worn[:] = [45, 46, 47, 48] + [-1] * 15
    foe.leader.worn[:] = [-1] * 19
    assert hit(15).damage == 200 and hit(16).damage == 100
    book = records["SpellBook"](area=108)
    book.leader.primary[2] = 20
    for item in (45, 46, 47, 48):
        book.leader.worn[item] = True
    assert vm.send("SpellBook", book).effect[15] == 0
    with vm.draws(43):
        monday = records["Turn"](phase=1, day=8, weekday=1, first=True, magicWeek=35)
        r = vm.send_one("advanced_classes", "Turn", monday)
        assert r.forecast.write and r.forecast.week == 0
