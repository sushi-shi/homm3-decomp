// The resource amounts' accessors and binary form: seven longs in resource
// order.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include <assert.h>

#include "Editor/RawStream.h"
#include "Editor/ResourceQuantities.h"

void TResourceQuantities::set(TGameResourceType resourceType, i32 newQuantity)
{
    assert(resourceType >= 0 && resourceType < kNumGameResourceTypes);
    assert(newQuantity >= s_kMin && newQuantity <= s_kMax);
    _m_quantities[resourceType] = newQuantity;
}

TRawOStream& operator<<(TRawOStream& stream, const TResourceQuantities& quantities)
{
    for (u32 i = 0; i < kNumGameResourceTypes; i++)
        stream << static_cast<i32>(quantities.get(TGameResourceType(i)));
    return stream;
}

TRawIStream& operator>>(TRawIStream& stream, TResourceQuantities& quantities)
{
    for (u32 i = 0; i < kNumGameResourceTypes; i++) {
        i32 quantity;
        stream >> quantity;
        quantities.set(TGameResourceType(i), quantity);
    }
    return stream;
}

i32 TResourceQuantities::get(TGameResourceType resourceType) const
{
    assert(resourceType >= 0 && resourceType < kNumGameResourceTypes);
    return _m_quantities[resourceType];
}
