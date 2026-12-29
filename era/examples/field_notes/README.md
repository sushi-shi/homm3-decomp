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

Read [the three attachments](content/research.json) beside
[the behavior](behaviors/notebook.luau).

* `castOrder` handles a spell cast by a hero or the hero's army. It can
  request practice. The game holds the points until battle settlement.
  A rematch discards the attempt.
* `training` offers the study session. The game checks both pools before
  offering the lesson and again at confirmation. Declining spends nothing.
* `gain` sees the actual practice interval. Finishing a battle can take
  a hero from four points to six, so testing equality with five would
  miss a graduation. The game stores one boolean for this rule on the
  hero. Both ways to earn practice close after graduation.

The practice track belongs to the hero. Another mod that grants practice
also contributes to this threshold. The graduation flag belongs only to
this attachment. To try a change, raise the threshold in both comparisons
in `graduate`, update the description and rebuild the pack.

With the matching integration executable, tables, DLL and either pack
in an isolated game directory, run `EraIntegration.exe rule_field_notes`.
The group exercises refusal, stale confirmation, exact payment, retry,
abandonment, save and reload, a skipped threshold and a second hero.
