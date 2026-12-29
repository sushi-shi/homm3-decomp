#ifndef HOMM3_ERA_MAP_DRAG_H
#define HOMM3_ERA_MAP_DRAG_H
struct message;
class heroWindow;

// "Smooth Map Scrolling" of ERA_SystemOptionsExtension (scroll::MapScroller): while the right
// button is held the map follows the mouse, point by point. It stays between two squares
// until a hero or a town is shown.
//
//   map_origin      scrollX  -31..31
//       |<------------->|
//   +---+---+---+---+---+
//   |   |   |   |   |      the squares are drawn that far to the right and down
namespace Era {
// Position along either axis after a drag. A positive offset moves the map right or down.
struct ScrollOffset {
    int tile, pixels;

    ScrollOffset(int start, int offset, int center, int side);
};

bool draggedFar(int dx, int dy);
int dragButton(bool swapped);
void cancelMapDrag();
// Changing the option cancels the gesture. Turning it off aligns the view with the grid.
void mapScrollingChanged();
// Before the map gets a message of its own.
void dragMap(const message& msg);
bool draggingMap();
void updateDragScreen();
// The mouse moves over the map. "true" if the map moves and nothing is under the mouse.
bool dragOver(int x, int y);
// The square of the map view under the mouse, -1 for one that shows only its right or lower part.
int hoverColumn(int x);
int hoverRow(int y);
// Map coordinates inside the spell overlay, before applying the view origin.
bool aimMapSpell(int x, int y, bool boat);

// A window for the right button: its opening, a move of the mouse, its end. "true" if the
// mouse has gone far enough to close it and to drag the map.
void dragViewOpens(heroWindow* view);
bool dragView(const message& msg);
void dragViewCloses(heroWindow* view);
void dragWindowOpens(heroWindow* window);

// A hero or a town comes to the middle.
void straightenMap();
// The pointer stays where the button went down.
void holdPointer(int& x, int& y);
}
#endif
