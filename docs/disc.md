# Game disc and installed archives

The game uses the installed Complete data by default. Configure with
`-DHOMM3_CHECK_GAME_DISC=ON` to build the original CD version of the
startup checks. In Visual C++ 6.0, define `HOMM3_CHECK_GAME_DISC=1` in the
game project. In Visual Studio, set [`Homm3CheckGameDisc=1`](visual-studio.md#settings).
Rebuild the game after changing the setting.

Both builds check the game directory and `DATA\H3BITMAP.LOD`, load the
required resource archives and keep the main menu's free-space check.
Complete reads `Video.vid`, `heroes3.snd`, `h3ab_ahd.vid` and
`h3ab_ahd.snd` from the installed `DATA` directory in either mode.

The default returns `CD_ROM_NOT_REQUIRED` (7) for a valid installation.
That is the result the GOG release uses to keep the full menu available.
GOG returns 7 before the directory check and still tries the two optional
disc archives on its default drive. The engine keeps the directory check
and confines those drive accesses to the CD build.

With the HD data folder either build also looks for the disc's archives,
`heroes3.vid` and `heroes3.snd`, in `_HD3_Data\CD Data`. The folder is
empty in a new HD installation. A film or sound that the archives in
`DATA` lack is then taken from there.

## Manual checks

- Start the default build from a complete installation with no disc. Check
  that Single Scenario, Campaign, Tutorial, Hot Seat and Host are available
  and that the menu plays music and movies.
- Run the CD build without a disc. After the drive scan, the menu should
  warn once and omit those choices. With a matching disc, the full menu
  should return. An older edition should produce its own warning.
- In a disposable copy of the installation, move `DATA\Video.vid` aside
  and try each build. Both should report the missing movie archive and
  stop. Restore the file before checking the other startup paths.
