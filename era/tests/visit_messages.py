"""Release messages for hero orders, map visits and combat reports."""
import itertools
import struct

import schema


def visit_messages(vm, records, ref):
    # Option 795, lines 1200-1233. Only the owner can issue an order.
    # Keep the button hint plural but give one assassin its own name.
    with vm.profile("es_nightly_scouting"):
        label = ref.say("es.795.assassins.plurName")
        controls = records["ScreenControls"](screen=2, room=1)
        menu = vm.send_one("es_nightly_scouting", "ScreenControls", controls)
        button = menu.items[0]
        assert menu.count == 1 and button.name == b"assassins" and button.sprite == b"assasins.def"
        assert button.help == button.hint == label and button.optional and button.replaces == 2
        assert (button.x, button.y, button.width, button.height) == (522, 430, 52, 36)
        controls.room = 0
        assert not vm.send_one("es_nightly_scouting", "ScreenControls", controls).count

        def issue(event):
            return vm.send_one("es_nightly_scouting", "ScreenCommand", event, picture=-1)

        actions = schema.screenAction.names.split()
        e = records["ScreenCommand"](screen=2, role=1, device=1, button=button.name)
        for field in ("down", "shift", "ctrl", "alt"):
            setattr(e, field, True)
            assert not issue(e).action
            setattr(e, field, False)
        e.device = 2
        assert not issue(e).action
        fallback = records["ScreenCommand"](screen=2, role=schema.screenRole.names.split().index("portrait"),
                                             device=1, down=True, shift=True)
        assert actions[issue(fallback).action] == "prompt"
        for field in ("button", "held"):
            setattr(fallback.followers, field, True)
            assert not issue(fallback).action
            setattr(fallback.followers, field, False)
        fallback.shift = 0
        assert not issue(fallback).action

        for count, idle, own in itertools.product((0, 1, 2, 31, 32768, 1000000), range(2), range(2)):
            e = records["ScreenCommand"](screen=2, role=1, device=1, button=button.name)
            e.followers.count, e.followers.idle, e.followers.own = count, idle, own
            e.followers.button = True
            response = issue(e)
            assert actions[response.action] == "prompt"
            r = response.prompt
            assert r.kind == (2 if count and own else 1)
            assert r.count == 1 and r.pictures[0].kind == 21
            assert r.pictures[0].number & 0xffffffff == 143 + (count % 65536) * 65536
            e.step = 1
            assert actions[issue(e).action] == "consume"
            e.reply = 1
            result = issue(e)
            assert actions[result.action] == ("preference" if count and own else "consume")
            assert result.pause == bool(count and own and not idle)
            if count == 0:
                assert (r.text, r.caption) == (ref.say("es.795.assassins.noUnits"), label)
                continue
            assert r.caption == b"%d " % count + (ref.say("es.795.assassins.singName") if count == 1 else label)
            header = ref.say("es.795.assassins.header")
            if own:
                key = "restrict" if idle else "allow"
                assert r.text == header + 2 * ref.say("es.endl") + ref.say("es.795.assassins." + key)
            else:
                # With the local-turn flag 999 clear, line 1226 is skipped.
                assert r.text == header

    # 75 wog, lines 128-145. The two status strings change places on a pause.
    with vm.profile("wog_scouting_i"):
        states = [ref.say(str(n)).decode("cp1252") for n in (103035, 103036)]
        for rank, paused in itertools.product((1, 2, 3), range(2)):
            skill = ("Basic", "Advanced", "Expert")[rank - 1] + " Scouting"
            e = records["HeroCommand"](disabled=paused, mastery=rank, description=skill.encode("cp1252"),
                                       skill=3, held=-1, down=True)
            args = {"Z2": skill, "Z-1": states[paused], "Z-2": states[1-paused]}
            offer = vm.send_one("wog_scouting_i", "HeroCommand", e)
            assert offer.action == 3 and offer.prompt == ref.say(str(103036 + rank), **args)
            assert offer.disable != paused
            for field, value in (("right", True), ("view", 2), ("part", 1), ("held", 0), ("owner", 1),
                                 ("down", False), ("mastery", 0), ("skill", 4)):
                other = records["HeroCommand"].from_buffer_copy(e)
                setattr(other, field, value)
                assert not vm.send_one("wog_scouting_i", "HeroCommand", other).action
            e.phase = 1
            reply = vm.send_one("wog_scouting_i", "HeroCommand", e)
            assert reply.action == 6 and reply.disable == offer.disable and not reply.prompt
            morning = records["Turn"](phase=1, day=2, weekday=2)
            assert vm.send_one("wog_scouting_i", "Turn", morning).walk == 1
            morning.subject = 1
            morning.hero.skills[3] = rank
            morning.memory[0] = paused
            for human, solo in itertools.product(range(2), range(2)):
                morning.players[0].human, morning.solo = human, solo
                grant = vm.send_one("wog_scouting_i", "Turn", morning).join
                expected = 0 if human and paused and not solo else 2 * rank - 1
                assert (grant.count, grant.amounts[0]) == (bool(expected), expected)
        morning.memory[0] = False
        morning.hero.inventory.body[8:11] = (52, 53, 52)
        morning.hero.inventory.pack[0] = 53
        assert vm.send_one("wog_scouting_i", "Turn", morning).join.amounts[0] == 8
        for phase in (0, 2, 3, 4):
            morning.phase = phase
            assert not vm.send_one("wog_scouting_i", "Turn", morning).join.count

    for setting in (0, 1):
        with vm.profile("wog_scouting_i", f"wog_espionage {setting}"):
            e = records["HeroCommand"](mastery=1, skill=3, held=-1, down=True)
            assert not vm.send_one("wog_scouting_i", "HeroCommand", e).action
            e.right = True
            assert vm.send_one("wog_scouting_i", "HeroCommand", e).action == 3

    # Option 725, lines 166 and 400-458. Only the wanted poster takes
    # the hero's name and the quoted reward. The final message has no poster.
    with vm.profile("es_bounty_hunting"):
        for kind, reward in ((0, 1500), (0, 1000000), (0, 65535*4*750), (1, 1500), (2, 1500)):
            e = records["BountyNews"](kind, b"Sir Mullich", reward)
            r = vm.send("BountyNews", e)
            lines = [line.value for line in r.lines]
            if kind == 0:
                assert lines == [ref.say("opt725.b.t1"), ref.say("opt725.b.t2", HeroName="Sir Mullich"),
                                 ref.say("opt725.b.t3"), ref.say("opt725.b.t4", Bounty=reward)]
                assert r.close == ref.say("opt725.b.h1") and not r.message
            elif kind == 1:
                assert lines == [ref.say("opt725.f.t1"), ref.say("opt725.f.t2"), b"", b""]
                assert r.close == ref.say("opt725.f.h1") and not r.message
            else:
                assert r.message == ref.say("opt725.e") and not r.close and not any(lines)

    # Option 769, lines 86-113. The encounter names the item and its guards.
    # After victory the image carries the item and the text names the hero.
    with vm.profile("es_monster_artifacts"):
        for count, unit, key in ((1, "Dwarf", "singEncounter"), (2, "Dwarves", "plurEncounter")):
            e = records["AdventureQuery"](purpose=schema.queryPurpose.names.split().index("notice"))
            e.offer.visit.object, e.offer.visit.human = 54, 1
            e.band.count, e.band.name, e.band.item = count, unit.encode(), b"Centaur's Axe"
            expected = ref.say("es.769." + key, mon=unit, art="Centaur's Axe")
            query = lambda: vm.send_one("es_monster_artifacts", "AdventureQuery", e)
            assert query().hint == expected
            e.offer.visit.human = 0
            assert not query().handled
            e.offer.visit.human, e.band.item = 1, b""
            assert not query().handled
        for hero in ("Orrin", "Fafner", "Héros"):
            e = records["AdventureEnd"](name=hero.encode("cp1252"))
            e.visit.human = True
            e.encounter.outcome, e.encounter.artifact, e.encounter.room = 2, 7, True
            r = vm.send_one("es_monster_artifacts", "AdventureEnd", e)
            assert r.gift and r.text == ref.say("es.769.leave", hero=hero)
            assert (r.picture.kind, r.picture.id) == (8, 7)
            e.encounter.taken = True
            assert not vm.send_one("es_monster_artifacts", "AdventureEnd", e).gift

    # 35 wog, lines 26-51 and 59-103. Summon Boat alone gives no rune.
    # The left-click offer and the visited right-click popup have distinct text.
    script = "wog_obelisk_runes"
    with vm.profile(script):
        e = records["MapSite"](object=57, stage=1)
        e.allowed[0] = 1
        with vm.draws():
            assert vm.send_one(script, "MapSite", e).spell == 0
            e.stage, e.allowed[1] = 0, 1
            assert vm.send_one(script, "MapSite", e).spell == 0
        # The release's English JSON uses three Cyrillic rune glyphs.
        # The packaged fallback (texts.quoted) stores '?' for those glyphs
        # in CP1252. Keep the rest of the prompt strictly encodable.
        runes, prompt = ref.texts("wog_obelisk_runes")["wog.43.text"].split("\n\n", 1)
        assert runes == "{Я µ ¤ ѓ Ґ §}"
        expected = b"{? \xb5 \xa4 ? ? \xa7}\n\n" + prompt.encode("cp1252")
        use = records["AdventureUse"]()
        use.offer.visit.object, use.offer.visit.human, use.offer.freeSpell = 57, 1, 6
        assert vm.send_one(script, "AdventureUse", use).text == expected
        use.offer.visit.human = 0
        computer = vm.send_one(script, "AdventureUse", use)
        assert computer.options[0].change.cast and not computer.text
        for name in (b"Obelisk", b"Standing Stone"):
            query = records["AdventureQuery"](purpose=2, hint=name)
            query.offer.visit.object, query.offer.freeSpell = 57, 6
            assert not vm.send_one(script, "AdventureQuery", query).handled
            query.offer.used = 1
            r = vm.send_one(script, "AdventureQuery", query)
            assert r.handled and r.picture.kind == 9 and r.picture.id == 6
            assert r.hint == name + 2 * ref.say("wog.endl") + ref.say("wog.visited")

    _time_market(vm, records, ref)
    _combat_reports(vm, records, ref)
    _computer_necromancy(vm, records, ref)


