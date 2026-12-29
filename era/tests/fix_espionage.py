"""Player decisions and offers in night scouting, option 795."""
import ctypes as c

import schema
import texts


def fix_espionage(vm, records, ref):
    def square(kind, human=True, **details):
        event = records["AdventureUse"]()
        event.offer.visit.human = human
        event.offer.visit.origin = schema.visitOrigin.names.split().index("search")
        event.search.site = records["NightSite"](kind=kind, **details)
        return event

    def send(event):
        return vm.send_one("es_nightly_scouting", "AdventureUse", event)

    source = ref.root / "Mods/ERA Scripts/Lang/ru/era scripts rus.json"
    russian = dict(texts.flatten(texts.lenient(source.read_text("utf-8-sig"))))
    words = {key.encode(): c.create_string_buffer(value.encode("cp1251"))
             for key, value in russian.items() if key.startswith("es.795.")}

    @c.CFUNCTYPE(c.c_void_p, c.c_char_p)
    def translated(key):
        return c.addressof(words[key]) if key in words else None

    for other in (False, True):
        with vm.profile("es_nightly_scouting"):
            if other:
                vm.lib.EraTranslateV1.argtypes = [c.c_void_p, type(translated)]
                vm.lib.EraTranslateV1.restype = None
                vm.lib.EraTranslateV1(vm.handle, translated)

            def expected(key):
                return russian[key].encode("cp1251") if other else ref.say(key)

            # Line 957 has the wrong key. The 503-byte English story
            # must reach the end of the field without truncation.
            offer = square(8, quantity=500, subtype=18)
            offer.offer.visit.wallet.resources[6] = 500
            result = send(offer).cards
            assert result.refuse == expected("es.795.events.9.fail")
            assert (result.hire, -result.payment.change[6]) == (18, 500)
            button = records["ScreenCommand"](screen=2, role=1, device=1, button=b"assassins")
            button.followers.count, button.followers.own = 1, True
            order = vm.send_one("es_nightly_scouting", "ScreenCommand", button, picture=-1).prompt
            assert order.caption == b"1 " + expected("es.795.assassins.singName")

            lesson = square(2)
            lesson.search.movement = 111
            funds = lesson.offer.visit.wallet.resources
            funds[6] = 6000000
            stack = lesson.search.troops[2]
            stack.unit, stack.count, stack.fight, stack.tenth = 2, 10000, 3000, 35000
            result = send(lesson).cards
            assert result.question == expected("es.795.events.3.question")
            assert (result.train, result.slot, -result.payment.change[6], result.spendMovement) == (1, 2, 6000000, 111)
            funds[6] -= 1
            assert not send(lesson).mode
            funds[6] = 2147483647
            stack.count, stack.fight = 2147483647, 2147483647
            assert not send(lesson).mode
            stack.count, stack.fight = 1, 100
            assert send(lesson).cards.payment.change[6] == -100
            stack.experience = stack.tenth
            assert not send(lesson).mode

    with vm.profile("es_nightly_scouting"):
        for human, mana, cost in ((1, 39, 0), (1, 40, 40), (0, 79, 0), (0, 80, 40), (0, 81, 40)):
            for mithril in (0, 1):
                ghost = square(4, human, quantity=2)
                ghost.search.mana, ghost.search.mithril = mana, mithril
                rolls = [2, 1, 3, 1, 2, 2, 3, 1][:7+mithril] if cost else []
                with vm.draws(*rolls):
                    response = send(ghost)
                result = response.cards
                assert (bool(response.mode), response.pick, result.spendMana) == (mana >= 40, bool(cost), cost)
                if cost:
                    assert list(result.payment.change) == [2, 1, 3, 1, 2, 2, 300, mithril]
                    amounts = {p.kind: p.id for p in result.gains if p.kind >= 0}
                    assert amounts == {i: result.payment.change[i] for i in range(7+mithril)}
                else:
                    assert not any(result.payment.change)

        # No private terms or random rolls on an ordinary visit.
        for origin in range(3):
            event = square(6, quantity=100)
            event.offer.visit.origin = origin
            event.search.inventory.pack[0] = 9
            assert not send(event).mode

        # Lines 667–687 pick a distinct kind in ID order, even when
        # several copies exist. The selected slot and quote travel together.
        event = square(6, quantity=100)
        event.search.inventory.pack[:7] = [108, 6, 73, 7, 109, 73, 7]
        for roll, slot in enumerate((3, 2, 0)):
            event.search.prices[slot] = 4000
            with vm.draws(roll) as ranges:
                result = send(event).cards
            assert ranges == [(0,2)] and not result.look and result.sell == slot
            assert result.pictures[0].id == event.search.inventory.pack[slot]
            assert result.payment.change[0] == 10

        trade = square(1, False, subtype=9, quantity=20)
        trade.offer.visit.wallet.resources[0] = 20
        trade.search.inventory.body[2] = -1
        assert not send(trade).pick
        trade.search.fits[2] = True
        assert send(trade).pick
        trade.search.inventory.pack[63] = 9
        assert not send(trade).pick
        trade.search.inventory.pack[63] = -1
        trade.search.wearing = True
        assert not send(trade).pick
