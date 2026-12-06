"""The survey of every difference: classes on synthetic pairs, compiler
noise that must stay silent, and the known real cases.

Synthetic bodies are hand-encoded x86 like homm3.equiv.test_equiv (the
comment spells the instructions). The real cases need this tree's
comparison objects for the retail side and skip without them; our side of
each is a committed fixture (scripts/homm3/equiv/fixtures/): our compiled
body before a source fix.
"""
import json
import unittest
from pathlib import Path

from homm3.equiv import findings, gate, test_equiv
from homm3.equiv.loader import Body, Reloc
from homm3.equiv.test_equiv import THIS_VOID, body

FIXTURES = Path(__file__).resolve().parent / 'fixtures'


def survey(a, b, name=THIS_VOID):
    return findings.survey(a, b, name)


def classes(s):
    return sorted({f.cls for f in s.findings})


# if (this->a < 5) this->b = a;
#   mov eax,[ecx+4]; cmp eax,5; jl L; mov [ecx+8],eax; L: ret
BASE = '8b4104 83f805 7c03 894108 c3'
# if (this->a < 5 && this->b < 7) this->c = a;
#   mov eax,[ecx+4]; cmp eax,5; jge L; mov edx,[ecx+8]; cmp edx,7; jge L;
#   mov [ecx+0xc],eax; L: ret
AND = '8b4104 83f805 7d0b 8b5108 83fa07 7d03 89410c c3'
# if (this->a < 5 || this->b < 7) this->c = a;
#   ... jl S; mov edx,[ecx+8]; cmp edx,7; jge L; S: mov [ecx+0xc],eax; L: ret
OR = '8b4104 83f805 7c08 8b5108 83fa07 7d03 89410c c3'
# if (this->a < 5) this->c = a;   (one test)
ONE = '8b4104 83f805 7d03 89410c c3'


