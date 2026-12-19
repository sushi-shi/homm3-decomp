// TGameObject's reference-counted interning of object types and its type
// name.
//
// Evidence: h3maped 0x43d2f1..0x43d420; Loki h3maped object 13. The release
// drops Loki's range assert. No stdafx.h: the map model's sources read no
// MFC. The map constructor's default-argument temporary is $S50 here; its
// .bss slot (between kGrassMask and kSandMask) needs $S1..$S96, and MFC's
// headers make it $S248.
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>

#include "va.h"
#include "objnames.h"
#include "Editor/GameObject.h"

DATA(0x0059e410) TGameObject::_TObjectTypeMap TGameObject::_s_objectTypeMap;
// Evidence: The map's constructor, which its static initializer calls.
VA_COMPGEN(0x0043d3fd, 0x23, CLASS_CTOR, map)

VA(0x0043d2f1, 0x18)
TGameObject::TGameObject(const TGameObject& other)
    : _m_objectTypeIter(other._m_objectTypeIter)
{
    ++_m_objectTypeIter->second;
}

VA(0x0043d309, 0x4b)
TGameObject::TGameObject(const TObjectType& objType)
{
    _m_objectTypeIter = _s_objectTypeMap.insert(_TObjectTypeMap::value_type(objType, 0)).first;
    ++_m_objectTypeIter->second;
}

VA(0x0043d354, 0x27)
TGameObject::~TGameObject()
{
    if (--_m_objectTypeIter->second == 0)
        _s_objectTypeMap.erase(_m_objectTypeIter);
}

// The name of the object's type, from the adventure object traits; the
// props dialogs' captions show it.
//
// Evidence: Loki 0x08157d8e checks MAX_EVENT_TYPE, the 165-entry RoE count;
// the table now has 232 entries. The hero placeholder dialog (0x44d770)
// calls slot 4 of the placeholder vtable (0x535b2c) for object type 214.
VA(0x0043d37b, 0x46)
std::string TGameObject::getTypeName() const
{
    assert(getType() >= 0 && getType() < ADVENTURE_OBJECT_TRAIT_COUNT);
    return std::string(akAdvObjectTypeTraits[getType()].m_name);
}

VA(0x0043d3c1, 0x3c)
TGameObject& TGameObject::operator=(const TGameObject& other)
{
    if (this != &other) {
        if (--_m_objectTypeIter->second == 0)
            _s_objectTypeMap.erase(_m_objectTypeIter);
        _m_objectTypeIter = other._m_objectTypeIter;
        ++_m_objectTypeIter->second;
    }
    return *this;
}
