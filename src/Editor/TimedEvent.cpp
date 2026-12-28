// The timed map event: its constructor, setters, binary form and map
// text. The record has an apply-to-human flag in maps from version 28,
// written from Shadow of Death on; a Restoration of Erathia map keeps 300
// characters of the message.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include <assert.h>
#include <ctype.h>
#include <algorithm>
#include <functional>
#include <iostream>

#include "mapformat.h"
#include "Editor/GameMap.h"
#include "Editor/MapEditorText.h"
#include "Editor/RawStream.h"
#include "Editor/TimedEvent.h"

TTimedEvent::TTimedEvent()
    : _m_bApplyToPlayer(~TPlayerMask(0)), _m_bApplyToHuman(true), _m_bApplyToComputer(false), _m_firstOccurence(0),
      _m_subsequentInterval(0)
{
}

void TTimedEvent::setBApplyToPlayer(TPlayer player, bool bApply)
{
    assert(isPlayerColor(player));
    _m_bApplyToPlayer[player] = bApply;
}

void TTimedEvent::setFirstOccurence(u32 newDay)
{
    assert(newDay < kNumDaysPerYear * 2);
    _m_firstOccurence = newDay;
}

void TTimedEvent::setSubsequentInterval(u32 newInterval)
{
    assert(newInterval <= kNumDaysPerYear);
    _m_subsequentInterval = newInterval;
}

// The event's record in the map file.
void TTimedEvent::read(TRawIStream* pIStream, i32 version)
{
    std::string text;
    *pIStream >> text;
    setName(text);
    *pIStream >> text;
    if (version <= akMapFileVersion[GAME_VERSION_ROE] && text.size() > s_kMaxMessageLen)
        text.erase(s_kMaxMessageLen);
    setMessage(text);
    *pIStream >> _m_resourceQuantities;
    u8 players;
    *pIStream >> players;
    for (u32 player = 0; player < kNumPlayers; player++)
        setBApplyToPlayer(TPlayer(player), (players & 1 << player) != 0);
    if (version >= MAP_FORMAT_SHADOW_OF_DEATH) {
        _m_bApplyToHuman = readValue<i8>(*pIStream) != 0;
    } else {
        _m_bApplyToHuman = true;
    }
    _m_bApplyToComputer = readValue<i8>(*pIStream) != 0;
    setFirstOccurence(readValue<i16>(*pIStream));
    setSubsequentInterval(readValue<i16>(*pIStream));
    i8 aReserved[kNumTimedEventReserved];
    *pIStream >> aReserved;
}

void TTimedEvent::importText(std::istream* pIStream, EGameVersion version)
{
    assert(pIStream != NULL);
    std::string line;
    getline(*pIStream, line);
    if (line != std::string(kNameStr) + ':')
        throw TImportTextFailure();
    getline(*pIStream, line);
    replace(line.begin(), line.end(), '\t', ' ');
    // Retail bug: isspace receives each char sign-extended (Rumor.cpp).
    if (find_if(line.begin(), line.end(), not1(ptr_fun(isspace))) == line.end())
        throw TImportTextFailure();
    setName(line);
    getline(*pIStream, line);
    if (line != std::string(kMessageStr) + ':')
        throw TImportTextFailure();
    getline(*pIStream, line);
    if (version == GAME_VERSION_ROE && line.size() > s_kMaxMessageLen)
        line.erase(s_kMaxMessageLen);
    replace(line.begin(), line.end(), '\t', '\n');
    setMessage(line);
}

bool TTimedEvent::getBApplyToPlayer(TPlayer player) const
{
    assert(isPlayerColor(player));
    return _m_bApplyToPlayer.test(player);
}

void TTimedEvent::write(TRawOStream* pOStream, i32 version) const
{
    *pOStream << _m_name << _m_message << _m_resourceQuantities;
    u8 players = 0;
    for (u32 player = 0; player < kNumPlayers; player++) {
        if (_m_bApplyToPlayer.test(player))
            players |= 1 << player;
    }
    *pOStream << players;
    if (version >= GAME_VERSION_SOD)
        *pOStream << static_cast<i8>(_m_bApplyToHuman);
    *pOStream << static_cast<i8>(_m_bApplyToComputer);
    *pOStream << static_cast<i16>(_m_firstOccurence);
    *pOStream << static_cast<i16>(_m_subsequentInterval);
    i8 aReserved[kNumTimedEventReserved];
    fill_n(aReserved, sizeof(aReserved), 0);
    *pOStream << aReserved;
}

void TTimedEvent::exportText(std::ostream* pOStream, EGameVersion version) const
{
    assert(pOStream != NULL);
    assert(std::find_if(_m_name.begin(), _m_name.end(), std::not1(std::ptr_fun(::isspace))) != _m_name.end());
    *pOStream << kNameStr << ':' << '\n' << _m_name << '\n';
    std::string message = _m_message;
    replace(message.begin(), message.end(), '\n', '\t');
    *pOStream << kMessageStr << ':' << '\n' << message << '\n';
}

bool operator==(const TTimedEvent& lhs, const TTimedEvent& rhs)
{
    return lhs._m_name == rhs._m_name && lhs._m_message == rhs._m_message
           && lhs._m_resourceQuantities == rhs._m_resourceQuantities
           && lhs._m_bApplyToPlayer == rhs._m_bApplyToPlayer && lhs._m_bApplyToHuman == rhs._m_bApplyToHuman
           && lhs._m_bApplyToComputer == rhs._m_bApplyToComputer && lhs._m_firstOccurence == rhs._m_firstOccurence
           && lhs._m_subsequentInterval == rhs._m_subsequentInterval;
}
