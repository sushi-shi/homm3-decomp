"""Receipt readers judge objects against manifest flags as cc_wrap ran them."""
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from homm3.core import compile_receipt, object_receipt


class ObjectReceiptTests(unittest.TestCase):
    def test_precompiled_header_file_is_not_a_flag_difference(self):
        with TemporaryDirectory() as tmp:
            src, obj = Path(tmp, 'a.cpp'), Path(tmp, 'a.obj')
            src.write_text('source'); obj.write_bytes(b'object')
            inputs = compile_receipt.snapshot([src])
            manifest = ['/O2', '/YX']
            compile_receipt.publish(obj, inputs, [*manifest, r'/FpZ:\build\a.pch'])
            self.assertEqual(object_receipt.current(obj, flags=manifest, required=[src]), inputs)
            self.assertIsNone(object_receipt.current(obj, flags=['/O1', '/YX'], required=[src]))
            self.assertIsNone(object_receipt.current(
                obj, flags=[*manifest, '/Fpother.pch'], required=[src]))
            src.write_text('edited')
            self.assertIsNone(object_receipt.current(obj, flags=manifest, required=[src]))

    def test_plain_compile_and_missing_receipt(self):
        with TemporaryDirectory() as tmp:
            src, obj = Path(tmp, 'a.cpp'), Path(tmp, 'a.obj')
            src.write_text('source'); obj.write_bytes(b'object')
            self.assertIsNone(object_receipt.current(obj, flags=['/O2'], required=[src]))
            inputs = compile_receipt.snapshot([src])
            compile_receipt.publish(obj, inputs, ['/O2'])
            self.assertEqual(object_receipt.current(obj, flags=['/O2'], required=[src]), inputs)

    def test_cc_wrap_adds_only_the_pch_file(self):
        from homm3.core import cc_wrap
        flags, _pch, _writes = cc_wrap.precompiled_header(['/O2', '/Fpnamed.pch', '/YX'], 'a.obj')
        self.assertTrue(object_receipt.same_flags(flags, ['/O2', '/Fpnamed.pch', '/YX']))


if __name__ == "__main__":
    unittest.main()