def _time_market(vm, records, ref):
    # Advanced Classes 35109-35299. Each press shows the rank *before*
    # this blow. The counter starts at one, even for an unaffordable visit.
    def say(which, **values):
        from advanced import drawn
        return drawn(ref.say("AC_Misc.Time_Market_" + which, **values).decode("cp1252"))

    with vm.profile("advanced_classes"):
        e = records["TimeMarket"](0, 0, 1, 0, 0, 0)
        with vm.draws():
            r = vm.send("TimeMarket", e)
        assert (r.text, r.accept, r.cancel) == (say("Welcome"), say("Button3"), say("Button4"))
        e.phase = 1
        for line in (1, 2):
            with vm.draws(line) as draws:
                assert vm.send("TimeMarket", e).text == say(f"Input{line}")
            assert draws == [(1, 2)]

        skill = ref.say("199100").decode("cp1252")
        e.phase = 2
        ranks = ["Basic", "Advanced", "Expert", "Master", "Grandmaster"]
        for e.rank, e.gold, e.count, e.helmet in itertools.product(range(1, 6), (999, 1000), (1, 2, 4), (0, 1)):
            poor = e.gold < 1000
            pay = e.count > 1 and not poor
            hits = max(0, e.count - 1 - int(poor))
            level = ref.say("AC_Misc." + ranks[e.rank - 1]).decode("cp1252")
            expected = say("No_Gold" if poor else "Main2", skill=skill, level=level, hits=hits, amount=hits*1000)
            for roll in (range(3) if pay else [None]):
                with vm.draws(*([] if roll is None else [roll])) as draws:
                    r = vm.send("TimeMarket", e)
                assert draws == ([(0, 2)] if pay else [])
                assert (r.go, r.cost, r.lower, r.text) == (not poor, 1000 if pay else 0, roll == 2, expected)
                sounds = [b"", b""]
                if pay:
                    prefix = b"wood vs metal" if e.helmet else b"wood weapon vs leather"
                    sounds = [prefix + (b"01l", b"02m", b"03h")[roll] + b".wav", b"LM115e.wav"]
                assert [v.value for v in r.sounds] == sounds

        e.phase, e.rank = 3, 0
        for e.count, grade in [(3, 1), (4, 2), (7, 2), (8, 3), (15, 3), (16, 4)]:
            with vm.draws():
                r = vm.send("TimeMarket", e)
            verdict = say(f"perform{grade}").decode("cp1252")
            assert r.text == say("Main3", skill=skill, perform=verdict)
            assert (r.accept, r.cancel, r.sounds[0].value) == (say("Button5"), say("Button6"), b"Quest.wav")
            assert (r.go, r.cost, r.lower) == (0, 0, 0)


