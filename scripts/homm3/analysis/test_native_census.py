"""Native symbol census: source index, classification and Loki parsing."""
from pathlib import Path
from types import SimpleNamespace
import tempfile
import unittest
from unittest import mock

from homm3.analysis import native_census as census


SOURCE = """
// DC FullUpdate was folded into its callers.
class combatManager : public baseManager {
public:
    void DoCommand();
    int m_killTime;
    struct TArcher { int m_x; } archer;
};
enum TTownType { eTownCastle, eTownRampart };
const char* text = "LoadTownPool";
void loadTownPool();
int combatManager::Pick(int roll) const
{
    struct { int chance; int m_weight; } table[2];
    return table[roll].chance;
}
"""


def _index():
    index = census.SourceIndex()
    index.add("include/cmbtmgr.h", SOURCE)
    index.add("src/editor/Foo.cpp", "int editorOnly;", image="h3maped")
    return index.finish()


def _classify(item, claims=None, recorded=None, platform=frozenset()):
    census.classify(item, _index(), claims=claims or {}, recorded=recorded or {},
                    platform=set(platform))
    return item.status, item.via, item.ours


class KeyTest(unittest.TestCase):
    def test_semantic_key_folds_prefixes(self):
        self.assertEqual(census.semantic_key("m_killTime"), census.semantic_key("killTime"))
        self.assertEqual(census.semantic_key("bIsTrigger"), census.semantic_key("m_isTrigger"))
        self.assertEqual(census.semantic_key("cName"), census.semantic_key("m_name"))
        self.assertNotEqual(census.semantic_key("count"), census.semantic_key("amount"))

    def test_scopes_respect_templates(self):
        name = "tree<std::pair<int,int> >::GetItem"
        self.assertEqual(census.scopes(name), ["tree<std::pair<int,int> >"])
        self.assertEqual(census.last_component(name), "GetItem")


class IndexTest(unittest.TestCase):
    def test_comments_and_strings_are_not_code(self):
        index = _index()
        self.assertNotIn("FullUpdate", index.code)
        self.assertIn("FullUpdate", index.comments)
        self.assertNotIn("LoadTownPool", index.code)

    def test_class_bodies_and_images(self):
        index = _index()
        self.assertIn("DoCommand", index.body_tokens("combatManager"))
        self.assertIn("m_x", index.body_tokens("TArcher"))
        self.assertIsNone(index.body_tokens("TAdvMenu"))
        self.assertEqual(index.code["editorOnly"], {"h3maped"})

    def test_out_of_line_nested_class_body(self):
        index = census.SourceIndex()
        index.add("src/GameMap.cpp", "class TGameMap::_TImpl : public TBase { void setName(); };\n"
                                     "class TGameMap { int m_x; };")
        index.finish()
        self.assertIn("setName", index.body_tokens("_TImpl"))
        self.assertNotIn("setName", index.body_tokens("TGameMap"))


