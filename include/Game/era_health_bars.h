#ifndef HOMM3_ERA_HEALTH_BARS_H
#define HOMM3_ERA_HEALTH_BARS_H

class army;
class Bitmap16Bit;

namespace Era {

// The queue can report many messages for a held key. Only the edges need a full redraw.
void healthBarFocus(bool focused);
bool updateHealthKey(bool down);
void refreshHealthBars();

// The strip above the number of a stack: what its first creature has left. "x" and "y" are
// the place of the number box, which must be drawn afterwards.
void healthBar(const army& stack, int x, int y);

// A blow counts at once, but is seen later: the strip keeps the old value until then.
//
//   army::Damage | the attacker strikes | the wounded flinches | after the action
//   woundTaken   | old value            | woundSeen            | woundsSeen
void woundTaken(const army& stack, bool first, int lostBefore);
void woundSeen(const army& stack);
void woundsSeen();

// Where the strip is beside a number box "y" of so much height, "shift" pixels above it.
struct HealthStrip {
    int top;
    int height;     // may be 0
    HealthStrip(int y, int boxHeight, int shift);
};
enum { HEALTH_BAR_WIDTH = 28 };
// Both parts of the strip in a picture. "part" of its health, or "width" pixels, are left.
void drawHealth(Bitmap16Bit& picture, int left, int top, int height, int width, float part);

// The window with the settings of the strips.
void healthBarOptions();

}

#endif
