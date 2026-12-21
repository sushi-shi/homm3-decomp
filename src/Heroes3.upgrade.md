# Upgrade report: Heroes3.dsw -> Heroes3.sln

## Engine settings

The `Release|Win32` projects for Heroes3, both editors and ResourceManager
select C++17 with toolset `v143`. Victor and zlib use C. The Visual C++ 6
workspace and its `.dsp` files have separate compiler settings.

To try the game from a Visual Studio 2022 developer prompt at the root of
the checkout, prepare the icon and import libraries and build the project.

```bat
python tools\retail_inputs.py --game
msbuild src\Game\Heroes3.vcxproj /t:Build /p:Configuration=Release /p:Platform=Win32
```

For local game options, add an item definition inside the `Project` element
of `$(UserRootDir)\Microsoft.Cpp.Win32.user.props`. This sheet is shared
with other projects. Replace the example path with the full path to your
game project to limit the setting to one checkout.

```xml
<ItemDefinitionGroup Condition="'$(MSBuildProjectFullPath)' == 'C:\games\homm3\src\Game\Heroes3.vcxproj'">
  <ClCompile>
    <PreprocessorDefinitions>HOMM3_CHECK_GAME_DISC=1;%(PreprocessorDefinitions)</PreprocessorDefinitions>
  </ClCompile>
</ItemDefinitionGroup>
```

This example enables the [physical CD check](../docs/disc.md) for Heroes3.
To enable the [optional fixes](../docs/optional-fixes.md), define
`HOMM3_FIX_BUGS=1` consistently in Heroes3, both editors, ResourceManager
and Victor. Set either macro to `0` or remove it and rebuild to restore
its default.

## Conversion caveats

Native Visual Studio compilation and linking remain unverified. The
original project conversion identified these compatibility issues.

- A current compiler does not accept Visual C++ 6 source unchanged. A
  variable declared in a `for` statement was visible behind the loop;
  `<iostream.h>`, `<fstream.h>` and the other pre-standard stream headers no
  longer exist; `wchar_t` is a built-in type now, not `unsigned short`;
  templates, `typename` and name lookup follow the standard.
- Projects that use MFC were written against MFC 4.2. The current MFC has
  other signatures, removed classes and other library names.
- The runtime libraries changed: there is no single-threaded C runtime
  (`/ML`, `LIBC.LIB`), and library names a project lists or excludes by hand
  (`LIBC`, `MSVCRT`, `nafxcw`) may no longer name what it meant.
- A current linker and MSBuild add what Visual C++ 6 never did where the
  project is silent: address-space randomization, data-execution prevention,
  safe exception handlers, an embedded manifest, buffer security checks,
  SSE2 code generation.
- The files were written without Visual Studio or MSBuild at hand. That
  Visual Studio opens them without a migration prompt and that MSBuild
  evaluates every item as intended is not verified.

## Files

- `Heroes3.sln`
- `CampaignEditor\Campaign Editor.vcxproj`
- `CampaignEditor\Campaign Editor.vcxproj.filters`
- `Game\Heroes3.vcxproj`
- `Game\Heroes3.vcxproj.filters`
- `Editor\Map Editor.vcxproj`
- `Editor\Map Editor.vcxproj.filters`
- `ResourceManager\ResourceManager.vcxproj`
- `ResourceManager\ResourceManager.vcxproj.filters`
- `..\vendor\victor-4.11\Victor.vcxproj`
- `..\vendor\victor-4.11\Victor.vcxproj.filters`
- `..\vendor\zlib-1.1.3\zlib.vcxproj`
- `..\vendor\zlib-1.1.3\zlib.vcxproj.filters`

## Project Campaign Editor

`CampaignEditor\Campaign Editor.dsp` -> `CampaignEditor\Campaign Editor.vcxproj`

Configurations: `Release|Win32` (was "Campaign Editor - Win32 Release")

### Options without an exact modern equivalent

- `/GX`: ExceptionHandling Sync (/EHsc), the documented successor. Under Visual C++ 6 a `catch (...)` also caught structured exceptions (access violations, divisions by zero) wherever the try block was kept; since Visual C++ 2005 /EHsc does not. Code that relies on it needs Async (/EHa)
- `/Op`: FloatingPointModel Strict (/fp:strict), the nearest: it also rounds at every assignment and cast. Microsoft names /fp:precise, the default, as /Op's successor. Neither reproduces Visual C++ 6's x87 code; the modern default is SSE2

### Per-file settings

