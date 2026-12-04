"""Retained library bodies must join by class, element and overload."""
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from homm3.retail_labels import source


class EmittedLibraryClaimTests(unittest.TestCase):
    def test_equal_size_bodies_bind_to_their_own_symbols(self):
        claims = [
            ("STD_CONSTRUCT, widget_ptr", "?_Construct@std@@YIXPAPAVwidget@@ABQAV2@@Z"),
            ("CLASS_DTOR, CDPlayAddressElement_CAutoArray",
             "??1?$CAutoArray@VCDPlayAddressElement@@@@UAE@XZ"),
            ("CLASS_DTOR, CDPlaySession_CAutoArray",
             "??1?$CAutoArray@VCDPlaySession@@@@UAE@XZ"),
            ("VBASE_DTOR, istrstream", "??_Distrstream@std@@QAEXXZ"),
            ("VBASE_DTOR, ostrstream", "??_Dostrstream@std@@QAEXXZ"),
            ("DEQUE_DTOR, CNetMsg_ptr", "??1?$deque@PAVCNetMsg@@V?$allocator@PAVCNetMsg@@@std@@@std@@QAE@XZ"),
            ("CHAR_TRAITS_ASSIGN, char", "?assign@?$char_traits@D@std@@SAXAADABD@Z"),
        ]
        groups = {}
        for _, name in reversed(claims):
            groups.setdefault(source._demangle_key(name), []).append((name, 20))
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "library.cpp"
            path.write_text("\n".join(f"VA_COMPGEN({0x401000 + i * 0x20:#x}, 20, {claim})"
                                      for i, (claim, _) in enumerate(claims)))
            rows = source.scan_file(path, {0x1000 + i * 0x20 for i in range(len(claims))})
        with patch.object(source, "_base_authority_scan", return_value=(groups, {})):
            source.join_unit("library", rows)
        self.assertEqual([r.get("joined") for r in rows], [name for _, name in claims])

    def test_character_assignment_excludes_the_fill_overload(self):
        self.assertNotEqual(source._demangle_key("?assign@?$char_traits@D@std@@SAPADPADID@Z"),
                            "char@char_traits_assign")
