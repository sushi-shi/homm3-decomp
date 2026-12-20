// A creature stack and the seven-stack army. A stack is a creature type and
// a quantity, none and 0 when empty. A stack is read by the map's version:
// from map version 20 the creature type is a short, before it a byte whose
// 0xff is no creature. The writers take the edition and write a short from
// Armageddon's Blade on.
//
// Evidence: Loki h3maped. TArmy is the TArray of seven stacks; a town's
// garrison copies its eight-byte elements (h3maped 0x4c1b6f).
#ifndef HOMM3_EDITOR_ARMY_H
#define HOMM3_EDITOR_ARMY_H

#include "armygrp.h"
#include "Editor/Array.h"

class TRawIStream;
class TRawOStream;

class TCreatureStack {
public:
    enum { s_kMaxQuantity = 9999 };

    // An empty stack, as the army's constructor fills its slots.
    TCreatureStack() : _m_creatureType(eCreatureNone), _m_quantity(0) {}
    TCreatureStack(TCreatureType creatureType, unsigned int quantity)
        : _m_creatureType(creatureType), _m_quantity(quantity) {}
    // A stack as the map stores it.
    //
    // Evidence: A seer's creature reward reads one straight into its new
    // reward (h3maped 0x4b66a7).
    TCreatureStack(TRawIStream* pIStream, int version) { read(pIStream, version); }

    // Evidence: The army editor's stores (h3maped 0x406891, and 0x499e5b
    // where the quantity setter folds).
    void setCreatureType(TCreatureType newCreatureType);
    void setQuantity(unsigned int newQuantity);

    TCreatureType getCreatureType() const { return _m_creatureType; }
    unsigned int getQuantity() const { return _m_quantity; }

    void read(TRawIStream* pIStream, int version);
    void write(TRawOStream* pOStream, int version) const;

    friend bool operator==(const TCreatureStack& lhs, const TCreatureStack& rhs)
    {
        return lhs._m_creatureType == rhs._m_creatureType && lhs._m_quantity == rhs._m_quantity;
    }

private:
    TCreatureType _m_creatureType;
    unsigned int _m_quantity;
};

inline bool operator!=(const TCreatureStack& lhs, const TCreatureStack& rhs)
{
    return !(lhs == rhs);
}

// The stacks of an army.
enum { kNumArmyStacks = armyGroup::ARMY_GROUP_SLOT_COUNT };

class TArmy : public TArray<TCreatureStack, kNumArmyStacks> {
public:
    TArmy() {}
    TArmy(TRawIStream* pIStream, int version);

    void write(TRawOStream* pOStream, int version) const;
};

// The random creatures a stack may hold: name and creature type, from
// crgenerc.txt.
//
// Evidence: Read by an unnamed object at h3maped 0x458605.
struct TRandomCreatureTraits {
    const char* m_name;
    TCreatureType m_creatureType;
};

enum { kNumRandomCreatureTypes = 14 };

// The rows.
//
// Evidence: h3maped 0x58b170.
extern const TRandomCreatureTraits* akRandomCreatureTraits;

// Loads the rows' names.
//
// Evidence: h3maped 0x458605; the name is inferred.
void InitializeRandomCreatureTraitsTable();

#endif  /* HOMM3_EDITOR_ARMY_H */
