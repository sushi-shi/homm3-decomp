#ifndef HOMM3_ERA_BATTLE_KEYS_H
#define HOMM3_ERA_BATTLE_KEYS_H
class combatManager;
struct message;
namespace Era {
// Thrown out of a battle that the player leaves for the window with the saved games.
struct LeaveGame {};

// The keys Q (the rest of the battle at once) and L (load a game). True if the message is used up.
bool battleKey(const combatManager& battle, const message& msg);
// The button for automatic combat, where a setting lets it do the same as Q.
bool finishAtOnce(const combatManager& battle);
// The battle is decided: the settings that Q has changed return.
void keepBattleSettings();
// A person whose hero may not cast by itself. This also counts for a quick battle.
bool castsNothing();

// The battle until its end. False if the player has left the game.
bool fightOut(combatManager& battle);
// The turns until the scenario is over or the player leaves it.
void playScenario();
}
#endif
