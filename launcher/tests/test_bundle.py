"""Release packaging tests use generated headers, never player files."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import bundle

APP = b"H3ERA_HOME\0H3ERA_PROFILE\0"
PACK = b"ERA-LUAU-2 123\nmod example 1 10\n--!strict\n"


def pe(*, dll=False):
    data = bytearray(128)
    data[:2] = b"MZ"
    data[60] = 64
    struct.pack_into("<4sH16xHH", data, 64, b"PE\0\0", 0x14C, 0x2000 if dll else 0, 0x10B)
    return bytes(data) + b"EraOpenRulesV2\0"


def elf():
    data = bytearray(128)
    data[:7] = b"\x7fELF\x02\x01\x01"
    struct.pack_into("<H", data, 18, 62)
    struct.pack_into("<Q", data, 32, 64)
    struct.pack_into("<HH", data, 54, 56, 1)
    loader = b"/nix/store/fake/lib/ld-linux-x86-64.so.2\0"
    struct.pack_into("<I4xQ16xQ", data, 64, 3, 128, len(loader))
    return bytes(data) + loader + APP


class Bundle(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(prefix="ERA release ")
        self.addCleanup(tmp.cleanup)
        self.game = Path(tmp.name)
        self.release = self.game / "New build/ERA.zip"
        self.app = self.game / "era-launcher.exe"
        self.app.write_bytes(pe() + APP)
        profile = "H3ERA_PROFILE\0".encode("utf-16le")
        marker = b"H3ERA-SCHEMA:123\0"
        (self.game / "H3ERA.EXE").write_bytes(pe() + profile + marker)
        (self.game / "EraLuau.dll").write_bytes(pe(dll=True) + marker)
        (self.game / "era.pack").write_bytes(PACK)

    def contents(self, platform="windows"):
        with patch.object(bundle, "checked_scripts", return_value=(bytearray(PACK), ["example"])), \
                patch.object(bundle, "cargo_notices", return_value={}):
            return bundle.payload(platform, self.app, self.game)

    def test_only_selected_binaries_and_notices_are_distributed(self):
        for file in ("Data/H3bitmap.lod", "HEROES3.EXE", "era.cfg", "era.log", "Games/Save.GM1",
                     "launcher.json", "playing.lock", "mss32.dll", "Maps/Private.h3m"):
            path = self.game / file
            path.parent.mkdir(exist_ok=True)
            path.write_bytes(b"private")
        files = self.contents()
        self.assertEqual({name for name in files if "/" not in name}, {
            "H3ERA.EXE", "EraLuau.dll", "era.pack", "era-launcher.exe", "PLAYING.md"
        })
        self.assertIn("licenses/Luau.txt", files)
        self.assertIn("licenses/fonts/LiberationFonts.txt", files)
        self.assertNotIn(b"private", files.values())
        bundle.bundle(self.release, files)
        original = self.release.read_bytes()
        bundle.bundle(self.release, files)
        self.assertEqual(original, self.release.read_bytes())
        with ZipFile(self.release) as archive:
            hashes = archive.read("H3ERA/SHA256SUMS").decode().splitlines()
            self.assertEqual(len(hashes), len(files))
            for line in hashes:
                digest, name = line.split("  ")
                self.assertEqual(hashlib.sha256(archive.read("H3ERA/" + name)).hexdigest(), digest)

    def test_linux_modes_and_fallback_for_nix_binaries(self):
        self.app.write_bytes(elf())
        files = self.contents("linux")
        self.assertNotIn("era-launcher.exe", files)
        self.assertIn(b"/lib64/ld-linux-x86-64.so.2", files["Play.sh"])
        self.assertIn(b'"$PWD/era-launcher"', files["Play.sh"])
        bundle.bundle(self.release, files)
        with ZipFile(self.release) as archive:
            for name in ("Play.sh", "era-launcher"):
                self.assertEqual(archive.getinfo("H3ERA/" + name).external_attr >> 16, 0o100755)
        with self.assertRaises(ValueError):
            self.contents("windows")

    def test_truncated_elf_interpreter_is_rejected(self):
        data = bytearray(elf())
        struct.pack_into("<Q", data, 96, len(data) + 1)
        self.app.write_bytes(data)
        with self.assertRaisesRegex(ValueError, "ELF interpreter"):
            self.contents("linux")

    @unittest.skipUnless(sys.platform.startswith("linux"), "uses the Linux shell")
    def test_linux_fallback_preserves_paths_and_arguments_with_spaces(self):
        self.app.write_bytes(elf())
        script = self.contents("linux")["Play.sh"]
        wrapper = self.game / "Play.sh"
        wrapper.write_bytes(script.replace(b"/lib64/ld-linux-x86-64.so.2", b"./loader"))
        loader = self.game / "loader"
        loader.write_text('#!/bin/sh\nprintf "%s\\n" "$H3ERA_GAME_DIR" "$@"\n', encoding="utf-8")
        loader.chmod(0o755)
        with patch.dict("os.environ", {"H3ERA_GAME_DIR": ""}):
            output = subprocess.check_output(["sh", wrapper, "test value"], text=True)
        self.assertEqual(output.splitlines(), [
            str(self.game), str(self.game / "era-launcher"), "test value"
        ])

    def test_mixed_builds_and_user_config_disguised_as_example_are_rejected(self):
        for file, bad in [
            ("H3ERA.EXE", pe() + b"H3ERA-SCHEMA:123\0"),
            ("EraLuau.dll", pe(dll=True) + b"H3ERA-SCHEMA:124\0"),
            ("era.pack", PACK + b"-- older build"),
        ]:
            with self.subTest(file=file):
                path = self.game / file
                original = path.read_bytes()
                path.write_bytes(bad)
                with self.assertRaises(ValueError):
                    self.contents()
                path.write_bytes(original)
        template = self.game / "era.example"
        template.write_text("example 1\n", encoding="utf-8")
        with self.assertRaises(ValueError):
            self.contents()
        template.write_text("# Enable one feature per line. Order is immaterial.\n# example\n",
                            encoding="utf-8")
        self.assertIn("era.example", self.contents())

    def test_unrelated_archives_stay_intact(self):
        path = self.game / "saves.zip"
        with ZipFile(path, "w") as archive:
            archive.writestr("Save.GM1", b"private")
        with self.assertRaises(ValueError):
            bundle.bundle(path, self.contents())
        with ZipFile(path) as archive:
            self.assertEqual(archive.read("Save.GM1"), b"private")

    def test_notices_follow_runtime_dependencies_and_include_all_embedded_fonts(self):
        packages = []
        for name in ("test_only", "epaint_default_fonts", "nested"):
            path = self.game / name
            path.mkdir()
            (path / "LICENSE").write_text(f"Licence of {name}", encoding="utf-8")
            packages.append(dict(id=name, name=name, manifest_path=str(path / "Cargo.toml"),
                                 license="MIT", version="1.0"))
        fonts = self.game / "epaint_default_fonts/fonts"
        fonts.mkdir()
        for filename in bundle.FONTS:
            (fonts / filename).write_text("Font licence", encoding="utf-8")

        def dep(name, kind=None):
            return dict(pkg=name, dep_kinds=[dict(kind=kind)])

        nodes = [
            dict(id="app", deps=[dep("test_only", "dev"), dep("epaint_default_fonts")]),
            dict(id="epaint_default_fonts", deps=[dep("nested")]),
            dict(id="nested", deps=[]),
        ]
        data = dict(resolve=dict(nodes=nodes, root="app"), packages=packages)
        with patch.object(bundle.subprocess, "run") as cargo:
            cargo.return_value.stdout = json.dumps(data)
            cargo.return_value.returncode = 0
            files = bundle.cargo_notices("x86_64-unknown-linux-gnu")
            self.assertIn("--offline", cargo.call_args.args[0])
        self.assertEqual(len(files), 1 + len(bundle.FONTS))
        notices = files["licenses/Rust-dependencies.txt"]
        self.assertIn(b"Licence of nested", notices)
        self.assertNotIn(b"test_only", notices)


if __name__ == "__main__":
    unittest.main()