class ClassifyTest(unittest.TestCase):
    def test_claim_wins(self):
        item = census.Native("dreamcast", "procedure", "combatManager", "Lost", dc_offset=0x10)
        self.assertEqual(_classify(item, claims={0x10: ["src/a.cpp:3"]})[0], "claimed")

    def test_member_in_class_body(self):
        item = census.Native("dreamcast", "member", "combatManager", "m_killTime")
        self.assertEqual(_classify(item)[:2], ("used", "class body"))

    def test_member_respelled_in_class_body(self):
        item = census.Native("dreamcast", "member", "combatManager::TArcher", "X")
        self.assertEqual(_classify(item), ("respelled", "class body", "m_x"))
        record = {"qualified:loki:combatManager::TArcher::X": "loki-unused.tsv: loki-only"}
        item = census.Native("loki", "member", "combatManager::TArcher", "X")
        self.assertEqual(_classify(item, recorded=record)[0], "recorded")

    def test_method_missing_from_present_class(self):
        item = census.Native("dreamcast", "method", "combatManager", "FullUpdate")
        status, via, _ = _classify(item)
        self.assertEqual(status, "comment")

    def test_absent_class(self):
        item = census.Native("dreamcast", "procedure", "TAdvMenu", "InitAdvMenu", dc_offset=1)
        self.assertEqual(_classify(item)[:2], ("unused", "class absent"))

    def test_free_function_respelled(self):
        item = census.Native("dreamcast", "procedure", "", "LoadTownPool", dc_offset=2)
        self.assertEqual(_classify(item), ("respelled", "token", "loadTownPool"))

    def test_anonymous_namespace_is_free(self):
        item = census.Native("loki", "procedure", "{anonymous}", "DoCommand")
        self.assertEqual(_classify(item)[:2], ("used", "token"))
        item = census.Native("loki", "procedure", "{anonymous}", "Missing")
        self.assertEqual(_classify(item)[0], "unused")

    def test_function_local_record_members(self):
        def member(name):
            return census.Native("dreamcast", "member", "combatManager::Pick::__unnamed", name,
                                 local=True)
        self.assertEqual(_classify(member("chance"))[:2], ("used", "function body"))
        self.assertEqual(_classify(member("Weight")), ("respelled", "function body", "m_weight"))
        self.assertEqual(_classify(member("m_killTime"))[:2], ("unused", "not in function body"))
        recorded = {census.QUALIFIED + "combatManager::Pick::__unnamed": "x.tsv: platform"}
        self.assertEqual(_classify(member("m_killTime"), recorded=recorded)[0], "recorded")
        absent = census.Native("dreamcast", "member", "game::Pick::__unnamed", "chance", local=True)
        self.assertEqual(_classify(absent)[:2], ("unused", "function absent"))

    def test_recorded_unless_renamed(self):
        item = census.Native("dreamcast", "data", "", "gOld")
        self.assertEqual(_classify(item, recorded={"gOld": "x.tsv: not renamed: era"})[0],
                         "recorded")
        item = census.Native("dreamcast", "data", "", "gOld")
        self.assertEqual(_classify(item, recorded={"gOld": "x.tsv: renamed"})[0], "unused")

    def test_platform_and_generated(self):
        item = census.Native("dreamcast", "class", "std", "vector<int>")
        self.assertEqual(_classify(item)[0], "platform")
        item = census.Native("dreamcast", "typedef", "", "DWORD")
        self.assertEqual(_classify(item, platform={"DWORD"})[0], "platform")
        item = census.Native("dreamcast", "procedure", "", "deflate", module="deflate.obj")
        self.assertEqual(_classify(item)[0], "platform")

    def test_hd_port_and_runtime_are_platform(self):
        port = census.Native("hd", "procedure", "combatManager", "Draw_HD", module="port")
        self.assertEqual(_classify(port)[:2], ("platform", "hd port"))
        game = census.Native("hd", "procedure", "combatManager", "DoCommand", module="game")
        self.assertEqual(_classify(game)[:2], ("used", "class body"))

    def test_private_underscore_names_are_not_generated(self):
        # Loki's own private spellings (_m_x, _readMap) are leads, not toolkit.
        item = census.Native("loki", "procedure", "TMapDoc", "_readMap")
        self.assertEqual(_classify(item)[0], "unused")
        for name in ("__builtin_new", "_GLOBAL_.I.x", "_fini"):
            item = census.Native("loki", "procedure", "", name)
            self.assertEqual(_classify(item)[0], "platform")

    def test_enumerator_used(self):
        item = census.Native("dreamcast", "enumerator", "TTownType", "eTownCastle")
        self.assertEqual(_classify(item)[0], "used")

    def test_module_against_file_layout(self):
        index = _index()
        index.files.add("src/cmbtmgr.cpp")
        item = census.Native("dreamcast", "module", "", "cmbtmgr.obj")
        census.classify(item, index, claims={}, recorded={}, platform=set())
        self.assertEqual((item.status, item.ours), ("used", "src/cmbtmgr.cpp"))


