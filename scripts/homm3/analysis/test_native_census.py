"""Native symbol census: source index, classification and Loki parsing."""
from pathlib import Path
import tempfile
import unittest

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
