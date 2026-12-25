// The town type traits: each town type's building traits and creature
// generators, named from towntype.txt, the building spreadsheets and
// crgenerc.txt.
#include "Editor/common.h"

#include <string.h>
#include <vector>

#include "va.h"
#include "autoarrayptr.h"
#include "creaturetype.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "textresource.h"
#include "Editor/MapEditorText.h"
#include "Editor/Town.h"

namespace {
// A generator of one town type's creatures.
class TAbsoluteGeneratorTraits : public TTownGeneratorTraits {
public:
    TAbsoluteGeneratorTraits(TCreatureType baseType, TCreatureType upgradeType)
        : _m_baseType(baseType), _m_upgradeType(upgradeType)
    {
    }

    virtual const char* getBaseCreatureName() const { return akCreatureTypeTraits[_m_baseType].m_name; }
    virtual const char* getUpgradeCreatureName() const { return akCreatureTypeTraits[_m_upgradeType].m_name; }

private:
    TCreatureType _m_baseType;
    TCreatureType _m_upgradeType;
};

// A random town's generator, named by level from crgenerc.txt.
class TIndeterminateGeneratorTraits : public TTownGeneratorTraits {
public:
    TIndeterminateGeneratorTraits(TTown::TGeneratorType type) : _m_type(type) {}

    static void initialize();

    virtual const char* getBaseCreatureName() const { return _s_akBaseName[_m_type]; }
    virtual const char* getUpgradeCreatureName() const { return _s_akUpgradeName[_m_type]; }

private:
    static const char* _s_akBaseName[TTown::s_kNumGeneratorTypes];
    static const char* _s_akUpgradeName[TTown::s_kNumGeneratorTypes];

    TTown::TGeneratorType _m_type;
};

const char* TIndeterminateGeneratorTraits::_s_akBaseName[TTown::s_kNumGeneratorTypes];
const char* TIndeterminateGeneratorTraits::_s_akUpgradeName[TTown::s_kNumGeneratorTypes];

void TIndeterminateGeneratorTraits::initialize()
{
    static TAutoArrayPtr<char> pNames(NULL);
    {
        TResourcePtr<TTextResource> pTextResource(ResourceManager::GetText("crgenerc.txt"));
        if (!pTextResource.get())
            throw TRuntimeError();
        int size = 0;
        unsigned int i;
        for (i = 0; i < TTown::s_kNumGeneratorTypes * 2; i++)
            size += strlen(pTextResource->GetText(i)) + 1;
        pNames = TAutoArrayPtr<char>(new char[size]);
        if (!pNames.get())
            throw TAllocationFailure();
        char* p = pNames.get();
        for (i = 0; i < TTown::s_kNumGeneratorTypes * 2; i++) {
            const char* text = pTextResource->GetText(i);
            int length = strlen(text) + 1;
            memcpy(p, text, length);
            p += length;
        }
    }
    const char* p = pNames.get();
    for (unsigned int type = 0; type < TTown::s_kNumGeneratorTypes; type++) {
        _s_akBaseName[type] = p;
        p += strlen(p) + 1;
        _s_akUpgradeName[type] = p;
        p += strlen(p) + 1;
    }
}

TTown::TBuildingTraits aCastleBuildingTraits[kNumBuildings] = {
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingTownHall),
    TTown::TBuildingTraits(eBuildingCityHall), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingFort), TTown::TBuildingTraits(eBuildingCitadel),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingMarketplace),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingMageGuild1), TTown::TBuildingTraits(eBuildingMageGuild2),
    TTown::TBuildingTraits(eBuildingMageGuild3), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingShipyard), TTown::TBuildingTraits(eBuildingTavern),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling1),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling1),
    TTown::TBuildingTraits(eBuildingDwelling2), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling3),
    TTown::TBuildingTraits(eBuildingDwelling3), TTown::TBuildingTraits(eBuildingDwelling1),
    TTown::TBuildingTraits(eBuildingDwelling4), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling5),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling6), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling7)
};

const TAbsoluteGeneratorTraits kCastleGenerator1Traits(eCreaturePikeman, eCreatureHalberdier);
const TAbsoluteGeneratorTraits kCastleGenerator2Traits(eCreatureLightCrossbowman, eCreatureHeavyCrossbowman);
const TAbsoluteGeneratorTraits kCastleGenerator3Traits(eCreatureGriffin, eCreatureRoyalGriffin);
const TAbsoluteGeneratorTraits kCastleGenerator4Traits(eCreatureSwordsman, eCreatureCrusader);
const TAbsoluteGeneratorTraits kCastleGenerator5Traits(eCreatureMonk, eCreatureZealot);
const TAbsoluteGeneratorTraits kCastleGenerator6Traits(eCreatureCavalier, eCreatureChampion);
const TAbsoluteGeneratorTraits kCastleGenerator7Traits(eCreatureAngel, eCreatureArchangel);

const TTownGeneratorTraits* const apCastleGeneratorTraits[TTown::s_kNumGeneratorTypes] = {
    &kCastleGenerator1Traits, &kCastleGenerator2Traits, &kCastleGenerator3Traits, &kCastleGenerator4Traits, &kCastleGenerator5Traits, &kCastleGenerator6Traits, &kCastleGenerator7Traits
};

TTown::TBuildingTraits aRampartBuildingTraits[kNumBuildings] = {
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingTownHall),
    TTown::TBuildingTraits(eBuildingCityHall), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingFort), TTown::TBuildingTraits(eBuildingCitadel),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingMarketplace),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingMageGuild1), TTown::TBuildingTraits(eBuildingMageGuild2),
    TTown::TBuildingTraits(eBuildingMageGuild3), TTown::TBuildingTraits(eBuildingMageGuild4),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingSpecial1),
    TTown::TBuildingTraits(eBuildingDwelling2), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling1),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling2), TTown::TBuildingTraits(eBuildingDwelling2),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling3),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling4), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling5),
    TTown::TBuildingTraits(eBuildingDwelling5), TTown::TBuildingTraits(eBuildingDwelling4),
    TTown::TBuildingTraits(eBuildingDwelling6), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling7)
};

