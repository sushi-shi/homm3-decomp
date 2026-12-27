# The map editor's model: the map, its objects, texts, rules, undo, painting
# and files, without a window (docs/editors.md). The names are the original
# editor's, with the classes of its windows and dialogs left out. The game's
# tables and the random map generator are the game's own objects.
add_library(EditorModel STATIC)
homm3_game_cpp(EditorModel)
target_sources(EditorModel PRIVATE
  src/Editor/Army.cpp
  src/Editor/BlackBox.cpp
  src/Editor/Colors.cpp
  src/Editor/EditorData.cpp
  src/Editor/Event.cpp
  src/Editor/FormattedStdString.cpp
  src/Editor/GameMap.cpp
  src/Editor/GameMapHeader.cpp
  src/Editor/GameMapMask.cpp
  src/Editor/GameObject.cpp
  src/Editor/GameResource.cpp
  src/Editor/Generator.cpp
  src/Editor/GUIGameObject.cpp
  src/Editor/Hero.cpp
  src/Editor/LinkableObject.cpp
  src/Editor/MapDoc.cpp
  src/Editor/MapEditorText.cpp
  src/Editor/MapFile.cpp
  src/Editor/MapFileVersion.cpp
  src/Editor/MapObjectName.cpp
  src/Editor/MapValidation.cpp
  src/Editor/Monster.cpp
  src/Editor/ObjectSpecializations.cpp
  src/Editor/ObjectSprites.cpp
  src/Editor/ObjectTypeTable.cpp
  src/Editor/Options.cpp
  src/Editor/Player.cpp
  src/Editor/PlayerInfo.cpp
  src/Editor/PrimarySkillTraits.cpp
  src/Editor/Quest.cpp
  src/Editor/QuestGuard.cpp
  src/Editor/QuestLocation.cpp
  src/Editor/RandomCreatureTraits.cpp
  src/Editor/ResourceQuantities.cpp
  src/Editor/Rumor.cpp
  src/Editor/SeersHut.cpp
  src/Editor/SkillMasteryTraits.cpp
  src/Editor/StringUtil.cpp
  src/Editor/T16bppBitmap.cpp
  src/Editor/T16bppPalette.cpp
  src/Editor/TeamInfo.cpp
  src/Editor/Tile.cpp
  src/Editor/TilePoint.cpp
  src/Editor/TimedEvent.cpp
  src/Editor/Town.cpp
  src/Editor/TownTypeTraits.cpp
  src/Editor/VictoryCondition.cpp
  src/Editor/WholeFile.cpp
  src/Editor/WorldDirections.cpp
  $<TARGET_OBJECTS:GameRules>
  $<TARGET_OBJECTS:GameTables>)
target_link_libraries(EditorModel PRIVATE ResourceManager zlib)
include(tests/editor/map.cmake)
