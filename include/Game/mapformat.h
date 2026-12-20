#ifndef HOMM3_MAPFORMAT_H
#define HOMM3_MAPFORMAT_H

// The first four bytes of a decompressed map give its file format.
//
//                            RoE   AB   SoD
//   product (EGameVersion)     0    1     2
//   map file                  14   21    28
//
// The editors also read intermediate layouts. For a victory condition,
// format 20 already uses two bytes for creature IDs. Artifact IDs widen
// one version later.
enum EMapFormatVersion {
    MAP_FORMAT_RESTORATION_OF_ERATHIA = 14,
    MAP_FORMAT_ARMAGEDDONS_BLADE = 21,
    MAP_FORMAT_SHADOW_OF_DEATH = 28
};

#endif  // HOMM3_MAPFORMAT_H