def _combat_reports(vm, records, ref):
    # Option 788, lines 467-519. No log for an arrow tower or an unaffected army.
    with vm.profile("es_mortal_heroes"):
        base = dict(attack=11, defense=9, speed=7, low=2, high=8)
        for aura, field, after in ((0, "attack", 5), (1, "defense", 4), (2, "high", 2), (3, "speed", 3)):
            for unit in (149, 0):
                r = vm.send("BattleTraits", records["BattleTraits"](unit, aura), **base)
                expected = base if unit == 149 else {**base, field: after}
                assert {k: getattr(r, k) for k in base} == expected
            e = records["AuraNotice"](aura, b"Crag Hack")
            assert vm.send("AuraNotice", e).text == ref.say(f"es.788.battleLog{aura}", hero="Crag Hack")

    # 75 wog, lines 338-344 and 493-519. The non-neutral switch is commented out.
    with vm.profile("wog_resistance_i"):
        e = records["Disarm"](resistance=1)
        assert not any(vm.send("Disarm", e).replace)
        e.loss[6] = 1
        assert list(vm.send("Disarm", e).replace) == [0]*6 + [1]
        ending = ref.say("wog.216.neutral").decode("cp1252")
        for female, hero in enumerate(("Thorgrim", "Gem")):
            whom = ref.say(f"wog.whom{female}").decode("cp1252")
            e = records["DisarmNotice"](hero.encode(), female)
            assert vm.send("DisarmNotice", e).message == ref.say("wog.216.msg", hero=hero, whom=whom, endStr=ending)

    # 48 wog, lines 1751-1774. A third lesson enables theft. The game calls
    # the log only if flight, shooting or both were actually removed.
    with vm.profile("wog_adventure_cave"):
        power = records["CavePowers"]()
        for level in (2, 3):
            power.lessons[3] = level
            assert vm.send("CavePowers", power).steal == (level == 3)
        for index, (flies, shoots, unit) in enumerate(((1, 0, "Griffin"), (0, 1, "Archer"), (1, 1, "Winged Archer"))):
            ability = ref.say(f"wog.30.voodooAbil{index}").decode("cp1252")
            for many in (0, 1):
                name = unit + ("s" if many else "")
                e = records["VoodooNote"](name.encode(), many, flies, shoots)
                expected = ref.say(f"wog.30.voodooLog{many}", mon=name, abilities=ability)
                assert vm.send("VoodooNote", e).message == expected