class Classes(unittest.TestCase):
    def assertFinds(self, a, b, cls, name=THIS_VOID):
        s = survey(body(a) if isinstance(a, str) else a, body(b) if isinstance(b, str) else b,
                   name)
        self.assertIn(cls, classes(s), [(f.cls, f.detail) for f in s.findings])
        return s

    def test_identical_has_nothing(self):
        for spec in (BASE, AND, OR, ONE):
            self.assertEqual(survey(body(spec), body(spec)).findings, [])

    def test_compare_constant(self):
        self.assertFinds(BASE, '8b4104 83f806 7c03 894108 c3', 'compare-constant')

    def test_changed_comparison(self):
        # jl against jle over the same operands
        self.assertFinds(BASE, '8b4104 83f805 7e03 894108 c3', 'comparison')

    def test_signed_versus_unsigned(self):
        # jl against jb
        self.assertFinds(BASE, '8b4104 83f805 7203 894108 c3', 'signedness')

    def test_negated_test(self):
        # jl against jge: the same test, the store on the other outcome
        self.assertFinds(BASE, '8b4104 83f805 7d03 894108 c3', 'negated-test')

    def test_and_or_structure(self):
        s = self.assertFinds(OR, AND, 'and-or-structure')
        self.assertEqual(s.findings[0].boff, 6)       # the first test's branch

    def test_extra_and_missing_condition(self):
        self.assertFinds(AND, ONE, 'extra-condition')
        self.assertFinds(ONE, AND, 'missing-condition')

    def test_field(self):
        # the store writes the neighbouring field
        self.assertFinds(BASE, '8b4104 83f805 7c03 89410c c3', 'field')
        # the tested value is read from another field
        self.assertFinds(BASE, '8b410c 83f805 7c03 894108 c3', 'field')

    def test_operand(self):
        # the store writes edx (an argument) instead of the loaded value
        self.assertFinds('8b4104 83f805 7c03 894108 c3', '8b4104 83f805 7c03 895108 c3',
                         'operand', '?m@C@@QAIXH@Z')

    def test_signedness_of_an_extension(self):
        # movsx eax,byte [ecx+0x14]; cmp eax,-1; jne L; mov [ecx],ecx; L: ret
        # against movzx: retail's test is constant
        self.assertFinds('0fbe4114 83f8ff 7502 8909 c3', '0fb64114 83f8ff 7502 8909 c3',
                         'signedness')

    def test_extra_and_missing_call(self):
        call = ('e800000000 c3', [(1, '?f@@YAXXZ')])
        self.assertFinds(body(*call), body('90909090 90 c3'), 'extra-call')
        self.assertFinds(body('90909090 90 c3'), body(*call), 'missing-call')

    def test_call_target_and_argument(self):
        self.assertFinds(body('e800000000 c3', [(1, '?f@@YAXXZ')]),
                         body('e800000000 c3', [(1, '?k@@YAXXZ')]), 'call-target')
        # push 1; call f(int); add esp,4  against push 2
        f = '?f@@YAXH@Z'
        self.assertFinds(body('6a01 e800000000 83c404 c3', [(3, f)]),
                         body('6a02 e800000000 83c404 c3', [(3, f)]), 'call-argument')

    def test_swapped_register_compare(self):
        # mov eax,[ecx+4]; mov edx,[ecx+8]; cmp eax,edx; jl L; mov [ecx],eax; L: ret
        # against cmp edx,eax (the compared registers trade places)
        self.assertFinds('8b4104 8b5108 3bc2 7c02 8901 c3', '8b4104 8b5108 3bd0 7c02 8901 c3',
                         'comparison')
        # with the other registers renamed consistently it is noise
        self.assertEqual(survey(body('8b4104 8b5108 3bc2 7c02 8901 c3'),
                                body('8b5104 8b4108 3bd0 7c02 8911 c3')).findings, [])

    def test_another_global_by_relocation_name(self):
        # mov eax,[g]; mov [ecx],eax; ret -- g is another data object
        a = body('a100000000 8901 c3', [(1, 'D:299514', 'dir')])
        b = body('a100000000 8901 c3', [(1, 'D:299518', 'dir')])
        s = self.assertFinds(a, b, 'global')
        self.assertIn(0, {f.boff for f in s.findings if f.cls == "global"})
        # an object by retail address and the same bare address are one entity
        c = body('a100000000 8901 c3', [(1, 'A:299514', 'dir')])
        self.assertEqual(survey(a, c).findings, [])

    def test_returned_value(self):
        self.assertFinds('8b4104 c3', '8b4108 c3', 'field', '?n@C@@QAEHXZ')

    def test_runs_past_the_first_difference(self):
        # a compared constant in the first block and a field in the second
        s = survey(body(BASE), body('8b4104 83f806 7c03 89410c c3'))
        self.assertEqual(classes(s), ['compare-constant', 'field'])


class NoiseIsSilent(test_equiv.SoundRewrites):
    """Every rewrite the prover accepts is compiler noise to the survey."""

    def assertEquivalent(self, a, b, name=THIS_VOID):
        s = survey(a, b, name)
        self.assertEqual(s.findings, [], [(f.cls, f.detail) for f in s.findings])
        return test_equiv.verdict(a, b, name)

    def test_permuted_frame_with_a_typed_escaped_object(self):
        pass        # needs the prover's typed frame objects, not modelled by the survey


class BehaviourIsFound(test_equiv.UnsoundNeighbours):
    """Each unsound neighbour of a rewrite that changes a value, a test, a
    call or a store shows as at least one finding. Pure ordering and
    liveness changes (an aliasing reorder, a flag clobbered between test
    and branch, a slot overwritten while live, a register read after a
    call clobbered it) are the proof's job: the survey compares values,
    not schedules."""
    ORDERING = {'test_store_reordered_across_an_aliasing_load', 'test_aliasing_stores_reordered',
                'test_reorder_across_a_flags_use', 'test_slot_bijection_broken_by_overlap',
                'test_renaming_across_a_call_clobber', 'test_float_add_operand_order_is_exact',
                'test_dead_garbage_return_is_ignored_only_for_void',
                'test_typed_escaped_object_read_at_another_field'}

    def assertNotEquivalent(self, a, b, name=THIS_VOID):
        if self._testMethodName not in self.ORDERING:
            s = survey(a, b, name)
            self.assertTrue(s.findings, self._testMethodName)
        return test_equiv.verdict(a, b, name)


