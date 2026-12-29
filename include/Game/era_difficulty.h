#ifndef ERA_DIFFICULTY_H
#define ERA_DIFFICULTY_H
namespace Era {
struct Challenge;
void challenge(Challenge& options);
// Dimension Door has no effect while a computer player moves, if the rules
// say so.
void doorsFor(int player);
void restoreDimensionDoor();
}
#endif
