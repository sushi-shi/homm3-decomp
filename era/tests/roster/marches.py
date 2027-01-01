"""Link a wandering band with orders and a handler for arrival."""

from support import ERA, HERE, build


def verify(tmp, args):
    package = tmp / 'package'
    build(args.linker, ERA / 'rules', package, ['border_watch'], [HERE / 'marches'], analyzer=args.analyzer)
    print('Linked a patrol with a BandArrived handler.')
    build(
        args.linker,
        ERA / 'rules',
        tmp / 'lessons',
        ['emerald_tower', 'weekly_lessons'],
        [HERE / 'lessons'],
        analyzer=args.analyzer,
    )
    print('Linked Emerald Tower with a custom time limit and surcharge.')
