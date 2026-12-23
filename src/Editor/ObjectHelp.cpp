// Context help for an object type. An object type with subtypes
// (artifacts, creature banks and generators, garrisons, heroes, mines,
// monsters, resources, towns and the random dwellings) has a block of
// topics indexed by its subtype; any other type has its own topic. The
// type is the one whose objnames.txt row names it, so an alternate type
// shares its original's topics.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "objnames.h"
#include "objecttype.h"
#include "retailobjecttype.h"
#include "Editor/ObjectHelp.h"

const u32 kObjectTypeHelpBase = 0x30000;
const u32 kArtifactHelpBase = 0x30400;
const u32 kCreatureBankHelpBase = 0x30800;
const u32 kCreatureGenerator1HelpBase = 0x30a00;
const u32 kCreatureGenerator4HelpBase = 0x30c00;
const u32 kGarrisonHelpBase = 0x31000;
const u32 kHeroHelpBase = 0x31200;
const u32 kMineHelpBase = 0x31400;
const u32 kMonsterHelpBase = 0x31600;
const u32 kResourceHelpBase = 0x31a00;
const u32 kTownHelpBase = 0x31c00;
const u32 kRandomDwellingLvlHelpBase = 0x31e00;
const u32 kRandomDwellingFactionHelpBase = 0x32000;

// Show the object type's topic as a context pop-up.
void displayObjectHelp(const TObjectType& objType)
{
    u32 helpID;
    i32 type = akAdvObjectTypeTraits[objType.getType()].m_baseType;
    switch (type) {
    case ARTIFACT:
        helpID = kArtifactHelpBase + objType.getExtra();
        break;
    case CREATURE_BANK:
        helpID = kCreatureBankHelpBase + objType.getExtra();
        break;
    case CREATURE_GENERATOR_1:
        helpID = kCreatureGenerator1HelpBase + objType.getExtra();
        break;
    case CREATURE_GENERATOR_4:
        helpID = kCreatureGenerator4HelpBase + objType.getExtra();
        break;
    case GARRISON:
        helpID = kGarrisonHelpBase + objType.getExtra();
        break;
    case HERO:
        helpID = kHeroHelpBase + objType.getExtra();
        break;
    case MINE:
        helpID = kMineHelpBase + objType.getExtra();
        break;
    case MONSTER:
        helpID = kMonsterHelpBase + objType.getExtra();
        break;
    case RESOURCE:
        helpID = kResourceHelpBase + objType.getExtra();
        break;
    case TOWN:
        helpID = kTownHelpBase + objType.getExtra();
        break;
    case RANDOM_DWELLING_LVL:
        helpID = kRandomDwellingLvlHelpBase + objType.getExtra();
        break;
    case RANDOM_DWELLING_FACTION:
        helpID = kRandomDwellingFactionHelpBase + objType.getExtra();
        break;
    default:
        helpID = kObjectTypeHelpBase + type;
        break;
    }
    AfxGetApp()->WinHelp(helpID, HELP_CONTEXTPOPUP);
}
