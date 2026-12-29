"""The Difficulty Mod: the port beside the triggers of "new game difficulty.erm"."""
import re

from advanced import Facts, drawn
from erm import Erm, Ref
import schema

FOLDER = "Difficulty Mod/Data/s"
SCRIPT = "new game difficulty.erm"
WINDOWS = {13: "difficulty", 44: "guards", 45: "computer", 47: "mixed", 168: "henchmen"}
PRESS, RELEASE, RIGHT = 12, 13, 14
OK, CANCEL = 30722, 30721
# The items of the layouts, diff_set.txt, diff_Neu.txt, diff_Her.txt and Mix_Neu.txt.
# The scripts also name 4 and 9 in window 44, which do not exist there.
ITEMS = {
    13: [1, 2, 3, 4, 5, 30, 31],
    44: [*range(1, 4), *range(5, 9), *range(10, 42), *range(43, 61), *range(70, 90), *range(93, 100), *range(101, 110)],
    45: [*range(1, 39), 40, 41, *range(43, 48), *range(50, 57), *range(60, 67)],
    47: [*range(10, 20), *range(21, 39), 41, 43, 45, *range(47, 61), *range(70, 78), *range(80, 87), *range(90, 95)],
}
# The variables of the script by their place in the port: word, bit and width, and what is added.
AI, GUARDS, NEUTRALS = range(3)
BITS = {
    "H3_Game_Difficulty": (AI, 0, 3, 0), "AI_Recover_Losses": (AI, 3, 1, 0), "Dif_Mod_AI_Start_Army": (AI, 4, 1, 0),
    "AI_Useful_Spells": (AI, 5, 1, 0), "AI_has_no_DD": (AI, 6, 1, 0), "AI_Artifacts_Eq": (AI, 7, 1, 0),
    "Dif_Mod_Neutral_Commander": (AI, 9, 1, 0), "Dif_Mod_AI_Start_Bonus": (AI, 10, 1, 0),
    "Double_Growth_Rate": (GUARDS, 0, 1, 0), "Low_Level_Growth": (GUARDS, 1, 1, 0),
    "Neutral_Growth_10000": (GUARDS, 2, 1, 0), "Double_Neutral_Stacks": (GUARDS, 3, 1, 0),
    "Tougher_Karmic_Battles_on": (GUARDS, 4, 1, 0), "Random_Neutral_Hero": (GUARDS, 5, 1, 0),
    "Neutral_Stack_Weekly_Upgrade": (GUARDS, 6, 1, 0), "Battle_Commander": (GUARDS, 7, 1, 0),
    "Neutral_Stack_Uptier1": (GUARDS, 8, 1, 0), "Dif_Mod_Bank_Stack_Size": (GUARDS, 9, 1, 0),
    "Dif_Mod_AI_Stack_Experience": (GUARDS, 10, 1, 0), "Neutral_No_Buff_Casts": (GUARDS, 11, 1, 0),
    "Battle_Reward_Active": (GUARDS, 12, 1, 0), "Dif_Mod_Growth_Limit_Stage": (GUARDS, 13, 2, 1),
    "Anzahl_Buffs": (GUARDS, 15, 3, 0), "Anzahl_Abilities": (GUARDS, 18, 3, 0),
    "Dif_Mod_AI_Battle_Experience": (GUARDS, 26, 1, 0),
    "Additionals_troops": (NEUTRALS, 0, 3, 0), "Aggression_Neutrals": (NEUTRALS, 3, 1, 0),
    "More_Random_Stack_Size": (NEUTRALS, 4, 1, 0), "Dif_Mod_Scaling_Speed": (NEUTRALS, 5, 1, 0),
    "Dif_Mod_AI_Scaling": (NEUTRALS, 6, 1, 0), "Dif_Mod_Neutral_boost": (NEUTRALS, 7, 4, 0),
    "Neutral_stats": (NEUTRALS, 11, 4, -1), "Neutral_exp": (NEUTRALS, 15, 3, -1),
    "Creature_banks": (NEUTRALS, 18, 3, -1), "AI_Compensation": (AI, 4, 1, 0),
}
# The places in option_values.luau.
PLACES = {"Dif_Mod_Hide_At_Map_Start": 3, "Dif_Mod_Neutral_Face": 4, "Progressive_Difficulty": 11, "mix_enabled": 16}
MIX = dict(zip((
    "mix_stackCountPreset", "mix_minNumNeutralStacks", "mix_maxNumNeutralStacks", "mix_neutralStackSpread",
    "mix_neutralStackScale", "mix_neutralStackScaleForHuman", "mix_neutralsAggressionModifier",
    "mix_neutralsNeverEscape", "mix_generateMonstersByFactions", "mix_allowAlliedFactions",
    "mix_moveNeutralsToFactions", "mix_minRelativeMonLevel", "mix_maxRelativeMonLevel",
    "mixconf_displayExactStackQuantities", "mixconf_showRegularViewDialog"), range(18, 33)))
