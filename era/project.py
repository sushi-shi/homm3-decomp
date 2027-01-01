#!/usr/bin/env python3
"""Build a playable profile from the editable sources. No installer is needed."""

import argparse
import csv
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ENGINE = Path(__file__).resolve().parents[1]
SOURCE = ('mod', 'scenes', 'media')


def projects(root):
    """The first project and a flat list of independently scoped companion projects."""
    yield root
    parts = root / 'parts'
    check(not parts.is_symlink(), f'Unexpected link {parts}')
    if parts.exists():
        for directory in sorted(parts.iterdir()):
            check(
                directory.is_dir() and not directory.is_symlink() and not (directory / 'parts').exists(),
                f'Expected a project in {directory}',
            )
            yield directory


def read_features(root):
    path = root / 'features.json'
    if not path.exists() and not (root / 'mod').exists():
        return []
    value = json.loads(path.read_text(encoding='utf-8'))
    check(
        isinstance(value, list) and all(isinstance(s, str) for s in value),
        f'Expected an array of feature names in {path}',
    )
    return value


def copy_project(src, dest):
    check(any((src / d).is_dir() for d in SOURCE), f'No mod, scenes or media in {src}')
    dest.mkdir(parents=True)
    for name in (*SOURCE, 'features.json'):
        path = src / name
        check(not path.is_symlink(), f'Unexpected link {path}')
        if not path.exists():
            continue
        if name == 'features.json':
            shutil.copyfile(path, dest / name)
        else:
            # Do not dereference links while copying a tree supplied by the author.
            shutil.copytree(path, dest / name, symlinks=True)
            for item in (dest / name).rglob('*'):
                check(not item.is_symlink(), f'Unexpected link {src / item.relative_to(dest)}')


def check(test, why):
    if not test:
        raise ValueError(why)


def digest(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def hashes(folder):
    return {f.name: digest(f) for f in sorted(folder.glob('*.h3m'))}


def arguments(parser):
    parser.add_argument('--engine', type=Path, default=ENGINE)
    parser.add_argument('--linker', type=Path)
    parser.add_argument('--analyzer', default='luau-analyze')


def tools(args):
    args.engine = args.engine.resolve(strict=True)
    if not args.linker:
        args.linker = args.engine / 'build/runtime' / ('EraLink.exe' if sys.platform == 'win32' else 'EraLink')
    args.linker = args.linker.resolve(strict=True)
    sys.path[:0] = [str(args.engine / 'era'), str(args.engine / 'tools')]
    if not shutil.which(args.analyzer):
        raise SystemExit('Missing luau-analyze. See README.md for the pinned analyzer.')


def compile_project(args, root, additions=(), enable=()):
    from map_units import compile_scenes
    from media import package_media
    import pack
    import domains

    package = root / 'pack'
    sources = list(projects(root))
    features = [name for source in sources for name in read_features(source)]
    roots = [source / 'mod' for source in sources if (source / 'mod').exists()]
    roots.extend(additions)
    if not roots:
        # A visual theme can run by itself, with no custom scripts or enabled options.
        roots = [pack.ROOT]
    cmd = [
        sys.executable,
        '-B',
        args.engine / 'era/pack.py',
        '--source',
        roots[0],
        '--analyzer',
        args.analyzer,
        '--linker',
        args.linker,
        '--output',
        package / 'era.pack',
        '--profile',
        package / 'era.cfg',
        '--roster',
        package / 'roster.tsv',
    ]
    for directory in roots[1:]:
        cmd.extend(('--add', directory))
    for feature in [*features, *enable]:
        cmd.extend(('--enable', feature))
    subprocess.run(cmd, check=True)
    with (package / 'roster.tsv').open() as file:
        catalog = {
            row['creature']: (int(row['id']), row['adventure']) for row in csv.DictReader(file, delimiter='\t')
        }
    _, modules = pack.collect(roots)
    selected = set(features) | set(enable)
    banks = pack.bank_ids(modules)
    landmarks = pack.landmark_ids(modules)
    # Reserve IDs in disabled features but refuse to compile a map that needs one.
    creatures = {
        name: (value, '')
        for name, value in domains.CREATURE.names.items()
        if value >= 0 and name not in domains.CREATURE.ends
    }
    encounters = {
        name: value for name, value in domains.BANK.names.items() if value >= 0 and name not in domains.BANK.ends
    }
    sites = {
        name: (value, None)
        for name, value in domains.LANDMARK.names.items()
        if value >= 0 and name not in domains.LANDMARK.ends
    }
    for key, module in modules.items():
        if not selected.intersection(module.get('with', [key])):
            continue
        definitions = module.get('definitions', {})
        for name in definitions.get('roster', {}):
            creatures[name] = catalog[name]
        for name, row in definitions.get('banks', {}).items():
            if 'kind' not in row:
                encounters[name] = banks[name]
        for name, row in definitions.get('landmarks', {}).items():
            sites[name] = (landmarks[name], row['site'])
    (package / 'banks.tsv').write_text('bank\tid\n' + ''.join(f'{k}\t{v}\n' for k, v in banks.items()))
    (package / 'landmarks.tsv').write_text('landmark\tid\n' + ''.join(f'{k}\t{v}\n' for k, v in landmarks.items()))
    for source in sources:
        scenes = source / 'scenes'
        if scenes.exists():
            for child in scenes.iterdir():
                check(child.name in ('Maps', 'demo') and child.is_dir(), f'Unknown scenario group {child}')
        for group in ('Maps', 'demo'):
            compile_scenes(scenes / group, root / group, creatures, encounters, sites)

    package_media(root / 'media', root / 'resources', include=[s / 'media' for s in sources[1:]])
    manifest = dict(
        ids={name: row[0] for name, row in catalog.items()},
        banks=banks,
        landmarks=landmarks,
        pack_sha256=digest(package / 'era.pack'),
        maps_sha256=hashes(root / 'Maps'),
        demo_sha256=hashes(root / 'demo'),
        resources_sha256={p.name: digest(p) for p in sorted((root / 'resources').glob('content.*'))},
    )
    (root / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    return manifest


def repack(args, source, out, *, additions=(), enable=(), include=()):
    sources = [s for parent in (source, *include) for s in projects(parent.expanduser().resolve(strict=True))]
    out = out.expanduser().resolve()
    check(not out.exists(), f'Destination exists at {out}')
    check(
        not any((source / name) in out.parents for source in sources for name in (*SOURCE, 'parts')),
        'Choose a destination outside the sources',
    )
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        target = Path(tmp) / 'new'
        for i, project in enumerate(sources):
            copy_project(project, target if i == 0 else target / 'parts' / f'{i:04d}')
        manifest = compile_project(args, target, additions=additions, enable=enable)
        target.rename(out)
    return manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        'source', type=Path, help='Directory with mod, features.json and optional media and scenes'
    )
    parser.add_argument('out', type=Path, help='New directory for an independent build')
    parser.add_argument('--include', type=Path, default=[], action='append', help='Another complete project')
    parser.add_argument('--add', type=Path, default=[], action='append', help='Additional rule package')
    parser.add_argument('--enable', action='append', default=[], help='Extra feature for this run')
    arguments(parser)
    args = parser.parse_args()
    try:
        tools(args)
        repack(args, args.source, args.out, additions=args.add, enable=args.enable, include=args.include)
    except subprocess.CalledProcessError as e:
        raise SystemExit(e.returncode) from e
    except (OSError, ValueError, shutil.Error) as e:
        parser.error(str(e))
    print(f'Playable profile in {args.out}')


if __name__ == '__main__':
    main()
