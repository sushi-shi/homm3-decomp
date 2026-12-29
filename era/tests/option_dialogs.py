"""Release options and the notices opened by their native callers."""
import schema


def _engine(vm, records, rng):
    # Hard-coded options in WoG's setup. Options 3 and 6 belong to Commanders.
    # The last two flags are UN:P902 and UN:P903.
    bits = dict(normalDwellings=0, towers=1, leaveTroops=2, demolition=4, everyMap=5,
                gatherCreatures=7, gatherGuards=8, centaurs=9, rejoin=10, leaveArtifacts=11, noCheats=12)
    assert bits.keys() == schema.records["EngineOptionsResult"].keys()
    defaults = 2 + 4 + 16 + 32 + 512 + 1024 + 2048
    for mask in [None, 0, 8191, rng.randrange(8192)] + [1 << bit for bit in range(13)]:
        with vm.profile("wog_options" if mask is None else f"wog_options {mask}"):
            flags = defaults if mask is None else mask
            expected = {key: flags >> bit & 1 for key, bit in bits.items()}
            for commanders in (0, 1):
                # The engine reuses its settings object. Turning a flag off must clear it.
                prior = {key: 1 - value for key, value in expected.items()}
                r = vm.send("EngineOptions", records["EngineOptions"](commanders), **prior)
                assert {key: getattr(r, key) for key in bits} == expected, (mask, commanders)


def _town_notes(vm, records, ref):
    # 33 wog, lines 118-120 and 640. The castle icon (159) belongs to 53 wog, 522-528.
    upgrade, buy = "wog_castle_upgrading", "wog_buy_all"
    kinds = schema.records["TownNote"]["kind"].names.split()
    # 73 wog, 239, and option 724, 213-225. The owner and active lender
    # describe the same town as its growth line and building hints.
    transfer, bank = "wog_bank", "es_leprechaun_bank"
    all_four = (upgrade, buy, transfer, bank)
    for modules in [(upgrade,), (buy,), (upgrade, buy), (buy, upgrade),
                    (transfer,), (bank,), all_four, all_four[::-1]]:
        with vm.profile(*modules):
            for kind, key in [("dwellings", "wog.45.hintTownPic"), ("hall", "wog.45.hintHallPic"),
                              ("growth", "wog.45.hintRMC"), ("castle", "125007")]:
                for number in (1, 3, 16000) if kind == "growth" else (0,):
                    e = records["TownNote"](kinds.index(kind), number, 4)
                    r = vm.send("TownNote", e, message=b"Previous hint")
                    expected = b"Previous hint"
                    if (buy if kind == "castle" else upgrade) in modules:
                        expected = ref.say(key, number=number) if kind == "growth" else ref.say(key)
                    assert r.message == expected, (modules, kind, number, r.message)
            for owner in range(8):
                no_market = records["TownNote"](kinds.index("marketplace"), owner=owner)
                r = vm.send("TownNote", no_market, message=b"Previous notice")
                assert r.message == (ref.say("opt724.tnob") if bank in modules else b"Previous notice")
            for lender, name in enumerate(schema.lender.names.split()):
                income = records["TownNote"](kinds.index("income"), owner=0, lender=lender)
                r = vm.send("TownNote", income, message=b"Previous hint")
                expected = b"Previous hint"
                if transfer in modules:
                    expected = ref.say("wog.105.transfer.hint")
                    if name == "loans":
                        expected += b" " + ref.say("wog.105.loan.hint")
                assert r.message == expected, (modules, name, r.message)


def _stones(vm, records, ref, rng):
    # 46 wog, 53-96. A human with a town is asked first. The AI picks directly.
    actions = schema.visitAction.names.split()
    with vm.profile("wog_summoning_stones"):
        for towns, spent, key in [(0, 0, "132004"), (1, 1, "132003"), (0, 1, "132003"), (1, 0, "132005")]:
            e = records["Visit"](site=21, human=1, day=5, towns=towns, choice=-1)
            e.state[0] = 5 if spent else 4
            r = vm.send_one("wog_summoning_stones", "Visit", e)
            assert r.seen and not r.closed and r.prompt == ref.say(key)
            assert actions[r.action] == ("ask" if towns and not spent else "finish")
        for human in (0, 1):
            e = records["Visit"](site=21, human=human, day=5, towns=4, phase=human, choice=1)
            r = vm.send_one("wog_summoning_stones", "Visit", e)
            assert (actions[r.action], r.phase, r.prompt) == ("town", 2, b"")
        # FU5221, lines 165-218. Up to eleven rows in visit order, then the selected
        # cancellation row. The computer can draw a town beyond those eleven.
        with vm.draws(12) as ranges:
            result = vm.send_one("wog_summoning_stones", "TownList", records["TownList"](count=13), selected=-1)
        assert ranges == [(0, 12)] and result.selected == 12 and not result.title
        factions = rng.sample(range(9), 9) + [0, 8]
        for n in (1, 9, 10, 11):
            e = records["TownList"](human=1, count=n)
            e.towns[:] = factions
            labels = []
            for i, town in enumerate(factions):
                name = b"L" * 31 if i == 0 else f"Fort {i}".encode()
                e.names[i].value = name
                labels.append(name + b" (" + ref.say(str(132011 + town)) + b")")
            r = vm.send_one("wog_summoning_stones", "TownList", e)
            assert r.title == ref.say("132020")
            assert [label.value for label in r.labels] == labels[:n] + [ref.say("132021")] + [b""] * (11 - n)
        e = records["Visit"](site=21, human=1, day=5, towns=4, phase=2, choice=-1)
        r = vm.send_one("wog_summoning_stones", "Visit", e)
        assert actions[r.action] == "finish" and not r.prompt


