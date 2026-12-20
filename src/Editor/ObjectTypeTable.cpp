// The map editor's object type table, which the palette lists. The shared
// ObjectType implementation parses objects.txt; the editor owns this
// table and loads it at start-up.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "va.h"
#include "Editor/ObjectTypeTable.h"

namespace {
TObjectTypeTable objectTypeTable;
}

const TObjectTypeTable& kObjectTypeTable = objectTypeTable;

void loadObjectTypeTable()
{
    objectTypeTable.load("objects.txt");
}
