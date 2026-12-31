#ifndef HOMM3_ERA_BATTLE_KEYS_H
#define HOMM3_ERA_BATTLE_KEYS_H
class combatManager;
struct message;
namespace Era {
// The keys Q (the rest of the battle at once) and L (load a game), where the HD edition does
// not have them (combatManager::HandleWindowKeys). True if the message is used up.
bool battleKey(combatManager& battle, const message& msg);
// The button for automatic combat, where a setting lets it do the same as Q.
bool finishAtOnce(combatManager& battle);
// The battle is decided: the settings that Q has changed return.
void keepBattleSettings();
// A person whose hero may not cast by itself. This also counts for a quick battle.
bool castsNothing();

// The battle until its end. False if the player has left the game.
bool fightOut(combatManager& battle);
// The turns until the scenario is over or the player leaves it, also from
// within a battle (TLeaveGame).
void playScenario();
}
#endif
