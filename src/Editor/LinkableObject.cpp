// The map objects that carry a link id: heroes, towns and monsters. Each
// new object takes the next id of a running counter, skipping the no-link
// id; maps from version 15 store it.
//
// Evidence: h3maped 0x458f90..0x4592b8; the file name is inferred.
// Armageddon's Blade on.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "va.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/RawStream.h"

DATA(0x00538a8c) const unsigned int TLinkableObject::s_kNoLinkID = 0;
// Evidence: Initialized explicitly: the .bss holds it behind the walk,
// where explicit zeros go (docs/vc6/data-layout.md).
DATA(0x0059fc84) unsigned int TLinkableObject::s_nextLinkID = 0;

VA(0x00459164, 0x71)
TLinkableObject::TLinkableObject(const TObjectType& objType)
    : TGameObject(objType)
{
    assignNewLinkID();
}

VA(0x004591d5, 0xa9)
TLinkableObject::TLinkableObject(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType)
{
    assignNewLinkID();
    read(pIStream, version);
}

// Evidence: Both fold by /OPT:ICF onto LIBCMT's ___init_collate
// (h3maped 0x4f3345), which TLinkableObject's vtable slots reach; LINK
// folds a C function only with out-of-line definitions.
TLinkableObject* TLinkableObject::getPContainedObject()
{
    return NULL;
}

const TLinkableObject* TLinkableObject::getPContainedObject() const
{
    return NULL;
}

VA(0x0045927e, 0x17)
void TLinkableObject::write(TRawOStream* pOStream, int version) const
{
    if (version >= GAME_VERSION_AB)
        *pOStream << _m_linkID;
}

VA(0x00459295, 0x23)
void TLinkableObject::read(TRawIStream* pIStream, int version)
{
    if (version >= MAP_FORMAT_OBJECT_LINKS) {
        unsigned int linkID;
        *pIStream >> linkID;
        _m_linkID = linkID;
    }
}
