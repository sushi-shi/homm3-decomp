#ifndef HOMM3_ERA_H
#define HOMM3_ERA_H

// Game-facing entry points. The Win32 DLL sees only the records in
// era/schema.py. All decisions about live game state remain on this side.
namespace Era {
void endScenario();
void beginScenario(bool loading);
void newGame();
bool allowTownless();
int maxHeroes();
int maxSkills();
int learningStone(int level);
enum SaveKey { EndTurn, ShortcutS, ShortcutF5 };
bool saveGame(SaveKey key);
}

#endif