def _cards(vm, records, ref):
    # Script 65, lines 105-150. Only human visitors get the tavern prompt.
    actions = schema.visitAction.names.split()
    with vm.profile("wog_tavern_gambling"):
        assert vm.subscribed("Visit", "wog_tavern_gambling")
        with vm.draws():
            r = vm.send_one("wog_tavern_gambling", "Visit", records["Visit"](site=97, human=1, movement=300))
            assert not r.reply and not r.prompt and actions[r.action] == "finish"
        for movement in (299, 300):
            e = records["Visit"](site=98, human=1, day=7, movement=movement, choice=-1)
            for draw in range(4):
                with vm.draws(draw) as ranges:
                    r = vm.send_one("wog_tavern_gambling", "Visit", e)
                assert ranges == [(0, 3)] and (r.memo[0], r.phase) == (draw + 2, 11)
                if movement < 300:
                    assert actions[r.action] == "again" and not r.prompt
                else:
                    assert actions[r.action] == "ask"
                    assert r.prompt == ref.say("113000").replace(b"%$players$", str(draw + 2).encode())
        # Wins above the limit decay by one per four days plus one more.
        for day, wins, movement, accept, score, last, phase, key in [
                (10, 11, 299, 0, 11, 7, 18, "113002"), (10, 11, 300, 0, 11, 7, 18, None),
                (10, 10, 300, 1, 10, 7, 18, "113001"), (11, 11, 300, 1, 9, 11, 13, None),
                (15, 11, 300, 1, 8, 15, 13, None)]:
            e = records["Visit"](site=98, human=1, heroName=b"Gem", day=day,
                                 movement=movement, phase=11, choice=accept)
            e.personal[0], e.personal[1] = wins, 7
            r = vm.send_one("wog_tavern_gambling", "Visit", e)
            assert (r.personal[0], r.personal[1], r.phase) == (score, last, phase)
            assert r.prompt == (ref.say(key).replace(b"%$hname$", e.heroName) if key else b"")
        e = records["Visit"](site=98, human=1, day=7, phase=18)
        r = vm.send_one("wog_tavern_gambling", "Visit", e)
        assert (r.prompt, actions[r.action], r.phase) == (ref.say("113003"), "ask", 19)
        e.phase = 19
        for choice in (0, 1):
            e.choice = choice
            r = vm.send_one("wog_tavern_gambling", "Visit", e)
            assert actions[r.action] == "finish"
            assert schema.visitReply.names.split()[r.reply] == ("enterTavern" if choice else "cancel")


def _titles(vm, records, ref):
    # Option 733, lines 417-488. Original bug at 438: no ERT entry for the class.
    with vm.profile("es_third_class"):
        for primary, level, cap in [("Attack", 3, 0), ("Defense", 9, 10),
                                    ("Spell Power", 10, 10), ("Knowledge", 11, 10)]:
            for offers in (0, 1):
                hero = "Solmyr" if offers else "Crag Hack"
                e = records["HeroSheet"](view=4, places=3, hero=hero.encode(), profession=b"STRING NOT FOUND",
                                          primary=primary.encode(), level=level, cap=cap, offers=offers)
                if offers:
                    e.choices[0], e.promotions[0] = 2, 1
                r = vm.send("HeroSheet", e, pages=1)
                news = ref.say("es.733.newLv", hero=hero)
                # font.cpp's green and end-of-color control bytes.
                assert r.news == news.replace(b"{~g}", b"\x03\x07\x07\x08").replace(b"{~}", b"\x1f")
                assert r.level == (ref.say("es.733.lv2", lv=level, maxLv=cap) if level < cap
                                   else ref.say("es.733.lv1", lv=level))
                assert r.profession == e.profession
                assert r.primary == ref.say("es.733.ps", ps=primary)
                assert r.offers == ref.say("es.733.newSkill" if offers else "es.733.noSkill")
                assert (r.heroHint, r.skillHint) == (ref.say("es.733.rmb"), ref.say("es.733.lmb"))
        assert "!!VRy11:Sy9 *3 +y10 +179369;" in ref.script("es_third_class")
        assert all(str(key) not in ref.language for key in range(179369, 179396))


def option_dialogs(vm, records, ref, rng):
    # Related options alone must not open these dialogs or replace the engine defaults.
    with vm.profile("wog_commanders", "es_custom_primary", "es_tavern_preview", "wog_bank"):
        assert set(vm.handlers()).isdisjoint({"onEngineOptions", "onRulePair", "onTownList"})
        assert dict(vm.order("Visit")) == {"engine_visits": -1000}
        assert "es_third_class" not in dict(vm.order("HeroSheet"))
        assert not vm.send("HeroSheet", records["HeroSheet"](view=4, places=3), pages=1).news
    _engine(vm, records, rng)
    _town_notes(vm, records, ref)
    _stones(vm, records, ref, rng)
    _cards(vm, records, ref)
    _titles(vm, records, ref)
    # 77 wog, 476-507. The human receives a message after pickup under rule 8.
    for bit in (7, 8, 9):
        with vm.profile(f"wog_map_rules {1 << bit}"):
            rules = vm.send("MapCharter", records["MapCharter"](selected=-1))
            assert rules.mask == 1 << bit and rules.title[8].value == ref.say("wog.101.dlg.8")
            if bit == 8:
                for item in ("Centaur's Axe", "Titan's Thunder", "A" * 79):
                    r = vm.send("RulePair", records["RulePair"](item.encode()))
                    assert r.text == ref.say("wog.119.find", artName=item)
