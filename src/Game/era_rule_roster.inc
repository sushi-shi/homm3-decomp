// Fixed roster metadata from the WoG creature sheet. A side-specific
// Commander slot shares its appearance with the corresponding attacker.
// These are ordinary creature traits, available before any rule runs.
static const struct RosterEntry {
    const char* sprite;
    const char* sound;
    int town, tier;
    unsigned long flags;
} roster[] = {
    { "zm150z.def", "aagl", eTownCastle, 6,
        creatureDoubleWide | creatureFlyingArmy | creatureAlive |
        creatureKing2 | creatureFreeAttack }, // supremeArchangel
    { "zm151z.def", "godr", eTownRampart, 6,
        creatureDoubleWide | creatureFlyingArmy | creatureHasExtendedAttack |
        creatureAlive | creatureKing1 | creatureDragon }, // diamondDragon
    { "zm152z.def", "gtit", eTownTower, 6,
        creatureAlive | creatureKing3 | creatureImmuneToMindSpells |
        creatureNoMeleePenalty | creatureTwoAttacks }, // lordOfThunder
    { "zm153z.def", "advl", eTownInferno, 6,
        creatureAlive | creatureKing2 | creatureFreeAttack }, // hellBaron
    { "zm154z.def", "ghdr", eTownNecropolis, 6,
        creatureDoubleWide | creatureFlyingArmy | creatureKing1 |
        creatureImmuneToMindSpells | creatureNoMorale | creatureUndead |
        creatureDragon }, // bloodDragon
    { "zm155z.def", "bkdr", eTownDungeon, 6,
        creatureDoubleWide | creatureFlyingArmy | creatureHasExtendedAttack |
        creatureAlive | creatureKing1 | creatureImmuneToMindSpells |
        creatureDragon }, // darknessDragon
    { "zm156z.def", "bmth", eTownStronghold, 6,
        creatureDoubleWide | creatureFlyingArmy | creatureAlive |
        creatureKing1 }, // ghostBehemoth
    { "zm157z.def", "chyd", eTownFortress, 6,
        creatureDoubleWide | creatureAlive | creatureKing1 |
        creatureFreeAttack | creatureMultiHeaded }, // hellHydra
    { "zm158z.def", "phoe", eTownConflux, 6,
        creatureDoubleWide | creatureFlyingArmy | creatureHasExtendedAttack |
        creatureAlive | creatureKing1 | creatureImmuneToFireSpells }, // sacredPhoenix
    { "zm159g.def", "wrth", eTownNeutral, 2,
        creatureFlyingArmy | creatureImmuneToMindSpells | creatureNoMorale }, // ghost
    { "zm160g.def", "aagl", eTownNeutral, 6,
        creatureImmuneToMindSpells | creatureImmuneToFireSpells | creatureNoMorale }, // emissaryOfWar
    { "zm161g.def", "aagl", eTownNeutral, 6,
        creatureImmuneToMindSpells | creatureImmuneToFireSpells | creatureNoMorale }, // emissaryOfPeace
    { "zm162g.def", "aagl", eTownNeutral, 6,
        creatureImmuneToMindSpells | creatureImmuneToFireSpells | creatureNoMorale }, // emissaryOfMana
    { "zm163g.def", "aagl", eTownNeutral, 6,
        creatureImmuneToMindSpells | creatureImmuneToFireSpells | creatureNoMorale }, // emissaryOfLore
    { "zm164gd.def", "sglm", eTownNeutral, 5,
        creatureImmuneToMindSpells | creatureNoMorale }, // fireMessenger
    { "zm165gd.def", "sglm", eTownNeutral, 5,
        creatureImmuneToMindSpells | creatureNoMorale }, // earthMessenger
    { "zm166gd.def", "sglm", eTownNeutral, 5,
        creatureImmuneToMindSpells | creatureNoMorale }, // airMessenger
    { "zm167gd.def", "sglm", eTownNeutral, 5,
        creatureImmuneToMindSpells | creatureNoMorale }, // waterMessenger
    { "zm168dg.def", "bkdr", eTownNeutral, 6,
        creatureDoubleWide | creatureFlyingArmy | creatureKing1 |
        creatureHasExtendedAttack | creatureImmuneToMindSpells | creatureFreeAttack |
        creatureNoMorale | creatureMultiHeaded | creatureDragon }, // gorynych
    { "zm169zl.def", "zelt", eTownNeutral, 4,
        creatureAlive | creatureNoMeleePenalty | creatureTwoAttacks }, // warZealot
    { "zm170sw.def", "hcrs", eTownNeutral, 4,
        creatureAlive | creatureFireballAttack }, // arcticSharpshooter
    { "zm171sr.def", "hcrs", eTownNeutral, 4,
        creatureAlive | creatureFireballAttack }, // lavaSharpshooter
    { "zm172n.def", "bgor", eTownNeutral, 5,
        creatureDoubleWide | creatureHasExtendedAttack | creatureImmuneToMindSpells |
        creatureNoMorale }, // nightmare
    { "zm173m.def", "aagl", eTownNeutral, 2,
        creatureAlive }, // santaGremlin
    { "zm174npc.def", "crus", eTownCastle, 6,
        creatureFlyingArmy }, // paladinA
    { "zm175npc.def", "monk", eTownRampart, 6,
        creatureFlyingArmy }, // hierophantA
    { "zm176npc.def", "lich", eTownTower, 6,
        creatureFlyingArmy }, // templeGuardianA
    { "zm177npc.def", "sgrg", eTownInferno, 6,
        creatureFlyingArmy }, // succubusA
    { "zm178npc.def", "gnol", eTownNecropolis, 6,
        creatureFlyingArmy | creatureImmuneToMindSpells | creatureNoMorale |
        creatureUndead }, // soulEaterA
    { "zm179npc.def", "pfoe", eTownDungeon, 6,
        creatureFlyingArmy }, // bruteA
    { "zm180npc.def", "trll", eTownStronghold, 6,
        creatureFlyingArmy }, // ogreLeaderA
    { "zm181npc.def", "amag", eTownFortress, 6,
        creatureFlyingArmy }, // shamanA
    { "zm182npc.def", "geni", eTownConflux, 6,
        creatureFlyingArmy | creatureImmuneToMindSpells | creatureNoMorale }, // astralSpiritA
    { "zm174npc.def", "crus", eTownCastle, 6,
        creatureFlyingArmy }, // paladinD
    { "zm175npc.def", "monk", eTownRampart, 6,
        creatureFlyingArmy }, // hierophantD
    { "zm176npc.def", "lich", eTownTower, 6,
        creatureFlyingArmy }, // templeGuardianD
    { "zm177npc.def", "sgrg", eTownInferno, 6,
        creatureFlyingArmy }, // succubusD
    { "zm178npc.def", "gnol", eTownNecropolis, 6,
        creatureFlyingArmy | creatureImmuneToMindSpells | creatureNoMorale |
        creatureUndead }, // soulEaterD
    { "zm179npc.def", "pfoe", eTownDungeon, 6,
        creatureFlyingArmy }, // bruteD
    { "zm180npc.def", "trll", eTownStronghold, 6,
        creatureFlyingArmy }, // ogreLeaderD
    { "zm181npc.def", "amag", eTownFortress, 6,
        creatureFlyingArmy }, // shamanD
    { "zm182npc.def", "geni", eTownConflux, 6,
        creatureFlyingArmy | creatureImmuneToMindSpells | creatureNoMorale }, // astralSpiritD
    { "zm192z.def", "ecnt", eTownRampart, 2,
        creatureDoubleWide | creatureAlive | creatureNoMeleePenalty |
        creatureTwoAttacks }, // sylvanCentaur
    { "zm193z.def", "monk", eTownNeutral, 5,
        creatureFlyingArmy | creatureAlive }, // sorceress
    { "zm194z.def", "monk", eTownNeutral, 3,
        creatureAlive }, // werewolf
    { "zm195z.def", "bgor", eTownNeutral, 5,
        creatureDoubleWide | creatureHasExtendedAttack | creatureAlive |
        creatureImmuneToFireSpells | creatureNoMorale }, // hellSteed
    { "zm196z.def", "ghdr", eTownNecropolis, 6,
        creatureDoubleWide | creatureFlyingArmy | creatureHasExtendedAttack |
        creatureKing1 | creatureImmuneToMindSpells | creatureNoMeleePenalty |
        creatureNoMorale | creatureUndead | creatureFireballAttack |
        creatureDragon }, // dracolich
};
static const int dwellings[] = {
    eCreatureSupremeArchangel, eCreatureDiamondDragon, eCreatureLordOfThunder, eCreatureHellBaron,
    eCreatureBloodDragon, eCreatureDarknessDragon, eCreatureGhostBehemoth, eCreatureHellHydra,
    eCreatureSacredPhoenix, eCreatureLavaSharpshooter, eCreatureArcticSharpshooter, eCreatureGorynych,
    eCreatureNightmare, eCreatureFireMessenger, eCreatureWarZealot, eCreatureSantaGremlin,
    eCreatureSylvanCentaur, eCreatureSorceress, eCreatureWerewolf, eCreatureHellSteed, eCreatureDracolich
};
