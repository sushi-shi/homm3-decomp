#ifndef HOMM3_ARTIFACT_TYPE_H
#define HOMM3_ARTIFACT_TYPE_H

enum TArtifact {
    eArtifactNone = -1,
    eArtifactHolyGrail = 2,
    eArtifactSpellScroll = 1,
    eArtifactCatapult = 3,
    eArtifactBallista = 4,
    eArtifactAmmoCart = 5,
    eArtifactFirstAidTent = 6,
    eArtifactLegsOfLegion = 118,
    eArtifactHipsOfLegion = 119,
    eArtifactTorsoOfLegion = 120,
    eArtifactArmsOfLegion = 121,
    eArtifactHeadOfLegion = 122,
    // The two campaign combination-quest triples CheckForArtifactWin
    // collects into its piece vector: the Armor of the Damned
    // components on campaign 7 map 1, and the two Angelic Alliance
    // triples on campaign 18 maps 8/9. Ids are the artifact ordinals.
    eArtifactSwordOfHellfire = 0xb,
    eArtifactShieldOfTheDamned = 0x11,
    eArtifactBreastplateOfBrimstone = 0x1d,
    eArtifactArmorOfWonder = 0x1f,
    eArtifactSandalsOfTheSaint = 0x20,
    eArtifactCelestialNecklaceOfBliss = 0x21,
    eArtifactLionsShieldOfCourage = 0x22,
    eArtifactSwordOfJudgement = 0x23,
    eArtifactHelmOfHeavenlyEnlightenment = 0x24,
    // CheckForDefeatedHeroLoss's quest-artifact compares: the two
    // Shadow of Death necromancy accessories the Gem campaign escorts.
    // (The fifth orb the same arm tests is eArtifactOrbOfInhibition.)
    eArtifactVampiresCowl = 0x37,
    eArtifactDeadMansBoots = 0x38,
    // hero::GetVisibility adds one tile of scouting radius for each of
    // 0x34/0x35. Name from the behaviour.
    eArtifactTitansThunder = 0x87,
    eArtifactSpeculum = 0x34,
    eArtifactSpyglass = 0x35,
    eArtifactGarnitureOfInterference = 0x39,
    eArtifactSurcoatOfCounterpoise = 0x3a,
    eArtifactBootsOfPolarity = 0x3b,
    eArtifactBowOfElvenCherrywood = 0x3c,
    eArtifactBowstringOfTheUnicornsMane = 0x3d,
    eArtifactAngelFeatherArrows = 0x3e,
    eArtifactBirdOfPerception = 0x3f,
    eArtifactStoicWatchman = 0x40,
    eArtifactEmblemOfCognizance = 0x41,
    eArtifactStatesmansMedal = 0x42,
    eArtifactDiplomatsRing = 0x43,
    eArtifactAmbassadorsSash = 0x44,
    // hero::get_combat_speed_bonus adds +1/+1/+2 creature speed for
    // 0x45/0x61/0x63.
    eArtifactRingOfTheWayfarer = 0x45,
    // hero::GetMysticismBonus adds +1/+2/+3 mana per day for
    // 0x49/0x4a/0x4b; the bonus ladder IS the identification.
    eArtifactCharmOfMana = 0x49,
    eArtifactTalismanOfMana = 0x4a,
    eArtifactMysticOrbOfMana = 0x4b,
    // hero::GetSpellDurationBonus adds +1/+2/+3 rounds for
    // 0x4c/0x4d/0x4e.
    eArtifactCollarOfConjuring = 0x4c,
    eArtifactRingOfConjuring = 0x4d,
    eArtifactCapeOfConjuring = 0x4e,
    // hero::modify_spell_damage pairs each of these with one school bit
    // of the spell's traits row - 0x4f with air, 0x50 with earth, 0x51
    // with fire, 0x52 with water - and multiplies the damage by 1.5
    // when the matching orb is worn.
    eArtifactOrbOfTheFirmament = 0x4f,
    eArtifactOrbOfSilt = 0x50,
    eArtifactOrbOfTempestuousFire = 0x51,
    eArtifactOrbOfDrivingRain = 0x52,
    // That fixes all four against HoMM3's own 86/87/88/89
    // fire/air/water/earth ordering.
    eArtifactTomeOfFireMagic = 0x56,
    eArtifactTomeOfAirMagic = 0x57,
    eArtifactTomeOfWaterMagic = 0x58,
    eArtifactTomeOfEarthMagic = 0x59,
    // 123/124 is where HoMM3's numbering puts that pair, just below
    // Armageddon's Blade at 128.
    eArtifactSeaCaptainsHat = 0x7b,
    eArtifactSpellbindersHat = 0x7c,
    // hero::get_hit_point_bonus gates +1 / +1 / +2 hit points on 0x5e /
    // 0x5f / 0x60 and a further quarter of the creature's own hit
    // points on 0x83.
    eArtifactRingOfVitality = 0x5e,
    eArtifactRingOfLife = 0x5f,
    eArtifactVialOfLifeblood = 0x60,
    eArtifactElixirOfLife = 0x83,
    kNumArtifacts = 144,
    eArtifactNecklaceOfSwiftness = 0x61,
    eArtifactCapeOfVelocity = 0x63,
    // The ONE artifact hero::get_spell_level and hero::GetManaCost
    // special-case, and they special-case it against exactly one spell:
    // id 0x1a, eSpellArmageddon. Wearing it makes Armageddon EXPERT
    // regardless of the hero's schools - the Armageddon's Blade rule.
    eArtifactArmageddonsBlade = 0x80,
    // The two combination artifacts that auto-cast at the top of their
    // owner's combat turn. It asks hero::IsWieldingArtifact for 0x81
    // and casts exactly eSpellPrayer; it asks for 0x84 and casts
    // exactly eSpellSlow, eSpellCurse, eSpellWeakness and
    // eSpellMisfortune, in that order. Those two spell sets ARE the
    // identification - the Angelic Alliance's Prayer and the Armor of
    // the Damned's Slow/Curse/Weakness/Misfortune - and both ids fall
    // exactly where the Complete-era combination run this header
    // already anchors at both ends puts them: 0x80 Armageddon's Blade
    // above, 0x82 Cloak of the Undead King and 0x83 Elixir of Life
    // below, and 0x86 Power of the Dragon Father / 0x89 Bow of the
    // Sharpshooter / 0x8b Ring of the Magi further on.
    eArtifactAngelicAlliance = 0x81,
    eArtifactArmorOfTheDamned = 0x84,
    // hero::GetNecromancyCreature gates its whole Walking Dead / Wight
    // / Lich ladder on artifact 0x82 - which is precisely what the
    // Cloak of the Undead King does in HoMM3, and the ladder IS the
    // identification.
    eArtifactCloakOfTheUndeadKing = 0x82,
    // The fourth gate of GetSpellDurationBonus, worth +50 rounds.
    eArtifactRingOfTheMagi = 0x8b,
    eArtifactSpellbook = 0x0,
    eArtifactBadgeOfCourage = 0x31,
    // The AI casters refuse every spell above level 2 while either hero
    // wears it.
    eArtifactRecantersCloak = 0x53,
    eArtifactSpiritOfOppression = 0x54,
    eArtifactHourglassOfTheEvilHour = 0x55,
    // The two obstacle-penalty bows: combatManager::ShotIsThroughWall
    // waives the town-wall penalty for a shooter whose own hero wields
    // either of them, pushing 0x5b then 0x89 into
    // hero::IsWieldingArtifact. (0x89 is also eCreatureSharpshooter's
    // id in the unrelated creature domain - a coincidence of numbering,
    // not a shared enum.)
    eArtifactGoldenBow = 0x5b,
    eArtifactSphereOfPermanence = 0x5c,
    eArtifactOrbOfVulnerability = 0x5d,
    eArtifactPendantOfDispassion = 0x64,
    eArtifactPendantOfSecondSight = 0x65,
    eArtifactPendantOfHoliness = 0x66,
    eArtifactPendantOfLife = 0x67,
    eArtifactPendantOfDeath = 0x68,
    eArtifactPendantOfFreeWill = 0x69,
    eArtifactPendantOfAgitation = 0x6a,
    eArtifactPendantOfTotalRecall = 0x6b,
    eArtifactOrbOfInhibition = 0x7e,
    eArtifactVialOfDragonBlood = 0x7f,
    eArtifactPowerOfTheDragonFather = 0x86,
    eArtifactBowOfTheSharpshooter = 0x89,
    // The rest of the ids the game passes to its artifact predicates
    // (hero::IsWieldingArtifact, playerData::hasGivenArtifact): the luck
    // and morale charms, the necromancy and movement artifacts, the
    // no-retreat shackles and the two Shadow of Death combinations.
    eArtifactStillEyeOfTheDragon = 45,
    eArtifactCloverOfFortune = 46,
    eArtifactCardsOfProphecy = 47,
    eArtifactLadybirdOfLuck = 48,
    eArtifactCrestOfValor = 50,
    eArtifactGlyphOfGallantry = 51,
    eArtifactAmuletOfTheUndertaker = 54,
    eArtifactEquestriansGloves = 70,
    eArtifactNecklaceOfOceanGuidance = 71,
    eArtifactAngelWings = 72,
    eArtifactBootsOfLevitation = 90,
    eArtifactBootsOfSpeed = 98,
    eArtifactPendantOfCourage = 108,
    eArtifactShacklesOfWar = 125,
    eArtifactStatueOfLegion = 133,
    eArtifactAdmiralsHat = 136,
    // The ids no consumer above had named; with them TArtifact holds
    // every id below kNumArtifacts. artifact.cpp's
    // g_combinationArtifactTable and g_disabledArtifacts and game.cpp's
    // resource-producing artifacts use them.
    eArtifactCentaursAxe = 7,
    eArtifactBlackshardOfTheDeadKnight = 8,
    eArtifactGreaterGnollsFlail = 9,
    eArtifactOgresClubOfHavoc = 10,
    eArtifactTitansGladius = 12,
    eArtifactShieldOfTheDwarvenLords = 13,
    eArtifactShieldOfTheYawningDead = 14,
    eArtifactBucklerOfTheGnollKing = 15,
    eArtifactTargOfTheRampagingOgre = 16,
    eArtifactSentinelsShield = 18,
    eArtifactHelmOfTheAlabasterUnicorn = 19,
    eArtifactSkullHelmet = 20,
    eArtifactHelmOfTheChaos = 21,
    eArtifactCrownOfTheSupremeMagi = 22,
    eArtifactHellstormHelmet = 23,
    eArtifactThunderHelmet = 24,
    eArtifactBreastplateOfPetrifiedWood = 25,
    eArtifactRibCage = 26,
    eArtifactScalesOfTheGreaterBasilisk = 27,
    eArtifactTunicOfTheCyclopsKing = 28,
    eArtifactTitansCuirass = 30,
    eArtifactQuietEyeOfTheDragon = 37,
    eArtifactRedDragonFlameTongue = 38,
    eArtifactDragonScaleShield = 39,
    eArtifactDragonScaleArmor = 40,
    eArtifactDragonboneGreaves = 41,
    eArtifactDragonWingTabard = 42,
    eArtifactNecklaceOfDragonteeth = 43,
    eArtifactCrownOfDragonTooth = 44,
    eArtifactEverflowingCrystalCloak = 109,
    eArtifactRingOfInfiniteGems = 110,
    eArtifactEverpouringVialOfMercury = 111,
    eArtifactInexhaustableCartOfOre = 112,
    eArtifactEversmokingRingOfSulfur = 113,
    eArtifactInexhaustableCartOfLumber = 114,
    eArtifactEndlessSackOfGold = 115,
    eArtifactEndlessBagOfGold = 116,
    eArtifactEndlessPurseOfGold = 117,
    eArtifactWizardsWell = 138,
    eArtifactCornucopia = 140,
    eArtifactDiplomatsSuit = 141,
    eArtifactMiredInNeutrality = 142,
    eArtifactIronfistOfTheOgre = 143
};

// The artifacts the earlier editions know: Restoration of Erathia's ids end
// at eArtifactVialOfDragonBlood and Armageddon's Blade's before the first
// SoD combination artifact. The map editor's artifact lists, victory
// conditions and monster treasure stop at these for older maps, the
// campaign editor's crossover planes for older campaign files, and the
// random map generator for AB maps.
enum {
    kNumRoEArtifacts = eArtifactVialOfDragonBlood,
    kNumABArtifacts = eArtifactAngelicAlliance
};

#endif
