#ifndef HOMM3_CREATUREGENERATOR_H
#define HOMM3_CREATUREGENERATOR_H

// CRGEN1.TXT has one row per single-creature dwelling. Only the
// first 58 subtypes are available on Restoration of Erathia maps.
enum ECreatureGenerator1TypeCount {
    ROE_CREATURE_GENERATOR_1_TYPE_COUNT = 58,
    CREATURE_GENERATOR_1_TYPE_COUNT = 80,
    ERA_CREATURE_GENERATOR_1_TYPE_COUNT = 101
};

// The map subtype selects a row in gCreatureGenerator1Types.
// That row holds the creature ID.
enum ECreatureGenerator1Type {
    CREATURE_GENERATOR_1_FIRST = 0,
    CREATURE_GENERATOR_1_LAST = CREATURE_GENERATOR_1_TYPE_COUNT - 1
};

// genType selects one row of gCreatureGenerator4Types. Each dwelling
// offers all four creatures in its row.
enum ECreatureGenerator4Type {
    CREATURE_GENERATOR_4_ELEMENTAL_CONFLUX = 0,
    CREATURE_GENERATOR_4_GOLEM_FACTORY = 1,
    CREATURE_GENERATOR_4_TYPE_COUNT = 2
};

#endif
