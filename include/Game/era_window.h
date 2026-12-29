#ifndef HOMM3_ERA_WINDOW_H
#define HOMM3_ERA_WINDOW_H
#include <string.h>
#include <string>

#include "fixed_ints.h"

class TDialogBox;
class heroWindow;
class widget;
struct TNormalDialogInfo;
struct message;

namespace Era {
struct Box;
struct BoxResult;
struct Window;
struct WindowResult;

// What a script window keeps while it is open and returns when it closes.
struct WindowState {
    enum { Values = 96 };
    int player;   // whose window it is, -1 for nobody
    int subject;  // the hero, town or stack it is about, as the window defines it
    std::string name;   // and its name
    int values[Values];
    bool popup;   // stays as long as the right button is down
    WindowState() : player(-1), subject(-1), popup(false) { memset(values, 0, sizeof(values)); }
};

// A template can reuse an item number for two different controls.
int templateItemId(int window,char kind,int item,const char* resource);

// Answers a window in place of the scripts, for windows that show what only the
// game knows.
class WindowDriver {
public:
    enum { Frame = 30000 };   // the item that is the background
    heroWindow* window;
    WindowDriver() : window(0) {}
    virtual ~WindowDriver() {}
    virtual void answer(const Window& e, WindowResult& r) = 0;
};
// The answers: one change of an item, a text on it, a text with the same hint,
// drawn and clickable or neither.
void change(WindowResult& r, int op, int item, int value, const char* text = "");
void setText(WindowResult& r, int item, const char* text);
void setHint(WindowResult& r, int item, const char* text);
void setFrame(WindowResult& r, int item, int frame);
void setVisible(WindowResult& r, int item, bool shown);
void setPlace(WindowResult& r, int item, int x, int y, int w, int h);
void setSpot(WindowResult& r, int item, int x, int y);
void setSprite(WindowResult& r, int item, const char* name, int frame);
void enableItem(WindowResult& r, int item, bool on);
// The colour of the frame.
void setOwner(WindowResult& r, int player);

// Opens the window of a script by its place in the windowKind list of
// era/schema.py. True when the player left it with OK.
bool showWindow(int kind, WindowState& state, WindowDriver* driver = 0);
// A window that only shows texts, in the items from "first" on, and closes with OK
// or as a popup with the right button.
bool showTexts(int kind, const char* const* texts, int first, int count, bool popup = false);
// Whether its template is there. A missing one is written to the log.
bool haveWindow(int kind);

// The windows ERM opens with IF, with the size and the keys of the original:
//   message, question, popup       the game's box with up to eight pictures
//   choose, chooseOrCancel         the player marks one of the pictures
//   radio, check                   up to twelve rows with a mark
//   line, number                   a line of text
int showBox(const Box& box, BoxResult& result);
int showBox(const Box& box);
// The part of them with rows. The native test puts its own answers there.
void rowsBox(const Box& box, BoxResult& result);
// Starts a box of one kind without pictures and rows.
void beginBox(Box& box, int kind, const char* text);
void boxPicture(Box& box, int kind, int number);
// A text beside the mouse with one picture of the game, as long as the button is down.
void showPopup(const char* text, int kind, int number);
void showPopup(const char* text);
// The same in the middle of the screen with a frame of a .def above the text.
void showFrame(const char* def, int frame, const std::string& text);
// One of the rows, counted from zero.
int askRadio(const char* caption, const char* const* rows, int count, int start);
// A text and a title above a line to write in, IF:D and IF:E with "line". True
// after OK. "line" holds what was typed after Cancel too, as in the original.
bool askText(const char* text, const char* title, char* line, int capacity, bool cancel = true);
// WOG_SetupMultiPlayerDlg of WoG: the flags of the living players but "me" and,
// with a name for it, the grey one first. Returns the player, -1 for the grey
// flag and "me" after Cancel.
enum { EnemyFlags = -1, AllFlags, FriendlyFlags };
int askPlayer(const char* text, int me, int which = AllFlags);
// The flags of these colors, after a neutral one if it has a name. The color,
// -1 for the neutral flag and -2 after Cancel.
int askFlag(const char* text, const int* colors, int count, const char* neutral);

// The amount of a resource as the original writes it: 9999, 12 345, 1.23M.
std::string amountText(int amount);

// A picture of the game or a mod for a window of the game. NULL without it, which
// is written to the log.
widget* newPicture(int x, int y, int w, int h, int id, const char* name);

// The University and Mixed Neutrals use the current mouse position.
void placeAtMouse(int width, int height, int& x, int& y);
// GEM pins camp, guard and market windows to the original right click.
void placeObjectPreview(int kind, int width, int height, int& x, int& y);

// Other names below the creatures, artifacts and flags of the next box, and other texts
// for a right click on them, unless they are empty. The original writes them
// into the tables of the game as long as its box is open.
class PictureWords {
public:
    PictureWords();
    ~PictureWords();
    void add(int kind, int number, const char* name, const char* text = "");
};
const char* pictureName(int kind, int number, const char* name);
const char* pictureText(int kind, int number, const char* text);

// The colour tags of ERA in a text, {~Gold}...{~}, as font.cpp draws them.
std::string colorTags(const char* text);

// Names of the game inside a text of a script: \vc12\f is the creature 12.
std::string expandNames(const char* text);

// Steps of the mouse wheel since the last call, positive away from the player.
void turnWheel(int delta);
int takeWheel();

// Both ordinary and scripted choices take the same keys. Each open
// dialog keeps its own picture count and double-click time.
struct PictureBox {
    int count;
    TDialogBox* window;
    u32 clicked;
    int keyChoice(int at, int key) const;
};
PictureBox* enterPictures(PictureBox& box, int type, int& chosen);
void leavePictures(PictureBox* previous);
int pictureInput(message& msg, int& chosen);

// Popups with text and up to three pictures use the last button or
// widget event sent to a window.
void rememberDialogMouse(const message& msg);
void placePopup(TNormalDialogInfo& popup);
}
#endif
