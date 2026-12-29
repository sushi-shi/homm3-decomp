"""Run the original ERM scripts against a world the test supplies.

The scripts of the release are data. This reads the part of the language the
visit scripts use and stops at anything it does not know, so a script is never
half executed. A test compares the messages, draws and changes with the port.

    erm = Erm(reference_root)
    erm.load("48 wog - adventure cave.erm")
    erm.world, erm.random = world, rng.randint
    erm.trigger("OB", 63, 57)

"world" answers every command the interpreter has no meaning for:

    world.HE(erm, params, op, args)    params and args are values or Ref
"""
import functools
import operator
import re
import struct

import texts

CONSTS = "Era Erm Framework/Data/s/lib/9999 era - consts.erm"
SCRIPTS = "WoG Scripts/Data/s"
QUICK = "fghijklmnopqrst"
PLACE = re.compile(r"%(%|T\([^()]*(?:\([^()]*\))?[^()]*\)|V[f-t]|[VWXYZvwxyz](?:-?\d+|[f-t](?!\w)|[vwxy]\d+)|\([^()]*\)|i\^[^^]*\^|[isS]\(\w+\)|[f-t](?!\w))")
COMPARE = {"=": operator.eq, "<>": operator.ne, "><": operator.ne, "<": operator.lt, ">": operator.gt,
           "<=": operator.le, "=<": operator.le, ">=": operator.ge, "=>": operator.ge}


class Exit(Exception):
    pass


class Ref:
    """The target of "?variable". "of" is its value before the command."""
    def __init__(self, erm, kind, index, frame=None):
        self.erm, self.kind, self.index, self.frame = erm, kind, index, frame

    @property
    def of(self):
        return self.erm.read(self.kind, self.index, self.frame)

    def set(self, value):
        self.erm.write(self.kind, self.index, value, self.frame)


class Delta(int):
    """An argument with the modifier d."""


class Frame:
    def __init__(self, params=(), loop=0):
        self.x = {i + 1: value for i, value in enumerate(params)}
        self.given = len(params)
        self.y, self.z, self.e, self.names = {}, {}, {}, {}
        # x16 is the counter of !!DO, or an ordinary parameter of !!FU.
        self.x.setdefault(16, loop)


def split(text):
    """Commands with their line numbers. Everything between them is a comment."""
    out, pos, line, counted = [], 0, 1, 0
    head = re.compile(r"!([!?$#])(?=[A-Za-z]{2})")
    while (found := head.search(text, pos)):
        line_start = text.rfind("\n", 0, found.start()) + 1
        if text[line_start:line_start + 2] in ("**", "//") or found.start() and text[found.start() - 1] == "*":
            pos = found.end()
            continue
        end, quoted = found.end(), False
        while text[end] != ";" or quoted:
            quoted ^= text[end] == "^"
            end += 1
        line += text.count("\n", counted, found.start())
        counted = found.start()
        out.append((found.group(1), text[found.end():end].strip(), line))
        pos = end + 1
    return out


@functools.cache
def pieces(command):
    """The receiver of a command, what stands before its conditions, the conditions, and what follows the colon."""
    rest, quoted = command[2:], False
    cut = len(rest)
    for i, ch in enumerate(rest):
        quoted ^= ch == "^"
        if not quoted and ch == ":" and not re.search(r"\([^()]*$", rest[:i]):
            cut = i
            break
    head, quoted = rest[:cut], False
    for i, ch in enumerate(head):
        quoted ^= ch == "^"
        if not quoted and ch in "&|":
            return command[:2], head[:i], head[i:], rest[cut + 1:]
    return command[:2], head, "", rest[cut + 1:]


