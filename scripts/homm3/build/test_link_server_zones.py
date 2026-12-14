"""Prefix-scoped wineserver time zone discovery, without starting Wine."""
import ctypes
import errno
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from homm3.build import link


def record(*env, executable=b"/Wine/bin/wineserver"):
    argv = [b"wineserver", b"TZ=argument", b"", b"WINEPREFIX=/argument"]
    return (struct.pack("=i", len(argv)) + executable + b"\0\0\0"
            + b"\0".join(argv + list(env)) + b"\0\0TZ=trailer\0")


class ServerZonesTest(unittest.TestCase):
    def test_only_server_environment_fields_survive(self):
        raw = record(b"OTHER=value", b"TZ=UTC", b"WINEPREFIX=/a b=c",
                     b"NOT_TZ=other", b"invalid")
        self.assertEqual(link._darwin_server_env(raw),
                         {"WINEPREFIX": "/a b=c", "TZ": "UTC"})
        self.assertEqual(link._darwin_server_env(record()), {})
        self.assertEqual(link._darwin_server_env(
            record(b"TZ=UTC", executable=b"/other/wineserver-helper")), {})

    def test_invalid_header_or_truncated_arguments(self):
        for raw in (b"", struct.pack("=i", -1) + b"wineserver\0",
                    struct.pack("=i", 2) + b"wineserver\0incomplete"):
            with self.assertRaises(ValueError):
                link._darwin_server_env(raw)

    @patch.object(link.sys, "platform", "darwin")
    @patch("ctypes.CDLL")
    @patch.object(link.subprocess, "run")
    def test_own_servers_selected_by_resolved_prefix(self, run, libc):
        with tempfile.TemporaryDirectory() as tmp:
            prefix = Path(tmp) / "Héros = 3"
            prefix.mkdir()
            alias = Path(tmp) / "alias"
            alias.symlink_to(prefix)
            selected = b"WINEPREFIX=" + os.fsencode(alias)
            records = {
                11: record(selected, b"TZ=UTC"),
                12: record(b"WINEPREFIX=/other", b"TZ=other"),
                13: record(selected, executable=b"/Wine/bin/wineserver64"),
                14: record(b"TZ=unknown"),
                15: record(b"WINEPREFIX=" + os.fsencode(prefix), b"TZ=local"),
            }

            def sysctl(mib, count, buf, size, new, length):
                self.assertEqual((list(mib[:2]), count, new, length), ([1, 49], 3, None, 0))
                cap = ctypes.cast(size, ctypes.POINTER(ctypes.c_size_t))
                self.assertEqual(cap[0], len(buf))
                if mib[2] == 10:
                    return -1
                raw = records[mib[2]]
                buf[:len(raw)] = raw
                cap[0] = len(raw)
                return 0

            libc.return_value.sysctl.side_effect = sysctl
            run.return_value = subprocess.CompletedProcess([], 0, b"10\n11\n12\n13\n14\n15\n")
            with patch("ctypes.get_errno", return_value=errno.ESRCH):
                self.assertEqual(link._server_zones(prefix), ["UTC", None, "local"])
            run.assert_called_once_with(
                ["/usr/bin/pgrep", "-u", str(os.geteuid()), "-x", link._DARWIN_WINESERVER],
                stdout=subprocess.PIPE)

            # An unrelated non-UTC server must never trigger a restart.
            run.return_value = subprocess.CompletedProcess([], 0, b"11\n12\n14\n")
            with patch.object(link, "_wine_server_of") as stop, \
                    patch.object(link.shutil, "which", return_value=None):
                link.utc_wineserver(prefix)
                stop.assert_not_called()

    @patch.object(link.sys, "platform", "darwin")
    @patch("ctypes.CDLL")
    @patch.object(link.subprocess, "run")
    def test_no_server_is_distinct_from_discovery_failure(self, run, libc):
        run.return_value = subprocess.CompletedProcess([], 1, b"")
        self.assertEqual(link._server_zones(Path("/prefix")), [])
        libc.assert_not_called()
        run.return_value = subprocess.CompletedProcess([], 3, b"")
        with self.assertRaises(subprocess.CalledProcessError):
            link._server_zones(Path("/prefix"))
        run.return_value = subprocess.CompletedProcess([], 0, b"123\n")
        libc.return_value.sysctl.return_value = -1
        with patch("ctypes.get_errno", return_value=errno.EPERM), \
                self.assertRaises(PermissionError):
            link._server_zones(Path("/prefix"))

    @patch.object(link.sys, "platform", "darwin")
    @patch("ctypes.CDLL")
    @patch.object(link, "_darwin_server_pids", side_effect=[[123], []])
    def test_permission_error_for_a_just_exited_pid(self, pids, libc):
        libc.return_value.sysctl.return_value = -1
        with patch("ctypes.get_errno", return_value=errno.EPERM):
            self.assertEqual(link._server_zones(Path("/prefix")), [])
        self.assertEqual(pids.call_count, 2)

    @patch.object(link.sys, "platform", "linux")
    @patch.object(link.subprocess, "run")
    def test_linux_still_reads_proc(self, run):
        with tempfile.TemporaryDirectory() as tmp:
            proc = Path(tmp) / "123"
            proc.mkdir()
            (proc / "exe").symlink_to("/usr/bin/wineserver")
            (proc / "environ").write_bytes(b"WINEPREFIX=/prefix\0TZ=UTC\0")
            with patch.object(Path, "iterdir", return_value=iter([proc])):
                self.assertEqual(link._server_zones(Path("/prefix")), ["UTC"])
        run.assert_not_called()
