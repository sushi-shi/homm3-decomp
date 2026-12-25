// Edit > Find builds its list once in display order. General patterns
// match only the object type. The more specific ones also check the
// subtype, such as the artifact on the ground or the mine's resource.
//
// Evidence: h3maped 0x41a7b8..0x41df9c; GOG only.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <vector>

#include "artifact.h"
#include "objnames.h"
#include "retailobjecttype.h"
#include "va.h"
#include "Editor/FindDlg.h"
#include "Editor/GameObject.h"
#include "Editor/GameResource.h"
#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/Monster.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/Town.h"

namespace {

// One entry of the find list: its name and the objects it finds.
class TObjectPattern {
public:
    TObjectPattern(const char* pName) : _m_pName(pName) {}
    virtual ~TObjectPattern() {}

    virtual bool matches(const TGameObject& object) const = 0;

    const char* getName() const { return _m_pName; }

private:
    const char* _m_pName;
};

// The objects of one type.
class TSingleTypePattern : public TObjectPattern {
public:
    TSingleTypePattern(const char* pName, TAdventureObjectType type) : TObjectPattern(pName), _m_type(type) {}

    virtual bool matches(const TGameObject& object) const;

private:
    TAdventureObjectType _m_type;
};

// The objects of one type and subtype.
class TSingleTypeSingleExtraPattern : public TObjectPattern {
public:
    TSingleTypeSingleExtraPattern(const char* pName, TAdventureObjectType type, int extra)
        : TObjectPattern(pName), _m_type(type), _m_extra(extra) {}

    virtual bool matches(const TGameObject& object) const;

private:
    TAdventureObjectType _m_type;
    int _m_extra;
};

// The objects of one type and either of two subtypes.
class TSingleTypeDoubleExtraPattern : public TObjectPattern {
public:
    TSingleTypeDoubleExtraPattern(const char* pName, TAdventureObjectType type, int extra1, int extra2)
        : TObjectPattern(pName), _m_type(type), _m_extra1(extra1), _m_extra2(extra2) {}

    virtual bool matches(const TGameObject& object) const;

private:
    TAdventureObjectType _m_type;
    int _m_extra1;
    int _m_extra2;
};

// The objects of either of two types.
class TDoubleTypePattern : public TObjectPattern {
public:
    TDoubleTypePattern(const char* pName, TAdventureObjectType type1, TAdventureObjectType type2)
        : TObjectPattern(pName), _m_type1(type1), _m_type2(type2) {}

    virtual bool matches(const TGameObject& object) const;

private:
    TAdventureObjectType _m_type1;
    TAdventureObjectType _m_type2;
};

// The objects of either of two types and one subtype.
class TDoubleTypeSingleExtraPattern : public TObjectPattern {
public:
    TDoubleTypeSingleExtraPattern(const char* pName, TAdventureObjectType type1, TAdventureObjectType type2, int extra)
        : TObjectPattern(pName), _m_type1(type1), _m_type2(type2), _m_extra(extra) {}

    virtual bool matches(const TGameObject& object) const;

private:
    TAdventureObjectType _m_type1;
    TAdventureObjectType _m_type2;
    int _m_extra;
};

// An object type, named after it.
class TGeneralSingleTypePattern : public TSingleTypePattern {
public:
    TGeneralSingleTypePattern(TAdventureObjectType type)
        : TSingleTypePattern(akAdvObjectTypeTraits[type].m_name, type) {}
};

// An object type and its second spelling, named after the first.
class TGeneralDoubleTypePattern : public TDoubleTypePattern {
public:
    TGeneralDoubleTypePattern(TAdventureObjectType type1, TAdventureObjectType type2)
        : TDoubleTypePattern(akAdvObjectTypeTraits[type1].m_name, type1, type2) {}
};

class TArtifactPattern : public TSingleTypeSingleExtraPattern {
public:
    TArtifactPattern(int artifact)
        : TSingleTypeSingleExtraPattern(akArtifactTraits[artifact].m_name, ARTIFACT, artifact) {}
};

class TCreatureBankPattern : public TSingleTypeSingleExtraPattern {
public:
    TCreatureBankPattern(int bank)
        : TSingleTypeSingleExtraPattern(akCreatureBankTypeTraits[bank].m_name, CREATURE_BANK, bank) {}
};

class TGenerator1Pattern : public TSingleTypeSingleExtraPattern {
public:
    TGenerator1Pattern(int generator)
        : TSingleTypeSingleExtraPattern(TGenerator::s_akGenerator1TypeTraits[generator].m_name, CREATURE_GENERATOR_1,
                                        generator) {}
};

// A dwelling and its second subtype (the same creatures).
class TGenerator1DoublePattern : public TSingleTypeDoubleExtraPattern {
public:
    TGenerator1DoublePattern(int generator1, int generator2)
        : TSingleTypeDoubleExtraPattern(TGenerator::s_akGenerator1TypeTraits[generator1].m_name,
                                        CREATURE_GENERATOR_1, generator1, generator2) {}
};

class TGenerator4Pattern : public TSingleTypeSingleExtraPattern {
public:
    TGenerator4Pattern(int generator)
        : TSingleTypeSingleExtraPattern(TGenerator::s_akGenerator4TypeTraits[generator].m_name, CREATURE_GENERATOR_4,
                                        generator) {}
};

class TGarrisonPattern : public TDoubleTypeSingleExtraPattern {
public:
    TGarrisonPattern(int garrison)
        : TDoubleTypeSingleExtraPattern(TGarrison::s_akTypeTraits[garrison].m_name, GARRISON, GARRISON2, garrison) {}
};

class THeroClassPattern : public TSingleTypeSingleExtraPattern {
public:
    THeroClassPattern(int heroClass)
        : TSingleTypeSingleExtraPattern(THero::s_akClassTraits[heroClass].m_name, HERO, heroClass) {}
};

class TMinePattern : public TDoubleTypeSingleExtraPattern {
public:
    TMinePattern(int mine)
        : TDoubleTypeSingleExtraPattern(TMine::s_akMineTypeTraits[mine].m_name, MINE, ABANDONED_MINE, mine) {}
};

class TCreaturePattern : public TSingleTypeSingleExtraPattern {
public:
    TCreaturePattern(int creature)
        : TSingleTypeSingleExtraPattern(akCreatureTypeTraits[creature].m_name, MONSTER, creature) {}
};

class TResourcePattern : public TSingleTypeSingleExtraPattern {
public:
    TResourcePattern(int resource)
        : TSingleTypeSingleExtraPattern(akGameResourceTypeTraits[resource].m_name, RESOURCE, resource) {}
};

class TTownTypePattern : public TSingleTypeSingleExtraPattern {
public:
    TTownTypePattern(int townType)
        : TSingleTypeSingleExtraPattern(TTown::s_akTypeTraits[townType].m_pName, TOWN, townType) {}
};

// The find list, built on first use.
class TPatterns : public std::vector<const TObjectPattern*> {
public:
    TPatterns();

private:
    // Appends a table's entries (one instance per table type).
    template <class TTable>
    void _add(const TTable& aPattern)
    {
        for (unsigned int i = 0; i < sizeof(aPattern) / sizeof(aPattern[0]); i++)
            push_back(&aPattern[i]);
    }
};

}

