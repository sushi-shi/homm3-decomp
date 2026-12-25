// The town type traits: each town type's building traits and creature
// generators, named from towntype.txt, the building spreadsheets and
// crgenerc.txt.
//
// Evidence: h3maped 0x4c86ae..0x4cb8a8. Loki keeps them at the top of
// Town.cpp; the Windows release moves them to their own object, adds
// Conflux and drops the asserts. No symbol names the generators: the .bss
// order does. The 81 objects of the anonymous namespace
// (docs/vc6/data-layout.md, the walk) fall into that order under
// k<Town>Generator<N>Traits for every town, and Conflux spelled Elemental
// (kElementalGenerator<N>Traits, aElementalBuildingTraits); under Conflux
// seven of them, and the building table, do not. No stdafx.h: the map
// model reads no MFC, and both editors compiled this file without the
// precompiled header. TIndeterminateGeneratorTraits::initialize's guard is
// then $S42, which falls where both images walk it (between pTypeNames and
// apTextTable in h3maped, behind the anonymous namespace in h3ccmped);
// MFC's headers would put 198 more compiler names ahead of it.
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

DATA(0x005a5824) const char* TIndeterminateGeneratorTraits::_s_akBaseName[TTown::s_kNumGeneratorTypes];
DATA(0x005a67e4) const char* TIndeterminateGeneratorTraits::_s_akUpgradeName[TTown::s_kNumGeneratorTypes];

