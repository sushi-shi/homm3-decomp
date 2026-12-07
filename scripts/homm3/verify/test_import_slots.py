"""import_slots: LINK's slot order from a load order, and retail's dropped imports."""
import random
import unittest

from homm3.verify import import_slots
from homm3.verify.icf_survivors import vc6_qsort

_LOG = """\
Start Pass1
    Searching C:\\lib\\KERNEL32.LIB:
      Found __imp__Sleep@4
        Referenced in a.obj
        Loaded KERNEL32.LIB(KERNEL32.dll)
      Found "public: void __thiscall C::run(void)" (?run@C@@QAEXXZ)
        Referenced in a.obj
        Loaded ifc20.lib(IFC20.dll)
      Found __IMPORT_DESCRIPTOR_KERNEL32
        Referenced in KERNEL32.LIB(KERNEL32.dll)
        Loaded KERNEL32.LIB(KERNEL32.dll)
      Found \x7fKERNEL32_NULL_THUNK_DATA
        Referenced in KERNEL32.LIB(KERNEL32.dll)
        Loaded KERNEL32.LIB(KERNEL32.dll)
      Found _memcpy
        Referenced in a.obj
        Loaded LIBCMT.lib(memcpy.obj)
"""


class ImportSlotsTest(unittest.TestCase):
    def test_qsort_order_is_the_runtime_sort(self):
        rng = random.Random(7)
        for size in (1, 2, 8, 9, 40, 300):
            keys = [rng.randrange(5) for _ in range(size)]
            want = vc6_qsort(list(enumerate(keys)), lambda a, b: (a[1] > b[1]) - (a[1] < b[1]))
            self.assertEqual(import_slots.qsort_order(keys), [index for index, _ in want])

    def test_the_load_order_of_a_verbose_log(self):
        sequence = import_slots.load_sequence(_LOG)
        self.assertEqual([symbol for _l, _m, symbol in sequence][:2],
                         ["__imp__Sleep@4", "?run@C@@QAEXXZ"])
        self.assertEqual(import_slots.contributions(sequence),
                         [("KERNEL32.dll", "_Sleep@4"), ("IFC20.dll", "?run@C@@QAEXXZ"),
                          ("KERNEL32.dll", None)])

    def test_a_loaded_symbol_takes_the_tables_spelling(self):
        names = {"Sleep", "_AIL_serve@0", "?run@C@@QAEXXZ"}
        self.assertEqual(import_slots.spelled("_Sleep@4", names), "Sleep")
        self.assertEqual(import_slots.spelled("_AIL_serve@0", names), "_AIL_serve@0")
        self.assertIsNone(import_slots.spelled("_Beep@8", names))

    def test_solve_finds_where_a_dropped_import_was_loaded(self):
        # Five loads of one DLL: positions 0..3 imports, 4 the null thunk;
        # the sort left them 2 0 3 1 (4). Retail holds three imports whose
        # slots read load ranks 1 0 2. Dropping position 1 keeps 2 0 3,
        # which reads ranks 1 0 2; dropping any other does not.
        solutions = import_slots.solve([2, 0, 3, 1, 4], [1, 0, 2], null=4, regions=[5],
                                       drops=[1], limit=10)
        self.assertEqual(solutions, [(1,)])        # kept 2 0 3 reads ranks 1 0 2

    def test_solve_refutes_a_vector_without_a_solution(self):
        self.assertEqual(import_slots.solve([0, 1, 2, 3], [1, 0], null=3, regions=[4],
                                            drops=[1], limit=10), [])


if __name__ == "__main__":
    unittest.main()
