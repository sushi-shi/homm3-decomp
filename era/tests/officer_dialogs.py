"""Commander and hero dialogs from ACM and the Warlord's Banner quick orders."""
import itertools
import re

from advanced import drawn


def _raw(ref, key, **values):
    return ref.say("AC_Misc." + key, **values).decode("cp1252")


def _text(ref, key, **values):
    return drawn(_raw(ref, key, **values))


def _banner(vm, records, ref):
    source = ref.script("wog_banner_orders")
    radio = re.search(r"!!IF:G\(ERM_RADIO\)/2/2048/\(title\)/(.*?);", source)[1].split("/")
    assert radio[-3:] == ["z3", "z4", "^%T(era.buttons.cancel)^"]
    for hero, equipped in itertools.product(("Orrin", "Catherine"), (False, True)):
        e = records["BannerMenu"](hero=hero.encode(), equipped=equipped)
        r = vm.send("BannerMenu", e)
        if not equipped:
            # 240:61 exits after the message without showing the radio buttons.
            assert r.title == ref.say("wog.240.none", name=hero)
            continue
        assert r.title == ref.say("wog.240.title", name=hero)
        labels = [ref.say("wog.240." + key.strip("()")) for key in radio[:-3]]
        labels.extend(ref.say("wog.240." + key, name=hero) for key in ("store", "restore"))
        assert [x.value for x in r.options] == labels + [ref.say("era.buttons.cancel")]


def _greetings(vm, records, ref, source):
    # ACM 101: independent WoG.ini markers for the two updates.
    keys = re.findall(r"!#SN:T\^AC_Misc\.(First_Time2?)\^", source)
    assert len(keys) == 2
    for shown in itertools.product((False, True), repeat=2):
        e = records["Greeting"]()
        e.shown[:] = shown
        r = vm.send("Greeting", e)
        assert [x.value for x in r.text] == [
            b"" if seen else _text(ref, key) for key, seen in zip(keys, shown)
        ]


def _aura(vm, records, source):
    radii = dict(re.findall(r"!#DC\((ACM_AURA_RADIUS_LEADER\w*)\) = (\d+);", source))
    base = int(radii["ACM_AURA_RADIUS_LEADER"])
    master = base + int(radii["ACM_AURA_RADIUS_LEADER_MASTERY_BONUS"])

    def aura(path, *, inherited=0, helm=False, first=False, leading=False, mastery=False):
        e = records["OfficerAura"](helm=helm, first=first, leading=leading)
        o = e.officer
        o.path, o.inherited, o.master, o.traits[7] = path, inherited, mastery, 175
        r = vm.send("OfficerAura", e)
        return r.active, r.radius, r.strength, r.speed

    # 17968-18055: at 175%, +4 to stats and +2 to speed give 7 and 3.
    assert aura(5) == (False, 0, 0, 0)
    assert aura(6, first=True) == (True, base, 7, 3)
    assert aura(6, mastery=True) == (True, master, 7, 3)
    assert aura(5, mastery=True, helm=True) == (True, base, 7, 3)
    # The original tests the attacking Ancient twice. Inheritance works
    # equally on either side, beginning on deployment, at ordinary range.
    for leading, first in itertools.product((False, True), repeat=2):
        assert aura(29, inherited=6, leading=leading, first=first, mastery=True) == (True, base, 7, 3)
        assert aura(29, inherited=7, leading=leading, first=first) == (False, 0, 0, 0)


