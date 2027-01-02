// The compass names and the part of the map a location lies in.
#include "Editor/common.h"

#include <string.h>

#include "exceptions.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "textresource.h"
#include "Editor/WorldDirections.h"

namespace {
utf8::View aWorldDirectionNamesImp[kNumWorldDirections];
}

utf8::View* akWorldDirectionNames = aWorldDirectionNamesImp;

// Copies the nine names that follow the cDirections line of ArrayTxt.txt
// into one buffer.
void InitializeWorldDirectionNamesTable()
{
    TResourcePtr<TTextResource> pTextResource(ResourceManager::GetText("ArrayTxt.txt"));
    if (!pTextResource.get())
        throw TRuntimeError();
    i32 first;
    for (first = 0;; first++) {
        if (first >= pTextResource->GetNumberOfStrings())
            throw TRuntimeError();
        if (pTextResource->GetText(first) == "cDirections")
            break;
    }
    for (i32 i = 0; i < kNumWorldDirections; ++i)
        aWorldDirectionNamesImp[i] = ResourceManager::KeepText(pTextResource->GetText(first + 1 + i));
}

// The part of the map a location lies in, by thirds across and down. The
// middle band includes both of its edges.
//
//              x < w/3      w/3..2w/3     x > 2w/3
//            +------------+------------+------------+
//   y < h/3  | north-west | north      | north-east |
//            +------------+------------+------------+
//            | west       | centre     | east       |
//            +------------+------------+------------+
//  y > 2h/3  | south-west | south      | south-east |
//            +------------+------------+------------+
TWorldDirection getWorldDirection(const TTilePoint& loc, const TTilePoint& worldSize)
{
    TWorldDirection direction;
    if (loc.x() < worldSize.x() / 3) {
        if (loc.y() < worldSize.y() / 3)
            direction = eDirectionNorthWest;
        else if (loc.y() > 2 * worldSize.y() / 3)
            direction = eDirectionSouthWest;
        else
            direction = eDirectionWest;
    } else if (loc.x() > 2 * worldSize.x() / 3) {
        if (loc.y() < worldSize.y() / 3)
            direction = eDirectionNorthEast;
        else if (loc.y() > 2 * worldSize.y() / 3)
            direction = eDirectionSouthEast;
        else
            direction = eDirectionEast;
    } else {
        if (loc.y() < worldSize.y() / 3)
            direction = eDirectionNorth;
        else if (loc.y() > 2 * worldSize.y() / 3)
            direction = eDirectionSouth;
        else
            direction = eDirectionCentre;
    }
    return direction;
}
