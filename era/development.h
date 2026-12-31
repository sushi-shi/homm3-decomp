#ifndef HOMM3_ERA_DEVELOPMENT_H
#define HOMM3_ERA_DEVELOPMENT_H

// Private protocol between the game editor and its command parser. An
// EditDialog carries one input line or a category, never an answer history.
namespace Era { namespace Development {
enum Step { Information, Categories, Input, Proposal };
enum Page { Console = -1, Menu, Inspect, Heroes, Troops, SpellAndGear, Companions, Towns, Map, Combat };
// The other proposals use the game's ordinary EditOperation numbers.
enum Command { FillSlots = 100, Supplies, Puzzle, Victory, Defeat, Autoplay };
} }
#endif
