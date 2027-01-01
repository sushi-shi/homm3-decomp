"""Check named locations, map references and entrances."""

import csv
import gzip
import json
import shutil

from scenario import write_map
from support import HERE, command, pack, project, require


def verify(tmp, args):
    from map_units import Readback, write_source

    src = tmp / 'source'
    # Exercise the actual example first, then add a controlled board and test observer.
    source = HERE.parents[1] / 'examples/river_post'
    demo = project.repack(args, source, tmp / 'standalone')
    require(list(demo['landmarks']) == ['riverPost'], 'Expected the River Post example')
    shutil.copytree(source, src)
    shutil.copytree(HERE / 'places', src / 'mod', dirs_exist_ok=True)
    (src / 'features.json').write_text('["ferry_posts","verify_posts"]')
    example = json.loads((src / 'mod/rivers/post.json').read_text())['ferry_posts']['definitions'][
        'landmarks'
    ]
    row = example['riverPost']
    for i, (new, error) in enumerate(
        [
            (dict(row, name=''), 'name'),
            (dict(row, site={'sprite': 'abc.def', 'footprint': ['.@', '@.']}), 'one entrance'),
            (dict(row, site={'sprite': 'abc.def', 'footprint': ['l@']}), 'invalid site footprint'),
            (dict(row, site={'sprite': '../abc.def', 'footprint': ['@']}), 'invalid media name'),
        ]
    ):
        feature = dict(group='Posts', description='Post.', definitions={'landmarks': {'post': new}})
        bad = tmp / f'bad{i}.pack'
        bad.write_bytes(pack.bundle({}, {'post': feature}, {}))
        command([args.linker, bad, 'post\n'], failure=error)
    print('Refused four invalid landmark declarations.')
    old = tmp / 'map.h3m'
    write_map(old, stacks=0, hero=128, landmarks=[0])
    write_source(src / 'scenes/Maps/Across', gzip.decompress(old.read_bytes()), [], landmarks=['riverPost'])
    for count in (1, 367, 719):
        more = {}
        for i in range(0, count - 1, 100):
            more[f'posts_{i}'] = dict(
                description='Extra locations.',
                definitions={
                    'landmarks': {
                        f'annex{j}': dict(row, name=f'Post {j}') for j in range(i, min(i + 100, count - 1))
                    }
                },
            )
        if more:
            (src / 'mod/rivers/scale.json').write_text(json.dumps(more))
            (src / 'features.json').write_text(json.dumps(['ferry_posts', 'verify_posts', *more]))
        dest = tmp / f'build{count}'
        info = project.repack(args, src, dest)
        expected = pack.domains.LANDMARK.names['count'] + count - 1
        require(info['landmarks']['riverPost'] == expected, 'Wrong global site number')
        with (dest / 'pack/landmarks.tsv').open() as f:
            names = {r['landmark']: int(r['id']) for r in csv.DictReader(f, delimiter='\t')}
        require(names == info['landmarks'], 'Wrong landmark manifest')
        scenario = dest / 'Maps/Across.h3m'
        result = Readback(gzip.decompress(scenario.read_bytes())).read()
        mask = ((1 << 48) - 1 - (0xC0C0 << 32)).to_bytes(6, 'little') + (1 << 46).to_bytes(6, 'little')
        require(result.landmarks == [(expected, b'avxbnk10.def' + mask)], f'Bad footprint {result.landmarks}')
        print(f'Linked {count} landmarks and read back the named entrance at {expected}.')
    (src / 'features.json').write_text('["verify_posts"]')
    try:
        project.repack(args, src, tmp / 'disabled')
    except ValueError as exc:
        require('disabled landmark riverPost' in str(exc), str(exc))
    else:
        raise AssertionError('The scenario must require the site')
