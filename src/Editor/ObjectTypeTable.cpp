// The map editor's palette table. The shared ObjectType implementation owns
// parsing; the editor owns this persistent instance and startup call.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "Editor/ObjectTypeTable.h"

namespace {
TObjectTypeTable objectTypeTable;
}

const TObjectTypeTable& kObjectTypeTable = objectTypeTable;

void loadObjectTypeTable()
{
    objectTypeTable.load("objects.txt");
}