VA(0x0041a7b8, 0x15)
bool TSingleTypePattern::matches(const TGameObject& object) const
{
    return object.getType() == _m_type;
}

VA(0x0041a7cd, 0x21)
bool TSingleTypeSingleExtraPattern::matches(const TGameObject& object) const
{
    return object.getType() == _m_type && object.getExtra() == _m_extra;
}

VA(0x0041a7ee, 0x26)
bool TSingleTypeDoubleExtraPattern::matches(const TGameObject& object) const
{
    return object.getType() == _m_type && (object.getExtra() == _m_extra1 || object.getExtra() == _m_extra2);
}

VA(0x0041a814, 0x1e)
bool TDoubleTypePattern::matches(const TGameObject& object) const
{
    return object.getType() == _m_type1 || object.getType() == _m_type2;
}

VA(0x0041a832, 0x26)
bool TDoubleTypeSingleExtraPattern::matches(const TGameObject& object) const
{
    return (object.getType() == _m_type1 || object.getType() == _m_type2) && object.getExtra() == _m_extra;
}

// Build the find list: the types named after themselves, the types that
// come in two spellings, then one entry per artifact, creature bank,
// dwelling, garrison, hero class, mine, creature, resource and town type.
//
// Evidence: The patterns take and keep their object types as
// TAdventureObjectType, the type TGameObject::getType() returns and
// matches() compares with; subtypes stay int. The general constructors
// index the traits with the enum, so the C2 root budget runs out three
// TArtifactPattern sites before the end of that table. With int types it
// runs out three sites later (99.42%); enum general constructors over int
// bases convert twice per pattern (99.41%), one class alone 99.78%.
VA(0x0041a858, 0x2c57)
TPatterns::TPatterns()
{
    DATA_COMPGEN_GUARD(0x0059d1fc, generalPatternsGuard, akGeneralSingleTypePatterns)
    VA_COMPGEN(0x0041d809, 0x14, STATIC_DTOR, akGeneralSingleTypePatterns)
    DATA(0x0059cc50) static const TGeneralSingleTypePattern akGeneralSingleTypePatterns[] = {
        TGeneralSingleTypePattern(ALTAR_OF_SACRIFICE),
        TGeneralSingleTypePattern(ARENA),
        TGeneralSingleTypePattern(ARTIFACT),
        TGeneralSingleTypePattern(BLACK_BOX),
        TGeneralSingleTypePattern(BLACK_MARKET),
        TGeneralSingleTypePattern(BOAT),
        TGeneralSingleTypePattern(BORDER_GUARD),
        TGeneralSingleTypePattern(BORDER_TENT),
        TGeneralSingleTypePattern(BUOY),
        TGeneralSingleTypePattern(CAMPFIRE),
        TGeneralSingleTypePattern(CARTOGRAPHER),
        TGeneralSingleTypePattern(CLOVER_FIELD),
        TGeneralSingleTypePattern(COVER_OF_DARKNESS),
        TGeneralSingleTypePattern(DEAD_GUY),
        TGeneralSingleTypePattern(DEFENSE_TOWER),
        TGeneralSingleTypePattern(DERELICT_SHIP),
        TGeneralSingleTypePattern(DRAGON_CITY),
        TGeneralSingleTypePattern(EVENT),
        TGeneralSingleTypePattern(EYE_OF_MAGI),
        TGeneralSingleTypePattern(FAERIE_RING),
        TGeneralSingleTypePattern(FLOTSAM),
        TGeneralSingleTypePattern(FOUNTAIN_OF_FORTUNE),
        TGeneralSingleTypePattern(FOUNTAIN_OF_YOUTH),
        TGeneralSingleTypePattern(GARDEN_OF_REVELATION),
        TGeneralSingleTypePattern(HERO),
        TGeneralSingleTypePattern(HILL_FORT),
        TGeneralSingleTypePattern(HOLY_GRAIL),
        TGeneralSingleTypePattern(HUT_OF_MAGI),
        TGeneralSingleTypePattern(IDOL_OF_FORTUNE),
        TGeneralSingleTypePattern(LEAN_TO),
        TGeneralSingleTypePattern(LIBRARY),
        TGeneralSingleTypePattern(LIGHTHOUSE),
        TGeneralSingleTypePattern(LITH_ONEWAY_ENTRANCE),
        TGeneralSingleTypePattern(LITH_ONEWAY_EXIT),
        TGeneralSingleTypePattern(LITH_TWOWAY),
        TGeneralSingleTypePattern(MAGIC_SCHOOL),
        TGeneralSingleTypePattern(MAGIC_SPRING),
        TGeneralSingleTypePattern(MAGIC_WELL),
        TGeneralSingleTypePattern(MERC_CAMP),
        TGeneralSingleTypePattern(MERMAID),
        TGeneralSingleTypePattern(MONSTER),
        TGeneralSingleTypePattern(MYSTICAL_GARDEN),
        TGeneralSingleTypePattern(OASIS),
        TGeneralSingleTypePattern(OBELISK),
        TGeneralSingleTypePattern(OBSERVATORY),
        TGeneralSingleTypePattern(OCEAN_BOTTLE),
        TGeneralSingleTypePattern(PILLAR_OF_FIRE),
        TGeneralSingleTypePattern(POWER_SCHOOL),
        TGeneralSingleTypePattern(PRISON),
        TGeneralSingleTypePattern(PYRAMID),
        TGeneralSingleTypePattern(RALLY_FLAG),
        TGeneralSingleTypePattern(RANDOM_ARTIFACT),
        TGeneralSingleTypePattern(RANDOM_ARTIFACT_1),
        TGeneralSingleTypePattern(RANDOM_ARTIFACT_2),
        TGeneralSingleTypePattern(RANDOM_ARTIFACT_3),
        TGeneralSingleTypePattern(RANDOM_ARTIFACT_4),
        TGeneralSingleTypePattern(RANDOM_HERO),
        TGeneralSingleTypePattern(RANDOM_MONSTER),
        TGeneralSingleTypePattern(RANDOM_MONSTER_1),
        TGeneralSingleTypePattern(RANDOM_MONSTER_2),
        TGeneralSingleTypePattern(RANDOM_MONSTER_3),
        TGeneralSingleTypePattern(RANDOM_MONSTER_4),
        TGeneralSingleTypePattern(RANDOM_RESOURCE),
        TGeneralSingleTypePattern(RANDOM_TOWN),
        TGeneralSingleTypePattern(REFUGEE_CAMP),
        TGeneralSingleTypePattern(RESOURCE),
        TGeneralSingleTypePattern(SANCTUARY),
        TGeneralSingleTypePattern(SCHOLAR),
        TGeneralSingleTypePattern(SEA_CHEST),
        TGeneralSingleTypePattern(SEER),
        TGeneralSingleTypePattern(SEPULCHER),
        TGeneralSingleTypePattern(SHIPWRECK),
        TGeneralSingleTypePattern(SHIPWRECK_SURVIVOR),
        TGeneralSingleTypePattern(SHIPYARD),
        TGeneralSingleTypePattern(SHRINE1),
        TGeneralSingleTypePattern(SHRINE2),
        TGeneralSingleTypePattern(SHRINE3),
        TGeneralSingleTypePattern(SIGN),
        TGeneralSingleTypePattern(SIREN),
        TGeneralSingleTypePattern(SPELL_SCROLL),
        TGeneralSingleTypePattern(STABLES),
        TGeneralSingleTypePattern(TAVERN),
        TGeneralSingleTypePattern(TEMPLE),
        TGeneralSingleTypePattern(THIEVES_DEN),
        TGeneralSingleTypePattern(TOWN),
        TGeneralSingleTypePattern(TRAINING_GROUNDS),
        TGeneralSingleTypePattern(TREASURE_CHEST),
        TGeneralSingleTypePattern(TREE_OF_KNOWLEDGE),
        TGeneralSingleTypePattern(UNDERGROUND_GATE),
        TGeneralSingleTypePattern(UNIVERSITY),
        TGeneralSingleTypePattern(WAGON),
        TGeneralSingleTypePattern(WAR_MACHINE_FACTORY),
        TGeneralSingleTypePattern(WAR_SCHOOL),
        TGeneralSingleTypePattern(WARRIOR_TOMB),
        TGeneralSingleTypePattern(WATER_WHEEL),
        TGeneralSingleTypePattern(WATERING_HOLE),
        TGeneralSingleTypePattern(WHIRLPOOL),
        TGeneralSingleTypePattern(WINDMILL),
        TGeneralSingleTypePattern(WITCH_HUT),
        TGeneralSingleTypePattern(RANDOM_MONSTER_5),
        TGeneralSingleTypePattern(RANDOM_MONSTER_6),
        TGeneralSingleTypePattern(RANDOM_MONSTER_7),
        TGeneralSingleTypePattern(TERRAIN_DESERT_HILLS),
        TGeneralSingleTypePattern(TERRAIN_DIRT_HILLS),
        TGeneralSingleTypePattern(TERRAIN_GRASS_HILLS),
        TGeneralSingleTypePattern(TERRAIN_ROUGH_HILLS),
        TGeneralSingleTypePattern(TERRAIN_SUBTERRANEAN_ROCKS),
        TGeneralSingleTypePattern(TERRAIN_SWAMP_FOLIAGE),
        TGeneralSingleTypePattern(BORDER_GATE),
        TGeneralSingleTypePattern(FREELANCERS_GUILD),
        TGeneralSingleTypePattern(HERO_PLACEHOLDER),
        TGeneralSingleTypePattern(QUEST_GUARD),
        TGeneralSingleTypePattern(RANDOM_DWELLING),
        TGeneralSingleTypePattern(CLOVER_FIELD_2),
        TGeneralSingleTypePattern(EVIL_FOG),
        TGeneralSingleTypePattern(FAVORABLE_WINDS),
        TGeneralSingleTypePattern(FIERY_FIELDS),
        TGeneralSingleTypePattern(HOLY_GROUND),
        TGeneralSingleTypePattern(LUCID_POOLS),
        TGeneralSingleTypePattern(MAGIC_CLOUDS),
        TGeneralSingleTypePattern(ROCKLANDS)
    };
    VA_COMPGEN(0x0041d7f5, 0x14, STATIC_DTOR, akGeneralDoubleTypePatterns)
    DATA(0x0059c980) static const TGeneralDoubleTypePattern akGeneralDoubleTypePatterns[] = {
        TGeneralDoubleTypePattern(MINE, ABANDONED_MINE),
        TGeneralDoubleTypePattern(TRADING_POST, TRADING_POST_2),
        TGeneralDoubleTypePattern(TERRAIN_BRUSH, TERRAIN_BRUSH_2),
        TGeneralDoubleTypePattern(TERRAIN_BUSH, TERRAIN_BUSH_2),
        TGeneralDoubleTypePattern(TERRAIN_CACTUS, TERRAIN_CACTUS_2),
        TGeneralDoubleTypePattern(TERRAIN_CANYON, TERRAIN_CANYON_2),
        TGeneralDoubleTypePattern(TERRAIN_CRATER, TERRAIN_CRATER_2),
        TGeneralDoubleTypePattern(TERRAIN_DEAD_VEGETATION, TERRAIN_DEAD_VEGETATION_2),
        TGeneralDoubleTypePattern(TERRAIN_FLOWER, TERRAIN_FLOWER_2),
        TGeneralDoubleTypePattern(TERRAIN_FROZEN_LAKE, TERRAIN_FROZEN_LAKE_2),
        TGeneralDoubleTypePattern(TERRAIN_HEDGE, TERRAIN_HEDGE_2),
        TGeneralDoubleTypePattern(TERRAIN_HILL, TERRAIN_HILL_2),
        TGeneralDoubleTypePattern(TERRAIN_HOLE, TERRAIN_HOLE_2),
        TGeneralDoubleTypePattern(TERRAIN_KELP, TERRAIN_KELP_2),
        TGeneralDoubleTypePattern(TERRAIN_LAKE, TERRAIN_LAKE_2),
        TGeneralDoubleTypePattern(TERRAIN_LAVA_FLOW, TERRAIN_LAVA_FLOW_2),
        TGeneralDoubleTypePattern(TERRAIN_LAVA_LAKE, TERRAIN_LAVA_LAKE_2),
        TGeneralDoubleTypePattern(TERRAIN_MUSHROOM, TERRAIN_MUSHROOM_2),
        TGeneralDoubleTypePattern(TERRAIN_LOG, TERRAIN_LOG_2),
        TGeneralDoubleTypePattern(TERRAIN_MANDRAKE, TERRAIN_MANDRAKE_2),
        TGeneralDoubleTypePattern(TERRAIN_MOSS, TERRAIN_MOSS_2),
        TGeneralDoubleTypePattern(TERRAIN_MOUND, TERRAIN_MOUND_2),
        TGeneralDoubleTypePattern(TERRAIN_MOUNTAIN, TERRAIN_MOUNTAIN_2),
        TGeneralDoubleTypePattern(TERRAIN_OAK_TREE, TERRAIN_OAK_TREE_2),
        TGeneralDoubleTypePattern(TERRAIN_OUTCROPPING, TERRAIN_OUTCROPPING_2),
        TGeneralDoubleTypePattern(TERRAIN_PINE_TREE, TERRAIN_PINE_TREE_2),
        TGeneralDoubleTypePattern(TERRAIN_PLANT, TERRAIN_PLANT_2),
        TGeneralDoubleTypePattern(TERRAIN_RIVER_DELTA, TERRAIN_RIVER_DELTA_2),
        TGeneralDoubleTypePattern(TERRAIN_ROCK, TERRAIN_ROCK_2),
        TGeneralDoubleTypePattern(TERRAIN_SAND_DUNE, TERRAIN_SAND_DUNE_2),
        TGeneralDoubleTypePattern(TERRAIN_SAND_PIT, TERRAIN_SAND_PIT_2),
        TGeneralDoubleTypePattern(TERRAIN_SHRUB, TERRAIN_SHRUB_2),
        TGeneralDoubleTypePattern(TERRAIN_SKULL, TERRAIN_SKULL_2),
        TGeneralDoubleTypePattern(TERRAIN_STALAGMITE, TERRAIN_STALAGMITE_2),
        TGeneralDoubleTypePattern(TERRAIN_STUMP, TERRAIN_STUMP_2),
        TGeneralDoubleTypePattern(TERRAIN_TAR_PIT, TERRAIN_TAR_PIT_2),
        TGeneralDoubleTypePattern(TERRAIN_TREE, TERRAIN_TREE_2),
        TGeneralDoubleTypePattern(TERRAIN_VINE, TERRAIN_VINE_2),
        TGeneralDoubleTypePattern(TERRAIN_VOLCANIC_VENT, TERRAIN_VOLCANIC_VENT_2),
        TGeneralDoubleTypePattern(TERRAIN_VOLCANO, TERRAIN_VOLCANO_2),
        TGeneralDoubleTypePattern(TERRAIN_WILLOW_TREE, TERRAIN_WILLOW_TREE_2),
        TGeneralDoubleTypePattern(TERRAIN_YUCCA_TREE, TERRAIN_YUCCA_TREE_2),
        TGeneralDoubleTypePattern(TERRAIN_REEF, TERRAIN_REEF_2),
        TGeneralDoubleTypePattern(CURSED_GROUND, CURSED_GROUND_2),
        TGeneralDoubleTypePattern(MAGIC_PLAINS, MAGIC_PLAINS_2)
    };
    VA_COMPGEN(0x0041d7de, 0x17, STATIC_DTOR, akArtifactPatterns)
    DATA(0x0059c120) static const TArtifactPattern akArtifactPatterns[] = {
        TArtifactPattern(eArtifactCentaursAxe),
        TArtifactPattern(eArtifactBlackshardOfTheDeadKnight),
        TArtifactPattern(eArtifactGreaterGnollsFlail),
        TArtifactPattern(eArtifactOgresClubOfHavoc),
        TArtifactPattern(eArtifactSwordOfHellfire),
        TArtifactPattern(eArtifactTitansGladius),
        TArtifactPattern(eArtifactShieldOfTheDwarvenLords),
        TArtifactPattern(eArtifactShieldOfTheYawningDead),
        TArtifactPattern(eArtifactBucklerOfTheGnollKing),
        TArtifactPattern(eArtifactTargOfTheRampagingOgre),
        TArtifactPattern(eArtifactShieldOfTheDamned),
        TArtifactPattern(eArtifactSentinelsShield),
        TArtifactPattern(eArtifactHelmOfTheAlabasterUnicorn),
        TArtifactPattern(eArtifactSkullHelmet),
        TArtifactPattern(eArtifactHelmOfTheChaos),
        TArtifactPattern(eArtifactCrownOfTheSupremeMagi),
        TArtifactPattern(eArtifactHellstormHelmet),
        TArtifactPattern(eArtifactThunderHelmet),
        TArtifactPattern(eArtifactBreastplateOfPetrifiedWood),
        TArtifactPattern(eArtifactRibCage),
        TArtifactPattern(eArtifactScalesOfTheGreaterBasilisk),
        TArtifactPattern(eArtifactTunicOfTheCyclopsKing),
        TArtifactPattern(eArtifactBreastplateOfBrimstone),
        TArtifactPattern(eArtifactTitansCuirass),
        TArtifactPattern(eArtifactArmorOfWonder),
        TArtifactPattern(eArtifactSandalsOfTheSaint),
        TArtifactPattern(eArtifactCelestialNecklaceOfBliss),
        TArtifactPattern(eArtifactLionsShieldOfCourage),
        TArtifactPattern(eArtifactSwordOfJudgement),
        TArtifactPattern(eArtifactHelmOfHeavenlyEnlightenment),
        TArtifactPattern(eArtifactQuietEyeOfTheDragon),
        TArtifactPattern(eArtifactRedDragonFlameTongue),
        TArtifactPattern(eArtifactDragonScaleShield),
        TArtifactPattern(eArtifactDragonScaleArmor),
        TArtifactPattern(eArtifactDragonboneGreaves),
        TArtifactPattern(eArtifactDragonWingTabard),
        TArtifactPattern(eArtifactNecklaceOfDragonteeth),
        TArtifactPattern(eArtifactCrownOfDragonTooth),
        TArtifactPattern(eArtifactStillEyeOfTheDragon),
        TArtifactPattern(eArtifactCloverOfFortune),
        TArtifactPattern(eArtifactCardsOfProphecy),
        TArtifactPattern(eArtifactLadybirdOfLuck),
        TArtifactPattern(eArtifactBadgeOfCourage),
        TArtifactPattern(eArtifactCrestOfValor),
        TArtifactPattern(eArtifactGlyphOfGallantry),
        TArtifactPattern(eArtifactSpeculum),
        TArtifactPattern(eArtifactSpyglass),
        TArtifactPattern(eArtifactAmuletOfTheUndertaker),
        TArtifactPattern(eArtifactVampiresCowl),
        TArtifactPattern(eArtifactDeadMansBoots),
        TArtifactPattern(eArtifactGarnitureOfInterference),
        TArtifactPattern(eArtifactSurcoatOfCounterpoise),
        TArtifactPattern(eArtifactBootsOfPolarity),
        TArtifactPattern(eArtifactBowOfElvenCherrywood),
        TArtifactPattern(eArtifactBowstringOfTheUnicornsMane),
        TArtifactPattern(eArtifactAngelFeatherArrows),
        TArtifactPattern(eArtifactBirdOfPerception),
        TArtifactPattern(eArtifactStoicWatchman),
        TArtifactPattern(eArtifactEmblemOfCognizance),
        TArtifactPattern(eArtifactStatesmansMedal),
        TArtifactPattern(eArtifactDiplomatsRing),
        TArtifactPattern(eArtifactAmbassadorsSash),
        TArtifactPattern(eArtifactRingOfTheWayfarer),
        TArtifactPattern(eArtifactEquestriansGloves),
        TArtifactPattern(eArtifactNecklaceOfOceanGuidance),
        TArtifactPattern(eArtifactAngelWings),
        TArtifactPattern(eArtifactCharmOfMana),
        TArtifactPattern(eArtifactTalismanOfMana),
        TArtifactPattern(eArtifactMysticOrbOfMana),
        TArtifactPattern(eArtifactCollarOfConjuring),
        TArtifactPattern(eArtifactRingOfConjuring),
        TArtifactPattern(eArtifactCapeOfConjuring),
        TArtifactPattern(eArtifactOrbOfTheFirmament),
        TArtifactPattern(eArtifactOrbOfSilt),
        TArtifactPattern(eArtifactOrbOfTempestuousFire),
        TArtifactPattern(eArtifactOrbOfDrivingRain),
        TArtifactPattern(eArtifactRecantersCloak),
        TArtifactPattern(eArtifactSpiritOfOppression),
        TArtifactPattern(eArtifactHourglassOfTheEvilHour),
        TArtifactPattern(eArtifactTomeOfFireMagic),
        TArtifactPattern(eArtifactTomeOfAirMagic),
        TArtifactPattern(eArtifactTomeOfWaterMagic),
        TArtifactPattern(eArtifactTomeOfEarthMagic),
        TArtifactPattern(eArtifactBootsOfLevitation),
        TArtifactPattern(eArtifactGoldenBow),
        TArtifactPattern(eArtifactSphereOfPermanence),
        TArtifactPattern(eArtifactOrbOfVulnerability),
        TArtifactPattern(eArtifactRingOfVitality),
        TArtifactPattern(eArtifactRingOfLife),
        TArtifactPattern(eArtifactVialOfLifeblood),
        TArtifactPattern(eArtifactNecklaceOfSwiftness),
        TArtifactPattern(eArtifactBootsOfSpeed),
        TArtifactPattern(eArtifactCapeOfVelocity),
        TArtifactPattern(eArtifactPendantOfDispassion),
        TArtifactPattern(eArtifactPendantOfSecondSight),
        TArtifactPattern(eArtifactPendantOfHoliness),
        TArtifactPattern(eArtifactPendantOfLife),
        TArtifactPattern(eArtifactPendantOfDeath),
        TArtifactPattern(eArtifactPendantOfFreeWill),
        TArtifactPattern(eArtifactPendantOfAgitation),
        TArtifactPattern(eArtifactPendantOfTotalRecall),
        TArtifactPattern(eArtifactPendantOfCourage),
        TArtifactPattern(eArtifactEverflowingCrystalCloak),
        TArtifactPattern(eArtifactRingOfInfiniteGems),
        TArtifactPattern(eArtifactEverpouringVialOfMercury),
        TArtifactPattern(eArtifactInexhaustableCartOfOre),
        TArtifactPattern(eArtifactEversmokingRingOfSulfur),
        TArtifactPattern(eArtifactInexhaustableCartOfLumber),
        TArtifactPattern(eArtifactEndlessSackOfGold),
        TArtifactPattern(eArtifactEndlessBagOfGold),
        TArtifactPattern(eArtifactEndlessPurseOfGold),
        TArtifactPattern(eArtifactLegsOfLegion),
        TArtifactPattern(eArtifactHipsOfLegion),
        TArtifactPattern(eArtifactTorsoOfLegion),
        TArtifactPattern(eArtifactArmsOfLegion),
        TArtifactPattern(eArtifactHeadOfLegion),
        TArtifactPattern(eArtifactSeaCaptainsHat),
        TArtifactPattern(eArtifactSpellbindersHat),
        TArtifactPattern(eArtifactShacklesOfWar),
        TArtifactPattern(eArtifactOrbOfInhibition),
        TArtifactPattern(eArtifactVialOfDragonBlood),
        TArtifactPattern(eArtifactArmageddonsBlade),
        TArtifactPattern(eArtifactAngelicAlliance),
        TArtifactPattern(eArtifactCloakOfTheUndeadKing),
        TArtifactPattern(eArtifactElixirOfLife),
        TArtifactPattern(eArtifactArmorOfTheDamned),
        TArtifactPattern(eArtifactStatueOfLegion),
        TArtifactPattern(eArtifactPowerOfTheDragonFather),
        TArtifactPattern(eArtifactTitansThunder),
        TArtifactPattern(eArtifactAdmiralsHat),
        TArtifactPattern(eArtifactBowOfTheSharpshooter),
        TArtifactPattern(eArtifactWizardsWell),
        TArtifactPattern(eArtifactRingOfTheMagi),
        TArtifactPattern(eArtifactCornucopia)
    };
    VA_COMPGEN(0x0041d7ca, 0x14, STATIC_DTOR, akCreatureBankPatterns)
    DATA(0x0059c0b0) static const TCreatureBankPattern akCreatureBankPatterns[] = {
        TCreatureBankPattern(0),
        TCreatureBankPattern(1),
        TCreatureBankPattern(2),
        TCreatureBankPattern(3),
        TCreatureBankPattern(4),
        TCreatureBankPattern(5),
        TCreatureBankPattern(6)
    };
    VA_COMPGEN(0x0041d7b6, 0x14, STATIC_DTOR, akGenerator1Patterns)
    DATA(0x0059bc50) static const TGenerator1Pattern akGenerator1Patterns[] = {
        TGenerator1Pattern(0),
        TGenerator1Pattern(1),
        TGenerator1Pattern(2),
        TGenerator1Pattern(3),
        TGenerator1Pattern(4),
        TGenerator1Pattern(5),
        TGenerator1Pattern(6),
        TGenerator1Pattern(8),
        TGenerator1Pattern(9),
        TGenerator1Pattern(10),
        TGenerator1Pattern(11),
        TGenerator1Pattern(12),
        TGenerator1Pattern(14),
        TGenerator1Pattern(15),
        TGenerator1Pattern(17),
        TGenerator1Pattern(18),
        TGenerator1Pattern(19),
        TGenerator1Pattern(20),
        TGenerator1Pattern(21),
        TGenerator1Pattern(22),
        TGenerator1Pattern(23),
        TGenerator1Pattern(24),
        TGenerator1Pattern(25),
        TGenerator1Pattern(26),
        TGenerator1Pattern(27),
        TGenerator1Pattern(28),
        TGenerator1Pattern(29),
        TGenerator1Pattern(30),
        TGenerator1Pattern(31),
        TGenerator1Pattern(32),
        TGenerator1Pattern(33),
        TGenerator1Pattern(34),
        TGenerator1Pattern(35),
        TGenerator1Pattern(36),
        TGenerator1Pattern(37),
        TGenerator1Pattern(38),
        TGenerator1Pattern(39),
        TGenerator1Pattern(40),
        TGenerator1Pattern(41),
        TGenerator1Pattern(42),
        TGenerator1Pattern(43),
        TGenerator1Pattern(44),
        TGenerator1Pattern(45),
        TGenerator1Pattern(46),
        TGenerator1Pattern(48),
        TGenerator1Pattern(49),
        TGenerator1Pattern(50),
        TGenerator1Pattern(52),
        TGenerator1Pattern(53),
        TGenerator1Pattern(54),
        TGenerator1Pattern(55),
        TGenerator1Pattern(56),
        TGenerator1Pattern(57),
        TGenerator1Pattern(58),
        TGenerator1Pattern(59),
        TGenerator1Pattern(60),
        TGenerator1Pattern(61),
        TGenerator1Pattern(62),
        TGenerator1Pattern(63),
        TGenerator1Pattern(64),
        TGenerator1Pattern(65),
        TGenerator1Pattern(66),
        TGenerator1Pattern(67),
        TGenerator1Pattern(73),
        TGenerator1Pattern(74),
        TGenerator1Pattern(75),
        TGenerator1Pattern(76),
        TGenerator1Pattern(77),
        TGenerator1Pattern(78),
        TGenerator1Pattern(79)
    };
    // A single search finds both subtypes in each pair.
    // Rows 68..72 of gCreatureGenerator1Types repeat the unicorn
    // and the air, earth, fire and water elementals, in that order.
    VA_COMPGEN(0x0041d7a2, 0x14, STATIC_DTOR, akGenerator1DoublePatterns)
    DATA(0x0059bbe8) static const TGenerator1DoublePattern akGenerator1DoublePatterns[] = {
        TGenerator1DoublePattern(51, 68),
        TGenerator1DoublePattern(7, 69),
        TGenerator1DoublePattern(13, 70),
        TGenerator1DoublePattern(16, 71),
        TGenerator1DoublePattern(47, 72)
    };
    VA_COMPGEN(0x0041d78e, 0x14, STATIC_DTOR, akGenerator4Patterns)
    DATA(0x0059bbc8) static const TGenerator4Pattern akGenerator4Patterns[] = {
        TGenerator4Pattern(0),
        TGenerator4Pattern(1)
    };
    // Both garrison orientations offer normal and anti-magic variants.
    VA_COMPGEN(0x0041d77a, 0x14, STATIC_DTOR, akGarrisonPatterns)
    DATA(0x0059bba0) static const TGarrisonPattern akGarrisonPatterns[] = {
        TGarrisonPattern(0),
        TGarrisonPattern(1)
    };
    // Retail bug: the two Conflux classes, Planeswalker and Elementalist,
    // are missing, so heroes cannot be searched for by these classes. The
    // general entry for heroes still finds them.
    DATA_COMPGEN_GUARD(0x0059bb98, heroClassPatternsGuard, akHeroClassPatterns)
    VA_COMPGEN(0x0041d766, 0x14, STATIC_DTOR, akHeroClassPatterns)
    DATA(0x0059ba98) static const THeroClassPattern akHeroClassPatterns[] = {
        THeroClassPattern(eClassKnight),
        THeroClassPattern(eClassCleric),
        THeroClassPattern(eClassRanger),
        THeroClassPattern(eClassDruid),
        THeroClassPattern(eClassAlchemist),
        THeroClassPattern(eClassWizard),
        THeroClassPattern(eClassPagan),
        THeroClassPattern(eClassHeretic),
        THeroClassPattern(eClassDeathKnight),
        THeroClassPattern(eClassNecromancer),
        THeroClassPattern(eClassOverlord),
        THeroClassPattern(eClassWarlock),
        THeroClassPattern(eClassBarbarian),
        THeroClassPattern(eClassBattleMage),
        THeroClassPattern(eClassBeastmaster),
        THeroClassPattern(eClassWitch)
    };
    VA_COMPGEN(0x0041d752, 0x14, STATIC_DTOR, akMinePatterns)
    DATA(0x0059b9f8) static const TMinePattern akMinePatterns[] = {
        TMinePattern(eResourceWood),
        TMinePattern(eResourceMercury),
        TMinePattern(eResourceOre),
        TMinePattern(eResourceSulfur),
        TMinePattern(eResourceCrystal),
        TMinePattern(eResourceGems),
        TMinePattern(eResourceGold),
        TMinePattern(kNumGameResourceTypes)  // Abandoned mine
    };
    VA_COMPGEN(0x0041d73b, 0x17, STATIC_DTOR, akCreaturePatterns)
    DATA(0x0059b128) static const TCreaturePattern akCreaturePatterns[] = {
        TCreaturePattern(eCreaturePikeman),
        TCreaturePattern(eCreatureHalberdier),
        TCreaturePattern(eCreatureLightCrossbowman),
        TCreaturePattern(eCreatureHeavyCrossbowman),
        TCreaturePattern(eCreatureGriffin),
        TCreaturePattern(eCreatureRoyalGriffin),
        TCreaturePattern(eCreatureSwordsman),
        TCreaturePattern(eCreatureCrusader),
        TCreaturePattern(eCreatureMonk),
        TCreaturePattern(eCreatureZealot),
        TCreaturePattern(eCreatureCavalier),
        TCreaturePattern(eCreatureChampion),
        TCreaturePattern(eCreatureAngel),
        TCreaturePattern(eCreatureArchangel),
        TCreaturePattern(eCreatureCentaur),
        TCreaturePattern(eCreatureEliteCentaur),
        TCreaturePattern(eCreatureDwarf),
        TCreaturePattern(eCreatureBattleDwarf),
        TCreaturePattern(eCreatureWoodElf),
        TCreaturePattern(eCreatureGrandElf),
        TCreaturePattern(eCreaturePegasus),
        TCreaturePattern(eCreatureSilverPegasus),
        TCreaturePattern(eCreatureTreefolk),
        TCreaturePattern(eCreatureBriarTreefolk),
        TCreaturePattern(eCreatureUnicorn),
        TCreaturePattern(eCreatureWarUnicorn),
        TCreaturePattern(eCreatureGreenDragon),
        TCreaturePattern(eCreatureGoldDragon),
        TCreaturePattern(eCreatureApprenticeGremlin),
        TCreaturePattern(eCreatureMasterGremlin),
        TCreaturePattern(eCreatureStoneGargoyle),
        TCreaturePattern(eCreatureObsidianGargoyle),
        TCreaturePattern(eCreatureStoneGolem),
        TCreaturePattern(eCreatureIronGolem),
        TCreaturePattern(eCreatureMage),
        TCreaturePattern(eCreatureArchMage),
        TCreaturePattern(eCreatureGenie),
        TCreaturePattern(eCreatureCaliph),
        TCreaturePattern(eCreatureNagaSentinel),
        TCreaturePattern(eCreatureNagaGuardian),
        TCreaturePattern(eCreatureLesserTitan),
        TCreaturePattern(eCreatureGreaterTitan),
        TCreaturePattern(eCreatureImp),
        TCreaturePattern(eCreatureFamiliar),
        TCreaturePattern(eCreatureGog),
        TCreaturePattern(eCreatureMagog),
        TCreaturePattern(eCreatureHellHound),
        TCreaturePattern(eCreatureCerberus),
        TCreaturePattern(eCreatureSingleHornedDemon),
        TCreaturePattern(eCreatureDualHornedDemon),
        TCreaturePattern(eCreaturePitFiend),
        TCreaturePattern(eCreaturePitFoe),
        TCreaturePattern(eCreatureEfreet),
        TCreaturePattern(eCreatureEfreetSultan),
        TCreaturePattern(eCreatureDevil),
        TCreaturePattern(eCreatureArchDevil),
        TCreaturePattern(eCreatureSkeleton),
        TCreaturePattern(eCreatureSkeletonWarrior),
        TCreaturePattern(eCreatureZombie),
        TCreaturePattern(eCreatureZombieLord),
        TCreaturePattern(eCreatureWight),
        TCreaturePattern(eCreatureWraith),
        TCreaturePattern(eCreatureVampire),
        TCreaturePattern(eCreatureNosferatu),
        TCreaturePattern(eCreatureLich),
        TCreaturePattern(eCreaturePowerLich),
        TCreaturePattern(eCreatureBlackKnight),
        TCreaturePattern(eCreatureBlackLord),
        TCreaturePattern(eCreatureBoneDragon),
        TCreaturePattern(eCreatureGhostDragon),
        TCreaturePattern(eCreatureTroglodyte),
        TCreaturePattern(eCreatureInfernalTroglodyte),
        TCreaturePattern(eCreatureHarpy),
        TCreaturePattern(eCreatureHarpyHag),
        TCreaturePattern(eCreatureBeholder),
        TCreaturePattern(eCreatureEvilEye),
        TCreaturePattern(eCreatureMedusa),
        TCreaturePattern(eCreatureMedusaQueen),
        TCreaturePattern(eCreatureMinotaur),
        TCreaturePattern(eCreatureMinotaurKing),
        TCreaturePattern(eCreatureManticore),
        TCreaturePattern(eCreatureScorpicore),
        TCreaturePattern(eCreatureRedDragon),
        TCreaturePattern(eCreatureBlackDragon),
        TCreaturePattern(eCreatureGoblin),
        TCreaturePattern(eCreatureHobgoblin),
        TCreaturePattern(eCreatureGoblinWolfRider),
        TCreaturePattern(eCreatureHobgoblinWolfRider),
        TCreaturePattern(eCreatureOrc),
        TCreaturePattern(eCreatureOrcChieftain),
        TCreaturePattern(eCreatureOgre),
        TCreaturePattern(eCreatureOgreMage),
        TCreaturePattern(eCreatureRoc),
        TCreaturePattern(eCreatureThunderbird),
        TCreaturePattern(eCreatureCyclops),
        TCreaturePattern(eCreatureCyclopsLord),
        TCreaturePattern(eCreatureYoungBehemoth),
        TCreaturePattern(eCreatureAncientBehemoth),
        TCreaturePattern(eCreatureGnoll),
        TCreaturePattern(eCreatureGnollMarauder),
        TCreaturePattern(eCreaturePrimitiveLizardman),
        TCreaturePattern(eCreatureAdvancedLizardman),
        TCreaturePattern(eCreatureCopperGorgon),
        TCreaturePattern(eCreatureBronzeGorgon),
        TCreaturePattern(eCreatureSerpentFly),
        TCreaturePattern(eCreatureDragonFly),
        TCreaturePattern(eCreatureBasilisk),
        TCreaturePattern(eCreatureGreaterBasilisk),
        TCreaturePattern(eCreatureWyvern),
        TCreaturePattern(eCreatureWyvernMonarch),
        TCreaturePattern(eCreatureHydra),
        TCreaturePattern(eCreatureChaosHydra),
        TCreaturePattern(eCreatureAirElemental),
        TCreaturePattern(eCreatureEarthElemental),
        TCreaturePattern(eCreatureFireElemental),
        TCreaturePattern(eCreatureWaterElemental),
        TCreaturePattern(eCreatureGoldGolem),
        TCreaturePattern(eCreatureDiamondGolem),
        TCreaturePattern(eCreaturePixie),
        TCreaturePattern(eCreatureSprite),
        TCreaturePattern(eCreaturePsychicElemental),
        TCreaturePattern(eCreatureMagicElemental),
        TCreaturePattern(eCreatureIceElemental),
        TCreaturePattern(eCreatureMagmaElemental),
        TCreaturePattern(eCreatureStormElemental),
        TCreaturePattern(eCreatureEnergyElemental),
        TCreaturePattern(eCreatureFirebird),
        TCreaturePattern(eCreaturePhoenix),
        TCreaturePattern(eCreatureAzureDragon),
        TCreaturePattern(eCreatureCrystalDragon),
        TCreaturePattern(eCreatureFaerieDragon),
        TCreaturePattern(eCreatureRustDragon),
        TCreaturePattern(eCreatureEnchanter),
        TCreaturePattern(eCreatureSharpshooter),
        TCreaturePattern(eCreatureHalfling),
        TCreaturePattern(eCreaturePeasant),
        TCreaturePattern(eCreatureBoar),
        TCreaturePattern(eCreatureMummy),
        TCreaturePattern(eCreatureNomad),
        TCreaturePattern(eCreatureRogue),
        TCreaturePattern(eCreatureTroll)
    };
    VA_COMPGEN(0x0041d727, 0x14, STATIC_DTOR, akResourcePatterns)
    DATA(0x0059b0b8) static const TResourcePattern akResourcePatterns[] = {
        TResourcePattern(eResourceWood),
        TResourcePattern(eResourceMercury),
        TResourcePattern(eResourceOre),
        TResourcePattern(eResourceSulfur),
        TResourcePattern(eResourceCrystal),
        TResourcePattern(eResourceGems),
        TResourcePattern(eResourceGold)
    };
    VA_COMPGEN(0x0041d713, 0x14, STATIC_DTOR, akTownTypePatterns)
    DATA(0x0059b028) static const TTownTypePattern akTownTypePatterns[] = {
        TTownTypePattern(eTownCastle),
        TTownTypePattern(eTownRampart),
        TTownTypePattern(eTownTower),
        TTownTypePattern(eTownInferno),
        TTownTypePattern(eTownNecropolis),
        TTownTypePattern(eTownDungeon),
        TTownTypePattern(eTownStronghold),
        TTownTypePattern(eTownFortress),
        TTownTypePattern(eTownConflux)
    };


    reserve(sizeof(akGeneralSingleTypePatterns) / sizeof(akGeneralSingleTypePatterns[0])
            + sizeof(akGeneralDoubleTypePatterns) / sizeof(akGeneralDoubleTypePatterns[0])
            + sizeof(akArtifactPatterns) / sizeof(akArtifactPatterns[0])
            + sizeof(akCreatureBankPatterns) / sizeof(akCreatureBankPatterns[0])
            + sizeof(akGenerator1Patterns) / sizeof(akGenerator1Patterns[0])
            + sizeof(akGenerator1DoublePatterns) / sizeof(akGenerator1DoublePatterns[0])
            + sizeof(akGenerator4Patterns) / sizeof(akGenerator4Patterns[0])
            + sizeof(akGarrisonPatterns) / sizeof(akGarrisonPatterns[0])
            + sizeof(akHeroClassPatterns) / sizeof(akHeroClassPatterns[0])
            + sizeof(akMinePatterns) / sizeof(akMinePatterns[0])
            + sizeof(akCreaturePatterns) / sizeof(akCreaturePatterns[0])
            + sizeof(akResourcePatterns) / sizeof(akResourcePatterns[0])
            + sizeof(akTownTypePatterns) / sizeof(akTownTypePatterns[0]));
    _add(akGeneralSingleTypePatterns);
    _add(akGeneralDoubleTypePatterns);
    _add(akArtifactPatterns);
    _add(akCreatureBankPatterns);
    _add(akGenerator1Patterns);
    _add(akGenerator1DoublePatterns);
    _add(akGenerator4Patterns);
    _add(akGarrisonPatterns);
    _add(akHeroClassPatterns);
    _add(akMinePatterns);
    _add(akCreaturePatterns);
    _add(akResourcePatterns);
    _add(akTownTypePatterns);
}