def _calls(vm, records, ref):
    # Commander and hero summons use the same elemental orbs.
    # Spell, terrain mask, boosting orb, non-boosting orb.
    for spell, school, orb, other in ((66, 2, 81, 80), (67, 8, 80, 82),
                                      (68, 4, 82, 80), (69, 1, 79, 81)):
        for mask, item, count in ((0, other, 6), (15 ^ school, orb, 7), (school, other, 9),
                                  (school, orb, 11), (15, orb, 11)):
            for side in (0, 1):
                e = records["BattleCast"](step=3, armies=19)
                e.order.side, e.order.officer.magic = side, 2
                e.cast.spell, e.cast.terrain = spell, mask
                e.battle.controller = side
                e.leader.worn[item] = True
                e.vacant[:] = [True]*187
                positions = [17*i + 13*side + offset for i in range(11) for offset in (1, 2)]
                for occupied in positions[::3]:
                    e.vacant[occupied] = False
                # The actual choice stays on the battle stream.
                with vm.draws() as asked:
                    r = vm.send_one("advanced_classes", "BattleCast", e, creature=-1)
                    assert not asked
                assert r.quantity == count and r.creature == (114, 113, 115, 112)[spell-66]
                assert not r.notice and list(r.hexes[:r.locations]) == [p for p in positions if e.vacant[p]]
                for occupied in positions:
                    e.vacant[occupied] = False
                for armies, key in ((19, "Summon_3"), (20, "Summon_2")):
                    e.armies = armies
                    r = vm.send_one("advanced_classes", "BattleCast", e, creature=-1)
                    assert r.notice == _text(ref, key) and not r.locations and not r.quantity and r.creature == -1


def _notes(vm, records, ref):
    # ACM 18637-18773: the first line survives a hidden or missing class skill.
    def check(path, suffix, *, kills=42, mastery=False, speed=5, unlocked=False):
        e = records["StackDescription"](commander=True, distance=7, spell=b"Haste", ancientUnlocked=unlocked)
        e.stack.speed = speed
        o = e.officer
        o.path, o.level, o.kills, o.maximum, o.master = path, 12, kills, 400, mastery
        o.traits[7], o.total = 175, 93
        title = _raw(ref, "Commander_Opt_" + (str(path) if path else "No_Class"))
        state = _raw(ref, "Com_Mastery_active" if mastery else "Com_Mastery_Disabled")
        heading = _text(ref, "Com_Battle_Text", level=12, kills=kills, maxkills=400,
                        mastery=state, **{"class": title})
        assert vm.send("StackDescription", e).text == heading + suffix, (path, kills, speed)

    check(0, b"")
    check(29, b"")
    check(29, _text(ref, "Com_Battle_Text_29", kills=93), unlocked=True)
    check(6, _text(ref, "Com_Battle_Text_6", kills=7, stat=3))
    for speed, chance in ((49, 49), (51, 50), (65, 50), (66, 55), (80, 55),
                          (81, 60), (99, 60), (100, 75)):
        check(7, _text(ref, "Com_Battle_Text_7", kills=chance), speed=speed)
    for kills, chance in ((300, 49), (301, 50), (308, 50)):
        check(12, _text(ref, "Com_Battle_Text_12", kills=chance), kills=kills)
    for path in (14, 24):
        check(path, _text(ref, "Com_Battle_Text_14", spell="Haste", newLine="\n"))
    check(15, _text(ref, "Com_Battle_Text_15", kills=2, stat=0))
    check(15, _text(ref, "Com_Battle_Text_15", kills=2, stat=42), mastery=True)
    for kills, bonus in ((49, 7), (50, 14), (199, 28), (200, 35), (250, 35)):
        check(27, _text(ref, "Com_Battle_Text_27", kills=bonus), kills=kills)