class GateMutants(unittest.TestCase):
    """Every mutation of the negative gate leaves a finding in the survey."""

    def test_every_mutation_is_found(self):
        from homm3.equiv.test_gate import NAME, OURS, RELOCS, RETAIL
        ours, retail = body(OURS, RELOCS), body(RETAIL, RELOCS)
        self.assertEqual(survey(ours, retail, NAME).findings, [])
        for name, mutate in gate.FUNCS.items():
            if name in ('store-load-reorder', 'rename-across-clobber', 'frame-store'):
                continue    # ordering and liveness: see BehaviourIsFound
            mutant, _site = mutate(ours)
            s = survey(mutant, retail, NAME)
            self.assertTrue(s.findings, name)


def _fixture(name):
    d = json.loads((FIXTURES / name).read_text())
    return d['unit'], d['function'], Body(d['function'], bytes.fromhex(d['data']),
                                          {r[0]: Reloc(*r) for r in d['relocs']})


def _real(name):
    """(survey, our fixture body) against this tree's retail body, or None."""
    from homm3.core import common
    from homm3.equiv import loader
    unit, fn, ours = _fixture(name)
    odir = common.HOMM3_DIR / 'build/objdiff'
    if not (odir / 'objdiff.json').is_file():
        return None
    u = loader.units(odir).get(unit)
    if u is None or not u.target.is_file():
        return None
    retail = loader.body(u.target, fn)
    if retail is None:
        return None
    return findings.survey(ours, retail, fn, loader.ret_index(odir), loader.icf_aliases(odir),
                           loader.address_map(odir.parent / 'gen'), loader.known_bodies(odir))


class KnownCases(unittest.TestCase):
    def test_ai_choose_destination_before_0c610dc61(self):
        """The outside fix found four logic bugs the prover rated `unknown`."""
        s = _real('ai_choose_destination_pre_0c610dc61.json')
        if s is None:
            self.skipTest('no comparison objects for ai_player')
        got = {(f.cls, f.boff) for f in s.findings}
        # `cost <= nearby || move_cost <= nearby` where retail has `&&`
        self.assertIn(('and-or-structure', 0x937), got)
        # `!noTowns` where retail tests `noTowns`: the best point and the loop
        self.assertIn(('negated-test', 0x81e), got)
        self.assertIn(('negated-test', 0x94d), got)
        # the trigger test reads last_point (+8) where retail reads the cell (+0)
        self.assertIn(('field', 0x917), got)
        # the extra `|| best_point.move_cost <= nearbyCost` clause
        self.assertIn(('extra-condition', 0x7f9), got)
        # and they rank first among the function's findings
        top = [f.cls for f in s.findings[:4]]
        self.assertEqual(top[:2], ['and-or-structure', 'negated-test'])

    def test_oldmain_before_324bdd566(self):
        """The high-score arm drew mainBack where retail draws
        g_gameSelectBack: a relocation the scorer does not price."""
        s = _real('oldmain_pre_324bdd566.json')
        if s is None:
            self.skipTest('no comparison objects for kb')
        hits = [f for f in s.findings if f.cls == 'global'
                and 'D:299514' in f.detail and 'D:299518' in f.detail]
        self.assertTrue(hits, [(f.cls, f.detail[:80]) for f in s.findings])
        self.assertIn(0xd41, {f.boff for f in hits})    # mov ecx,[mainBack]

    def test_cmcmovehero_signed_hero_id(self):
        """`signed char m_heroId` sign-extends where retail zero-extends."""
        s = _real('onmovehero_signed_heroid.json')
        if s is None:
            self.skipTest('no comparison objects for cursor')
        self.assertEqual(s.findings[0].cls, 'signedness')
        self.assertEqual(s.findings[0].boff, 0x15)


if __name__ == '__main__':
    unittest.main()
