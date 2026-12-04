// Army.cpp - a creature stack's and an army's binary form (h3maped
// 0x402243..0x40237c; Loki h3maped object 4). Release drops Loki's range
// asserts, so the readers store the fields directly.
// No stdafx.h: retail h3ccmped links Army.obj first (0x401000), and that
// first object's .drectve names libcpmt before LIBCMT (LIBCPMT precedes
// LIBCMT in the campaign editor's .text), so it reached <yvals.h> before
// any afx header. The class uses no MFC, and no image runs terrain.h's
// masks in it.
#include "va.h"
#include "gameversion.h"
#include "Editor/Army.h"
#include "Editor/RawStream.h"

// The map editor's calls reach other classes' identical stores (/OPT:ICF).
VA_AT(h3ccmped, 0x00401000, 0x9)
void TCreatureStack::setCreatureType(TCreatureType newCreatureType)
{
    _m_creatureType = newCreatureType;
}

VA_AT(h3ccmped, 0x00401010, 0xa)
void TCreatureStack::setQuantity(unsigned int newQuantity)
{
    _m_quantity = newQuantity;
}

// The quantity comes through readValue<short>, the Complete-era read form
// of the campaign editor's header reader (h3ccmped GameMapHeader.cpp); Loki
// reads it into a short local (Loki Army.cpp 33-35). The returned quantity
// reuses the dead stream-argument slot, as in retail. The constructed stack
// commits both fields. Retail compares the low byte of the widened
// old-format type; testing the addressed byte or decoding it before
// widening changes the register flow.
VA(0x00402243, 0x52)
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

VA(0x00402295, 0x49)
void TCreatureStack::write(TRawOStream* pOStream, int version) const
{
    if (version >= GAME_VERSION_AB)
        *pOStream << static_cast<short>(_m_creatureType);
    else
        *pOStream << static_cast<unsigned char>(_m_creatureType);
    *pOStream << static_cast<short>(_m_quantity);
}

VA(0x004022de, 0x4c)
TArmy::TArmy(TRawIStream* pIStream, int version)
{
    for (iterator pStack = begin(); pStack != end(); ++pStack)
        pStack->read(pIStream, version);
}

VA(0x0040232a, 0x24)
void TArmy::write(TRawOStream* pOStream, int version) const
{
    for (const_iterator pStack = begin(); pStack != end(); ++pStack)
        pStack->write(pOStream, version);
}
