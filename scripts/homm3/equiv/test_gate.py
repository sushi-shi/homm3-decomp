"""The negative gate: every injected behaviour change must be rejected.

A synthetic control exercises each mutation on a hand-encoded pair; the real
gate (config/matching/equivalence-gate.tsv over the normalized objects) runs
when this tree has the comparison objects and skips otherwise.
"""
import unittest
from pathlib import Path

from homm3.core import common
from homm3.equiv import gate, prove
from homm3.equiv.test_equiv import body

# A thiscall body with a call argument, a local read back, a branch, an
# ordered compare of a register with memory, a compare against a constant, a
# dropped-able call, a store, a store/load pair and a store through ESI after
# a call:
#   push ebp; mov ebp,esp; sub esp,8; push esi; mov esi,ecx; push 5;
#   mov ecx,esi; call f(int); mov [ebp-4],eax
#   test eax,eax; je L; cmp eax,[esi+0x10]; jl L; cmp eax,3; jg L
#   call g(); mov [esi+4],eax; mov [esi+8],ecx
#   mov edx,[edi+4]; mov [esi+0xc],edx
#   L: mov eax,[ebp-4]; mov [esi+0x14],eax; pop esi; mov esp,ebp; pop ebp; ret
OURS = ('55 8bec 83ec08 56 8bf1 6a05 8bce e800000000 8945fc 85c0 741b 3b4610 7c16 '
        '83f803 7f11 e800000000 894604 894e08 8b5704 89560c 8b45fc 894614 5e 8be5 5d c3')
RELOCS = [(0xe, '?f@C@@QAEHH@Z'), (0x24, '?g@@YAHXZ')]
RETAIL = OURS
NAME = '?m@C@@QAEXXZ'


class SyntheticGate(unittest.TestCase):
    def test_control_is_equivalent(self):
        v = prove.prove(body(OURS, RELOCS), body(RETAIL, RELOCS), NAME)
        self.assertEqual(v.verdict, 'equivalent', v)

    def test_every_mutation_is_rejected(self):
        pair = (body(OURS, RELOCS), body(RETAIL, RELOCS))
        failures = gate.run(Path('.'), verbose=False, rows=[('game', 'synthetic', NAME)],
                            bodies={('game', 'synthetic', NAME): pair})
        self.assertEqual(failures, [])
        for name, mutate in gate.FUNCS.items():
            mutant, site = mutate(pair[0])
            self.assertIsNotNone(mutant, f"{name} found no site")
            v = prove.prove(mutant, pair[1], NAME)
            self.assertNotEqual(v.verdict, 'equivalent', f"{name}: {v}")


class RealGate(unittest.TestCase):
    def test_real_controls_reject_every_mutant(self):
        root = common.HOMM3_DIR
        if not (root / 'config/matching/equivalence-gate.tsv').is_file():
            self.skipTest('no gate fixtures')
        rows = gate.controls(root)
        from homm3.core.images import path as image_path
        present = 0
        for image, unit, fn in rows:
            odir = root / image_path('build/objdiff', image)
            if (odir / 'normalized/base').is_dir():
                present += 1
        if present < 3:
            self.skipTest('the comparison objects of the gate controls are not built here')
        self.assertEqual(gate.run(root, verbose=False), [])


if __name__ == '__main__':
    unittest.main()
