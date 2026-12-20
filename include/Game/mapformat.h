#ifndef HOMM3_MAPFORMAT_H
#define HOMM3_MAPFORMAT_H

// The first four bytes of a decompressed map give its file format.
//
//                            RoE   AB   Shadow of Death
//   product (EGameVersion)     0    1          2
//   map file                  14   21         28
//
// The editors also read intermediate layouts. For a victory condition,
// format 20 already uses two bytes for creature IDs. Artifact IDs widen
// one version later.
enum EMapFormatVersion {
    MAP_FORMAT_RESTORATION_OF_ERATHIA = 14,
    MAP_FORMAT_ARMAGEDDONS_BLADE = 21,
    MAP_FORMAT_SHADOW_OF_DEATH = 28,
    // Older readers must reject maps with extended coordinates.
    MAP_FORMAT_LARGE_MAP = 0x10000
};

enum EMapDimension {
    MAP_DIMENSION_SMALL = 36,
    MAP_DIMENSION_MEDIUM = 72,
    MAP_DIMENSION_LARGE = 108,
    MAP_DIMENSION_EXTRA_LARGE = 144,
    MAP_DIMENSION_MAX = 10 * MAP_DIMENSION_EXTRA_LARGE
};

// The hero record stores signed bytes for these overrides.
#define MAP_HERO_NO_PATROL (-1)
#define MAP_HERO_DEFAULT_SEX (-1)

// Armageddon's Blade stores a single spell byte. Shadow of Death
// has a separate flag and a mask for the whole spell book.
//
//   -2           keep the hero's starting spells
//   -1           start with an empty list (eSpellNone)
//   spell ID     start with just that spell
#define MAP_HERO_DEFAULT_SPELL (-2)

#endif