// Evidence: The patterns' implicit destructors fold onto one body.
VA_COMPGEN(0x0041d70c, 0x7, IMPLICIT_DTOR, TTownTypePattern)

inline const TPatterns& getPatterns();

VA(0x0041d81d, 0x3b)
int TFindDlg::findType(const TGameObject& object)
{
    const TPatterns& patterns = getPatterns();
    for (unsigned int i = 0; i < patterns.size(); i++) {
        if (patterns[i]->matches(object))
            return i;
    }
    return s_kNoFindType;
}

// The find list, built on the first call.
//
// Evidence: inline: its guard and list (0x5aa6e0, 0x5aa6f0) lie among the
// communal statics of the other inline functions (MainFrame's command
// texts, ArtifactsDlg's listed slots), where a static function's would lie
// in this object's own .bss.
VA(0x0041d858, 0x2b)
inline const TPatterns& getPatterns()
{
    DATA_COMPGEN_GUARD(0x005aa6e0, patternsGuard, patterns)
    VA_COMPGEN(0x0041d883, 0xa, LOCAL_STATIC_DTOR, patterns)
    VA_COMPGEN(0x0041d88d, 0x5, IMPLICIT_DTOR, TPatterns)
    DATA(0x005aa6f0) static const TPatterns patterns;
    return patterns;
}

