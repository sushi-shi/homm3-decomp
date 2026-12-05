// Monster.cpp - a wandering monster (h3maped 0x488545..0x488f0e; Loki
// h3maped object 19): its size, disposition and flags, and the message,
// resources and artifact it may guard. The Windows monster is linkable;
// a Restoration of Erathia map keeps 300 characters of its message, and
// the artifact is a short from map version 21 (written for Armageddon's
// Blade on). The release drops Loki's asserts.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>
#include <algorithm>

#include "va.h"
#include "adventureobjecttype.h"
#include "creaturetype.h"
#include "Editor/Clamp.h"
#include "Editor/GameMap.h"
#include "Editor/MapEditorText.h"
#include "Editor/Monster.h"
#include "Editor/RawStream.h"
#include "Editor/RawStreamWriteValue.h"

// The reserved byte count of the map format record.
const unsigned int kNumMonsterReserved = 2;

VA(0x00488719, 0xb2)
TMonster::TMonster(const TObjectType& objType)
    : TGameObject(objType), TLinkableObject(objType), _m_quantity(0), _m_disposition(eDispositionAggressive),
      _m_bNeverFlees(false), _m_bNeverGrows(false), _m_resourceQuantities(0), _m_artifact(eArtifactNone)
{
}

VA(0x004887cb, 0x220)
TMonster::TMonster(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), TLinkableObject(objType, pIStream, version)
{
    short quantity;
    signed char disposition;
    *pIStream >> quantity >> disposition;
    setQuantity(quantity <= s_kMaxQuantity ? quantity : s_kMaxQuantity);
    setDisposition(TDisposition(disposition));
    signed char bHasMessage;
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
        for (unsigned int type = 0; type < kNumGameResourceTypes; ++type) {
            long resourceQuantity;
            *pIStream >> resourceQuantity;
            setResourceQuantity(TGameResourceType(type),
                                clamp(0, static_cast<int>(resourceQuantity), static_cast<int>(s_kMaxResourceQuantity)));
        }
        if (version >= 21) {
            short artifact;
            *pIStream >> artifact;
            setArtifact(TArtifact(artifact));
        } else {
            signed char artifact;
            *pIStream >> artifact;
            setArtifact(TArtifact(artifact));
        }
    }
    signed char bNeverFlees;
    *pIStream >> bNeverFlees;
    setBNeverFlees(bNeverFlees != 0);
    signed char bNeverGrows;
    *pIStream >> bNeverGrows;
    setBNeverGrows(bNeverGrows != 0);
    signed char aReserved[kNumMonsterReserved];
    *pIStream >> aReserved;
}

void TMonster::setQuantity(unsigned int newQuantity)
{
    assert(newQuantity <= s_kMaxQuantity);
    _m_quantity = newQuantity;
}

void TMonster::setDisposition(TDisposition newDisposition)
{
    assert(newDisposition >= 0 && newDisposition < s_kNumDispositions);
    _m_disposition = newDisposition;
}

void TMonster::setMessage(const std::string& newMessage)
{
    assert(newMessage.size() <= s_kMaxMessageLen);
    _m_message = newMessage;
}

void TMonster::setArtifact(TArtifact newArtifact)
{
    assert(newArtifact >= eArtifactNone && newArtifact < kNumArtifacts);
    _m_artifact = newArtifact;
}

VA(0x004889eb, 0xf)
void TMonster::setResourceQuantity(TGameResourceType type, unsigned int newQuantity)
{
    assert(type >= 0 && type < kNumGameResourceTypes);
    assert(newQuantity <= s_kMaxResourceQuantity);
    _m_resourceQuantities[type] = newQuantity;
}

VA(0x004889fa, 0x174)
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

VA(0x00488b6e, 0x6f)
bool TMonster::isCustomized() const
{
    return _m_quantity != 0 || _m_disposition != eDispositionAggressive || _m_bNeverFlees || _m_bNeverGrows
           || !_m_message.empty() || !(_m_resourceQuantities == TArray<unsigned int, kNumGameResourceTypes>(0))
           || _m_artifact != eArtifactNone;
}

VA(0x00488bdd, 0xb)
unsigned int TMonster::getResourceQuantity(TGameResourceType type) const
{
    assert(type >= 0 && type < kNumGameResourceTypes);
    return _m_resourceQuantities[type];
}

// Loki clears the reserved bytes with fill_n; retail expands that fill to
// one word store. The artifact goes through the editors' by-value scalar
// writer (include/Editor/RawStreamWriteValue.h) at its edition-specific
// width, as the victory and quest writers write theirs: retail stores the
// short to a parameter home (the dead version slot), the expansion's
// by-value formal. That also decides the fill: each writeValue site is
// charged to the root as its own small body, not the stream operator's 71,
// so fill_n meets its cost 43 (budget 179 at the site; with the two direct
// operator<< writes it had 37 and stayed a call, 78.46%). The two flag
// bytes stay one chained statement, as retail chains them (writeValue
// there measures 92.30%).
VA(0x00488be8, 0x18d)
void TMonster::write(TRawOStream* pOStream, int version) const
{
    assert(pOStream != NULL);
    TLinkableObject::write(pOStream, version);
    *pOStream << static_cast<short>(_m_quantity) << static_cast<signed char>(_m_disposition);
    if (_m_message == std::string() && _m_resourceQuantities == TArray<unsigned int, kNumGameResourceTypes>(0)
        && _m_artifact == eArtifactNone) {
        *pOStream << static_cast<signed char>(0);
    } else {
        *pOStream << static_cast<signed char>(1) << _m_message;
        for (unsigned int type = 0; type < kNumGameResourceTypes; ++type)
            *pOStream << static_cast<long>(_m_resourceQuantities[type]);
        if (version >= GAME_VERSION_AB)
            writeValue<short>(*pOStream, _m_artifact);
        else
            writeValue<signed char>(*pOStream, _m_artifact);
    }
    *pOStream << static_cast<signed char>(_m_bNeverFlees) << static_cast<signed char>(_m_bNeverGrows);
    signed char aReserved[kNumMonsterReserved];
    fill_n(aReserved, sizeof(aReserved), 0);
    *pOStream << aReserved;
}

VA(0x00488d75, 0x6e)
std::string TMonster::getTypeName() const
{
    if (getType() == MONSTER)
        return akCreatureTypeTraits[getCreatureType()].m_name;
    return TGameObject::getTypeName();
}

VA(0x00488de3, 0xca)
void TMonster::exportText(std::ostream* pOStream, EGameVersion version) const
{
    assert(pOStream != NULL);
    std::string message = getMessage();
    replace(message.begin(), message.end(), '\n', '\t');
    *pOStream << kMessageStr << ':' << '\n' << message << '\n';
}