const TAbsoluteGeneratorTraits kRampartGenerator1Traits(eCreatureCentaur, eCreatureEliteCentaur);
const TAbsoluteGeneratorTraits kRampartGenerator2Traits(eCreatureDwarf, eCreatureBattleDwarf);
const TAbsoluteGeneratorTraits kRampartGenerator3Traits(eCreatureWoodElf, eCreatureGrandElf);
const TAbsoluteGeneratorTraits kRampartGenerator4Traits(eCreaturePegasus, eCreatureSilverPegasus);
const TAbsoluteGeneratorTraits kRampartGenerator5Traits(eCreatureTreefolk, eCreatureBriarTreefolk);
const TAbsoluteGeneratorTraits kRampartGenerator6Traits(eCreatureUnicorn, eCreatureWarUnicorn);
const TAbsoluteGeneratorTraits kRampartGenerator7Traits(eCreatureGreenDragon, eCreatureGoldDragon);

const TTownGeneratorTraits* const apRampartGeneratorTraits[TTown::s_kNumGeneratorTypes] = {
    &kRampartGenerator1Traits, &kRampartGenerator2Traits, &kRampartGenerator3Traits, &kRampartGenerator4Traits, &kRampartGenerator5Traits, &kRampartGenerator6Traits, &kRampartGenerator7Traits
};

TTown::TBuildingTraits aTowerBuildingTraits[kNumBuildings] = {
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingTownHall),
    TTown::TBuildingTraits(eBuildingCityHall), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingFort), TTown::TBuildingTraits(eBuildingCitadel),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingMarketplace),
    TTown::TBuildingTraits(eBuildingMarketplace), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingMageGuild1), TTown::TBuildingTraits(eBuildingMageGuild2),
    TTown::TBuildingTraits(eBuildingMageGuild3), TTown::TBuildingTraits(eBuildingMageGuild4),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingMageGuild1), TTown::TBuildingTraits(eBuildingMageGuild1),
    TTown::TBuildingTraits(eBuildingCastle), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling1),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling2), TTown::TBuildingTraits(eBuildingDwelling2),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling3),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling4), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling5),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling6), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling7)
};

const TAbsoluteGeneratorTraits kTowerGenerator1Traits(eCreatureApprenticeGremlin, eCreatureMasterGremlin);
const TAbsoluteGeneratorTraits kTowerGenerator2Traits(eCreatureStoneGargoyle, eCreatureObsidianGargoyle);
const TAbsoluteGeneratorTraits kTowerGenerator3Traits(eCreatureStoneGolem, eCreatureIronGolem);
const TAbsoluteGeneratorTraits kTowerGenerator4Traits(eCreatureMage, eCreatureArchMage);
const TAbsoluteGeneratorTraits kTowerGenerator5Traits(eCreatureGenie, eCreatureCaliph);
const TAbsoluteGeneratorTraits kTowerGenerator6Traits(eCreatureNagaSentinel, eCreatureNagaGuardian);
const TAbsoluteGeneratorTraits kTowerGenerator7Traits(eCreatureLesserTitan, eCreatureGreaterTitan);

const TTownGeneratorTraits* const apTowerGeneratorTraits[TTown::s_kNumGeneratorTypes] = {
    &kTowerGenerator1Traits, &kTowerGenerator2Traits, &kTowerGenerator3Traits, &kTowerGenerator4Traits, &kTowerGenerator5Traits, &kTowerGenerator6Traits, &kTowerGenerator7Traits
};

TTown::TBuildingTraits aInfernoBuildingTraits[kNumBuildings] = {
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingTownHall),
    TTown::TBuildingTraits(eBuildingCityHall), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingFort), TTown::TBuildingTraits(eBuildingCitadel),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingMarketplace),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingMageGuild1), TTown::TBuildingTraits(eBuildingMageGuild2),
    TTown::TBuildingTraits(eBuildingMageGuild3), TTown::TBuildingTraits(eBuildingMageGuild4),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingFort), TTown::TBuildingTraits(eBuildingFort),
    TTown::TBuildingTraits(eBuildingMageGuild1), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling1),
    TTown::TBuildingTraits(eBuildingDwelling1), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling2), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling3),
    TTown::TBuildingTraits(eBuildingDwelling3), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling4), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling5),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling6), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling7)
};

const TAbsoluteGeneratorTraits kInfernoGenerator1Traits(eCreatureImp, eCreatureFamiliar);
const TAbsoluteGeneratorTraits kInfernoGenerator2Traits(eCreatureGog, eCreatureMagog);
const TAbsoluteGeneratorTraits kInfernoGenerator3Traits(eCreatureHellHound, eCreatureCerberus);
const TAbsoluteGeneratorTraits kInfernoGenerator4Traits(eCreatureSingleHornedDemon, eCreatureDualHornedDemon);
const TAbsoluteGeneratorTraits kInfernoGenerator5Traits(eCreaturePitFiend, eCreaturePitFoe);
const TAbsoluteGeneratorTraits kInfernoGenerator6Traits(eCreatureEfreet, eCreatureEfreetSultan);
const TAbsoluteGeneratorTraits kInfernoGenerator7Traits(eCreatureDevil, eCreatureArchDevil);

const TTownGeneratorTraits* const apInfernoGeneratorTraits[TTown::s_kNumGeneratorTypes] = {
    &kInfernoGenerator1Traits, &kInfernoGenerator2Traits, &kInfernoGenerator3Traits, &kInfernoGenerator4Traits, &kInfernoGenerator5Traits, &kInfernoGenerator6Traits, &kInfernoGenerator7Traits
};

