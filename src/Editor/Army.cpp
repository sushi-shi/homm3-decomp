// A creature stack's and an army's binary form.
#include "gameversion.h"
#include "mapformat.h"
#include "Editor/Army.h"
#include "Editor/RawStream.h"

void TCreatureStack::setCreatureType(TCreatureType newCreatureType)
{
    _m_creatureType = newCreatureType;
}

void TCreatureStack::setQuantity(u32 newQuantity)
{
    _m_quantity = newQuantity;
}

// A stack as the map file has it. Maps before version 20 store the
// creature type in one byte, 0xff for none.
void TCreatureStack::read(TRawIStream* pIStream, i32 version)
{
    i32 creatureType;
    if (version >= MAP_FORMAT_WIDE_CREATURE_IDS) {
        i16 type;
        *pIStream >> type;
        creatureType = type;
    } else {
        u8 type;
        *pIStream >> type;
        creatureType = type;
        if (static_cast<u8>(creatureType) == CREATURE_ID_NONE_BYTE)
            creatureType = eCreatureNone;
    }
    *this = TCreatureStack(TCreatureType(creatureType), readValue<i16>(*pIStream));
}

void TCreatureStack::write(TRawOStream* pOStream, i32 version) const
{
    if (version >= GAME_VERSION_AB)
        *pOStream << static_cast<i16>(_m_creatureType);
    else
        *pOStream << static_cast<u8>(_m_creatureType);
    *pOStream << static_cast<i16>(_m_quantity);
}

TArmy::TArmy(TRawIStream* pIStream, i32 version)
{
    for (iterator pStack = begin(); pStack != end(); ++pStack)
        pStack->read(pIStream, version);
}

void TArmy::write(TRawOStream* pOStream, i32 version) const
{
    for (const_iterator pStack = begin(); pStack != end(); ++pStack)
        pStack->write(pOStream, version);
}
