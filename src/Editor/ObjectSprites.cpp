// The shared object-type and hero-flag sprite tables behind
// TObjectSpritePtr and THeroFlagSpritePtr. Sprites load on first lock and
// stay loaded; unlocking only checks the table. The tables are released by
// a function-local TInitializer that initializeObjectSprites registers for
// exit. The map model's sources read no MFC, so this file does without
// stdafx.h.
//
// Evidence: h3maped 0x48fa1b..0x48fdc9; Loki h3maped object 22. The guard
// of initializeObjectSprites' statics lies where $S63 puts it; MFC's
// headers would make it $S261.
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>
#include <new>
#include <string>
#include <vector>

#include "va.h"
#include "csprite.h"
#include "exceptions.h"
#include "objecttype.h"
#include "resourcemanager.h"
#include "Editor/Array.h"
#include "Editor/ObjectSprites.h"

namespace {

// The object sprites by image number, and the hero flags by player.
DATA(0x005a2268) vector<const CSprite*> apObjectSprite;
VA_COMPGEN(0x0048fbef, 0x28, STATIC_ATEXIT, apObjectSprite)
VA_COMPGEN(0x0048fc17, 0xa, STATIC_DTOR, apObjectSprite)
DATA(0x005a2248) TArray<const CSprite*, kNumPlayers> apHeroFlagSprite(NULL);
VA_COMPGEN(0x0048fc32, 0x1e, STATIC_CTOR, apHeroFlagSprite)
VA_COMPGEN(0x0048fc50, 0x1, STATIC_DTOR, apHeroFlagSprite)

class TInitializer {
public:
    ~TInitializer();
};

// Release every loaded sprite, then rebuild the object table empty in
// place so that its storage is freed too.
VA(0x0048fc51, 0x72)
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
    // Evidence: Loki 0x81771da destroys the vector at 0x8509690, then
    // 0x81771ee calls placement new on that same address.
    apObjectSprite.~vector<const CSprite*>();
    new (&apObjectSprite) vector<const CSprite*>();
}

}  // namespace

// Called once at startup, so that the tables are released at exit.
VA(0x0048fcc3, 0x1c)
void initializeObjectSprites()
{
    DATA_COMPGEN_GUARD(0x005a2278, objectSpritesInitializerGuard, initializer)
    VA_COMPGEN(0x0048fcdf, 0xa, STATIC_DTOR, initializer)
    DATA(0x005a223c) static TInitializer initializer;
}

// The object type's sprite, loaded by its image name on first use; the
// table grows to the largest image number asked for.
VA(0x0048fce9, 0x93)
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

// The player's hero flag sprite, af00e.def to af07e.def, loaded on first
// use.
VA(0x0048fd7c, 0x4d)
const CSprite* THeroFlagSpritePtr::_lockSprite(TPlayer player)
{
    assert(player >= 0 && player < kNumPlayers);
    DATA(0x0053f954) static const char* const akFlagSpriteNames[kNumPlayers] = {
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
