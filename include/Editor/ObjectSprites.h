// Shared sprites for object types and hero flags. A sprite pointer locks
// its sprite in the shared table on construction (loading it on first
// use) and unlocks it when it goes out of scope; the tables are released
// at exit by initializeObjectSprites' function-local initializer.
//
// Evidence: Loki h3maped ObjectSprites.cpp; h3maped 0x48fa1b..0x48fdc9.
// The locks are 0x48fce9 and 0x48fd7c; the unlock is an empty body on
// Windows, folded at 0x40ed06. The members' names are not recorded.
#ifndef HOMM3_EDITOR_OBJECTSPRITES_H
#define HOMM3_EDITOR_OBJECTSPRITES_H

#include <stddef.h>

#include "Editor/Player.h"
#include "va.h"

class CSprite;
class TObjectType;

void initializeObjectSprites();

class TObjectSpritePtr {
public:
    TObjectSpritePtr(const TObjectType& objType) : _m_objType(objType)
    {
        _m_pSprite = _lockSprite(_m_objType);
    }
    ~TObjectSpritePtr()
    {
        if (_m_pSprite != NULL)
            _unlockSprite(_m_objType);
    }

    const CSprite* operator->() const { return _m_pSprite; }
    const CSprite* get() const { return _m_pSprite; }

private:
    static const CSprite* _lockSprite(const TObjectType& objType);
    static void _unlockSprite(const TObjectType& objType);

    const TObjectType& _m_objType;
    const CSprite* _m_pSprite;
};

class THeroFlagSpritePtr {
public:
    THeroFlagSpritePtr(TPlayer player) : _m_player(player)
    {
        _m_pSprite = _lockSprite(_m_player);
    }
    // Evidence: ~TObjectSpritePtr's body is the same and folds into this
    // one. _unlockSprite is the ICF-folded bare `ret` at 0x40ed06 (labelled
    // type_object::destroy).
    VA(0x0043fddf, 0xf)
    ~THeroFlagSpritePtr()
    {
        if (_m_pSprite != NULL)
            _unlockSprite(_m_player);
    }

    const CSprite* operator->() const { return _m_pSprite; }
    const CSprite* get() const { return _m_pSprite; }

private:
    static const CSprite* _lockSprite(TPlayer player);
    static void _unlockSprite(TPlayer player);

    TPlayer _m_player;
    const CSprite* _m_pSprite;
};

#endif  /* HOMM3_EDITOR_OBJECTSPRITES_H */
