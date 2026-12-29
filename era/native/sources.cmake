target_sources(EraLuau PRIVATE
  native/book.cpp
  native/messages.cpp
  native/scenario.cpp
  native/definitions.cpp
  native/calendar.cpp
  native/travel.cpp
  native/workforce.cpp
  native/ranks.cpp
  native/essentials.cpp
  native/generation.cpp
  native/heroes.cpp
  native/beasts.cpp
  native/factions.cpp
  native/world.cpp
  native/ai.cpp
  native/towns.cpp
  native/guards.cpp
  native/adventure.cpp
  native/landmarks.cpp
  native/quests.cpp
  native/companions.cpp
  native/treasures.cpp
  native/machines.cpp
  native/magic.cpp
  native/missions.cpp
  native/controls.cpp
  native/gem.cpp
  native/classes.cpp
  native/development.cpp
)

# Only these services include game headers, which use the game include root.
set_property(SOURCE native/classes.cpp native/essentials.cpp native/heroes.cpp native/travel.cpp
  APPEND PROPERTY INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/../include")
