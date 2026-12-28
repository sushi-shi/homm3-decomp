// The editor's start: the resource manager over the Data folder, the texts
// and the start-up tables.
#include "Editor/common.h"

#include "gamecontext.h"
#include "herodefs.h"
#include "objnames.h"
#include "resourcemanager.h"
#include "spelldefs.h"
#include "sskilltraits.h"
#include "Platform/Clock.h"
#include "Platform/Random.h"
#include "Platform/Time.h"
#include "Editor/Army.h"
#include "Editor/Colors.h"
#include "Editor/EditorData.h"
#include "Editor/GameResource.h"
#include "Editor/Generator.h"
#include "Editor/GUIGameObject.h"
#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/ObjectSprites.h"
#include "Editor/ObjectTypeTable.h"
#include "Editor/Player.h"
#include "Editor/T16bppBitmap.h"
#include "Editor/Tile.h"
#include "Editor/Town.h"
#include "Editor/WorldDirections.h"

// The game's table initializers, declared where its own start-up calls
// them (kb.cpp).
bool InitializeCreatureTypeTraitsTable();
bool InitializeArtifactTraitsTable();

namespace {
// The resource manager over the editor's Data directory, open for as long
// as the editor runs.
class TResourceManagerSession {
public:
    TResourceManagerSession(const std::string& path);
    ~TResourceManagerSession() { ResourceManager::Close(); }
};

// Open the resource manager over the Data directory and have it decode
// images to the editor's 5:5:5 pixels.
TResourceManagerSession::TResourceManagerSession(const std::string& path)
{
    ResourceManager::SetPath((path + "Data\\").c_str());
    if (!ResourceManager::Open(true, true, NULL))
        throw TRuntimeError("Cannot open the game's archives in " + path + "Data");
    ResourceManager::SetPixelFormat(T16bppBitmap::redMask(), T16bppBitmap::greenMask(), T16bppBitmap::blueMask());
}
}  // namespace

void openEditorData(const std::string& path)
{
    detect_current_install_level(path.c_str());
    static TResourceManagerSession resourceManagerSession(path);
    SText::initialize();
}

// The link ids start from one step of the C library's random generator
// over the time and the clock.
void loadEditorTables()
{
    platform::msvcSrand(platform::milliseconds());
    loadTilesets();
    initColors();
    initializeObjectSprites();
    InitializeAdvObjectTypeTraitsTable();
    InitializeGameResourceTypeTraitsTable();
    InitializePlayerTraitsTable();
    InitializeCreatureTypeTraitsTable();
    InitializeRandomCreatureTraitsTable();
    InitializeArtifactTraitsTable();
    InitializeSpellTraitsTable();
    InitializeCreatureBankTypeTraitsTable();
    InitializeMonolithTypeTraitsTables();
    InitializeKeymasterTentTypeTraitsTable();
    TLinkableObject::s_nextLinkID = (platform::currentTime() + platform::milliseconds()) * 214013 + 2531011;
    TMine::initializeTypeTraitsTable();
    TGarrison::initializeTypeTraitsTable();
    InitializeSSkillTraitsTable();
    InitializeHeroClassTraitsTable();
    InitializeHeroTraitsTable();
    loadObjectTypeTable();
    THero::initialize();
    TTown::initialize();
    TGenerator::initializeTypeTraitsTables();
    TRandomlyAlignedGenerator::initializeTypeTraitsTable();
    TRandomlyLeveledGenerator::initializeTypeTraitsTable();
    InitializeWorldDirectionNamesTable();
    static TGUIGameObjectFactory objectFactory;
    TGameMap::setObjectFactory(&objectFactory);
}
