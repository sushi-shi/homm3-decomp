// The document without a window: editing and undo, new and random maps, the
// files, the autosave and the saved options.
#include "map_test.h"

#include <cstdio>
#include <functional>
#include <map>

#include "Platform/Clock.h"
#include "Platform/Folder.h"
#include "progress_bar.h"
#include "retailobjecttype.h"
#include "Editor/GameMapMask.h"
#include "Editor/GameObject.h"
#include "Editor/MapDoc.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapFile.h"
#include "Editor/MapValidation.h"
#include "Editor/ObjectTypeTable.h"
#include "Editor/Options.h"
#include "Editor/Tile.h"

namespace {

using map_test::check;
using map_test::checkSame;
using map_test::unpackedBytes;

// What the document's view hears.
class View : public TMapDoc::TView {
public:
    void OnUpdate(const TMapDoc::TNotification* notification) override
    {
        if (!notification)
            ++everything;
        else
            ++count[notification->m_type];
        if (notification && notification->m_type == TMapDoc::TNotification::eUpdate) {
            const TTileExtent& rect = notification->m_pUpdateParams->m_rect;
            check(rect.right() <= width && rect.bottom() <= width && rect.width() > 0 && rect.height() > 0,
                  "an update inside the map");
        }
    }

    std::map<i32, i32> count;
    i32 everything = 0;
    u32 width = 0;
};

// The first type of the palette with a value of retailobjecttype.h.
const TObjectType& paletteType(i32 type)
{
    for (const TObjectType& candidate : kObjectTypeTable.m_objectTypes)
        if (candidate.getType() == type)
            return candidate;
    throw TRuntimeError("no such object in the palette");
}

// Puts an object on the first place that takes it.
TMapLayerObjectID place(TMapDoc& doc, i32 type, TPlayer owner)
{
    const TGameMap& map = *doc.getPMap();
    std::auto_ptr<TGameObject> object = map.createObject(paletteType(type), owner);
    for (u32 y = 0; y < map.getHeight(); ++y)
        for (u32 x = 0; x < map.getWidth(); ++x)
            if (map.isValidPlacement(*object, false, x, y))
                return doc.placeObject(false, object, TTilePoint(x, y));
    throw TRuntimeError("no place for the object");
}

struct Edit {
    const char* name;
    std::function<void(TMapDoc&)> make;
};

TMapLayerObjectID g_placed;

// Each edit starts with the backup that undo returns to, as the tools' do.
const Edit kEdits[] = {
    { "place a monster",
      [](TMapDoc& doc) {
          doc.backupMap();
          g_placed = place(doc, MONSTER, ePlayerNone);
      } },
    { "remove it",
      [](TMapDoc& doc) {
          doc.backupMap();
          doc.removeObject(false, g_placed);
      } },
    { "place a tree",
      [](TMapDoc& doc) {
          doc.backupMap();
          place(doc, TERRAIN_TREE, ePlayerNone);
      } },
    { "paint sand",
      [](TMapDoc& doc) {
          doc.startTerrainPlacementOp(false, eTerrainSand);
          doc.terrainFill(3, 4, 9, 7);
          doc.terrainFill(10, 9, 4, 4);
          doc.endTerrainPlacementOp();
      } },
    { "draw a river",
      [](TMapDoc& doc) {
          doc.startRiverPlacementOp(false, eRiverMuddy, 4, 6);
          doc.placeRiver(11, 9);
          doc.endRiverPlacementOp();
      } },
    { "draw a road",
      [](TMapDoc& doc) {
          doc.startRoadPlacementOp(false, eRoadGravel, 4, 8);
          doc.placeRoad(12, 8);
          doc.endRoadPlacementOp();
      } },
    { "erase a tile of the river",
      [](TMapDoc& doc) {
          doc.startRiverEraseOp(false);
          doc.eraseRiver(5, 6);
          doc.endRiverEraseOp();
      } },
    { "erase a tile of the road",
      [](TMapDoc& doc) {
          doc.startRoadEraseOp(false);
          doc.eraseRoad(6, 8);
          doc.endRoadEraseOp();
      } },
    { "erase a rectangle",
      [](TMapDoc& doc) {
          doc.startEraseOp(false);
          doc.erase(0, 0, 20, 20);
          doc.endEraseOp();
      } },
    { "paint water over it",
      [](TMapDoc& doc) {
          doc.startTerrainPlacementOp(false, eTerrainWater);
          doc.terrainFill(2, 2, 14, 14);
          doc.endTerrainPlacementOp();
      } },
    { "paint land again",
      [](TMapDoc& doc) {
          doc.startTerrainPlacementOp(false, eTerrainGrass);
          doc.terrainFill(0, 0, 20, 20);
          doc.endTerrainPlacementOp();
      } },
    { "fill an area with obstacles",
      [](TMapDoc& doc) {
          const TGameMap& map = *doc.getPMap();
          TGameMapMask mask(map.getWidth(), map.getHeight(), map.isTwoLayer());
          mask.paintBorderedObstacleArea(TTileExtent(TTilePoint(2, 2), TTilePoint(15, 15)), false);
          mask.eraseBorderedObstacleArea(TTileExtent(TTilePoint(8, 8), TTilePoint(2, 2)), false);
          doc.placeObstacles(mask);
      } },
    { "repaint the terrain", [](TMapDoc& doc) { doc.OnToolsRepaintMap(); } },
};

// Makes all edits, takes them back and makes them again. After each step the
// map is, byte for byte, what it was at that point.
void editAndUndo(TMapDoc& doc, const std::string& name)
{
    View view;
    view.width = doc.getPMap()->getWidth();
    doc.setView(&view);
    std::vector<std::string> states = { unpackedBytes(*doc.getPMap()) };
    for (const Edit& edit : kEdits) {
        edit.make(doc);
        states.push_back(unpackedBytes(*doc.getPMap()));
        check(states.back() != states[states.size() - 2], name + ": " + edit.name + " changes the map");
    }
    check(doc.IsModified(), name + " is changed");
    for (std::size_t i = states.size() - 1; i > 0; --i) {
        doc.undo();
        checkSame(states[i - 1], unpackedBytes(*doc.getPMap()), name + " after the undo of: " + kEdits[i - 1].name);
    }
    check(!doc.canUndo() && !doc.IsModified(), name + " is the saved map again");
    for (std::size_t i = 1; i < states.size(); ++i) {
        doc.redo();
        checkSame(states[i], unpackedBytes(*doc.getPMap()), name + " after the redo of: " + kEdits[i - 1].name);
    }
    check(!doc.canRedo() && doc.IsModified(), name + " has all changes again");
    const i32 edits = static_cast<i32>(states.size()) - 1;
    check(view.count[TMapDoc::TNotification::eUndo] == edits && view.count[TMapDoc::TNotification::eRedo] == edits
              && view.count[TMapDoc::TNotification::eBackup] == edits && view.everything == 1,
          name + ": the view hears of each step");
    check(view.count[TMapDoc::TNotification::eObjectRemoved] > 0, name + ": the view hears of removed objects");

    // Undo keeps 32 maps.
    for (i32 i = 0; i < 40; ++i)
        doc.backupMap();
    i32 undone = 0;
    for (; doc.canUndo(); ++undone)
        doc.undo();
    check(undone == 32, name + ": 32 steps can be undone");
    doc.setView(nullptr);
}

void newMaps()
{
    TMapDoc doc("autosave.map");
    for (i32 version = GAME_VERSION_ROE; version < kNumGameVersions; ++version) {
        for (i32 size = 0; size < TGameMap::s_kNumSizes; ++size) {
            for (const bool twoLayer : { false, true }) {
                doc.setNewMapParams(TMapDoc::TNewMapParams(EGameVersion(version), TGameMap::TSize(size), twoLayer,
                                                           std::auto_ptr<TMapDoc::TRandomMapParams>()));
                check(doc.OnNewDocument(nullptr), "a new map");
                const TGameMap& map = *doc.getPMap();
                check(map.getWidth() == 36u * (size + 1) && map.isTwoLayer() == twoLayer
                          && map.getVersion() == version && !doc.IsModified() && doc.getPathName().empty(),
                      "the new map is as asked");
                check(map.getLayer(0u).getCell(5, 5).getTerrainType() == eTerrainWater
                          && (!twoLayer || map.getLayer(1u).getCell(5, 5).getTerrainType() == eTerrainRock),
                      "water above and rock below");
                doc.OnSaveDocument("new.map");
                const std::string saved = unpackedBytes(map);
                doc.OnOpenDocument("new.map");
                checkSame(saved, unpackedBytes(*doc.getPMap()), "a new map from its file");
            }
        }
    }
}

template <class Failure>
void checkFailure(const std::function<void()>& action, const std::string& message, const std::string& text)
{
    try {
        action();
        map_test::fail("%s: nothing was thrown", text.c_str());
    } catch (const Failure& failure) {
        check(message.empty() || message == failure.what(), text + " says: " + failure.what());
    }
}

void files(const std::string& name)
{
    TMapDoc doc("autosave.map");
    doc.OnOpenDocument(map_test::mapPath(name));
    check(doc.getPathName() == map_test::mapPath(name), "the document knows its file");
    const std::string map = unpackedBytes(*doc.getPMap());
    checkFailure<TFileFailure>([&] { doc.OnOpenDocument("missing.map"); }, "", "a missing file");
    checkSame(map, unpackedBytes(*doc.getPMap()), "the document after a missing file");

    writeFile("broken.map", map_test::packedBytes(name).substr(0, 3000));
    checkFailure<TMapDocLoadFailure>([&] { doc.OnOpenDocument("broken.map"); }, kInvalidMapFileStr.bytes(), "half a map");
    // Retail bug: The open map is gone after a file that is no map.
    const auto checkOpenMap = [&](const std::string& after) {
        if (!map_test::kFixesBugs) {
            check(doc.getPMap() == nullptr, after + " leaves the document empty");
            return;
        }
        check(doc.getPMap() != nullptr && doc.getPathName() == map_test::mapPath(name), after + " keeps the open map");
        if (doc.getPMap() != nullptr)
            checkSame(map, unpackedBytes(*doc.getPMap()), "the document after " + after);
    };
    checkOpenMap("half a map");
    writeFile("broken.map", std::string("\x33\0\0\0", 4));
    checkFailure<TMapDocInvalidFileVersion>([&] { doc.OnOpenDocument("broken.map"); }, "", "a map of version 51");
    checkOpenMap("a map of version 51");

    // An uncompressed map is read too.
    writeFile("plain.map", map);
    doc.OnOpenDocument("plain.map");
    checkSame(map, unpackedBytes(*doc.getPMap()), "an uncompressed map");
}

// The clock moves only while the test sleeps (map.replay).
void autosave(const std::string& name)
{
    const utf8::Text path = "autosave.map";
    const u32 minute = 60000;
    {
        TMapDoc doc(path);
        doc.OnOpenDocument(map_test::mapPath(name));
        doc.backupMap();
        doc.removeObject(false, doc.getPMap()->getLayer(0u).getFirstObjectID());
        TMapDoc::autosaveAll();
        platform::sleep(2 * minute);
        TMapDoc::autosaveAll();
        check(!platform::fileExists(path.c_str()), "autosave starts switched off");
        TMapDoc::setAutosaveInterval(5);
        TMapDoc::autosaveAll();
        check(!platform::fileExists(path.c_str()), "five minutes have not passed");
        platform::sleep(4 * minute);
        TMapDoc::autosaveAll();
        check(!platform::fileExists(path.c_str()), "the file belongs to another document");
        // The intervals count from the opening of the map.
        doc.setOwnsAutosave(true);
        platform::sleep(3 * minute);
        TMapDoc::autosaveAll();
        check(!platform::fileExists(path.c_str()), "the next interval has not passed");
        platform::sleep(minute);
        doc.startTerrainPlacementOp(false, eTerrainSand);
        TMapDoc::autosaveAll();
        check(!platform::fileExists(path.c_str()), "no autosave in the middle of a stroke");
        doc.endTerrainPlacementOp();
        TMapDoc::autosaveAll();
        check(platform::fileExists(path.c_str()) && doc.IsModified(), "the changed map is saved, and still changed");

        // Another editor's document finds the file.
        TMapDoc other(path);
        check(!other.offerAutosave(), "a document offers only a file of its own");
        TMapDoc owner(path);
        owner.setOwnsAutosave(true);
        check(owner.offerAutosave() && !owner.offerAutosave(), "the file is offered once");
        owner.recoverAutosave();
        checkSame(unpackedBytes(*doc.getPMap()), unpackedBytes(*owner.getPMap()), "the recovered map");
        check(owner.getPathName().empty(), "the recovered map has no name");
        owner.setOwnsAutosave(false);
    }
    check(!platform::fileExists(path.c_str()), "the owner takes the file away when it closes");
    {
        TMapDoc doc(path);
        doc.setOwnsAutosave(true);
        doc.OnOpenDocument(map_test::mapPath(name));
        doc.SetModifiedFlag(true);
        platform::sleep(5 * minute);
        TMapDoc::autosaveAll();
        check(platform::fileExists(path.c_str()), "the next map is saved too");
        doc.OnSaveDocument("saved.map");
        check(!platform::fileExists(path.c_str()), "a map that the player saved needs no recovery");
    }
    TMapDoc::setAutosaveInterval(0);
}

// The settings of an earlier run go first; they are read once.
void options()
{
    if (platform::fileExists("map-editor.toml"))
        platform::deleteFile("map-editor.toml");
    SOptions::load();
    check(SOptions::kZoom == eZoom100 && SOptions::kSpecialTileFrequency == SOptions::kDefaultSpecialTileFrequency,
          "the options before anything is saved");
    SOptions::setZoom(eZoom25);
    SOptions::setGrid(true);
    SOptions::setAutosaveMinutes(61);
    SOptions::setSpecialTileFrequency(9);
    SOptions::save();
    SOptions::setZoom(eZoom50);
    SOptions::setGrid(false);
    SOptions::load();
    check(SOptions::kZoom == eZoom25 && SOptions::kGrid && !SOptions::kPassability, "the saved options");
    check(SOptions::kAutosaveMinutes == 0
              && SOptions::kSpecialTileFrequency == SOptions::kDefaultSpecialTileFrequency,
          "options out of range return to their defaults");
}

class Progress : public type_progress_bar {
public:
    Progress() : type_progress_bar(1) {}
    void increment(i32 amount) override
    {
        m_done += amount;
        ++steps;
    }

