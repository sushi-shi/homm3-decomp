// The timed map event: its constructor, setters, binary form and map
// text. The record has an apply-to-human flag in maps from version 28,
// written from Shadow of Death on; a Restoration of Erathia map keeps 300
// characters of the message.
//
// Evidence: h3maped 0x4c016c..0x4c097e; Loki h3maped object 34. The release
// drops Loki's asserts.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include <assert.h>
#include <ctype.h>
#include <algorithm>
#include <functional>
// Evidence: <iostream>'s two header statics (ios_base::Init _Ios_init,
// _Winit _Wios_init) are constructed at 0x4c0188 and 0x4c01a8, behind
// TileVRuler.cpp's guard (0x4c016c) and directly ahead of this file's
// first function (0x4c01c8).
#include <iostream>

#include "va.h"
#include "mapformat.h"
#include "Editor/GameMap.h"
#include "Editor/MapEditorText.h"
#include "Editor/RawStream.h"
#include "Editor/TimedEvent.h"

// The reserved byte count of the map format record.
const unsigned int kNumTimedEventReserved = 16;

VA(0x004c01c8, 0x6d)
TTimedEvent::TTimedEvent()
    : _m_bApplyToPlayer(~TPlayerMask(0)), _m_bApplyToHuman(true), _m_bApplyToComputer(false), _m_firstOccurence(0),
      _m_subsequentInterval(0)
{
}

// Evidence: Loki's subscript assignment (Loki TimedEvent.cpp 75-76): the
// proxy's bitset pointer is what read() hoists out of its loop.
VA(0x004c0235, 0x13)
void TTimedEvent::setBApplyToPlayer(TPlayer player, bool bApply)
{
    assert(player >= 0 && player < kNumPlayers);
    _m_bApplyToPlayer[player] = bApply;
}

VA(0x004c0248, 0xa)
void TTimedEvent::setFirstOccurence(unsigned int newDay)
{
    assert(newDay < kNumDaysPerYear * 2);
    _m_firstOccurence = newDay;
}

VA(0x004c0252, 0xa)
void TTimedEvent::setSubsequentInterval(unsigned int newInterval)
{
    assert(newInterval <= kNumDaysPerYear);
    _m_subsequentInterval = newInterval;
}

// The event's record in the map file.
//
// Evidence: The trailing scalars come through readValue, the read form of
// the campaign editor's header reader; Loki reads them into locals (Loki
// TimedEvent.cpp 153-158), and the byte and short extraction slots are
// reused as the value-returning reads give. The player mask stays an
// addressable byte, its stack slot tested each iteration. Loki's reader is
// the non-member operator>> (0x08186094), which goes through every setter;
// this member writes its own members in place: the resource quantities
// straight into _m_resourceQuantities (0x4c02e6) and the two unchecked
// flags the same way (0x4c0340, 0x4c0345, 0x4c035d), while the asserted
// setters stay calls. The bitset proxy's assignment (cost 43) is expanded
// inside setBApplyToPlayer (48), which leaves at most 9 depth-1 sites at
// the loop for operator[]; three flag-setter sites behind it make 12 and the
// assignment stays a call (97.66%).
VA(0x004c025c, 0x150)
void TTimedEvent::read(TRawIStream* pIStream, int version)
{
    std::string text;
    *pIStream >> text;
    setName(text);
    *pIStream >> text;
    if (version <= akMapFileVersion[GAME_VERSION_ROE] && text.size() > s_kMaxMessageLen)
        text.erase(s_kMaxMessageLen);
    setMessage(text);
    *pIStream >> _m_resourceQuantities;
    unsigned char players;
    *pIStream >> players;
    for (unsigned int player = 0; player < kNumPlayers; player++)
        setBApplyToPlayer(TPlayer(player), (players & 1 << player) != 0);
    if (version >= MAP_FORMAT_SHADOW_OF_DEATH) {
        _m_bApplyToHuman = readValue<signed char>(*pIStream) != 0;
    } else {
        _m_bApplyToHuman = true;
    }
    _m_bApplyToComputer = readValue<signed char>(*pIStream) != 0;
    setFirstOccurence(readValue<short>(*pIStream));
    setSubsequentInterval(readValue<short>(*pIStream));
    signed char aReserved[kNumTimedEventReserved];
    *pIStream >> aReserved;
}

VA(0x004c03ac, 0x303)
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

VA(0x004c06c7, 0x30)
bool TTimedEvent::getBApplyToPlayer(TPlayer player) const
{
    assert(player >= 0 && player < kNumPlayers);
    return _m_bApplyToPlayer.test(player);
}

VA(0x004c06f7, 0xda)
void TTimedEvent::write(TRawOStream* pOStream, int version) const
{
    *pOStream << _m_name << _m_message << _m_resourceQuantities;
    unsigned char players = 0;
    for (unsigned int player = 0; player < kNumPlayers; player++) {
        if (_m_bApplyToPlayer.test(player))
            players |= 1 << player;
    }
    *pOStream << players;
    if (version >= GAME_VERSION_SOD)
        *pOStream << static_cast<signed char>(_m_bApplyToHuman);
    *pOStream << static_cast<signed char>(_m_bApplyToComputer);
    *pOStream << static_cast<short>(_m_firstOccurence);
    *pOStream << static_cast<short>(_m_subsequentInterval);
    signed char aReserved[kNumTimedEventReserved];
    fill_n(aReserved, sizeof(aReserved), 0);
    *pOStream << aReserved;
}

VA(0x004c07d1, 0x113)
void TTimedEvent::exportText(std::ostream* pOStream, EGameVersion version) const
{
    assert(pOStream != NULL);
    assert(std::find_if(_m_name.begin(), _m_name.end(), std::not1(std::ptr_fun(::isspace))) != _m_name.end());
    *pOStream << kNameStr << ':' << '\n' << _m_name << '\n';
    std::string message = _m_message;
    replace(message.begin(), message.end(), '\n', '\t');
    *pOStream << kMessageStr << ':' << '\n' << message << '\n';
}

VA(0x004c08e4, 0x7a)
bool operator==(const TTimedEvent& lhs, const TTimedEvent& rhs)
{
    return lhs._m_name == rhs._m_name && lhs._m_message == rhs._m_message
           && lhs._m_resourceQuantities == rhs._m_resourceQuantities
           && lhs._m_bApplyToPlayer == rhs._m_bApplyToPlayer && lhs._m_bApplyToHuman == rhs._m_bApplyToHuman
           && lhs._m_bApplyToComputer == rhs._m_bApplyToComputer && lhs._m_firstOccurence == rhs._m_firstOccurence
           && lhs._m_subsequentInterval == rhs._m_subsequentInterval;
}