def _computer_necromancy(vm, records, ref):
    # AMER_HumanAI_Behavior, lines 43-60 and 229-272. AINecromancy receives
    # the single-precision factor's bits and the pre-battle army of the loser.
    script = ref.script("ai_behavior")
    assert "!!VR(settingMultiplier:y):Si^huAI_necromancy^:100;" in script
    assert "!!VR(totalRaised)&(existingType)=(monRaisedUpgType):*2:3;" in script
    assert "!!VR(totalRaised):-1;" in script
    with vm.profile("ai_behavior"):
        e = records["AINecromancy"](skill=1)
        e.health[:] = [6, 15, 18, 30]
        for stack in e.enemies:
            stack.unit = -1
        e.enemies[0] = records["AITroop"](12, 8, 200)
        e.enemies[6] = records["AITroop"](13, 12, 250)

        def raised(factor):
            e.factor, = struct.unpack("<I", struct.pack("<f", factor))
            r = vm.send("AINecromancy", e, unit=-1)
            return r.unit, r.count, r.improved

        for skill, creature in ((1, 58), (2, 60), (3, 64)):
            e.skill, e.cloak = skill, 1
            assert raised(0.5) == (creature, 9, 5)
            e.cloak = 0
            assert raised(0.5) == (56, 9, 5)

        # Apply the whole percentage before the 100% raising cap.
        game = records["Scenario"]()
        game.humanAI.present = 1
        for percent, expected in ((0, (-1, 0, 0)), (1, (-1, 0, 0)), (50, (56, 4, 2)),
                                  (99, (56, 8, 5)), (100, (56, 9, 5)), (150, (56, 14, 9)),
                                  (199, (56, 18, 11)), (200, (56, 19, 12)),
                                  (300, (56, 19, 12)), (100, (56, 9, 5))):
            game.humanAI.necromancy = percent
            vm.send("Scenario", game, portrait=-1, maxHeroes=8, maxSkills=8)
            assert raised(0.5) == expected, percent

        # The single-precision product rounds 10 * 0.7f up to exactly 7.
        e.enemies[0] = records["AITroop"](12, 10, 200)
        e.enemies[6] = records["AITroop"](unit=-1)
        assert raised(0.7) == (56, 6, 3)

        # Sixty Pixies at three HP yield only 90 HP at half strength.
        # Apply this cap before the upgrade penalty and the final subtraction.
        e.enemies[0] = records["AITroop"](118, 60, 3)
        assert raised(0.5) == (56, 14, 9)
        e.cloak = 1
        assert raised(0.5) == (64, 2, 1)
        e.enemies[0] = records["AITroop"](13, 1, 250)
        assert raised(0.5) == (-1, 0, 0)
        e.enemies[0].count = 2
        assert raised(0.5) == (64, 0, 0)