- `# SUBTRACT CPP /YX /Yc /Yu`: PrecompiledHeader NotUsing (20 files: ..\Editor\Army.cpp, ..\Game\artifact.cpp, .\Campaign.cpp, .\CampaignEditorText.cpp, ..\Game\campaignmap.cpp, ..\Game\campaignmovie.cpp, ..\Game\campaignmusic.cpp, ..\Game\creaturetype.cpp, ..\Editor\DIBSection.cpp, ..\Game\error.cpp, ..\Editor\GameResource.cpp, ..\Game\herodefs.cpp, ..\Editor\MapFileVersion.cpp, ..\Editor\MFCFileBuf.cpp, ..\Editor\Player.cpp, ..\Editor\PrimarySkillTraits.cpp, ..\Editor\SkillMasteryTraits.cpp, ..\Game\spelldefs.cpp, ..\Editor\T16bppPalette.cpp, ..\Editor\TownTypeTraits.cpp)
- `# ADD CPP /Gr; # SUBTRACT CPP /YX /Yc /Yu`: CallingConvention FastCall; PrecompiledHeader NotUsing (1 file: ..\Game\gzinflatebuf.cpp)
- `..\Editor\MemoryDC.cpp` includes `Editor/stdafx.h` directly. This project
  only creates a precompiled header for `CampaignEditor/stdafx.h`.
- `# ADD CPP /Yc"CampaignEditor/stdafx.h"`: PrecompiledHeader Create (1 file: .\StdAfx.cpp)

### Other

- depends on "Victor": a ProjectReference and a solution build dependency. As in Developer Studio, a library that project builds is linked in
- depends on "zlib": a ProjectReference and a solution build dependency. As in Developer Studio, a library that project builds is linked in
- depends on "ResourceManager": a ProjectReference and a solution build dependency. As in Developer Studio, a library that project builds is linked in

## Project Heroes3

`Game\Heroes3.dsp` -> `Game\Heroes3.vcxproj`

Configurations: `Release|Win32` (was "Heroes3 - Win32 Release")

### Options without an exact modern equivalent

- `/GX`: ExceptionHandling Sync (/EHsc), the documented successor. Under Visual C++ 6 a `catch (...)` also caught structured exceptions (access violations, divisions by zero) wherever the try block was kept; since Visual C++ 2005 /EHsc does not. Code that relies on it needs Async (/EHa)
- `/Op`: FloatingPointModel Strict (/fp:strict), the nearest: it also rounds at every assignment and cast. Microsoft names /fp:precise, the default, as /Op's successor. Neither reproduces Visual C++ 6's x87 code; the modern default is SSE2
- `/YX"string"`: automatic precompiled headers no longer exist; PrecompiledHeader NotUsing. The sources compile the same, only slower
- `/YX`: automatic precompiled headers no longer exist; PrecompiledHeader NotUsing. The sources compile the same, only slower (15 files: .\campaign.cpp, ..\ResourceManager\cspriteframe.cpp, .\dxplay.cpp, .\gzfile.cpp, ..\Editor\objecttype.cpp, .\objnames.cpp, ..\Editor\random_object_placer.cpp, ..\ResourceManager\resourcemanager.cpp, ..\Editor\rmg.cpp, ..\Editor\rmg_river.cpp, ..\Editor\rmg_road.cpp, ..\Editor\rmg_support.cpp, ..\Editor\rmg_terrain.cpp, ..\Editor\rmg_voronoi.cpp, .\tiles.cpp)

### Per-file settings

- `# ADD CPP /YX; # SUBTRACT CPP /FI"string"`: ForcedIncludeFiles (empty), replacing the project's list (13 files: .\campaign.cpp, .\gzfile.cpp, ..\Editor\objecttype.cpp, .\objnames.cpp, ..\Editor\random_object_placer.cpp, ..\ResourceManager\resourcemanager.cpp, ..\Editor\rmg.cpp, ..\Editor\rmg_river.cpp, ..\Editor\rmg_road.cpp, ..\Editor\rmg_support.cpp, ..\Editor\rmg_terrain.cpp, ..\Editor\rmg_voronoi.cpp, .\tiles.cpp)
- `..\ResourceManager\cspriteframe.cpp`, `dxplay.cpp` and `herodefs.cpp`
  inherit the project's `string` include. None needs VC6's forced
  `iostream.h` include.

### Other

- depends on "Victor": a ProjectReference and a solution build dependency. As in Developer Studio, a library that project builds is linked in
- depends on "zlib": a ProjectReference and a solution build dependency. As in Developer Studio, a library that project builds is linked in

## Project Map Editor

`Editor\Map Editor.dsp` -> `Editor\Map Editor.vcxproj`

Configurations: `Release|Win32` (was "Map Editor - Win32 Release")

### Options without an exact modern equivalent

