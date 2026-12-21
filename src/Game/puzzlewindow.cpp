#include "va.h"
#include "includes.h"

#include <bitset>
#include <stdio.h>
#include <stdlib.h>

#include "puzzlewindow.h"

#include "advmgr.h"
#include "advmgr_objects.h"
#include "bitmap816.h"
#include "border.h"
#include "button.h"
#include "exec.h"
#include "difficulty.h"
#include "game.h"
#include "global.h"
#include "kb.h"
#include "message.h"
#include "resourcedisplay.h"
#include "resourcemanager.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

DATA(0x00681880) const char* g_puzzleFilePrefixes[kNumTownTypes] = { "cas", "ram", "tow", "inf", "nec", "dun", "str", "for", "Ele" };
DATA(0x006818a4) short g_puzzleCoordinates[kNumTownTypes][2][TPuzzleWindow::PUZZLE_PIECE_COUNT] = {
    { { 8, 8, 8, 8, 8, 8, 17, 23, 71, 73, 102, 107, 107, 115, 127, 129, 153, 155, 158, 167, 186, 213, 215, 218, 236, 246, 267, 289, 299, 322, 347, 355, 356, 376, 383, 409, 409, 422, 423, 427, 437, 459, 487, 488, 518, 521, 525, 526 },
      { 8, 30, 102, 156, 202, 320, 8, 406, 301, 194, 332, 8, 31, 60, 329, 191, 347, 239, 429, 470, 127, 335, 191, 226, 147, 77, 384, 288, 8, 177, 67, 459, 397, 162, 255, 32, 111, 147, 466, 8, 238, 336, 8, 144, 145, 68, 234, 327 } },
    { { 8, 8, 8, 8, 8, 8, 62, 98, 99, 109, 116, 130, 135, 158, 161, 163, 165, 175, 179, 188, 191, 216, 256, 266, 278, 279, 293, 295, 311, 331, 340, 340, 345, 362, 364, 399, 401, 405, 422, 430, 431, 463, 470, 487, 500, 512, 517, 526 },
      { 8, 101, 195, 310, 378, 449, 8, 42, 201, 308, 461, 366, 8, 188, 309, 441, 126, 390, 188, 258, 24, 272, 443, 323, 45, 383, 196, 266, 8, 493, 8, 167, 108, 239, 385, 310, 130, 436, 127, 8, 106, 393, 270, 8, 481, 255, 48, 169 } },
    { { 8, 8, 8, 8, 27, 28, 28, 29, 29, 38, 60, 77, 92, 115, 119, 133, 164, 172, 193, 213, 229, 232, 294, 298, 298, 299, 299, 313, 321, 341, 351, 351, 356, 358, 377, 389, 408, 422, 437, 446, 446, 464, 478, 498, 500, 504, 538, 557 },
      { 8, 52, 243, 486, 391, 31, 89, 303, 336, 234, 77, 462, 245, 31, 323, 87, 370, 255, 8, 483, 95, 205, 380, 190, 260, 8, 89, 462, 261, 17, 121, 174, 371, 469, 289, 8, 45, 284, 159, 8, 211, 422, 29, 153, 108, 281, 418, 215 } },
    { { 8, 8, 8, 8, 8, 8, 17, 42, 51, 52, 81, 82, 92, 116, 142, 154, 165, 174, 174, 188, 195, 201, 205, 240, 241, 272, 277, 297, 298, 307, 318, 328, 349, 349, 371, 402, 408, 422, 454, 456, 461, 476, 489, 505, 516, 518, 533, 557 },
      { 8, 16, 95, 271, 308, 464, 164, 378, 471, 101, 260, 48, 143, 8, 360, 269, 55, 101, 492, 160, 388, 373, 282, 469, 8, 163, 255, 428, 281, 8, 17, 84, 142, 342, 405, 103, 40, 508, 215, 377, 170, 319, 412, 8, 67, 211, 305, 335 } },
    { { 8, 8, 8, 8, 9, 15, 16, 35, 56, 56, 58, 95, 109, 120, 125, 132, 140, 146, 149, 176, 201, 202, 211, 248, 251, 263, 294, 304, 319, 346, 357, 358, 363, 383, 383, 422, 423, 429, 430, 444, 453, 466, 470, 477, 538, 548, 560, 559 },
      { 8, 188, 329, 403, 8, 138, 8, 374, 82, 150, 281, 188, 344, 424, 256, 8, 92, 371, 42, 200, 291, 66, 482, 98, 227, 8, 373, 286, 173, 444, 8, 386, 38, 8, 119, 164, 249, 52, 101, 132, 239, 441, 300, 20, 249, 430, 140, 8 } },
    { { 8, 8, 8, 8, 31, 34, 58, 63, 64, 84, 95, 100, 114, 157, 166, 173, 178, 195, 205, 237, 239, 246, 248, 248, 254, 302, 324, 324, 329, 330, 340, 358, 375, 375, 393, 401, 402, 423, 437, 439, 450, 454, 472, 478, 481, 486, 537, 542 },
      { 8, 125, 353, 394, 101, 219, 171, 8, 90, 471, 117, 8, 258, 146, 288, 388, 36, 235, 502, 320, 8, 75, 396, 459, 152, 233, 8, 178, 342, 428, 8, 141, 8, 236, 439, 291, 103, 381, 8, 336, 131, 161, 267, 64, 456, 8, 197, 22 } },
    { { 8, 8, 8, 8, 13, 33, 33, 37, 40, 48, 50, 71, 102, 112, 124, 139, 141, 145, 150, 159, 192, 203, 219, 220, 223, 263, 280, 280, 304, 321, 327, 334, 363, 366, 381, 393, 428, 446, 447, 460, 464, 485, 489, 490, 530, 530, 559, 564 },
      { 8, 229, 405, 465, 8, 245, 277, 337, 15, 115, 178, 8, 35, 311, 156, 423, 224, 136, 452, 475, 68, 12, 349, 285, 96, 8, 166, 425, 314, 109, 146, 160, 26, 441, 297, 242, 275, 85, 424, 347, 53, 210, 8, 303, 8, 421, 87, 261 } },
    { { 8, 8, 8, 8, 8, 24, 33, 43, 48, 57, 72, 88, 91, 105, 117, 135, 176, 192, 201, 217, 222, 226, 240, 246, 249, 262, 263, 298, 310, 321, 324, 327, 332, 346, 354, 359, 382, 401, 429, 449, 452, 454, 463, 466, 487, 493, 518, 550 },
      { 8, 152, 306, 388, 434, 417, 232, 137, 440, 19, 8, 219, 26, 397, 345, 215, 168, 428, 326, 98, 398, 235, 8, 40, 208, 439, 134, 352, 99, 262, 404, 200, 20, 178, 8, 290, 399, 65, 160, 293, 94, 424, 397, 8, 163, 184, 304, 8 } },
    { { 8, 8, 8, 8, 16, 46, 49, 87, 94, 100, 102, 105, 108, 125, 135, 182, 183, 190, 193, 193, 202, 204, 229, 236, 243, 276, 279, 291, 292, 309, 311, 313, 318, 324, 328, 331, 350, 350, 408, 422, 429, 468, 482, 490, 505, 505, 508, 543 },
      { 8, 54, 227, 426, 48, 375, 249, 500, 55, 245, 354, 175, 14, 296, 8, 466, 200, 381, 40, 364, 124, 330, 293, 39, 335, 488, 202, 80, 115, 225, 158, 24, 8, 443, 253, 36, 330, 426, 191, 430, 246, 90, 13, 346, 113, 190, 8, 436 } }
};
DATA(0x00681f64) short g_puzzlePieceOrder[kNumTownTypes][TPuzzleWindow::PUZZLE_PIECE_COUNT] = {
    { 2, 7, 47, 39, 4, 19, 45, 11,
      10, 38, 46, 13, 5, 14, 36, 9,
      31, 44, 25, 8, 37, 28, 15, 40,
      3, 16, 32, 12, 18, 33, 20, 17,
      43, 24, 21, 34, 35, 6, 41, 30,
      1, 26, 42, 0, 27, 29, 23, 22 },
    { 10, 0, 43, 44, 3, 12, 47, 22,
      7, 30, 42, 11, 1, 28, 41, 15,
      2, 46, 29, 4, 6, 38, 5, 8,
      36, 25, 13, 31, 45, 16, 40, 33,
      17, 32, 9, 37, 39, 14, 34, 20,
      19, 35, 23, 24, 21, 18, 26, 27 },
    { 0, 42, 33, 11, 10, 35, 43, 46,
      2, 30, 22, 4, 1, 25, 44, 34,
      7, 39, 45, 3, 13, 40, 17, 41,
      5, 32, 8, 27, 12, 18, 37, 6,
      9, 26, 15, 47, 29, 38, 20, 19,
      31, 14, 16, 36, 28, 21, 23, 24 },
    { 5, 1, 27, 30, 18, 11, 44, 47,
      4, 2, 29, 37, 8, 9, 45, 23,
      21, 35, 28, 34, 20, 6, 33, 43,
      46, 3, 13, 31, 39, 14, 0, 36,
      38, 10, 17, 24, 42, 7, 16, 40,
      15, 41, 32, 12, 22, 26, 25, 19 },
    { 1, 29, 43, 25, 12, 36, 30, 6,
      10, 45, 38, 15, 13, 31, 37, 16,
      2, 22, 47, 0, 33, 46, 18, 3,
      41, 35, 8, 17, 40, 23, 5, 7,
      44, 34, 11, 26, 14, 42, 19, 9,
      39, 21, 32, 4, 20, 27, 28, 24 },
    { 1, 45, 18, 32, 3, 46, 11, 40,
      44, 26, 9, 47, 6, 38, 23, 41,
      20, 36, 5, 43, 29, 30, 10, 39,
      19, 31, 21, 22, 33, 13, 28, 0,
      2, 34, 4, 12, 37, 16, 15, 42,
      8, 14, 35, 7, 27, 17, 25, 24 },
    { 11, 37, 45, 2, 0, 32, 19, 4,
      25, 47, 3, 20, 46, 33, 1, 17,
      41, 18, 29, 27, 7, 42, 5, 40,
      9, 28, 10, 35, 22, 24, 38, 44,
      6, 43, 8, 15, 39, 21, 13, 34,
      12, 23, 36, 30, 14, 31, 16, 26 },
    { 10, 41, 34, 4, 46, 43, 25, 22,
      8, 37, 30, 23, 17, 32, 36, 15,
      20, 19, 28, 27, 16, 26, 33, 18,
      3, 40, 1, 39, 2, 47, 11, 45,
      13, 38, 0, 42, 5, 7, 44, 6,
      12, 35, 14, 9, 31, 21, 29, 24 },
    { 0, 32, 47, 7, 1, 14, 25, 3,
      18, 31, 33, 9, 27, 37, 46, 19,
      28, 43, 2, 4, 44, 15, 12, 45,
      40, 10, 23, 41, 36, 6, 42, 39,
      17, 11, 35, 5, 8, 30, 24, 13,
      34, 21, 16, 38, 22, 26, 29, 20 }
};

