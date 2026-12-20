// TGameObject's reference-counted interning of object types and its type
// name.
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>

#include "va.h"
#include "objnames.h"
#include "Editor/GameObject.h"

TGameObject::_TObjectTypeMap TGameObject::_s_objectTypeMap;

TGameObject::TGameObject(const TGameObject& other)
    : _m_objectTypeIter(other._m_objectTypeIter)
{
    ++_m_objectTypeIter->second;
}

TGameObject::TGameObject(const TObjectType& objType)
{
    _m_objectTypeIter = _s_objectTypeMap.insert(_TObjectTypeMap::value_type(objType, 0)).first;
    ++_m_objectTypeIter->second;
}

TGameObject::~TGameObject()
{
    if (--_m_objectTypeIter->second == 0)
        _s_objectTypeMap.erase(_m_objectTypeIter);
}

// The name of the object's type, from the adventure object traits; the
// props dialogs' captions show it.
std::string TGameObject::getTypeName() const
{
    assert(getType() >= 0 && getType() < ADVENTURE_OBJECT_TRAIT_COUNT);
    return std::string(akAdvObjectTypeTraits[getType()].m_name);
}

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
