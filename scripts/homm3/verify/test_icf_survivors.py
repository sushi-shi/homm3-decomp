"""The ICF survivor model: MSVCRT qsort, LINK's array, verbose parsing."""

import random
import struct
import tempfile
import unittest
from pathlib import Path

from homm3.verify import icf_survivors as icf
from homm3.verify.icf_survivors import IcfSection

CODE = 0x60501020 | 0x1000      # COMDAT code, align 16
DATA = 0xC0301040               # COMDAT data


def _section(module, index, key):
    return IcfSection(module, index, key[0], key[1], CODE, 2, symbol=f"{module}{index}")


def _link(order, contents):
    """Modules in link order -> survivor list (as LINK prints it) of the
    sections named `f` in each module."""
    array = []
    for name in order:
        for k, (symbol, key) in enumerate(contents[name], 1):
            s = _section(name, k, key)
            s.symbol = symbol
            array.append(s)
    ordered = icf.sort_array(array)
    return [s.module for s in ordered if s.symbol.startswith("f")]


class QsortTests(unittest.TestCase):
    def test_sorts(self):
        rng = random.Random(7)
        for n in (0, 1, 2, 8, 9, 50, 400):
            items = [rng.randrange(20) for _ in range(n)]
            self.assertEqual(icf.vc6_qsort(items, lambda a, b: a - b), sorted(items))

    def test_shortsort_moves_the_first_maximum_to_the_end(self):
        items = [(1, "a"), (1, "b"), (0, "c")]
        out = icf.vc6_qsort(items, lambda a, b: a[0] - b[0])
        self.assertEqual(out, [(0, "c"), (1, "b"), (1, "a")])

    def test_equal_keys_beside_the_pivot_are_not_sorted_again(self):
        # nine elements, one partition (pivot: the middle element, key 0):
        # the 0-keys the left scan passed stay where they are, because the
        # recursion runs on [lo, higuy-1] and [loguy, hi]; recursing on
        # [higuy+1, hi] instead would reorder them to 4 2 8 1
        keys = [1, 0, 0, 1, 0, 1, 1, 2, 0]
        out = icf.vc6_qsort(list(enumerate(keys)), lambda a, b: a[1] - b[1])
        self.assertEqual([i for i, _k in out], [4, 1, 2, 8, 5, 6, 0, 3, 7])


class MeasuredLinkTests(unittest.TestCase):
    """Survivors the pinned LINK kept in scratch links (layout lane)."""

    def test_eight_sections(self):
        # build/layoutC/s8/icf gen5: identical f per object, keepers, WinMain
        contents = {"main": [("WinMain", (64, 3))]}
        for x in "abc":
            contents[x] = [("f" + x, (16, 0)), ("keep" + x, (16, 2))]
        contents["d"] = [("dfun", (32, 1))]
        measured = {"main a b c": "a", "a b c main": "c", "c b a main": "a",
                    "a main b c": "c", "b main c a": "a", "d main a b c": "b",
                    "main d a b c": "c", "d a b c main": "a"}
        for order, kept in measured.items():
            self.assertEqual(_link(order.split(), contents)[0], kept, order)

    def test_fifty_one_sections(self):
        # build/layoutC/s10/q: ten objects, each f<k> plus three fillers of
        # the same key and a keeper; LINK's verbose order of the f copies
        contents = {"main": [("WinMain", (144, 10))]}
        for k in range(10):
            contents[f"o{k}"] = ([(f"f{k}", (32, 0))] + [(f"g{k}_{j}", (32, 0)) for j in range(3)]
                                 + [(f"keep{k}", (16, 1))])
        measured = {
            "main o0 o1 o2 o3 o4 o5 o6 o7 o8 o9": "1 2 3 0 6 4 7 8 5 9",
            "o9 o8 o7 o6 o5 o4 o3 o2 o1 o0 main": "8 7 6 3 5 2 1 9 0 4",
            "o3 o7 main o1 o9 o0 o5 o2 o8 o6 o4": "7 1 9 3 2 0 8 6 5 4",
        }
        for order, kept in measured.items():
            self.assertEqual(_link(order.split(), contents),
                             [f"o{k}" for k in kept.split()], order)


