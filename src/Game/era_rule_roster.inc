// Fixed roster metadata from the WoG creature sheet. A side-specific
// Commander slot shares its appearance with the corresponding attacker.
// These are ordinary creature traits, available before any rule runs.
static const struct RosterEntry {
    const char* sprite;
    const char* sound;
    int town, tier;
    unsigned long flags;
} roster[] = {
    { "zm150z.def", "aagl", 0, 6,
        creatureDoubleWide | creatureFlyingArmy | creatureAlive |
        creatureKing2 | creatureFreeAttack }, // supremeArchangel
    { "zm151z.def", "godr", 1, 6,
        creatureDoubleWide | creatureFlyingArmy | creatureHasExtendedAttack |
        creatureAlive | creatureKing1 | creatureDragon }, // diamondDragon
    { "zm152z.def", "gtit", 2, 6,
        creatureAlive | creatureKing3 | creatureImmuneToMindSpells |
        creatureNoMeleePenalty | creatureTwoAttacks }, // lordOfThunder
    { "zm153z.def", "advl", 3, 6,
        creatureAlive | creatureKing2 | creatureFreeAttack }, // hellBaron
    { "zm154z.def", "ghdr", 4, 6,
        creatureDoubleWide | creatureFlyingArmy | creatureKing1 |
        creatureImmuneToMindSpells | creatureNoMorale | creatureUndead |
        creatureDragon }, // bloodDragon
    { "zm155z.def", "bkdr", 5, 6,
        creatureDoubleWide | creatureFlyingArmy | creatureHasExtendedAttack |
        creatureAlive | creatureKing1 | creatureImmuneToMindSpells |
        creatureDragon }, // darknessDragon
    { "zm156z.def", "bmth", 6, 6,
        creatureDoubleWide | creatureFlyingArmy | creatureAlive |
        creatureKing1 }, // ghostBehemoth
    { "zm157z.def", "chyd", 7, 6,
        creatureDoubleWide | creatureAlive | creatureKing1 |
        creatureFreeAttack | creatureMultiHeaded }, // hellHydra
    { "zm158z.def", "phoe", 8, 6,
        creatureDoubleWide | creatureFlyingArmy | creatureHasExtendedAttack |
        creatureAlive | creatureKing1 | creatureImmuneToFireSpells }, // sacredPhoenix
    { "zm159g.def", "wrth", -1, 2,
        creatureFlyingArmy | creatureImmuneToMindSpells | creatureNoMorale }, // ghost
    { "zm160g.def", "aagl", -1, 6,
        creatureImmuneToMindSpells | creatureImmuneToFireSpells | creatureNoMorale }, // emissaryOfWar
    { "zm161g.def", "aagl", -1, 6,
        creatureImmuneToMindSpells | creatureImmuneToFireSpells | creatureNoMorale }, // emissaryOfPeace
    { "zm162g.def", "aagl", -1, 6,
        creatureImmuneToMindSpells | creatureImmuneToFireSpells | creatureNoMorale }, // emissaryOfMana
    { "zm163g.def", "aagl", -1, 6,
        creatureImmuneToMindSpells | creatureImmuneToFireSpells | creatureNoMorale }, // emissaryOfLore
    { "zm164gd.def", "sglm", -1, 5,
        creatureImmuneToMindSpells | creatureNoMorale }, // fireMessenger
    { "zm165gd.def", "sglm", -1, 5,
        creatureImmuneToMindSpells | creatureNoMorale }, // earthMessenger
    { "zm166gd.def", "sglm", -1, 5,
        creatureImmuneToMindSpells | creatureNoMorale }, // airMessenger
    { "zm167gd.def", "sglm", -1, 5,
        creatureImmuneToMindSpells | creatureNoMorale }, // waterMessenger
    { "zm168dg.def", "bkdr", -1, 6,
        creatureDoubleWide | creatureFlyingArmy | creatureKing1 |
        creatureHasExtendedAttack | creatureImmuneToMindSpells | creatureFreeAttack |
        creatureNoMorale | creatureMultiHeaded | creatureDragon }, // gorynych
    { "zm169zl.def", "zelt", -1, 4,
        creatureAlive | creatureNoMeleePenalty | creatureTwoAttacks }, // warZealot
    { "zm170sw.def", "hcrs", -1, 4,
        creatureAlive | creatureFireballAttack }, // arcticSharpshooter
    { "zm171sr.def", "hcrs", -1, 4,
        creatureAlive | creatureFireballAttack }, // lavaSharpshooter
    { "zm172n.def", "bgor", -1, 5,
        creatureDoubleWide | creatureHasExtendedAttack | creatureImmuneToMindSpells |
        creatureNoMorale }, // nightmare
    { "zm173m.def", "aagl", -1, 2,
        creatureAlive }, // santaGremlin
    { "zm174npc.def", "crus", 0, 6,
        creatureFlyingArmy }, // paladinA
    { "zm175npc.def", "monk", 1, 6,
        creatureFlyingArmy }, // hierophantA
    { "zm176npc.def", "lich", 2, 6,
        creatureFlyingArmy }, // templeGuardianA
    { "zm177npc.def", "sgrg", 3, 6,
        creatureFlyingArmy }, // succubusA
    { "zm178npc.def", "gnol", 4, 6,
        creatureFlyingArmy | creatureImmuneToMindSpells | creatureNoMorale |
        creatureUndead }, // soulEaterA
    { "zm179npc.def", "pfoe", 5, 6,
        creatureFlyingArmy }, // bruteA
    { "zm180npc.def", "trll", 6, 6,
        creatureFlyingArmy }, // ogreLeaderA
    { "zm181npc.def", "amag", 7, 6,
        creatureFlyingArmy }, // shamanA
    { "zm182npc.def", "geni", 8, 6,
        creatureFlyingArmy | creatureImmuneToMindSpells | creatureNoMorale }, // astralSpiritA
    { "zm174npc.def", "crus", 0, 6,
        creatureFlyingArmy }, // paladinD
    { "zm175npc.def", "monk", 1, 6,
        creatureFlyingArmy }, // hierophantD
    { "zm176npc.def", "lich", 2, 6,
        creatureFlyingArmy }, // templeGuardianD
    { "zm177npc.def", "sgrg", 3, 6,
        creatureFlyingArmy }, // succubusD
    { "zm178npc.def", "gnol", 4, 6,
        creatureFlyingArmy | creatureImmuneToMindSpells | creatureNoMorale |
        creatureUndead }, // soulEaterD
    { "zm179npc.def", "pfoe", 5, 6,
        creatureFlyingArmy }, // bruteD
    { "zm180npc.def", "trll", 6, 6,
        creatureFlyingArmy }, // ogreLeaderD
    { "zm181npc.def", "amag", 7, 6,
        creatureFlyingArmy }, // shamanD
    { "zm182npc.def", "geni", 8, 6,
        creatureFlyingArmy | creatureImmuneToMindSpells | creatureNoMorale }, // astralSpiritD
    { "zm192z.def", "ecnt", 1, 2,
        creatureDoubleWide | creatureAlive | creatureNoMeleePenalty |
        creatureTwoAttacks }, // sylvanCentaur
    { "zm193z.def", "monk", -1, 5,
        creatureFlyingArmy | creatureAlive }, // sorceress
    { "zm194z.def", "monk", -1, 3,
        creatureAlive }, // werewolf
    { "zm195z.def", "bgor", -1, 5,
        creatureDoubleWide | creatureHasExtendedAttack | creatureAlive |
        creatureImmuneToFireSpells | creatureNoMorale }, // hellSteed
    { "zm196z.def", "ghdr", 4, 6,
        creatureDoubleWide | creatureFlyingArmy | creatureHasExtendedAttack |
        creatureKing1 | creatureImmuneToMindSpells | creatureNoMeleePenalty |
        creatureNoMorale | creatureUndead | creatureFireballAttack |
        creatureDragon }, // dracolich
};
static const int dwellings[] = {
    150, 151, 152, 153, 154, 155, 156, 157, 158, 171, 170, 168, 172, 164, 169, 173, 192, 193, 194, 195, 196
};