- `/GX`: ExceptionHandling Sync (/EHsc), the documented successor. Under Visual C++ 6 a `catch (...)` also caught structured exceptions (access violations, divisions by zero) wherever the try block was kept; since Visual C++ 2005 /EHsc does not. Code that relies on it needs Async (/EHa)

### Per-file settings

- `# SUBTRACT CPP /YX /Yc /Yu`: PrecompiledHeader NotUsing (42 files: .\Army.cpp, ..\Game\artifact.cpp, .\BlackBox.cpp, ..\Game\creaturetype.cpp, ..\Game\error.cpp, .\Event.cpp, .\FormattedStdString.cpp, .\GameMap.cpp, .\GameObject.cpp, .\Generator.cpp, .\Hero.cpp, ..\Game\herodefs.cpp, .\LinkableObject.cpp, .\MapEditorText.cpp, .\MapViewingWnd.cpp, .\Monster.cpp, .\ObjectSpecializations.cpp, .\ObjectSprites.cpp, .\objecttype.cpp, .\ObjectTypeTable.cpp, ..\Game\objnames.cpp, .\PannerCtrl.cpp, .\PlayerInfo.cpp, .\Quest.cpp, .\QuestGuard.cpp, .\QuestLocation.cpp, .\random_object_placer.cpp, .\ResourceQuantitiesDlg.cpp, .\rmg.cpp, .\rmg_river.cpp, .\rmg_road.cpp, .\rmg_support.cpp, .\rmg_terrain.cpp, .\rmg_voronoi.cpp, .\SeersHut.cpp, ..\Game\spelldefs.cpp, .\TeamInfo.cpp, .\Tile.cpp, .\TilePoint.cpp, .\Town.cpp, .\TownTypeTraits.cpp, .\VictoryCondition.cpp)
- `# ADD CPP /Gr; # SUBTRACT CPP /YX /Yc /Yu`: CallingConvention FastCall; PrecompiledHeader NotUsing (2 files: ..\Game\gzfile.cpp, ..\Game\gzinflatebuf.cpp)
- `# ADD CPP /Yc"Editor/stdafx.h"`: PrecompiledHeader Create (1 file: .\StdAfx.cpp)

### Other

- depends on "Victor": a ProjectReference and a solution build dependency. As in Developer Studio, a library that project builds is linked in
- depends on "zlib": a ProjectReference and a solution build dependency. As in Developer Studio, a library that project builds is linked in
- depends on "ResourceManager": a ProjectReference and a solution build dependency. As in Developer Studio, a library that project builds is linked in

## Project ResourceManager

`ResourceManager\ResourceManager.dsp` -> `ResourceManager\ResourceManager.vcxproj`

Configurations: `Release|Win32` (was "ResourceManager - Win32 Release")

### Options without an exact modern equivalent

- `/GX`: ExceptionHandling Sync (/EHsc), the documented successor. Under Visual C++ 6 a `catch (...)` also caught structured exceptions (access violations, divisions by zero) wherever the try block was kept; since Visual C++ 2005 /EHsc does not. Code that relies on it needs Async (/EHa)
- `/YX`: automatic precompiled headers no longer exist; PrecompiledHeader NotUsing. The sources compile the same, only slower

### Per-file settings

- `# ADD CPP /Gr`: CallingConvention FastCall (1 file: .\lodfile.cpp)

### Other

- depends on "zlib": a ProjectReference and a solution build dependency. As in Developer Studio, a library that project builds is linked in

## Project Victor

`..\vendor\victor-4.11\Victor.dsp` -> `..\vendor\victor-4.11\Victor.vcxproj`

Configurations: `Release|Win32` (was "Victor - Win32 Release")

### Options without an exact modern equivalent

- `/ML`: the single-threaded runtime no longer exists; mapped to the static multithreaded one (MultiThreaded, /MT)

### Other

- the .vcxproj is not in the .dsp's directory (`.` from it): every path is respelled to name the same file, that directory heads the search paths of the linker, the resource compiler and MIDL, which found files through the current directory, and build steps start by changing to it

## Project zlib

`..\vendor\zlib-1.1.3\zlib.dsp` -> `..\vendor\zlib-1.1.3\zlib.vcxproj`

Configurations: `Release|Win32` (was "zlib - Win32 Release")

### Options without an exact modern equivalent

- `/ML`: the single-threaded runtime no longer exists; mapped to the static multithreaded one (MultiThreaded, /MT)

### Other

- the .vcxproj is not in the .dsp's directory (`.` from it): every path is respelled to name the same file, that directory heads the search paths of the linker, the resource compiler and MIDL, which found files through the current directory, and build steps start by changing to it
