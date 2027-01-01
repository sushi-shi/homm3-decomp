"""Assemble the artwork and sound effects for a rule project."""

from pathlib import Path
from struct import Struct, pack, unpack_from
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED
import re
import zlib

LOD = Struct('<16sIIII')
SND = Struct('<40sII')

# The renderer owns the filenames and uses fixed frame ranges for shoreline
# and junction variants. Keep those assumptions out of the author's project.
TILES = {
    'dirt': ('dirttl', 46),
    'sand': ('sandtl', 24),
    'grass': ('grastl', 79),
    'snow': ('snowtl', 79),
    'swamp': ('swmptl', 79),
    'rough': ('rougtl', 79),
    'subterranean': ('subbtl', 79),
    'lava': ('lavatl', 79),
    'water': ('watrtl', 33),
    'rock': ('rocktl', 48),
    'clear_river': ('clrrvr', 13),
    'icy_river': ('icyrvr', 13),
    'muddy_river': ('mudrvr', 13),
    'lava_river': ('lavrvr', 13),
    'dirt_road': ('dirtrd', 17),
    'gravel_road': ('gravrd', 17),
    'cobblestone_road': ('cobbrd', 17),
}
FRAMES = {name + '.def': frames for name, frames in TILES.values()}


def check(test, why):
    if not test:
        raise ValueError(why)


def archive_bytes(entries, *, sound=False):
    """Pack in case-insensitive lookup order, independent of the source directory."""
    header = pack('<I', len(entries)) if sound else pack('<4sII80x', b'LOD\0', 200, len(entries))
    pos = len(header) + len(entries) * (SND if sound else LOD).size
    index, chunks = [], []
    check(len({k.lower() for k in entries}) == len(entries), 'Duplicate resource names')
    for name in sorted(entries, key=str.lower):
        blob = entries[name]
        check(re.fullmatch(r'[a-zA-Z0-9_]+(?:\.[a-z]+)?', name) and 0 < len(name) <= 15, f'Bad name {name}')
        if sound:
            packed = blob
            index.append(SND.pack(name.upper().encode(), pos, len(blob)))
        else:
            packed = zlib.compress(blob, 9)
            if len(packed) >= len(blob):
                packed = blob
            index.append(LOD.pack(name.encode(), pos, len(blob), 0, len(packed) if packed is not blob else 0))
        pos += len(packed)
        chunks.append(packed)
    return b''.join([header, *index, *chunks])


def write_zip(path, pictures):
    with ZipFile(path, 'x') as z:
        for name, blob in sorted(pictures.items()):
            check(re.fullmatch(r'[a-z0-9_]+\.pcx', name), f'Bad portrait name {name}')
            # The engine resolves a Data/Pcx/<stem>.png as <stem>.pcx.
            info = ZipInfo(f'Data/Pcx/{name[:-4]}.png')
            z.writestr(info, blob, compress_type=ZIP_DEFLATED)


# The archives have separate engine readers. References to pictures use
# the PCX name. The source file is a PNG. Sound effects use extensionless keys.
GROUPS = {'sprites': ('.def', '.msk', '.pcx'), 'pictures': ('.png',), 'sounds': ('.wav',), 'terrain': ('.def',)}


def key_for(group, path):
    key = path.name.lower()
    if group == 'terrain':
        role = path.stem.lower()
        check(role in TILES and key.endswith('.def'), f'Unknown terrain layer {path.name}')
        return TILES[role][0] + '.def'
    check(re.fullmatch(r'[a-z0-9_]+\.[a-z]+', key) and len(key) <= 15, f'Invalid media file name {path.name}')
    check(path.suffix.lower() in GROUPS[group], f'Unexpected file in {group} - {path.name}')
    if group == 'sounds':
        return key[:-4]
    if group == 'pictures':
        return key[:-4] + '.pcx'
    return key


