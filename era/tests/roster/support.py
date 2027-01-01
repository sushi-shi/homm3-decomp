"""Build test packs with the public author tools."""

import csv
import json
import struct
import subprocess
import sys
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
ERA = HERE.parents[1]
sys.path.insert(0, str(ERA))
import media as media  # noqa: E402
import pack as pack  # noqa: E402
import project as project  # noqa: E402


def require(ok, message):
    if not ok:
        raise AssertionError(message)


def command(args, *, failure=None, **options):
    result = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, **options)
    if failure:
        require(
            result.returncode > 0 and failure in result.stdout, f'Expected {failure!r}. Got {result.stdout}'
        )
    else:
        require(result.returncode == 0, f'{args[0]} returned {result.returncode}\n{result.stdout}')
    return result.stdout


def build(linker, source, dest, selected, additions=(), *, analyzer='luau-analyze', preset=None):
    args = [
        sys.executable,
        '-B',
        ERA / 'pack.py',
        '--source',
        source,
        '--analyzer',
        analyzer,
        '--linker',
        linker,
        '--output',
        dest / 'era.pack',
        '--profile',
        dest / 'era.cfg',
        '--roster',
        dest / 'roster.tsv',
    ]
    for root in additions:
        args.extend(('--add', root))
    if preset:
        args.extend(('--preset', preset))
    for feature in selected:
        args.extend(('--enable', feature))
    command(args)
    with (dest / 'roster.tsv').open() as file:
        rows = list(csv.DictReader(file, delimiter='\t'))
    for row in rows:
        if row['creature'] == 'marshScout':
            require(row['adventure'] == 'avwpike.def', 'Wrong map sprite')
    return {row['creature']: int(row['id']) for row in rows}


def picture(width, height):
    # A flat blue fixture to test the portrait loader without external art.
    def chunk(tag, b):
        return struct.pack('>I', len(b)) + tag + b + struct.pack('>I', zlib.crc32(tag + b))

    raw = (b'\0' + b'\x11\x55\x77' * width) * height
    return (
        b'\x89PNG\r\n\x1a\n'
        + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0))
        + chunk(b'IDAT', zlib.compress(raw))
        + chunk(b'IEND', b'')
    )


def one_module(tmp, key, data):
    root = tmp / key
    (root / 'source').mkdir(parents=True)
    (root / 'source/units.json').write_text(json.dumps(data))
    return root
