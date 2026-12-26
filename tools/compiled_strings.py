#!/usr/bin/env python3
"""compiled_strings - where a localized program has the game's messages.

    python3 tools/compiled_strings.py HEROES3.EXE LOCALIZED.EXE

Both programs are builds of the same source, so the code that uses a
message is in both, near the same neighbours:

    English program                  localized program
    push offset "Startup error"      push offset "..."
        ^ reference 004ee1c5             ^ reference 004ee2d5
    the references before and after it that name the same file or format in
    both programs lie the same distance away: 110h

For each message of locales/messages.def this finds the references to its
English text and the same places in the other program, and says how sure
that is:

    place     between two such neighbours at one distance, and the pointer
              there leads to a string: the same instruction
    context   the instructions around the reference are the same but for
              their addresses, and no other reference comes close
    table     the pointer is in a table of the data whose start the code
              names at the same place in both programs; the pointer lies as
              far from the start

              English code                localized code
              mov eax, [ecx*4+68270c]     mov eax, [ecx*4+683a7c]
              68270c: red, blue, tan      683a7c: the same three

    order     only the strings' order in the data: as many of them lie
              between the same two neighbours in both programs

A pair that rests on order alone is for a person to read, and so is one
whose code and order disagree (tools/language_pack.py). Neither program is
ever run.
"""
import bisect
import re
import struct
import sys


class Program:
    def __init__(self, path):
        self.data = open(path, 'rb').read()
        pe = struct.unpack_from('<I', self.data, 0x3c)[0]
        count = struct.unpack_from('<H', self.data, pe + 6)[0]
        optional = struct.unpack_from('<H', self.data, pe + 20)[0]
        base = struct.unpack_from('<I', self.data, pe + 24 + 28)[0]
        self.sections = {}
        for i in range(count):
            name, vsize, va, rsize, raw = struct.unpack_from(
                '<8sIIII', self.data, pe + 24 + optional + 40 * i)
            body = self.data[raw:raw + min(vsize, rsize)]
            self.sections[name.rstrip(b'\0').decode()] = (base + va, body)
        self.low = min(va for va, _ in self.sections.values())
        self.high = max(va + len(body) for va, body in self.sections.values())
        self.strings = {}
        for name in ('.rdata', '.data'):
            va, body = self.sections[name]
            for match in re.finditer(rb'[^\0]+', body):
                self.strings[va + match.start()] = match.group(0)
                # A string can follow a number whose last bytes are FF.
                last = match.group(0).rfind(b'\xff')
                if 0 <= last < len(match.group(0)) - 1:
                    self.strings[va + match.start() + last + 1] = match.group(0)[last + 1:]
        # {place in the code: address of the string it names}
        self.references = {}
        self.text_va, self.text = self.sections['.text']
        for i in range(len(self.text) - 3):
            value = int.from_bytes(self.text[i:i + 4], 'little')
            if value in self.strings:
                self.references[self.text_va + i] = value
        # A table of pointers counts as a use of its strings too.
        self.tables = {}
        for name in ('.rdata', '.data'):
            va, body = self.sections[name]
            for i in range(0, len(body) - 3, 4):
                value = int.from_bytes(body[i:i + 4], 'little')
                if value in self.strings:
                    self.tables[va + i] = value

    def around(self, place, reach=48):
        """The bytes around a reference, None for those of an address."""
        i = place - self.text_va
        window = self.text[max(0, i - reach):i + 4 + reach]
        if len(window) != 2 * reach + 4:
            return None
        masked = list(window)
        for k in range(len(window) - 3):
            value = int.from_bytes(window[k:k + 4], 'little')
            if self.low <= value < self.high or (k and window[k - 1] in (0xe8, 0xe9)):
                masked[k:k + 4] = [None] * 4
        return masked


    def dword(self, place):
        return int.from_bytes(self.text[place - self.text_va:place - self.text_va + 4], 'little')

    def code_naming(self, address):
        """The places in the code that hold an address."""
        wanted = address.to_bytes(4, 'little')
        found = self.text.find(wanted)
        while found >= 0:
            yield self.text_va + found
            found = self.text.find(wanted, found + 1)

    def named(self):
        """The addresses of the strings that code or a table names, in
        order, without pointers and numbers that look like strings."""
        found = []
        for address in sorted(set(self.references.values()) | set(self.tables.values())):
            text = self.strings[address]
            if len(text) < 2 or any(c < 0x20 and c not in (9, 10, 13) for c in text):
                continue
            if len(text) == 3 and self.low <= int.from_bytes(text + b'\0', 'little') < self.high:
                continue
            found.append(address)
        return found


def likeness(first, second):
    """The share of equal bytes at the same places around two references."""
    if not first or not second:
        return 0.0
    same = total = 0
    for a, b in zip(first, second):
        if a is None and b is None:
            continue
        total += 1
        same += a == b
    return same / total if total else 0.0


def rising(pairs):
    """The longest run of pairs whose places rise in both programs. A
    string that both hold by chance, as a function's name is a colour's,
    falls out."""
    pairs = sorted(pairs)
    tails, where, back = [], [], []
    for k, (_, value) in enumerate(pairs):
        i = bisect.bisect_left(tails, value)
        if i == len(tails):
            tails.append(value)
            where.append(k)
        else:
            tails[i] = value
            where[i] = k
        back.append(where[i - 1] if i else -1)
    run = []
    k = where[-1] if where else -1
    while k >= 0:
        run.append(pairs[k])
        k = back[k]
    return run[::-1]


