// The resource amounts' accessors and binary form: seven longs in resource
// order.
//
// Evidence: h3maped 0x4b33d4..0x4b3442; Loki h3maped object 25. The release
// drops Loki's range asserts. /OPT:ICF folded the accessors onto identical
// bodies in earlier objects.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include <assert.h>

#include "va.h"
#include "Editor/RawStream.h"
#include "Editor/ResourceQuantities.h"

// Evidence: Folded by /OPT:ICF onto
// THeroPrototype::TArtifactContainer::setSlot (Hero.cpp, 0x44a367).
void TResourceQuantities::set(TGameResourceType resourceType, int newQuantity)
{
    assert(resourceType >= 0 && resourceType < kNumGameResourceTypes);
    assert(newQuantity >= s_kMin && newQuantity <= s_kMax);
    _m_quantities[resourceType] = newQuantity;
}

VA(0x004b33f0, 0x29)
TRawOStream& operator<<(TRawOStream& stream, const TResourceQuantities& quantities)
{
    for (unsigned int i = 0; i < kNumGameResourceTypes; i++)
        stream << static_cast<long>(quantities.get(TGameResourceType(i)));
    return stream;
}

VA(0x004b3419, 0x29)
TRawIStream& operator>>(TRawIStream& stream, TResourceQuantities& quantities)
{
    for (unsigned int i = 0; i < kNumGameResourceTypes; i++) {
        long quantity;
        stream >> quantity;
        quantities.set(TGameResourceType(i), quantity);
    }
    return stream;
}

VA(0x004c1904, 0xa)
int TResourceQuantities::get(TGameResourceType resourceType) const
{
    assert(resourceType >= 0 && resourceType < kNumGameResourceTypes);
    return _m_quantities[resourceType];
}