class Erm:
    def __init__(self, reference):
        self.root = reference / "Mods"
        self.language = texts.language(reference)
        self.consts, self.strings, self.triggers, self.declared = {}, {}, {}, {}
        self.world, self.random = None, None
        self.reset()
        self.constants((self.root / CONSTS).read_bytes().decode("latin1"))

    def reset(self):
        self.v, self.w, self.zs, self.assoc, self.flags = {}, {}, {}, {}, {}
        self.quick = dict.fromkeys(QUICK, 0)
        # A function shares y-1 to y-100 with its caller.
        self.shared = {}
        self.by_name = False
        self.hero, self.day = 0, 1

    def constants(self, text):
        for name, value in re.findall(r"!#DC\((\w+)\)\s*=\s*([^;]+);", text):
            value = value.strip()
            if value.startswith("^"):
                self.consts[name] = value.strip("^")
                continue
            total, sign = 0, 1
            for op, item in re.findall(r"([-+*])?\s*\(?(\w+)\)?", value):
                item = self.consts[item] if item in self.consts else int(item, 0) if item[0].isdigit() else None
                if item is None:
                    break
                total = total * item if op == "*" else total - item if op == "-" else total + item
            else:
                self.consts[name] = total

    def load(self, name, folder=SCRIPTS):
        path = self.root / folder / name
        ert = path.with_suffix(".ert")
        if ert.exists():
            self.strings.update(texts.strings(ert))
        text = path.read_bytes().decode("latin1")
        self.constants(text)
        body = None
        # "[:name]" is a place that SN:G goes to, here a command that does nothing.
        labels = [(text.count("\n", 0, one.start(1))+1, one[1]) for one in re.finditer(r"(?m)^[ \t]*(\[:\w+\])", text)]
        for kind, command, line in split(text):
            while labels and labels[0][0] < line:
                place, label = labels.pop(0)
                if body is not None:
                    body.append((label, place))
            # The keys of triggers that run after an event start with "$": ("$OB", 51).
            if kind in "?$":
                head, conditions = re.match(r"([^&|]*)(.*)", command, re.S).groups()
                head = head.strip()
                body = []
                receiver, *params = self.key(head)
                key = (kind.strip("?") + receiver, *params)
                self.triggers.setdefault(key, []).append((conditions, body, f"{name}:{line}"))
            elif kind == "!" and body is not None or kind == "#" and command[:2] in ("VA",) and body is not None:
                body.append((command, line))

    def key(self, head):
        params = [self.constant(item) for item in head[2:].strip().split("/")] if head[2:].strip() else []
        return (head[:2].upper(), *params)

    def constant(self, item):
        item = item.strip().strip("()")
        return self.consts[item] if item in self.consts else int(item) if re.fullmatch(r"-?\d+", item) else item

    # Variables ---------------------------------------------------------------

    def read(self, kind, index, frame):
        if kind == "v":
            return self.v.get(index, 0)
        if kind == "w":
            return self.w.get((self.hero, index), 0)
        if kind == "z":
            if isinstance(index, str):
                # A parameter that names a text: the caller has given the text.
                return index
            if index > 1000 or index in self.strings and index not in self.zs:
                return self.strings[index]
            return (frame.z if index < 0 else self.zs).get(index, "")
        if kind == "y" and index < 0:
            return self.shared.get(index, 0)
        if kind in "xy":
            return getattr(frame, kind).get(index, 0)
        if kind == "e":
            return frame.e.get(index, 0.0)
        if kind == "quick":
            return self.quick[index]
        if kind == "@":
            return index
        return self.assoc.get((kind, index), "" if kind == "s" else 0)

    def write(self, kind, index, value, frame):
        if kind in ("v", "x", "y", "w", "quick", "i"):
            value = (int(value) + 2**31) % 2**32 - 2**31 if not isinstance(value, str) else value
        if kind == "v":
            self.v[index] = value
        elif kind == "w":
            self.w[self.hero, index] = value
        elif kind == "z":
            (frame.z if index < 0 else self.zs)[index] = value
        elif kind == "y" and index < 0:
            self.shared[index] = value
        elif kind in "xy":
            getattr(frame, kind)[index] = value
        elif kind == "quick":
            self.quick[index] = value
        elif kind == "e":
            frame.e[index] = struct.unpack("f", struct.pack("f", value))[0]
        else:
            self.assoc[kind, index] = value

    def named(self, name, frame):
        """(name), (name:y), (name[8]:y), (name[index]) or (@name), the number of its place, as kind and index."""
        if name.startswith("@"):
            return "@", self.named(name[1:], frame)[1]
        found = re.fullmatch(r"(\w+)(?:\[(.*)\])?(?::([xyzvwei]))?", name.strip())
        if not found:
            raise SyntaxError(f"name {name!r}")
        base, size, kind = found.groups()
        if kind:
            count = int(self.constant(size)) if size else 1
            if base not in frame.names:
                # Numbers from the first on, whether the trigger uses them by hand as well or not (Erm.pas 2037, 2140).
                first = sum((n for k, _, n in frame.names.values() if k == kind), 2 if kind == "e" else 1)
                if kind == "z":
                    first = 1 - first - count
                frame.names[base] = (kind, first, count)
            kind, first, _ = frame.names[base]
            return kind, first
        if base not in frame.names:
            raise KeyError(base)
        kind, first, _ = frame.names[base]
        if size is not None:
            at = (int(size) if size.lstrip("-").isdigit() else self.read(*self.named(size, frame), frame)
                  if size in frame.names else self.value(*self.operand(size, 0, frame)[:1]))
            first += at
        return kind, first

    # Operands ----------------------------------------------------------------

    def operand(self, s, pos, frame):
        """One operand at s[pos]. Returns a value, a string or a Ref and the end."""
        while pos < len(s) and s[pos].isspace():
            pos += 1
        ch = s[pos] if pos < len(s) else ""
        if ch == "?":
            target, end = self.place(s, pos + 1, frame)
            return target, end
        if ch == "d" and re.match(r"d(?=[-+]?[\d(vwxyi])", s[pos:]):
            value, end = self.operand(s, pos + 1, frame)
            return Delta(self.value(value)), end
        if ch == "d" and re.match(r"d(?=/|\s|$)", s[pos:]):
            return Delta(0), pos + 1
        if ch == "-" and not re.match(r"-\d", s[pos:]):
            value, end = self.operand(s, pos + 1, frame)
            return -self.value(value), end
        found = re.compile(r"[-+]?\d+").match(s, pos)
        if found:
            return int(found.group()), found.end()
        if ch == "^":
            end = s.index("^", pos + 1)
            return self.fill(s[pos + 1:end], frame), end + 1
        if ch == "@":
            target, end = self.place(s, pos + 1, frame)
            return target.index, end
        if ch == "c" and re.match(r"c0?(?!\w)", s[pos:]):
            return self.day, pos + (2 if s[pos + 1:pos + 2] == "0" else 1)
        if ch == "(":
            end = s.index(")", pos)
            name = s[pos + 1:end].strip()
            if name in self.consts:
                return self.consts[name], end + 1
            if name.endswith("[SIZE]"):
                return frame.names[name[:-6]][2], end + 1
        target, end = self.place(s, pos, frame)
        if self.by_name:
            return target, end
        value = target.of
        # A z variable is passed by its number and read where it is shown.
        return (Text(value) if target.kind in "zs" else value), end

    def place(self, s, pos, frame):
        ch = s[pos]
        if ch == "(":
            end = s.index(")", pos)
            # An index can hold brackets with a name: (skills[i]).
            kind, index = self.named(s[pos + 1:end], frame)
            return Ref(self, kind, index, frame), end + 1
        if ch in "is" and s[pos + 1:pos + 2] == "^":
            end = s.index("^", pos + 2)
            return Ref(self, ch, self.fill(s[pos + 2:end], frame)), end + 1
        if ch == "e" and re.match(r"\d", s[pos + 1:]):
            index, end = self.operand(s, pos + 1, frame)
            return Ref(self, ch, index, frame), end
        if ch in "vwxyz" and re.match(r"[-+]?\d|[vwxyzc(]|[%s]" % QUICK, s[pos + 1:]):
            index, end = self.operand(s, pos + 1, frame)
            return Ref(self, ch, self.value(index), frame), end
        if ch in QUICK:
            return Ref(self, "quick", ch), pos + 1
        raise SyntaxError(f"variable at {s[pos:pos + 20]!r}")

    @staticmethod
    def value(item):
        return item.of if isinstance(item, Ref) else item

    def fill(self, text, frame):
        """%Z326, %Y3, %zj, %(name), %i^name^ or %i(name), and %T(key) in a text (Erm.pas 4719)."""
        def one(match):
            token = match.group(1)
            if token == "%":
                return "%"
            if token.startswith("T("):
                return self.fill(self.language[token[2:-1]], frame)
            if re.fullmatch("V[f-t]", token):
                # The old way to write a quick variable.
                ref, _ = self.place(token[1], 0, frame)
            elif token[0] in "VWXYZvwxyz":
                ref, _ = self.place(token[0].lower() + token[1:], 0, frame)
            elif token[0] == "(":
                name = token[1:-1]
                if name in self.consts:
                    return str(self.consts[name])
                ref, _ = self.place(token, 0, frame)
            elif token[1:2] == "(":
                ref = Ref(self, token[0].lower(), token[2:-1])
            else:
                ref, _ = self.place(token, 0, frame)
            value = ref.of
            return self.fill(value, frame) if isinstance(value, str) else str(value)
        return PLACE.sub(one, text)

    # Running -----------------------------------------------------------------

    def conditions(self, text, frame):
        """&a/b joins with and, |a/b with or. "&a/b|c/d" holds when a and b do, or one of c and d (Erm.pas 9040)."""
        text = text.strip()
        if not text:
            return True
        results, pos = [], 1
        if text[0] not in "&|":
            raise SyntaxError(f"condition {text!r}")
        groups = [(text[0], results)]
        while pos < len(text):
            bare = re.compile(r"\s*(-?\d+)\s*(?=[/|]|$)").match(text, pos)
            if bare:
                # A bare number is a flag, with a minus for "not set".
                number = int(bare.group(1))
                results.append(bool(self.flag(abs(number))) == (number > 0))
                pos = bare.end()
            else:
                left, pos = self.operand(text, pos, frame)
                found = re.compile(r"\s*(<>|><|>=|<=|=>|=<|=|<|>)").match(text, pos)
                if found:
                    right, pos = self.operand(text, found.end(), frame)
                    results.append(COMPARE[found.group(1)](self.value(left), self.value(right)))
                else:
                    results.append(bool(self.value(left)))
            rest = text[pos:].lstrip()
            pos = len(text) - len(rest)
            if rest[:1] == "/":
                pos += 1
            elif rest[:1] == "|" and len(groups) == 1 and text[0] == "&":
                results = []
                groups.append(("|", results))
                pos += 1
            elif rest:
                raise SyntaxError(f"condition {text!r}")
        return any(all(some) if mode == "&" else any(some) for mode, some in groups)

    def flag(self, number):
        return self.world.human if number in (999, 1000) else self.flags.get(number, False)

    def trigger(self, *key):
        for conditions, body, where in self.triggers.get(key, ()):
            self.run(body, Frame(), conditions, where)

    def at(self, line, given=()):
        """Run the trigger in this line, and no other for the same event."""
        (conditions, body, where), = [one for some in self.triggers.values() for one in some
                                      if one[2].endswith(f":{line}")]
        self.run(body, Frame(given), conditions, where)

    def part(self, first, last, y=(), z=()):
        """Run only these lines of a long trigger, with values for its variables."""
        (body, where), = [(body, where) for some in self.triggers.values() for _, body, where in some
                          if body and body[0][1] <= first <= body[-1][1]]
        frame = Frame()
        frame.y.update(y)
        frame.z.update(z)
        try:
            self.block([one for one in body if first <= one[1] <= last], 0,
                       sum(first <= one[1] <= last for one in body), frame, where)
        except Exit:
            pass

    def call(self, name, params=(), loop=0):
        name = self.constant(str(name))
        bodies = self.triggers.get(("FU", name))
        if bodies is None:
            self.world.function(self, name, params)
            return loop
        given = [self.value(item) for item in params]
        frame = None
        for conditions, body, where in bodies:
            frame = Frame(given, loop)
            # f to t belong to one trigger: they are saved and come back (Erm.pas).
            quick = dict(self.quick)
            self.run(body, frame, conditions, where)
            self.quick = quick
        for i, item in enumerate(params):
            if isinstance(item, Ref):
                item.set(frame.x.get(i + 1, 0))
        # A function ends a loop by changing its counter.
        return frame.x[16]

    def run(self, body, frame, conditions, where):
        # A name counts for its whole trigger, also when its declaration is in a branch that never runs.
        if id(body) not in self.declared:
            self.declared[id(body)] = re.findall(r"\((\w+(?:\[\w+\])?:[xyzvwei])\)", "\n".join(line for line, _ in body))
        for name in self.declared[id(body)]:
            self.named(name, frame)
        if not self.conditions(conditions, frame):
            return
        try:
            self.block(body, 0, len(body), frame, where)
        except Exit:
            pass

    @staticmethod
    def end(body, at):
        """The matching "en" and the "el" branches of an if."""
        depth, branches = 0, []
        for i in range(at + 1, len(body)):
            word = body[i][0][:2].lower()
            if word in ("if", "re") and body[i][0][:2].islower():
                depth += 1
            elif word == "en" and body[i][0][:2].islower():
                if not depth:
                    return i, branches
                depth -= 1
            elif word == "el" and not depth:
                branches.append(i)
        # An if that nothing closes ends with its trigger (Erm.pas).
        return len(body), branches

    def block(self, body, at, stop, frame, where):
        while at < stop:
            command, line = body[at]
            word = command[:2]
            try:
                if word == "if":
                    end, branches = self.end(body, at)
                    starts = [at, *branches, end]
                    for start, following in zip(starts, starts[1:]):
                        if self.conditions(body[start][0][2:], frame):
                            result = self.block(body, start + 1, following, frame, where)
                            if result:
                                return result
                            break
                    at = end + 1
                    continue
                if word == "re":
                    end, _ = self.end(body, at)
                    self.loop(body, at, end, frame, where)
                    at = end + 1
                    continue
                if word == "[:":
                    at += 1
                    continue
                if (jump := re.match(r"SN(.*):G\[(\w+\])", command)):
                    if self.conditions(jump[1], frame):
                        # Only between commands that stand in no if and in no loop.
                        assert stop == len(body), command
                        at = [one for one, _ in body].index("[:" + jump[2])
                    else:
                        at += 1
                    continue
                if word in ("br", "co"):
                    if self.conditions(command[2:], frame):
                        return word
                    at += 1
                    continue
                self.command(command, frame)
            except Exit:
                raise
            except Exception as error:
                if not getattr(error, "located", False):
                    error.located = True
                    error.add_note(f"{where} line {line}: !!{command}")
                raise
            at += 1

    def loop(self, body, at, end, frame, where):
        head, conditions = re.match(r"re\s*([^&|]*)(.*)", body[at][0], re.S).groups()
        counter, pos = self.place(head, 0, frame)
        limits = []
        while head[pos:].strip():
            pos = head.index("/", pos) + 1
            item, pos = self.operand(head, pos, frame)
            limits.append(self.value(item))
        # start/end/step/addend, and the addend goes to the end.
        start, last, step, more = limits + [1, 0][len(limits) - 2:] if limits else (0, 2**31 - 1, 1, 0)
        last += more
        counter.set(start)
        while (counter.of <= last if step > 0 else counter.of >= last) and self.conditions(conditions, frame):
            if self.block(body, at + 1, end, frame, where) == "br":
                break
            counter.set(counter.of + step)

    def arguments(self, s, pos, frame):
        items = []
        while pos < len(s):
            if s[pos].isspace():
                break
            item, pos = self.operand(s, pos, frame)
            items.append(item)
            # A long command goes on in the next line with a stroke.
            following = re.compile(r"\s+(?=/)").match(s, pos)
            pos = following.end() if following else pos
            # A text follows its number without a stroke: 1^text^. The other way round there is ^gold^y20.
            if s[pos:pos + 1] == "/":
                pos = re.compile(r"/(?:\s*\n\s*)?").match(s, pos).end()
            elif s[pos:pos + 1] != "^" and not (s[pos - 1] == "^" and s[pos:pos + 1].isalnum()):
                break
        return items, pos

    def command(self, command, frame):
        self.frame = frame
        name, head, conditions, ops = pieces(command)
        if name == "VA":
            for item in re.findall(r"\(([^()]*)\)", command):
                self.named(item, frame)
            return
        if name == "SN" and re.match(r"\s*W", ops):
            if self.conditions(conditions, frame):
                # Several names can follow each other: W^a^/?y1 W^b^/?y2.
                pos, ops = 0, ops.strip()
                while pos < len(ops):
                    if ops[pos] != "W":
                        raise SyntaxError(command)
                    args, pos = self.arguments(ops, pos + 1, frame)
                    self.by_word(args)
                    pos += len(ops[pos:]) - len(ops[pos:].lstrip())
            return
        if name in ("FU", "DO"):
            target, _, tail = head.strip().partition("/")
            if not self.conditions(conditions, frame):
                return
            if name == "FU" and not target:
                if ops.strip() == "E":
                    raise Exit
                if ops.strip()[:1] == "A":
                    self.arguments(ops.strip(), 1, frame)[0][0].set(frame.given)
                    return
                raise SyntaxError(command)
            if target[:1] not in "(0123456789" or target.strip("()") in frame.names:
                target = self.value(self.operand(target, 0, frame)[0])
            limits, _ = self.arguments(tail, 0, frame)
            for call in re.split(r"\s+(?=P)", ops.strip()):
                if call[:1] != "P":
                    raise SyntaxError(command)
                params, _ = self.arguments(call, 1, frame)
                if name == "FU":
                    self.call(target, params)
                    continue
                start, last, step = map(self.value, limits)
                while start <= last:
                    start = self.call(target, params, start) + step
            return
        if name == "VR":
            target, _ = self.place(head.strip(), 0, frame)
            if self.conditions(conditions, frame):
                self.variable(target, ops, frame)
            return
        if conditions and not self.conditions(conditions, frame):
            return
        params, _ = self.arguments(head.strip(), 0, frame)
        pos = 0
        while pos < len(ops):
            if ops[pos].isspace():
                pos += 1
                continue
            op = ops[pos]
            # A search for the next object writes to its variables without "?".
            # And SN:K changes a letter of the text variable it is given.
            self.by_name = (name, op) in (("UN", "U"), ("SN", "K"))
            args, pos = self.arguments(ops, pos + 1, frame)
            self.by_name = False
            if name == "IF":
                self.dialog(op, args, frame)
            else:
                getattr(self.world, name)(self, params, op, args)

    def by_word(self, args):
        """SN:W^name^/value. The same variable is i^name^, or s^name^ for a text."""
        name, value = args
        if isinstance(value, Ref):
            value.set(self.read("s" if value.kind in "zs" else "i", name, None))
        elif isinstance(value, Delta):
            self.write("i", name, self.read("i", name, None) + value, None)
        else:
            self.write("s" if isinstance(value, str) else "i", name, value, None)

    def variable(self, target, ops, frame):
        pos = 0
        while pos < len(ops):
            if ops[pos].isspace():
                pos += 1
                continue
            op = ops[pos]
            pos += 1
            while op in "+-*:%&|" and ops[pos].isspace():
                pos += 1
            args, pos = self.arguments(ops, pos, frame)
            now, a = target.of, self.value(args[0]) if args else None
            if op == "C":
                for i, item in enumerate(args):
                    self.write(target.kind, target.index + i, self.value(item), frame)
                continue
            if op == "H":
                self.flags[a] = bool(now.strip())
                continue
            if target.kind == "z" and op == "S" and isinstance(a, int):
                a = self.strings[a]
            if op == "R" and len(args) == 3:
                value = a + self.random(self.value(args[1]), self.value(args[2]))
            else:
                value = {"S": lambda: a, "+": lambda: now + a, "-": lambda: now - a, "*": lambda: now * a,
                         ":": lambda: now / a if isinstance(a, float) or isinstance(now, float) else int(now / a), "%": lambda: now - int(now / a) * a,
                         "&": lambda: now & a, "|": lambda: now | a, "X": lambda: now ^ a,
                         "V": lambda: int((re.match(r"\s*[-+]?\d+", a) or "0")[0]), "Z": lambda: a,
                         "B": lambda: int(bool(now)), "R": lambda: now + self.random(0, a),
                         "T": lambda: now + self.random(0, a),
                         "F": lambda: min(max(now, a), self.value(args[1]))}[op]()
            target.set(value)

    def message(self, text, popup):
        self.world.log.append(("say", text, ()))

    def dialog(self, op, args, frame):
        def shown(item):
            # A number up to 1000 is that of a z variable, above it one of an .ert file.
            if not isinstance(item, str):
                item = self.read("z", item, frame) if isinstance(item, int) and item <= 1000 else self.strings[self.value(item)]
            return self.fill(item, frame)
        if op == "V":
            self.flags[self.value(args[0])] = bool(self.value(args[1]))
        elif op == "W":
            hero = self.value(args[0])
            self.hero = self.world.hero if hero == -1 else hero
        elif op == "M":
            # M^text^, M/z or M1/z. With a 4 the text is there as long as the right button is down.
            self.message(shown(args[-1]), len(args) == 3 and self.value(args[1]) == 4)
        elif op == "L":
            self.world.log.append(("chat", shown(args[-1])))
        elif op == "D":
            # D15/caption/title/lines: a window to type in, which E opens.
            self.form = args
        elif op == "E":
            above, title = (self.read("z", self.value(item), frame) for item in self.form[1:3])
            self.write("z", self.form[3], self.world.enter(above, title), frame)
        elif op == "Q":
            args = list(args)
            if len(args) == 2:
                self.flags[self.value(args[0])] = self.world.ask(shown(args[1]), ())
                return
            text = shown(args.pop())
            number, kind = self.value(args[0]), self.value(args.pop()) if len(args) % 2 == 0 else 2
            icons = tuple((self.value(args[i]), self.value(args[i + 1])) for i in range(1, len(args), 2))
            if kind == 1:
                self.world.log.append(("say", text, icons))
            elif kind == 7:
                self.flags[number] = self.world.choose(text, icons)
            else:
                self.flags[number] = self.world.ask(text, icons)
        else:
            raise SyntaxError(f"IF:{op}")


class Text(str):
    """The value of a z variable."""