REWARD, SIZES, PROMOTE, REDOUBLE, NEXT_GUARDS, NEXT_NEUTRALS, RISING, RISE, GROWING, FILE = 5, 6, 7, 8, 9, 10, 11, 12, 13, 15


def variables(values):
    """What the script would call the options of the port."""
    found = {name: (values[word] >> bit & (1 << width)-1)+more for name, (word, bit, width, more) in BITS.items()}
    found |= {name: values[at] for name, at in {**PLACES, **MIX}.items()}
    ai, guards, neutrals = values[:3]
    found["Dif_Mod_Battle_Experience_Pct"] = 10*(guards >> 21 & 31)
    found["Stack_Size_Enable"] = int(neutrals & 7 > 0 and not neutrals >> 21 & 1)
    # Day 0 for the pay stands for the first.
    found["AIPayday"] = max(1, (ai >> 11 & 511) + 512*(ai >> 29 & 1))
    return found


class Windows(Erm):
    def message(self, text, popup):
        self.world.boxes.append(("popup" if popup else "message", text))


class Player(Facts):
    """Somebody at the windows: every click goes to the script and to the port."""
    def __init__(self, vm, erm, rng):
        super().__init__(0)
        self.vm, self.erm, self.rng = vm, erm, rng
        # The file, the options of WoG, what each window of the script shows, and the options of the port.
        self.ini, self.options, self.items, self.values = {}, {49: 1}, {number: {} for number in WINDOWS}, [0]*96
        # The windows of the port that are open, and an event that it has not got yet.
        self.panes, self.waiting = [], None
        self.numbers, self.ranges, self.boxes, self.looks, self.closed = [], [], [], 0, False

    def random(self, low, high):
        number = self.rng.randint(low, high)
        self.numbers.append(number-low)
        self.ranges.append((0, high-low))
        return number

    # What the script asks.

    def function(self, erm, name, params):
        if name in ("ReadIniInts", "WriteIniInts"):
            path, section, *rest = (one if isinstance(one, Ref) else erm.value(one) for one in params)
            if name == "ReadIniInts":
                for key, target, missing in zip(rest[::3], rest[1::3], rest[2::3]):
                    target.set(self.ini.get((section, key), missing))
            else:
                self.ini.update(((section, key), value) for key, value in zip(rest[::2], rest[1::2]))
        elif name == "diff_ConfigureEnhancedHench":
            self.visit(168)
        else:
            assert name in ("SaveIni", "H3Quests_RefreshData"), name

    def UN(self, erm, params, op, args):
        if op == "P" and isinstance(args[1], Ref):
            args[1].set(self.options.get(args[0], 0))
        elif op == "P":
            self.options[args[0]] = args[1]
        elif op == "U":
            # The monsters of the map are counted for a change that happens once.
            assert (erm.value(args[0]), erm.value(args[1])) == (54, -1)
            self.looks += 1
            args[2].set(0)
        elif op == "J":
            args[1].set(1)
        else:
            assert op == "R"

    def SN(self, erm, params, op, args):
        if op == "T" and args[0] == "Diff_Mod.additionals options1":
            return    # Line 1384: this text does not exist and is not used.
        super().SN(erm, params, op, args)

    def CM(self, erm, params, op, args):
        # The right click on the system options.
        args[0].set({"F": 512, "I": 10, "S": 0}[op])

    def MA(self, erm, params, op, args):
        assert op == "F"
        args[1].set(78845)

    def enter(self, words, title):
        line = self.rng.choice(("", " ", "0", "1", "7", "15", "16", "99", "100", "250", "999", "1000", "-4", "x", "20 days"))
        self.boxes.append(("line", words, title, line))
        return line

    def DL(self, erm, params, op, args):
        if params == [0] or params == [364]:
            # Line 288 calls Options_value without a window, and 364 belongs to the mod Legacy of the Silence.
            return
        if op == "C":
            self.closed = True
        elif op == "S":
            self.visit(params[0])
        elif op == "H":
            text = args[1] if isinstance(args[1], str) else erm.read("z", args[1], erm.frame)
            self.items[params[0]][args[0], "hint"] = drawn(text)
        elif op == "A":
            item, command, value = args[:3]
            assert command in (3, 4), command
            if command == 3 and not isinstance(value, str):
                value = erm.read("z", value, erm.frame)
            self.items[params[0]][item, "frame" if command == 4 else "text"] = drawn(value) if command == 3 else value
        else:
            assert op == "N", op
            self.items[params[0]] = {}

    # What the player does.

    def send(self, pane, *event, **fields):
        """One event for the port, with the numbers that the script has drawn since the last one."""
        with self.vm.draws(*self.numbers, above=True) as drawings:
            pane.values = self.values
            if self.waiting:
                self.panes[-1].values, waiting, self.waiting = self.values, self.waiting, None
                self.panes[-1].do(*waiting)
                self.values = pane.values = self.panes[-1].values
            if event:
                pane.do(*event, **fields)
        assert [(0, high-low) for low, high in drawings] == self.ranges, (event, drawings, self.ranges)
        # Every number of the windows is drawn with T.
        assert self.vm.apart == list(range(len(drawings)))
        self.numbers, self.ranges, self.values = [], [], pane.values

    def visit(self, number):
        """A window stands open until the player closes it."""
        kind = WINDOWS[number]
        parent = self.panes[-1] if self.panes else None
        if number == 168:
            self.send(parent)
        else:
            pane = Pane(self.vm, kind)
            self.send(pane, "open")
            if parent:
                # The windows 44 and 45 play a note when they open.
                parent.sound = parent.sound or pane.sound
        assert not parent or (parent.kind, parent.next) == ("window", kind), (parent.kind, parent.next)
        if number == 168:
            return
        self.panes.append(pane)
        self.same(number)
        for turn in range(self.rng.randint(1, 40)):
            item = self.rng.choice((OK, CANCEL)) if self.rng.random() < 0.05 else self.rng.choice(ITEMS[number])
            if number == 13 and self.rng.random() < 0.5:
                item = self.rng.choice((1, 2))
            for action in (("right", ) if self.rng.random() < 0.3 else ("press", "release")):
                self.act(number, action, item)
            if self.closed:
                break
        else:
            self.act(number, "press", OK)
            self.act(number, "release", OK)
        assert self.closed
        self.closed = False
        self.panes.pop()

    def act(self, number, action, item):
        erm, pane, outer = self.erm, self.panes[-1], (self.boxes, self.log)
        self.boxes, self.log, self.waiting = [], [], (action, item)
        what = number, action, item
        aggression = self.values[MIX["mix_neutralsAggressionModifier"]]
        event = number, item, {"press": 12, "release": 13, "right": 14}[action]
        # A trigger puts v997 to v1000 back when it ends (Erm.pas 5740); the named variables stay.
        saved = [erm.v.get(i) for i in range(998, 1001)]
        for key in ("DL", ), ("FU", "OnCustomDialogEvent"):
            for name, value in zip(("dlg_id", "mouse_item", "mouse_action"), event):
                erm.write("i", name, value, None)
            erm.v[998], erm.v[999], erm.v[1000] = event
            erm.trigger(*key)
        erm.v[998], erm.v[999], erm.v[1000] = saved
        # Treat both names for the same day-one grant as aliases. On OK
        # run the same save function that the neutral window calls.
        if what == (45, "press", 51):
            erm.write("i", "Dif_Mod_AI_Start_Army", erm.read("i", "AI_Compensation", None), None)
        elif what == (44, "release", 101):
            erm.write("i", "AI_Compensation", erm.read("i", "Dif_Mod_AI_Start_Army", None), None)
        elif what == (45, "release", OK):
            erm.call("difm_SaveOptionsToIni")
        # The disabled XP and bonus arrows no longer replace the reward
        # hint with a zero chance (line 5366).
        if (number == 44 and action == "release" and item in (94, 96, 97, 99)
                and not erm.read("i", "Battle_Reward_Active", None)):
            self.items[44][5, "hint"] = self.items[44][39, "text"]
        opened, sounds = not self.waiting, bool(pane.sound)
        self.send(pane, *(["answer"] if opened else []))
        if what == (47, "press", 19) and aggression < 0:
            # Line 1906 only clears positive values. Assert the two distinct
            # outcomes before continuing the comparison from zero.
            key = "mix_neutralsAggressionModifier"
            assert erm.read("i", key, None) == aggression and self.values[MIX[key]] == 0
            erm.write("i", key, 0, None)
            erm.call("Mixed_Neutrals_checkboxes")
        sounds = opened and sounds or bool(pane.sound)
        for kind, *texts in self.boxes:
            assert pane.kind == kind and pane.box.text == drawn(texts[0]), (what, pane.kind, pane.box.text, texts)
            if kind == "line":
                assert pane.box.title == drawn(texts[1])
                self.send(pane, "answer", line=texts[2].encode(), reply=5)
            elif kind == "message":
                self.send(pane, "answer", reply=5)
            else:
                pane.kind = "none"
        assert pane.kind == "none", (what, pane.kind, pane.box.text)
        assert bool(sounds) == any(entry[0] == "sound" for entry in self.log), (what, "sound", sounds)
        assert self.closed == (pane.close != "stay"), (what, pane.close)
        self.boxes, self.log = outer
        if number == 44 and action == "release" and item in (94, 96, 97, 99):
            assert self.values[REWARD] == erm.read("i", "Battle_Reward", None), what
        self.same(number)

    def same(self, number):
        """Both windows show the same, and the options are the same."""
        self.agree()
        there = {*ITEMS[number], 106, OK, CANCEL}
        mine = {key: value for key, value in self.panes[-1].items.items() if key[1] in ("text", "frame", "hint")}
        theirs = {key: value for key, value in self.items[number].items() if key[0] in there}
        if number == 44:
            # Lines 143 and 685 use Battle Commander in the reward control.
            for key in ((5, "hint"), (106, "text")):
                if theirs.get(key) == theirs[38, "text"]:
                    theirs[key] = theirs[39, "text"]
        elif number == 45 and theirs.get((7, "frame")) == 1:
            # The Normal portrait is selected. Use the actual tier-four
            # and tier-five grant, independently checked in difficulty_turns.
            assert (theirs[34, "text"], theirs[35, "text"]) == (b"1", b"0")
            theirs[34, "text"], theirs[35, "text"] = b"2", b"1"
        wrong = {key: (mine.get(key), theirs.get(key)) for key in {*mine, *theirs} if mine.get(key) != theirs.get(key)}
        assert not wrong, (number, wrong)

    def agree(self):
        values = self.values
        for name, value in variables(values).items():
            original = self.erm.read("i", name, None)
            assert value == (max(1, original) if name == "AIPayday" else original), (name, value, original)
        if self.erm.read("i", "Battle_Reward_Active", None):
            reward = self.erm.read("i", "Battle_Reward", None)
            assert values[REWARD] == reward, (values[REWARD], reward, values[:3])


