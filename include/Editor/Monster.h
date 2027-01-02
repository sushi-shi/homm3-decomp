// A roaming stack has a quantity, disposition, flee and growth flags,
// an optional message and rewards for defeating it.
#ifndef HOMM3_EDITOR_MONSTER_H
#define HOMM3_EDITOR_MONSTER_H

#include <iosfwd>
#include "Platform/Utf8.h"

#include "fixed_ints.h"
#include "armygrp.h"
#include "artifact_type.h"
#include "creaturetype.h"
#include "gameversion.h"
#include "mapformat.h"
#include "Editor/Array.h"
#include "Editor/GameResource.h"
#include "Editor/ObjectSpecializations.h"

class TRawIStream;
class TRawOStream;

class TMonster : public TLinkableObject {
public:
    enum TDisposition {
        eDispositionCompliant = MONSTER_DISPOSITION_COMPLIANT,
        eDispositionFriendly = MONSTER_DISPOSITION_FRIENDLY,
        eDispositionAggressive = MONSTER_DISPOSITION_AGGRESSIVE,
        eDispositionHostile = MONSTER_DISPOSITION_HOSTILE,
        eDispositionSavage = MONSTER_DISPOSITION_SAVAGE
    };

    enum { s_kNumDispositions = MONSTER_DISPOSITION_COUNT };
    enum {
        s_kMaxQuantity = MAX_MAP_MONSTER_QUANTITY,
        s_kMaxMessageLen = kMaxRoEMapMessageLength,
        s_kMaxResourceQuantity = kMaxMapResourceQuantity
    };

    TMonster(const TObjectType& objType);
    TMonster(const TObjectType& objType, TRawIStream* pIStream, i32 version);

    virtual void importText(std::istream* pIStream, EGameVersion version);
    virtual void write(TRawOStream* pOStream, i32 version) const;
    virtual utf8::Text getTypeName() const;
    virtual bool isCustomized() const;
    virtual bool hasText() const { return !getMessage().empty(); }
    virtual void exportText(std::ostream* pOStream, EGameVersion version) const;

    void setQuantity(u32 newQuantity);
    void setDisposition(TDisposition newDisposition);
    void setBNeverFlees(bool bNeverFlees) { _m_bNeverFlees = bNeverFlees; }
    void setBNeverGrows(bool bNeverGrows) { _m_bNeverGrows = bNeverGrows; }
    void setMessage(const utf8::Text& newMessage);
    void setResourceQuantity(TGameResourceType type, u32 newQuantity);
    void setArtifact(TArtifact newArtifact);

    TCreatureType getCreatureType() const { return TCreatureType(getExtra()); }
    u32 getQuantity() const { return _m_quantity; }
    TDisposition getDisposition() const { return _m_disposition; }
    bool getBNeverFlees() const { return _m_bNeverFlees; }
    bool getBNeverGrows() const { return _m_bNeverGrows; }
    const utf8::Text& getMessage() const { return _m_message; }
    u32 getResourceQuantity(TGameResourceType type) const;
    TArtifact getArtifact() const { return _m_artifact; }

private:
    u32 _m_quantity;
    TDisposition _m_disposition;
    bool _m_bNeverFlees : 1;
    bool _m_bNeverGrows : 1;
    utf8::Text _m_message;
    TArray<u32, kNumGameResourceTypes> _m_resourceQuantities;
    TArtifact _m_artifact;
};

#endif
