"""Check how the linker validates opt-in generation for named sites."""

import json

from support import ERA, HERE, build, command, pack


def verify(tmp, args):
    source = HERE / 'wilderness'
    entry = source / 'scouts/land.json'
    row = json.loads(entry.read_text())['country_roads']['definitions']['landmarks']['roadPost']
    draw = row['site']['generation']
    for i, (change, error) in enumerate(
        [
            (dict(weight=0), 'integer'),
            (dict(zoneLimit=5), 'integer'),
            (dict(terrains=['water']), 'needs land'),
            (dict(terrains=['grass', 'grass']), 'repeated site terrain'),
        ]
    ):
        post = dict(row, site=dict(row['site'], generation={**draw, **change}))
        feature = dict(group='Posts', description='One place.', definitions={'landmarks': {'post': post}})
        bad = tmp / f'bad{i}.pack'
        bad.write_bytes(pack.bundle({}, {'post': feature}, {}))
        command([args.linker, bad, 'post\n'], failure=error)
    package = tmp / 'package'
    build(args.linker, ERA / 'rules', package, ['country_roads'], [source], analyzer=args.analyzer)
    print('Linked named bank and landmark draws. Rejected invalid weights, limits and terrains.')
