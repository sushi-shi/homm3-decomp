"""homm3 compgen-search: each family's detector on normalized trees."""
import unittest

from homm3.analysis import compgen_search as C

THIS = ("*", "", ("this", ""))
P = ("l", "p")
ZERO = ("i", "0")


def block(*stmts):
    return ("{}", "", *stmts)


def kinds(detector, body, kind=""):
    return [hit.kind for hit in detector(body, kind)]


class NewTests(unittest.TestCase):
    def test_operator_new_then_if_else_null(self):
        body = block(("=", "", P, ("call", "operator new", ("i", "16"))),
                     ("if", "", P, block(("call", "T::Init", ("*", "", P))),
                      block(("=", "", P, ZERO))))
        self.assertEqual(kinds(C.find_new, body), ["operator new+if/else"])

    def test_byte_block_new_with_conditional_init(self):
        body = block(("decl", "raw", ("new", "char", ("i", "8"))),
                     ("=", "", ("g", "g_x"),
                      ("?:", "", ("l", "raw"), ("call", "Init", ("l", "raw")), ZERO)))
        self.assertEqual(kinds(C.find_new, body), ["new char[]+?:"])

    def test_typed_new_is_not_reported(self):
        body = block(("=", "", P, ("new", "T", ("ctor", "T::T"))),
                     ("if", "", P, block(("call", "T::Run", ("*", "", P)))))
        self.assertEqual(kinds(C.find_new, body), [])


class NewInitTests(unittest.TestCase):
    def test_default_new_then_guarded_init(self):
        body = block(("=", "", P, ("new", "T")),
                     ("if", "", P, ("call", "T::Init", ("*", "", P), ("i", "3"))))
        self.assertEqual(kinds(C.find_new, body), ["new+if-init"])

    def test_default_new_then_init_call(self):
        body = block(("decl", "p", ("new", "T")),
                     ("call", "T::initialize", ("*", "", P), ("i", "3")))
        self.assertEqual(kinds(C.find_new, body), ["new+init"])


class DeleteTests(unittest.TestCase):
    def test_explicit_destructor_and_free(self):
        body = block(("if", "", P, block(("call", "T::~T", ("*", "", P)),
                                         ("call", "operator delete", P))))
        self.assertEqual(sorted(kinds(C.find_delete, body)),
                         ["explicit-dtor", "teardown+free"])

    def test_plain_delete_is_not_reported(self):
        self.assertEqual(kinds(C.find_delete, block(("delete", "", P))), [])


class GuardTests(unittest.TestCase):
    def test_bit_guard(self):
        flag = ("g", "$S1")
        body = block(("if", "", ("!", "", ("&", "", flag, ("i", "1"))),
                      block(("|=", "", flag, ("i", "1")), ("=", "", ("g", "s"), ("i", "3")))))
        self.assertEqual(kinds(C.find_guard, body), ["bit-guard"])

    def test_boolean_flag_guard(self):
        flag = ("g", "g_initialized")
        body = block(("if", "", ("!", "", flag),
                      block(("call", "Setup"), ("=", "", flag, ("i", "1")))))
        self.assertEqual(kinds(C.find_guard, body), ["flag-guard"])

    def test_local_flag_is_not_a_guard(self):
        flag = ("l", "done")
        body = block(("if", "", ("!", "", flag), block(("=", "", flag, ("i", "1")))))
        self.assertEqual(kinds(C.find_guard, body), [])


class CtorTests(unittest.TestCase):
    def test_vftable_store_and_ctor_statement(self):
        body = block(("=", "", (".", "A::vftable", THIS), ("g", "A_vtbl")),
                     ("ctor", "B::B", ("i", "1")))
        self.assertEqual(kinds(C.find_ctor, body, "CONSTRUCTOR"),
                         ["vfptr-store", "ctor-call-stmt"])

    def test_destructor_calling_member_destructor(self):
        body = block(("call", "M::~M", (".", "A::m", THIS)))
        self.assertIn("dtor-call-in-dtor", kinds(C.find_ctor, body, "DESTRUCTOR"))


class InitHelperTests(unittest.TestCase):
    def test_initializer_called_from_constructor(self):
        body = block(("call", "B::initialize", THIS, ("i", "1")))
        self.assertEqual(kinds(C.find_ctor, body, "CONSTRUCTOR"), ["init-call-in-ctor"])
        self.assertEqual(kinds(C.find_ctor, body, "CXX_METHOD"), [])

    def test_try_level_needs_a_whole_word(self):
        self.assertEqual(kinds(C.find_eh, block(("decl", "entryLevel", ZERO))), [])


class CopyTests(unittest.TestCase):
    def test_memcpy_sizeof(self):
        body = block(("call", "memcpy", ("&", "", ("l", "a")), ("&", "", ("l", "b")),
                      ("sizeof", "sizeof ( T )")))
        self.assertEqual(kinds(C.find_copy, body), ["memcpy-sizeof"])

    def test_zero_loop(self):
        i = ("l", "i")
        loop = ("for", "", ("decl", "i", ZERO), ("<", "", i, ("i", "4")), ("inc", "", i),
                block(("=", "", ("[]", "", ("g", "arr"), i), ZERO)))
        self.assertEqual(kinds(C.find_copy, block(loop)), ["zero-loop"])


class ConversionTests(unittest.TestCase):
    def test_null_guarded_adjustment(self):
        expr = ("?:", "", P, ("+", "", P, ("i", "4")), ZERO)
        self.assertEqual(kinds(C.find_conversion, block(("=", "", ("l", "q"), expr))),
                         ["null-guarded-adjust"])

    def test_double_not_and_one_zero(self):
        body = block(("=", "", ("l", "a"), ("!", "", ("!", "", P))),
                     ("=", "", ("l", "b"), ("?:", "", ("!=", "", P, ZERO), ("i", "1"), ZERO)))
        self.assertEqual(sorted(kinds(C.find_conversion, body)), ["cond-1-0", "not-not"])


class LoopTests(unittest.TestCase):
    def test_if_guarded_do_while(self):
        n = ("l", "n")
        body = block(("if", "", ("<", "", ZERO, n),
                      block(("do", "", block(("dec", "", n)), ("<", "", ZERO, n)))))
        self.assertEqual(kinds(C.find_loop, body), ["if-do-while"])

    def test_counter_initialized_before_do_while(self):
        i = ("l", "i")
        body = block(("=", "", i, ZERO),
                     ("do", "", block(("call", "f", i)), ("<", "", ("++", "", i), ("i", "8"))))
        self.assertEqual(kinds(C.find_loop, body), ["init-do-while"])

    def test_range_test_before_switch(self):
        v = ("l", "v")
        body = block(("if", "", ("<", "", ("i", "5"), v), ("return", "")),
                     ("switch", "", v, block()))
        self.assertEqual(kinds(C.find_loop, body), ["switch-range-test"])


class EhTests(unittest.TestCase):
    def test_try_level_local_and_asm(self):
        body = block(("decl", "tryLevel", ZERO), ("MS_ASM_STMT", ""))
        self.assertEqual(sorted(kinds(C.find_eh, body)), ["asm", "state-local"])


if __name__ == "__main__":
    unittest.main()
