"""Check Rust against local native RMG reference tables; no Rust output becomes an oracle.

The tables are captured with the C++ oracle on decomp-complete-4.0
(`homm3 rmg rainbow`, the same schema); this branch only reads them.

python -m homm3.rmg.corpus --help
"""
from __future__ import annotations

import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import re
import select
import sqlite3
import struct
import subprocess
import time

from .cases import FIELDS

SCHEMA = 1
MODES = ('retail', 'hotfix')
ARCHIVES = ('h3bitmap.lod', 'h3sprite.lod', 'h3ab_bmp.lod', 'h3ab_spr.lod')


def packed(value):
    return json.dumps(value, sort_keys=True, separators=(',', ':'))


def digest(path):
    with Path(path).open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def assets(data):
    # Native loose resources can override archives. Include them, and detect
    # both additions and removals rather than only checking previously used files.
    files = {}
    for p in data.iterdir():
        if p.is_file() and p.suffix.lower() not in ('.snd', '.vid'):
            key = p.name.lower()
            if key in files:
                raise ValueError(f'ambiguous asset name: {p.name}')
            files[key] = digest(p)
    if not set(ARCHIVES) <= files.keys():
        raise ValueError('missing required installation archives')
    return files


def replay(case, mode):
    behavior = 'hotfix'
    if mode == 'retail':
        if case['heapByte'] is None:
            raise ValueError('retail replay requires a controlled allocation fill')
        signed_stack = struct.unpack('<i', struct.pack('<I', case['stackWord']))[0]
        # This is the frozen harness policy, not a general engine default.
        behavior = (f"retail {case['stackWord']} {case['heapByte']} "
                    f"{int(case['heapByte'] != 0)} {signed_stack} none")
    return (f"homm3-rmg-replay 2 seed {case['seed']} behavior {behavior} seats "
            + ' '.join(map(str, case['isHumanSeat'])) + ' towns '
            + ' '.join(map(str, case['townType']))
            + f" shape {case['width']} {case['height']} {case['levels']} players "
            + ' '.join(str(case[k]) for k in FIELDS[3:7]) + ' settings '
            + ' '.join(str(case[k]) for k in FIELDS[7:]) + '\n')


def database(root):
    db = sqlite3.connect(root / 'references.sqlite3', timeout=30)
    db.execute('PRAGMA journal_mode=WAL')
    db.executescript('''
        CREATE TABLE IF NOT EXISTS metadata (key TEXT PRIMARY KEY, value TEXT NOT NULL);
        CREATE TABLE IF NOT EXISTS requests (
            ordinal INTEGER PRIMARY KEY, name TEXT UNIQUE NOT NULL,
            input_sha256 TEXT NOT NULL, input_json TEXT NOT NULL);
        CREATE INDEX IF NOT EXISTS request_hash_lookup ON requests(input_sha256);
        CREATE TABLE IF NOT EXISTS results (
            mode TEXT NOT NULL, ordinal INTEGER NOT NULL REFERENCES requests(ordinal),
            outcome TEXT NOT NULL, reference_json TEXT NOT NULL,
            PRIMARY KEY(mode, ordinal));
    ''')
    return db


def manifest(root):
    value = json.loads((root / 'manifest.json').read_text())
    if value['schema'] != SCHEMA:
        raise ValueError('unsupported corpus schema')
    return value


def validate_environment(root, data):
    info = manifest(root)
    if assets(data) != info['assets']:
        raise ValueError('installation assets differ from this corpus')
    return info


def status(args):
    info = manifest(args.out)
    with database(args.out) as db:
        counts = {mode: dict(db.execute('SELECT outcome,count(*) FROM results WHERE mode=? '
                                       'GROUP BY outcome', (mode,))) for mode in MODES}
    value = dict(requests_per_mode=info['cases'], modes=counts,
                 missing={mode: info['cases'] - sum(counts[mode].values()) for mode in MODES})
    print(json.dumps(value, indent=2), flush=True)
    return value


class Runner:
    def __init__(self, executable, data, log, timeout):
        self.process = subprocess.Popen([str(executable), str(data)], stdin=subprocess.PIPE,
            stdout=subprocess.PIPE, stderr=log, bufsize=0)
        self.pending = bytearray()
        self.timeout = timeout

    def read(self, count=None):
        deadline = time.monotonic() + self.timeout
        while (len(self.pending) < count if count is not None else b'\n' not in self.pending):
            wait = deadline - time.monotonic()
            if wait <= 0 or not select.select([self.process.stdout], [], [], wait)[0]:
                raise TimeoutError('Rust replay runner timed out')
            chunk = os.read(self.process.stdout.fileno(), 65536)
            if not chunk:
                raise ValueError('Rust replay runner exited unexpectedly')
            self.pending.extend(chunk)
        end = count if count is not None else self.pending.index(b'\n') + 1
        result = bytes(self.pending[:end])
        del self.pending[:end]
        return result

    def run(self, case, mode):
        self.process.stdin.write(replay(case, mode).encode())
        fields = self.read().decode().strip().split(' ', 3)
        if fields[0] == 'ok':
            count = int(fields[2])
            if not 0 <= count <= 64 * 1024 * 1024:
                raise ValueError('invalid runner output size')
            raw = self.read(count)
            return dict(status='ok', rng=int(fields[1]), size=len(raw), request=fields[3],
                        sha256=hashlib.sha256(raw).hexdigest())
        if fields[0] != 'error':
            raise ValueError('invalid runner response')
        request, message = fields[3].split(' ', 1)
        return dict(status='error', rng=None if fields[1] == 'none' else int(fields[1]),
                    stage=fields[2], request=request, message=message)

    def close(self):
        self.process.stdin.close()
        try:
            self.process.wait(timeout=3)
        except subprocess.TimeoutExpired:
            self.process.kill()
            self.process.wait()


