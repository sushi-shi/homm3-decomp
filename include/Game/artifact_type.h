// Canonical artifact-id domain, shared by artifact and army consumers.
#ifndef HOMM3_ARTIFACT_TYPE_H
#define HOMM3_ARTIFACT_TYPE_H

// Dreamcast's TArtifact enum names eArtifactSpellbook=0 and
// eArtifactSpellScroll=1. The old separate EArtifactId made a spellbook
// select type_artifact(SpellID), while SpellID was an int alias.
// DC combatwindow.cpp:82 explicitly calls type_artifact(TArtifact);
// retail 0x472010+0xd3 stores {0,-1}, not the scroll payload {1,0}.
// Keep the existing byte-proven ordinals in this single enum so overload
// resolution preserves the artifact domain in every caller. This header
// contains only the domain, without artifact traits or STL dependencies.
//
// Spellings: eArtifactNone and the ids 0..126 are Dreamcast CodeView's
// TArtifact enumerators; Complete's 127..143 take NH3API's names in the
// same style. kNumArtifacts counts Complete's 144: Dreamcast's enumerator
// of that name is RoE's 127, and the Loki map editor's asserts spell the
// same name for its 144 (the editor's copy in Editor/GameMap.h retired),
// as kNumCreatureTypes and kNumHeroes carry Complete's counts.
enum TArtifact {
    eArtifactNone = -1,
    // Retail witness: hero::TransferArtifacts (0x4e23d0) refuses to move
    // an artifact whose id is -1, 2, 0 or one of the four war machines
    // (`cmp eax,2`, `test eax,eax`, then 3/4/5/6) - the "not a real,
    // transferable artifact" set. DC spelling eArtifactHolyGrail.
    eArtifactHolyGrail = 2,
    // Retail witness: hero::remove_artifact(TArtifact) 0x4e2dd0 opens
    // `cmp ebx,1 / je <return 0>` - a scroll cannot be removed by id,
    // because what distinguishes two scrolls is the `spell` dword, not
    // the artifact id. DC spelling eArtifactSpellScroll.
    eArtifactSpellScroll = 1,
    // Dreamcast names the four war machines; retail siege_artifact_to_creature
    // (0x550360) and hero artifact tallies (0x4d9070 / 0x4d90c0) prove IDs 3-6.
    eArtifactCatapult = 3,
    eArtifactBallista = 4,
    eArtifactAmmoCart = 5,
    eArtifactFirstAidTent = 6,
    // value_of_town's Dreamcast-named legion_artifacts table and the
    // retail .rdata row at 0x640558 independently fix this five-piece run.
    eArtifactLegsOfLegion = 118,
    eArtifactHipsOfLegion = 119,
    eArtifactTorsoOfLegion = 120,
    eArtifactArmsOfLegion = 121,
    eArtifactHeadOfLegion = 122,
    // The two campaign combination-quest triples CheckForArtifactWin
    // (0x5f1610) collects into its piece vector: the Armor of the
    // Damned components on campaign 7 map 1, and the two Angelic
    // Alliance triples on campaign 18 maps 8/9. Ids are the canonical
    // artifact ordinals.
    eArtifactSwordOfHellfire = 0xb,
    eArtifactShieldOfTheDamned = 0x11,
    eArtifactBreastplateOfBrimstone = 0x1d,
    eArtifactArmorOfWonder = 0x1f,
    eArtifactSandalsOfTheSaint = 0x20,
    eArtifactCelestialNecklaceOfBliss = 0x21,
    eArtifactLionsShieldOfCourage = 0x22,
    eArtifactSwordOfJudgement = 0x23,
    eArtifactHelmOfHeavenlyEnlightenment = 0x24,
    // CheckForDefeatedHeroLoss's quest-artifact compares (0x5f2a40):
    // the two Shadow of Death necromancy accessories the Gem campaign
    // escorts. Canonical ordinals. (The fifth orb the same arm tests is
    // eArtifactOrbOfInhibition.)
    eArtifactVampiresCowl = 0x37,
    eArtifactDeadMansBoots = 0x38,
    // hero::GetVisibility (0x4e4070) adds one tile of scouting radius
    // for each of 0x34/0x35; DC 52/53 are eArtifactSpeculum and
    // eArtifactSpyglass, HoMM3's two scouting artifacts.
    // Retail witness: hero::equip_artifact (0x4e2a00) equips a SPELLBOOK
    // into slot 17 first when this artifact lands on a hero who has
    // none - which is Titan's Thunder's published behaviour, and 135 is
    // its id in Shadow of Death's combination block (129 Angelic
    // Alliance .. 140 Cornucopia). Name from the behaviour; the id and
    // the spellbook rule are byte-proven.
    eArtifactTitansThunder = 0x87,
    eArtifactSpeculum = 0x34,
    eArtifactSpyglass = 0x35,
    // hero::GetMagicResistanceFactor (0x4e46e0) adds +0.05/+0.10/+0.15
    // for 0x39/0x3a/0x3b; DC 57/58/59 are
    // eArtifactGarnitureOfInterference / eArtifactSurcoatOfCounterpoise
    // / eArtifactBootsOfPolarity - the magic-resistance set.
    eArtifactGarnitureOfInterference = 0x39,
    eArtifactSurcoatOfCounterpoise = 0x3a,
    eArtifactBootsOfPolarity = 0x3b,
    // hero::GetArcheryFactor (0x4e4160) adds +0.05/+0.10/+0.15 for
    // 0x3c/0x3d/0x3e; DC 60/61/62 are eArtifactBowOfElvenCherrywood /
    // eArtifactBowstringOfTheUnicornsMane / eArtifactAngelFeatherArrows
    // - and IsWieldingArtifact's combination recursion pairs exactly
    // those three with armygrp.h's byte-proven
    // eArtifactBowOfTheSharpshooter (0x89), the artifact they
    // assemble into.
    eArtifactBowOfElvenCherrywood = 0x3c,
    eArtifactBowstringOfTheUnicornsMane = 0x3d,
    eArtifactAngelFeatherArrows = 0x3e,
    // hero::GetEagleEyeChance (0x4e4420) adds +0.05/+0.10/+0.15 for
    // 0x3f/0x40/0x41; DC 63/64/65 are eArtifactBirdOfPerception /
    // eArtifactStoicWatchman / eArtifactEmblemOfCognizance.
    eArtifactBirdOfPerception = 0x3f,
    eArtifactStoicWatchman = 0x40,
    eArtifactEmblemOfCognizance = 0x41,
    // hero::GetSurrenderCostFactor (0x4e4580) adds +0.10 for each of
    // 0x42/0x43/0x44; DC 66/67/68 are eArtifactStatesmansMedal /
    // eArtifactDiplomatsRing / eArtifactAmbassadorsSash.
    eArtifactStatesmansMedal = 0x42,
    eArtifactDiplomatsRing = 0x43,
    eArtifactAmbassadorsSash = 0x44,
    // hero::get_combat_speed_bonus (0x4e5aa0) adds +1/+1/+2 creature
    // speed for 0x45/0x61/0x63; DC 69/97/99 are
    // eArtifactRingOfTheWayfarer / eArtifactNecklaceOfSwiftness /
    // eArtifactCapeOfVelocity, whose HoMM3 effects are exactly that.
    eArtifactRingOfTheWayfarer = 0x45,
    // hero::GetMysticismBonus (0x4e3f40) adds +1/+2/+3 mana per day for
    // 0x49/0x4a/0x4b; DC 73/74/75 are eArtifactCharmOfMana /
    // eArtifactTalismanOfMana / eArtifactMysticOrbOfMana, whose HoMM3
    // effects are +1/+2/+3 mana per day - the bonus ladder IS the
    // identification.
    eArtifactCharmOfMana = 0x49,
    eArtifactTalismanOfMana = 0x4a,
    eArtifactMysticOrbOfMana = 0x4b,
    // hero::GetSpellDurationBonus (0x4e4db0) adds +1/+2/+3 rounds for
    // 0x4c/0x4d/0x4e; DC 76/77/78 are eArtifactCollarOfConjuring /
    // eArtifactRingOfConjuring / eArtifactCapeOfConjuring, +1/+2/+3
    // spell rounds in HoMM3.
    eArtifactCollarOfConjuring = 0x4c,
    eArtifactRingOfConjuring = 0x4d,
    eArtifactCapeOfConjuring = 0x4e,
    // hero::modify_spell_damage (0x4e5760) pairs each of these with one
    // school bit of the spell's traits row - 0x4f with air, 0x50 with
    // earth, 0x51 with fire, 0x52 with water - and multiplies the
    // damage by 1.5 when the matching orb is worn. DC 79..82 are
    // eArtifactOrbOfTheFirmament / eArtifactOrbOfSilt /
    // eArtifactOrbOfTempestuousFire / eArtifactOrbOfDrivingRain, whose
    // HoMM3 schools are air / earth / fire / water in exactly that
    // order.
    eArtifactOrbOfTheFirmament = 0x4f,
    eArtifactOrbOfSilt = 0x50,
    eArtifactOrbOfTempestuousFire = 0x51,
    eArtifactOrbOfDrivingRain = 0x52,
    // The four Tomes, byte-proven by mark_spells (0x4d9350): each of
    // these ids selects an arm that sweeps the whole 70-entry
    // akSpellTraits table and grants every spell whose SCHOOL MASK at
    // +0x1c carries one specific bit - 0x57 tests bit 1 (eSchoolAir),
    // 0x56 bit 2 (eSchoolFire), 0x58 bit 4 (eSchoolWater), 0x59 bit 8
    // (eSchoolEarth). "Grants every spell of exactly one school" is the
    // Tome of <school> Magic and nothing else, and the bit -> school
    // pairing is itself already byte-proven by hero::GetHighestSchool
    // (see spellschool.h). That fixes all four against HoMM3's own
    // 86/87/88/89 fire/air/water/earth ordering.
    eArtifactTomeOfFireMagic = 0x56,
    eArtifactTomeOfAirMagic = 0x57,
    eArtifactTomeOfWaterMagic = 0x58,
    eArtifactTomeOfEarthMagic = 0x59,
    // Two more mark_spells arms, identified by what they grant rather
    // than by any roster: 0x7b grants exactly spells 0 and 1 - Summon
    // Boat and Scuttle Boat, the Sea Captain's Hat's whole effect - and
    // 0x7c grants every spell whose traits level is 5, which is the
    // Spellbinder's Hat and only it. 123/124 is where HoMM3's numbering
    // puts that pair, just below Armageddon's Blade at 128, which this
    // enum already byte-proves.
    eArtifactSeaCaptainsHat = 0x7b,
    eArtifactSpellbindersHat = 0x7c,
    // hero::get_hit_point_bonus (0x4e5b80) gates +1 / +1 / +2 hit
    // points on 0x5e / 0x5f / 0x60 and a further quarter of the
    // creature's own hit points on 0x83. DC 94/95/96 are
    // eArtifactRingOfVitality / eArtifactRingOfLife /
    // eArtifactVialOfLifeblood, whose HoMM3 effects are exactly
    // +1/+1/+2 health, and 0x83 (131) is their Shadow of Death
    // combination, the Elixir of Life - past the DC roster, same
    // Complete band as the other combos above.
    eArtifactRingOfVitality = 0x5e,
    eArtifactRingOfLife = 0x5f,
    eArtifactVialOfLifeblood = 0x60,
    eArtifactElixirOfLife = 0x83,
    kNumArtifacts = 144,
    eArtifactNecklaceOfSwiftness = 0x61,
    eArtifactCapeOfVelocity = 0x63,
    // The ONE artifact hero::get_spell_level (0x4e5080) and
    // hero::GetManaCost (0x4e5240) special-case, and they special-case
    // it against exactly one spell: id 0x1a, eSpellArmageddon. Wearing
    // it makes Armageddon EXPERT regardless of the hero's schools -
    // the Armageddon's Blade rule. 128 is past the DC's AB-era roster
    // (the blade is a Shadow of Death artifact), but the pairing with
    // eSpellArmageddon is the identification, and 128 sits in the same
    // Complete-era band the combat artifact roster already byte-proves
    // twice (0x86 / 0x89).
    eArtifactArmageddonsBlade = 0x80,
    // The two combination artifacts that auto-cast at the top of their
    // owner's combat turn, and combatManager::SetNextArmy (0x465330) is
    // the one body that proves both. It asks hero::IsWieldingArtifact
    // for 0x81 and casts exactly eSpellPrayer; it asks for 0x84 and
    // casts exactly eSpellSlow, eSpellCurse, eSpellWeakness and
    // eSpellMisfortune, in that order. Those two spell sets ARE the
    // identification - the Angelic Alliance's Prayer and the Armor of
    // the Damned's Slow/Curse/Weakness/Misfortune - and both ids fall
    // exactly where the Complete-era combination run this header
    // already anchors at both ends puts them: 0x80 Armageddon's Blade
    // above, 0x82 Cloak of the Undead King and 0x83 Elixir of Life
    // below, and 0x86 Power of the Dragon Father / 0x89 Bow of the
    // Sharpshooter / 0x8b Ring of the Magi further on.
    // Corroborated a second time by combatManager::ShowSpellMessage
    // (0x5a8950), which names the CASTER of an artifact-cast spell out
    // of akArtifactTraits at exactly these two rows - 0x81 for Prayer,
    // 0x84 for the Slow/Curse/Weakness/Misfortune group - and reaches
    // them from the spell ids alone, the same pairing read backwards.
    eArtifactAngelicAlliance = 0x81,
    eArtifactArmorOfTheDamned = 0x84,
    // hero::GetNecromancyCreature (0x4e3c60) gates its whole
    // Walking Dead / Wight / Lich ladder on artifact 0x82 - which is
    // precisely what the Cloak of the Undead King does in HoMM3, and
    // the ladder IS the identification. Also a Shadow of Death combo,
    // hence past the DC roster.
    eArtifactCloakOfTheUndeadKing = 0x82,
    // The fourth gate of GetSpellDurationBonus, worth +50 rounds. 139
    // is past the DC's AB-era roster, but the +50-round effect is
    // unique to the Ring of the Magi, and the Complete numbering that
    // places it at 139 is the one the combat artifact roster already
    // byte-proves twice - Power of the Dragon Father 0x86 (134) and
    // Bow of the Sharpshooter 0x89 (137).
    eArtifactRingOfTheMagi = 0x8b,
    // Retail GetArmyMorale/GetLuck prove the morale/luck constants; spell
    // immunity gates prove the pendant, sphere and orb constants.
    // combatManager::can_cast_spells (0x41f890) gates a hero cast on
    // slot 0 and then refuses every cast when either combat hero
    // wields 0x7e - the pair the decode note above already calls out
    // (spellbook first, inhibition 0x7e).
    eArtifactSpellbook = 0x0,
    eArtifactBadgeOfCourage = 0x31,
    // Dreamcast eArtifactRecantersCloak (83): the AI casters refuse every
    // spell above level 2 while either hero wears it.
    eArtifactRecantersCloak = 0x53,
    eArtifactSpiritOfOppression = 0x54,
    eArtifactHourglassOfTheEvilHour = 0x55,
    // The two obstacle-penalty bows: combatManager::ShotIsThroughWall
    // (0x467510) waives the town-wall penalty for a shooter whose own
    // hero wields either of them, pushing 0x5b then 0x89 into
    // hero::IsWieldingArtifact. Exactly two artifacts in HoMM3 cancel
    // the obstacle/wall penalty - the Golden Bow and its combination
    // successor, the Bow of the Sharpshooter - so the semantics pin
    // the pairing. NH3API spellings; both values retail-proven by the
    // pushed immediates. (0x89 is also eCreatureSharpshooter's id in
    // the unrelated creature domain - a coincidence of numbering, not
    // a shared enum.)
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
    // NH3API VIAL_OF_DRAGON_BLOOD; the first Armageddon's Blade id, one past
    // Dreamcast's RoE kNumArtifacts (127).
    eArtifactVialOfDragonBlood = 0x7f,
    eArtifactPowerOfTheDragonFather = 0x86,
    eArtifactBowOfTheSharpshooter = 0x89,
    // The rest of the ids the game passes to its artifact predicates
    // (hero::IsWieldingArtifact, playerData::hasGivenArtifact): the luck
    // and morale charms, the necromancy and movement artifacts, the
    // no-retreat shackles and the two Shadow of Death combinations.
    // Dreamcast TArtifact names every RoE/AB id at the same value
    // (eArtifactStillEyeOfTheDragon .. eArtifactShacklesOfWar); NH3API
    // spellings, and NH3API's numbering for 133 and 136.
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
    // every id below kNumArtifacts. Dreamcast TArtifact names 0..126
    // (eArtifactCentaursAxe = 7 .. eArtifactEndlessPurseOfGold = 117,
    // with Inexhaustable for 112 and 114); the spellings are NH3API's,
    // as above, and NH3API alone names Complete's 138 and 140..143.
    // artifact.cpp's g_combinationArtifactTable and g_disabledArtifacts
    // and game.cpp's resource-producing artifacts use them; game::PerDay
    // is the retail body that identifies 138: its wearer's mana is
    // restored in full instead of by the Mysticism increment.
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
// at eArtifactVialOfDragonBlood (Dreamcast's kNumArtifacts, 127) and
// Armageddon's Blade's before the first SoD combination artifact. The map
// editor's artifact lists, victory conditions and monster treasure stop at
// these for older maps, the campaign editor's crossover planes for older
// campaign files, and the random map generator for AB maps.
enum {
    kNumRoEArtifacts = eArtifactVialOfDragonBlood,
    kNumABArtifacts = eArtifactAngelicAlliance
};

#endif // HOMM3_ARTIFACT_TYPE_H