def computer_options(vm, ref):
    """Both child dialogs share the last accepted options."""
    def reopen(source, kind):
        pane = Pane(vm, kind)
        pane.values = source.values[:]
        return pane.do("open")

    def bonus(pane):
        event = records["Turn"](phase=1, player=0, day=1)
        event.options.day = 1
        event.options.ai, event.options.guards, event.options.neutrals = pane.values[:3]
        plan = vm.send_one("difficulty_ai", "Turn", event).actors
        extra, recruits = 0, [0, 0, 0]
        for row in plan.passes[:plan.count]:
            actor = records["TurnActor"](options=event.options, token=row.token, player=5,
                                         subject=int(row.towns))
            if row.towns:
                actor.town.dwelling[:3] = [True] * 3
                recruits = list(vm.send_one("difficulty_ai", "TurnActor", actor).troops[:3])
            elif row.token == 2:
                actor.army[0].count = 1
                extra = vm.send_one("difficulty_ai", "TurnActor", actor).troops[0]
        return extra, recruits

    # In a previous save only the cosmetic box was on. The old flag by
    # itself must not give an army. Setting either control affects both.
    main = Pane(vm, "difficulty")
    main.values[NEUTRALS] = (1 << 22) + 1
    main.do("open")
    computer = reopen(main, "computer")
    assert computer[51, "frame"] == 0 and bonus(computer) == (0, [0, 0, 0])
    assert computer.do("press", 51).do("release", OK).close == "accept"
    guards = reopen(computer, "guards")
    assert guards[101, "frame"] == 1 and bonus(guards) == (30, [45, 35, 26])
    assert guards.do("release", 101).do("release", CANCEL).close == "cancel"
    assert reopen(guards, "computer")[51, "frame"] == 1
    guards = reopen(guards, "guards").do("release", 101).do("release", OK)
    computer = reopen(guards, "computer")
    assert computer[51, "frame"] == 0 and bonus(computer) == (0, [0, 0, 0])

    # The line dialog returns -1 on cancel, including any text left in
    # the field. A submitted invalid number still gets the warning.
    for pay, rise, expected, next_day in (
            (b"7", None, 7, 0), (False, False, 15, 100),
            (b"", b"1000", 15, 100), (b"700", b"701", 700, 701),
            (b"150", False, 150, 150), (b"150", b"14", 150, 150)):
        computer = reopen(main, "computer").do("press", 2)
        if rise is not None:
            computer.do("press", 54)
        computer.do("release", OK)
        for index, value in enumerate((pay, rise), 1):
            if value is None:
                break
            assert computer.kind == "line" and computer.box.cancel
            if value is False:
                computer.do("answer", line=b"23", reply=-1)
            else:
                computer.do("answer", line=value, reply=5)
                if value in (b"", b"1000", b"14"):
                    warning = (ref.say("Diff_Mod.Progressive_Day_Adjusted", day=150) if value == b"14"
                               else ref.say(f"Diff_Mod.Out_Range_{index}"))
                    assert computer.kind == "message" and computer.box.text == drawn(warning.decode("cp1252"))
                    computer.do("answer", reply=5)
        assert computer.close == "accept" and computer.kind == "none"
        guards = reopen(computer, "guards").do("release", CANCEL)
        again = reopen(guards, "computer")
        assert again[7, "frame"] == 1 and again[54, "frame"] == int(rise is not None)
        assert variables(again.values)["AIPayday"] == expected and again.values[RISE] == next_day
        again.do("press", 3).do("release", CANCEL)
        parent = Pane(vm, "difficulty")
        parent.values = again.values[:]
        parent.do("release", OK)
        for word in (parent.values[AI], parent.values[FILE]):
            assert word & 7 == 2
            assert (word >> 11 & 511) + 512 * (word >> 29 & 1) == expected
            assert (word >> 20 & 511) + 512 * (word >> 30 & 1) == next_day


