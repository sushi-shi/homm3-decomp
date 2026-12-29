"""An empty selectable profile still has the plugin's adventure sites."""


def fix_visits(vm, records):
    with vm.profile():
        module = "engine_visits"
        assert (module, -1000) in vm.order("AdventureUse")
        assert (module, -1000) in vm.order("AdventureQuery")
        gate = records["AdventureQuery"](purpose=4)
        access, view = gate.access, gate.offer.visit

        def blocked(obj, subtype):
            view.object, view.subtype = obj, subtype
            with vm.draws() as ranges:
                answer = vm.send_one(module, "AdventureQuery", gate)
            assert not ranges and answer.handled
            return answer.blocked

        # The 41 WoG HE:Y restrictions in DHVC_Table, including both
        # monoliths, three shrines, five dwelling types and Cartographers.
        restrictions = (
            (109,), (17, 20, 216, 217, 218), (4,), (61,), (32,), (100,), (41,), (23,),
            (51,), (47,), (104,), (107,), (113,), (103,), (101,), (55,), (79,), (97,),
            (31,), (84,), (35,), (88, 89, 90), (42,), (13,), (13,), (13,), (7,), (43, 44),
            (57,), (60,), (99,), (63,), (62,), (58,), (80,), (81,), (94,), (102,), (95,),
            (49,), (111,),
        )
        for ban, objects in enumerate(restrictions, 22):
            subtype = {45: 1, 46: 2, 47: 0, 53: 0}.get(ban, 7)
            for obj in objects:
                access.fates[ban] = True
                assert blocked(obj, subtype), (ban, obj)
                if obj in (13, 63):
                    assert not blocked(obj, subtype + 1)
                access.fates[ban] = False
                assert not blocked(obj, subtype)

        # A town opens one day earlier to the player who demolished it.
        access.haunted, access.destroyed, access.duration = True, 12, 6
        access.owner, access.destroyer, view.wallet.player = 5, 0, 0
        view.day = 17
        assert blocked(98, 0)
        view.day = 18
        assert not blocked(98, 0)
        view.wallet.player = 5
        assert blocked(98, 0)
        access.garrison = True
        assert not blocked(98, 0)
        view.wallet.player = 1
        assert blocked(98, 0)
        view.day = 19
        assert not blocked(98, 0)

        use = records["AdventureUse"]()
        query = records["AdventureQuery"]()
        offer = use.offer
        place = offer.visit
        offer.spells[0].id, offer.spells[0].level, offer.spells[0].value = 19, 4, 4200
        offer.spells[1].id = -1
        offer.goldValue = 2500
        for line in range(7):
            use.messages[line].value = str(line).encode()

        def lesson():
            pick = records["AdventureUseResult"]()
            pick.pictures[0].kind = pick.pictures[1].kind = -1
            return vm.send_one(module, "AdventureUse", use, pick)

        def value():
            query.offer = offer
            with vm.draws() as ranges:
                answer = vm.send_one(module, "AdventureQuery", query)
            assert not ranges and answer.handled
            return answer.value

        # Known spell, no book, level and Wisdom have distinct refusal messages.
        place.object, place.subtype, place.level = 89, 20, 14
        offer.spells[0].known = 1
        for status in range(1, 5):
            r = lesson()
            assert r.mode == 2 and r.see and r.text.endswith(str(status).encode())
            assert not r.options[0].id and not value()
            if status == 1:
                offer.spells[0].known = 0
            elif status == 2:
                offer.book = 1
            elif status == 3:
                place.level = 15
            else:
                offer.wisdom = 2
        for place.subtype, place.level in ((20, 15), (0, 14)):
            r = lesson()
            assert value() == 4200 and r.mode == 3 and r.options[0].id == 1
            assert (r.options[0].change.mark, r.options[0].change.teach) == (1, 1)
            assert (r.pictures[0].kind, r.pictures[0].id) == (9, 19)

        place.object, place.subtype = 144, 12
        place.wallet.resources[6] = 2000
        offer.spells[1].id, offer.spells[1].level, offer.spells[1].value = 23, 4, 1300
        assert value() == 5000
        # The second physical shelf can be the first button. The first
        # physical shelf can be the only one the computer can use.
        for unavailable, remaining, worth in ((0, 1, 800), (1, 0, 3700)):
            offer.spells[unavailable].known = 1
            for place.human in (0, 1):
                r = lesson()
                assert r.mode == 5 and value() == worth
                assert r.pick == r.options[0].id == remaining + 1 and not r.options[1].id
                assert r.pictures[0].id == offer.spells[remaining].id
                change = r.options[0].change
                assert change.teach == remaining + 1 and change.take and change.mark == 2
                assert list(change.payment.change) == [0] * 6 + [-2000, 0]
            offer.spells[unavailable].known = 0
        offer.spells[0].level = 5
        assert lesson().options[0].id == 2 and value() == 800
        place.wallet.resources[6] = 1999
        assert lesson().mode == 2 and not value()
        place.wallet.resources[6] = 2000
        offer.used = 1
        assert lesson().mode == 2 and not value()
        offer.used = 0
        place.subtype = 6
        offer.experienceFactor, offer.experienceValue = 12500, 20000
        r = lesson()
        assert r.mode == 4 and r.pick == 1 and value() == 3750
        assert r.options[0].change.payment.change[6] == -1000
        assert r.options[0].change.experience == 2500
        place.subtype, offer.primary[2], offer.primary[3] = 2, 9, 8
        r = lesson()
        assert r.mode == 5 and r.pick == 2 and r.options[1].change.primary[3] == 2
        place.subtype = 1
        assert lesson().mode == 0

    with vm.profile("es_mana_shrines"):
        end = records["AdventureEnd"](sameObject=1, knowledge=3, mana=30)
        end.visit.object, end.visit.day = 90, 8
        result = vm.send_one("es_mana_shrines", "AdventureEnd", end)
        assert result.change.mark == 3 and not result.change.mana
        for end.sameObject, end.outcome, end.lastDay in ((0, 0, 0), (1, 2, 0), (1, 3, 8)):
            end.mana = 1
            result = vm.send_one("es_mana_shrines", "AdventureEnd", end)
            assert not result.change.mark and not result.change.mana

    with vm.profile("wog_map_rules 65536"):
        event = records["AdventureEnter"](mapRules=65536)
        event.visit.day, event.visit.object = 17, 12
        for event.visit.origin, event.lastRaid, event.mapRules in ((1, 0, 65536), (0, 17, 65536), (0, 0, 0)):
            with vm.draws() as ranges:
                result = vm.send_one("wog_map_rules", "AdventureEnter", event, enemy=-1)
            assert not ranges and result.enemy == -1 and not result.rememberRaid

    with vm.profile("wog_chest", "wog_chest_ii"):
        event = records["AdventureUse"]()
        site, cache = event.offer.visit, event.cache
        site.object, site.subtype = 101, 1
        cache.available, cache.rolls[0], cache.full = 1, 2, b"Full"
        cache.rolls[6], cache.rolls[7] = 15, 16
        denied = vm.send_one("wog_chest", "AdventureUse", event)
        assert denied.mode == 2 and denied.text == b"Full" and not denied.options[0].change.curses
        cache.available = 2
        opened = vm.send_one("wog_chest", "AdventureUse", event)
        assert opened.mode == 3 and opened.options[0].change.prize == 2
        assert [(pic.kind, pic.id) for pic in opened.pictures] == [(8, 15), (8, 16)]
        site.subtype, site.human = 5, 1
        cache.available, cache.rolls[0], cache.rolls[2] = 0, 4, 15
        offer = vm.send_one("wog_chest_ii", "AdventureUse", event)
        assert offer.mode == 6 and offer.options[0].denied == b"Full"
        assert not offer.options[1].denied and offer.options[1].change.mana == 30
        site.human = 0
        with vm.draws() as ranges:
            offer = vm.send_one("wog_chest_ii", "AdventureUse", event)
        assert not ranges and offer.pick == 2 and offer.options[1].change.experience == 1500

    # A single final choice combines each rule in order. With 2 parts,
    # Treasure Hunter and Sorcery add 1 each, the Hermit doubles to 8,
    # Nobility adds 2 and Plunder adds 3.
    with vm.profile("advanced_classes", "wog_adventure_cave", "es_achievements", "wog_sorcery"):
        order = vm.order("AdventureQuote")
        assert order == [("es_achievements",760), ("wog_sorcery",550),
                         ("wog_adventure_cave",480), ("advanced_classes",100)]
        for original in (2, 4, 15):
            e = records["AdventureQuote"](classes=1, month=2, sorcery=2, wealthy=1, progress=3)
            e.visit.object = 101
            e.leader.career.skills[5] = 3
            e.leader.career.path, e.leader.career.level = 4, 5
            g = e.goods
            g.original = g.quantity = original
            g.kind, g.resource, g.unit, g.limit = 1, 6, 500, 15
            with vm.draws(50, 0, 2) as ranges:
                for module, _ in order:
                    increase = vm.send_one(module, "AdventureQuote", e)
                    g.quantity = min(g.limit, g.quantity + increase.increase)
                    if increase.prompt:
                        g.prompt = increase.prompt
            assert ranges == [(0,100), (0,2), (0,2)]
            assert g.quantity == min(15, 2 * (original + 2) + 2 + 3) and g.prompt
            offer = records["AdventureUse"]()
            offer.goods, offer.offer.visit = g, e.visit
            offer.offer.experienceFactor = 12000
            gold, xp = 500 * g.quantity, 600 * (g.quantity - 1)
            for ratio, pick in ((20000, 1), (1000, 2)):
                offer.offer.goldValue, offer.offer.experienceValue = ratio, 10000
                r = vm.send_one("engine_visits", "AdventureUse", offer)
                assert r.pick == pick and r.text == g.prompt
                assert [(p.kind, p.id) for p in r.pictures] == [(6, gold), (17, xp)]
                money, study = [option.change for option in r.options]
                assert money.mark == study.mark == 5
                assert money.payment.change[6] == gold and not study.payment.change[6]
                assert study.experience == xp and not money.experience

    with vm.profile("es_achievements", "advanced_classes"):
        e = records["AdventureEnd"](arrived=1, classes=1, name=b"Gem")
        e.visit.wallet.player, e.visit.human = 3, 1
        e.room[:] = [1] * 4
        site, p = e.visit, e.progress

        def credit():
            return vm.send_one("es_achievements", "AdventureEnd", e)

        def finish():
            return vm.send_one("engine_visits", "AdventureEnd", e)

        site.object, e.remaining, p.stocked = 25, 98, 1
        assert (credit().merit, credit().gain) == (2, 1) and not finish().task
        e.sameObject = e.currentPlayer = 1
        e.remaining = 25
        assert finish().task == 2 and not credit().gain
        site.object, p.empty = 16, 1
        for site.subtype in range(12, 18):
            r = credit()
            assert r.gain == int(site.subtype not in range(13,17))
        site.object, site.subtype, e.remaining = 54, 0, 0
        assert finish().task == 3 and finish().forget
        e.remaining = 54
        assert not finish().forget
        site.object = 45
        assert not finish().task
        site.human = 0
        assert finish().task == 4
        for site.object in (7, 78):
            assert finish().task == 5

        site.object, p.previousOwner, p.owner, p.resource = 53, -1, 3, 6
        p.inspector, p.computer, p.difficulty = 18, 1, 4
        assert credit().change.payment.change[6] == 13000
        p.resource = 2
        assert credit().change.payment.change[2] == 26
        p.previousOwner = 0
        assert not credit().gain and not sum(credit().change.payment.change)

        for site.object in (88,89,90):
            p.book, p.known, p.learned = 1, 0, 1
            r = credit()
            assert (r.merit, r.gain) == (4,1)
            p.known = 1
            assert not credit().gain
        site.object, p.skill = 113, 12
        for p.previousSkill, p.mastery, gain in ((0,1,1),(1,3,0),(2,0,-1),(0,0,0)):
            r = credit()
            assert (r.merit, r.gain) == (10,gain)

        site.object, e.learning, p.computer = 51, 1, 0
        with vm.draws() as ranges:
            assert not credit().gain
            assert not sum(vm.send_one("advanced_classes","AdventureEnd",e).change.primary)
        assert not ranges
        p.flags = -2147483648
        with vm.draws(0) as ranges:
            r = credit()
        assert ranges == [(0,9)] and (r.merit,r.gain) == (14,1) and not sum(r.change.primary)
        p.scholar = 3
        with vm.draws(0,2) as ranges:
            r = credit()
        assert ranges == [(0,9),(0,3)] and r.change.primary[2] == 1
        e.arrived = 0
        with vm.draws() as ranges:
            assert not credit().gain and not finish().task
        assert not ranges

    with vm.profile("wog_adventure_cave", "advanced_classes"):
        order = vm.order("AdventureEnter")
        assert order.index(("wog_adventure_cave",480)) < order.index(("advanced_classes",100))
        e = records["AdventureEnter"](classes=1)
        e.visit.object, e.visit.human = 57, 1
        assert vm.send_one("wog_adventure_cave","AdventureEnter",e,enemy=-1).task == 3
        assert vm.send_one("advanced_classes","AdventureEnter",e,enemy=-1).task == 1
        e.visit.human = 0
        for module in ("wog_adventure_cave", "advanced_classes"):
            assert not vm.send_one(module,"AdventureEnter",e,enemy=-1).task
        e.visit.object, e.visit.subtype = 101, 7
        assert vm.send_one("advanced_classes","AdventureEnter",e,enemy=-1).task == 2
        e.visit.object, e.visit.subtype, e.cargo[0] = 90, 0, 3
        e.visit.wallet.resources[6] = 2147483647 - 8999
        assert not vm.send_one("wog_adventure_cave","AdventureEnter",e,enemy=-1).cargo
        e.visit.wallet.resources[6] -= 1
        for e.visit.human in (0,1):
            sale = vm.send_one("wog_adventure_cave","AdventureEnter",e,enemy=-1)
            assert sale.ask == e.visit.human and sale.cargo == 3 and sale.payment.change[6] == 9000
            assert bool(sale.text) == bool(sale.found) == bool(sale.declined) == bool(e.visit.human)
        for e.visit.object, task in ((54,4), (84,5), (24,5), (85,5), (7,0)):
            assert vm.send_one("engine_visits","AdventureEnter",e,enemy=-1).task == task
