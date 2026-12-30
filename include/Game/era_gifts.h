#ifndef HOMM3_ERA_GIFTS_H
#define HOMM3_ERA_GIFTS_H
#include <string>
#include <vector>
class army;
namespace Era {
// What a rule gives to one stack for this battle beside its numbers and
// traits. A new battle begins without any.
void forgetGifts();

// A spell the stack casts by order, on top of what its kind can do. The
// number of its casts is that of the stack.
struct GivenSpell {
    int spell, rank, power;
    int effect;     // in place of the number in the spell table, 0 for the table
};
bool castsGiven(const army& stack, GivenSpell& cast);
void giveSpell(army& stack, const GivenSpell& cast);
// The spell while a cast is left, -1 without one.
int givenSpell(const army& stack);
bool canCastGiven(const army& stack, int hex);
void castGiven(army& stack, int hex);

// A small picture with an explanation above the text of the creature window.
// Its letter stands for it in that text when the pictures are not shown.
struct Badge {
    std::string sprite, hint, text, letter;
    int frame;
};
void giveBadge(army& stack, const Badge& badge);
// NULL without any.
const std::vector<Badge>* badgesOf(const army* stack);
}
#endif
