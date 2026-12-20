// A creature stack's and an army's binary form.
#include "va.h"
#include "gameversion.h"
#include "mapformat.h"
#include "Editor/Army.h"
#include "RawStream.h"

void TCreatureStack::setCreatureType(TCreatureType newCreatureType)
{
    _m_creatureType = newCreatureType;
}

void TCreatureStack::setQuantity(unsigned int newQuantity)
{
    _m_quantity = newQuantity;
}

// A stack as the map file has it. Maps before version 20 store the
// creature type in one byte, 0xff for none.
void TCreatureStack::read(TRawIStream* pIStream, int version)
{
    int creatureType;
    if (version >= MAP_FORMAT_WIDE_CREATURE_IDS) {
        short type;
        *pIStream >> type;
        creatureType = type;
    } else {
        unsigned char type;
        *pIStream >> type;
        creatureType = type;
        if (static_cast<unsigned char>(creatureType) == CREATURE_ID_NONE_BYTE)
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
