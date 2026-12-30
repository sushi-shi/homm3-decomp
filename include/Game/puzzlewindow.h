#ifndef HOMM3_PUZZLEWINDOW_H
#define HOMM3_PUZZLEWINDOW_H

#include <bitset>

#include "fixed_ints.h"
#include "advmgr_popup.h"
#include "inputmgr.h"
#include "struct.h"
#include "town_type.h"

struct type_point;

class Bitmap816;
class NewmapCell;
class TResourceDisplay;

class TPuzzleWindow : public CAdvPopup {
public:
    enum EOtherWidgetIDs {
        BACKGROUND_ID = 200,
        ROLLOVER_ID = 201
    };

    enum {
        ACCEPT_HELP_ID = 5,
        NWIDGETS = 5,
        // Height of the puzzle as a dialog over a larger map.
        DIALOG_HEIGHT = 582,
        // The Grail lies within two tiles of the puzzle centre on each axis.
        GRAIL_OFFSET_LIMIT = 2,
        // Skip the reveal animation if all 48 pieces are still covered.
        PUZZLE_PIECE_COUNT = 48
    };

    char numPieces;

    // Top-left corner of the puzzle on the screen.
    static i32 DialogX();
    static i32 DialogY();
    TPuzzleWindow(TTownType puzzlenum);
    virtual ~TPuzzleWindow();
    i32 UpdatePuzzle(i32 full);
    virtual i32 WindowHandler(message& msg);

private:
    TResourceDisplay* puzzleResourceBar;
    Bitmap816* puzzlePieces[PUZZLE_PIECE_COUNT];
    TTownType puzWhich;

    i32 convertID2HelpID(i32 id) const;
};

extern std::bitset<TPuzzleWindow::PUZZLE_PIECE_COUNT> puzzlePiecesRemoved;
extern i16 g_puzzlePieceOrder[][TPuzzleWindow::PUZZLE_PIECE_COUNT];
// Each town's puzzle has one row of x coordinates and one of y coordinates.
enum { PUZZLE_COORDINATE_X = 0, PUZZLE_COORDINATE_Y = 1 };
extern i16 g_puzzleCoordinates[][2][TPuzzleWindow::PUZZLE_PIECE_COUNT];
extern const char* g_puzzleFilePrefixes[];
type_point AI_attempt_puzzle_guess(i32 player);

#endif
