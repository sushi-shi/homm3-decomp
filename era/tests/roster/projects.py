"""Build standalone themes, assemble independent projects and check name resolution."""

import gzip
import json
import shutil
import struct
from pathlib import Path

from scenario import write_map
from support import HERE, command, pack, picture, project, media, require


def tiles(count):
    # Synthetic frames test the compiler only. No game files are needed.
    first = 800 + count * 17
    return (
        struct.pack('<4I768x4I', 69, 32, 32, 1, 0, count, 0, 0)
        + bytes(13 * count)
        + struct.pack(f'<{count}I', *([first] * count))
        + struct.pack('<8I', 1024, 0, 32, 32, 32, 32, 0, 0)
        + bytes(1024)
    )


def package(path, folder, feature, portrait=None):
    shutil.copytree(HERE / folder, path / 'mod')
    (path / 'features.json').write_text(json.dumps([feature]))
    if portrait:
        pics = path / 'media/pictures'
        pics.mkdir(parents=True)
        for suffix, w, h in [('', 58, 64), ('s', 32, 32)]:
            (pics / (portrait + suffix + '.png')).write_bytes(picture(w, h))


def verify(tmp, args):
    from map_units import Readback, write_source

    scouts, vaults, looks, theme = (tmp / name for name in ('scouts', 'vaults', 'looks', 'theme'))
    package(scouts, 'example', 'marsh_scouts', 'marsh')
    package(vaults, 'banks', 'reed_vault')
    package(looks, 'looks', 'town_watch', 'watch')
    board = tmp / 'test.h3m'
    write_map(board, stacks=0, hero=128, army=0, fixed=0, goal=0, banks=(0,))
    write_source(
        vaults / 'scenes/Maps/Meeting', gzip.decompress(board.read_bytes()), ['marshScout'], ['reedVault']
    )

    def refuses(message, main, *others):
        out = tmp / 'unexpected'
        try:
            project.repack(args, main, out, include=others)
        except ValueError as exc:
            require(message in str(exc), f'Expected {message}, got {exc}')
            require(not out.exists(), 'Partial build was published')
        else:
            raise AssertionError(f'Failed to reject {message}')

    combined = tmp / 'combined'
    compiled = project.repack(args, scouts, combined, include=[looks, vaults])
    require(compiled == project.repack(args, combined, tmp / 'relinked'), 'Build lost a dependency')
    reverse = project.repack(args, vaults, tmp / 'reverse', include=[scouts, looks])
    require(compiled == reverse, 'Reversed sources changed the build')
    result = Readback(gzip.decompress((combined / 'Maps/Meeting.h3m').read_bytes())).read()
    require(
        len(result.expected) == 3 and {i for _, i in result.expected} == {compiled['ids']['marshScout']},
        f'Wrong army, wandering stack or objective {result.expected}',
    )
    require(result.bank_ids == [compiled['banks']['reedVault']], 'Wrong bank')
    print('Reassembled three projects in either order. The combined project rebuilds independently.')
    refuses('Missing creature marshScout', vaults)
    (scouts / 'features.json').write_text('[]')
    refuses('Missing creature marshScout', scouts, vaults)
    (scouts / 'features.json').write_text('["marsh_scouts"]')
    (vaults / 'features.json').write_text('[]')
    refuses('Missing or disabled bank reedVault', scouts, vaults)
    (vaults / 'features.json').write_text('["reed_vault"]')
    duplicate = tmp / 'duplicate'
    shutil.copytree(vaults / 'scenes', duplicate / 'scenes')
    for f in (duplicate / 'scenes/Maps').iterdir():
        f.rename(f.with_name(f.name.lower()))
    refuses('Duplicate scenario', scouts, vaults, duplicate)
    (duplicate / 'scenes/Maps/meeting.map').unlink()
    refuses('Unpaired files', scouts, duplicate)
    (duplicate / 'scenes/Maps/unexpected.md').write_text('no')
    refuses('Unexpected scenario file', scouts, duplicate)
    print('Refused missing and disabled dependencies, repeated maps and incomplete scenarios.')
    for field, change, error in [
        ('empty', {}, 'empty appearance'),
        ('unpaired', {'portrait': 'test.pcx'}, 'both portrait sizes'),
        ('sprite', {'battle': 'test.png'}, 'invalid media name'),
        ('unknown', {'battle': 'bad.def', 'attack': 9}, 'unexpected field'),
    ]:
        feature = {
            'group': 'Art',
            'description': 'Uniforms.',
            'definitions': {'creatures': {'halberdier': {'appearance': change}}},
        }
        path = tmp / (field + '.pack')
        path.write_bytes(pack.bundle({}, {'uniforms': feature}, {}))
        command([args.linker, path, 'uniforms\n'], failure=error)
    print('Refused four malformed appearance definitions.')
    folder = theme / 'media/terrain'
    folder.mkdir(parents=True)
    for role, (_, count) in media.TILES.items():
        (folder / (role + '.def')).write_bytes(tiles(count))
    published = tmp / 'art'
    project.repack(args, theme, published)
    lod = (published / 'resources/content.lod').read_bytes()
    keys = [media.LOD.unpack_from(lod, 92 + i * media.LOD.size)[0].rstrip(b'\0').decode() for i in range(17)]
    require(keys == sorted(media.FRAMES), f'Missing terrain layers {keys}')
    print('Linked ten terrain, four river and three road layers with no gameplay project.')
    bad = tmp / 'duplicate_media'
    (bad / 'media/sprites').mkdir(parents=True)
    (bad / 'media/sprites/GRASTL.DEF').write_bytes(tiles(79))
    refuses('Two files supply grastl.def', scouts, theme, bad)
    (bad / 'media/sprites/GRASTL.DEF').unlink()
    (bad / 'media/sprites/Marsh.Pcx').write_bytes(struct.pack('<III3x', 3, 1, 1))
    refuses('Two files supply marsh.pcx', scouts, bad)
    (folder / 'grass.def').write_bytes(tiles(46))
    refuses('79 tiles', scouts, theme)
    (folder / 'grass.def').write_bytes(tiles(79)[:800])
    refuses('Incomplete frame table', scouts, theme)
    (folder / 'grass.def').rename(folder / 'green.def')
    refuses('Unknown terrain layer', scouts, theme)
    if hasattr(Path, 'symlink_to'):
        try:
            (folder / 'grass.def').symlink_to('green.def')
        except OSError:
            pass
        else:
            refuses('Unexpected link', scouts, theme)
    print('Refused conflicting resources, bad tile counts, truncated directories and unknown roles.')
