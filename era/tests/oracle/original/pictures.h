/* Pictures of the game's own screen buffer. Part of oracle.c, compiled only
 * into the plugin of files that ask for pictures (-DPICTURES), so the plugin
 * of all others stays the same, byte for byte.
 *
 * With "pictures windows" every window is really shown, by the game's own
 * loop, and photographed when it is open and after each click. The game draws
 * into a picture in memory, which has no mouse pointer: that is put on the way
 * to the display. What the clock moves stands still at its first frame.
 */
#ifndef PICTURES
#define SHOWS_WINDOWS 0
#define takePicture(...) ((void)0)
#define takeBattle() ((void)0)
#else
#define SHOWS_WINDOWS showsWindows

static char pictureName[200];           /* the files: "map-1x1.03.raw" */
static int pictureCount, showsWindows;
static char startPictures[200];         /* the same from settings.txt, for the menus and the start */
static int point(int x, int y, int z);

/* Windows of the right button open where the pointer is. "pointer X Y" moves it. */
static void movePointer(int x, int y)
{
    POINT at;
    at.x = x, at.y = y;
    if (I32(0x699650)) ClientToScreen((HWND)I32(0x699650), &at);
    SetCursorPos(at.x, at.y);
}

/* "NAME 1" from settings.txt for the start and from the command for a case. */
static void namePictures(const char* text)
{
    if (sscanf(text, "%199s %d", pictureName, &showsWindows) != 2) fail("cannot use pictures %s", text);
    pictureCount = 0;
    movePointer(0, 0);
    *(char*)0x67F5D0 = 0;                                   /* ColorCyclingEnabled: water and lava */
}

/* The frames of the adventure map: advManager::animCtr and animCtrPaused, and
 * CObject::frameOffset, a random number for each object. */
static void standStill(void)
{
    char *map = THE_GAME + 0x1FB70, *object;
    if (!ADV_MANAGER) return;
    I32(ADV_MANAGER + 0x100) = 0;
    ADV_MANAGER[0x104] = 1;
    for (object = PTR(map + 0x14); object < PTR(map + 0x18); object += 12) object[10] = 0;
}

/* Both the first screen and UN:I (0x40F80A) call CompleteDraw.
 * WoGification can replace an object after animation has paused. Its
 * random starting frame is visible behind the next startup dialog. */
static void WINAPI onAdventureRedraw(void* original, void* manager, int x, int y, int z, int force, int bottom)
{
    if (manager == ADV_MANAGER && THE_GAME)
        standStill();
    FN(void (THISC*)(void*, int, int, int, int, int), original)(manager, x, y, z, force, bottom);
}

/* 800 x 600 pixels of 16 bits, without the space behind each row. */
static void writePicture(const char* path)
{
    char* picture = WINDOW_MANAGER ? PTR(WINDOW_MANAGER + 0x40) : NULL;   /* Bitmap16Bit */
    FILE* out;
    int row;
    if (!picture || I32(picture + 0x24) != 800 || I32(picture + 0x28) != 600) fail("no screen of 800 x 600");
    if (!(out = fopen(path, "wb"))) fail("cannot write %s", path);
    for (row = 0; row < 600; ++row)
        fwrite(PTR(picture + 0x30) + row * I32(picture + 0x2C), 2, 800, out);
    fclose(out);
}

static void takePicture(const char* format, ...)
{
    char path[600], what[300];
    va_list list;
    if (!*pictureName) return;
    va_start(list, format);
    vsnprintf(what, sizeof(what), format, list);
    va_end(list);
    snprintf(path, sizeof(path), HERE "%s.%03d.raw", pictureName, ++pictureCount);
    writePicture(path);
#ifdef RECORD_PLAY
    /* The picture is ready before the answer. Keep its "picture" line
     * after the corresponding "say", as the ordinary oracle does. */
    if (dialogPreview < 0 && !strcmp(what, "dialog")) {
        if (!CopyFileA(path, HERE "preview.raw", FALSE)) fail("cannot copy the dialog picture");
        dialogPreview = pictureCount;
        return;
    }
#endif
    record("picture\t%d\t%s", pictureCount, what);
}

/* The adventure screen with all its parts: advManager::RedrawAdvScreen(). */
static void redrawMap(void)
{
    standStill();
    FN(void (THISC*)(void*, int, int), 0x417380)(ADV_MANAGER, 1, 0);
}

/* 0x493FC0 combatManager::DrawFrame(update, limits of effect and drawing, delay, background, wait) */
static void takeBattle(void)
{
    FN(void (THISC*)(void*, int, int, int, int, int, int), 0x493FC0)(COMBAT_MANAGER, 1, 0, 0, 0, 1, 0);
    takePicture("battle");
}

/* The middle of the map's window, nine columns and eight rows from its corner. */
static void lookAt(int at)
{
    I32(ADV_MANAGER + 0xE4) = point((at & 0x3FF) - 9, (at >> 16 & 0x3FF) - 8, at >> 26 & 15);
}

/* The dialog that onDialogInfo() has recorded is being shown. */
static int showsDialog;

/* The function whose start holds the jump to onDialogInfo(): its first three
 * instructions "push ebp; mov ebp, esp; push -1", then the rest. It takes the
 * strings of "info" with it, as it would have from its caller. */
__asm__(".globl _dialogStart\n_dialogStart:\n"
        "    push %ebp\n    mov %esp, %ebp\n    push $-1\n"
        "    push $0x4F7025\n    ret\n");
extern void FAST dialogStart(void) __asm__("_dialogStart");
static void (FAST* volatile const normalDialog)(int, int, Dialog) = (void*)dialogStart;

static void showDialog(Dialog* info)
{
    int before = showsDialog;
    showsDialog = 1;
    normalDialog(0, 0, *info);
    showsDialog = before;
}

/* 0x602970 AddWindow(), 0x602A60 RemoveWindow(): a window that stays open while
 * the right button is down. */
static void showQuickView(void* manager, void* window)
{
    FN(void (THISC*)(void*, void*, int, int), 0x602970)(manager, window, -1, 1);
    if (showsDialog) takePicture("dialog");
    else takePicture("view %x", I32(window));
#ifdef RECORD_PLAY
    if (playing && !showsDialog) playView();
#endif
    FN(void (THISC*)(void*, void*), 0x602A60)(manager, window);
}
#endif