def difficulty_windows(vm, ref, rng, cases):
    """Right clicks on the system options, day after day, and what the player does in the windows."""
    erm = Windows(ref.root)
    for name in (SCRIPT, "difm - era 3.erm", "enhanced henchmen config.erm"):
        erm.load(name, FOLDER)
    erm.triggers.pop(("FU", "diff_ConfigureEnhancedHench"))
    # The options of a new game: "difm - era 3.erm" with an empty file, and "mix - main.erm", lines 39 to 58.
    # Mixed armies are on, as the launcher has them.
    start = dict(mix_stackCountPreset=4, mix_minNumNeutralStacks=2, mix_maxNumNeutralStacks=4, mix_neutralStackSpread=4,
                 mix_neutralStackScale=100, mix_neutralStackScaleForHuman=100, mix_generateMonstersByFactions=1,
                 mix_allowAlliedFactions=1, mix_moveNeutralsToFactions=1, mix_minRelativeMonLevel=-1,
                 mix_maxRelativeMonLevel=1, mix_on=1, enhanced_henchmen_on=1, difm_mapDifficulty=-1, difm_progressiveBase=-1)
    launcher = 1 << 3 | 1 << 7, 1 << 13 | 10 << 21, 0
    profile = [f"difficulty_{name} {value}" for name, value in zip(("ai", "guards", "neutrals"), launcher)]
    with vm.profile(*profile, "mixed_neutrals 4", "wog_henchmen", "enhanced_henchmen", "difficulty_henchmen"):
        computer_options(vm, ref)
        # Reward changes keep their own control's name while disabled.
        main = Pane(vm, "difficulty")
        main.values[GUARDS] = 10 << 21
        main.do("open")
        guards = Pane(vm, "guards")
        guards.values = main.values[:]
        reward = ref.say("Diff_Mod.Option_14")
        assert guards.do("open")[5, "hint"] == reward == guards[39, "text"] != guards[38, "text"]
        # Line 5366 updates the cached weight even while the control is
        # off. Pressing the box exposes that weight before its release.
        for item, points in ((94, 4), (96, 3), (99, 6), (97, 3)):
            assert guards.do("release", item)[5, "hint"] == reward
            assert guards.values[REWARD] == points
        assert guards.do("press", 19).values[REWARD] == 3
        guards.do("release", 19)
        assert guards[106, "text"] == guards[5, "hint"] != reward
        for item in (94, 96, 99, 97):
            old = guards[5, "hint"]
            guards.do("release", item)
            assert guards[106, "text"] == guards[5, "hint"] != old
        # The three neutral presets only score selected options. With the
        # draws below, the extras are none, a random hero, then a random
        # hero, a Battle Commander and Karmic Battles. No flat x2 bonus.
        for button, rolls, points in ((1, (15, 15), 9), (2, (0, 0, 0), 22), (3, (2, 2, 2), 42)):
            with vm.draws(*rolls):
                guards.do("press", button).do("release", button)
            assert guards.values[REWARD] == points
            assert guards[5, "hint"] == drawn(ref.say("Diff_Mod.Reward_Chance", Y1=points).decode("cp1252"))
        guards.do("press", 19).do("release", 19)
        assert guards[106, "text"] == guards[5, "hint"] == reward
        for _ in range(max(1, cases//32)):
            erm.reset()
            player = erm.world = Player(vm, erm, rng)
            erm.random = player.random
            player.values[PLACES["Dif_Mod_Neutral_Face"]], player.values[FILE] = 5, -1
            for name, value in start.items():
                erm.write("i", name, value, None)
            player.ini["main", "mix_enabled"] = 1
            erm.call("difm_LoadOptionsFromIni")
            words, kept, last = [-1]*3, [-1]*3, 1
            erm.write("i", "Option_Timer", 1, None)
            for visit in range(4):
                e = records["DifficultyStore"](loading=visit > 0, stored=visit > 0, words=tuple(kept), launcher=launcher)
                e.options.ai, e.options.guards, e.options.neutrals = words
                # What the save and the file keep (era_difficulty.cpp chooseOptions).
                known = player.values
                player.values = [0]*96
                for at in (3, 4, REWARD, FILE, 16, *range(18, 42)):
                    player.values[at] = known[at]
                player.values[:3] = vm.send("DifficultyStore", e).words
                if day(vm, erm, player, rng, last):
                    last, words = erm.day, player.values[:3]
                    kept = [player.values[FILE], *words[1:]]


def day(vm, erm, player, rng, last):
    """The right click on one day. Returns whether the windows opened."""
    erm.day = rng.choice((last, last+1, last+30))
    e = records["DifficultyMenu"](locked=erm.day == last)
    e.options.day, e.options.ai, e.options.guards, e.options.neutrals = erm.day, *player.values[:3]
    asked = vm.send("DifficultyMenu", e).text
    player.boxes, player.log, player.answers, player.looks = [], [], [True], 0
    erm.trigger("CM")
    if e.locked:
        assert [("message", asked)] == [(kind, drawn(text)) for kind, text in player.boxes]
        return False
    (_, question), *_, (_, told) = player.log
    assert asked == drawn(question)
    v = player.values
    e = records["DifficultyMenu"](note=1)
    e.options.day, e.options.ai, e.options.guards, e.options.neutrals = erm.day, *v[:3]
    mine = vm.send("DifficultyMenu", e).text
    assert mine == drawn(told), (mine, told)
    # Lines 2257 to 2282: these three happen at once and then switch themselves off.
    assert player.looks == v[SIZES]+v[PROMOTE]+v[REDOUBLE]
    player.values = [v[AI], v[NEXT_GUARDS], v[NEXT_NEUTRALS], *v[3:]]
    player.agree()
    # Without the tick the script remembers the day. It asks again before it uses it (line 1403).
    assert not v[RISING] or v[RISE] == erm.read("i", "Difficulty_day", None)
    # Lines 2219 to 2229 switch options of WoG on, for the rest of the map.
    on = [player.options.get(option, 0) for option in (235, 231, 38, 72)]
    assert on == [v[NEXT_NEUTRALS] >> bit & 1 for bit in range(23, 27)] and v[GROWING] == on[0], (v[:16], player.options)
    return True
