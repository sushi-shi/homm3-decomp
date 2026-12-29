"""Expected corrections to skill choices and their consequences in the Luau edition."""


def fix_skills(vm, records, ref):
    with vm.profile("wog_scholar", "wog_luck"):
        for n in range(4):
            research = records["Research"](3, 3, 1, hero=b"Halon")
            for spell in range(n):
                research.level[spell] = 1
            for pick in range(max(n, 1)):
                with vm.draws(99, *([pick] if n > 1 else [])) as asked:
                    result = vm.send("Research", research, spell=-1)
                assert asked == [(0, 99)] + ([(0, n - 1)] if n > 1 else [])
                assert result.spell == (pick if n else -1)
        for level in (1, 2, 3):
            army = records["LuckyRanks"](level)
            army.unit[:] = [-1, -1, 0, -1, -1, -1, -1]
            for roll in (10 * level, 10 * level + 1):
                with vm.draws(roll):
                    result = vm.send("LuckyRanks", army)
                assert result.fortune[:] == [0, 0, int(roll <= 10 * level), 0, 0, 0, 0]

    # Use the entered level itself, including its initial ranks and the
    # active map rules selected for this save.
    order = [("wog_map_rules",600), ("wog_eagle_eye_i",590), ("wog_learning_i",580),
             ("wog_espionage",570), ("wog_warfare",560), ("es_armor_of_the_damned",480)]
    for listeners in (order, order[::-1]):
        with vm.profile(*(mod for mod,_ in listeners)):
            assert vm.order("HeroLevel") == order
            e = records["HeroLevel"](phase=5, setup=True, level=5, previous=4, mapRules=32768, book=True)
            e.ranks[3] = e.ranks[11] = e.ranks[21] = 1
            e.spells[:] = [1] * 70
            with vm.draws():
                assert not vm.send_one("wog_map_rules", "HeroLevel", e).action
                assert not vm.send_one("wog_eagle_eye_i", "HeroLevel", e).action
                assert vm.send_one("wog_espionage", "HeroLevel", e).action
                e.trained = True
                assert not vm.send_one("wog_espionage", "HeroLevel", e).action
            e.room[:] = (1,1,1,0)
            for stat in range(4):
                with vm.draws(1,stat):
                    training = vm.send_one("wog_learning_i", "HeroLevel", e)
                assert list(training.gains) == [int(i == stat and i != 3) for i in range(4)]
            e.phase, e.worn[132] = 1, 1
            assert list(vm.send_one("es_armor_of_the_damned", "HeroLevel", e).gains) == [1,1,1,0]
            e.level, e.previous = 6, 5
            assert not vm.send_one("es_armor_of_the_damned", "HeroLevel", e).action
            e.level, e.previous, e.worn[132] = 10, 9, 0
            assert not vm.send_one("es_armor_of_the_damned", "HeroLevel", e).action

    levels = ("es_custom_primary", "es_experience_exchange", "es_trained_ai")
    for profile in (levels, levels[::-1]):
        with vm.profile(*profile):
            assert vm.order("HeroLevel") == [(levels[2], 450), (levels[1], 440), (levels[0], 430)]
            for phase in range(5):
                e = records["HeroLevel"](phase=phase, level=4, human=True, scholar=2, setup=True)
                with vm.draws():
                    credit = vm.send_one(levels[0], "HeroLevel", e)
                    scholar = vm.send_one(levels[1], "HeroLevel", e)
                assert credit.action == 0 and not credit.credit
                assert scholar.lessons == (200 if phase == 2 else 0)

    with vm.profile("es_third_class"):
        identity = vm.send("ClassIdentity", records["ClassIdentity"](profession=16, ability=1))
        assert identity.name == b"Elementalist"
        title = records["HeroSheet"](view=4, places=3, hero=b"Fiona", profession=identity.name, level=4,
                                     cap=50, primary=b"Attack", offers=1)
        title.choices[0], title.promotions[0] = 9, 1
        assert vm.send("HeroSheet", title, pages=1).profession == b"Elementalist"

        # Option 733's Necropolis mage has 3/3/7/7 primary weights and
        # 4/7/9 secondary weights. Keep the class override out of the roll.
        types = [1, 0, 1, 1, 1, 1, 0, 2, 2, 0, 0, 1, 0, 1, 2, 2, 2, 2, 1, 0, 0, 1, 0, 0, 2, 2, 2, 0]
        primaries = [0] * 4
        groups = [[0] * 3 for _ in range(3)]
        mage = records["HeroLevel"](phase=2, profession=8, path=2, human=True, limit=8)
        for roll in range(100):
            with vm.draws(roll, roll, 0, 0, 99, roll, 0, 0, roll, 0, 0):
                result = vm.send_one("es_third_class", "HeroLevel", mage)
            primaries[result.primary] += 1
            assert -1 not in result.options and len(set(result.options)) == 3
            for slot, skill in enumerate(result.options):
                groups[slot][types[skill]] += 1
        assert primaries == [15, 15, 35, 35]
        assert groups == [[20, 35, 45]] * 3

        # A started career owns the early offer. Setup and standalone
        # levels draw only after bonus training. A solo profile never rolls.
        for career, started, setup, solo, draw_at in ((1,1,0,0,0), (1,0,1,0,2),
                (0,1,0,0,2), (1,0,0,0,-1), (0,1,0,1,-1)):
            mage.career, mage.started, mage.setup, mage.solo = career, started, setup, solo
            for phase in range(5):
                mage.phase = phase
                draws = [0,0,0,0,99,0,0,0,0,0,0] if phase == draw_at else []
                with vm.draws(*draws):
                    result = vm.send_one("es_third_class", "HeroLevel", mage)
                assert result.action == (2 if phase == draw_at else 0)
        mage.career, mage.started, mage.solo, mage.phase = 0, 0, 0, 2
        mage.forbidden[:] = [1] * 28
        with vm.draws(0,0,0,0,0):
            assert list(vm.send_one("es_third_class", "HeroLevel", mage).options) == [-1] * 3

        # The class override cannot offer forbidden Luck to an Apostate.
        apostate = records["HeroLevel"](phase=2, profession=6, path=1, human=True, limit=8)
        with vm.draws(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0):
            assert 9 not in vm.send_one("es_third_class", "HeroLevel", apostate).options
        apostate.levels[9] = 1
        apostate.levels[2] = 1
        apostate.limit = 2
        with vm.draws(50, 0, 0, 0, 0, 0, 0, 0, 0):
            result = vm.send_one("es_third_class", "HeroLevel", apostate)
        assert result.options[:] == [9, 2, -1]

    with vm.profile("wog_rebalanced_factions"):
        for bits in range(32):
            for hero, skill in ((4, 13), (13, 11), (28, 11)):
                start = records["HeroStart"](hero=hero, loading=True)
                p = start.policy
                p.estates, p.estatesII = bool(bits & 1), bool(bits & 2)
                p.eagle, p.resistanceII, p.specialty = bool(bits & 4), bool(bits & 8), bool(bits & 16)
                original = records["HeroStartResult"]()
                original.skill[skill] = 1
                result = vm.send("HeroStart", start, original)
                if hero == 4:
                    expected = 1 if p.estates or p.estatesII else 2
                else:
                    expected = 1 if p.eagle or (hero == 13 and p.specialty) else 3
                assert result.skill[skill] == expected and not result.spell[11]
        for boosted in (True, False):
            event = records["LegacyBonus"](hero=29)
            event.policy.specialty = boosted
            r = vm.send("LegacyBonus", event)
            assert (r.mana, r.gold, r.movement) == ((0, 0, 0) if boosted else (3, 200, 0))
            event.hero = 135
            for learning in (True, False):
                event.policy.learning = learning
                result = vm.send("LegacyBonus", event)
                assert result.experience == (0 if boosted else 150 if learning else 225)
                assert not result.gold and not result.movement

    with vm.profile("es_creature_specialists"):
        for hero in range(128, 136):
            champion = records["Champion"](hero=hero, ability=4, subject=112)
            result = vm.send("Champion", champion, kind=-1)
            assert result.afterMap and (result.kind, result.target) == (1, 112)
            assert b"attack skill for every odd level" in result.detail
            assert b"defense skill for every even level" in result.detail
            for ability in (1, 4):
                view = records["Description"](3, hero, 0, ability, 112)
                assert vm.send("Description", view, text=b"Fixed").text == (result.detail if ability == 1 else b"Fixed")
        for hero, unit in ((0, 146), (144, 112)):
            view = records["Description"](3, hero, 0, 1, unit)
            assert vm.send("Description", view, text=b"Old").text == b"Old"
        for level in range(1, 4):
            for machine in (True, False):
                stats = records["CreatureSpecialty"](level=level, creature=146 if machine else 112, machine=machine)
                result = vm.send("CreatureSpecialty", stats)
                assert (result.attack, result.defense, result.speed) == ((level + 1) // 2, level // 2, int(not machine))

    with vm.profile("es_custom_primary"):
        for credit in (0, 25, 100, 125, 225, 10725, 25075):
            sheet = records["HeroSheet"](view=4, places=2, banked=True, credit=credit)
            balance = vm.send("HeroSheet", sheet, pages=1)
            assert balance.primary == ref.say("es.881.avail", points=credit // 100)
            sheet.banked = False
            assert not vm.send("HeroSheet", sheet, pages=1).primary
            for primary in range(4):
                command = records["HeroCommand"](control=1, slot=primary, credit=credit, room=1,
                                                 down=True, shift=True, held=-1, skill=-1)
                capped = vm.send_one("es_custom_primary", "HeroCommand", command)
                assert capped.amount == min(credit // 100, 1)
                if capped.amount:
                    assert capped.title == ref.say("es.881.avail", points=1)

    controls = ("es_custom_primary", "es_disable_necromancy", "secondary_skills_scrolling")
    for profile in (controls, controls[::-1]):
        with vm.profile(*profile):
            assert vm.order("HeroCommand") == [(controls[2], 500), (controls[1], 300), (controls[0], 200)]
            for view in (0, 1, 2, 3, 4):
                for part in range(3):
                    for side in range(2):
                        e = records["HeroCommand"](view=view, control=0, slot=1, part=part, side=side,
                                                   skill=12, mastery=1, held=-1, ctrl=1, down=1)
                        valid = view in (0, 2) and part == 0
                        assert bool(vm.send_one(controls[1], "HeroCommand", e).prompt) == valid
                        for field, value in (("slot", 8), ("held", 0), ("owner", 1), ("ctrl", 0), ("right", 1)):
                            bad = records["HeroCommand"].from_buffer_copy(e)
                            setattr(bad, field, value)
                            assert vm.send_one(controls[1], "HeroCommand", bad).action == 0