def write_sources(folder, sprites, pictures, sounds, *, terrain=None):
    """Emit an editable media directory from an importer. It must be new."""
    folder.mkdir()
    if terrain:
        base = folder / 'terrain'
        base.mkdir()
        for role, blob in terrain.items():
            check(role in TILES, f'Unknown terrain layer {role}')
            (base / (role + '.def')).write_bytes(blob)
    for group, items in [('sprites', sprites), ('pictures', pictures), ('sounds', sounds)]:
        base = folder / group
        base.mkdir()
        for key, blob in items.items():
            filename = key
            if group == 'sounds':
                filename += '.wav'
            if group == 'pictures':
                filename = key[:-4] + '.png'
            check(
                Path(filename).name == filename and key_for(group, Path(filename)) == key.lower(),
                f'Invalid {group} key {key}',
            )
            with (base / filename.lower()).open('xb') as f:
                f.write(blob)


def validate(path, data):
    """Catch the common mistakes before a project is published. Game readers still validate the contents."""
    suffix = path.suffix.lower()
    if suffix == '.png':
        ok = (
            len(data) >= 33
            and data[:16] == b'\x89PNG\r\n\x1a\n\x00\x00\x00\rIHDR'
            and all(0 < n <= 8192 for n in unpack_from('>2I', data, 16))
        )
    elif suffix == '.wav':
        ok = data[:4] == b'RIFF' and data[8:12] == b'WAVE'
    elif suffix == '.msk':
        ok = len(data) == 14 and 1 <= data[0] <= 8 and 1 <= data[1] <= 6
    elif suffix == '.def':
        ok = len(data) >= 800 and 64 <= unpack_from('<I', data)[0] <= 73
    else:
        size, width, height = unpack_from('<III', data) if len(data) >= 12 else (0, 0, 0)
        ok = (
            0 < width <= 8192
            and 0 < height <= 8192
            and (
                (size == width * height and len(data) == size + 780)
                or (size == width * height * 3 and len(data) == size + 12)
            )
        )
    check(ok, f'Unexpected header or size in {path.name}')


def tile_frames(path, data, count):
    check(
        unpack_from('<4I', data) == (69, 32, 32, 1) and unpack_from('<2I', data, 784) == (0, count),
        f'{path.name} requires one set of {count} tiles of 32 by 32 pixels',
    )
    start = 800 + count * 17
    check(
        len(data) >= start
        and all(start <= pos <= len(data) - 32 for pos in unpack_from(f'<{count}I', data, 800 + count * 13)),
        f'Incomplete frame table for {path.name}',
    )


def package_media(folder, dest, *, include=()):
    """Build archives for a fresh profile. Reject case aliases and conflicting providers."""
    dest.mkdir()
    archives = {key: {} for key in ('sprites', 'sounds', 'pictures')}
    providers = {}
    for folder in (folder, *include):
        if not folder.exists():
            continue
        check(folder.is_dir() and not folder.is_symlink(), 'Expected a media directory')
        for base in sorted(folder.iterdir()):
            group = base.name
            check(group in GROUPS and base.is_dir() and not base.is_symlink(), f'Unexpected media entry {base}')
            files = archives['sprites' if group == 'terrain' else group]
            for path in sorted(base.iterdir()):
                key = key_for(group, path)
                if key in providers:
                    raise ValueError(f'Two files supply {key} - {providers[key]} and {path}')
                providers[key] = path
                check(
                    path.is_file() and not path.is_symlink() and 0 < path.stat().st_size <= 32 * 1024**2,
                    f'Expected a regular media file of at most 32 MiB at {path}',
                )
                files[key] = path.read_bytes()
                validate(path, files[key])
                if key in FRAMES:
                    tile_frames(path, files[key], FRAMES[key])
    for group, files in archives.items():
        if not files:
            continue
        check(len(files) < 65536, f'Too many files in {group}')
        if group == 'pictures':
            write_zip(dest / 'content.zip', files)
        elif group == 'sounds':
            (dest / 'content.snd').write_bytes(archive_bytes(files, sound=True))
        else:
            (dest / 'content.lod').write_bytes(archive_bytes(files))