VA(0x0041d892, 0x19)
bool TFindDlg::matches(const TGameObject& object, int findType)
{
    return getPatterns()[findType]->matches(object);
}

VA(0x0041d8ab, 0x88)
TFindDlg::TFindDlg(CWnd* pParent, int findType)
    : CDialog(TFindDlg::IDD, pParent),
      _m_findType(findType),
      _m_bSearchBackwards(false)
{
}

VA_COMPGEN(0x0041d933, 0x1c, SCALAR_DELETING_DTOR, TFindDlg)
VA_COMPGEN(0x0041d94f, 0x56, IMPLICIT_DTOR, TFindDlg)

VA(0x0041d9a5, 0x40)
void TFindDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_FIND_PREV_BUTTON, _m_findPrevButton);
    DDX_Control(pDX, IDC_FIND_NEXT_BUTTON, _m_findNextButton);
    DDX_Control(pDX, IDC_FIND_WHAT_LIST, _m_findWhatList);
}

VA(0x0041d9e5, 0x6)
BEGIN_MESSAGE_MAP(TFindDlg, CDialog)
    ON_BN_CLICKED(IDC_FIND_NEXT_BUTTON, OnFindNextButton)
    ON_BN_CLICKED(IDC_FIND_PREV_BUTTON, OnFindPrevButton)
    ON_LBN_DBLCLK(IDC_FIND_WHAT_LIST, OnDblClkFindWhatList)
    ON_LBN_SELCHANGE(IDC_FIND_WHAT_LIST, OnSelChangeFindWhatList)
    ON_LBN_SELCANCEL(IDC_FIND_WHAT_LIST, OnSelCancelFindWhatList)
    ON_WM_CREATE()
