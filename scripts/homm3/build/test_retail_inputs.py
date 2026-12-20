"""The contracts of homm3.build.retail_inputs (the clean tree's
tools/retail_inputs.py): its manifests read back to their text, the
placeholders it writes are the formats the manifest lists, and, with the
pinned executables staged, the manifests are theirs, the import libraries
built from the manifest are the ones their import tables give, and a
placeholder differs from the program's own picture only in its palette and
pixels."""
import struct
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from homm3.build import retail_inputs as tool
from homm3.clean import build_files
from homm3.core.common import HOMM3_DIR as ROOT
from homm3.projects import model

MANIFESTS = {Path(target).name: ROOT / source for source, target in build_files.MANIFESTS}


def _images() -> dict[str, dict]:
    return build_files.images_table(ROOT, model.workspace(standalone=True))


def _rows(name: str, image: str, path: str | None = None) -> list[dict]:
    return [row for row in tool.read_manifest(MANIFESTS[name])
            if row["image"] == image and (path is None or row["file"] == path)]


class ManifestTest(unittest.TestCase):
    def test_round_trip(self):
        for name, path in MANIFESTS.items():
            self.assertEqual(tool.manifest_text(name, tool.read_manifest(path)),
                             path.read_text(), name)

    def test_placeholders_parse_back_to_their_rows(self):
        for image, spec in _images().items():
            script = (ROOT / spec["script"]).read_text(encoding="latin-1")
            files = tool.placeholder_files(script, _rows(tool.FORMATS_MANIFEST, image))
            self.assertEqual(list(files), tool.named_files(script))
            kinds = tool._kinds(script)
            for path, blob in files.items():
                rows = [{"image": image, "file": path, **row}
                        for row in tool.file_formats(kinds[path], blob)]
                self.assertEqual(rows, _rows(tool.FORMATS_MANIFEST, image, path), path)


def _staged() -> dict[str, Path] | None:
    images = _images()
    found = {image: ROOT / "build/orig" / spec["program"] for image, spec in images.items()}
    return found if all(path.is_file() for path in found.values()) else None


@unittest.skipUnless(_staged(), "the pinned executables are not staged in build/orig")
class PinnedTest(unittest.TestCase):
    def test_the_manifests_are_the_executables(self):
        self.assertEqual(build_files.manifest_problems(ROOT), [])

    def test_libraries_from_the_manifest_are_the_import_tables(self):
        data = _staged()["game"].read_bytes()
        table = tool.import_table(data)
        rows = _rows(tool.IMPORTS_MANIFEST, "game")
        vendor = _images()["game"]["vendor"]
        with tempfile.TemporaryDirectory() as scratch:
            built = tool.vendor_libraries(rows, vendor, Path(scratch) / "manifest")
            for library in built:
                # The derivation from the import table the tool used before
                # the manifest: every import at its hint, the library-only
                # names behind them.
                dll = next(name for name in table if Path(name).stem.lower() == library.stem)
                hints = {name: hint for name, hint in table[dll]}
                for name, hint in tool.LIBRARY_ONLY.get(dll.lower(), {}).items():
                    hints.setdefault(name, hint)
                expected = tool.write_long_library(Path(scratch) / library.name, dll, hints)
                self.assertEqual(library.read_bytes(), expected.read_bytes(), library.name)
                self.assertEqual(list(hints.items()),
                                 [(row["name"], row["hint"]) for row in rows
                                  if row["dll"] == dll])
            # VC6's short format receives the same DLL names and hints.
            calls = []
            with mock.patch.object(tool, "short_library",
                                   lambda path, dll, hints, librarian: calls.append(
                                       (dll, hints))):
                tool.vendor_libraries(rows, vendor, Path(scratch) / "short", Path("lib"))
            self.assertEqual([dll for dll, _hints in calls], ["binkw32.dll", "IFC20.dll"])
            for dll, hints in calls:
                self.assertEqual(hints, {name: hint for name, hint in table[dll]}
                                 | tool.LIBRARY_ONLY.get(dll.lower(), {}))

    def test_placeholders_differ_only_in_palettes_and_pixels(self):
        for image, spec in _images().items():
            script = (ROOT / spec["script"]).read_text(encoding="latin-1")
            own = tool.staged_files(script, tool.resource_leaves(_staged()[image].read_bytes()))
            placeholders = tool.placeholder_files(script, _rows(tool.FORMATS_MANIFEST, image))
            for path, blob in placeholders.items():
                self.assertEqual(len(blob), len(own[path]), path)
                if blob[:2] == b"BM":
                    headers = [(0, 14 + 40)]
                else:
                    count = struct.unpack_from("<H", blob, 4)[0]
                    headers = [(0, 6 + 16 * count)] + [
                        (offset, offset + 40) for offset in
                        (struct.unpack_from("<I", blob, 6 + 16 * index + 12)[0]
                         for index in range(count))]
                for start, end in headers:
                    self.assertEqual(blob[start:end], own[path][start:end], path)


if __name__ == "__main__":
    unittest.main()
