"""Synthetic instruction sequences for every rewrite and its unsound neighbours.

Each case is hand-encoded x86 (no assembler in the shell); the comment
above the bytes spells the instructions. A sound rewrite must come out
`equivalent`; every unsound neighbour must not.
"""
import unittest

from homm3.equiv import prove, term
from homm3.equiv.loader import Body, Reloc, REL32, DIR32

VOID = '?f@@YAXPAH@Z'          # void __cdecl f(int *)
INT = '?g@@YAHPAH@Z'           # int __cdecl g(int *)
THIS_VOID = '?m@C@@QAEXXZ'     # void __thiscall C::m(void)


def body(spec, relocs=()):
    """spec: hex with spaces; relocs: (site, symbol) REL32 for calls, or
    (site, symbol, 'dir') for DIR32."""
    data = bytes.fromhex(spec.replace(' ', ''))
    rel = {}
    for r in relocs:
        site, sym = r[0], r[1]
        kind = DIR32 if len(r) > 2 else REL32
        rel[site] = Reloc(site, kind, sym, 0)
    return Body('t', data, rel)


def verdict(a, b, name=THIS_VOID):
    return prove.prove(a, b, name)


class SoundRewrites(unittest.TestCase):
    def assertEquivalent(self, a, b, name=THIS_VOID):
        v = verdict(a, b, name)
        self.assertEqual(v.verdict, 'equivalent', v)
        return v

    def test_identical(self):
        # mov eax,[ecx+4]; mov [ecx+8],eax; ret
        a = body('8b4104 894108 c3')
        self.assertEquivalent(a, a)

    def test_register_renaming_across_blocks(self):
        # mov eax,[ecx+4]; test eax,eax; je +3; mov [ecx+8],eax; ret
        a = body('8b4104 85c0 7403 894108 c3')
        # same with edx
        b = body('8b5104 85d2 7403 895108 c3')
        v = self.assertEquivalent(a, b)
        self.assertIn('register renaming', v.rewrites)

    def test_stack_slot_bijection(self):
        # sub esp,8; mov [esp],ecx; mov [esp+4],edx; test ecx,ecx; je +8;
        # mov eax,[esp]; mov [eax],edx(.. via esp+4); add esp,8; ret
        a = body('83ec08 890c24 89542404 85c9 7409 8b0424 8b4c2404 8908 83c408 c3')
        # the two locals in the opposite slots
        b = body('83ec08 894c2404 891424 85c9 7409 8b442404 8b0c24 8908 83c408 c3')
        v = self.assertEquivalent(a, b, '?h@@YIXHH@Z')
        self.assertIn('stack-slot bijection', v.rewrites)

    def test_mirrored_compare(self):
        # cmp eax,ecx ... with eax=[ecx]: mov eax,[ecx]; cmp eax,ecx; jl +3; mov [ecx],ecx; ret
        a = body('8b01 3bc1 7c02 8909 c3')
        # mov eax,[ecx]; cmp ecx,eax; jg +2; ...
        b = body('8b01 3bc8 7f02 8909 c3')
        self.assertEquivalent(a, b)

    def test_inverted_branch(self):
        # mov eax,[ecx]; test eax,eax; je L; mov [ecx],ecx; L: ret
        a = body('8b01 85c0 7402 8909 c3')
        # mov eax,[ecx]; test eax,eax; jne L1; jmp L2; L1: mov [ecx],ecx; L2: ret
        b = body('8b01 85c0 7502 eb02 8909 c3')
        self.assertEquivalent(a, b)

    def test_commutative_add(self):
        # mov eax,[ecx]; add eax,[ecx+4]; mov [ecx+8],eax; ret
        a = body('8b01 034104 894108 c3')
        # mov eax,[ecx+4]; add eax,[ecx]; mov [ecx+8],eax; ret
        b = body('8b4104 0301 894108 c3')
        self.assertEquivalent(a, b)

    def test_commutative_sib(self):
        # mov eax,[ecx+edx*1]; mov [ecx],eax; ret  vs  mov eax,[edx+ecx*1]
        a = body('8b0411 8901 c3')
        b = body('8b040a 8901 c3')
        self.assertEquivalent(a, b)

    def test_independent_store_reorder(self):
        # mov dword [ecx],1; mov dword [ecx+4],2; ret
        a = body('c70101000000 c7410402000000 c3')
        b = body('c7410402000000 c70101000000 c3')
        v = self.assertEquivalent(a, b)
        self.assertIn('reordering of independent memory effects', v.rewrites)

    def test_xor_versus_mov_zero_with_dead_flags(self):
        # xor edx,edx; cmp eax,ecx; jl +2; mov [ecx],edx; ret
        a = body('33d2 3bc1 7c02 8911 c3')
        # cmp eax,ecx; mov edx,0; jl +2; mov [ecx],edx; ret
        b = body('3bc1 ba00000000 7c02 8911 c3')
        self.assertEquivalent(a, b, '?m@C@@QAEXH@Z')

    def test_lea_versus_add(self):
        # lea eax,[ecx+4]; mov [ecx],eax; ret
        a = body('8d4104 8901 c3')
        # mov eax,ecx; add eax,4; mov [ecx],eax; ret
        b = body('8bc1 83c004 8901 c3')
        self.assertEquivalent(a, b)

    def test_test_versus_cmp_zero(self):
        # test eax,eax; jle  vs  cmp eax,0; jle   (eax = [ecx])
        a = body('8b01 85c0 7e02 8909 c3')
        b = body('8b01 83f800 7e02 8909 c3')
        self.assertEquivalent(a, b)

    def test_callee_saved_choice(self):
        # push esi; mov esi,[ecx]; call f; mov [esi],eax; pop esi; ret
        a = body('56 8b31 e800000000 8906 5e c3', [(4, '?f@@YAHXZ')])
        # push edi; mov edi,[ecx]; call f; mov [edi],eax; pop edi; ret
        b = body('57 8b39 e800000000 8907 5f c3', [(4, '?f@@YAHXZ')])
        self.assertEquivalent(a, b)


    def test_exception_record_is_not_an_indirect_callees_argument(self):
        # push ebp; mov ebp,esp; push -1; push handler; mov eax,fs:[0];
        # push eax; mov fs:[0],esp; sub esp,8; push esi; mov esi,ecx; mov eax,[esi];
        # push 4; push esi; mov ecx,esi; call [eax+8]; pop esi;
        # mov ecx,[ebp-0xc]; mov fs:[0],ecx; mov esp,ebp; pop ebp; ret
        a = body('55 8bec 6aff 6800000000 64a100000000 50 64892500000000 83ec08 56 8bf1 8b06 '
                 '6a04 56 8bce ff5008 5e 8b4df4 64890d00000000 8be5 5d c3',
                 [(6, '__ehhandler$x', 'dir')])
        v = self.assertEquivalent(a, a)
        self.assertIn('an indirect callee pops the bytes pushed since the previous call',
                      ' '.join(v.assumptions))

    def test_permuted_frame_with_a_typed_escaped_object(self):
        # push ebp; mov ebp,esp; sub esp,0x10; mov [ebp-0xc],ecx (P);
        # lea eax,[ebp-8] (X, 8 bytes); push eax; call h(int*) (stdcall);
        # mov ecx,[ebp-0xc]; mov eax,[ebp-8]; mov [ecx],eax; leave; ret
        a = body('55 8bec 83ec10 894df4 8d45f8 50 e800000000 8b4df4 8b45f8 8901 8be5 5d c3',
                 [(0xe, '?h@@YGXPAH@Z')])
        # retail: X at [ebp-0x10, ebp-8), P at ebp-4
        b = body('55 8bec 83ec10 894dfc 8d45f0 50 e800000000 8b4dfc 8b45f0 8901 8be5 5d c3',
                 [(0xe, '?h@@YGXPAH@Z')])
        # without object sizes, X runs up to the saved EBP and swallows P
        self.assertEqual(verdict(a, b).verdict, 'unknown')
        # our debug information: X is [-0xc,-0x4), P is [-0x10,-0xc)
        v = prove.prove(a, b, THIS_VOID, frame=[(-0x10, -0xc), (-0xc, -0x4)])
        self.assertEqual(v.verdict, 'equivalent', v)
        self.assertIn('bounded by our debug information', ' '.join(v.assumptions))

    def test_extended_byte_equality(self):
        # movsx eax,byte [ecx+0x14]; cmp eax,1; jne +2; mov [ecx],ecx; ret
        a = body('0fbe4114 83f801 7502 8909 c3')
        # xor eax,eax; mov al,[ecx+0x14]; cmp eax,1; ...
        b = body('33c0 8a4114 83f801 7502 8909 c3')
        # cmp byte [ecx+0x14],1; ...
        c = body('807914 01 7502 8909 c3'.replace(' 01 ', '01 '))
        self.assertEquivalent(a, b)
        self.assertEquivalent(a, c)
        self.assertEquivalent(b, c)