TTown::TBuildingTraits aNecropolisBuildingTraits[kNumBuildings] = {
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingTownHall),
    TTown::TBuildingTraits(eBuildingCityHall), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingFort), TTown::TBuildingTraits(eBuildingCitadel),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingMarketplace),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingMageGuild1), TTown::TBuildingTraits(eBuildingMageGuild2),
    TTown::TBuildingTraits(eBuildingMageGuild3), TTown::TBuildingTraits(eBuildingMageGuild4),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingFort), TTown::TBuildingTraits(eBuildingMageGuild1),
    TTown::TBuildingTraits(eBuildingDwelling1), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling1),
    TTown::TBuildingTraits(eBuildingDwelling1), TTown::TBuildingTraits(eBuildingDwelling1),
    TTown::TBuildingTraits(eBuildingDwelling2), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling3),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling4), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling4), TTown::TBuildingTraits(eBuildingDwelling5),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling6), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling7)
};

const TAbsoluteGeneratorTraits kNecropolisGenerator1Traits(eCreatureSkeleton, eCreatureSkeletonWarrior);
const TAbsoluteGeneratorTraits kNecropolisGenerator2Traits(eCreatureZombie, eCreatureZombieLord);
const TAbsoluteGeneratorTraits kNecropolisGenerator3Traits(eCreatureWight, eCreatureWraith);
const TAbsoluteGeneratorTraits kNecropolisGenerator4Traits(eCreatureVampire, eCreatureNosferatu);
const TAbsoluteGeneratorTraits kNecropolisGenerator5Traits(eCreatureLich, eCreaturePowerLich);
const TAbsoluteGeneratorTraits kNecropolisGenerator6Traits(eCreatureBlackKnight, eCreatureBlackLord);
const TAbsoluteGeneratorTraits kNecropolisGenerator7Traits(eCreatureBoneDragon, eCreatureGhostDragon);

const TTownGeneratorTraits* const apNecropolisGeneratorTraits[TTown::s_kNumGeneratorTypes] = {
    &kNecropolisGenerator1Traits, &kNecropolisGenerator2Traits, &kNecropolisGenerator3Traits, &kNecropolisGenerator4Traits, &kNecropolisGenerator5Traits, &kNecropolisGenerator6Traits, &kNecropolisGenerator7Traits
};

TTown::TBuildingTraits aDungeonBuildingTraits[kNumBuildings] = {
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingTownHall),
    TTown::TBuildingTraits(eBuildingCityHall), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingFort), TTown::TBuildingTraits(eBuildingCitadel),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingMarketplace),
    TTown::TBuildingTraits(eBuildingMarketplace), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingMageGuild1), TTown::TBuildingTraits(eBuildingMageGuild2),
    TTown::TBuildingTraits(eBuildingMageGuild3), TTown::TBuildingTraits(eBuildingMageGuild4),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingMageGuild1), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling1),
    TTown::TBuildingTraits(eBuildingDwelling1), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling2), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling3),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling4), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling5),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling6), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling7)
};

const TAbsoluteGeneratorTraits kDungeonGenerator1Traits(eCreatureTroglodyte, eCreatureInfernalTroglodyte);
const TAbsoluteGeneratorTraits kDungeonGenerator2Traits(eCreatureHarpy, eCreatureHarpyHag);
const TAbsoluteGeneratorTraits kDungeonGenerator3Traits(eCreatureBeholder, eCreatureEvilEye);
const TAbsoluteGeneratorTraits kDungeonGenerator4Traits(eCreatureMedusa, eCreatureMedusaQueen);
const TAbsoluteGeneratorTraits kDungeonGenerator5Traits(eCreatureMinotaur, eCreatureMinotaurKing);
const TAbsoluteGeneratorTraits kDungeonGenerator6Traits(eCreatureManticore, eCreatureScorpicore);
const TAbsoluteGeneratorTraits kDungeonGenerator7Traits(eCreatureRedDragon, eCreatureBlackDragon);

const TTownGeneratorTraits* const apDungeonGeneratorTraits[TTown::s_kNumGeneratorTypes] = {
    &kDungeonGenerator1Traits, &kDungeonGenerator2Traits, &kDungeonGenerator3Traits, &kDungeonGenerator4Traits, &kDungeonGenerator5Traits, &kDungeonGenerator6Traits, &kDungeonGenerator7Traits
};

TTown::TBuildingTraits aStrongholdBuildingTraits[kNumBuildings] = {
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingTownHall),
    TTown::TBuildingTraits(eBuildingCityHall), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingFort), TTown::TBuildingTraits(eBuildingCitadel),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingMarketplace),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingMageGuild1), TTown::TBuildingTraits(eBuildingMageGuild2),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingFort), TTown::TBuildingTraits(eBuildingMarketplace),
    TTown::TBuildingTraits(eBuildingBlacksmith), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling1),
    TTown::TBuildingTraits(eBuildingDwelling1), TTown::TBuildingTraits(eBuildingDwelling1),
    TTown::TBuildingTraits(eBuildingDwelling2), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling3),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling4), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling5),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling6), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling7)
};

const TAbsoluteGeneratorTraits kStrongholdGenerator1Traits(eCreatureGoblin, eCreatureHobgoblin);
const TAbsoluteGeneratorTraits kStrongholdGenerator2Traits(eCreatureGoblinWolfRider, eCreatureHobgoblinWolfRider);
const TAbsoluteGeneratorTraits kStrongholdGenerator3Traits(eCreatureOrc, eCreatureOrcChieftain);
const TAbsoluteGeneratorTraits kStrongholdGenerator4Traits(eCreatureOgre, eCreatureOgreMage);
const TAbsoluteGeneratorTraits kStrongholdGenerator5Traits(eCreatureRoc, eCreatureThunderbird);
const TAbsoluteGeneratorTraits kStrongholdGenerator6Traits(eCreatureCyclops, eCreatureCyclopsLord);
const TAbsoluteGeneratorTraits kStrongholdGenerator7Traits(eCreatureYoungBehemoth, eCreatureAncientBehemoth);