VA(0x004c86ae, 0x162)
void TIndeterminateGeneratorTraits::initialize()
{
    DATA_COMPGEN_GUARD(0x005a51f8, generatorNamesGuard, pNames)
    VA_COMPGEN(0x004c8810, 0x16, STATIC_DTOR, pNames)
    DATA(0x005a6a58) static TAutoArrayPtr<char> pNames(NULL);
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

DATA(0x005a5430) TTown::TBuildingTraits aCastleBuildingTraits[kNumBuildings] = {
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
VA_COMPGEN(0x004c882b, 0x36b, STATIC_CTOR, aCastleBuildingTraits)

DATA(0x005a5a70) const TAbsoluteGeneratorTraits kCastleGenerator1Traits(eCreaturePikeman, eCreatureHalberdier);
VA_COMPGEN(0x004c8ba9, 0x1c, STATIC_CTOR, kCastleGenerator1Traits)
DATA(0x005a6150) const TAbsoluteGeneratorTraits kCastleGenerator2Traits(eCreatureLightCrossbowman, eCreatureHeavyCrossbowman);
VA_COMPGEN(0x004c8be7, 0x1f, STATIC_CTOR, kCastleGenerator2Traits)
DATA(0x005a6190) const TAbsoluteGeneratorTraits kCastleGenerator3Traits(eCreatureGriffin, eCreatureRoyalGriffin);
VA_COMPGEN(0x004c8c06, 0x1f, STATIC_CTOR, kCastleGenerator3Traits)
DATA(0x005a6160) const TAbsoluteGeneratorTraits kCastleGenerator4Traits(eCreatureSwordsman, eCreatureCrusader);
VA_COMPGEN(0x004c8c25, 0x1f, STATIC_CTOR, kCastleGenerator4Traits)
DATA(0x005a63b0) const TAbsoluteGeneratorTraits kCastleGenerator5Traits(eCreatureMonk, eCreatureZealot);
VA_COMPGEN(0x004c8c44, 0x1f, STATIC_CTOR, kCastleGenerator5Traits)
DATA(0x005a6460) const TAbsoluteGeneratorTraits kCastleGenerator6Traits(eCreatureCavalier, eCreatureChampion);
VA_COMPGEN(0x004c8c63, 0x1f, STATIC_CTOR, kCastleGenerator6Traits)
DATA(0x005a64e0) const TAbsoluteGeneratorTraits kCastleGenerator7Traits(eCreatureAngel, eCreatureArchangel);
VA_COMPGEN(0x004c8c82, 0x1f, STATIC_CTOR, kCastleGenerator7Traits)

DATA(0x005449d0) const TTownGeneratorTraits* const apCastleGeneratorTraits[TTown::s_kNumGeneratorTypes] = {
    &kCastleGenerator1Traits, &kCastleGenerator2Traits, &kCastleGenerator3Traits, &kCastleGenerator4Traits, &kCastleGenerator5Traits, &kCastleGenerator6Traits, &kCastleGenerator7Traits
};

DATA(0x005a6820) TTown::TBuildingTraits aRampartBuildingTraits[kNumBuildings] = {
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
VA_COMPGEN(0x004c8ca6, 0x36b, STATIC_CTOR, aRampartBuildingTraits)

DATA(0x005a5218) const TAbsoluteGeneratorTraits kRampartGenerator1Traits(eCreatureCentaur, eCreatureEliteCentaur);
VA_COMPGEN(0x004c9011, 0x1f, STATIC_CTOR, kRampartGenerator1Traits)
DATA(0x005a67c8) const TAbsoluteGeneratorTraits kRampartGenerator2Traits(eCreatureDwarf, eCreatureBattleDwarf);
VA_COMPGEN(0x004c9030, 0x1f, STATIC_CTOR, kRampartGenerator2Traits)
DATA(0x005a65b8) const TAbsoluteGeneratorTraits kRampartGenerator3Traits(eCreatureWoodElf, eCreatureGrandElf);
VA_COMPGEN(0x004c904f, 0x1f, STATIC_CTOR, kRampartGenerator3Traits)
DATA(0x005a6a38) const TAbsoluteGeneratorTraits kRampartGenerator4Traits(eCreaturePegasus, eCreatureSilverPegasus);
VA_COMPGEN(0x004c906e, 0x1f, STATIC_CTOR, kRampartGenerator4Traits)
DATA(0x005a6a28) const TAbsoluteGeneratorTraits kRampartGenerator5Traits(eCreatureTreefolk, eCreatureBriarTreefolk);
VA_COMPGEN(0x004c908d, 0x1f, STATIC_CTOR, kRampartGenerator5Traits)
DATA(0x005a64f0) const TAbsoluteGeneratorTraits kRampartGenerator6Traits(eCreatureUnicorn, eCreatureWarUnicorn);
VA_COMPGEN(0x004c90ac, 0x1f, STATIC_CTOR, kRampartGenerator6Traits)
DATA(0x005a61b0) const TAbsoluteGeneratorTraits kRampartGenerator7Traits(eCreatureGreenDragon, eCreatureGoldDragon);
VA_COMPGEN(0x004c90cb, 0x1f, STATIC_CTOR, kRampartGenerator7Traits)

DATA(0x005449ec) const TTownGeneratorTraits* const apRampartGeneratorTraits[TTown::s_kNumGeneratorTypes] = {
    &kRampartGenerator1Traits, &kRampartGenerator2Traits, &kRampartGenerator3Traits, &kRampartGenerator4Traits, &kRampartGenerator5Traits, &kRampartGenerator6Traits, &kRampartGenerator7Traits
};

DATA(0x005a5850) TTown::TBuildingTraits aTowerBuildingTraits[kNumBuildings] = {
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
VA_COMPGEN(0x004c90ef, 0x367, STATIC_CTOR, aTowerBuildingTraits)

DATA(0x005a6510) const TAbsoluteGeneratorTraits kTowerGenerator1Traits(eCreatureApprenticeGremlin, eCreatureMasterGremlin);
VA_COMPGEN(0x004c9456, 0x1f, STATIC_CTOR, kTowerGenerator1Traits)
DATA(0x005a64c0) const TAbsoluteGeneratorTraits kTowerGenerator2Traits(eCreatureStoneGargoyle, eCreatureObsidianGargoyle);
VA_COMPGEN(0x004c9475, 0x1f, STATIC_CTOR, kTowerGenerator2Traits)
DATA(0x005a6a18) const TAbsoluteGeneratorTraits kTowerGenerator3Traits(eCreatureStoneGolem, eCreatureIronGolem);
VA_COMPGEN(0x004c9494, 0x1f, STATIC_CTOR, kTowerGenerator3Traits)
DATA(0x005a67b8) const TAbsoluteGeneratorTraits kTowerGenerator4Traits(eCreatureMage, eCreatureArchMage);
VA_COMPGEN(0x004c94b3, 0x1f, STATIC_CTOR, kTowerGenerator4Traits)
DATA(0x005a6530) const TAbsoluteGeneratorTraits kTowerGenerator5Traits(eCreatureGenie, eCreatureCaliph);
VA_COMPGEN(0x004c94d2, 0x1f, STATIC_CTOR, kTowerGenerator5Traits)
DATA(0x005a6800) const TAbsoluteGeneratorTraits kTowerGenerator6Traits(eCreatureNagaSentinel, eCreatureNagaGuardian);
VA_COMPGEN(0x004c94f1, 0x1f, STATIC_CTOR, kTowerGenerator6Traits)
DATA(0x005a5628) const TAbsoluteGeneratorTraits kTowerGenerator7Traits(eCreatureLesserTitan, eCreatureGreaterTitan);
VA_COMPGEN(0x004c9510, 0x1f, STATIC_CTOR, kTowerGenerator7Traits)

DATA(0x00544a08) const TTownGeneratorTraits* const apTowerGeneratorTraits[TTown::s_kNumGeneratorTypes] = {
    &kTowerGenerator1Traits, &kTowerGenerator2Traits, &kTowerGenerator3Traits, &kTowerGenerator4Traits, &kTowerGenerator5Traits, &kTowerGenerator6Traits, &kTowerGenerator7Traits
};

DATA(0x005a5238) TTown::TBuildingTraits aInfernoBuildingTraits[kNumBuildings] = {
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
VA_COMPGEN(0x004c9534, 0x364, STATIC_CTOR, aInfernoBuildingTraits)

DATA(0x005a63e0) const TAbsoluteGeneratorTraits kInfernoGenerator1Traits(eCreatureImp, eCreatureFamiliar);
VA_COMPGEN(0x004c9898, 0x1f, STATIC_CTOR, kInfernoGenerator1Traits)
DATA(0x005a6180) const TAbsoluteGeneratorTraits kInfernoGenerator2Traits(eCreatureGog, eCreatureMagog);
VA_COMPGEN(0x004c98b7, 0x1f, STATIC_CTOR, kInfernoGenerator2Traits)
DATA(0x005a5a90) const TAbsoluteGeneratorTraits kInfernoGenerator3Traits(eCreatureHellHound, eCreatureCerberus);
VA_COMPGEN(0x004c98d6, 0x1f, STATIC_CTOR, kInfernoGenerator3Traits)
DATA(0x005a5a50) const TAbsoluteGeneratorTraits kInfernoGenerator4Traits(eCreatureSingleHornedDemon, eCreatureDualHornedDemon);
VA_COMPGEN(0x004c98f5, 0x1f, STATIC_CTOR, kInfernoGenerator4Traits)
DATA(0x005a5a40) const TAbsoluteGeneratorTraits kInfernoGenerator5Traits(eCreaturePitFiend, eCreaturePitFoe);
VA_COMPGEN(0x004c9914, 0x1f, STATIC_CTOR, kInfernoGenerator5Traits)
DATA(0x005a5840) const TAbsoluteGeneratorTraits kInfernoGenerator6Traits(eCreatureEfreet, eCreatureEfreetSultan);
VA_COMPGEN(0x004c9933, 0x1f, STATIC_CTOR, kInfernoGenerator6Traits)
DATA(0x005a5cc0) const TAbsoluteGeneratorTraits kInfernoGenerator7Traits(eCreatureDevil, eCreatureArchDevil);
VA_COMPGEN(0x004c9952, 0x1f, STATIC_CTOR, kInfernoGenerator7Traits)

DATA(0x00544a24) const TTownGeneratorTraits* const apInfernoGeneratorTraits[TTown::s_kNumGeneratorTypes] = {
    &kInfernoGenerator1Traits, &kInfernoGenerator2Traits, &kInfernoGenerator3Traits, &kInfernoGenerator4Traits, &kInfernoGenerator5Traits, &kInfernoGenerator6Traits, &kInfernoGenerator7Traits
};

DATA(0x005a65c8) TTown::TBuildingTraits aNecropolisBuildingTraits[kNumBuildings] = {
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
VA_COMPGEN(0x004c9976, 0x364, STATIC_CTOR, aNecropolisBuildingTraits)

DATA(0x005a6480) const TAbsoluteGeneratorTraits kNecropolisGenerator1Traits(eCreatureSkeleton, eCreatureSkeletonWarrior);
VA_COMPGEN(0x004c9cda, 0x1f, STATIC_CTOR, kNecropolisGenerator1Traits)
DATA(0x005a64b0) const TAbsoluteGeneratorTraits kNecropolisGenerator2Traits(eCreatureZombie, eCreatureZombieLord);
VA_COMPGEN(0x004c9cf9, 0x1f, STATIC_CTOR, kNecropolisGenerator2Traits)
DATA(0x005a6500) const TAbsoluteGeneratorTraits kNecropolisGenerator3Traits(eCreatureWight, eCreatureWraith);
VA_COMPGEN(0x004c9d18, 0x1f, STATIC_CTOR, kNecropolisGenerator3Traits)
DATA(0x005a67d8) const TAbsoluteGeneratorTraits kNecropolisGenerator4Traits(eCreatureVampire, eCreatureNosferatu);
VA_COMPGEN(0x004c9d37, 0x1f, STATIC_CTOR, kNecropolisGenerator4Traits)
DATA(0x005a6810) const TAbsoluteGeneratorTraits kNecropolisGenerator5Traits(eCreatureLich, eCreaturePowerLich);
VA_COMPGEN(0x004c9d56, 0x1f, STATIC_CTOR, kNecropolisGenerator5Traits)
DATA(0x005a6120) const TAbsoluteGeneratorTraits kNecropolisGenerator6Traits(eCreatureBlackKnight, eCreatureBlackLord);
VA_COMPGEN(0x004c9d75, 0x1f, STATIC_CTOR, kNecropolisGenerator6Traits)
DATA(0x005a6140) const TAbsoluteGeneratorTraits kNecropolisGenerator7Traits(eCreatureBoneDragon, eCreatureGhostDragon);
VA_COMPGEN(0x004c9d94, 0x1f, STATIC_CTOR, kNecropolisGenerator7Traits)

DATA(0x00544a40) const TTownGeneratorTraits* const apNecropolisGeneratorTraits[TTown::s_kNumGeneratorTypes] = {
    &kNecropolisGenerator1Traits, &kNecropolisGenerator2Traits, &kNecropolisGenerator3Traits, &kNecropolisGenerator4Traits, &kNecropolisGenerator5Traits, &kNecropolisGenerator6Traits, &kNecropolisGenerator7Traits
};

DATA(0x005a61c0) TTown::TBuildingTraits aDungeonBuildingTraits[kNumBuildings] = {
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
VA_COMPGEN(0x004c9db8, 0x363, STATIC_CTOR, aDungeonBuildingTraits)

DATA(0x005a5f10) const TAbsoluteGeneratorTraits kDungeonGenerator1Traits(eCreatureTroglodyte, eCreatureInfernalTroglodyte);
VA_COMPGEN(0x004ca11b, 0x1f, STATIC_CTOR, kDungeonGenerator1Traits)
DATA(0x005a6110) const TAbsoluteGeneratorTraits kDungeonGenerator2Traits(eCreatureHarpy, eCreatureHarpyHag);
VA_COMPGEN(0x004ca13a, 0x1f, STATIC_CTOR, kDungeonGenerator2Traits)
DATA(0x005a5ef0) const TAbsoluteGeneratorTraits kDungeonGenerator3Traits(eCreatureBeholder, eCreatureEvilEye);
VA_COMPGEN(0x004ca159, 0x1f, STATIC_CTOR, kDungeonGenerator3Traits)
DATA(0x005a5cf0) const TAbsoluteGeneratorTraits kDungeonGenerator4Traits(eCreatureMedusa, eCreatureMedusaQueen);
VA_COMPGEN(0x004ca178, 0x1f, STATIC_CTOR, kDungeonGenerator4Traits)
DATA(0x005a6430) const TAbsoluteGeneratorTraits kDungeonGenerator5Traits(eCreatureMinotaur, eCreatureMinotaurKing);
VA_COMPGEN(0x004ca197, 0x1f, STATIC_CTOR, kDungeonGenerator5Traits)
DATA(0x005a63f0) const TAbsoluteGeneratorTraits kDungeonGenerator6Traits(eCreatureManticore, eCreatureScorpicore);
VA_COMPGEN(0x004ca1b6, 0x1f, STATIC_CTOR, kDungeonGenerator6Traits)
DATA(0x005a63d0) const TAbsoluteGeneratorTraits kDungeonGenerator7Traits(eCreatureRedDragon, eCreatureBlackDragon);
VA_COMPGEN(0x004ca1d5, 0x1f, STATIC_CTOR, kDungeonGenerator7Traits)

DATA(0x00544a5c) const TTownGeneratorTraits* const apDungeonGeneratorTraits[TTown::s_kNumGeneratorTypes] = {
    &kDungeonGenerator1Traits, &kDungeonGenerator2Traits, &kDungeonGenerator3Traits, &kDungeonGenerator4Traits, &kDungeonGenerator5Traits, &kDungeonGenerator6Traits, &kDungeonGenerator7Traits
};

DATA(0x005a5ad0) TTown::TBuildingTraits aStrongholdBuildingTraits[kNumBuildings] = {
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
VA_COMPGEN(0x004ca1f9, 0x35f, STATIC_CTOR, aStrongholdBuildingTraits)

DATA(0x005a5cd0) const TAbsoluteGeneratorTraits kStrongholdGenerator1Traits(eCreatureGoblin, eCreatureHobgoblin);
VA_COMPGEN(0x004ca558, 0x1f, STATIC_CTOR, kStrongholdGenerator1Traits)
DATA(0x005a5ab0) const TAbsoluteGeneratorTraits kStrongholdGenerator2Traits(eCreatureGoblinWolfRider, eCreatureHobgoblinWolfRider);
VA_COMPGEN(0x004ca577, 0x1f, STATIC_CTOR, kStrongholdGenerator2Traits)
DATA(0x005a64d0) const TAbsoluteGeneratorTraits kStrongholdGenerator3Traits(eCreatureOrc, eCreatureOrcChieftain);
VA_COMPGEN(0x004ca596, 0x1f, STATIC_CTOR, kStrongholdGenerator3Traits)
DATA(0x005a6520) const TAbsoluteGeneratorTraits kStrongholdGenerator4Traits(eCreatureOgre, eCreatureOgreMage);
VA_COMPGEN(0x004ca5b5, 0x1f, STATIC_CTOR, kStrongholdGenerator4Traits)
DATA(0x005a64a0) const TAbsoluteGeneratorTraits kStrongholdGenerator5Traits(eCreatureRoc, eCreatureThunderbird);
VA_COMPGEN(0x004ca5d4, 0x1f, STATIC_CTOR, kStrongholdGenerator5Traits)
DATA(0x005a6490) const TAbsoluteGeneratorTraits kStrongholdGenerator6Traits(eCreatureCyclops, eCreatureCyclopsLord);
VA_COMPGEN(0x004ca5f3, 0x1f, STATIC_CTOR, kStrongholdGenerator6Traits)
DATA(0x005a6420) const TAbsoluteGeneratorTraits kStrongholdGenerator7Traits(eCreatureYoungBehemoth, eCreatureAncientBehemoth);
VA_COMPGEN(0x004ca612, 0x1f, STATIC_CTOR, kStrongholdGenerator7Traits)

DATA(0x00544a78) const TTownGeneratorTraits* const apStrongholdGeneratorTraits[TTown::s_kNumGeneratorTypes] = {
    &kStrongholdGenerator1Traits, &kStrongholdGenerator2Traits, &kStrongholdGenerator3Traits, &kStrongholdGenerator4Traits, &kStrongholdGenerator5Traits, &kStrongholdGenerator6Traits, &kStrongholdGenerator7Traits
};

DATA(0x005a5f20) TTown::TBuildingTraits aFortressBuildingTraits[kNumBuildings] = {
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
VA_COMPGEN(0x004ca636, 0x35c, STATIC_CTOR, aFortressBuildingTraits)

DATA(0x005a6170) const TAbsoluteGeneratorTraits kFortressGenerator1Traits(eCreatureGnoll, eCreatureGnollMarauder);
VA_COMPGEN(0x004ca992, 0x1f, STATIC_CTOR, kFortressGenerator1Traits)
DATA(0x005a6450) const TAbsoluteGeneratorTraits kFortressGenerator2Traits(eCreaturePrimitiveLizardman, eCreatureAdvancedLizardman);
VA_COMPGEN(0x004ca9b1, 0x1f, STATIC_CTOR, kFortressGenerator2Traits)
DATA(0x005a6470) const TAbsoluteGeneratorTraits kFortressGenerator3Traits(eCreatureSerpentFly, eCreatureDragonFly);
VA_COMPGEN(0x004ca9d0, 0x1f, STATIC_CTOR, kFortressGenerator3Traits)
DATA(0x005a6400) const TAbsoluteGeneratorTraits kFortressGenerator4Traits(eCreatureBasilisk, eCreatureGreaterBasilisk);
VA_COMPGEN(0x004ca9ef, 0x1f, STATIC_CTOR, kFortressGenerator4Traits)
DATA(0x005a5f00) const TAbsoluteGeneratorTraits kFortressGenerator5Traits(eCreatureCopperGorgon, eCreatureBronzeGorgon);
VA_COMPGEN(0x004caa0e, 0x1f, STATIC_CTOR, kFortressGenerator5Traits)
DATA(0x005a6130) const TAbsoluteGeneratorTraits kFortressGenerator6Traits(eCreatureWyvern, eCreatureWyvernMonarch);
VA_COMPGEN(0x004caa2d, 0x1f, STATIC_CTOR, kFortressGenerator6Traits)
DATA(0x005a5ac0) const TAbsoluteGeneratorTraits kFortressGenerator7Traits(eCreatureHydra, eCreatureChaosHydra);
VA_COMPGEN(0x004caa4c, 0x1f, STATIC_CTOR, kFortressGenerator7Traits)

DATA(0x00544a94) const TTownGeneratorTraits* const apFortressGeneratorTraits[TTown::s_kNumGeneratorTypes] = {
    &kFortressGenerator1Traits, &kFortressGenerator2Traits, &kFortressGenerator3Traits, &kFortressGenerator4Traits, &kFortressGenerator5Traits, &kFortressGenerator6Traits, &kFortressGenerator7Traits
};

DATA(0x005a5d00) TTown::TBuildingTraits aElementalBuildingTraits[kNumBuildings] = {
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
VA_COMPGEN(0x004caa70, 0x364, STATIC_CTOR, aElementalBuildingTraits)

DATA(0x005a6410) const TAbsoluteGeneratorTraits kElementalGenerator1Traits(eCreaturePixie, eCreatureSprite);
VA_COMPGEN(0x004cadd4, 0x1f, STATIC_CTOR, kElementalGenerator1Traits)
// Retail bug: dwellings 2 to 5 are in the wrong order. In the game they are
// Air, Water, Fire and Earth. The growth a town event gives the Water
// Elementals in the editor therefore goes to the Air Elementals, that of
// Earth to Water, of Air to Fire and of Fire to Earth.
DATA(0x005a6440) const TAbsoluteGeneratorTraits kElementalGenerator2Traits(eCreatureWaterElemental, eCreatureIceElemental);
VA_COMPGEN(0x004cadf3, 0x1f, STATIC_CTOR, kElementalGenerator2Traits)
DATA(0x005a63c0) const TAbsoluteGeneratorTraits kElementalGenerator3Traits(eCreatureEarthElemental, eCreatureMagmaElemental);
VA_COMPGEN(0x004cae12, 0x1f, STATIC_CTOR, kElementalGenerator3Traits)
DATA(0x005a61a0) const TAbsoluteGeneratorTraits kElementalGenerator4Traits(eCreatureAirElemental, eCreatureStormElemental);
VA_COMPGEN(0x004cae31, 0x1f, STATIC_CTOR, kElementalGenerator4Traits)
DATA(0x005a5a80) const TAbsoluteGeneratorTraits kElementalGenerator5Traits(eCreatureFireElemental, eCreatureEnergyElemental);
VA_COMPGEN(0x004cae50, 0x1f, STATIC_CTOR, kElementalGenerator5Traits)
DATA(0x005a5aa0) const TAbsoluteGeneratorTraits kElementalGenerator6Traits(eCreaturePsychicElemental, eCreatureMagicElemental);
VA_COMPGEN(0x004cae6f, 0x1f, STATIC_CTOR, kElementalGenerator6Traits)
DATA(0x005a5a60) const TAbsoluteGeneratorTraits kElementalGenerator7Traits(eCreatureFirebird, eCreaturePhoenix);
VA_COMPGEN(0x004cae8e, 0x1f, STATIC_CTOR, kElementalGenerator7Traits)

DATA(0x00544ab0) const TTownGeneratorTraits* const apElementalGeneratorTraits[TTown::s_kNumGeneratorTypes] = {
    &kElementalGenerator1Traits, &kElementalGenerator2Traits, &kElementalGenerator3Traits, &kElementalGenerator4Traits, &kElementalGenerator5Traits, &kElementalGenerator6Traits, &kElementalGenerator7Traits
};

DATA(0x005a5638) TTown::TBuildingTraits aRandomBuildingTraits[kNumBuildings] = {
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
VA_COMPGEN(0x004caeb2, 0x366, STATIC_CTOR, aRandomBuildingTraits)

DATA(0x005a5620) const TIndeterminateGeneratorTraits kRandomGenerator1Traits(TTown::TGeneratorType(0));
VA_COMPGEN(0x004cb218, 0x12, STATIC_CTOR, kRandomGenerator1Traits)
VA_COMPGEN_AT(h3ccmped, 0x00436460, 0x15, STATIC_CTOR, kRandomGenerator1Traits)
DATA(0x005a5428) const TIndeterminateGeneratorTraits kRandomGenerator2Traits(TTown::TGeneratorType(1));
VA_COMPGEN(0x004cb240, 0x15, STATIC_CTOR, kRandomGenerator2Traits)
VA_COMPGEN_AT(h3ccmped, 0x004364b0, 0x15, STATIC_CTOR, kRandomGenerator2Traits)
DATA(0x005a5228) const TIndeterminateGeneratorTraits kRandomGenerator3Traits(TTown::TGeneratorType(2));
VA_COMPGEN(0x004cb255, 0x15, STATIC_CTOR, kRandomGenerator3Traits)
VA_COMPGEN_AT(h3ccmped, 0x004364e0, 0x15, STATIC_CTOR, kRandomGenerator3Traits)
DATA(0x005a5230) const TIndeterminateGeneratorTraits kRandomGenerator4Traits(TTown::TGeneratorType(3));
VA_COMPGEN(0x004cb26a, 0x15, STATIC_CTOR, kRandomGenerator4Traits)
VA_COMPGEN_AT(h3ccmped, 0x00436510, 0x15, STATIC_CTOR, kRandomGenerator4Traits)
DATA(0x005a5ce8) const TIndeterminateGeneratorTraits kRandomGenerator5Traits(TTown::TGeneratorType(4));
VA_COMPGEN(0x004cb27f, 0x15, STATIC_CTOR, kRandomGenerator5Traits)
VA_COMPGEN_AT(h3ccmped, 0x00436540, 0x15, STATIC_CTOR, kRandomGenerator5Traits)
DATA(0x005a5ce0) const TIndeterminateGeneratorTraits kRandomGenerator6Traits(TTown::TGeneratorType(5));
VA_COMPGEN(0x004cb294, 0x15, STATIC_CTOR, kRandomGenerator6Traits)
VA_COMPGEN_AT(h3ccmped, 0x00436570, 0x15, STATIC_CTOR, kRandomGenerator6Traits)
DATA(0x005a6a10) const TIndeterminateGeneratorTraits kRandomGenerator7Traits(TTown::TGeneratorType(6));
VA_COMPGEN(0x004cb2a9, 0x15, STATIC_CTOR, kRandomGenerator7Traits)
VA_COMPGEN_AT(h3ccmped, 0x004365a0, 0x15, STATIC_CTOR, kRandomGenerator7Traits)

DATA(0x00544acc) const TTownGeneratorTraits* const apRandomGeneratorTraits[TTown::s_kNumGeneratorTypes] = {
    &kRandomGenerator1Traits, &kRandomGenerator2Traits, &kRandomGenerator3Traits, &kRandomGenerator4Traits, &kRandomGenerator5Traits, &kRandomGenerator6Traits, &kRandomGenerator7Traits
};
DATA(0x005a6540) TTown::TTypeTraits aTownTypeTraitsImp[kNumTownTypes + 1] = {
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
VA_COMPGEN(0x004cb2c3, 0x106, STATIC_CTOR, aTownTypeTraitsImp)
}

DATA(0x00592e18) const TTown::TTypeTraits* akTownTypeTraits = aTownTypeTraitsImp;

VA(0x004cb3c9, 0x1e)
bool TTown::TTypeTraits::hasMageGuildLevel(unsigned int level) const
{
    DATA(0x00544ae8) static const TBuilding akGuildLevelBuilding[] = {
        eBuildingMageGuild1, eBuildingMageGuild2, eBuildingMageGuild3, eBuildingMageGuild4, eBuildingMageGuild5
    };
    return !m_akBuildingTraits[akGuildLevelBuilding[level]].isDisallowed();
}

VA(0x004cb3e7, 0x481)
void InitializeTownTypeTraitsTable()
{
    DATA_COMPGEN_GUARD(0x005a6a50, townTypeTraitsGuard, pTypeNames)
    {
        VA_COMPGEN(0x004cb892, 0x16, STATIC_DTOR, pTypeNames)
        DATA(0x005a51f0) static TAutoArrayPtr<char> pTypeNames(NULL);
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
    VA_COMPGEN(0x004cb87c, 0x16, STATIC_DTOR, pRandomName)
    DATA(0x005a6a48) static TAutoArrayPtr<char> pRandomName(new char[strlen(kRandomTownStr) + 1]);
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
    VA_COMPGEN(0x004cb868, 0x14, STATIC_DTOR, apTextTable)
    DATA(0x005a5200) static TAutoArrayPtr<char> apTextTable[kNumTextTables];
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
    DATA(0x00544b00) static const TBuildingTextRef akBuildingTextRef[kNumTownTypes + 1][kNumBuildings] = {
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
        // Retail bug: the first and the third special building have each
        // other's name. What the editors call the Cage of Warlords the game
        // builds as the one that gives a defending hero +2 defense
        // (const_glyphs_of_fear), and the other way round.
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
    DATA(0x005457d0) static TTown::TBuildingTraits (* const apBuildingTraits[kNumTownTypes + 1])[kNumBuildings] = {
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