class UnsoundNeighbours(unittest.TestCase):
    def assertNotEquivalent(self, a, b, name=THIS_VOID):
        v = verdict(a, b, name)
        self.assertNotEqual(v.verdict, 'equivalent', v)
        return v

    def test_changed_constant(self):
        a = body('c70101000000 c3')
        b = body('c70102000000 c3')
        v = self.assertNotEquivalent(a, b)
        self.assertEqual(v.verdict, 'different')

    def test_changed_field_offset(self):
        a = body('8b4104 894108 c3')
        b = body('8b4104 89410c c3')
        self.assertNotEquivalent(a, b)

    def test_flipped_condition(self):
        a = body('8b01 85c0 7402 8909 c3')
        b = body('8b01 85c0 7502 8909 c3')
        self.assertNotEquivalent(a, b)

    def test_signed_versus_unsigned_condition(self):
        a = body('8b01 3bc1 7c02 8909 c3')     # jl
        b = body('8b01 3bc1 7202 8909 c3')     # jb
        self.assertNotEquivalent(a, b)

    def test_typed_escaped_object_read_at_another_field(self):
        # as test_permuted_frame_with_a_typed_escaped_object, but retail reads
        # the second field of X after the call
        a = body('55 8bec 83ec10 894df4 8d45f8 50 e800000000 8b4df4 8b45f8 8901 8be5 5d c3',
                 [(0xe, '?h@@YGXPAH@Z')])
        b = body('55 8bec 83ec10 894dfc 8d45f0 50 e800000000 8b4dfc 8b45f4 8901 8be5 5d c3',
                 [(0xe, '?h@@YGXPAH@Z')])
        v = prove.prove(a, b, THIS_VOID, frame=[(-0x10, -0xc), (-0xc, -0x4)])
        self.assertNotEqual(v.verdict, 'equivalent', v)

    def test_sign_versus_zero_extension_outside_the_common_range(self):
        # movsx eax,byte [ecx+0x14]; cmp eax,-1; jne  vs  movzx ...
        a = body('0fbe4114 83f8ff 7502 8909 c3')
        b = body('0fb64114 83f8ff 7502 8909 c3')
        v = self.assertNotEquivalent(a, b)
        # retail's test is constant, ours depends on the loaded byte
        self.assertEqual(v.verdict, 'different', v)
        # ordered: movsx/movzx then jl 1 differ for bytes >= 0x80
        a = body('0fbe4114 83f801 7c02 8909 c3')
        b = body('0fb64114 83f801 7c02 8909 c3')
        self.assertNotEquivalent(a, b)

    def test_dropped_call(self):
        a = body('e800000000 c3', [(1, '?f@@YAXXZ')])
        b = body('90909090 90 c3')
        v = self.assertNotEquivalent(a, b)

    def test_different_callee(self):
        a = body('e800000000 c3', [(1, '?f@@YAXXZ')])
        b = body('e800000000 c3', [(1, '?k@@YAXXZ')])
        v = self.assertNotEquivalent(a, b)
        self.assertEqual(v.verdict, 'different')

    def test_commuted_sub(self):
        # mov eax,[ecx]; sub eax,[ecx+4]; mov [ecx+8],eax
        a = body('8b01 2b4104 894108 c3')
        b = body('8b4104 2b01 894108 c3')
        self.assertNotEquivalent(a, b)

    def test_renaming_across_a_call_clobber(self):
        # push esi; mov esi,[ecx]; call f; mov [esi],ecx; pop esi; ret
        a = body('56 8b31 e800000000 890e 5e c3', [(4, '?f@@YAXXZ')])
        # mov eax,[ecx]; call f; mov [eax],ecx -- eax does not survive the call
        b = body('56 8b01 e800000000 8908 5e c3', [(4, '?f@@YAXXZ')])
        self.assertNotEquivalent(a, b)

    def test_store_reordered_across_an_aliasing_load(self):
        # mov [ecx],eax; mov edx,[esi]; mov [ecx+4],edx; ret
        a = body('8901 8b16 895104 c3')
        # mov edx,[esi]; mov [ecx],eax; mov [ecx+4],edx; ret
        b = body('8b16 8901 895104 c3')
        self.assertNotEquivalent(a, b)

    def test_aliasing_stores_reordered(self):
        # mov [ecx],eax; mov [esi],edx  vs swapped (may alias)
        a = body('8901 8916 c3')
        b = body('8916 8901 c3')
        self.assertNotEquivalent(a, b)

    def test_reorder_across_a_flags_use(self):
        # cmp eax,ecx; mov edx,0; jl +2; mov [ecx],edx; ret
        a = body('3bc1 ba00000000 7c02 8911 c3')
        # cmp eax,ecx; xor edx,edx; jl ... (xor rewrites the flags jl reads)
        b = body('3bc1 33d2 7c02 8911 c3')
        self.assertNotEquivalent(a, b, '?m@C@@QAEXH@Z')

    def test_swapped_memory_operands(self):
        # mov eax,[ecx]; mov [ecx+4],eax  vs  mov eax,[ecx+4]; mov [ecx],eax
        a = body('8b01 894104 c3')
        b = body('8b4104 8901 c3')
        self.assertNotEquivalent(a, b)

    def test_slot_bijection_broken_by_overlap(self):
        # two locals kept apart in ours, one slot reused in retail while
        # the first is still live
        a = body('83ec08 890c24 89542404 8b0424 8b4c2404 8908 83c408 c3')
        b = body('83ec08 890c24 891424 8b0424 8b0c24 8908 83c408 c3')
        self.assertNotEquivalent(a, b, '?h@@YIXHH@Z')

    def test_different_return_value(self):
        # mov eax,[ecx]; ret  vs  mov eax,[ecx+4]; ret
        a = body('8b01 c3')
        b = body('8b4104 c3')
        self.assertNotEquivalent(a, b, '?n@C@@QAEHXZ')

    def test_float_sums_never_reassociated(self):
        # fld [ecx]; fadd [ecx+4]; fadd [ecx+8]; fstp [ecx+12]; ret   (a+b)+c
        a = body('d901 d84104 d84108 d9590c c3')
        # fld [ecx+4]; fadd [ecx+8]; fadd [ecx]; fstp [ecx+12]; ret  (b+c)+a
        b = body('d94104 d84108 d801 d9590c c3')
        self.assertNotEquivalent(a, b)

    def test_float_add_operand_order_is_exact(self):
        # fld [ecx]; fadd [ecx+4]  vs  fld [ecx+4]; fadd [ecx]
        a = body('d901 d84104 d95908 c3')
        b = body('d94104 d801 d95908 c3')
        self.assertEqual(verdict(a, b).verdict, 'equivalent')

    def test_dead_garbage_return_is_ignored_only_for_void(self):
        a = body('8b01 c3')
        b = body('8b4104 c3')
        self.assertEqual(verdict(a, b, THIS_VOID).verdict, 'equivalent')
        self.assertNotEqual(verdict(a, b, '?n@C@@QAEHXZ').verdict, 'equivalent')