def _menus(vm, records, ref, source):
    def menu(step, path=0, **kwargs):
        return vm.send("OfficerMenu", records["OfficerMenu"](step=step, path=path, **kwargs))

    # 12367 and 36030: Fire Mage and Ancient have independent unlocks.
    for unlock in range(4):
        fire, ancient = unlock & 1, unlock & 2
        first = menu(1, unlock=unlock)
        assert first.title == _text(ref, "Commander_Opt_Text")
        assert first.confirm == _text(ref, "Commander_Opt_Hint_Play")
        assert {i for i, v in enumerate(first.offered) if v} == set(range(1, 9 + fire))
        for i in range(1, 10):
            key = str(i) if i < 9 or fire else "Secret"
            assert first.names[i].value == _text(ref, "Commander_Opt_" + key)
            assert first.hints[i].value == _text(ref, "Commander_Opt_Hint_" + key)

        for path, promotions in ((1, {11, 21}), (8, {18, 19, 28}), (9, set())):
            r = menu(2, path, unlock=unlock)
            assert r.title == _text(ref, "Commander_Opt_Promo_Text")
            assert r.info == _text(ref, "Commander_Opt_Text_Info")
            former = _raw(ref, "Commander_Opt_" + str(path))
            assert r.former == _text(ref, "Commander_Opt_Text_Class", **{"class": former})
            if ancient:
                promotions.add(29)
            assert {i for i, v in enumerate(r.offered) if v} == promotions
            for i in promotions | {29}:
                key = str(i) if i < 29 or ancient else "Secret"
                name = _text(ref, "Commander_Opt_" + key)
                assert r.names[i].value == name
                assert r.hints[i].value == _text(ref, "Commander_Play_as") + b" " + name

        # 12434 and 36292 used the Fire Mage lock for every heading.
        # Ordinary classes have names even when both secrets are locked.
        for path in range(1, 10):
            key = "Bonus_Table_Secret_Class" if path == 9 and not fire else f"Commander_Opt_{path}"
            for step in (1, 2):
                info = menu(step, 1, about=path, unlock=unlock).page
                assert info[3].value == _text(ref, "Bonus_Table_Commander_ClassIII", Z5=_raw(ref, key))
                if path == 9 and not fire:
                    assert not any(info[i].value for i in (1, 2, 4))
        # The Leader's initial 120% aura, not a previous class's 175%.
        page = menu(1, about=6, unlock=unlock, aura=175).page
        title = _raw(ref, "Commander_Opt_6")
        assert [x.value for x in page] == [
            _text(ref, "Play_Com_Opt_6"),
            _text(ref, "Bonus_Table_Commander_Class", Y90=90, Y91=90, Y92=90, Y93=110, Y86=10),
            _text(ref, "Bonus_Table_Commander_ClassII", Y20=90, z30="+", Y24=1,
                  Y21=100, Y22=110, Y23=120, Y87=10),
            _text(ref, "Bonus_Table_Commander_ClassIII", Z5=title),
            _text(ref, "Com_Battle_Text_6", kills=4, stat=2),
        ]
        page = menu(2, 1, about=29, unlock=unlock).page
        if ancient:
            assert page[0].value == _text(ref, "Play_Com_Opt_29", Z20=_raw(ref, "Ancient_Fighter"))
            assert page[4].value == _text(ref, "Com_Battle_Text_29", kills=0)
        else:
            assert page[0].value == _text(ref, "Play_Com_Opt_Secret_1")
            assert page[4].value == b""

    # 37774 reverses the Necropolis and Dungeon names in the header.
    titles = re.findall(r"!!SN&y50=(\d):T\^AC_Misc\.(Bonus_Name_\w+)\^/\?z20", source)
    assert len(titles) == 9
    for faction, key in titles:
        key = {"4": "Bonus_Name_SoulEater", "5": "Bonus_Name_Brute"}.get(faction, key)
        r = menu(3, 25, faction=int(faction))
        assert r.title == _text(ref, "Arcanist_Passive_Text_Header", Z20=_raw(ref, key))
        assert [x.value for x in r.names[1:10]] == [
            _text(ref, "Arcanist_Passive_" + str(i)) for i in range(1, 10)
        ]


