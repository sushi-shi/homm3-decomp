"""Our frame objects from VC6 /Z7 CodeView: type sizes and local spans."""
import struct
import unittest

from homm3.core import common
from homm3.equiv import frame


def rec(kind, body):
    if len(body) % 4 != 2:
        body += b'\0' * ((2 - len(body)) % 4)
    return struct.pack('<HH', len(body) + 2, kind) + body


def pascal(name):
    return bytes([len(name)]) + name.encode()


class TypeSizes(unittest.TestCase):
    def setUp(self):
        structure = struct.pack('<HHIII', 2, 0, 0, 0, 0) + struct.pack('<H', 12) + pascal('S')
        forward = struct.pack('<HHIII', 0, frame.FWDREF, 0, 0, 0) + struct.pack('<H', 0) \
            + pascal('S')
        array = struct.pack('<II', 0x74, 0x22) + struct.pack('<H', 40) + pascal('')
        modifier = struct.pack('<IH', 0x1001, 1)
        union = struct.pack('<HHI', 2, 0, 0) + struct.pack('<H', 8) + pascal('U')
        data = struct.pack('<I', 2) + b''.join([
            rec(frame.LF_STRUCTURE, forward),           # 0x1000 forward reference
            rec(frame.LF_STRUCTURE, structure),         # 0x1001 S, 12 bytes
            rec(frame.LF_ARRAY, array),                 # 0x1002 int[10]
            rec(frame.LF_MODIFIER, modifier),           # 0x1003 const S
            rec(frame.LF_POINTER, struct.pack('<II', 0x1001, 0x0a)),   # 0x1004
            rec(frame.LF_UNION, union),                 # 0x1005 U, 8 bytes
        ])
        self.types = frame.Types(data)

    def test_primitives(self):
        self.assertEqual(self.types.size(0x74), 4)      # int
        self.assertEqual(self.types.size(0x20), 1)      # unsigned char
        self.assertEqual(self.types.size(0x11), 2)      # short
        self.assertEqual(self.types.size(0x13), 8)      # __int64
        self.assertEqual(self.types.size(0x41), 8)      # double
        self.assertEqual(self.types.size(0x474), 4)     # int * (near32)

    def test_records(self):
        self.assertEqual(self.types.size(0x1000), 12)   # resolved by name
        self.assertEqual(self.types.size(0x1001), 12)
        self.assertEqual(self.types.size(0x1002), 40)
        self.assertEqual(self.types.size(0x1003), 12)
        self.assertEqual(self.types.size(0x1004), 4)
        self.assertEqual(self.types.size(0x1005), 8)
        self.assertIsNone(self.types.size(0x1100))

    def test_local_span_is_relative_to_the_entry_esp(self):
        self.assertEqual(frame.Local('x', -0x48, 12).span(), (-0x4c, -0x40))
        self.assertIsNone(frame.Local('y', -8, None).span())


class RealObject(unittest.TestCase):
    def test_ai_player_locals(self):
        path = common.HOMM3_DIR / 'build/debug/ai_player.obj'
        if not path.is_file():
            self.skipTest('no /Z7 object for ai_player in this tree')
        locs = frame.parse(str(path)).get('?calculate_demand@type_AI_player@@QAEXXZ')
        if not locs:
            self.skipTest('calculate_demand is not in this /Z7 object')
        names = {loc.name: loc for loc in locs}
        self.assertIn('creature', names)
        self.assertTrue(all(loc.size for loc in locs))


if __name__ == '__main__':
    unittest.main()
