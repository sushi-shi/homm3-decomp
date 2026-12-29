"""Direct checks of corrected physical hits and battle setup."""


from advanced import MasterPanel


def fix_strikes(vm, records, ref):
    with vm.profile("advanced_classes", "wog_commanders"):
        # The displayed current and prospective levels use the same corrected description.
        for level in (1, 2, 3):
            e = records["TownCommand"]()
            e.plan.levels[5] = level
            panel = MasterPanel(vm, e, 5, 1)
            for actual, text in ((level, panel.right(3)), (min(level+1, 3), panel.right(41))):
                if actual == 3:
                    assert b"+3 minimum and maximum damage" in text and b"Min and max damage: +{3}" in text
                else:
                    assert b"Max damage: +{%d}" % actual in text and b"minimum" not in text

        for faction in (1, 6):
            for spell in (27, 43, 53):
                cast = records["OfficerSpell"](casting=spell, target=1)
                cast.officer.faction = faction
                assert vm.send("OfficerSpell", cast).charge == ((faction, spell) in ((1, 27), (6, 43)))
                cast.target = 0
                assert not vm.send("OfficerSpell", cast).charge
        for side in (0, 1):
            e = records["Hit"](part=1, action=1, aimed=1, damage=100, quick=1, acting=side)
            e.attacker.side, e.target.side = side, 1-side
            e.attacker.control, e.attacker.unit, e.attacker.count = side, 174+side*9, 1
            e.target.life = 500
            attacker, defender = e.sides[side], e.sides[1-side]
            attacker.present = defender.present = 1
            attacker.officer.path, attacker.officer.kills, attacker.officer.master = 13, 35, 1
            defender.leader.career.path, defender.leader.career.level = 1, 5
            for answer, initial, final in ((False, 100, 100), (True, 50, 70)):
                e.answer, e.part, e.damage = answer, 1, 100
                with vm.draws(100, 100, 99):
                    strike = vm.send("Hit", e, transfer=-1)
                assert strike.damage == initial
                e.part, e.damage = 2, strike.damage
                assert vm.send("Hit", e, transfer=-1).damage == final
            d = records["BattleStrike"](stage=1, step=3)
            d.impact.source.stack.unit, d.impact.source.stack.side = e.attacker.unit, side
            d.teams[side].officer = attacker.officer
            for role in (2, 3):
                d.impact.role = role
                for fresh, coin, extra in ((True, 0, False), (True, 1, True), (False, 1, False)):
                    d.fresh = fresh
                    with vm.draws(coin):
                        r = vm.send_one("advanced_classes", "BattleStrike", d)
                        assert r.follow == int(extra)
            for role in (0, 1):
                d.impact.role = role
                with vm.draws():
                    assert not vm.send_one("advanced_classes", "BattleStrike", d).follow

        e = records["Hit"](part=1, action=2, kind=1, shooting=1, damage=100, aimed=1, quick=1)
        e.target.life = 100
        e.target.side = 1
        e.attacker.unit, e.attacker.count = 176, 1
        owner = e.sides[0]
        owner.present, owner.maximum, owner.name = 1, 100, b"Solmyr"
        o = owner.officer
        o.level, o.traits[6] = 10, 100
        for mana, award in ((97, 2), (98, 2), (99, 1), (100, 0), (105, 0)):
            owner.mana = mana
            with vm.draws(100, 99):
                r = vm.send("Hit", e, transfer=-1)
            assert r.mana == award
            assert r.notes[0].value == (ref.say("AC_Misc.Temple Guardian", points=award, hero="Solmyr")
                                        if award else b"")

        e.attacker.unit, e.action, e.shooting = 179, 1, 0
        for kind, life, prior, expected in ((0, 100, 0, 80), (2, 100, 0, 64), (2, 17, 0, 10),
                                             (2, 100, 999999, 1), (2, 100, 1000000, 0)):
            e.kind, e.target.life, owner.gold = kind, life, prior
            with vm.draws(100, 100, 99):
                assert vm.send("Hit", e, transfer=-1).gold == expected

        e.kind, e.attacker.unit = 0, 174
        for path, inherited in ((3, 0), (29, 3)):
            o.path, o.inherited, o.master = path, inherited, 1
            for speed in range(1, 6):
                for attack in range(4):
                    e.target.speed, e.target.attack = speed, attack
                    for cut in (1, 2):
                        with vm.draws(100, 100, 1, cut, 99):
                            r = vm.send("Hit", e, transfer=-1)
                        assert r.speed == min(0, max(3, speed-cut)-speed)
                        assert r.attack == min(0, max(1, attack-cut)-attack)
            with vm.draws(100, 100, 0, 99):
                r = vm.send("Hit", e, transfer=-1)
            assert r.attack == r.speed == 0

        e.quick, o.path, o.inherited, o.master = 0, 0, 0, 0
        h = owner.leader
        h.level, h.worn[38] = 10, 1
        for dragon, angels, fire in ((3, 0, 25), (4, 0, 75), (5, 0, 175), (0, 4, 25), (0, 5, 25)):
            for i in range(6):
                h.worn[39+i] = i < dragon
                h.worn[31+i] = i < angels
            for orb in (0, 1):
                h.worn[81] = orb
                with vm.draws(100, 100, 1, 5, 99):
                    r = vm.send("Hit", e, transfer=-1)
                assert r.damage == 100 + fire*(1+orb)
        e.target.turns[31] = 1
        with vm.draws(100, 100, 1, 99):
            assert vm.send("Hit", e, transfer=-1).damage == 100

        d = records["BattleStrike"](stage=1, step=2, kills=1)
        d.impact.source.stack.unit, d.impact.source.stack.count = 174, 1
        o = d.teams[0].officer
        o.path, o.maximum = 9, 100
        for d.impact.ranged in (0, 1):
            with vm.draws():
                r = vm.send_one("advanced_classes", "BattleStrike", d)
            assert not r.study and not r.credit
        d.fired, d.impact.ranged = 1, 0
        with vm.draws(0):
            r = vm.send_one("advanced_classes", "BattleStrike", d)
        assert r.study and not r.credit
        d.fired, d.step, d.impact.target.stack.count = 0, 4, 1
        target = d.impact.target.stack
        target.attack, target.defense, target.speed = 5, 5, 6
        o.level, o.traits[6], o.path = 20, 100, 25
        for unit, second in ((174, 128), (181, 0), (174, 0)):
            d.impact.source.stack.unit, o.second = unit, second
            with vm.draws(*((0, 6) if second or unit == 181 else ())):
                r = vm.send_one("advanced_classes", "BattleStrike", d)
            effect = r.target
            assert (effect.attack, effect.defense, effect.speed) == (
                (-2, -2, -1) if second or unit == 181 else (0, 0, 0))

        for side in range(2):
            action = records["BattleAction"](stage=8)
            action.actor.side, action.actor.health = side, 103
            action.options.commander, action.options.revivable = 1, 1
            leader = action.options.officer
            leader.path, leader.master, leader.kills = 8, 1, 40
            kept = (action.left, action.right)[side]
            for first, spent, amount in ((0, 0, 0), (1, 0, 25), (2, 1, 0)):
                action.battle.round, kept[9] = first, spent
                r = vm.send_one("advanced_classes", "BattleAction", action)
                assert r.support.revive == amount and bool(amount) == bool((r.left, r.right)[side][9].write)
                assert not (r.right, r.left)[side][9].write

            action.stage, action.actor.count, leader.path = 9, 1, 15
            board = action.options.formation
            board.room, kept[6] = 1, 2
            board.spaces[0].hex = 87
            for quick, free, attempts in ((True, True, 0), (False, False, 41), (False, True, 1)):
                action.battle.quick, board.spaces[0].open = quick, free
                rolls = [148-146] + [0]*attempts if attempts else []
                with vm.draws(*rolls):
                    r = vm.send_one("advanced_classes", "BattleAction", action)
                out = (r.left, r.right)[side]
                if attempts == 1:
                    assert r.support.arrival.unit == 148 and r.support.arrival.health == 1400
                    assert out[6].write and out[6].value == 1 and out[11].write and out[11].value == 1
                else:
                    assert not r.support.arrival.count and not out[6].write and not out[11].write

        order = records["HitStart"](action=3)
        order.actor.unit, order.side.present = 174, 1
        for hero in (36, 105, 128, 99):
            order.side.leader.hero = hero
            with vm.draws(1, 1, 100) as rolls:
                vm.send("HitStart", order)
            assert rolls == [(0, 2), (0, 3), (0, 100)]

        # A responding Soul Eater at 150 percent differs from the acting hero.
        e = records["HitOver"](before=20, after=0, passive=150)
        e.side.officer.traits[6] = 50
        e.bones[0].unit, e.bones[0].room = 56, 100
        e.bones[1].unit, e.bones[1].room = 57, 0
        with vm.draws():
            r = vm.send("HitOver", e)
        assert (r.slot, r.raised) == (0, 6)
        e.bones[7].unit, e.bones[7].room = 57, 100
        e.shooting = True
        with vm.draws():
            r = vm.send("HitOver", e)
        assert (r.slot, r.raised) == (7, 3)
        e.bones[1].room = 1
        for draw, slot, count in ((1, 1, 1), (2, 7, 3)):
            with vm.draws(draw) as rolls:
                r = vm.send("HitOver", e)
            assert rolls == [(1, 2)] and (r.slot, r.raised) == (slot, count)
        e.after = 20
        with vm.draws():
            assert not vm.send("HitOver", e).raised
