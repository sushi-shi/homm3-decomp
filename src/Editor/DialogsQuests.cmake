# The map editor's dialogs of seer's huts and quest guards, their quests and
# rewards (docs/editors.md). They link the model and the dialog library and
# know no window. The browser comes last, as with the library.
if(HOMM3_PLATFORM STREQUAL "Web")
  return()
endif()

add_library(EditorDialogsQuests STATIC
  src/Editor/EditQuestDlg.cpp
  src/Editor/EditRewardDlg.cpp
  src/Editor/QuestGuardPropsDlg.cpp
  src/Editor/QuestLocationPropsDlg.cpp
  src/Editor/SeersHutPropsDlg.cpp)
homm3_game_cpp(EditorDialogsQuests)
target_link_libraries(EditorDialogsQuests PUBLIC EditorDialogsHeroes PRIVATE EditorModel ResourceManager)
include(tests/editor/dialogs_quests.cmake)