const TTownGeneratorTraits* const apStrongholdGeneratorTraits[TTown::s_kNumGeneratorTypes] = {
    &kStrongholdGenerator1Traits, &kStrongholdGenerator2Traits, &kStrongholdGenerator3Traits, &kStrongholdGenerator4Traits, &kStrongholdGenerator5Traits, &kStrongholdGenerator6Traits, &kStrongholdGenerator7Traits
};

TTown::TBuildingTraits aFortressBuildingTraits[kNumBuildings] = {
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingTownHall),
    TTown::TBuildingTraits(eBuildingCityHall), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingFort), TTown::TBuildingTraits(eBuildingCitadel),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingMarketplace),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingMageGuild1), TTown::TBuildingTraits(eBuildingMageGuild2),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingFort), TTown::TBuildingTraits(eBuildingFort),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling1),
    TTown::TBuildingTraits(eBuildingDwelling1), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling2), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling3),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling4), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling5),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling6), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling7)
};

const TAbsoluteGeneratorTraits kFortressGenerator1Traits(eCreatureGnoll, eCreatureGnollMarauder);
const TAbsoluteGeneratorTraits kFortressGenerator2Traits(eCreaturePrimitiveLizardman, eCreatureAdvancedLizardman);
const TAbsoluteGeneratorTraits kFortressGenerator3Traits(eCreatureSerpentFly, eCreatureDragonFly);
const TAbsoluteGeneratorTraits kFortressGenerator4Traits(eCreatureBasilisk, eCreatureGreaterBasilisk);
const TAbsoluteGeneratorTraits kFortressGenerator5Traits(eCreatureCopperGorgon, eCreatureBronzeGorgon);
const TAbsoluteGeneratorTraits kFortressGenerator6Traits(eCreatureWyvern, eCreatureWyvernMonarch);
const TAbsoluteGeneratorTraits kFortressGenerator7Traits(eCreatureHydra, eCreatureChaosHydra);

const TTownGeneratorTraits* const apFortressGeneratorTraits[TTown::s_kNumGeneratorTypes] = {
    &kFortressGenerator1Traits, &kFortressGenerator2Traits, &kFortressGenerator3Traits, &kFortressGenerator4Traits, &kFortressGenerator5Traits, &kFortressGenerator6Traits, &kFortressGenerator7Traits
};

TTown::TBuildingTraits aElementalBuildingTraits[kNumBuildings] = {
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingTownHall),
    TTown::TBuildingTraits(eBuildingCityHall), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingFort), TTown::TBuildingTraits(eBuildingCitadel),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingMarketplace),
    TTown::TBuildingTraits(eBuildingMarketplace), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingMageGuild1), TTown::TBuildingTraits(eBuildingMageGuild2),
    TTown::TBuildingTraits(eBuildingMageGuild3), TTown::TBuildingTraits(eBuildingMageGuild4),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling1),
    TTown::TBuildingTraits(eBuildingDwelling1), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling2), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling3),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling4), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling5),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling6), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling7)
};

// Retail bug: dwellings 2 to 5 are in the wrong order. In the game they are
// Air, Water, Fire and Earth. The growth a town event gives the Water
// Elementals in the editor therefore goes to the Air Elementals, that of
// Earth to Water, of Air to Fire and of Fire to Earth.
const TAbsoluteGeneratorTraits kElementalGenerator1Traits(eCreaturePixie, eCreatureSprite);
const TAbsoluteGeneratorTraits kElementalGenerator2Traits(eCreatureWaterElemental, eCreatureIceElemental);
const TAbsoluteGeneratorTraits kElementalGenerator3Traits(eCreatureEarthElemental, eCreatureMagmaElemental);
const TAbsoluteGeneratorTraits kElementalGenerator4Traits(eCreatureAirElemental, eCreatureStormElemental);
const TAbsoluteGeneratorTraits kElementalGenerator5Traits(eCreatureFireElemental, eCreatureEnergyElemental);
const TAbsoluteGeneratorTraits kElementalGenerator6Traits(eCreaturePsychicElemental, eCreatureMagicElemental);
const TAbsoluteGeneratorTraits kElementalGenerator7Traits(eCreatureFirebird, eCreaturePhoenix);

const TTownGeneratorTraits* const apElementalGeneratorTraits[TTown::s_kNumGeneratorTypes] = {
    &kElementalGenerator1Traits, &kElementalGenerator2Traits, &kElementalGenerator3Traits, &kElementalGenerator4Traits, &kElementalGenerator5Traits, &kElementalGenerator6Traits, &kElementalGenerator7Traits
};

TTown::TBuildingTraits aRandomBuildingTraits[kNumBuildings] = {
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingTownHall),
    TTown::TBuildingTraits(eBuildingCityHall), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingFort), TTown::TBuildingTraits(eBuildingCitadel),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingMarketplace),
    TTown::TBuildingTraits(eBuildingMarketplace), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingMageGuild1), TTown::TBuildingTraits(eBuildingMageGuild2),
    TTown::TBuildingTraits(eBuildingMageGuild3), TTown::TBuildingTraits(eBuildingMageGuild4),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling1),
    TTown::TBuildingTraits(eBuildingDwelling1), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling2), TTown::TBuildingTraits(eBuildingDwelling2),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling3),
    TTown::TBuildingTraits(eBuildingDwelling3), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling4), TTown::TBuildingTraits(eBuildingDwelling4),
    TTown::TBuildingTraits(eBuildingNone), TTown::TBuildingTraits(eBuildingDwelling5),
    TTown::TBuildingTraits(eBuildingDwelling5), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling6), TTown::TBuildingTraits(eBuildingNone),
    TTown::TBuildingTraits(eBuildingDwelling7)
};

