"""Financial rules whose outcomes differ from the frozen release."""
import schema


def fix_economy(vm, records, ref):
    accounts = schema.turnWalk.names.split().index("accounts")
    for modules in (("wog_bank", "es_leprechaun_bank"), ("es_leprechaun_bank", "wog_bank")):
        with vm.profile(*modules):
            for lender in range(3):
                turn = records["Turn"](player=5, phase=1, lender=lender)
                for module, active in zip(("wog_bank", "es_leprechaun_bank"), (1, 2)):
                    for human, phase, subject in ((0, 1, 0), (1, 2, 0), (1, 1, 1), (1, 1, 0)):
                        turn.players[5].human, turn.phase, turn.subject = human, phase, subject
                        expected = accounts if lender == active and human and phase == 1 and not subject else 0
                        assert vm.send_one(module, "Turn", turn).walk == expected
            account = records["Account"](lender=2, day=2)
            account.wallet.resources[6] = 190
            for i, debt in ((0, 3), (1, 2), (6, 40)):
                account.lines[i] = records["AccountLine"](100, debt, debt, 4)
            assert not vm.send_one("wog_bank", "Account", account).post
            charged = vm.send_one("es_leprechaun_bank", "Account", account)
            # The first fine leaves only 40 for mercury and nothing for gold.
            assert charged.post and charged.payment.change[6] == -190
            assert [(line.pay, line.fine, line.divisor) for line in
                    (charged.lines[0], charged.lines[1], charged.lines[6])] == [
                        (0, 150, 4), (0, 40, 3), (0, 0, 3)]

    with vm.profile("es_leprechaun_bank"):
        book = records["LoanBook"]()
        book.lines[0] = records["AccountLine"](25, 0, 0, 4)
        book.lines[1] = records["AccountLine"](3, 5, 1, 4)
        book.lines[6] = records["AccountLine"](3000, 1000, 100, 4)
        book.wallet.resources[1], book.wallet.resources[6] = 7, 1000
        book.projects[10].built, book.projects[11].available = 1, 1
        project = book.projects[11]
        project.cost[0], project.cost[1], project.cost[6] = 25, 7, 3000
        quotes = vm.send("LoanBook", book)
        assert [r.receive for r in quotes.cash[0].rows] == [4, 8, 12, 16, 20, 24, 25]
        assert [r.receive for r in quotes.cash[6].rows] == [500, 1000, 1500, 2000, 0, 0, 0]
        assert quotes.targets[3].ready and quotes.targets[3].building == -1
        assert quotes.targets[3].rows[6].receive == 5000 and quotes.targets[3].rows[6].owe == 7500
        assert quotes.targets[0].ready and quotes.targets[0].building == 11
        project.cost[1] += 1
        assert not vm.send("LoanBook", book).targets[0].ready
        project.cost[1] -= 1
        office = records["BankOffice"](page=-1, book=book, offers=quotes, name=b"Stonehall")
        with vm.draws(4) as rolls:
            open_page = vm.send_one("es_leprechaun_bank", "BankOffice", office)
        assert rolls == [(0, 10)] and open_page.claimed and open_page.clerk == 5
        buttons = {b.item: (b.order, b.line) for b in open_page.buttons[:open_page.count]}
        assert buttons[107] == (1, 7) and buttons[110] == (1, 10) and buttons[206] == (3, 6)
        assert 101 not in buttons and 108 not in buttons
        book.lines[0].limit = 8
        short = records["BankOffice"](page=-1, book=book, clerk=5, offers=vm.send("LoanBook", book))
        summary = vm.send_one("es_leprechaun_bank", "BankOffice", short).view
        labels = {c.item: c.text for c in summary.changes[:summary.count] if c.op == 0}
        assert labels[120] == b"4 .. 8" and labels[130] == b"1"
        office.clerk, office.page = open_page.clerk, 0
        with vm.draws() as rolls:
            cash = vm.send_one("es_leprechaun_bank", "BankOffice", office)
        assert not rolls and cash.clerk == office.clerk
        assert [(b.line, b.row) for b in cash.buttons[:cash.count] if b.order == 2] == [(0, i) for i in range(7)]
        office.page = 7
        finance = vm.send_one("es_leprechaun_bank", "BankOffice", office)
        assert any(b.item == 115 and b.order == 4 and b.line == 0 for b in finance.buttons[:finance.count])
        # The resulting stock and the existing schedule must both remain representable.
        book.wallet.resources[0] = 2147483647
        assert not vm.send("LoanBook", book).cash[0].rows[0].receive
        book.wallet.resources[0] = 0
        book.lines[0].debt, book.lines[0].due = 1, 2147483647
        assert not vm.send("LoanBook", book).cash[0].rows[0].receive

    with vm.profile("es_peons"):
        e = records["Workforce"](current=15)
        assert b"15 gold" in vm.send_one("es_peons", "Workforce", e).title
        for army, slot in ((e.visitor, 0), (e.defenders, 6)):
            army.slots[slot].unit, army.slots[slot].count = 139, 23
            army.names[slot].value, army.fight[slot] = b"Peasants", 11
            r = vm.send_one("es_peons", "Workforce", e)
            assert r.source == (2 if slot else 3)
            assert [i for i in range(7) if r.offers[i].label] == [slot]
            assert r.offers[slot].wage == 25 and r.offers[slot].label == b"23 Peasants (25 gold per day)"
        e.current = 2147483647 - 25
        assert vm.send_one("es_peons", "Workforce", e).offers[6].wage == 25
        e.current += 1
        assert not vm.send_one("es_peons", "Workforce", e).offers[6].label
        e.defenders.slots[6].count = e.defenders.fight[6] = 2147483647
        assert not vm.send_one("es_peons", "Workforce", e).offers[6].label

    with vm.profile("wog_freelancers"):
        # A first-tier company reaches the map limit in month six.
        for day in (167, 168, 169, 365):
            hired = min(4095, 49 * day // 2)
            quote = records["Freelancers"](unit=0, tier=0, day=day, price=60, one=b"Pikeman", many=b"Pikemen")
            offer = vm.send("Freelancers", quote)
            assert (offer.count, offer.cost) == (hired, hired * 60 // 25)
            assert offer.line == f"{hired} Pikemen ({hired * 60 // 25} gold to hire)".encode()
        # A top-tier creature gives consecutive boundary cases at one per two days.
        for n in (1, 4094, 4095, 4096, 4097):
            quote = records["Freelancers"](unit=12, tier=6, day=2 * n, price=3000, one=b"Angel", many=b"Angels")
            offer = vm.send("Freelancers", quote)
            assert (offer.count, offer.cost) == (min(n, 4095), 120 * min(n, 4095))
        for n, one, many in ((3, b"Imp", b"Imps"), (1, b"Pikeman", b"Pikemen"), (2, b"Angel", b"Angels")):
            prompt = records["HirerTalk"](topic=9, count=n, one=one, many=many)
            target = vm.send("HirerTalk", prompt)
            word = b"monsters" if n > 1 else b"monster"
            assert all(d.value.startswith(b"Send freelance " + word + b" to hunt") for d in target.details)
            prompt.topic = 21
            protest = vm.send("HirerTalk", prompt)
            assert b"the enraged " + (many if n > 1 else one) + b"." in protest.text

    # 14 wog line 305. A positive signed wrap should never reduce income.
    with vm.profile("wog_estates_ii"):
        for specialist in (0, 1):
            for rank in (1, 2, 3):
                cap = 5000 if specialist else 2000
                threshold = cap * 1000 * (1 << (3 - rank))
                for xp in (threshold - 1, threshold, 21474836, 21474837, 42949672, 42949673, 2147483647):
                    amount = min(cap, (xp // 1000) >> (3 - rank))
                    for choice in (8, 14):
                        e = records["Estates"](20, xp, rank, specialist, choice)
                        assert vm.send("Estates", e).extra == amount + (350 if choice == 14 else 0)

    # 42 wog lines 466–495. An improvement doubles its output independently
    # of option 171. Only gardens and mills with that option draw for bars.
    for setting in (1, 5):
        with vm.profile(f"wog_mithril {setting}"):
            for site in (2, 3, 4):
                random_bars = setting == 5 and site != 4
                for upgraded in (0, 1):
                    for roll in (11, 12):
                        e = records["MithrilFind"](site=site, amount=4, bonus=upgraded)
                        with vm.draws(*([roll] if random_bars else [])) as ranges:
                            result = vm.send("MithrilFind", e)
                        assert ranges == ([(1, 12)] if random_bars else [])
                        assert result.doubled == bool(site != 2 and upgraded)
                        expected = 5 if site == 2 else 4 * (1 + upgraded)
                        assert result.bars == (expected if random_bars and roll == 12 else 0)

    # Option 170 keeps counting down on protected piles. Once ready, it
    # should wait without a draw for the next eligible ordinary resource.
    with vm.profile("wog_mithril 2"):
        for guarded in (0, 1):
            for resource in (0, 1, 7):
                for qty in (1, 2, 9, 10):
                    for wait in (0, 1):
                        e = records["MithrilFind"](site=0, resource=resource, amount=qty,
                                                   guarded=guarded, interval=wait)
                        replace = not (wait or guarded) and resource != 7 and 2 <= qty <= 9
                        with vm.draws(*([12] if replace else [])) as ranges:
                            result = vm.send("MithrilFind", e)
                        assert ranges == ([(0, 35)] if replace else [])
                        assert result.interval == (12 if replace else 0)
                        expected = qty if resource == 1 else qty // 2 + 1
                        assert result.bars == (expected if replace else 0)

    for options in ((), ("wog_estates_i",), ("wog_estates_ii",)):
        with vm.profile("es_economy", *options):
            # Two towns end in a fractional bonus. The gold is rounded
            # separately and the specialist contributes one effective rank.
            bonus = 0
            for income in (1019, 9009):
                town = records["TownIncome"](hall=1, base=income, estates=2, focused=2)
                bonus += vm.send("TownIncome", town, total=town.base).contribution
            e = records["HeroCommand"](skill=13, mastery=1, part=1, held=-1, down=1, estatesBonus=bonus)
            assert b"{1001} gold per day" in vm.send_one("es_economy", "HeroCommand", e).prompt
            e.part = 0
            assert bool(vm.send_one("es_economy", "HeroCommand", e).prompt) == (not options)
            e.part, e.owner = 1, 5
            assert not vm.send_one("es_economy", "HeroCommand", e).prompt

    modules = ("wog_castle_upgrading", "es_peons", "es_economy")
    for profile in (modules, modules[::-1]):
        with vm.profile(*profile):
            town = records["TownIncome"](hall=1, base=500, workers=19, estates=1, focused=1, reserve=1000)
            with vm.draws() as rolls:
                result = vm.send("TownIncome", town, total=town.base)
            assert not rolls and (result.total, result.contribution) == (1544, 25)
            # Removing one of two contributors takes the rounded total
            # from 51 to 25, even though a single contribution yields 25.
            town.estates = 2
            result = vm.send("TownIncome", town, total=town.base)
            assert (result.total, result.contribution) == (1570, 26)
            town.estates, town.workers = 1, 2147483140
            result = vm.send("TownIncome", town, total=town.base)
            assert (result.total, result.contribution) == (2147483647, 0)
            town.reserve = 0
            assert vm.send("TownIncome", town, total=town.base).contribution == 7

    for options in ((), ("es_peons",)):
        with vm.profile("es_city_limits", *options):
            for difficulty in range(5):
                for computer in (0, 1):
                    for extra in (-1, 0, 1, 10):
                        e = records["CityCapacity"](tier=0, town=0, growth=12, castle=1,
                                                     computer=computer, difficulty=difficulty,
                                                     population=72+extra, fight=500)
                        r = vm.send("CityCapacity", e)
                        assert r.limit == 72
                        expected = max(0, extra) * 10 // (5 - difficulty)
                        assert r.wages == (expected if options and computer else 0)