END_MESSAGE_MAP()

VA(0x0041d9eb, 0x25)
int TFindDlg::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CDialog::OnCreate(lpCreateStruct) == -1)
        return -1;
    SetWindowText(kFindCaptionStr);
    return 0;
}

// List every entry, each row's item data its index, and select the entry
// the dialog opened with; with none, both find buttons stay disabled until
// a row is selected.
VA(0x0041da10, 0x12c)
BOOL TFindDlg::OnInitDialog()
{
    GetDlgItem(IDCANCEL)->SetWindowText(kCancelStr);
    GetDlgItem(IDC_FIND_WHAT_STATIC)->SetWindowText(SFindDlgText::kFindWhatStaticStr);
    GetDlgItem(IDC_FIND_NEXT_BUTTON)->SetWindowText(SFindDlgText::kFindNextButtonStr);
    GetDlgItem(IDC_FIND_PREV_BUTTON)->SetWindowText(SFindDlgText::kFindPrevButtonStr);
    const TPatterns& patterns = getPatterns();
    CDialog::OnInitDialog();
    for (unsigned int i = 0; i < patterns.size(); i++)
        _m_findWhatList.SetItemData(_m_findWhatList.AddString(patterns[i]->getName()), i);
    if (_m_findType != s_kNoFindType) {
        int index = 0;
        while (int(_m_findWhatList.GetItemData(index)) != _m_findType)
            index++;
        _m_findWhatList.SetCurSel(index);
        _m_findWhatList.SetTopIndex(index);
    } else {
        _m_findNextButton.EnableWindow(FALSE);
        _m_findPrevButton.EnableWindow(FALSE);
    }
    return TRUE;
}

VA(0x0041db3c, 0x39)
void TFindDlg::OnOK()
{
    CDialog::OnOK();
    _m_findType = _m_findWhatList.GetItemData(_m_findWhatList.GetCurSel());
}

// Find Next and Find Previous close the dialog with their direction; a
// double click on an entry finds forwards.
VA(0x0041db75, 0xf)
void TFindDlg::OnFindNextButton()
{
    _m_bSearchBackwards = false;
    OnOK();
}

VA(0x0041db84, 0xf)
void TFindDlg::OnFindPrevButton()
{
    _m_bSearchBackwards = true;
    OnOK();
}

// Evidence: No address of its own; the linker folds it into an identical
// body.
void TFindDlg::OnDblClkFindWhatList()
{
    OnOK();
}

VA(0x0041db93, 0x1c)
void TFindDlg::OnSelChangeFindWhatList()
{
    _m_findNextButton.EnableWindow(TRUE);
    _m_findPrevButton.EnableWindow(TRUE);
}

VA(0x0041dbaf, 0x1c)
void TFindDlg::OnSelCancelFindWhatList()
{
    _m_findNextButton.EnableWindow(FALSE);
    _m_findPrevButton.EnableWindow(FALSE);
}