const TIndeterminateGeneratorTraits kRandomGenerator1Traits(TTown::TGeneratorType(0));
const TIndeterminateGeneratorTraits kRandomGenerator2Traits(TTown::TGeneratorType(1));
const TIndeterminateGeneratorTraits kRandomGenerator3Traits(TTown::TGeneratorType(2));
const TIndeterminateGeneratorTraits kRandomGenerator4Traits(TTown::TGeneratorType(3));
const TIndeterminateGeneratorTraits kRandomGenerator5Traits(TTown::TGeneratorType(4));
const TIndeterminateGeneratorTraits kRandomGenerator6Traits(TTown::TGeneratorType(5));
const TIndeterminateGeneratorTraits kRandomGenerator7Traits(TTown::TGeneratorType(6));

const TTownGeneratorTraits* const apRandomGeneratorTraits[TTown::s_kNumGeneratorTypes] = {
    &kRandomGenerator1Traits, &kRandomGenerator2Traits, &kRandomGenerator3Traits, &kRandomGenerator4Traits, &kRandomGenerator5Traits, &kRandomGenerator6Traits, &kRandomGenerator7Traits
};
TTown::TTypeTraits aTownTypeTraitsImp[kNumTownTypes + 1] = {
    TTown::TTypeTraits(aCastleBuildingTraits, apCastleGeneratorTraits),
    TTown::TTypeTraits(aRampartBuildingTraits, apRampartGeneratorTraits),
    TTown::TTypeTraits(aTowerBuildingTraits, apTowerGeneratorTraits),
    TTown::TTypeTraits(aInfernoBuildingTraits, apInfernoGeneratorTraits),
    TTown::TTypeTraits(aNecropolisBuildingTraits, apNecropolisGeneratorTraits),
    TTown::TTypeTraits(aDungeonBuildingTraits, apDungeonGeneratorTraits),
    TTown::TTypeTraits(aStrongholdBuildingTraits, apStrongholdGeneratorTraits),
    TTown::TTypeTraits(aFortressBuildingTraits, apFortressGeneratorTraits),
    TTown::TTypeTraits(aElementalBuildingTraits, apElementalGeneratorTraits),
    TTown::TTypeTraits(aRandomBuildingTraits, apRandomGeneratorTraits)
};
}

const TTown::TTypeTraits* akTownTypeTraits = aTownTypeTraitsImp;

bool TTown::TTypeTraits::hasMageGuildLevel(unsigned int level) const
{
    static const TBuilding akGuildLevelBuilding[] = {
        eBuildingMageGuild1, eBuildingMageGuild2, eBuildingMageGuild3, eBuildingMageGuild4, eBuildingMageGuild5
    };
    return !m_akBuildingTraits[akGuildLevelBuilding[level]].isDisallowed();
}

