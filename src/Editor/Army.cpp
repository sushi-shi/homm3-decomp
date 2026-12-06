// Army.cpp - a creature stack's and an army's binary form. The class
// uses no MFC, and no image runs terrain.h's masks in it.
#include "gameversion.h"
#include "Editor/Army.h"
#include "Editor/RawStream.h"

// The map editor's calls reach other classes' identical stores.
void TCreatureStack::setCreatureType(TCreatureType newCreatureType)
{
    _m_creatureType = newCreatureType;
}

void TCreatureStack::setQuantity(unsigned int newQuantity)
{
    _m_quantity = newQuantity;
}

// The quantity comes through readValue<short>, the Complete-era read form
// of the campaign editor's header reader. The returned quantity reuses the
// dead stream-argument slot. The constructed stack commits both fields.
void TCreatureStack::read(TRawIStream* pIStream, int version)
{
    int creatureType;
    if (version >= 20) {
        short type;
        *pIStream >> type;
        creatureType = type;
    } else {
        unsigned char type;
        *pIStream >> type;
        creatureType = type;
        if (static_cast<unsigned char>(creatureType) == 0xff)
            creatureType = eCreatureNone;
    }
    *this = TCreatureStack(TCreatureType(creatureType), readValue<short>(*pIStream));
}

void TCreatureStack::write(TRawOStream* pOStream, int version) const
{
    if (version >= GAME_VERSION_AB)
        *pOStream << static_cast<short>(_m_creatureType);
    else
        *pOStream << static_cast<unsigned char>(_m_creatureType);
    *pOStream << static_cast<short>(_m_quantity);
}

TArmy::TArmy(TRawIStream* pIStream, int version)
{
    for (iterator pStack = begin(); pStack != end(); ++pStack)
        pStack->read(pIStream, version);
}

void TArmy::write(TRawOStream* pOStream, int version) const
{
    for (const_iterator pStack = begin(); pStack != end(); ++pStack)
        pStack->write(pOStream, version);
}
