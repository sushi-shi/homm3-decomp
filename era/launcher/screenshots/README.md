# Pictures of the launcher and the game

The description of the pull request shows these. To take them again, build
the [game](../../../README.md#build), the [rules](../../README.md) and the
[launcher](../README.md), then run

```sh
era/launcher/screenshots/make.sh "/path/to/Heroes III Complete"
```

Add `launcher`, `wog` or `classes` to take only a part. The script needs
Linux with Nix. It plays without sound in virtual displays and only
reads the installed game. An HD mod there is left out: the pictures show the
rules alone, on their screen of 1280 × 720.

The scenes come from a [small mod](scenes/heroes/picture_scenes.luau). A
digit on the adventure map prepares one:

| Key | Scene |
| --- | --- |
| 1 | The hero gets ten skills, artifacts, a trained army with banners, a Commander of level 15 and a Henchman |
| 2 | The hero fights 14 Ghost Dragons |
| 3 | The map is shown, with landmarks of WoG on open ground |

The starting town is random on this map, so the hero and the army differ
each time.

[PR.md](PR.md) has the captions. `![name](text)` in it stands for a picture of
this folder and its alternative text.
