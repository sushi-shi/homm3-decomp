"""The resource stage rebuilds every binary file a script names from retail."""
import struct
import unittest

from homm3.build.resources import (bitmap_file, cursor_container, icon_container,
                                   staged_files)


def leaf(rtype, name, data):
    return {"type": rtype, "name": name, "language": 0x409, "data": data}


DIB = struct.pack("<IiiHHIIiiII", 40, 2, 2, 1, 1, 0, 8, 0, 0, 0, 0) + b"\0" * 8 + b"\xff" * 8
CURSOR = struct.pack("<HH", 3, 4) + DIB
RETAIL = [
    leaf(1, 6, CURSOR),
    leaf(12, 219, struct.pack("<HHH", 0, 2, 1) + struct.pack("<HHHHIH", 32, 64, 1, 1,
                                                                  len(CURSOR), 6)),
    leaf(3, 1, DIB),
    leaf(14, 128, struct.pack("<HHH", 0, 1, 1) + struct.pack("<BBBBHHIH", 2, 2, 2, 0, 1, 1,
                                                                  len(DIB), 1)),
    leaf(2, 132, DIB),
]


class StageTest(unittest.TestCase):
    def test_bitmap_gains_the_file_header_rc_strips(self):
        data = bitmap_file(RETAIL, 132)
        self.assertEqual(data[:2], b"BM")
        self.assertEqual(data[14:], DIB)
        self.assertEqual(struct.unpack_from("<I", data, 10)[0], 14 + 40 + 4 * 2)

    def test_cursor_moves_its_hotspot_into_the_directory(self):
        data = cursor_container(RETAIL, 219)
        self.assertEqual(struct.unpack_from("<HHH", data, 0), (0, 2, 1))
        width, height, _c, _r, x, y, size, offset = struct.unpack_from("<BBBBHHII", data, 6)
        self.assertEqual((width, height, x, y, size, offset), (32, 32, 3, 4, len(DIB), 22))
        self.assertEqual(data[22:], DIB)

    def test_icon_by_name(self):
        self.assertEqual(icon_container(RETAIL, 128)[-len(DIB):], DIB)
        with self.assertRaises(ValueError):
            icon_container(RETAIL, 129)

    def test_script_statements_name_the_staged_files(self):
        script = ('128 ICON DISCARDABLE "res\\\\Editor.ico"\n'
                  '219 CURSOR  DISCARDABLE     "res\\\\cursor219.cur"\n'
                  '132 BITMAP "res\\\\Splash.bmp"\n'
                  '100 DIALOG 0, 0, 10, 10\nBEGIN\n'
                  '    ICON            "HEROES", -1, 8, 19, 20, 20\nEND\n')
        files = staged_files(script, RETAIL)
        self.assertEqual(sorted(files), ["res\\Editor.ico", "res\\Splash.bmp",
                                         "res\\cursor219.cur"])


if __name__ == "__main__":
    unittest.main()
