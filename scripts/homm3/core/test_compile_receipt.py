import os
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from homm3.core import compile_receipt as receipt
from homm3.core.cc_wrap import scan_header_deps


class CompileReceiptTests(unittest.TestCase):
    def test_content_not_timestamp_and_flags_controls_freshness(self):
        with TemporaryDirectory() as tmp:
            src, obj = Path(tmp, 'source.cpp'), Path(tmp, 'source.obj')
            src.write_text('source'); obj.write_bytes(b'object')
            stamp = src.stat()
            inputs = receipt.snapshot([src])
            receipt.publish(obj, inputs, ['/O2'])
            self.assertEqual(receipt.current(obj, flags=['/O2'], required=[src]), inputs)
            self.assertIsNone(receipt.current(obj, flags=['/O1'], required=[src]))
            self.assertIsNone(receipt.current(obj, flags=['/O2'], required=[obj]))
            src.write_text('edited')
            os.utime(src, ns=(stamp.st_atime_ns, stamp.st_mtime_ns))
            self.assertIsNone(receipt.current(obj, flags=['/O2'], required=[src]))
            with self.assertRaises(ValueError):
                receipt.publish(obj, inputs, ['/O2'])
            src.write_text('source'); obj.write_bytes(b'changed object')
            self.assertIsNone(receipt.current(obj, flags=['/O2'], required=[src]))

    def test_matches_requires_identical_inputs_flags_and_object(self):
        with TemporaryDirectory() as tmp:
            src, header, obj = Path(tmp, 'a.cpp'), Path(tmp, 'a.h'), Path(tmp, 'a.obj')
            src.write_text('source'); header.write_text('header'); obj.write_bytes(b'object')
            inputs = receipt.snapshot([src, header])
            self.assertFalse(receipt.matches(obj, inputs, ['/O2']))  # no receipt yet
            receipt.publish(obj, inputs, ['/O2'])
            os.utime(src, ns=(1, 1))  # timestamps alone never decide
            self.assertTrue(receipt.matches(obj, receipt.snapshot([src, header]), ['/O2']))
            self.assertFalse(receipt.matches(obj, inputs, ['/O1']))
            self.assertFalse(receipt.matches(obj, receipt.snapshot([src]), ['/O2']))
            header.write_text('edited')
            self.assertFalse(receipt.matches(obj, receipt.snapshot([src, header]), ['/O2']))
            header.write_text('header'); obj.write_bytes(b'tampered')
            self.assertFalse(receipt.matches(obj, inputs, ['/O2']))

    def test_retail_compile_identity_is_part_of_the_receipt(self):
        """The path CL was given and its frozen second decide the object's
        bytes and are neither an input file nor a flag."""
        with TemporaryDirectory() as tmp:
            src, obj = Path(tmp, 'a.cpp'), Path(tmp, 'a.obj')
            src.write_text('source'); obj.write_bytes(b'object')
            inputs = receipt.snapshot([src])
            retail = {'source': 'C:\\Dev\\a.cpp', 'compiled': 967772239}
            receipt.publish(obj, inputs, ['/O2'])
            self.assertTrue(receipt.matches(obj, inputs, ['/O2']))
            self.assertFalse(receipt.matches(obj, inputs, ['/O2'], retail))
            receipt.publish(obj, inputs, ['/O2'], retail)
            self.assertTrue(receipt.matches(obj, inputs, ['/O2'], retail))
            self.assertFalse(receipt.matches(obj, inputs, ['/O2']))
            self.assertFalse(receipt.matches(obj, inputs, ['/O2'], dict(retail, compiled=1)))
            # consumers that ask for the flags' object are not concerned
            self.assertEqual(receipt.current(obj, flags=['/O2'], required=[src]), inputs)

    def test_dependency_scan_reaches_original_uppercase_sdk(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            src = root / 'source.cpp'
            src.write_text('#include <bitset>\n')
            sdk = root / 'sdk'; sdk.mkdir()
            (sdk / 'BITSET').write_text('#include <xstddef>\n')
            (sdk / 'XSTDDEF').write_text('typedef unsigned int size_t;\n')
            self.assertEqual(set(scan_header_deps(src, sdk)),
                             {str(sdk / 'BITSET'), str(sdk / 'XSTDDEF')})

    def test_directory_spelling_and_include_search_order(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            sdk, later = root / 'sdk', root / 'later'
            nested = sdk / 'NESTED'
            nested.mkdir(parents=True)
            later.mkdir()
            src = root / 'source.cpp'
            src.write_text('#include <nested\\inner.h>\n#include <SHARED.H>\n')
            (nested / 'INNER.H').write_text('#include "../shared.h"\n')
            (sdk / 'SHARED.H').write_text('')
            (later / 'shared.h').write_text('')
            expected = {str(nested / 'INNER.H'), str(sdk / 'SHARED.H')}
            self.assertEqual(set(scan_header_deps(src, sdk, later)), expected)
            if not (sdk / 'shared.h').exists():
                (sdk / 'shared.h').write_text('')
                self.assertEqual(set(scan_header_deps(src, sdk, later)),
                                 expected | {str(sdk / 'shared.h')})

    def test_shared_dependency_pass_reads_headers_once_and_next_pass_sees_edits(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            first, second = root/'first.cpp', root/'second.cpp'
            common, added = root/'common.h', root/'added.h'
            for src in (first, second):
                src.write_text('#include "common.h"\n')
            common.write_text('struct Value {};\n')
            added.write_text('struct More {};\n')
            reads, read_text = [], Path.read_text
            def counted(path, *args, **kwargs):
                reads.append(path)
                return read_text(path, *args, **kwargs)
            with patch.object(Path, 'read_text', counted):
                cache = {}
                for src in (first, second):
                    self.assertEqual(scan_header_deps(src, root, cache=cache), [str(common)])
            self.assertEqual(reads.count(common), 1)
            common.write_text('#include "added.h"\n')
            self.assertEqual(set(scan_header_deps(first, root)), {str(common), str(added)})


if __name__ == '__main__':
    unittest.main()


class ReceiptConsumerTests(unittest.TestCase):
    """Every reader of cc_wrap's receipts requires only inputs cc_wrap records.

    d15206750 dropped config/units.toml from the receipt; five readers kept
    requiring it, so no object was ever current to them: exception metadata
    left every delinked target and their verifiers judged nothing.
    """
    CONSUMERS = ('delink/exception_data.py', 'verify/source_static_data.py',
                 'verify/shared_initializers.py', 'verify/source_padding.py',
                 'verify/source_initializers.py', 'verify/startup_bodies.py')

    def test_receipt_readers_compare_manifest_flags_through_object_receipt(self):
        root = Path(receipt.__file__).resolve().parents[1]
        for relative in self.CONSUMERS:
            text = (root / relative).read_text()
            self.assertNotIn('compile_receipt.current(', text, relative)
            self.assertIn('object_receipt.current(', text, relative)

    def test_receipt_readers_do_not_require_the_unit_manifest(self):
        import re
        root = Path(receipt.__file__).resolve().parents[1]
        wrapper = (root / 'core/cc_wrap.py').read_text()
        recorded = wrapper[wrapper.index('inputs = compile_receipt.snapshot(['):]
        recorded = recorded[:recorded.index('])')]
        self.assertNotIn('units.toml', recorded)
        for relative in self.CONSUMERS:
            text = (root / relative).read_text()
            for match in re.finditer(r'required = \[', text):
                block = text[match.start():text.index(']', match.end())]
                self.assertNotIn('units.toml', block, relative)

    def test_a_receipt_without_the_manifest_is_current(self):
        with TemporaryDirectory() as tmp:
            src, header, project = (Path(tmp, 'a.cpp'), Path(tmp, 'a.h'),
                                    Path(tmp, 'project.toml'))
            obj = Path(tmp, 'a.obj')
            for path in (src, header, project):
                path.write_text(path.name)
            obj.write_bytes(b'object')
            inputs = receipt.snapshot([src, header, project])
            receipt.publish(obj, inputs, ['/O2'])
            self.assertEqual(receipt.current(obj, flags=['/O2'],
                                             required=[src, header, project]), inputs)