def _talents(vm, records, ref):
    # The hero window falls back to the original specialty if no text is set.
    def check(hero, name, level, kind, target, key=None, *, values=None, picture=-1, item=0, rank=0, **kwargs):
        e = records["HeroSheet"](view=6, id=hero, level=level, hero=name.encode())
        e.detail = records["HeroDetail"](name=name.encode(), ability=kind, subject=target, **kwargs)
        e.detail.leader.hero, e.detail.leader.level = hero, level
        if kind == 0:
            e.detail.leader.career.skills[target] = e.ranks[target] = rank
        note = records["DetailNote"](picture=-1)
        r = vm.send("HeroSheet", e, pages=1, detail=note).detail
        expected = b"" if key is None else _text(ref, key, **values)
        assert (r.text, r.picture, r.item) == (expected, picture, item), (hero, level, kind, target)

    # 12839 and 28778: specialist bonuses truncate. Sorcery's extra casts and
    # its chance to trigger use different thresholds.
    check(0, "Orrin", 31, 0, 1, "Specialist 1", rank=4,
          values={"Z-1": "Orrin", "Z-3": _raw(ref, "Archery"), "Z-5": _raw(ref, "his"), "Y71": 60})
    for level, casts in ((24, 1), (25, 2), (39, 2), (40, 3), (59, 3), (60, 4), (79, 4),
                         (80, 5), (92, 5)):
        check(104, "Gird", level, 0, 25, "Sorcery Specialist", rank=3, picture=20, item=80,
              values={"Z-1": "Gird", "Y71": level * 3 * 30 // 100, "Y16": min(100, level + 9), "Y17": casts})
    for hero, name in ((118, "Gerwulf"), (131, "Lacus")):
        check(hero, name, 12, 0, 19, "Warfare Specialist", rank=1, picture=20, item=62,
              values={"Z-1": name})
    check(117, "Korbac", 12, 0, 19)
    for skill in (6, 9, 10):
        check(0, "Orrin", 20, 0, skill, rank=3)
    check(127, "Tiva", 20, 0, 9, "Luck_Specialists", rank=3,
          values={"Z-1": "Tiva", "Z-3": _raw(ref, "Luck"), "Y49": 30})

    # 9822, 9737, 28697, 9885: one each for creatures, resources, ordinary
    # damage spells, the commander spell slot and a unique hero specialty.
    for hero, unit, upgrade in ((1, 2, 3), (128, 112, 121), (129, 113, 125), (130, 114, 129),
                                (131, 115, 123), (132, 112, 121), (133, 113, 125), (134, 114, 129),
                                (135, 115, 123), (141, 120, 127)):
        check(hero, "Specialist", 16, 1, unit, "Creature Specialist_0", attack=6, defense=3, tier=1,
              values={"Z-3": f"units {unit}", "Z-4": f"units {upgrade}", "attack": 6,
                      "defense": 5, "damage": 1, "health": 25})
    check(15, "Caitlin", 20, 2, 6, "Economy Specialist", values={"Z-1": "Caitlin", "Y50": 3})
    check(138, "Ciele", 14, 3, 15, "Magic Arrow Specialist", picture=9, item=15,
          female=True, values={"Z-1": "Ciele", "Z3": "spell 15", "casts": 7, "Y16": 2})
    check(4, "Lord Haart", 40, 3, 2, "Commander Specialist_1", values={"Z-1": "Lord Haart", "Y53": 25, "Y50": 3})
    check(5, "Sorsha", 40, 3, 2)
    check(144, "Sir Mullich", 24, 4, 0, "SirMullich_Specialist", values={"Z-1": "Sir Mullich"})
    check(145, "Adrienne", 24, 4, 0)


def officer_dialogs(vm, records, ref):
    with vm.profile("wog_commanders"):
        assert not set(vm.handlers()).intersection({
            "onBannerMenu", "onGreeting", "onOfficerAura",
            "onStackDescription", "onOfficerMenu",
        })
        assert not vm.subscribed("BattleCast", "advanced_classes")
        assert not vm.subscribed("HeroSheet", "advanced_classes")
        assert not vm.subscribed("HeroSheet", "wog_specialization")
    with vm.profile("wog_banner_orders"):
        _banner(vm, records, ref)
    with vm.profile("wog_commanders", "advanced_classes"):
        path = next(p for p in ref.sources("advanced_classes") if p.name == "advanced classes skills.erm")
        source = path.read_bytes().decode("latin1")
        _greetings(vm, records, ref, source)
        _aura(vm, records, source)
        _calls(vm, records, ref)
        _notes(vm, records, ref)
        _menus(vm, records, ref, source)
        _talents(vm, records, ref)
