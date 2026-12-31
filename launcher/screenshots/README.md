# Pictures of the launcher and the game

```sh
launcher/screenshots/make.sh                  # all of them, about two minutes
launcher/screenshots/make.sh launcher town    # the launcher and one script
```

This builds the game with the [test driver](../../docs/hd-testing.md) and
the launcher, and replaces the pictures. It needs Linux with Nix, `cargo`,
and `~/.config/homm3/tests.toml` with the folders of the installed game and
of the HD mod, which are only read. Look at the pictures before you commit
them.

The launcher runs in a virtual display with folders of neutral names. The
game plays the scripts of
[tests/game/scripts/shots](../../tests/game/scripts/shots) with the variants
of the suite `shots` in [suites.toml](../../tests/game/suites.toml). The
game's pictures are its own screen, pixel for pixel. The two of the filters
are what a display of 1600 x 1200 shows; a script cannot take them, so they
stay as they are.

| Picture | Script | Variant |
| --- | --- | --- |
| `launcher`, `tweaks`, `launcher-settings` | (the launcher) | |
| `adventure-map` | `adventure-map` | `1280x720` |
| `battle` | `battle` | `1280x720` |
| `town` | `town` | `1280x720` |
| `exchange` | `exchange` | `1280x720` |
| `hero` | `hero` | `1280x720` |
| `quest-log` | `quest-log` | `1280x720` |
| `hero-picker` | `hero-picker` | `800x600` |
| `spell-book` | `spell-book` | `800x600` |
| `mirrored-surface`, `mirrored-underground` | `mirrored-map` | `mirrored` |
| `filter-none`, `filter-fsr` | (taken from a display) | |

[PR.md](PR.md) shows them all with their captions. Put the commit that holds
the pictures in place of `<commit>` in its links.