void InitializeTownTypeTraitsTable()
{
    {
        static TAutoArrayPtr<char> pTypeNames(NULL);
        TResourcePtr<TTextResource> pTextResource(ResourceManager::GetText("towntype.txt"));
        if (!pTextResource.get())
            throw TRuntimeError();
        int size = 0;
        unsigned int i;
        for (i = 0; i < kNumTownTypes; i++)
            size += strlen(pTextResource->GetText(i)) + 1;
        pTypeNames = TAutoArrayPtr<char>(new char[size]);
        if (!pTypeNames.get())
            throw TAllocationFailure();
        char* p = pTypeNames.get();
        for (i = 0; i < kNumTownTypes; i++) {
            const char* text = pTextResource->GetText(i);
            int length = strlen(text) + 1;
            memcpy(p, text, length);
            aTownTypeTraitsImp[i].m_pName = p;
            p += length;
        }
    }
    static TAutoArrayPtr<char> pRandomName(new char[strlen(kRandomTownStr) + 1]);
    if (!pRandomName.get())
        throw TAllocationFailure();
    strcpy(pRandomName.get(), kRandomTownStr);
    aTownTypeTraitsImp[kNumTownTypes].m_pName = pRandomName.get();

    enum TTextTableID {
        eTextTableNone = -1,
        eTextTableNeutral,
        eTextTableSpecial,
        eTextTableDwelling,
        kNumTextTables
    };
    const char* akTextTableName[kNumTextTables];
    akTextTableName[eTextTableNeutral] = "bldgneut.txt";
    akTextTableName[eTextTableSpecial] = "bldgspec.txt";
    akTextTableName[eTextTableDwelling] = "dwelling.txt";
    static TAutoArrayPtr<char> apTextTable[kNumTextTables];
    std::vector<char*> aapBldgTextEntry[kNumTextTables];
    for (unsigned int table = 0; table < kNumTextTables; table++) {
        TResourcePtr<TSpreadsheetResource> pSpreadsheet(ResourceManager::GetSpreadsheet(akTextTableName[table]));
        if (!pSpreadsheet.get())
            throw TRuntimeError();
        unsigned int numRows = pSpreadsheet->GetNumberOfRows();
        int size = 0;
        unsigned int row;
        for (row = 0; row < numRows; row++)
            if (pSpreadsheet->GetNumberOfColumns(row) >= 2)
                size += strlen(pSpreadsheet->GetRow(row)[0]) + strlen(pSpreadsheet->GetRow(row)[1]) + 2;
        apTextTable[table] = TAutoArrayPtr<char>(new char[size]);
        if (!apTextTable[table].get())
            throw TAllocationFailure();
        aapBldgTextEntry[table].reserve(numRows);
        char* p = apTextTable[table].get();
        for (row = 0; row < numRows; row++) {
            aapBldgTextEntry[table].push_back(p);
            if (pSpreadsheet->GetNumberOfColumns(row) >= 2) {
                const char* text = pSpreadsheet->GetRow(row)[0];
                unsigned int length = strlen(text) + 1;
                memcpy(p, text, length);
                p += length;
                text = pSpreadsheet->GetRow(row)[1];
                length = strlen(text) + 1;
                memcpy(p, text, length);
                p += length;
            }
        }
    }

    struct TBuildingTextRef {
        TTextTableID m_tableID;
        unsigned int m_index;
    };
    static const TBuildingTextRef akBuildingTextRef[kNumTownTypes + 1][kNumBuildings] = {
        {   // Castle
            { eTextTableNeutral, 11 }, { eTextTableNeutral, 12 }, { eTextTableNeutral, 13 },
            { eTextTableNeutral, 7 }, { eTextTableNeutral, 8 }, { eTextTableNeutral, 9 },
            { eTextTableNeutral, 5 }, { eTextTableNeutral, 19 }, { eTextTableNeutral, 14 },
            { eTextTableSpecial, 10 }, { eTextTableNone, 0 }, { eTextTableNeutral, 0 },
            { eTextTableNeutral, 1 }, { eTextTableNeutral, 2 }, { eTextTableNeutral, 3 }, { eTextTableNone, 0 },
            { eTextTableSpecial, 3 }, { eTextTableSpecial, 9 }, { eTextTableSpecial, 0 },
            { eTextTableSpecial, 5 }, { eTextTableSpecial, 4 }, { eTextTableNone, 0 },
            { eTextTableDwelling, 0 }, { eTextTableDwelling, 7 }, { eTextTableNone, 0 },
            { eTextTableDwelling, 1 }, { eTextTableDwelling, 8 }, { eTextTableNone, 0 },
            { eTextTableDwelling, 2 }, { eTextTableDwelling, 9 }, { eTextTableSpecial, 1 },
            { eTextTableDwelling, 3 }, { eTextTableDwelling, 10 }, { eTextTableNone, 0 },
            { eTextTableDwelling, 4 }, { eTextTableDwelling, 11 }, { eTextTableNone, 0 },
            { eTextTableDwelling, 5 }, { eTextTableDwelling, 12 }, { eTextTableDwelling, 6 },
            { eTextTableDwelling, 13 }
        },
        {   // Rampart
            { eTextTableNeutral, 11 }, { eTextTableNeutral, 12 }, { eTextTableNeutral, 13 },
            { eTextTableNeutral, 7 }, { eTextTableNeutral, 8 }, { eTextTableNeutral, 9 },
            { eTextTableNeutral, 5 }, { eTextTableNeutral, 20 }, { eTextTableNeutral, 14 },
            { eTextTableSpecial, 21 }, { eTextTableNone, 0 }, { eTextTableNeutral, 0 },
            { eTextTableNeutral, 1 }, { eTextTableNeutral, 2 }, { eTextTableNeutral, 3 },
            { eTextTableNeutral, 4 }, { eTextTableNone, 0 }, { eTextTableSpecial, 20 },
            { eTextTableSpecial, 11 }, { eTextTableSpecial, 15 }, { eTextTableSpecial, 16 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 14 }, { eTextTableDwelling, 21 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 15 }, { eTextTableDwelling, 22 },
            { eTextTableSpecial, 12 }, { eTextTableDwelling, 16 }, { eTextTableDwelling, 23 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 17 }, { eTextTableDwelling, 24 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 18 }, { eTextTableDwelling, 25 },
            { eTextTableSpecial, 18 }, { eTextTableDwelling, 19 }, { eTextTableDwelling, 26 },
            { eTextTableDwelling, 20 }, { eTextTableDwelling, 27 }
        },
        {   // Tower
            { eTextTableNeutral, 11 }, { eTextTableNeutral, 12 }, { eTextTableNeutral, 13 },
            { eTextTableNeutral, 7 }, { eTextTableNeutral, 8 }, { eTextTableNeutral, 9 },
            { eTextTableNeutral, 5 }, { eTextTableNeutral, 21 }, { eTextTableNeutral, 14 },
            { eTextTableSpecial, 32 }, { eTextTableSpecial, 22 }, { eTextTableNeutral, 0 },
            { eTextTableNeutral, 1 }, { eTextTableNeutral, 2 }, { eTextTableNeutral, 3 },
            { eTextTableNeutral, 4 }, { eTextTableNone, 0 }, { eTextTableSpecial, 31 },
            { eTextTableSpecial, 27 }, { eTextTableSpecial, 28 }, { eTextTableSpecial, 26 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 28 }, { eTextTableDwelling, 35 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 29 }, { eTextTableDwelling, 36 },
            { eTextTableSpecial, 23 }, { eTextTableDwelling, 30 }, { eTextTableDwelling, 37 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 31 }, { eTextTableDwelling, 38 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 32 }, { eTextTableDwelling, 39 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 33 }, { eTextTableDwelling, 40 },
            { eTextTableDwelling, 34 }, { eTextTableDwelling, 41 }
        },
        {   // Inferno
            { eTextTableNeutral, 11 }, { eTextTableNeutral, 12 }, { eTextTableNeutral, 13 },
            { eTextTableNeutral, 7 }, { eTextTableNeutral, 8 }, { eTextTableNeutral, 9 },
            { eTextTableNeutral, 5 }, { eTextTableNeutral, 22 }, { eTextTableNeutral, 14 },
            { eTextTableSpecial, 43 }, { eTextTableNone, 0 }, { eTextTableNeutral, 0 },
            { eTextTableNeutral, 1 }, { eTextTableNeutral, 2 }, { eTextTableNeutral, 3 },
            { eTextTableNeutral, 4 }, { eTextTableNone, 0 }, { eTextTableSpecial, 42 },
            { eTextTableSpecial, 37 }, { eTextTableSpecial, 38 }, { eTextTableSpecial, 39 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 42 }, { eTextTableDwelling, 49 },
            { eTextTableSpecial, 34 }, { eTextTableDwelling, 43 }, { eTextTableDwelling, 50 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 44 }, { eTextTableDwelling, 51 },
            { eTextTableSpecial, 40 }, { eTextTableDwelling, 45 }, { eTextTableDwelling, 52 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 46 }, { eTextTableDwelling, 53 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 47 }, { eTextTableDwelling, 54 },
            { eTextTableDwelling, 48 }, { eTextTableDwelling, 55 }
        },
        {   // Necropolis
            { eTextTableNeutral, 11 }, { eTextTableNeutral, 12 }, { eTextTableNeutral, 13 },
            { eTextTableNeutral, 7 }, { eTextTableNeutral, 8 }, { eTextTableNeutral, 9 },
            { eTextTableNeutral, 5 }, { eTextTableNeutral, 23 }, { eTextTableNeutral, 14 },
            { eTextTableSpecial, 54 }, { eTextTableNone, 0 }, { eTextTableNeutral, 0 },
            { eTextTableNeutral, 1 }, { eTextTableNeutral, 2 }, { eTextTableNeutral, 3 },
            { eTextTableNeutral, 4 }, { eTextTableSpecial, 47 }, { eTextTableSpecial, 53 },
            { eTextTableSpecial, 44 }, { eTextTableSpecial, 48 }, { eTextTableSpecial, 49 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 56 }, { eTextTableDwelling, 63 },
            { eTextTableSpecial, 45 }, { eTextTableDwelling, 57 }, { eTextTableDwelling, 64 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 58 }, { eTextTableDwelling, 65 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 59 }, { eTextTableDwelling, 66 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 60 }, { eTextTableDwelling, 67 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 61 }, { eTextTableDwelling, 68 },
            { eTextTableDwelling, 62 }, { eTextTableDwelling, 69 }
        },
        {   // Dungeon
            { eTextTableNeutral, 11 }, { eTextTableNeutral, 12 }, { eTextTableNeutral, 13 },
            { eTextTableNeutral, 7 }, { eTextTableNeutral, 8 }, { eTextTableNeutral, 9 },
            { eTextTableNeutral, 5 }, { eTextTableNeutral, 24 }, { eTextTableNeutral, 14 },
            { eTextTableSpecial, 65 }, { eTextTableSpecial, 55 }, { eTextTableNeutral, 0 },
            { eTextTableNeutral, 1 }, { eTextTableNeutral, 2 }, { eTextTableNeutral, 3 },
            { eTextTableNeutral, 4 }, { eTextTableNone, 0 }, { eTextTableSpecial, 64 },
            { eTextTableSpecial, 59 }, { eTextTableSpecial, 60 }, { eTextTableSpecial, 61 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 70 }, { eTextTableDwelling, 77 },
            { eTextTableSpecial, 56 }, { eTextTableDwelling, 71 }, { eTextTableDwelling, 78 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 72 }, { eTextTableDwelling, 79 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 73 }, { eTextTableDwelling, 80 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 74 }, { eTextTableDwelling, 81 },
            { eTextTableNone, 0 }, { eTextTableDwelling, 75 }, { eTextTableDwelling, 82 },
            { eTextTableDwelling, 76 }, { eTextTableDwelling, 83 }
        },
        {   // Stronghold
            { eTextTableNeutral, 11 }, { eTextTableNeutral, 12 }, { eTextTableNeutral, 13 },
            { eTextTableNeutral, 7 }, { eTextTableNeutral, 8 }, { eTextTableNeutral, 9 },
            { eTextTableNeutral, 5 }, { eTextTableNeutral, 25 }, { eTextTableNeutral, 14 },
            { eTextTableSpecial, 76 }, { eTextTableNone, 0 }, { eTextTableNeutral, 0 },
            { eTextTableNeutral, 1 }, { eTextTableNeutral, 2 }, { eTextTableNone, 0 }, { eTextTableNone, 0 },
            { eTextTableNone, 0 }, { eTextTableSpecial, 75 }, { eTextTableSpecial, 66 },
            { eTextTableSpecial, 70 }, { eTextTableSpecial, 71 }, { eTextTableSpecial, 72 },
            { eTextTableDwelling, 84 }, { eTextTableDwelling, 91 }, { eTextTableSpecial, 67 },
            { eTextTableDwelling, 85 }, { eTextTableDwelling, 92 }, { eTextTableNone, 0 },
            { eTextTableDwelling, 86 }, { eTextTableDwelling, 93 }, { eTextTableNone, 0 },
            { eTextTableDwelling, 87 }, { eTextTableDwelling, 94 }, { eTextTableNone, 0 },
            { eTextTableDwelling, 88 }, { eTextTableDwelling, 95 }, { eTextTableNone, 0 },
            { eTextTableDwelling, 89 }, { eTextTableDwelling, 96 }, { eTextTableDwelling, 90 },
            { eTextTableDwelling, 97 }
        },
        // Retail bug: the Cage of Warlords and the Blood Obelisk have each
        // other's name. A town that a map gives the Cage has the Obelisk in
        // the game, and the other way round.
        {   // Fortress
            { eTextTableNeutral, 11 }, { eTextTableNeutral, 12 }, { eTextTableNeutral, 13 },
            { eTextTableNeutral, 7 }, { eTextTableNeutral, 8 }, { eTextTableNeutral, 9 },
            { eTextTableNeutral, 5 }, { eTextTableNeutral, 26 }, { eTextTableNeutral, 14 },
            { eTextTableSpecial, 87 }, { eTextTableNone, 0 }, { eTextTableNeutral, 0 },
            { eTextTableNeutral, 1 }, { eTextTableNeutral, 2 }, { eTextTableNone, 0 }, { eTextTableNone, 0 },
            { eTextTableSpecial, 80 }, { eTextTableSpecial, 86 }, { eTextTableSpecial, 82 },
            { eTextTableSpecial, 81 }, { eTextTableSpecial, 77 }, { eTextTableNone, 0 },
            { eTextTableDwelling, 98 }, { eTextTableDwelling, 105 }, { eTextTableSpecial, 78 },
            { eTextTableDwelling, 99 }, { eTextTableDwelling, 106 }, { eTextTableNone, 0 },
            { eTextTableDwelling, 100 }, { eTextTableDwelling, 107 }, { eTextTableNone, 0 },
            { eTextTableDwelling, 101 }, { eTextTableDwelling, 108 }, { eTextTableNone, 0 },
            { eTextTableDwelling, 102 }, { eTextTableDwelling, 109 }, { eTextTableNone, 0 },
            { eTextTableDwelling, 103 }, { eTextTableDwelling, 110 }, { eTextTableDwelling, 104 },
            { eTextTableDwelling, 111 }
        },
        {   // Conflux
            { eTextTableNeutral, 11 }, { eTextTableNeutral, 12 }, { eTextTableNeutral, 13 },
            { eTextTableNeutral, 7 }, { eTextTableNeutral, 8 }, { eTextTableNeutral, 9 },
            { eTextTableNeutral, 5 }, { eTextTableNeutral, 27 }, { eTextTableNeutral, 14 },
            { eTextTableSpecial, 98 }, { eTextTableSpecial, 88 }, { eTextTableNeutral, 0 },
            { eTextTableNeutral, 1 }, { eTextTableNeutral, 2 }, { eTextTableNeutral, 3 },
            { eTextTableNeutral, 4 }, { eTextTableSpecial, 91 }, { eTextTableSpecial, 97 },
            { eTextTableSpecial, 92 }, { eTextTableNone, 0 }, { eTextTableNone, 0 }, { eTextTableNone, 0 },
            { eTextTableDwelling, 112 }, { eTextTableDwelling, 119 }, { eTextTableSpecial, 89 },
            { eTextTableDwelling, 113 }, { eTextTableDwelling, 120 }, { eTextTableNone, 0 },
            { eTextTableDwelling, 114 }, { eTextTableDwelling, 121 }, { eTextTableNone, 0 },
            { eTextTableDwelling, 115 }, { eTextTableDwelling, 122 }, { eTextTableNone, 0 },
            { eTextTableDwelling, 116 }, { eTextTableDwelling, 123 }, { eTextTableNone, 0 },
            { eTextTableDwelling, 117 }, { eTextTableDwelling, 124 }, { eTextTableDwelling, 118 },
            { eTextTableDwelling, 125 }
        },
        {   // Random
            { eTextTableNeutral, 11 }, { eTextTableNeutral, 12 }, { eTextTableNeutral, 13 },
            { eTextTableNeutral, 7 }, { eTextTableNeutral, 8 }, { eTextTableNeutral, 9 },
            { eTextTableNeutral, 5 }, { eTextTableNeutral, 28 }, { eTextTableNeutral, 14 },
            { eTextTableSpecial, 109 }, { eTextTableSpecial, 99 }, { eTextTableNeutral, 0 },
            { eTextTableNeutral, 1 }, { eTextTableNeutral, 2 }, { eTextTableNeutral, 3 },
            { eTextTableNeutral, 4 }, { eTextTableSpecial, 102 }, { eTextTableSpecial, 108 },
            { eTextTableNone, 0 }, { eTextTableNone, 0 }, { eTextTableNone, 0 }, { eTextTableNone, 0 },
            { eTextTableDwelling, 126 }, { eTextTableDwelling, 133 }, { eTextTableSpecial, 100 },
            { eTextTableDwelling, 127 }, { eTextTableDwelling, 134 }, { eTextTableSpecial, 101 },
            { eTextTableDwelling, 128 }, { eTextTableDwelling, 135 }, { eTextTableSpecial, 105 },
            { eTextTableDwelling, 129 }, { eTextTableDwelling, 136 }, { eTextTableSpecial, 106 },
            { eTextTableDwelling, 130 }, { eTextTableDwelling, 137 }, { eTextTableSpecial, 107 },
            { eTextTableDwelling, 131 }, { eTextTableDwelling, 138 }, { eTextTableDwelling, 132 },
            { eTextTableDwelling, 139 }
        }
    };
    static TTown::TBuildingTraits (* const apBuildingTraits[kNumTownTypes + 1])[kNumBuildings] = {
        &aCastleBuildingTraits, &aRampartBuildingTraits, &aTowerBuildingTraits, &aInfernoBuildingTraits,
        &aNecropolisBuildingTraits, &aDungeonBuildingTraits, &aStrongholdBuildingTraits, &aFortressBuildingTraits,
        &aElementalBuildingTraits, &aRandomBuildingTraits
    };
    for (unsigned int type = 0; type < kNumTownTypes + 1; type++) {
        TTown::TBuildingTraits* const aBuildingTraits = *apBuildingTraits[type];
        const TBuildingTextRef* const akTypeTextRef = akBuildingTextRef[type];
        for (unsigned int building = 0; building < kNumBuildings; building++) {
            const TBuildingTextRef& kBuildingTextRef = akTypeTextRef[building];
            if (kBuildingTextRef.m_tableID != eTextTableNone) {
                const char* pName = aapBldgTextEntry[kBuildingTextRef.m_tableID][kBuildingTextRef.m_index];
                aBuildingTraits[building].m_pName = pName;
                aBuildingTraits[building].m_pDescription = pName + strlen(pName) + 1;
            }
        }
    }
    TIndeterminateGeneratorTraits::initialize();
}