def _coff(sections, symbols):
    """sections: [(characteristics, size, relocs)]; symbols: [(name, section,
    storage, aux bytes or b'')]. Long names go to the string table."""
    strings = bytearray(b"\0\0\0\0")
    table = bytearray()
    for name, section, storage, aux in symbols:
        if len(name) > 8:
            raw = struct.pack("<II", 0, len(strings))
            strings += name.encode() + b"\0"
        else:
            raw = name.encode().ljust(8, b"\0")
        table += raw + struct.pack("<IhHBB", 0, section, 0, storage, len(aux) // 18) + aux
    data = bytearray(20 + 40 * len(sections))
    for i, (chars, size, relocs) in enumerate(sections):
        struct.pack_into("<8sIIIIIIHHI", data, 20 + 40 * i, b".text", 0, 0, size, 0, 0, 0,
                         relocs, 0, chars)
    symoff = len(data)
    data += table
    struct.pack_into("<I", strings, 0, len(strings))
    data += strings
    struct.pack_into("<HHIIIHH", data, 0, 0x14C, len(sections), 0, symoff, len(table) // 18, 0, 0)
    return bytes(data)


def _aux(selection, number=0):
    return struct.pack("<IHHIHB3x", 0, 0, 0, 0, number, selection)


class ArrayTests(unittest.TestCase):
    def test_membership_and_order(self):
        first = _coff(
            [(CODE, 32, 1), (CODE, 16, 0), (CODE, 48, 2), (DATA, 8, 0), (CODE, 16, 0)],
            [(".text", 1, 3, _aux(2)), ("?inline@@YAXXZ", 1, 2, b""),
             (".text", 2, 3, _aux(1)), ("_$E12", 2, 3, b""),            # initializer: out
             (".text$x", 3, 3, _aux(5, 1)),                            # funclet of section 1
             (".rdata", 4, 3, _aux(2)), ("??_C@_01A@", 4, 2, b""),     # data: out
             (".text", 5, 3, _aux(1)), ("_helper", 5, 3, b"")])        # static
        second = _coff(
            [(CODE, 32, 1), (CODE, 48, 2), (CODE, 16, 0)],
            [(".text", 1, 3, _aux(2)), ("?inline@@YAXXZ", 1, 2, b""),  # duplicate: out
             (".text$x", 2, 3, _aux(5, 1)),                            # its funclet: out
             (".text", 3, 3, _aux(1)), ("_helper", 3, 3, b"")])        # static: kept again
        modules = [icf.read_module("a.obj", first), icf.read_module("b.obj", second)]
        array = icf.icf_array(modules)
        self.assertEqual([s.ident for s in array],
                         [("a.obj", 1), ("a.obj", 3), ("a.obj", 5), ("b.obj", 3)])
        self.assertEqual(array[1].key, (48, 2))

    def test_non_coff_members_are_skipped(self):
        self.assertIsNone(icf.read_module("x.dll", b"\0\0\xff\xff" + bytes(40)))


VERBOSE = """\
    Selected symbol:
        "public: int __thiscall A::f(void)" (?f@A@@QAEHXZ) from a.obj
    Replaced symbol(s):
        "public: int __thiscall B::f(void)" (?f@B@@QAEHXZ) from b obj.obj
        ".text" from LIB.lib(x.obj)

    Selected symbol:
        ___init_collate from LIBCMT.lib(initcoll.obj)
    Replaced symbol(s):
        ___init_dummy from LIBCMT.lib(setlocal.obj)
"""


class VerboseTests(unittest.TestCase):
    def test_groups(self):
        groups = icf.read_groups(VERBOSE.splitlines())
        self.assertEqual(groups[0], (("?f@A@@QAEHXZ", "a.obj"),
                                     [("?f@B@@QAEHXZ", "b obj.obj"), ('".text"', "LIB.lib(x.obj)")]))
        self.assertEqual(groups[1][0], ("___init_collate", "LIBCMT.lib(initcoll.obj)"))

    def test_resolve_weak_alias_and_static(self):
        owner = _coff([(CODE, 16, 0)], [(".text", 1, 3, _aux(2)), ("??_GX@@UAEPAXI@Z", 1, 2, b"")])
        alias = _coff([(CODE, 16, 0)],
                      [("??_GX@@UAEPAXI@Z", 0, 2, b""),
                       ("??_EX@@UAEPAXI@Z", 0, 105, struct.pack("<II10x", 0, 2)),
                       (".text", 1, 3, _aux(1)), ("_s", 1, 3, b"")])
        link = icf.VerboseLink([icf.read_module("o.obj", owner), icf.read_module("w.obj", alias)], [])
        self.assertEqual(link.resolve("??_EX@@UAEPAXI@Z", "w.obj"), ("o.obj", 1))
        self.assertEqual(link.resolve('".text"', "w.obj", (16, 0)), ("w.obj", 1))
        self.assertIsNone(link.resolve('".text"', "w.obj", (32, 0)))

    def test_check_on_a_written_link(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            for name in "ab":
                (tmp / f"{name}.obj").write_bytes(_coff(
                    [(CODE, 16, 0)], [(".text", 1, 3, _aux(1)), (f"?f{name}@@YAXXZ", 1, 2, b"")]))
            (tmp / "l.objs.rsp").write_text(f'"{tmp / "a.obj"}"\n"{tmp / "b.obj"}"\n')
            (tmp / "l.link.log").write_text(
                "    Selected symbol:\n        ?fb@@YAXXZ from b.obj\n"
                "    Replaced symbol(s):\n        ?fa@@YAXXZ from a.obj\n\n")
            link = icf.VerboseLink.read(tmp / "l.link.log", tmp / "l.objs.rsp")
            # two elements: shortsort swaps the first maximum (a) to the end
            [result] = icf.check(link)
            self.assertTrue(result.agrees)
            self.assertEqual(result.members, [("b.obj", 1), ("a.obj", 1)])


if __name__ == "__main__":
    unittest.main()
