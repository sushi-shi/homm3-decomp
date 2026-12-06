// ObjectSprites.cpp - the shared object-type and hero-flag sprite tables
// behind TObjectSpritePtr and THeroFlagSpritePtr. Sprites load on first
// lock and stay loaded; unlocking only checks the table. The tables are
// released by a function-local TInitializer that initializeObjectSprites
// registers for exit.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>
#include <new>
#include <string>
#include <vector>

#include "csprite.h"
#include "exceptions.h"
#include "objecttype.h"
#include "resourcemanager.h"
#include "Editor/Array.h"
#include "Editor/ObjectSprites.h"

namespace {
vector<const CSprite*> apObjectSprite;
TArray<const CSprite*, kNumPlayers> apHeroFlagSprite(NULL);

class TInitializer {
public:
    ~TInitializer();
};

TInitializer::~TInitializer()
{
    for (TArray<const CSprite*, kNumPlayers>::iterator ppFlag = apHeroFlagSprite.begin();
         ppFlag != apHeroFlagSprite.end(); ++ppFlag) {
        if (*ppFlag != NULL) {
            ResourceManager::Dispose(const_cast<CSprite*>(*ppFlag));
            *ppFlag = NULL;
        }
    }
    for (vector<const CSprite*>::iterator ppSprite = apObjectSprite.begin();
         ppSprite != apObjectSprite.end(); ++ppSprite) {
        if (*ppSprite != NULL)
            ResourceManager::Dispose(const_cast<CSprite*>(*ppSprite));
    }
    apObjectSprite.~vector<const CSprite*>();
    new (&apObjectSprite) vector<const CSprite*>();
}
}  // namespace

void initializeObjectSprites()
{
    static TInitializer initializer;
}

const CSprite* TObjectSpritePtr::_lockSprite(const TObjectType& objType)
{
    unsigned int imageNum = objType.getImageNum();
    if (imageNum >= apObjectSprite.size())
        apObjectSprite.resize(imageNum + 1, NULL);
    if (apObjectSprite[imageNum] == NULL) {
        apObjectSprite[imageNum] = ResourceManager::GetSprite(objType.getImageName().c_str());
        if (apObjectSprite[imageNum] == NULL)
            throw TRuntimeError();
    }
    return apObjectSprite[imageNum];
}

void TObjectSpritePtr::_unlockSprite(const TObjectType& objType)
{
    assert(objType.getImageNum() < apObjectSprite.size());
    assert(apObjectSprite[objType.getImageNum()] != NULL);
}

const CSprite* THeroFlagSpritePtr::_lockSprite(TPlayer player)
{
    assert(player >= 0 && player < kNumPlayers);
    static const char* const akFlagSpriteNames[kNumPlayers] = {
        "af00e.def", "af01e.def", "af02e.def", "af03e.def",
        "af04e.def", "af05e.def", "af06e.def", "af07e.def"
    };
    if (apHeroFlagSprite[player] == NULL) {
        apHeroFlagSprite[player] = ResourceManager::GetSprite(akFlagSpriteNames[player]);
        if (apHeroFlagSprite[player] == NULL)
            throw TRuntimeError();
    }
    return apHeroFlagSprite[player];
}

void THeroFlagSpritePtr::_unlockSprite(TPlayer player)
{
    assert(player >= 0 && player < kNumPlayers);
    assert(apHeroFlagSprite[player] != NULL);
}