def verdict(case, native, rust, mode):
    if native['status'] not in ('generated', 'rejected'):
        return 'native-fault'
    if rust['status'] == 'ok':
        return 'equal' if native['status'] == 'generated' and all(
            rust[k] == native[k] for k in ('rng', 'size', 'request', 'sha256')) else 'mismatch'
    if (mode == 'hotfix' and native['code'] == 3 and rust['stage'] == 'Towns'
        and rust['message'].endswith('hotfix requires owned starting towns for all requested players')
        and all(rust[k] == native[k] for k in ('rng', 'request'))):
        return 'matching-rejection'
    if mode == 'retail':
        if rust['stage'] == 'Selection' and re.search(
            r'(rmg\.txt|template) row (323|329): unassigned player zone writes before '
            r'(retail|native) player-slot arrays',
            rust['message']):
            return 'typed-unassigned-player-zone'
        match = re.search(r'x: (-?\d+), y: (-?\d+).*level: (Surface|Underground)', rust['message'])
        if (rust['stage'] == 'Rivers' and 'placement accesses missing cell' in rust['message'] and match
            and int(match[1]) == case['width'] and int(match[2]) == case['height'] - 1
            and match[3] == ('Surface' if case['levels'] == 1 else 'Underground')):
            return 'typed-coast-one-past'
    return 'mismatch'


def check(args):
    validate_environment(args.out, args.data)
    counts = Counter()
    args.report.parent.mkdir(parents=True, exist_ok=True)
    with database(args.out) as db, args.report.open('x') as report, \
         args.report.with_suffix('.log').open('x') as log:
        runner = Runner(args.runner.resolve(), args.data, log, args.timeout)
        try:
            rows = db.execute('SELECT name,input_json,reference_json FROM requests JOIN results '
                              'USING(ordinal) WHERE mode=? AND ordinal>=? ORDER BY ordinal LIMIT ?',
                              (args.mode, args.start, args.limit))
            for name, case, native in rows:
                if args.name and name not in args.name:
                    continue
                case, native = json.loads(case), json.loads(native)
                rust = runner.run(case, args.mode) if native['status'] in ('generated', 'rejected') else None
                result = verdict(case, native, rust, args.mode)
                counts[result] += 1
                report.write(packed(dict(name=name, verdict=result, native=native, rust=rust)) + '\n')
                report.flush()
                if sum(counts.values()) % 100 == 0 or result == 'mismatch':
                    print(packed(counts), flush=True)
                if result == 'mismatch' and not args.keep_going:
                    break
        finally:
            runner.close()
    if not counts:
        raise ValueError('no captured references matched the selection')
    summary = dict(mode=args.mode, counts=counts, runner_sha256=digest(args.runner),
                   corpus_manifest_sha256=digest(args.out / 'manifest.json'))
    args.report.with_suffix('.summary.json').write_text(json.dumps(summary, indent=2) + '\n')
    print(json.dumps(summary, indent=2))
    return int(bool(counts['mismatch']))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', type=Path, required=True, help='local corpus directory')
    commands = parser.add_subparsers(dest='command', required=True)
    commands.add_parser('status')
    run = commands.add_parser('check', help='compare Rust with stored references without Wine')
    run.add_argument('--mode', choices=MODES, required=True)
    run.add_argument('--data', type=Path, required=True)
    run.add_argument('--runner', type=Path, required=True)
    run.add_argument('--report', type=Path, required=True)
    run.add_argument('--start', type=int, default=0)
    run.add_argument('--limit', type=int, default=100000)
    run.add_argument('--name', action='append')
    run.add_argument('--timeout', type=float, default=90)
    run.add_argument('--keep-going', action='store_true')
    args = parser.parse_args()
    args.out = args.out.resolve()
    if hasattr(args, 'data'):
        args.data = args.data.resolve()
    for field in ('limit', 'timeout'):
        if hasattr(args, field) and getattr(args, field) <= 0:
            parser.error(f'{field} must be positive')
    if getattr(args, 'start', 0) < 0:
        parser.error('start must be nonnegative')
    result = {'status': status, 'check': check}[args.command](args)
    return result if type(result) is int else 0


if __name__ == '__main__':
    raise SystemExit(main())