DC_ADDRESS(0x114f14, 0x2a)
MAC_ADDRESS(0x14723c, 0x40)
DC_LOC(103, 6)
static Bitmap816* get_puzzle_bitmap(long puzzle, long piece)
{
    char pieceName[40];
    sprintf(pieceName, "puz%s%02d.pcx", g_puzzleFilePrefixes[puzzle], piece);
    return ResourceManager::GetBitmap816(pieceName);
}

VA(0x0052c1e0, 0x388)
DC_ADDRESS(0x114f40, 0x328)
MAC_ADDRESS(0x14727c, 0x548)
OD_ADDRESS(0x5ef890, 0x3d0)
DC_LOC(115, 45)
TPuzzleWindow::TPuzzleWindow(int puzzlenum)
    : CAdvPopup(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0)
{
    x = 0;
    y = 0;
    width = SCREEN_WIDTH;
    height = SCREEN_HEIGHT;
    puzWhich = puzzlenum;

    Widgets.reserve(NWIDGETS);

    bitmapBorder* backgroundBorder =
        new bitmapBorder(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, BACKGROUND_ID,
                         "puzzle.pcx", widget::BITMAP_BORDER);
    backgroundBorder->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(backgroundBorder);

    Widgets.push_back(new bitmapBorder(607, 3, 190, 71, NO_WIDGET_ID,
                                       "puzzlogo.pcx", widget::BITMAP_BORDER));

    Widgets.push_back(new textWidget(
        607, 73, 190, 40,
        (*GameText)[GENERAL_TEXT_PUZZLE_WINDOW],
        "BigFont.fnt", font::HEADING, NO_WIDGET_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));

    Widgets.push_back(new bitmapBorder(
        669, 537, MAP_BUTTON_BOX_WIDTH, TALL_BUTTON_BOX_HEIGHT,
        NO_WIDGET_ID, "box66x32.pcx", widget::BITMAP_BORDER));

    button* accept = new button(
        670, 538, MAP_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, DIALOG_RETURN_OK,
        "iOkay32.def", button::eButtonNormal, button::eButtonSelected,
        false, KEYCODE_ENTER);
    accept->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(accept);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }

    gpSoundManager->StopAllSamples(STOP_MUSIC_TOO);

    for (int i = 0; i < TPuzzleWindow::PUZZLE_PIECE_COUNT; ++i) {
        puzzlePieces[i] = get_puzzle_bitmap(puzWhich, i);
    }

    puzzleResourceBar = new TResourceDisplay(this, false);
    DrawWindow(false);
}

