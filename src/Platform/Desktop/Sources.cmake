# What Linux and the Mac have in common.
# The adapter over SDL2 has no gamepads.
if(HOMM3_SDL2)
  set(HOMM3_GAMEPAD_SOURCES Desktop/NoGamepad.cpp)
else()
  set(HOMM3_GAMEPAD_SOURCES Desktop/Gamepad.cpp Hosted/Controls.cpp)
endif()
set(HOMM3_DESKTOP_SOURCES
  Desktop/Crash.cpp
  Desktop/Flow.cpp
  ${HOMM3_GAMEPAD_SOURCES}
  Desktop/InstalledGame.cpp
  Desktop/ReadAhead.cpp
  Desktop/System.cpp
  Desktop/Writer.cpp)
