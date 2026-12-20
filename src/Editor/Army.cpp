// A creature stack's and an army's binary form.
//
// Evidence: h3maped 0x402243..0x40237c; Loki h3maped object 4. The release
// drops Loki's range asserts, so the readers store the fields directly. No
// stdafx.h: h3ccmped links Army.obj first (0x401000), and that object's
// .drectve names libcpmt before LIBCMT, so it reached <yvals.h> before any
// afx header. The class uses no MFC, and no image runs terrain.h's masks
// in it.
#include "va.h"
#include "gameversion.h"
#include "mapformat.h"
#include "Editor/Army.h"
// Evidence: The stream header beside the source: each editor compiled its
// own copy of this file next to its own RawStream.h
// (config/retail/h3ccmped/header-paths.tsv). The campaign editor's bulk
// read and write are member templates, so its Army.obj has the stream
// failures' copy constructors behind the closing batch's last instances
// (h3ccmped 0x401910, 0x401bb0, 0x401d20); the map editor's ordinary
// members throw where the class is read, and its copy constructors stand
// behind operator>><short> and operator<< <short> (h3maped 0x402428,
// 0x402524).
#include "RawStream.h"

// Evidence: The map editor's calls reach other classes' identical stores
// (/OPT:ICF).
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

// A stack as the map file has it. Maps before version 20 store the
// creature type in one byte, 0xff for none.
//
// Evidence: The quantity comes through readValue<short>, the read form of
// the campaign editor's header reader; Loki reads it into a short local
// (Loki Army.cpp 33-35). The returned quantity reuses the dead
// stream-argument slot. The constructed stack commits both fields. The low
// byte of the widened old-format type is compared; testing the addressed
// byte or decoding it before widening changes the register flow.
VA(0x00402243, 0x52)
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
