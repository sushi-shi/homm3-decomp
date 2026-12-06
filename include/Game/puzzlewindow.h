#ifndef HOMM3_PUZZLEWINDOW_H
#define HOMM3_PUZZLEWINDOW_H

#include <bitset>

#include "advmgr_popup.h"
// EKeyCodes: the handler accepts on KEYCODE_ESCAPE and KEYCODE_ENTER.
#include "inputmgr.h"
#include "struct.h"

struct type_point;

class Bitmap816;
class NewmapCell;
class TResourceDisplay;

// The remaining fields translate directly: one piece-count byte, the
// resource display pointer, 48 puzzle bitmaps, and the selected puzzle
// index.
class TPuzzleWindow : public CAdvPopup {
public:
    enum EOtherWidgetIDs {
        BACKGROUND_ID = 200,
        ROLLOVER_ID = 201
    };

    enum {
        ACCEPT_ID = 0x7802,
        ACCEPT_HELP_ID = 5,
        NWIDGETS = 5,
        // UpdatePuzzle's return domain: the count of pieces still down.
        // 48 = the full board (puzzlePieces' extent) - ViewPuzzle skips
        // the reveal fizzle when every piece is already removed.
        PUZZLE_PIECE_COUNT = 48
    };

    char numPieces;

    TPuzzleWindow(int puzzlenum);
    virtual ~TPuzzleWindow();
    int UpdatePuzzle(int full);
    virtual int WindowHandler(message& msg);

private:
    TResourceDisplay* puzzleResourceBar;
    Bitmap816* puzzlePieces[PUZZLE_PIECE_COUNT];
    int puzWhich;

    int convertID2HelpID(int id) const;
};

extern std::bitset<TPuzzleWindow::PUZZLE_PIECE_COUNT> puzzlePiecesRemoved;
extern short g_puzzlePieceOrder[][TPuzzleWindow::PUZZLE_PIECE_COUNT];
// Each town's row is 48 X words then 48 Y words. A plain short array, not a
// struct.
enum { PUZZLE_COORDINATE_X = 0, PUZZLE_COORDINATE_Y = 1 };
extern short g_puzzleCoordinates[9][2][TPuzzleWindow::PUZZLE_PIECE_COUNT];
extern const char* g_puzzleFilePrefixes[];
type_point AI_attempt_puzzle_guess(long player);

#endif
