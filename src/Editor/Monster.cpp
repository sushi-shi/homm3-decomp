// A wandering monster: its size, disposition and flags, and the message,
// resources and artifact it may guard. The monster is linkable; a
// Restoration of Erathia map keeps 300 characters of its message, and the
// artifact is a short from map version 21, written for Armageddon's Blade
// on.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>
#include <algorithm>
#include <istream>
#include <ostream>

#include "mapformat.h"
#include "adventureobjecttype.h"
#include "creaturetype.h"
#include "Editor/Clamp.h"
#include "Editor/GameMap.h"
#include "Editor/MapEditorText.h"
#include "Editor/Monster.h"
#include "Editor/RawStream.h"
#include "Editor/RawStreamWriteValue.h"

TMonster::TMonster(const TObjectType& objType)
    : TGameObject(objType), TLinkableObject(objType), _m_quantity(0), _m_disposition(eDispositionAggressive),
      _m_bNeverFlees(false), _m_bNeverGrows(false), _m_resourceQuantities(0), _m_artifact(eArtifactNone)
{
}

TMonster::TMonster(const TObjectType& objType, TRawIStream* pIStream, i32 version)
    : TGameObject(objType), TLinkableObject(objType, pIStream, version)
{
    i16 quantity;
    i8 disposition;
    *pIStream >> quantity >> disposition;
    setQuantity(quantity <= s_kMaxQuantity ? quantity : s_kMaxQuantity);
    setDisposition(TDisposition(disposition));
    i8 bHasMessage;
    *pIStream >> bHasMessage;
    if (!bHasMessage) {
        fill(_m_resourceQuantities.begin(), _m_resourceQuantities.end(), 0u);
        _m_artifact = eArtifactNone;
    } else {
        std::string message;
        *pIStream >> message;
        if (version <= akMapFileVersion[GAME_VERSION_ROE] && message.size() > s_kMaxMessageLen)
            message.erase(s_kMaxMessageLen);
        setMessage(message);
        for (u32 type = 0; type < kNumGameResourceTypes; ++type) {
            i32 resourceQuantity;
            *pIStream >> resourceQuantity;
            setResourceQuantity(TGameResourceType(type),
                                ::clamp(0, static_cast<i32>(resourceQuantity), static_cast<i32>(s_kMaxResourceQuantity)));
        }
        if (version >= MAP_FORMAT_ARMAGEDDONS_BLADE) {
            i16 artifact;
            *pIStream >> artifact;
            setArtifact(TArtifact(artifact));
        } else {
            i8 artifact;
            *pIStream >> artifact;
            setArtifact(TArtifact(artifact));
        }
    }
    i8 bNeverFlees;
    *pIStream >> bNeverFlees;
    setBNeverFlees(bNeverFlees != 0);
    i8 bNeverGrows;
    *pIStream >> bNeverGrows;
    setBNeverGrows(bNeverGrows != 0);
    i8 aReserved[kNumMonsterReserved];
    *pIStream >> aReserved;
}

void TMonster::setQuantity(u32 newQuantity)
{
    assert(newQuantity <= s_kMaxQuantity);
    _m_quantity = newQuantity;
}

void TMonster::setDisposition(TDisposition newDisposition)
{
    assert(newDisposition >= 0 && newDisposition < s_kNumDispositions);
    _m_disposition = newDisposition;
}

// Only the messages of a Restoration of Erathia map are limited to
// s_kMaxMessageLen; its readers and the dialog see to that (see
// TTreasure::setMessage).
void TMonster::setMessage(const std::string& newMessage)
{
    _m_message = newMessage;
}

void TMonster::setArtifact(TArtifact newArtifact)
{
    assert(newArtifact >= eArtifactNone && newArtifact < kNumArtifacts);
    _m_artifact = newArtifact;
}

void TMonster::setResourceQuantity(TGameResourceType type, u32 newQuantity)
{
    assert(type >= 0 && type < kNumGameResourceTypes);
    assert(newQuantity <= s_kMaxResourceQuantity);
    _m_resourceQuantities[type] = newQuantity;
}

void TMonster::importText(std::istream* pIStream, EGameVersion version)
{
    assert(pIStream != NULL);
    std::string line;
    getline(*pIStream, line);
    if (line != std::string(kMessageStr) + ':')
        throw TImportTextFailure();
    getline(*pIStream, line);
    replace(line.begin(), line.end(), '\t', '\n');
    if (version == GAME_VERSION_ROE && line.size() > s_kMaxMessageLen)
        line.erase(s_kMaxMessageLen);
    setMessage(line);
}

bool TMonster::isCustomized() const
{
    return _m_quantity != 0 || _m_disposition != eDispositionAggressive || _m_bNeverFlees || _m_bNeverGrows
           || !_m_message.empty() || !(_m_resourceQuantities == TArray<u32, kNumGameResourceTypes>(0))
           || _m_artifact != eArtifactNone;
}

u32 TMonster::getResourceQuantity(TGameResourceType type) const
{
    assert(type >= 0 && type < kNumGameResourceTypes);
    return _m_resourceQuantities[type];
}

void TMonster::write(TRawOStream* pOStream, i32 version) const
{
    assert(pOStream != NULL);
    TLinkableObject::write(pOStream, version);
    *pOStream << static_cast<i16>(_m_quantity) << static_cast<i8>(_m_disposition);
    if (_m_message == std::string() && _m_resourceQuantities == TArray<u32, kNumGameResourceTypes>(0)
        && _m_artifact == eArtifactNone) {
        *pOStream << static_cast<i8>(0);
    } else {
        *pOStream << static_cast<i8>(1) << _m_message;
        for (u32 type = 0; type < kNumGameResourceTypes; ++type)
            *pOStream << static_cast<i32>(_m_resourceQuantities[type]);
        if (version >= GAME_VERSION_AB)
            writeValue<i16>(*pOStream, _m_artifact);
        else
            writeValue<i8>(*pOStream, _m_artifact);
    }
    *pOStream << static_cast<i8>(_m_bNeverFlees) << static_cast<i8>(_m_bNeverGrows);
    i8 aReserved[kNumMonsterReserved];
    fill_n(aReserved, sizeof(aReserved), 0);
    *pOStream << aReserved;
}

std::string TMonster::getTypeName() const
{
    if (getType() == MONSTER)
        return akCreatureTypeTraits[getCreatureType()].m_name;
    return TGameObject::getTypeName();
}

void TMonster::exportText(std::ostream* pOStream, EGameVersion version) const
{
    assert(pOStream != NULL);
    std::string message = getMessage();
    replace(message.begin(), message.end(), '\n', '\t');
    *pOStream << kMessageStr << ':' << '\n' << message << '\n';
}