class Terms(unittest.TestCase):
    def test_linear_forms_commute(self):
        x, y = term.mk('in', 'x'), term.mk('in', 'y')
        self.assertIs(term.add(x, y, term.const(3)), term.add(term.const(1), y, x, term.const(2)))
        self.assertIs(term.sub(x, x), term.const(0))

    def test_mirrored_predicates(self):
        x, y = term.mk('in', 'x'), term.mk('in', 'y')
        self.assertIs(term.lt(x, y, 32, True), term.pnot(term.le(y, x, 32, True)))
        self.assertIs(term.eq(x, y), term.eq(y, x))
        self.assertIsNot(term.lt(x, y, 32, True), term.lt(y, x, 32, True))
        self.assertIsNot(term.lt(x, y, 32, True), term.lt(x, y, 32, False))

    def test_xor_self_is_zero(self):
        x = term.mk('in', 'x')
        self.assertIs(term.bxor(x, x), term.const(0))


class SurveyLeads(unittest.TestCase):
    def test_reports_callee_and_constant_differences_only(self):
        from homm3.equiv import survey
        # push 5; call f; add esp,4; ret  vs  push 6; call g; add esp,4; ret
        a = body('6a05 e800000000 83c404 c3', [(3, '_f')])
        b = body('6a06 e800000000 83c404 c3', [(3, '_g')])
        leads = survey.leads(a, b)
        self.assertEqual(len(leads), 2, leads)
        self.assertTrue(leads[0].startswith('calls: ours _f x1 | retail _g x1'), leads)
        self.assertEqual(leads[1], 'constants: ours 0x5 x1 | retail 0x6 x1')
        self.assertEqual(survey.leads(a, b, {'_g': '_f'})[:1], ['constants: ours 0x5 x1 | retail 0x6 x1'])
        self.assertEqual(survey.leads(a, a), [])


if __name__ == '__main__':
    unittest.main()
