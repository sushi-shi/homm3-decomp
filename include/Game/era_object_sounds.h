#ifndef HOMM3_ERA_OBJECT_SOUNDS_H
#define HOMM3_ERA_OBJECT_SOUNDS_H

class NewmapCell;

namespace Era {
// The plugin assigns loop IDs once. A visit reads the current translation.
void loadObjectLoops();
int loopSoundCount();
const char* loopSoundName(int id);
// False leaves the standard choice in effect. An empty loop silences it.
bool loopSound(const NewmapCell* cell, int& id);
// NULL selects the game's visit sound. An empty string requests silence.
const char* visitSound(const NewmapCell* cell);
}
#endif
