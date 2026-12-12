#ifndef HOMM3_ADVENTURE_INFO_H
#define HOMM3_ADVENTURE_INFO_H

// Dreamcast CodeView supplies the domain and ordering. Retail indexes the
// matching 32-byte per-player flag band and the parallel help-name table with
// this value.
enum GlobalInfoFlags {
    BuoyInfo = 0,
    CloverFieldInfo,
    FaerieRingInfo,
    FountainOfFortuneInfo,
    GardenOfRevelationInfo,
    TrainingGroundsInfo,
    LibraryInfo,
    DefenseTowerInfo,
    MercCampInfo,
    MagicSchoolInfo,
    WarSchoolInfo,
    PowerSchoolInfo,
    WitchHutInfo,
    FountainOfYouthInfo,
    HillFortInfo,
    MagicSpringInfo,
    MermaidInfo,
    RallyFlagInfo,
    TreeOfKnowledgeInfo,
    Shrine1Info,
    Shrine2Info,
    Shrine3Info,
    IdolOfFortuneInfo,
    TempleInfo,
    UniversityInfo,
    MagicWellInfo,
    OasisInfo,
    WateringHoleInfo,
    const_sacrifice_info,
    MaxInfoFlags = 32
};

#endif
