// Pictures of the port's screen buffer, at the same moments and with the same
// names as original/pictures.h takes them. Part of oracle.cpp.
//
// With "pictures NAME 1" every window is really drawn, and photographed when
// it is open and after each click. The game draws into a picture in memory,
// which has no mouse pointer: that is put on the way to the display. What the
// clock moves stands still at its first frame.

static char g_pictureName[200];         // the files: "map-1x1.03.raw"
static int g_pictureCount;
static int g_showsWindows;
static bool g_showsDialog;              // the dialog that onDialogInfo() has recorded is being shown

// Windows of the right button open where the pointer is. "pointer X Y" moves it.
static void movePointer(int x, int y)
{
    POINT at = {x, y};
    if (hwndApp)
        ClientToScreen(hwndApp, &at);
    SetCursorPos(at.x, at.y);
}

static void namePictures(const char* text)
{
    if (sscanf(text, "%199s %d", g_pictureName, &g_showsWindows) != 2)
        fail("cannot use pictures %s", text);
    g_pictureCount = 0;
    movePointer(0, 0);
    ColorCyclingEnabled = false;        // water and lava
}

// 800 x 600 pixels of 16 bits, without the space behind each row.
static void takePicture(const char* format, ...)
{
    if (!*g_pictureName)
        return;
    char what[300], path[600];
    va_list list;
    va_start(list, format);
    _vsnprintf(what, sizeof(what) - 1, format, list);
    va_end(list);
    what[sizeof(what) - 1] = 0;
    const Bitmap16Bit* picture = gpWindowManager->screenBitmap;
    if (!picture || picture->GetWidth() != SCREEN_WIDTH || picture->GetHeight() != SCREEN_HEIGHT)
        fail("no screen of 800 x 600");
    sprintf(path, HERE "%s.%03d.raw", g_pictureName, ++g_pictureCount);
    FILE* out = fopen(path, "wb");
    if (!out)
        fail("cannot write %s", path);
    for (int row = 0; row < SCREEN_HEIGHT; ++row)
        fwrite((const char*)const_cast<Bitmap16Bit*>(picture)->GetMap() + row * picture->GetPitch(), 2, SCREEN_WIDTH, out);
    fclose(out);
    record("picture\t%d\t%s", g_pictureCount, what);
}

static void standStill()
{
    gpAdvManager->animCtr = 0;
    gpAdvManager->animCtrPaused = true;
    std::vector<CObject>& objects = gpGame->worldMap.Objects;
    for (unsigned i = 0; i < objects.size(); ++i)
        objects[i].frameOffset = 0;     // a random number for each
}

// CompleteDraw covers the initial screen and subsequent map-only
// redraws. WoGification can give replacement objects a new starting
// frame even while animation is paused.
static unsigned g_adventureRedrawAt;
static unsigned char g_adventureRedraw[5];
struct AdventureDraw {
    void redraw(int x, int y, int z, bool force, bool bottom)
    {
        advManager* manager = (advManager*)this;
        if (manager == gpAdvManager && gpGame)
            standStill();
        Original original(g_adventureRedrawAt, g_adventureRedraw);
        manager->CompleteDraw(x, y, z, force, bottom);
    }
};

// The adventure screen with all its parts.
static void redrawMap()
{
    standStill();
    gpAdvManager->RedrawAdvScreen(true, false);
}

// combatManager::CycleCombatScreen() moves whoever stands and waits.
static void __fastcall onCycle(void*)
{
}

static void takeBattle()
{
    gpCombatManager->DrawFrame(true, false, false, 0, true, false);
    takePicture("battle");
}

// The middle of the map's window, nine columns and eight rows from its corner.
static void lookAt(const type_point& at)
{
    gpAdvManager->map_origin = type_point(at.x - 9, at.y - 8, at.z);
}

// DoNormalDialog(), whose start holds the jump to onDialogInfo(): what was
// there before the jump, then the rest.
static unsigned g_dialogRest;

static __declspec(naked) void dialogStart()
{
    __asm {
        push ebp
        mov ebp, esp
        push -1
        jmp g_dialogRest
    }
}

// Era::chooseDetails().
static unsigned g_chooseAt;
static unsigned char g_choose[5];
