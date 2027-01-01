# Field notes

Heroes with Wisdom gain practice by completing a spell order in battle.
They can also click the experience icon on their hero sheet and choose
**Study the field notes**. Each study session costs 10 spell points and
100 movement. Crossing five practice points earns one permanent Knowledge.
Each hero graduates once.

Run these commands from the repository root after [building the rule
tools](../../README.md#build-from-the-repository-root).

```sh
python3 era/pack.py --add era/examples/field_notes --output build/extra/era.pack
python3 era/pack.py --source era/examples/field_notes --output build/solo/era.pack \
    --profile build/solo/era.cfg --preset Era
```

The first pack adds **Field Notes** under **Research**. Enable it in a
fresh profile. The second pack has one rule and one modded preset. Use
a separate copy of the game bundle for each pack. Keep the matching
DLL and executable together, and keep the original bundle to resume
existing saves.

Read [the four attachments](study/research.json) beside
[the behavior](study/notebook.luau).

* `SpellCast` counts a spell of the hero or of the hero's army. If the
  player fights the battle again, the saved numbers of the hero go back to
  what they were before it, so an attempt that was undone teaches nothing.
* `HeroFought` graduates the hero when the fight is over. A battle can take
  a hero from four points to six, so the rule asks for at least five.
* `HeroServices` puts the study session behind the experience icon, and
  `ServiceChosen` asks, takes the price and adds the point.

The points and the graduation are named fields of `State.hero`. Another mod
that opens the field `field_notes.practice` can grant
practice too. To try a change, raise `goal`, update the description and
rebuild the pack.
