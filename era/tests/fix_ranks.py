"""Army movements use native placement, signed storage and unsigned XP shares."""

import schema


def fix_ranks(vm, records):
    def movement(kind, slots=2):
        e = records["StackChange"](schema.stackMove.names.split().index(kind), slots)
        for i in range(slots):
            e.before[i].unit = e.before[i].banner = e.unit[i] = -1
        return e

    def stack(e, slot, count, points, order=-1, copies=0):
        s = e.before[slot]
        s.unit = e.unit[slot] = 0
        s.count = count
        s.experience = points if points < 2**31 else points-2**32
        s.banner, s.banners = order, copies

    def result(e):
        with vm.draws():
            return vm.send("StackChange", e)

    with vm.profile("es_battle_experience"):
        for count, other, xp, fresh in ((100000,100000,29750,0),
                                        (2**31-2,1,2**32-1,2**32-2),
                                        (2**30,2**30-1,2**32-1,31)):
            for donor in (0,1):
                e = movement("split")
                stack(e, donor, count, xp, 1, 1)
                stack(e, 1-donor, other, fresh, 6, 3)
                e.count[1-donor] = count+other
                e.unit[donor] = -1
                r = result(e)
                a, b = r.after[donor], r.after[1-donor]
                assert not r.refuse and not a.banners and not a.experience
                assert (b.banner, b.banners) == (6,4)
                assert b.experience % 2**32 == (count*xp+other*fresh)//(count+other)
        e = movement("combine")
        stack(e, 0, 3, 12, 1, 2)
        stack(e, 1, 5, 4, 6, 2)
        e.unit[0], e.count[1] = -1, 8
        r = result(e)
        assert not r.refuse and r.after[1].banner == 1 and r.after[1].banners == 4
        e.before[0].banners += 1
        assert result(e).refuse
        e = movement("merge", 14)
        stack(e, 0, 1, 1003, 5, 1)
        stack(e, 7, 1, 1001, 6, 1)
        stack(e, 8, 1, 1002, 1, 1)
        e.unit[7] = e.unit[8] = -1
        e.count[0], e.sources[0] = 3, 1 | (1 << 7) | (1 << 8)
        r = result(e)
        assert not r.refuse and r.after[0].experience == 1002
        assert r.after[0].banner == 6 and r.after[0].banners == 3
        e = movement("trade",14)
        stack(e, 0, 1, 10)
        stack(e, 7, 2, 11, 6, 1)
        e.count[0], e.count[7] = 2,1
        r = result(e)
        assert r.after[0].experience == 11 and not r.after[0].banners
        assert r.after[7].experience == 11 and r.after[7].banners == 1
        for kind, expected in (("trade",77), ("camp",38), ("recruit",38),
                               ("upgrade",57), ("replace",77), ("arrival",39)):
            e = movement(kind, 1)
            stack(e, 0, 4, 77)
            e.count[0] = 8
            assert result(e).after[0].experience == expected
        e = movement("purchase",7)
        stack(e, 0, 2, 11)
        stack(e, 3, 2, 10, 4, 2)
        e.unit[3] = -1
        e.sources[0], e.count[0] = 9, 8
        r = result(e)
        assert not r.refuse and r.after[0].experience == 5 and r.after[0].banners == 2

        budget = records["TrainingBudget"](player=5)
        budget.rates.army, budget.rates.garrison, budget.rates.base = 125,10,50
        for hero, start, end in ((0,100,700), (5,1000,900), (155,5000,35000)):
            budget.owned[hero] = True
            budget.baseline[hero], budget.current[hero] = start,end
        budget.current[1] = 1000000
        with vm.draws():
            r = vm.send("TrainingBudget", budget)
        assert r.army[0] == 812 and r.army[155] == 37562
        assert not r.army[1] and not r.army[5] and r.garrison == (812+37562)//10
        budget.current[155] = 2**31-1
        budget.rates.army, budget.rates.garrison = 10000,1
        with vm.draws():
            r = vm.send("TrainingBudget", budget)
        assert r.army[155] == 2**31-1 and r.garrison == 2**31-1-5000+50+650

    # A hero spell and the casting creature have different order codes.
    # Only the latter starts a lesson, after every order replacement.
    for setting in (0,1):
        with vm.profile(f"es_battle_experience {setting}"):
            action = records["BattleAction"](stage=11, training=True)
            action.actor.life = action.actor.generation = 1
            for order in range(14):
                action.order = order
                for placement in (False, True):
                    action.battle.placement = placement
                    with vm.draws():
                        r = vm.send_one("es_battle_experience", "BattleAction", action)
                    assert bool(r.measure) == bool(setting and not placement and order in (6,7,10))
            action.order, action.battle.placement = 6, False
            for stage, available, generation in ((0,1,1), (11,0,1), (11,1,0)):
                action.stage, action.training, action.actor.generation = stage, available, generation
                assert not vm.send_one("es_battle_experience", "BattleAction", action).measure

    # Row projection starts with real cells, then resolves the Metamorph,
    # Advanced Classes, option 742 and Enhanced Monsters in that order.
    with vm.profile("wog_metamorphs", "gem_scripts"):
        with vm.draws():
            assert vm.order("CreatureRanks") == [
                ("wog_metamorphs", 1100), ("engine_ranks", 1000), ("gem_scripts", 900)]
            full = records["CreatureRanksResult"]()
            for row in full.rows:
                row.kind, row.detail = ord("f"), ord("B")
            full.rows[10].kind, full.rows[10].detail = ord("p"), 67
            full.rows[12].kind, full.rows[12].detail = ord("j"), 69
            e = records["CreatureRanks"](unit=165, classes=True, penetration=20)
            vm.send("CreatureRanks", e, full)
            assert full.rows[10].kind == ord("r") and full.rows[10].level[10] == 80
            assert full.rows[12].kind == ord("b") and full.rows[12].level[:] == [20] * 11
            assert sum(row.kind == ord("f") for row in full.rows) == 12

            full.rows[9].kind, full.rows[9].level[2] = ord("D"), 41
            full.rows[13].kind, full.rows[13].level[2] = ord("m"), 6
            e.basic, e.penetration, e.slowImmune = True, 0, True
            vm.send("CreatureRanks", e, full)
            assert [(r.kind, r.level[2]) for r in full.rows[:3]] == [
                (ord("D"), 41), (ord("m"), 6), (ord("w"), 1)]
            assert full.rows[2].detail == ord("S")
            assert all(not any(bytes(row)) for row in full.rows[3:])

            # Fallback tier interpolation, including fractional HP and the
            # banner that doubles the gain before percentage rounding.
            stats = records["StackBonuses"](unit=0, tier=3, rank=7, previous=-1, banner=0)
            stats.base.hp = 15
            g = vm.send("StackBonuses", stats).gain
            assert (g.hp, g.attack, g.defense, g.low, g.high) == (13,3,3,3,3)
            stats.tier, stats.banner = 6, 3
            g = vm.send("StackBonuses", stats).gain
            assert (g.hp, g.attack, g.defense, g.low, g.high) == (5,6,6,11,13)

            # A promotion retains spent actions and avoids reapplying a
            # flag that was already available at the preceding rank.
            stats.sheet, stats.banner = True, 8
            for row, kind, op, level in zip(stats.rows, "HADmMSOPRfff", "%+++-=++=SFE",
                                            (25,2,4,1,1,9,3,1,3,1,0,2)):
                row.kind, row.detail, row.level[7] = ord(kind), ord(op), level
            stats.base.speed, stats.base.responses = 6, 0
            stats.rows[9].level[6] = 1
            r = vm.send("StackBonuses", stats)
            g = r.gain
            assert (g.hp, g.attack, g.defense, g.low, g.high, g.speed) == (4,2,4,1,-1,3)
            assert (g.shots, g.spells, g.responses) == (3,1,4)
            assert r.traits[9:12] == [1,-1,0]
            stats.previous, stats.banner = 6, 1
            r = vm.send("StackBonuses", stats)
            assert not any(r.traits) and r.gain.attack == 6 and r.gain.responses == 2
            stats.previous, stats.keepAbilities, stats.meleeOnly = -1, True, True
            r = vm.send("StackBonuses", stats)
            assert not any(r.traits) and r.gain.shots == 0 and r.gain.spells == 1

    # A product exactly one point below a complete unit rounds up in
    # floating point. A wound one point above a multiple rounds down.
    with vm.profile("wog_metamorphs"):
        maximum, cost = 2147483647, 2147483600
        e = records["Metamorph"](0,165,165,cost-1,cost-1,cost-1,-1,0)
        e.hp[165], e.hp[0], e.level[0] = cost+1, cost, 1
        e.high[0] = e.fight[0] = e.room[0] = 1

        def form():
            return vm.send_one("wog_metamorphs", "Metamorph", e, unit=-1)

        with vm.draws(5,0):
            r = form()
        assert (r.unit,r.count) == (0,cost-1)
        e.hp[0] = 1
        with vm.draws(5):
            assert form().unit == -1
        e.phase, e.victim = 1, 0
        with vm.draws():
            assert form().unit == -1
            e.hp[0] = cost
            assert form().count == cost-1
            e.room[0] = 0
            assert form().unit == -1
            e.phase, e.unit = 2, 0
            e.hp[165], e.hp[0] = cost, cost-1
            e.initial, e.current, e.count = maximum, cost, 1
            assert form().count == maximum - (cost-1)
