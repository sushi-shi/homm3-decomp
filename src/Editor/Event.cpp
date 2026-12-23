// The map event: a Pandora's box that fires for the players it allows and
// may cancel itself after a visit. Before map version 6 an event carried its
// own message, resources and one artifact.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>
#include <algorithm>

#include "mapformat.h"
#include "Editor/Event.h"
#include "Editor/RawStream.h"

const u32 kNumOldEventReserved = 16;

TEvent::TEvent(const TObjectType& objType)
    : TGameObject(objType), TBlackBox(objType), _m_bAllowPlayer(~std::bitset<kNumPlayers>(0)),
      _m_bAllowComputer(false), _m_bCancelAfterVisit(true)
{
}

TEvent::TEvent(const TObjectType& objType, TRawIStream* pIStream, i32 version)
    : TGameObject(objType), TBlackBox(objType, pIStream, version)
{
    assert(objType.getType() == EVENT);
    assert(pIStream != NULL);
    if (version < MAP_FORMAT_SHARED_EVENT_REWARDS) {
        std::string message;
        *pIStream >> message;
        if (message.size() > s_kMaxMessageLen)
            message.erase(s_kMaxMessageLen);
        setMessage(message);
        TResourceQuantities resourceQuantities;
        *pIStream >> resourceQuantities;
        getPContents()->setResourceQuantities(resourceQuantities);
        i8 artifact;
        *pIStream >> artifact;
        if (artifact != eArtifactNone) {
            std::vector<TArtifact> aArtifact(1, TArtifact(artifact));
            getPContents()->setArtifacts(aArtifact);
        }
    }
    u8 players;
    *pIStream >> players;
    for (u32 player = 0; player < kNumPlayers; ++player)
        setBAllowPlayer(TPlayer(player), (players & (1 << player)) != 0);
    i8 bAllowComputer;
    i8 bCancelAfterVisit;
    *pIStream >> bAllowComputer >> bCancelAfterVisit;
    setBAllowComputer(bAllowComputer != 0);
    setBCancelAfterVisit(bCancelAfterVisit != 0);
    if (version < MAP_FORMAT_SHARED_EVENT_REWARDS) {
        i8 aReserved[kNumOldEventReserved];
        *pIStream >> aReserved;
    } else {
        i8 aReserved[kNumEventReserved];
        *pIStream >> aReserved;
    }
}

void TEvent::setBAllowPlayer(TPlayer player, bool bAllow)
{
    assert(isPlayerColor(player));
    _m_bAllowPlayer[player] = bAllow;
}

bool TEvent::getBAllowPlayer(TPlayer player) const
{
    assert(isPlayerColor(player));
    return _m_bAllowPlayer.test(player);
}

bool TEvent::isCustomized() const
{
    return TBlackBox::isCustomized() || _m_bAllowPlayer != ~std::bitset<kNumPlayers>(0) || _m_bAllowComputer
           || !_m_bCancelAfterVisit;
}

void TEvent::write(TRawOStream* pOStream, i32 version) const
{
    assert(pOStream != NULL);
    TBlackBox::write(pOStream, version);
    u8 players = 0;
    for (u32 player = 0; player < kNumPlayers; ++player)
        if (_m_bAllowPlayer.test(player))
            players |= 1 << player;
    *pOStream << players;
    *pOStream << static_cast<i8>(_m_bAllowComputer) << static_cast<i8>(_m_bCancelAfterVisit);
    i8 aReserved[kNumEventReserved];
    std::fill_n(aReserved, sizeof(aReserved), 0);
    *pOStream << aReserved;
}
