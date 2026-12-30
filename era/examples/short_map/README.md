# A map rule in a few lines

Keep the hero's Learning bonus. Limit the base award to 2,000 experience,
even when a separate pack makes a Learning Stone more valuable to an
experienced hero.

[The mod](adventure/lessons.json) subscribes to the number that a Learning Stone
teaches, and [one line of Luau](adventure/lessons.luau) limits it. The normal visit
marks the stone used. The low priority lets every other rule speak first.

From the repository root, after [building the tools](../../README.md#build-from-the-repository-root),
run

```sh
python3 era/pack.py --add era/examples/short_map \
  --output build/short/era.pack --profile build/short/era.cfg \
  --enable veteran_students --enable short_lessons
```

With Veteran Students, a level 5 hero gets 1,400 before Learning and a
level 15 hero would get 2,400. The limit affects only the second hero.
Changing the order of the two names has no effect. Removing the limit
restores the full reward when starting a new game with that selection.
The example stays outside all shipped presets.
