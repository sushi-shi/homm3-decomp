#ifndef HOMM3_GESTURES_H
#define HOMM3_GESTURES_H

#include "fixed_ints.h"

struct message;
struct tilePoint;

// The gestures of a touch screen, in builds that set HOMM3_CONSOLE_INPUT, as
// those for hosts other than Windows do. In the others nothing happens here.
#if HOMM3_CONSOLE_INPUT

// Lets the host hand over gestures (Platform/Gestures.h), or no longer.
void OfferGestures(bool offer);

// Carries out what the fingers did since the last call. Belongs in a loop
// that is about to fetch its next message. True when the gesture stands for
// a message, which msg then holds in place of the next one.
bool CarryOutGesture(message& msg);

// The adventure map's own ways to scroll, carried out there too. A step is
// so many squares in its direction.
//
// The pointer is at the map's edge; to be told again in every loop. False
// when the map ends in that direction.
bool ScrollMapAtEdge(const tilePoint& direction, i32 squares);
// A key was pressed or repeats: one step more.
void ScrollMapByKey(const tilePoint& direction, i32 squares);
// In builds with HOMM3_SMOOTH_MAP the maps scroll by the pixel, with these
// two, and settle on whole squares. Else they jump by squares, as in Complete.
inline bool ScrollsByPixel() { return HOMM3_SMOOTH_MAP; }
// With HOMM3_FREE_MAP_SCROLL too, they stay where they stop, also between two
// squares.
inline bool StaysBetweenSquares() { return HOMM3_FREE_MAP_SCROLL; }
// A stick or a finger scrolls now. The pointer at the edge does not, then.
bool ScrollsByHand();

// The pointer is where a finger was put last.
bool PointerIsFinger();
// Where the pointer is drawn while the mouse is elsewhere (Platform/Gestures.h);
// false when it is drawn at the mouse.
bool PointerDrawnApart(i32& x, i32& y);

#else

inline void OfferGestures(bool) {}
inline bool CarryOutGesture(message&) { return false; }
inline bool ScrollMapAtEdge(const tilePoint&, i32) { return false; }
inline void ScrollMapByKey(const tilePoint&, i32) {}
inline bool ScrollsByPixel() { return false; }
inline bool ScrollsByHand() { return false; }
inline bool PointerIsFinger() { return false; }
inline bool PointerDrawnApart(i32&, i32&) { return false; }

#endif

#endif
