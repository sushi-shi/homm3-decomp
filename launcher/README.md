# ERA Launcher

The launcher is a native Rust application using egui, eframe and wgpu.
For an extracted release, see [Playing the game](PLAYING.md). The launcher
needs the [game build](../README.md#build) and the [Luau runtime and script
pack](../era/README.md#build-from-the-repository-root) from this branch.

## Build and run

Use Rust 1.89 or newer and run these commands from the repository root.
On Windows, use the Rust MSVC target with its linker and the Windows SDK.
Linux needs Wine with 32-bit support and a Vulkan or OpenGL desktop.

```sh
cargo build --manifest-path launcher/Cargo.toml --release --locked
cargo run --manifest-path launcher/Cargo.toml --release --locked
```

On NixOS the [development shell](shell.nix) supplies the display libraries,
Wine and Rust. A build made inside that shell also looks up its display
libraries when started outside the shell.

```sh
nix-shell launcher/shell.nix --run 'cargo run --manifest-path launcher/Cargo.toml --release --locked'
```

The launcher can live beside `H3ERA.EXE` or stay in `launcher/target/release`.
It finds the repository's `build/src/Game` folder, common GOG and Wine
installations, and the registered Windows game. `H3ERA_GAME_DIR` and
`H3ERA_ASSETS_DIR` add absolute paths to the detected folders. On Linux
`WINEPREFIX` selects the prefix. **Installation** lets you review detected
paths, enter a location manually, or choose another Wine executable.

- **ERA build** holds `H3ERA.EXE`, `EraLuau.dll` and `era.pack`. Use a
  matching set. After rebuilding, click **Scan again**. If the saved build
  folder is gone, the launcher looks for a matching package on startup or
  rescan. It preserves existing folders, including pack-only previews.
- **Heroes III Complete** is the installed game directory containing `Data`,
  `Maps` and the media DLLs. The launcher checks the
  [required archives](../era/README.md#launcher-profiles) before Play.
- **Wine** on Linux lets you select an [800 × 600 desktop or direct
  launch](PLAYING.md#linux-display). The desktop uses
  `wine explorer /desktop=H3ERA,800x600` and the mapped Windows executable
  path. Direct launch passes one absolute Unix path to Wine or your wrapper.
- **Wide panels (1280 × 720)** passes `H3ERA_WIDE_BATTLES=1` to an ERA game
  and enlarges the Wine desktop if selected. Classic and Vanilla clear
  that variable for the game and use the original desktop size.
- **Apply changes** saves the settings. With just the pack you can already
  inspect and edit profiles. The game requires the complete installation.

## Optional resources and themes

The launcher searches the Complete installation’s `Data` and `Mods` first,
then `resources/Mods` under [profile storage](PLAYING.md#profiles-and-saves).
Set `H3ERA_RESOURCES` to an existing absolute directory to override that
resources location, including a read-only Nix store path. An invalid
override blocks scripted games. Vanilla does not require these resources.

The launcher looks for each optional theme file independently at startup.
Use these locations in order of precedence.

1. An absolute directory in `H3ERA_THEME_DIR`.
2. The `theme` folder under profile storage.
3. The `theme` folder inside the resources directory described above.

Use the prefix `era`, `vanilla`, `wog`, `advanced` or `released` for the
corresponding preset. The presets of the mods use the ERA background when
their own background is missing, while retaining their own labels and emblems.
The built-in art and fonts fill any other gaps. For example, an ERA theme
can provide the following files.

| File | Display |
| --- | --- |
| `era-background.png` | Right-hand scene including the title, ideally 4∶3 |
| `era-title.png` | Name above the crest |
| `era-emblem.png` | Large crest above Play |
| `era-tab.png` | Small preset icon |
| `mm_texture.png` | Tiled background for presets, scripts and installation |
| `icon_mm.png`, `settings.png` | Shared Mod Manager and gear icons |
| `NotoSans-Regular.ttf`, `NotoSans-ExtraBold.ttf` | Shared topic and button fonts |

Restart the launcher after changing files. Images may be up to 4096 pixels
on each side and 24 MiB on disk. Font files may be up to 4 MiB each.

## Choose rules

Start with [the preset descriptions and controls](PLAYING.md#choose-a-profile).
The launcher reads byte-counted records and feature descriptions from
`era.pack`. There is no separate list of enabled features to maintain in
Rust. Rules may require expansion media or exclude one another. The
launcher reports those constraints before starting the game. The compiled
runtime validates the selected combination on load.

Use a separate `H3ERA_HOME` for this build. Vanilla omits `era.cfg`.
Each other profile stores its selection in that file. Keep the matching
build and pack for saved games. The launcher can also inspect archived
V1 packs for comparisons. The runtime shipped here reads V2 packs.

## Verify and package

```sh
cd launcher
cargo test --locked
cargo clippy --locked --all-targets -- -D warnings
```

The tests drive egui with mouse and keyboard events in temporary installations.
They check settings, dependencies and menu layout, including checkbox spacing
at 830×560, 1024×640 and 1280×800.
After the [integration build](../era/README.md#verification-without-the-game-ui),
run `cargo test --locked -- --include-ignored` on Linux. For the extra
archive author test also build `EraSpec` in `build/runtime` and put
`luau-analyze` on PATH. The tests read the installed pack, validate
individual selections and presets with `EraLink`, and exercise
`EraIntegration.exe --check-profile --check-media` under Wine with
synthetic Complete archives and expanded creature portraits.

To assemble a local ZIP, build the release launcher for the selected
platform and run the matching command from the repository root. Packaging
reads Cargo's local dependency cache for license notices. Run the package
checks from the same directory with `python3 -m unittest discover -s launcher/tests`.

```sh
python3 launcher/bundle.py --platform linux --output build/H3ERA-Linux.zip
python3 launcher/bundle.py --platform windows --output build/H3ERA-Windows.zip
```

The built-in theme uses an [original landscape and emblems](art/) generated
for this launcher. The preset cards use the same scenes and emblems as the
Play screen. The cards use [built-in landscapes](src/art.rs) when a theme
has no scene for a preset.
The [Heroes Launcher interface](https://heroes3wog.net/how-to-install-and-setup-heroes-launcher-with-era-3-wake-of-gods/)
inspired the layout. The bundled Liberation Serif, Liberation Serif Bold
and Liberation Sans Bold fonts (2.1.5) use the
[SIL Open Font License](fonts/OFL.txt).