    i32 steps = 0;
};

}

void map_test::document()
{
    // The edits need open ground in the top left corner.
    TMapDoc doc("autosave.map");
    for (const char* name : { "All for One.h3m", "Faeries.h3m", "Arrogance.h3m" }) {
        doc.OnOpenDocument(mapPath(name));
        editAndUndo(doc, name);
    }
    newMaps();
    files("Arrogance.h3m");
    autosave("Arrogance.h3m");
    options();
    std::printf("%zu edits undone and redone on three maps\n", std::size(kEdits));
}

// Random maps of each version and of three sizes, with and without an
// underground level.
void map_test::randomMaps()
{
    const type_map_water waters[] = { RMG_WATER_NONE, RMG_WATER_NORMAL, RMG_WATER_ISLANDS };
    TMapDoc doc("autosave.map");
    i32 made = 0;
    for (i32 version = GAME_VERSION_ROE; version < kNumGameVersions; ++version) {
        for (i32 size = 0; size < 3; ++size) {
            TMapDoc::TRandomMapParams params = {};
            params.m_humanPlayerCount = 1;
            params.m_computerPlayerCount = 1;
            params.m_waterContent = waters[size];
            params.m_monsterStrength = 0;
            const bool twoLayer = (version + size) % 2 != 0;
            doc.setNewMapParams(TMapDoc::TNewMapParams(
                EGameVersion(version), TGameMap::TSize(size), twoLayer,
                std::auto_ptr<TMapDoc::TRandomMapParams>(new TMapDoc::TRandomMapParams(params))));
            Progress progress;
            const std::string name = "random map " + std::to_string(version) + "/" + std::to_string(size);
            check(doc.OnNewDocument(&progress), name + " is made");
            check(progress.steps > 0 && doc.IsModified(), name + " moves the bar and is not saved yet");
            const TGameMap& map = *doc.getPMap();
            check(map.getVersion() == version && map.getWidth() == 36u * (size + 1) && map.isTwoLayer() == twoLayer
                      && map.getNumPlayableSlots() >= 2 && map.getNumTownsOnMap() >= 2,
                  name + " is as asked");
            const std::string bytes = unpackedBytes(map);
            check(bytes[4] != 0, name + " can be played");
            doc.OnSaveDocument("random.map");
            doc.OnOpenDocument("random.map");
            checkSame(bytes, unpackedBytes(*doc.getPMap()), name + " from its file");
            TMapValidationFunc validate(*doc.getPMap());
            validate();
            ++made;
        }
    }
    std::printf("%d random maps\n", made);
}
