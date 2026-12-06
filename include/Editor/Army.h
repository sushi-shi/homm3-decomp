// Army.h - a creature stack and the seven-stack army. TCreatureStack is a
// creature type and a quantity (none and 0 when empty); TArmy is the TArray
// of seven stacks.
//
// The Windows editors read and write a stack by the map's version: from
// map version 20 the creature type is a short, before it a byte whose 0xff
// is no creature; the writers take the edition (a short from Armageddon's
// Blade on).
#ifndef HOMM3_EDITOR_ARMY_H
#define HOMM3_EDITOR_ARMY_H

#include "armygrp.h"
#include "Editor/Array.h"

class TRawIStream;
class TRawOStream;

class TCreatureStack {
public:
    enum { s_kMaxQuantity = 9999 };

    // An empty stack.
    TCreatureStack() : _m_creatureType(eCreatureNone), _m_quantity(0) {}
    TCreatureStack(TCreatureType creatureType, unsigned int quantity)
        : _m_creatureType(creatureType), _m_quantity(quantity) {}
    // A stack as the map stores it.
    TCreatureStack(TRawIStream* pIStream, int version) { read(pIStream, version); }

    // The army editor's stores.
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
enum { kNumArmyStacks = 7 };

class TArmy : public TArray<TCreatureStack, kNumArmyStacks> {
public:
    TArmy() {}
    TArmy(TRawIStream* pIStream, int version);

    void write(TRawOStream* pOStream, int version) const;
};

// The random creatures a stack may hold: name and creature type.
struct TRandomCreatureTraits {
    const char* m_name;
    TCreatureType m_creatureType;
};

enum { kNumRandomCreatureTypes = 14 };

// Points at the rows.
extern const TRandomCreatureTraits* akRandomCreatureTraits;

// Loads the rows' names.
void InitializeRandomCreatureTraitsTable();

#endif