class DataScopeTest(unittest.TestCase):
    def test_dreamcast_game_data_is_not_toolkit(self):
        index = census.SourceIndex()
        index.add("src/remote.cpp", "bool g_weMoved = false;\n"
                                    "void DPSD() { static bool __inside__ = false; }")
        index.finish()
        for scope, name in (("", "g_weMoved"), ("DPSD", "__inside__")):
            item = census.Native("dreamcast", "data", scope, name, module="remote.obj")
            census.classify(item, index, claims={}, recorded={}, platform=set())
            self.assertEqual(item.status, "used", name)
        item = census.Native("dreamcast", "member", "combatManager", "_m_x")
        census.classify(item, index, claims={}, recorded={}, platform=set())
        self.assertEqual(item.status, "unused")
        item = census.Native("dreamcast", "member", "std::_Lockit", "_Lockcount")
        census.classify(item, index, claims={}, recorded={}, platform=set())
        self.assertEqual(item.status, "platform")
        item = census.Native("dreamcast", "data", "", "TFoo::`vftable'", module="remote.obj")
        census.classify(item, index, claims={}, recorded={}, platform=set())
        self.assertEqual(item.status, "platform")
        item = census.Native("dreamcast", "data", "", "numVideo", module="smackmgr.obj")
        census.classify(item, index, claims={}, recorded={}, platform=set())
        self.assertEqual(item.status, "unused")  # smackmgr is game source, not Smacker

    def test_defining_module_from_contributions(self):
        symbols = SimpleNamespace(contributions=[(3, 0x100, 0x20, "kb.obj"),
                                                 (3, 0x120, 0x10, "remote.obj")])
        self.assertEqual(census.defining_module(symbols, 3, 0x124), "remote.obj")
        self.assertEqual(census.defining_module(symbols, 3, 0x11f), "kb.obj")
        self.assertEqual(census.defining_module(symbols, 2, 0x110), "")

    def test_imported_global_does_not_take_ownership_of_following_statics(self):
        shared = dict(kind="global", name="shared", segment=3, offset=0x100, procedure=None)
        private = dict(kind="static", name="mask", procedure=None)
        inside = dict(kind="static", name="count", procedure=12)
        proc = SimpleNamespace(module="b.obj", name="f", record_offset=12)
        symbols = SimpleNamespace(contributions=[(3, 0x100, 4, "a.obj")],
                                  module_info={"b.obj": [shared, private, inside],
                                               "c.obj": [shared, private]},
                                  procedures={42: proc}, source_lines={}, type_records={})
        rows = census.dreamcast_inventory(symbols, None)
        self.assertEqual([(r.module, r.scope, r.name) for r in rows if r.kind == "data"],
                         [("a.obj", "", "shared"), ("b.obj", "", "mask"),
                          ("b.obj", "f", "count"), ("c.obj", "", "mask")])

    def test_global_definitions(self):
        text = ("extern int gpGame;\n"
                "static int gHidden;\n"
                "DATA(0x1) int gCount;\n"
                "CChatManager chatMan(20);\n"
                "const T (&akTraits)[3] = aTraitsImp;\n"
                "int heroWindowManager::NullLimits = 0;\n"
                "void f()\n{\n    gUsed = 1;\n}\n")
        names = {"gpGame", "gHidden", "gCount", "chatMan", "akTraits", "NullLimits", "gUsed"}
        self.assertEqual(census.global_definitions(text, names),
                         {"gCount", "chatMan", "akTraits", "NullLimits"})

    def test_data_scopes(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "src").mkdir()
            (root / "src/kb.cpp").write_text("int gpGame;\n")
            (root / "src/remote.cpp").write_text("int gbRemoteOn;\n")
            items = [census.Native("dreamcast", "data", "", "gpGame", detail="global",
                                   module="kb.obj", status="used"),
                     census.Native("dreamcast", "data", "", "gbRemoteOn", detail="global",
                                   module="kb.obj", status="used"),
                     census.Native("dreamcast", "data", "", "gMoved", detail="global",
                                   module="kb.obj", status="used"),
                     census.Native("dreamcast", "data", "Get", "durations",
                                   detail="local_static", module="kb.obj", status="used"),
                     census.Native("dreamcast", "data", "Set", "kept",
                                   detail="local_static", module="kb.obj", status="used")]
            statics = [{"module": "kb.obj", "procedure": "Get", "name": "durations",
                        "scope": "function", "status": "file-scope", "path": "src/kb.cpp"},
                       {"module": "kb.obj", "procedure": "Set", "name": "kept",
                        "scope": "function", "status": "recorded"}]
            with mock.patch("homm3.analysis.dc_statics.analyse", return_value=statics), \
                    mock.patch("homm3.analysis.dc_diff_locals.unit_sources",
                               return_value={"kb": "src/kb.cpp", "remote": "src/remote.cpp"}):
                census.data_scopes(items, None, {"gMoved": "x.tsv: platform"}, corpus=object(),
                                   root=root)
        self.assertEqual([(i.name, i.status) for i in items],
                         [("gpGame", "used"), ("gbRemoteOn", "misplaced"), ("gMoved", "used"),
                          ("durations", "misplaced"), ("kept", "recorded")])
        self.assertEqual(items[1].ours, "src/remote.cpp")
        self.assertEqual(items[3].via, "function static: file-scope")


class LokiTest(unittest.TestCase):
    def test_inventory(self):
        text = ("# header\n"
                "08100000\t10\tFUNC\tDoIt__6CMapEdi\tCMapEdit::DoIt(int)\n"
                "08100010\t4\tOBJECT\tgCount\tgCount\n"
                "08100020\t0\tNOTYPE\t_start\t_start\n")
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "dynsym.tsv"
            path.write_text(text)
            items = census.loki_inventory(path)
        self.assertEqual([(i.kind, i.scope, i.name) for i in items],
                         [("procedure", "CMapEdit", "DoIt"), ("data", "", "gCount")])


class SummaryTest(unittest.TestCase):
    def test_counts(self):
        items = [census.Native("dreamcast", "enum", "", "A", status="used"),
                 census.Native("dreamcast", "enum", "", "B", status="unused")]
        text = census.render_summary(census.summary(items))
        self.assertIn("| dreamcast | enum | 2 | 0 | 1 |", text)


if __name__ == "__main__":
    unittest.main()