VA_COMPGEN(0x0052c570, 0x21, SCALAR_DELETING_DTOR, TPuzzleWindow)

VA(0x0052c5a0, 0x96)
DC_ADDRESS(0x115268, 0xa2)
MAC_ADDRESS(0x1477c4, 0x10c)
OD_ADDRESS(0x5efe00, 0x115)
DC_LOC(162, 15)
TPuzzleWindow::~TPuzzleWindow()
{
    for (int i = 0; i < TPuzzleWindow::PUZZLE_PIECE_COUNT; ++i)
        ResourceManager::Dispose(puzzlePieces[i]);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;

    if (puzzleResourceBar) {
        delete puzzleResourceBar;
        puzzleResourceBar = NULL;
    }
}

// Dead in retail (never called; SoD 3.1 /Od 0x5eff60, unconfirmed in Complete):
// CAdvPopup handles the mouse-over help.
DC_ADDRESS(0x11530c, 0x1a)
OD_ADDRESS(0x5eff60, 0x44)
DC_LOC(179, 14)
int TPuzzleWindow::convertID2HelpID(int id) const
{
    if (id < 0)
        return -1;
    int helpID;
    switch (id) {
    case DIALOG_RETURN_OK: helpID = ACCEPT_HELP_ID; break;
    default: helpID = -1; break;
    }
    return helpID;
}

