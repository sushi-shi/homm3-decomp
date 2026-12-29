"""Focused boundaries for the workshop, field training and machine slots."""

import schema
from advanced import MasterPanel, machine_card, secondary


def fix_workshop(vm, records, ref):
    with vm.profile("es_machine_capture"):
        control = schema.records["HeroCommand"]["control"].names.split().index("artifact")
        actions = schema.records["HeroCommandResult"]["action"].names.split()
        discard = schema.itemGain.names.split().index("discard")
        for slot in (13, 14, 15):
            event = records["HeroCommand"](control=control, slot=slot, held=-1, down=True, ctrl=True)
            event.artifact.item, event.artifact.machines = slot - 9, 1000000
            for phase, action_name in enumerate(("confirm", "consumeItem")):
                event.phase = phase
                response = vm.send_one("es_machine_capture", "HeroCommand", event)
                assert actions[response.action] == action_name and bool(response.prompt) == (phase == 0)
                assert (response.use.slot, response.use.gain, response.use.amount) == (slot, discard, 1000000)
            event.phase = 0
            for field, value in (("packed", True), ("machines", 0), ("item", 3)):
                old = getattr(event.artifact, field)
                setattr(event.artifact, field, value)
                assert not vm.send_one("es_machine_capture", "HeroCommand", event).action
                setattr(event.artifact, field, old)

    with vm.profile("advanced_classes"):
        def action(e):
            return vm.send_one("advanced_classes", "BattleAction", e)

        for turn, flags in ((-1, (0, 0)), (0, (1, 1)), (1, (0, 1))):
            for unit in (0, 146, 147):
                e = records["BattleAction"](stage=13, human=True, order={146: 7, 147: 11}.get(unit, 2))
                e.battle.round, e.battle.placement = max(0, turn), turn < 0
                e.actor.unit, e.actor.count, e.actor.generation = unit, 1, 44
                e.army.plan.levels[0] = e.army.plan.levels[6] = 3
                for attempt in range(2):
                    e.stage = 13
                    with vm.draws(50) as draws:
                        before = action(e)
                    assert draws == [(0, 99)]
                    for i in (16, 17):
                        if before.left[i].write:
                            e.left[i] = before.left[i].value
                    e.stage = 14
                    with vm.draws():
                        end = action(e)
                    r = end.change
                    expected = [flags[0] and unit in (146, 147), flags[1] and unit == 147]
                    assert list(r.again) == ([False, False] if attempt else expected)
                    assert bool(r.note) == bool(r.again[1])
                    if any(r.again):
                        e.spent[:] = r.again[:]
                        for i in (16, 17):
                            assert end.left[i].write and end.left[i].value == 0
                            e.left[i] = 0

        e = records["BattleAction"](stage=9, order=11)
        e.actor.unit, e.actor.count = 147, 1
        for i in range(4):
            ally = e.allies[i]
            ally.generation, ally.count, ally.initial = i + 1, 2, 3
        e.allies[1].temporary, e.allies[2].wound, e.allies[3].count = True, 1, 3
        assert list(action(e).change.wound[:]) == [True] + [False] * 20
        e.battle.quick = True
        assert not any(action(e).change.wound)
        e.battle.quick, e.attacker = False, -1
        assert not any(action(e).change.wound)
        e.attacker, e.stage = 0, 13
        e.target.count, e.army.plan.levels[18] = 1, 3
        assert not action(e).change.follow
        e.army.leader.career.skills[27] = 1
        r = action(e).change
        assert r.follow and (r.attack, r.defense, r.speed, r.health) == (5, 5, 1, 2)
        assert [i for i, ok in enumerate(r.dispel) if ok] == [42, 45, 50, 52, 54, 59, 60, 61, 62, 70, 71, 72, 73, 74, 75]

        # Arlach at 205 before the two shots cost five points each.
        e = records["BattleTraining"]()
        e.leader.hero, e.leader.level = 81, 91
        t = vm.send("BattleTraining", e)
        assert (t.efficiency, t.shots) == (195, 2)
        card = machine_card(records, e.leader, e.plan)

        def inspect():
            return vm.send_one("advanced_classes", "HeroCommand", card)

        for view in (0, 2):
            card.view = view
            assert b"Number of ballista shots in combat: {2}" in inspect().prompt
        card.held = 4
        assert not inspect().action
        card.held, card.artifact.packed = -1, True
        assert not inspect().action
        card.artifact.packed, card.slot = False, 14
        assert not inspect().action
        card.slot, card.right = 13, False
        assert not inspect().action
        field = records["StackDescription"](gear=card.artifact.gear)
        field.stack.unit = 146
        # The abbreviation {~r} has a four-byte color code (text.luau).
        assert b"Number of shots: \x03\x07\x07\x072\x1f" in vm.send("StackDescription", field).text
        field.stack.unit = 0
        assert not vm.send("StackDescription", field).text
        for rank, shots in enumerate((1, 1, 2, 2, 3, 4)):
            e.leader.hero, e.leader.career.skills[20] = 0, rank
            t = vm.send("BattleTraining", e)
            assert (t.shots, t.efficiency) == (shots, 100-5*shots)

        e = records["BattleEstimate"](luck=1)
        e.hit.step, e.hit.impact.source.stack.side = 8, 1
        team = e.hit.teams[1]
        team.leader.hero = -1
        team.leader.level, team.leader.specialty, team.career.skills[9] = 10, 9, 3
        r = vm.send("BattleEstimate", e)
        assert (r.chance, r.damage) == (4, 150)
        team.leader.hero = 0
        r = vm.send("BattleEstimate", e)
        assert (r.chance, r.damage) == (4, 190)

        for chosen in (0, 12):
            e = records["TownCommand"]()
            e.wallet.resources[:7] = [40]*6 + [50000]
            e.leader.career.skills[:] = [3]*28
            e.leader.worn[5] = True
            panel = MasterPanel(vm, e, chosen, 1)
            r = panel.buy()
            assert not r.upgrade.rank and not any(r.payment.change)
            assert b"Ballista" in r.view.box.text == panel.text[49] and panel.frame[43] == 2
            e.leader.worn[4], e.leader.worn[5] = True, False
            for old, allowed in ((0, True), (1, True), (2, False)):
                e.plan.levels[chosen] = old
                panel = MasterPanel(vm, e, chosen, 1)
                r = panel.buy()
                assert bool(r.upgrade.rank) == any(r.payment.change) == allowed
                assert bool(r.view.box.text) != allowed
            e.leader.career.skills[:] = [3 if i in (2, 6, 7, 11, 15, 22) else 0 for i in range(28)]
            assert panel.buy().upgrade.rank == 3
        assert b"ALL" in MasterPanel(vm, e, 23).buy().view.box.text

        # A stale price refreshes without taking a single resource.
        e = records["TownCommand"]()
        e.leader.worn[4] = True
        e.leader.career.skills[6:8] = [3, 3]
        e.wallet.resources[:7] = [40]*6 + [50000]
        panel = MasterPanel(vm, e, 0)
        before = panel.text[44]
        e.plan.levels[0] = 1
        stale = panel.buy()
        assert panel.text[44] != before and not stale.upgrade.rank and not any(stale.payment.change)
        assert panel.buy().payment.change[6] == -10000
        assert panel.send("right", 45).view.box.pictures[0].number == 3*6+2+2
        assert panel.send("release", 104).view.close == 1
        switch = panel.send(step="closed")
        assert switch.action == 1 and switch.view.values[:4] == [1, 0, -1, 0]
        panel.send()
        assert panel.sprite[41] == b"wm_ench.def" and not panel.visible[41]

        e = records["HeroLevel"](phase=1, owned=True, career=True, setup=True, human=True)
        e.leader.human = True
        for item in (49, 50):
            e.leader.worn[item] = True
        with vm.draws():
            assert not vm.send_one("advanced_classes", "HeroLevel", e).action
        e.setup, e.started = False, True
        with vm.draws(19, 0, 0, 0) as draws:
            r = vm.send_one("advanced_classes", "HeroLevel", e).lesson
        assert draws == [(0, 99), (0, 23), (0, 1), (0, 99)]
        assert (r.upgrade.index, r.upgrade.rank, r.primary) == (0, 1, 0) and b"Artificial Glory" in r.note
        e.leader.worn[51] = True
        with vm.draws(20, 24, 4):
            r = vm.send_one("advanced_classes", "HeroLevel", e).lesson
        assert (r.upgrade.rank, r.primary) == (0, 4) and r.praise and not r.note
        e.leader.worn[108] = True
        e.plan.levels[23] = 1
        for coin in (0, 1):
            with vm.draws(49, 23, coin, 25):
                r = vm.send_one("advanced_classes", "HeroLevel", e).lesson
            assert (r.upgrade.index, r.upgrade.expected, r.upgrade.rank) == ((23, 1, 2) if coin else (0, 0, 0))
            assert bool(r.note) == bool(coin) and not r.primary and b"AC_Warmachine." not in r.note
        with vm.draws(50, 99):
            assert not vm.send_one("advanced_classes", "HeroLevel", e).lesson.note

        e = records["HeroLevel"](phase=1, owned=True, career=True, setup=True, level=6)
        e.leader.level = 6
        e.leader.career.skills[0] = 1
        with vm.draws(12, 23, 22):
            r = vm.send_one("advanced_classes", "HeroLevel", e).lesson
        assert (r.upgrade.index, r.upgrade.rank) == (10, 1) and not r.note
        e.leader.career.skills[0] = 2
        with vm.draws(23):
            assert vm.send_one("advanced_classes", "HeroLevel", e).lesson.upgrade.index == 11
        e.leader.career.skills[0], e.leader.career.skills[6] = 0, 1
        with vm.draws(12):
            r = vm.send_one("advanced_classes", "HeroLevel", e).lesson
        assert (r.upgrade.index, r.upgrade.rank) == (0, 1)

        battle = records["BattleReward"](stage=2)
        e = battle.recipient
        e.maximum, e.retained = 100, True

        def mana():
            return vm.send_one("advanced_classes", "BattleReward", battle).field.mana

        e.leader.worn[5] = True
        e.plan.maintained = 5  # Exactly 100 percent after one shot.
        for start, expected in ((90, 92), (98, 100), (99, 100), (100, 100), (101, 101)):
            e.mana = start
            assert mana() == expected
            card = machine_card(records, e.leader, e.plan, 1, start, 100)
            assert b"Regenerates spell points after combat: {%d}" % (expected-start) in inspect().prompt
        e.plan.levels[16] = 3
        for start, expected in ((100, 133), (966, 999), (997, 999), (1002, 1002)):
            e.mana = start
            assert mana() == expected
        e.maximum = 1200
        assert mana() == 1035

        # A quick deployment records both sides, including hero zero.
        opened = records["BattleDeploy"](stage=5)
        for side in range(2):
            h = opened.leaders[side]
            h.id, h.plan.levels[10] = side, 1
            h.worn[4+side] = True
        snapshot = vm.send_one("advanced_classes", "BattleDeploy", opened)
        battle = records["BattleReward"](stage=3, human=True)
        for side in range(2):
            cells = snapshot.right if side else snapshot.left
            assert [(c.write, c.value) for c in cells[14:16]] == [(1, side+1), (1, 1 << side)]
            (battle.right if side else battle.left)[14:16] = [side+1, 1 << side]
            e = battle.recipient
            e.side, e.id, battle.step, e.owner = side, side, side, -1
            e.vacant[:], e.plan.levels[10], e.movement = [True]*3, 1, 1000
            out = vm.send_one("advanced_classes", "BattleReward", battle)
            edits = out.right if side else out.left
            assert all(c.write and not c.value for c in edits[14:16])
            assert (out.field.restore, out.field.time, out.field.service) == (1 << side, 300, 1)
            e.movement, e.plan.maintained = 200, 1000
            limited = vm.send_one("advanced_classes", "BattleReward", battle).field
            assert (limited.restore, limited.time, limited.service) == (1 << side, 200, 0)
            e.plan.maintained = 0
            e.vacant[side] = False
            assert not vm.send_one("advanced_classes", "BattleReward", battle).field.restore
        e = records["BattleDeploy"](stage=4)
        e.human[1] = e.wide[0] = True
        for side in range(2):
            e.leaders[side].id = side
            e.leaders[side].worn[4:7] = [True]*3
            e.leaders[side].plan.levels[0] = 1
            base = side*21
            e.vacant[base+1:base+11] = [True]*10
            for slot in (0, 11):
                e.stacks[base+slot].unit = 146

        def deploy():
            return vm.send_one("advanced_classes", "BattleDeploy", e).stacks

        for bank in (False, True):
            e.surrounded = bank
            for rank in (1, 2, 3):
                e.leaders[0].plan.levels[11] = e.leaders[1].plan.levels[11] = rank
                changes = deploy()
                assert [i for i, stack in enumerate(changes) if stack.morale] == [0, 21]
                extra = bank and rank == 3
                left = [51, 18, 153] + ([119, 168, 32] if extra else [])
                # The attacker's extra tent on 32 displaces the defender's cart.
                assert [s.hex for s in changes if s.unit] == left + ([67, 169] if extra else [67, 32, 169])
                strong = [0, *range(1, len(left)+1), 11] if bank and rank>=2 else []
                for i, s in enumerate(changes):
                    assert (s.health, s.attack, s.defense) == ((400, 10, 10) if i in strong else (0, 0, 0))
        e.blocked[52] = e.blocked[33] = True
        assert [s.hex for s in deploy() if s.unit] == [18, 153, 119, 168, 67, 32, 169]
        e.vacant[:21] = [False]*21
        assert [s.hex for s in deploy() if s.unit] == [67, 32, 169]
        e.human[1] = False
        assert not any(s.health or s.unit or s.morale for s in deploy())

        e = secondary(records)
        target, leader = e.hit.impact.target.stack, e.hit.teams[0]
        e.hit.impact.source.stack.unit = 146
        levels = e.hit.physical.plans[0].levels
        leader.leader.hero, leader.power = 2, 8
        leader.discoveries[3] = 75  # 125 base + 75 = 200 percent.

        def shot(*rolls):
            with vm.draws(*rolls):
                return vm.send_one("advanced_classes", "BattleDamage", e, damage=100)

        for rank, blast in enumerate((20, 33, 50), 1):
            levels[12] = rank
            for previous in (0, 1):
                e.left[18] = previous
                r = shot()
                assert r.left[18].write and r.left[18].value == 1
                assert r.secondary.nearby == blast
                assert (r.secondary.effect, r.secondary.radius) == ((9, 2) if rank == 3 and not previous else (53, 1))
        event = records["BattleAction"](stage=4)
        event.left[18] = 1
        clear = action(event)
        assert clear.left[18].write and not clear.left[18].value and not clear.right[18].write
        levels[12], levels[13] = 0, 3
        for chance, roll, crit in ((0, 0, False), (20, 19, True), (20, 20, False), (20, 99, False), (100, 99, True)):
            leader.discoveries[2] = chance
            r = shot(roll)
            assert bool(r.secondary.flash) == crit and r.damage == (540 if crit else 270)
        # AC 31811 omitted the target. An unrelated shocked attacker
        # contributes nothing. Electric Shock on the victim adds 10 and 20.
        leader.discoveries[2] = 0
        e.hit.physical.source.turns[19] = 1
        assert shot(0).damage == 270
        e.hit.physical.target.turns[19] = 1
        assert shot(9).damage == 594 and shot(10).damage == 270
        for rank in (1, 2):
            levels[13] = rank
            assert not shot(0).secondary.flash
        levels[13] = 0
        for rank, threshold in enumerate((15, 20, 50), 1):
            levels[14] = rank
            r = shot(threshold-1, 6).secondary
            assert (r.spell, r.power) == (18, 80*2**rank)
            assert shot(threshold).secondary.spell == 0
        levels[14], levels[2] = 0, 3
        target.speed, target.health = 2, 1
        e.targetMark = -13  # Signed high bits and both Shield flags.
        r = shot()
        p = r.physical
        assert p.shown[0] == 14 and (p.attack, p.defense, p.speed, r.secondary.health) == (0, 0, 0, 0)
        assert r.targetMark.write and r.targetMark.value == -9
        target.attack, target.defense, target.speed, target.health = 7, 4, 6, 100
        e.targetMark = r.targetMark.value
        r = shot(34)
        p = r.physical
        assert (p.attack, p.defense, p.speed, r.secondary.health) == (-4, -3, -1, -4)
        assert r.targetMark.value == -5 and not shot(35).targetMark.write
        levels[2], leader.leader.worn[14] = 0, 5
        for rank, base in enumerate((10, 15, 30), 1):
            levels[17], leader.leader.worn[0] = rank, -1
            r = shot().physical
            assert r.burn == base and (r.casts[0].spell, r.casts[0].turns) == (21, 1)
            leader.leader.worn[0] = 81
            assert shot().physical.burn == base+5
        target.side = 0
        assert shot().physical.casts[0].turns == 2
        e.hit.physical.target.turns[31], e.hit.physical.target.rank[31] = 1, 3
        assert not shot().physical.burn

        e = records["TownCommand"]()
        e.plan.levels[5] = 2
        assert b"+3 minimum and maximum damage" in MasterPanel(vm, e, 5).right(41)
        e.plan.levels[16] = 2
        detail = MasterPanel(vm, e, 16).right(41)
        assert b"Amount: {+30}" in detail and b"efficiency: {+25%}" in detail
        for previous, percent in enumerate((25, 50, 100)):
            e.plan.levels[14] = previous
            assert b"Scaling: (%d%%)" % percent in MasterPanel(vm, e, 14).right(41)

        e = secondary(records, 0)
        source, target = e.hit.impact.source.stack, e.hit.impact.target
        source.count, source.health = 4, 100
        target.stack.unit, target.stack.health = 148, 100
        e.hit.teams[1].leader.hero = 0
        target.stack.count, target.hp = 1, 40

        def trap(amount):
            return vm.send_one("advanced_classes", "BattleDamage", e, damage=amount).secondary

        for rank, damage in enumerate((2100, 2600, 3600), 1):
            e.hit.physical.plans[1].levels[15] = rank
            target.stack.unit, target.name = 148, b"Ammo Cart"
            assert not trap(39).recoil
            r = trap(40)
            assert r.recoil == damage and b"Ammo Cart" in r.cue.message
            target.stack.unit, target.name = 146, b"Ballista"
            r = trap(40)
            assert r.recoil == (damage if rank == 3 else 0)
            assert (b"Ballista" in r.cue.message) == (rank == 3)
        target.stack.unit, target.stack.count, target.hp = 148, 2, 200
        assert not trap(110).recoil
        e.hit.teams[0].leader.hero, e.hit.teams[0].career.skills[26], e.hit.impact.kind = 3, 5, 2
        assert trap(200).recoil == 2700
        e.hit.physical.human = False
        assert not trap(200).recoil

        battle = records["BattleAction"](stage=15)
        e, target = battle.army, battle.target
        e.present, e.capacity, battle.previous.unit = True, 500, 147
        target.health, target.count, target.initial = 100, 3, 5
        e.leader.level, e.leader.career.skills[27], e.plan.maintained = 1, 1, 5

        def treatment(*rolls):
            with vm.draws(*rolls):
                return vm.send_one("advanced_classes", "BattleAction", battle).recovery

        for injury, count, wound in ((21, 3, 1), (20, 3, 0), (19, 4, 99)):
            target.wound = injury
            r = treatment(1, 0)
            assert (r.count, r.wound, r.healed, r.capacity) == (count, wound, 20, 480)
            assert b"resurrects {%d} units" % (count-3) in r.note
        target.health, target.wound = 10, 0
        r = treatment(1, 0)
        assert (r.count, r.wound) == (5, 0) and b"resurrects {2} units" in r.note
        target.initial = 4
        r = treatment(1, 0)
        assert (r.count, r.wound) == (4, 0) and b"resurrects {1} units" in r.note
        e.plan.levels[8] = 3
        for kind, stat, label in ((5, 3, b"damage"), (6, 4, b"speed")):
            r = treatment(0, 1, kind)
            assert r.improve == stat and label+b" by +1" in r.learned
        e.plan.levels[8] = 0
        e.officer.level, e.officer.traits[6], e.officer.second = 4, 100, 2
        e.commanded = True
        assert treatment(0, 0).healed == 29
        e.commanded = False
        assert treatment(0, 0).healed == 19
        battle.battle.quick = True
        assert not treatment().healed
        battle.battle.quick, e.present = False, False
        assert not treatment().healed
