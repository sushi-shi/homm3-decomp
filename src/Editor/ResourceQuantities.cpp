// ResourceQuantities.cpp - the resource amounts' accessors and binary
// form: seven longs in resource order.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include <assert.h>

#include "Editor/RawStream.h"
#include "Editor/ResourceQuantities.h"

void TResourceQuantities::set(TGameResourceType resourceType, int newQuantity)
{
    assert(resourceType >= 0 && resourceType < kNumGameResourceTypes);
    assert(newQuantity >= s_kMin && newQuantity <= s_kMax);
    _m_quantities[resourceType] = newQuantity;
}

TRawOStream& operator<<(TRawOStream& stream, const TResourceQuantities& quantities)
{
    for (unsigned int i = 0; i < kNumGameResourceTypes; i++)
        stream << static_cast<long>(quantities.get(TGameResourceType(i)));
    return stream;
}

TRawIStream& operator>>(TRawIStream& stream, TResourceQuantities& quantities)
{
    for (unsigned int i = 0; i < kNumGameResourceTypes; i++) {
        long quantity;
        stream >> quantity;
        quantities.set(TGameResourceType(i), quantity);
    }
    return stream;
}

int TResourceQuantities::get(TGameResourceType resourceType) const
{
    assert(resourceType >= 0 && resourceType < kNumGameResourceTypes);
    return _m_quantities[resourceType];
}
