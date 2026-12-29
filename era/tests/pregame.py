"""Generation queries are pure and use the selected profile before the map starts."""


def pregame(vm, records):
    for modules in [(), ("advanced_classes 0",), ("advanced_classes 9",)]:
        with vm.profile(*modules), vm.draws():
            for cap, zone in [(-1, -1), (12, 0), (0, 5)]:
                raw = records["GenerationProfile"](mapLimit=cap, zoneLimit=zone)
                result = vm.send("GenerationProfile", raw)
                assert bool(result.expansionHeroes) == bool(modules)
                assert [kind for kind, blocked in enumerate(result.blocked) if blocked] == [62]
                assert (result.mapLimit, result.zoneLimit) == (cap, zone)

    with vm.profile(), vm.draws():
        profile = vm.send("GenerationProfile", records["GenerationProfile"](mapLimit=-1, zoneLimit=-1))
        keys = {(item.kind, item.variant): item.option for item in profile.definitions[:profile.count]}
        assert len(keys) == profile.count == 85
        assert keys[63, 2] == 17 and keys[63, 10] == 141 and keys[63, 66] == 52
        assert (16, 22) not in keys and (93, 6) in keys

        def row(kind, variant, parent=None, *, pictured=True, listing=False, option=None, choice=0,
                common_map=-1, common_zone=-1, units=(), **override):
            source = records["GenerationRow"](kind=kind, variant=variant, pictured=pictured,
                                              listing=listing, optionValue=choice,
                                              commonMap=common_map, commonZone=common_zone)
            source.optionId = keys.get((kind, variant), 0) if option is None else option
            if parent is None:
                source.inherited = records["GenerationValues"](1, -1, -1, -1, -1)
            else:
                source.inherited = parent.values
            source.overrides = records["GenerationOverrides"](
                override.get("enabled", -1), override.get("map", -1), override.get("zone", -1),
                override.get("value", -2), "density" in override, override.get("density", 0))
            for i, unit in enumerate(units):
                source.creatureValues[i] = unit
            return vm.send("GenerationRow", source)

        tower = row(63, -1, common_map=12, common_zone=5)
        assert tower.install and tower.perKind
        assert (tower.values.mapLimit, tower.values.zoneLimit) == (256, 1)
        ordinary = row(63, 0, tower)
        assert ordinary.values.zoneLimit == 3 and ordinary.order == 0
        statue = row(63, 10, tower)
        assert statue.install and statue.order == 0
        assert row(63, 10, tower, listing=True).order == 1
        assert row(63, 10, tower, choice=1, pictured=False).order == 0
        assert row(63, 10, tower, choice=1, option=1000).order == 0
        assert row(63, 10, tower, choice=1, option=17).order == 1
        assert row(63, 4, tower, choice=1, option=17).order == 0
        assert row(63, 4, tower, choice=1, option=17, value=4321).order == 1
        assert row(93, 6).order == 2

        arena = row(4, -1, common_map=12, common_zone=5)
        assert not arena.perKind and arena.values.zoneLimit == 5
        assert not row(83, -1, enabled=0).install
        banks = row(16, -1, enabled=0, zone=7, density=10)
        assert not row(16, 11, banks).values.enabled
        unlocked = row(16, 13, banks, enabled=1, density=37).values
        assert (unlocked.enabled, unlocked.value, unlocked.zoneLimit, unlocked.density) == (1, 15000, 7, 37)
        factory = row(20, 1, row(20, -1), units=(2, 3, 5, 7))
        assert factory.values.value == 17 and factory.values.density == 20
        assert row(20, 1, units=(2, 3, 5, 7), value=0).values.value == 0

        def edit(kind, variant, fields=(1, 20, 20, 3000, 50), rolls=()):
            edit = records["GenerationEdit"](mode=2 if rolls else 1, kind=kind, variant=variant,
                                              subtype=variant, typeLimit=32)
            edit.values = records["GenerationFields"](*fields)
            for i, word in enumerate(rolls):
                edit.rolls[i] = word
            return vm.send("GenerationEdit", edit)

        for kind, variant, page in [(63, 0, 1), (63, 2, 6), (144, 2, 1), (144, 6, 1), (144, 12, 0),
                                    (142, 3, 2), (6, 0, 8), (85, 0, 3), (213, 0, 0), (93, 5, -1)]:
            assert edit(kind, variant).page == page
        for density, active, final in [(-2, 0, -1), (-1, 1, -1), (0, 0, 0), (99999, 1, 99999),
                                       (100000, 1, 99999)]:
            rule = edit(4, 0, (1, 33, 99, -10, density))
            assert (rule.mapLimit, rule.zoneLimit, rule.value) == (32, 32, -1)
            assert (rule.enabled, rule.density) == (active, final)

        # Each nonzero factor reads one extra shift word. A zero factor
        # leaves the next word for the other amount or the next object.
        for words, extra, value, density in [
                ((1, 3, 5, 0, 0), 0, 3000, 50),
                ((1, 3, 5, 0, 3, 1), 1, 3000, 75),
                ((1, 3, 5, 2, 2, 0), 1, 1500, 50),
                ((1, 3, 5, 2, 2, 3, 1), 2, 1500, 75)]:
            rule = edit(4, 0, rolls=words)
            assert (rule.mapLimit, rule.zoneLimit, rule.enabled) == (3, 3, 1)
            assert (rule.extraRolls, rule.value, rule.density) == (extra, value, density)
        # 0x7fffffff * 2 wraps to -2 before a signed shift.
        high = edit(4, 0, (1, 200, 200, 2147483647, 50), (1, 17, 26, 2, 1, 0))
        assert (high.mapLimit, high.zoneLimit, high.value) == (17, 13, -1)

        assert sum(d.pictures for d in profile.definitions[:profile.count]) == 25
        assert (profile.snow, profile.fixes) == (14, 18)
        for index, name, grounds in [(0, b"avblktwr.def", 0x0e3), (1, b"avblktgr.def", 0x014),
                                     (2, b"avblktsn.def", 0x008)]:
            source = records["GenerationTemplate"](kind=16, variant=27, index=index)
            tower = vm.send("GenerationTemplate", source)
            assert tower.use and tower.picture.name == name and tower.picture.terrain == grounds
            assert list(tower.picture.walk) == [0xbf] + [255] * 5
            assert list(tower.picture.visit) == [0x40] + [0] * 5

        mirror = vm.send("GenerationTemplate", records["GenerationTemplate"](source=2))
        assert mirror.use and (mirror.picture.kind, mirror.picture.variant) == (63, 66)
        assert mirror.picture.category == 1 and mirror.picture.walk[0] == 0x3f
        # A supplied row with no terrain disables all copies of that
        # picture. A broken row suppresses its own index, preserving others.
        choice = records["GenerationTemplate"](kind=16, variant=27, index=2, configured=True)
        assert not vm.send("GenerationTemplate", choice).use
        choice.valid = True
        choice.picture = tower.picture
        choice.picture.terrain = 0
        choice.picture.visit[5] = 0x80
        result = vm.send("GenerationTemplate", choice)
        assert result.use and result.picture.terrain == 0 and result.picture.visit[5] == 0x80

        for kind, first, last, rewards in [(21, 0, 4, -1), (24, 0, 4, -1), (25, 0, 3, -1),
                                            (26, 0, 4, 130), (27, 1, 1, -1), (28, 0, 4, 136),
                                            (29, 0, 5, -1), (30, 0, 4, 40), (31, 0, 4, 94)]:
            bank = vm.send("GenerationBank", records["GenerationBank"](kind=kind))
            assert bank.use and bank.name
            assert [s.chance for s in bank.states] == ([100, 0, 0, 0] if kind == 29 else [30, 30, 30, 10])
            for i, state in enumerate(bank.states):
                slots = [j for j, unit in enumerate(state.units) if unit != -1]
                assert slots == ([] if kind == 29 and i else list(range(first, last+1)))
                assert state.rewardUnit == rewards
                if kind == 24:
                    assert list(state.resources) == [0, i+2, 0, i+2, i+2, i+2, 2500*(i+1)]
                    assert list(state.artifacts) == [0, 0, 1, 0]
                if kind == 27:
                    assert state.units[1] == (26, 27, 82, 83)[i]
        for kind in (22, 23, 303):
            assert not vm.send("GenerationBank", records["GenerationBank"](kind=kind)).use
        bank_file = records["GenerationBank"](kind=13, loaded=True)
        for level in bank_file.states:
            level.units[:] = [-1] * 7
            level.counts[0], level.counts[2], level.rewardCount = 8, 9, 1
        seeded = vm.send("GenerationBank", bank_file)
        assert list(seeded.states[1].units) == [164, -1, 164, -1, -1, -1, -1]
        assert seeded.states[1].rewardUnit == 160
        bank_file.configured = True
        bank_file.states[1].units[2] = 71
        assert vm.send("GenerationBank", bank_file).states[1].units[2] == 71

        sheet = records["GenerationRoster"]()
        sheet.shots[196] = 5
        sheet.shots[174] = 3
        roster = vm.send("GenerationRoster", sheet)
        assert list(roster.dwellings) == [150, 151, 152, 153, 154, 155, 156, 157, 158, 171, 170,
                                         168, 172, 164, 169, 173, 192, 193, 194, 195, 196]
        for faction in range(9):
            elite = roster.units[faction]
            assert (elite.town, elite.tier) == (faction, 6)
            first, second = roster.units[24+faction], roster.units[33+faction]
            assert first.sprite == second.sprite and first.sound == second.sound
            assert first.town == second.town == faction
            assert first.attributes ^ second.attributes == (4 if faction == 0 else 0)
        dragon = roster.units[46]
        assert dragon.sprite == b"zm196z.def" and dragon.sound == b"ghdr"
        assert dragon.attributes & 0x80000004 == 0x80000004
        assert roster.units[19].attributes & 0x8000
        assert not roster.units[14].attributes & 0x4000

        dwelling = records["GenerationDwelling"](kind=17, variant=301, standard=101, limit=302,
                                                 frames=302, frame=302, imageFrame=65535)
        dwelling.creatures[:] = (196, 0, 3, 5)
        home = vm.send("GenerationDwelling", dwelling)
        assert list(home.creatures) == [196, -1, -1, -1]
        assert (home.frame, home.imageFrame) == (301, 65535)
        dwelling.frames = 303
        dwelling.imageFrame = 65536
        home = vm.send("GenerationDwelling", dwelling)
        assert (home.frame, home.imageFrame) == (-1, 0)
        dwelling.frame = 100
        assert vm.send("GenerationDwelling", dwelling).frame == 100
        dwelling.kind, dwelling.variant = 20, 32767
        dwelling.standard, dwelling.limit, dwelling.frames = 2, 32768, 32768
        dwelling.frame, dwelling.imageFrame = -1, -1
        four = vm.send("GenerationDwelling", dwelling)
        assert list(four.creatures) == [196, 0, 3, 5]
        assert (four.frame, four.imageFrame) == (32767, 0)

        for generating, ranks in [(True, False), (False, False), (False, True)]:
            defaults = records["CreatureDefaults"](generating=generating, ranks=ranks)
            table = records["CreatureDefaultsResult"]()
            table.tiers[123:130] = (3, 5, 6, 3, 4, 2, 1)
            table.shots[14], table.shots[15] = 9, 8
            actual = vm.send("CreatureDefaults", defaults, table)
            assert list(actual.tiers[123:130]) == [2, 5, 4, 3, 4, 2, 3]
            assert list(actual.shots[14:16]) == ([9, 8] if generating else [0 if ranks else 12, 12])
            assert bool(actual.shooters[14]) == ranks

        for water in (True, False):
            source = records["GenerationSpells"](water=water)
            source.levels[:] = [2] * 70
            source.hasSchool[:] = [True] * 70
            source.disabled[8] = True
            source.hasSchool[10] = False
            spells = vm.send("GenerationSpells", source)
            travel = [i for i in range(70) if spells.scrolls[i] and spells.levels[i] == 6]
            assert travel == ([6, 7, 9] if water else [6, 9])
            assert bool(spells.scrolls[0]) == bool(spells.boxes[1]) == water
            assert not spells.scrolls[10] and spells.boxes[10]
            assert not any(spells.boxes[6:10])
            assert list(spells.levels[6:10]) == [6, 6 if water else 7, 6, 6]

        offer = records["GenerationOffer"](kind=17, variant=301, value=23, towns=5)
        for unit in offer.units:
            unit.id = -1
        first = offer.units[0]
        first.id, first.town, first.value, first.growth = 11, 3, 11, 7
        offer.counts[3] = 2
        # The single dwelling uses 23 instead of 11. Truncate the two
        # bonuses separately before adding them to weekly growth.
        assert list(vm.send("GenerationOffer", offer).prices) == [-1] * 4 + [248] + [-1] * 5
        offer.value = -1
        assert vm.send("GenerationOffer", offer).prices[4] == 118
        offer.kind, offer.variant, offer.value = 20, 302, 99999
        guest = offer.units[2]
        guest.id, guest.town, guest.value, guest.growth = 12, -1, 7, 2
        # Prices are 134 and 14. Divide their sum minus one by four.
        assert vm.send("GenerationOffer", offer).prices[4] == 36
        offer.towns = offer.counts[3] = 0
        assert vm.send("GenerationOffer", offer).prices[4] == 3
        first.id = -1
        assert list(vm.send("GenerationOffer", offer).prices) == [-1] * 10

        for original in (True, False):
            for campaign in (True, False):
                heroes = records["GenerationHeroes"](original=original, campaign=campaign)
                heroes.classic[0] = heroes.classic[1] = True
                heroes.expansion[0] = heroes.expansion[2] = heroes.expansion[145] = True
                heroes.special[145] = True
                allowed = vm.send("GenerationHeroes", heroes).allowed
                assert allowed[0] and bool(allowed[1]) == (original or campaign)
                assert bool(allowed[2]) != original
                assert bool(allowed[145]) == (campaign and not original)

        seat = records["GenerationSeat"](player=1, original=True, legal=511, town=-1, bonus=3,
                                          saved=True, savedTown=8, savedHero=128, savedBonus=1)
        original_seat = vm.send("GenerationSeat", seat)
        assert (original_seat.legal, original_seat.town, original_seat.hero, original_seat.bonus) == (255, -1, -1, 1)
        seat.original = False
        restored = vm.send("GenerationSeat", seat)
        assert (restored.legal, restored.town, restored.hero) == (511, 8, 128)
        seat.town, seat.bonus, seat.savedHero = 3, 0, 156
        fixed = vm.send("GenerationSeat", seat)
        assert (fixed.town, fixed.bonus, fixed.hero) == (3, 0, -1)

        preview = records["GenerationSelection"](generated=True)
        preview.towns[:] = (0, 0, 8, -1, -1, -1, -1, -1)
        preview.chosen[:] = (-1, 0, -1, -1, -1, -1, -1, -1)
        preview.remembered[:] = (0, 1, 128, -1, -1, -1, -1, -1)
        for hero, profession in [(0, 0), (1, 1), (2, 0), (128, 16), (155, 17)]:
            preview.classes[hero] = profession
            preview.preview[hero] = hero != 155
            preview.roster[hero] = hero != 128
            preview.players[hero] = 255 if hero != 2 else 1
        choices = vm.send("GenerationSelection", preview)
        assert list(choices.players[:3]) == [3, 3, 1]
        assert list(choices.chosen) == [-1, 0, -1, -1, -1, -1, -1, -1]
        assert choices.players[128] == choices.players[155] == 0
        preview.generated = False
        preview.chosen[0] = 0
        choices = vm.send("GenerationSelection", preview)
        assert list(choices.chosen[:3]) == [0, 1, 128]
        assert choices.players[128] == choices.players[155] == 4