def neighbours(english, localized, uses):
    """[(English place, localized place)]: the references to strings that
    are the same in both programs and used equally often, in order."""
    places = [{}, {}]
    for side, program in enumerate((english, localized)):
        for place, target in sorted(getattr(program, uses).items()):
            text = program.strings[target]
            if len(text) >= 4:
                places[side].setdefault(text, []).append(place)
    pairs = []
    for text, mine in places[0].items():
        theirs = places[1].get(text, ())
        if len(mine) == len(theirs):
            pairs.extend(zip(mine, theirs))
    return rising(pairs)


class Use:
    """One use of an English string and its counterpart, if found."""

    def __init__(self, address, place, other=None, other_place=None, how=None, like=0.0,
                 text=None):
        self.address = address
        self.place = place
        self.other = other
        self.other_place = other_place
        self.how = how
        self.like = like
        self.text = text

    def __str__(self):
        if self.how is None:
            return '%08x used at %08x: not found' % (self.address, self.place)
        return '%08x used at %08x = %08x used at %08x, %s %d%%' % (
            self.address, self.place, self.other, self.other_place, self.how,
            round(100 * self.like))


class Pairing:
    """Finds the places of an English string in the localized program."""

    def __init__(self, english, localized):
        self.english = english
        self.localized = localized
        self.anchors = {'references': neighbours(english, localized, 'references')}
        self.by_text = {}
        for address, text in english.strings.items():
            self.by_text.setdefault(text, []).append(address)
        # {English address: (localized address, strings in the gap)}
        self.order = {}
        self.pair_by_order()

    def pair_by_order(self):
        mine, theirs = self.english.named(), self.localized.named()
        texts = [[program.strings[a] for a in addresses] for program, addresses in
                 ((self.english, mine), (self.localized, theirs))]
        places = [{}, {}]
        for side in (0, 1):
            for i, text in enumerate(texts[side]):
                places[side].setdefault(text, []).append(i)
        anchors = [(where[0], places[1][text][0]) for text, where in places[0].items()
                   if len(where) == 1 and len(places[1].get(text, ())) == 1]
        anchors = rising(anchors)
        for (i1, j1), (i2, j2) in zip(anchors, anchors[1:]):
            self.order[mine[i1]] = (theirs[j1], 0)
            if i2 - i1 == j2 - j1:
                for k in range(1, i2 - i1):
                    self.order[mine[i1 + k]] = (theirs[j1 + k], i2 - i1 - 1)

    def in_table(self, place):
        """The place of the pointer in the localized program's copy of the
        table that holds the English pointer at place, and the likeness of
        the code that names the two tables."""
        english, localized = self.english, self.localized
        start = place
        while True:
            for code in english.code_naming(start):
                there = self.same_code(code)
                if there:
                    other = localized.dword(there[0])
                    target = other + place - start
                    if target in localized.tables:
                        return target, there[1]
            if start - 4 not in english.tables:
                return None
            start -= 4

    def same_code(self, code):
        """The localized place of an English one in the code, by the nearest
        neighbours and the instructions around it."""
        anchors = self.anchors['references']
        i = bisect.bisect_left(anchors, (code, 0))
        near = [b - a for a, b in (anchors[i - 1:i] + anchors[i:i + 1])]
        window = self.english.around(code)
        best = None
        for shift in set(near):
            # The release's compiler may have moved the code a little.
            for there in range(code + shift - 256, code + shift + 257):
                like = likeness(window, self.localized.around(there))
                if like >= 0.9 and (best is None or like > best[1]):
                    best = (there, like)
        return best

    def place(self, uses, place):
        """(localized place, how, likeness) for one English reference."""
        if uses == 'tables':
            there = self.in_table(place)
            return there and (there[0], 'table', there[1])
        theirs = getattr(self.localized, uses)
        anchors = self.anchors[uses]
        # The reference itself is no witness for where it is.
        i = bisect.bisect_left(anchors, (place, 0))
        before = anchors[i - 1] if i else None
        if i < len(anchors) and anchors[i][0] == place:
            i += 1
        after = anchors[i] if i < len(anchors) else None
        guesses = {b - a for a, b in filter(None, (before, after))}
        window = self.english.around(place)
        for shift in guesses:
            there = place + shift
            if there not in theirs:
                continue
            like = likeness(window, self.localized.around(there))
            if len(guesses) == 1 and like >= 0.6:
                return there, 'place', like
            if like >= 0.85:
                return there, 'context', like
        low = before[1] if before else self.localized.text_va
        high = after[1] if after else self.localized.high
        found = sorted(((likeness(window, self.localized.around(there)), there)
                        for there in theirs if low < there < high), reverse=True)
        if found and found[0][0] >= 0.75 and (
                len(found) < 2 or found[0][0] - found[1][0] >= 0.05
                or theirs[found[0][1]] == theirs[found[1][1]]):
            return found[0][1], 'context', found[0][0]
        return None

    def find(self, text):
        """[Use] for every use of an English string."""
        found = []
        for address in self.by_text.get(text, ()):
            for uses in ('references', 'tables'):
                for place, target in sorted(getattr(self.english, uses).items()):
                    if target != address:
                        continue
                    there = self.place(uses, place)
                    if not there:
                        found.append(Use(address, place))
                        continue
                    other = getattr(self.localized, uses)[there[0]]
                    found.append(Use(address, place, other, there[0], there[1], there[2],
                                     self.localized.strings[other]))
        return found


def main():
    import check_messages
    pairing = Pairing(Program(sys.argv[1]), Program(sys.argv[2]))
    print('%d neighbours in the code' % len(pairing.anchors['references']))
    for code, text in check_messages.registry():
        found = pairing.find(text.encode('latin-1'))
        print(code if found else code + ': not in the English program')
        for use in found:
            print('   %s  %r' % (use, use.text and use.text[:90]))


if __name__ == '__main__':
    main()
