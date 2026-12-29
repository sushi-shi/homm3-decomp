target_sources(EraLuau PRIVATE
  native/book.cpp
  native/definitions.cpp
  native/development.cpp
  native/messages.cpp

  native/adventure/exploration.cpp
  native/adventure/landmarks.cpp
  native/adventure/missions.cpp
  native/adventure/quests.cpp
  native/adventure/travel.cpp

  native/battle/beasts.cpp
  native/battle/machines.cpp
  native/battle/ranks.cpp

  native/economy/calendar.cpp
  native/economy/towns.cpp
  native/economy/workforce.cpp

  native/heroes/classes.cpp
  native/heroes/companions.cpp
  native/heroes/skills.cpp
  native/heroes/magic.cpp
  native/heroes/treasures.cpp

  native/scenario/controls.cpp
  native/scenario/essentials.cpp
  native/scenario/gem.cpp
  native/scenario/options.cpp

  native/world/ai.cpp
  native/world/factions.cpp
  native/world/generation.cpp
  native/world/guards.cpp
  native/world/map.cpp
)
# Only services that use shared game types need the game include root.
set_property(SOURCE native/heroes/classes.cpp native/scenario/essentials.cpp
  native/heroes/skills.cpp native/adventure/travel.cpp
  APPEND PROPERTY INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/../include")
