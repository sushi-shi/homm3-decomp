#ifndef HOMM3_ERA_RESTART_H
#define HOMM3_ERA_RESTART_H
namespace Era {
// Ends the game and starts it again (RestartCurrentProcess of era.dll). The player has agreed.
void restartGame();
// The last step of ShutDown, with the exit code. After restartGame() it starts the new game.
int startAgain();
}
#endif
