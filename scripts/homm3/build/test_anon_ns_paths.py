"""Controls for portable anonymous-namespace names and cache invalidation."""
from pathlib import Path
import os
import tempfile
import unittest
from unittest.mock import patch

from homm3.build import canonicalize_data_symbols as canon, normalize_objs
from homm3.build.normalized_freshness import freshness_problems
from homm3.build.test_equivalent_relocation_normalization import _base, _target
from homm3.build.test_eh_handler_normalization import FixtureSection, _coff, _symbol
from homm3.core import common


CANONICAL = r"C:\Dev\Heroes 3 Exp 2\Game\ForceFeedback.cpp210603558"


def initializer(scope):
    return "??0t_initializer@?%" + scope + "@@QAE@PAX0@Z"


class AnonymousNamespacePathsTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        (self.root / "config/retail").mkdir(parents=True)
        self.table = self.root / "config/retail/anon-ns-paths.tsv"
        self.write_table(CANONICAL)
        self.root_patch = patch.object(common, "HOMM3_DIR", self.root)
        self.root_patch.start()
        self.addCleanup(self.root_patch.stop)

    def write_table(self, scope, unit="forcefeedback"):
        self.table.write_text("unit\tsource_basename\tcanonical_scope\n"
                              + unit + "\tforcefeedback.h\t" + scope + "\n")

    def test_two_worktrees_share_a_canonical_name(self):
        for scope in (r"Z:\checkout-a\include\forcefeedback.h126885183",
                      r"Z:\checkout-b\include\FORCEFEEDBACK.H1168229266"):
            self.assertEqual(canon.normalize_anon_ns_name(initializer(scope), "forcefeedback"),
                             initializer(CANONICAL))
        canonical = initializer(CANONICAL)
        self.assertEqual(canon.normalize_anon_ns_name(canonical, "forcefeedback"), canonical)

    def test_unreviewed_namespace_and_ordinary_symbols_are_unchanged(self):
        for name in (initializer(r"Z:\other.h123"), "?ordinary@@YAXXZ"):
            self.assertEqual(canon.normalize_anon_ns_name(name, "forcefeedback"), name)
        self.table.unlink()
        name = initializer(r"Z:\forcefeedback.h123")
        self.assertEqual(canon.normalize_anon_ns_name(name, "forcefeedback"), name)

    def test_source_file_scope_is_checkout_independent(self):
        # An unreviewed namespace in a repository .cpp takes the path identity
        # every join uses; the checkout prefix and cl's nonce drop out.
        spellings = [initializer(r"Z:\tmp\a\src\creaturetype.cpp153726449"),
                     initializer(r"Z:\tmp\b\src\creaturetype.cpp2159020358")]
        normalized = {canon.normalize_anon_ns_name(n, "creaturetype") for n in spellings}
        self.assertEqual(len(normalized), 1)
        self.assertRegex(normalized.pop(), r"\?A0x[0-9a-f]{16}@")
        header = initializer(r"Z:\tmp\a\include\creaturetype.h123")
        self.assertEqual(canon.normalize_anon_ns_name(header, "creaturetype"), header)

    @staticmethod
    def statics(names, section=".data", values=None, storage=3):
        """One data section defining `names` (4 bytes each, STATIC)."""
        import struct
        values = values or [4 * i for i in range(len(names))]
        payload = bytearray(_coff((FixtureSection(section, bytes(4 * len(names)), ()),), tuple(
            _symbol("x" + str(i), value, 1, 0, storage) for i, value in enumerate(values))))
        struct.pack_into("<I", payload, 56, canon.UNINITIALIZED_DATA if section == ".bss"
                         else canon.INITIALIZED_DATA)
        return canon._rewrite_names(canon.CoffObject(bytes(payload)), dict(enumerate(names)))

    @staticmethod
    def names(payload):
        return [s.name for s in canon.CoffObject(payload).symbols.values()]

    def test_local_static_scope_is_canonical(self):
        payload = self.statics(["_?x@?8??f@@YAXXZ@4HA"])
        self.assertEqual(self.names(canon.canonicalize_coff(payload).data),
                         ["_?x@?1??f@@YAXXZ@4HA"])

    def test_same_named_statics_take_their_declaration_ranks(self):
        # cl's scope number counts the scopes the function opened so far: it
        # orders the statics, its value is cl's. Sibling blocks' statics of
        # one function take ranks 1, 2 (the model's `$DECL2`), whatever the
        # numbers and wherever the layout puts them; another function's
        # same-named static is its own family.
        names = ["_?x@?M@??f@@YAXXZ@4HA", "_?x@?8??f@@YAXXZ@4HA", "_?x@?BC@??g@@YAXXZ@4HA"]
        normalized = canon.canonicalize_coff(self.statics(names)).data
        self.assertEqual(self.names(normalized), [
            "_?x@?1??f@@YAXXZ@4HA$DECL2", "_?x@?1??f@@YAXXZ@4HA", "_?x@?1??g@@YAXXZ@4HA"])
        self.assertEqual(canon.canonicalize_coff(normalized).data, normalized)
        # the same source compiled with every scope number moved by a block
        # above them names the same objects
        shifted = ["_?x@?P@??f@@YAXXZ@4HA", "_?x@?BA@??f@@YAXXZ@4HA",
                   "_?x@?BF@??g@@YAXXZ@4HA"]
        self.assertEqual(self.names(canon.canonicalize_coff(self.statics(
            shifted, values=[4, 0, 8])).data), [
            "_?x@?1??f@@YAXXZ@4HA", "_?x@?1??f@@YAXXZ@4HA$DECL2", "_?x@?1??g@@YAXXZ@4HA"])

    def test_claimed_ranks_bind_their_model_names(self):
        from homm3.core.msvc_names import discriminate
        first, second = "_?count@?1??f@@YAXXZ@4HA", "_?count@?M@??f@@YAXXZ@4HA"
        payload = self.statics([second, first])
        claims = {"_?count@?1??f@@YAXXZ@4HA": 0x1000,
                  "_?count@?1??f@@YAXXZ@4HA$DECL2": 0x1004}
        normalized = canon.canonicalize_coff(payload, data_names=claims).data
        self.assertEqual(self.names(normalized),
                         ["_?count@?1??f@@YAXXZ@4HA$DECL2", "_?count@?1??f@@YAXXZ@4HA"])
        # an object the model named (the delinked target) passes unchanged
        again = canon.canonicalize_coff(normalized, data_names=claims)
        self.assertEqual(again.data, normalized)
        self.assertNotIn("kept-raw", "".join(row.proof for row in again.rows))
        # a name several units define takes the model's `$RVA` on its rank
        spelled = {discriminate(name, rva, internal=True): rva for name, rva in claims.items()}
        self.assertEqual(self.names(canon.canonicalize_coff(payload, data_names=spelled).data),
                         list(spelled)[::-1])

    def test_an_unproven_rank_stays_raw_and_visible(self):
        # cl folds a static it never has to store: the candidate lacks the
        # model's rank 1, so its one emitted static must not take rank 1 and
        # pair with the other retail object.
        lone = "_?count@?M@??f@@YAXXZ@4HA"
        claims = {"_?count@?1??f@@YAXXZ@4HA": 0x1000,
                  "_?count@?1??f@@YAXXZ@4HA$DECL2": 0x1004}
        for model in (claims, {"_?count@?1??f@@YAXXZ@4HA$DECL2": 0x1004}):
            result = canon.canonicalize_coff(self.statics([lone]), data_names=model)
            self.assertEqual(self.names(result.data), [lone])
            self.assertIn("kept-raw: candidate emits 1, model claims ranks",
                          "".join(row.proof for row in result.rows))
        # an unclaimed family ranks freely; a claimed singleton binds as before
        self.assertEqual(self.names(canon.canonicalize_coff(
            self.statics([lone]), data_names={"_?count@?1??f@@YAXXZ@4HA": 0x1000}).data),
            ["_?count@?1??f@@YAXXZ@4HA"])

    def test_a_tie_is_ordered_by_definition_only_in_initialized_data(self):
        # `{ {static int y;} static int y; }`: cl spells both `?3?`. .data
        # holds them in definition order; .bss in an order of their names.
        tie = "_?y@?3??f@@YAXXZ@4HA"
        normalized = canon.canonicalize_coff(self.statics([tie, tie], values=[4, 0])).data
        self.assertEqual(self.names(normalized), ["_?y@?1??f@@YAXXZ@4HA$DECL2",
                                                  "_?y@?1??f@@YAXXZ@4HA"])
        result = canon.canonicalize_coff(self.statics([tie, tie], section=".bss"))
        self.assertEqual(self.names(result.data), [tie, tie])
        self.assertIn("kept-raw: tied", "".join(row.proof for row in result.rows))

    def test_copies_of_one_external_static_are_one_object(self):
        # A delinked target holds one copy of an inline function's static per
        # retail COMDAT: equal external names are one object, not a tie.
        copy = "?_Psave@?1??use_facet@std@@YAABVfacet@1@XZ@4PBV21@B"
        result = canon.canonicalize_coff(self.statics([copy, copy, copy], storage=2),
                                         data_names={copy: 0x1000})
        self.assertEqual(self.names(result.data), [copy, copy, copy])
        self.assertNotIn("kept-raw", "".join(row.proof for row in result.rows))

    def test_ordinary_sections_place_ranked_statics(self):
        from homm3.delink.data_manifest import ordinary_sections
        outer, inner = "_?hover@?1??f@@YAXXZ@4HA", "_?hover@?M@??f@@YAXXZ@4HA"
        payload = self.statics([outer, inner])
        claims = {"_?hover@?1??f@@YAXXZ@4HA": 0x1000,
                  "_?hover@?1??f@@YAXXZ@4HA$DECL2": 0x1004}
        with tempfile.TemporaryDirectory() as tmp:
            (Path(tmp) / "unit.obj").write_bytes(payload)
            rows = [dict(name=name, rva=rva, size=4, storage="data", object="unit.c")
                    for name, rva in claims.items()]
            ordinary_sections(rows, Path(tmp))
        self.assertEqual([r["section_offset"] for r in rows], [0, 4])

    def test_a_pre_rank_model_is_refused_with_its_remedy(self):
        from homm3.core.msvc_names import mask
        first, second = "_?count@?8??f@@YAXXZ@4HA", "_?count@?M@??f@@YAXXZ@4HA"
        claims = {mask(first) + "$RVA1004": 0x1004, mask(second) + "$RVA1008": 0x1008}
        with self.assertRaisesRegex(ValueError, "homm3 delink --unit unit"):
            canon.canonicalize_coff(self.statics([first, second]), data_names=claims,
                                    unit="unit")

    def test_repeated_scopes_in_catchable_type_names_are_all_normalized(self):
        scope = r"Z:\checkout\forcefeedback.h123"
        name = "__CT??_R0?AVt_initialize_failure@t_initializer@?%" + scope
        name += "@@@8" + initializer(scope) + "28"
        self.assertEqual(canon.normalize_anon_ns_name(name, "forcefeedback"),
                         name.replace(scope, CANONICAL))

    def test_embedded_rtti_payload_is_not_rewritten(self):
        name = initializer(r"Z:\checkout\forcefeedback.h123")
        raw = name.encode() + b"\0"
        payload = _coff((FixtureSection(".rdata", raw, ()),),
                        (_symbol("rtti", 0, 1, 0, 2),))
        payload = canon._rewrite_names(canon.CoffObject(payload), {0: name})
        result = canon.canonicalize_coff(payload, unit="forcefeedback")
        after = canon.CoffObject(result.data)
        self.assertEqual(after.symbols[0].name, initializer(CANONICAL))
        self.assertEqual(after.section_bytes(after.sections[0]), raw)

    def test_coff_rewrite_preserves_code_and_relocation_identity(self):
        old = initializer(r"Z:\checkout\forcefeedback.h123")
        payload = canon._rewrite_names(canon.CoffObject(_base()), {0: old})
        before = canon.CoffObject(payload)
        result = canon.canonicalize_coff(payload, unit="forcefeedback")
        after = canon.CoffObject(result.data)
        self.assertEqual(after.symbols[0].name, initializer(CANONICAL))
        self.assertEqual(len(result.rows), 1)
        row = result.rows[0]
        self.assertEqual(row.family, "anonymous-namespace")
        self.assertEqual(row.original_name, old)
        self.assertEqual(row.canonical_name, initializer(CANONICAL))
        self.assertIn("unit=forcefeedback", row.proof)
        self.assertEqual(before.relocations, after.relocations)
        self.assertEqual([before.section_bytes(s) for s in before.sections],
                         [after.section_bytes(s) for s in after.sections])
        self.assertEqual(before.symbols[0].value, after.symbols[0].value)
        self.assertEqual(before.symbols[0].section, after.symbols[0].section)

    def test_same_basename_in_another_unit_is_not_aliased(self):
        name = initializer(r"Z:\other\forcefeedback.h123")
        self.assertEqual(canon.normalize_anon_ns_name(name, "other"), name)
        self.assertEqual(canon.normalize_anon_ns_name(name), name)
        payload = canon._rewrite_names(canon.CoffObject(_base()), {0: name})
        for unit in (None, "other"):
            result = canon.canonicalize_coff(payload, unit=unit)
            self.assertEqual(canon.CoffObject(result.data).symbols[0].name, name)
            self.assertFalse(result.rows)

    def test_sweep_uses_the_same_unit_scoped_normalization(self):
        from homm3.vc6 import tu_state_sweep
        name = initializer(r"Z:\checkout\forcefeedback.h123")
        payload = canon._rewrite_names(canon.CoffObject(_base()), {0: name})
        with patch.object(tu_state_sweep, "_claims", return_value=((), frozenset())):
            result = tu_state_sweep._first_pass("forcefeedback", payload)
            self.assertEqual(canon.CoffObject(result).symbols[0].name,
                             initializer(CANONICAL))
            result = tu_state_sweep._first_pass("other", payload)
            self.assertEqual(canon.CoffObject(result).symbols[0].name, name)

    def test_colliding_namespace_identities_are_rejected(self):
        payload = canon._rewrite_names(canon.CoffObject(_base()), {
            0: initializer(r"Z:\one\forcefeedback.h123"),
            1: initializer(r"Z:\two\forcefeedback.h456"),
        })
        with self.assertRaisesRegex(ValueError, "collision"):
            canon.canonicalize_coff(payload, unit="forcefeedback")

    def test_collision_with_an_existing_canonical_name_is_rejected(self):
        payload = canon._rewrite_names(canon.CoffObject(_base()), {
            0: initializer(r"Z:\one\forcefeedback.h123"),
            1: initializer(CANONICAL),
        })
        with self.assertRaisesRegex(ValueError, "collision"):
            canon.canonicalize_coff(payload, unit="forcefeedback")

    def test_manifest_rejects_malformed_or_duplicate_rows(self):
        valid = self.table.read_text()
        for contents in ("wrong header\n", valid + "short row\n",
                         valid + valid.splitlines()[-1] + "\n",
                         valid.replace("forcefeedback.h", ""),
                         valid.replace(CANONICAL, "?%invalid@scope")):
            with self.subTest(contents=contents):
                self.table.write_text(contents)
                with self.assertRaises(ValueError):
                    canon.normalize_anon_ns_name(
                        initializer(r"Z:\forcefeedback.h123"), "forcefeedback")

    def test_same_size_table_edit_with_preserved_timestamp_is_seen(self):
        old = initializer(r"Z:\forcefeedback.h123")
        self.assertEqual(canon.normalize_anon_ns_name(old, "forcefeedback"),
                         initializer(CANONICAL))
        stat = self.table.stat()
        changed = CANONICAL[:-1] + "9"
        self.write_table(changed)
        os.utime(self.table, ns=(stat.st_atime_ns, stat.st_mtime_ns))
        self.assertEqual(canon.normalize_anon_ns_name(old, "forcefeedback"),
                         initializer(changed))

    def test_table_change_invalidates_both_paired_copies(self):
        self.enterContext(patch.object(normalize_objs, "retail_image_base", return_value=0x400000))
        # This fixture has no executable or function-fold evidence.
        self.enterContext(patch.object(normalize_objs, "_retail_twins", return_value=None))
        self.enterContext(patch.object(normalize_objs, "_icf_index", return_value=({}, {})))
        (self.root / "config/project.toml").write_text("[inputs.retail]\nimage_base=4194304\n")
        self.write_table(CANONICAL, unit="probe")
        objdiff = self.root / "objdiff"
        old = initializer(r"Z:\checkout\forcefeedback.h123")
        for side, filename, payload in (("base", "probe.obj", _base()),
                                        ("target", "probe.c.obj", _target())):
            (objdiff / side).mkdir(parents=True)
            (objdiff / side / filename).write_bytes(
                canon._rewrite_names(canon.CoffObject(payload), {0: old}))
        names = self.root / "symbol_names.csv"
        names.write_text("rva,name,unit,size,kind,provenance\n"
                         "0x1020,owner,probe,0x10,data,dc\n")
        with patch.multiple(normalize_objs, OBJDIFF=objdiff, SYMBOL_NAMES=names,
                            COMPGEN_MANIFEST=self.root / "absent.tsv"):
            self.assertEqual(normalize_objs.normalize_unit("probe")["wrote"], 2)
            self.assertEqual(normalize_objs.normalize_unit("probe")["wrote"], 0)
            outputs = [objdiff / "normalized/base/probe.obj",
                       objdiff / "normalized/target/probe.c.obj"]
            for path in outputs:
                self.assertFalse(freshness_problems(path))
            changed = CANONICAL + "0"
            self.write_table(changed, unit="probe")
            for path in outputs:
                self.assertTrue(freshness_problems(path))
            self.assertEqual(normalize_objs.normalize_unit("probe")["wrote"], 2)
            for path in outputs:
                self.assertFalse(freshness_problems(path))
                self.assertEqual(canon.CoffObject(path.read_bytes()).symbols[0].name,
                                 initializer(changed))


if __name__ == "__main__":
    unittest.main()
