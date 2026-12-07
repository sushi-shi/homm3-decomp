"""Class-key audit: source scanning, RTTI and Loki parsing, findings."""
import unittest

from homm3.analysis import class_keys as ck


SOURCE = """
#define DECLARE(x) class x
// class Commented;
class TFwd;
struct TObjectType;
extern "C" { struct tagC; }
namespace {
struct TAnon { int x; };
}
template <class T, class U> class TArray { T* p; };
class TGameMap : public TBase<int> {
    friend class TFriend;
    struct TLayer {
        class TCell;
    };
    struct TObjectType* m_type;
    void f() { struct TLocal { int y; }; }
};
typedef struct tagX { int z; } X;
typedef struct tagY Y;
class TObjectType { const char* s = "class Fake {"; };
"""


class ScanTest(unittest.TestCase):
    def test_roles_and_scopes(self):
        got = {(d.name, d.role, d.key, d.local) for d in ck.scan("a.h", SOURCE)}
        self.assertEqual(got, {
            ("TFwd", "forward", "class", False),
            ("TObjectType", "forward", "struct", False),
            ("tagC", "forward", "struct", False),
            ("{anonymous}::TAnon", "definition", "struct", False),
            ("TArray", "definition", "class", False),
            ("TGameMap", "definition", "class", False),
            ("TFriend", "friend", "class", False),
            ("TGameMap::TLayer", "definition", "struct", False),
            ("TGameMap::TLayer::TCell", "forward", "class", False),
            ("TObjectType", "elaborated", "struct", False),
            ("TGameMap::TLocal", "definition", "struct", True),
            ("tagX", "definition", "struct", False),
            ("tagY", "elaborated", "struct", False),
            ("TObjectType", "definition", "class", False),
        })

    def test_line_numbers(self):
        fwd = next(d for d in ck.scan("a.h", SOURCE) if d.name == "TFwd")
        self.assertEqual(fwd.line, 4)


class NativeTest(unittest.TestCase):
    def test_rtti(self):
        data = (b"\0.?AVCWnd@@\0.?AUTFoo@TBar@@\0.?AV?$TArray@H@@\0"
                b".?AVTX@?A0x1a2b3c4d@@\0")
        self.assertEqual(ck.rtti_keys(data), {"CWnd": "class", "TBar::TFoo": "struct",
                                              "{anonymous}::TX": "class"})

    def test_decorated(self):
        names = ["?consider@type_AI_spellcaster@@IBAXAAUtype_spell_choice@@@Z",
                 "?ProcessMsg@TVisitor@@QAEHPAVmessage@@AAVTCell@TLayer@TGameMap@@@Z",
                 "_plain", "?g@@3VVisitor@@A"]
        self.assertEqual(dict(ck.decorated_keys(names)),
                         {"type_spell_choice": {"struct"}, "message": {"class"},
                          "TGameMap::TLayer::TCell": {"class"}, "Visitor": {"class"}})
        self.assertEqual(dict(ck.decorated_keys(names, {"message"})), {"message": {"class"}})

    def test_loki(self):
        data = (b"\0const struct {anonymous}::TRock::_TProps & {anonymous}::TRock::get() const\0"
                b"class TGameObject * TFactory::create(const TObjectType &) const\0"
                b"the class name is not set\0"
                b"const class vector<char *> & TRes::GetRow(int) const\0")
        self.assertEqual(dict(ck.loki_keys(data)),
                         {"{anonymous}::TRock::_TProps": {"struct"}, "TGameObject": {"class"}})


class AuditTest(unittest.TestCase):
    def test_findings(self):
        decls = ck.scan("a.h", SOURCE) + ck.scan("b.h", "class CWnd; struct TArray;")
        natives = {"rtti:game": {"TObjectType": {"struct"}, "TGameMap": {"class"},
                                 "CWnd": {"struct"}},
                   "dc": {"TObjectType": {"class"}, "TAnon": {"struct"}},
                   "loki": {"TArray": {"struct"}}}
        rows = {r.name: r for r in ck.audit(decls, natives)}
        self.assertEqual(rows["TObjectType"].findings, ["conflict", "mismatch", "forward"])
        self.assertEqual(rows["TObjectType"].verdict(), ("rtti", "struct"))
        self.assertEqual(rows["TGameMap"].findings, [])
        self.assertEqual(rows["CWnd"].findings, ["undefined"])
        self.assertEqual(rows["{anonymous}::TAnon"].native, {"dc": {"struct"}})
        self.assertEqual(rows["TArray"].findings, ["mismatch", "forward"])

    def test_dreamcast_names_no_editor_type(self):
        decls = ck.scan("include/Editor/Army.h", "class TCreatureStack { int x; };")
        rows = ck.audit(decls, {"dc": {"TCreatureStack": {"struct"}}})
        self.assertEqual(rows[0].findings, ["weak"])


if __name__ == "__main__":
    unittest.main()
