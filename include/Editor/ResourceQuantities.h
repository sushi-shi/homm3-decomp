// An amount of each of the seven resources, zero by default, copied and
// compared as a whole.
#ifndef HOMM3_EDITOR_RESOURCEQUANTITIES_H
#define HOMM3_EDITOR_RESOURCEQUANTITIES_H

#include "fixed_ints.h"
#include "Editor/Array.h"
#include "Editor/GameResource.h"

class TRawIStream;
class TRawOStream;

class TResourceQuantities {
public:
    enum { s_kMin = -kMaxMapResourceQuantity, s_kMax = kMaxMapResourceQuantity };

    TResourceQuantities() : _m_quantities(0) {}

    void set(TGameResourceType resourceType, i32 newQuantity);
    i32 get(TGameResourceType resourceType) const;

    friend bool operator==(const TResourceQuantities& lhs, const TResourceQuantities& rhs)
    {
        return lhs._m_quantities == rhs._m_quantities;
    }
    friend bool operator!=(const TResourceQuantities& lhs, const TResourceQuantities& rhs)
    {
        return !(lhs == rhs);
    }

private:
    TArray<i32, kNumGameResourceTypes> _m_quantities;
};

TRawOStream& operator<<(TRawOStream& stream, const TResourceQuantities& quantities);
TRawIStream& operator>>(TRawIStream& stream, TResourceQuantities& quantities);

#endif
