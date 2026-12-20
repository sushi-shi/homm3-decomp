// The map event: a Pandora's box that fires for the players it allows and
// may cancel itself after a visit. Before map version 6 an event carried its
// own message, resources and one artifact.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>
#include <algorithm>

#include "va.h"
#include "Editor/Event.h"
#include "Editor/RawStream.h"

// The reserved byte counts of the map format records this file reads and
// writes.
const unsigned int kNumOldEventReserved = 16;
const unsigned int kNumEventReserved = 4;

TEvent::TEvent(const TObjectType& objType)
    : TGameObject(objType), TBlackBox(objType), _m_bAllowPlayer(~std::bitset<kNumPlayers>(0)),
      _m_bAllowComputer(false), _m_bCancelAfterVisit(true)
{
}

TEvent::TEvent(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), TBlackBox(objType, pIStream, version)
{
    assert(objType.getType() == EVENT);
    assert(pIStream != NULL);
    if (version < 6) {
        std::string message;
        *pIStream >> message;
        if (message.size() > s_kMaxMessageLen)
            message.erase(s_kMaxMessageLen);
        setMessage(message);
        TResourceQuantities resourceQuantities;
        *pIStream >> resourceQuantities;
        getPContents()->setResourceQuantities(resourceQuantities);
        signed char artifact;
        *pIStream >> artifact;
        if (artifact != eArtifactNone) {
            std::vector<TArtifact> aArtifact(1, TArtifact(artifact));
            getPContents()->setArtifacts(aArtifact);
        }
    }
    unsigned char players;
    *pIStream >> players;
    for (unsigned int player = 0; player < kNumPlayers; ++player)
        setBAllowPlayer(TPlayer(player), (players & (1 << player)) != 0);
    signed char bAllowComputer;
    signed char bCancelAfterVisit;
    *pIStream >> bAllowComputer >> bCancelAfterVisit;
    setBAllowComputer(bAllowComputer != 0);
    setBCancelAfterVisit(bCancelAfterVisit != 0);
    if (version < 6) {
        signed char aReserved[kNumOldEventReserved];
        *pIStream >> aReserved;
    } else {
        signed char aReserved[kNumEventReserved];
        *pIStream >> aReserved;
    }
}

void TEvent::setBAllowPlayer(TPlayer player, bool bAllow)
{
    assert(player >= 0 && player < kNumPlayers);
    _m_bAllowPlayer[player] = bAllow;
}

bool TEvent::getBAllowPlayer(TPlayer player) const
{
    assert(player >= 0 && player < kNumPlayers);
    return _m_bAllowPlayer.test(player);
}

bool TEvent::isCustomized() const
{
    return TBlackBox::isCustomized() || _m_bAllowPlayer != ~std::bitset<kNumPlayers>(0) || _m_bAllowComputer
           || !_m_bCancelAfterVisit;
}

void TEvent::write(TRawOStream* pOStream, int version) const
{
    assert(pOStream != NULL);
    TBlackBox::write(pOStream, version);
    unsigned char players = 0;
    for (unsigned int player = 0; player < kNumPlayers; ++player)
        if (_m_bAllowPlayer.test(player))
            players |= 1 << player;
    *pOStream << players;
    *pOStream << static_cast<signed char>(_m_bAllowComputer) << static_cast<signed char>(_m_bCancelAfterVisit);
    signed char aReserved[kNumEventReserved];
    std::fill_n(aReserved, sizeof(aReserved), 0);
    *pOStream << aReserved;
}
