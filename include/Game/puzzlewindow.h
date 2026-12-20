#ifndef HOMM3_PUZZLEWINDOW_H
#define HOMM3_PUZZLEWINDOW_H

#include <bitset>

#include "advmgr_popup.h"
#include "inputmgr.h"
#include "struct.h"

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
        // The Grail lies within two tiles of the puzzle centre on each axis.
        GRAIL_OFFSET_LIMIT = 2,
        // Skip the reveal animation if all 48 pieces are still covered.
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
SIZE(TPuzzleWindow, 0x12c);

extern std::bitset<TPuzzleWindow::PUZZLE_PIECE_COUNT> puzzlePiecesRemoved;
extern short g_puzzlePieceOrder[][TPuzzleWindow::PUZZLE_PIECE_COUNT];
// Each town's puzzle has one row of x coordinates and one of y coordinates.
enum { PUZZLE_COORDINATE_X = 0, PUZZLE_COORDINATE_Y = 1 };
extern short g_puzzleCoordinates[][2][TPuzzleWindow::PUZZLE_PIECE_COUNT];
extern const char* g_puzzleFilePrefixes[];
type_point AI_attempt_puzzle_guess(long player);

#endif  /* HOMM3_PUZZLEWINDOW_H */