VA(0x0052c640, 0x78)
DC_ADDRESS(0x115328, 0x7e)
MAC_ADDRESS(0x1478d0, 0xfc)
DC_LOC(203, 43)
int TPuzzleWindow::WindowHandler(message& msg)
{
    // Dead in retail (never read; SoD 3.1 /Od 0x5effc0, confirmed in Complete):
    // The old mouse-over handler kept the last widget ID here.
    DATA(0x006822c4) static int lastIMHoverID = NO_WIDGET_ID;
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;
    bool exitFlag = false;

    PollSound();
    if (msg.id == MESSAGE_KEY_DOWN) {
        switch (msg.codeX) {
        case KEYCODE_ESCAPE:
        case KEYCODE_ENTER:
            exitFlag = true;
            msg.codeY = DIALOG_RETURN_OK;
        }
    } else if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            if (msg.codeY == DIALOG_RETURN_OK)
                exitFlag = true;
        }
    }

    if (exitFlag) {
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = msg.codeY;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

VA(0x0052c6c0, 0xAD)
DC_ADDRESS(0x1153a8, 0x11c)
MAC_ADDRESS(0x1479cc, 0xec)
DC_LOC(255, 18)
int TPuzzleWindow::UpdatePuzzle(int full)
{
    int piecesNotFound = 0;

    for (int i = 0; i < TPuzzleWindow::PUZZLE_PIECE_COUNT; ++i) {
        if (full || !puzzlePiecesRemoved[i]) {
            Bitmap816* bitmap = puzzlePieces[g_puzzlePieceOrder[puzWhich][i]];
            bitmap->Draw(0, 0, bitmap->GetWidth(), bitmap->GetHeight(),
                         gpWindowManager->screenBitmap,
                         g_puzzleCoordinates[puzWhich][PUZZLE_COORDINATE_X]
                                            [g_puzzlePieceOrder[puzWhich][i]],
                         g_puzzleCoordinates[puzWhich][PUZZLE_COORDINATE_Y]
                                            [g_puzzlePieceOrder[puzWhich][i]],
                         true);
            ++piecesNotFound;
        }
    }

    puzzleResourceBar->Update(true, false);
    return piecesNotFound;
}

struct type_AI_puzzle_tile {
    int object_type : 10;
    char object_x : 4;
    char object_y : 4;
    TTerrainType terrain : 5;
    TRiverType river : 4;
    TRoadType road : 4;
    char diggable : 1;
    char has_grail : 1;
    char visible : 1;

    type_AI_puzzle_tile();
    type_AI_puzzle_tile(NewmapCell* cell, type_point point);
    bool operator==(const type_AI_puzzle_tile& arg) const;
};
SIZE(type_AI_puzzle_tile, 0x10);

// The AI indexes the map by [x][y]. The visibility mask follows the
// bitmap, with consecutive tiles running along a row.
typedef type_AI_puzzle_tile TPuzzleMap[ADV_TILE_COLUMNS][ADV_TILE_ROWS];

DC_ADDRESS(0x1154c4, 0x74)
MAC_ADDRESS(0x147ab8, 0x70)
DC_LOC(279, 10)
type_AI_puzzle_tile::type_AI_puzzle_tile()
{
    object_type = 0;
    visible = 0;
    object_x = -1;
    object_y = -1;
    terrain = eTerrainNone;
    river = eRiverNone;
    road = eRoadNone;
    diggable = 1;
}

static type_point match_puzzle(long player, TPuzzleMap& puzzle_map);

VA(0x0052c770, 0x140)
DC_ADDRESS(0x115538, 0x184)
MAC_ADDRESS(0x147b28, 0x1e0)
OD_ADDRESS(0x5f0310, 0x215)
DC_LOC(294, 23)
type_AI_puzzle_tile::type_AI_puzzle_tile(NewmapCell* cell, type_point point)
{
    object_type = 0;
    visible = 1;
    object_x = -1;
    object_y = -1;

    terrain = cell->GroundSet;
    river = cell->RiverSet;
    road = cell->RoadSet;
    diggable = cell->is_diggable();

    has_grail = point.x == gpGame->ultimateX &&
                point.y == gpGame->ultimateY &&
                point.z == gpGame->ultimateZ;

    if (cell->object_type_index >= 0) {
        CObject& cell_object =
            gpGame->worldMap.Objects[cell->object_type_index];
        object_type = cell_object.get_type();
        object_x = cell_object.x - point.x;
        object_y = cell_object.y - point.y;
    }
}

// Compare only features the player can see on the map.
DC_ADDRESS(0x1156bc, 0xc0)
MAC_ADDRESS(0x147d08, 0x178)
DC_LOC(319, 8)
bool type_AI_puzzle_tile::operator==(
    const type_AI_puzzle_tile& arg) const
{
    return object_type == arg.object_type
        && object_x == arg.object_x
        && object_y == arg.object_y
        && terrain == arg.terrain
        && river == arg.river
        && road == arg.road
        && diggable == arg.diggable;
}

// Test the pixel at the center of each tile. An opaque pixel means the
// puzzle piece still hides that tile.
//
// Retail bug: The final pointer advances can go beyond the ends of the
// bitmap and visibility array. Neither pointer is read again.
VA(0x0052c8b0, 0xFC)
DC_ADDRESS(0x11577c, 0xbc)
MAC_ADDRESS(0x147e80, 0xf0)
DC_LOC(334, 63)
void Bitmap816::mark_puzzle(bool* visible, long dest_x, long dest_y)
{
    const int puzzleWidth = advManager::ADVENTURE_SCREEN_WIDTH;
    const int puzzleHeight = advManager::ADVENTURE_SCREEN_HEIGHT;
    const int tileMask = ADV_TILE_SIZE - 1;
    // Sample from the first tile center at or right of the piece's left
    // edge, then every 32 pixels; rows work the same way. A piece at
    // x = 8 tests its columns 8, 40 and 72:
    //
    //   x       0   16  32  48  64  80
    //   tiles   |---*---|---*---|---*---|   * tile center
    //   piece     +----------------------
    //   tested      ^       ^       ^
    //   column      8       40      72
    int offsetX = (puzzleWidth + ADV_TILE_SIZE / 2 - dest_x) & tileMask;
    int offsetY = (puzzleHeight + ADV_TILE_SIZE / 2 - dest_y) & tileMask;
    int width = Width - offsetX;
    int height = Height - offsetY;

    dest_x += offsetX;
    dest_y += offsetY;

    if (dest_x + width > puzzleWidth)
        width = puzzleWidth - dest_x;
    if (dest_y + height > puzzleHeight)
        height = puzzleHeight - dest_y;

    if (width <= 0 || height <= 0)
        return;

    dest_x /= ADV_TILE_SIZE;
    dest_y /= ADV_TILE_SIZE;
    unsigned char* source = map + offsetY * Pitch + offsetX;
    bool* destination = visible + dest_y * ADV_TILE_COLUMNS + dest_x;
    int x;
    int y;

    for (y = 0; y < height; y += ADV_TILE_SIZE) {
        bool* destinationBlock = destination;
        unsigned char* sourceBlock = source;

        for (x = 0; x < width; x += ADV_TILE_SIZE) {
            if (*sourceBlock)
                *destinationBlock = false;
            sourceBlock += ADV_TILE_SIZE;
            ++destinationBlock;
        }

        destination += ADV_TILE_COLUMNS;
        source += Pitch * ADV_TILE_SIZE;
    }
}

DC_ADDRESS(0x115838, 0x10a)
MAC_ADDRESS(0x147f70, 0x148)
DC_LOC(403, 32)
static bool mark_AI_puzzle(long player, bool* visible)
{
    TTownType puzzle = gpGame->get_alignment(player);
    int i;
    long x;
    long y;
    if (puzzle == eTownNeutral)
        puzzle = eTownCastle;
    if (gpGame->ultimateX < 0 || !gpGame->ultimateValid)
        return false;
    if (!gpGame->SetupPuzzlePieces(player, 0))
        return false;
    memset(visible, 1, ADV_TILE_ROWS * ADV_TILE_COLUMNS);
    for (i = 0; i < TPuzzleWindow::PUZZLE_PIECE_COUNT; ++i) {
        if (!puzzlePiecesRemoved[i]) {
            int piece = g_puzzlePieceOrder[puzzle][i];
            Bitmap816* bitmap = get_puzzle_bitmap(puzzle, piece);
            x = g_puzzleCoordinates[puzzle][PUZZLE_COORDINATE_X][piece]
                - ADVENTURE_VIEW_LEFT;
            y = g_puzzleCoordinates[puzzle][PUZZLE_COORDINATE_Y][piece]
                - ADVENTURE_VIEW_TOP;
            bitmap->mark_puzzle(visible, x, y);
            ResourceManager::Dispose(bitmap);
        }
    }
    return true;
}

DC_ADDRESS(0x115944, 0x12c)
MAC_ADDRESS(0x1480b8, 0x190)
DC_LOC(445, 18)
static void create_AI_puzzle_map(long player, bool* visible,
                            long puzzle_x, long puzzle_y,
                            TPuzzleMap& puzzle_map)
{
    int col;
    int row;
    type_point point;
    // Dead in retail (never read; SoD 3.1 /Od 0x5f10c0, unconfirmed in Complete):
    // The player's bit is computed again in check_match.
    long playerMask = 1 << player;
    point.z = gpGame->ultimateZ;

    for (row = 0; row < ADV_TILE_ROWS; ++row) {
        point.y = row + puzzle_y;
        for (col = 0; col < ADV_TILE_COLUMNS; ++col) {
            point.x = col + puzzle_x;
            if (!point.is_valid() || !visible[row * ADV_TILE_COLUMNS + col])
                continue;
            puzzle_map[col][row] =
                type_AI_puzzle_tile(gpGame->get_cell(point), point);
        }
    }
}

// Count explored tiles matching the visible part of the puzzle. A single
// mismatch rules out this location.
DC_ADDRESS(0x115a70, 0x176)
MAC_ADDRESS(0x148248, 0x240)
DC_LOC(472, 39)
static long check_match(long player, long first_x, long first_y,
                        type_point origin,
                        TPuzzleMap& puzzle_map)
{
    long x;
    long y;
    type_point point;
    long playerMask = 1 << player;
    NewmapCell* cell;
    long matches = 0;

    origin.x -= first_x;
    origin.y -= first_y;
    point.z = origin.z;
    // Dead in retail (redundant; SoD 3.1 /Od 0x5f17f0, unconfirmed in Complete):
    // The loop sets y again.
    y = first_y;
    for (y = first_y; y < ADV_TILE_ROWS; ++y) {
        point.y = origin.y + y;
        for (x = 0; x < ADV_TILE_COLUMNS; ++x) {
            point.x = origin.x + x;
            if (!point.is_valid())
                continue;
            if (!puzzle_map[x][y].visible)
                continue;
            if (!(GetMapExtra(point.x, point.y, point.z) & playerMask))
                continue;
            cell = gpGame->get_cell(point);
            if (type_AI_puzzle_tile(cell, point) == puzzle_map[x][y]) {
                ++matches;
                continue;
            }
            return 0;
        }
    }
    return matches;
}

// Use the first uncovered tile as the anchor. Limit the search to
// placements where the entire visible part fits on the map.
VA(0x0052cf10, 0x5B4)
DC_ADDRESS(0x115be8, 0x37c)
MAC_ADDRESS(0x148488, 0x574)
DC_LOC(520, 87)
static type_point match_puzzle(long player, TPuzzleMap& puzzle_map)
{
    long x;
    long y;
    int firstX;
    int firstY;
    // Dead in retail (never read; SoD 3.1 /Od 0x5f1240, unconfirmed in Complete):
    // Only the coordinates of the first tile are needed.
    type_AI_puzzle_tile first;
    bool found = false;
    type_point result(-1, -1, -1);  // No match for the puzzle center yet.
    RECT extents;
    extents.left = ADV_TILE_COLUMNS;
    extents.right = 0;
    extents.top = ADV_TILE_ROWS;
    extents.bottom = 0;

    for (x = 0; x < ADV_TILE_COLUMNS; ++x) {
        for (y = 0; y < ADV_TILE_ROWS; ++y) {
            if (!puzzle_map[x][y].visible)
                continue;
            if (!found) {
                first = puzzle_map[x][y];
                firstX = x;
                firstY = y;
                found = true;
            }
            extents.left = min(extents.left, x);
            extents.right = max(extents.right, x + 1);
            extents.top = min(extents.top, y);
            extents.bottom = max(extents.bottom, y + 1);
        }
    }

    if (!found)
        return result;

    type_point point;
    // Dead in retail (never read; SoD 3.1 /Od 0x5f1240, unconfirmed in Complete):
    // check_match computes its own player mask.
    long playerMask = 1 << player;
    RECT rect;
    int count;
    int ties = 0;
    int best = 0;

    rect.left = firstX - ADV_TILE_COLUMNS / 2;
    rect.left = max(rect.left, firstX - extents.left);
    rect.left = max(rect.left, 0);
    rect.right = firstX + MAP_WIDTH - ADV_TILE_COLUMNS / 2;
    rect.right = min(rect.right,
                     firstX - extents.right + MAP_WIDTH);
    rect.right = min(rect.right, MAP_WIDTH);
    rect.top = firstY - ADV_TILE_ROWS / 2;
    rect.top = max(rect.top, firstY - extents.top);
    rect.top = max(rect.top, 0);
    rect.bottom = firstY + MAP_HEIGHT - ADV_TILE_ROWS / 2;
    // Retail bug: This vertical bound uses the map width. The game's
    // square maps make the two dimensions equal.
    rect.bottom = min(rect.bottom,
                      firstY - extents.bottom + MAP_WIDTH);
    rect.bottom = min(rect.bottom, MAP_HEIGHT);

    for (point.z = 0; point.z < gpGame->GetNumMapLevels(); ++point.z) {
        for (point.y = rect.top; point.y < rect.bottom; ++point.y) {
            for (point.x = rect.left; point.x < rect.right; ++point.x) {
                count = check_match(player, firstX, firstY, point, puzzle_map);
                if (count == 0 || count < best)
                    continue;
                // Dead in retail (redundant; SoD 3.1 /Od 0x5f1240, confirmed in Complete):
                // The preceding test already requires count >= best.
                if (count * 2 < best)
                    continue;
                // An improvement counts as a tie too. Only a match more
                // than twice as large as the previous best resets ties.
                //
                //    matching tiles   4   6  12       4   6  13
                //    ties             1   2   3       1   2   1
                //                      no guess           guess
                ++ties;
                if (count > best) {
                    if (count > best * 2)
                        ties = 1;
                    best = count;
                    result.x = point.x - firstX + ADV_TILE_COLUMNS / 2;
                    result.y = point.y - firstY + ADV_TILE_ROWS / 2;
                    result.z = point.z;
                }
            }
        }
    }

    if (ties > 2)
        return NO_MAP_LOCATION;
    return result;
}

// Check the five-by-five square around the estimated center. If the Grail
// is still hidden, try the nearest covered tile that can be dug.
VA(0x0052c9b0, 0x55B)
DC_ADDRESS(0x115f64, 0x3e4)
MAC_ADDRESS(0x1489fc, 0x428)
DC_LOC(614, 61)
type_point AI_attempt_puzzle_guess(long player)
{
    // At the easiest difficulty, even a complete puzzle falls short.
    DATA(0x006822c8) static double minimum_percentage[GAME_DIFFICULTY_COUNT] = {
        1.1, 0.5, 0.25, 0.0, 0.0
    };
    bool visible[ADV_TILE_ROWS * ADV_TILE_COLUMNS];
    int found = gpGame->SetupPuzzlePieces(player, 1);
    double percentage_removed =
        found / static_cast<double>(TPuzzleWindow::PUZZLE_PIECE_COUNT);
    if (minimum_percentage[gpGame->sSetup.difficulty] > percentage_removed
            || !mark_AI_puzzle(player, visible))
        return NO_MAP_LOCATION;

    type_point origin = gpGame->get_puzzle_origin();
    type_point center_mark;
    TPuzzleMap puzzle_map;

    create_AI_puzzle_map(player, visible, origin.x, origin.y, puzzle_map);

    center_mark = match_puzzle(player, puzzle_map);
    if (center_mark.x < 0)
        return center_mark;

    type_point guess;
    int best = 0x7fff;
    int distance;
    type_point result(-1, -1, -1);  // No candidate dig site yet.
    type_point puzzle_point;
    guess.z = center_mark.z;
    for (guess.x = center_mark.x - TPuzzleWindow::GRAIL_OFFSET_LIMIT;
         guess.x <= center_mark.x + TPuzzleWindow::GRAIL_OFFSET_LIMIT; ++guess.x) {
        for (guess.y = center_mark.y - TPuzzleWindow::GRAIL_OFFSET_LIMIT;
             guess.y <= center_mark.y + TPuzzleWindow::GRAIL_OFFSET_LIMIT; ++guess.y) {
            if (guess.is_valid() && gpGame->get_cell(guess)->is_diggable()) {
                puzzle_point.x = guess.x - center_mark.x + ADV_TILE_COLUMNS / 2;
                puzzle_point.y = guess.y - center_mark.y + ADV_TILE_ROWS / 2;
                if (puzzle_map[puzzle_point.x][puzzle_point.y].terrain >= 0) {
                    if (puzzle_map[puzzle_point.x][puzzle_point.y].has_grail)
                        return guess;
                    continue;
                }
                distance = abs(center_mark.x - guess.x) + abs(center_mark.y - guess.y);
                if (result.x < 0 || distance < best) {
                    result = guess;
                    best = distance;
                }
            }
        }
    }

    return result;
}

VA_COMPGEN(0x005067e0, 0x34, BITSET_TEST, Bitset48)
