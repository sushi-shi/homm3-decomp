#ifndef HOMM3_SPELLS_H
#define HOMM3_SPELLS_H

#include "armygrp.h"

TCreatureType get_elemental_type(SpellID spell);

// DrawBolt's Chain Lightning arm is the one bolt colour shaded
// PROCEDURALLY instead of from a span table. Depth 0 is the span's
// outer rim, and anything deeper than four is the floor.
enum EBoltSpanDepth {
    BOLT_SPAN_DEPTH_0 = 0,
    BOLT_SPAN_DEPTH_1 = 1,
    BOLT_SPAN_DEPTH_2 = 2,
    BOLT_SPAN_DEPTH_3 = 3,
    BOLT_SPAN_DEPTH_4 = 4
};

// --- globals ---
extern unsigned char g_boltGreenSpanColors[5][3];
extern unsigned char g_boltWhiteSpanColors[5][3];
extern unsigned char g_boltSpectrumColors[15][3];

#endif
