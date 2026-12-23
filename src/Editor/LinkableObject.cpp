// The map objects that carry a link id: heroes, towns and monsters. Each
// new object takes the next id of a running counter, skipping the no-link
// id; maps from version 15 store it.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "Editor/ObjectSpecializations.h"
#include "Editor/RawStream.h"

const u32 TLinkableObject::s_kNoLinkID = 0;
u32 TLinkableObject::s_nextLinkID = 0;

TLinkableObject::TLinkableObject(const TObjectType& objType)
    : TGameObject(objType)
{
    assignNewLinkID();
}

TLinkableObject::TLinkableObject(const TObjectType& objType, TRawIStream* pIStream, i32 version)
    : TGameObject(objType)
{
    assignNewLinkID();
    read(pIStream, version);
}

TLinkableObject* TLinkableObject::getPContainedObject()
{
    return NULL;
}

const TLinkableObject* TLinkableObject::getPContainedObject() const
{
    return NULL;
}

void TLinkableObject::write(TRawOStream* pOStream, i32 version) const
{
    if (version >= GAME_VERSION_AB)
        *pOStream << _m_linkID;
}

void TLinkableObject::read(TRawIStream* pIStream, i32 version)
{
    if (version >= MAP_FORMAT_OBJECT_LINKS) {
        u32 linkID;
        *pIStream >> linkID;
        _m_linkID = linkID;
    }
}
