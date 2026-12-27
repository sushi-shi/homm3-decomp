// A reference to a placed object: its layer and its id in that layer.
#ifndef HOMM3_EDITOR_MAPOBJECTREF_H
#define HOMM3_EDITOR_MAPOBJECTREF_H

#include "fixed_ints.h"

class TMapObjectRef {
public:
    TMapObjectRef() : _m_bSecondLayer(false), _m_objectID(0) {}
    TMapObjectRef(bool bSecondLayer, u32 objectID)
        : _m_bSecondLayer(bSecondLayer), _m_objectID(objectID) {}

    bool getBSecondLayer() const { return _m_bSecondLayer; }
    u32 getObjectID() const { return _m_objectID; }

    friend bool operator==(const TMapObjectRef& lhs, const TMapObjectRef& rhs)
    {
        return lhs._m_bSecondLayer == rhs._m_bSecondLayer && lhs._m_objectID == rhs._m_objectID;
    }

    // The first layer's objects first, then by id.
    friend bool operator<(const TMapObjectRef& lhs, const TMapObjectRef& rhs)
    {
        return lhs._m_bSecondLayer < rhs._m_bSecondLayer
               || (lhs._m_bSecondLayer == rhs._m_bSecondLayer && lhs._m_objectID < rhs._m_objectID);
    }

private:
    bool _m_bSecondLayer;
    u32 _m_objectID;
};

inline bool operator!=(const TMapObjectRef& lhs, const TMapObjectRef& rhs)
{
    return !(lhs == rhs);
}

#endif
