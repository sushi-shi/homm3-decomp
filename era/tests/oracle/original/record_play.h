/* The player's turn for record.py, built only with RECORD_PLAY. A prompt
 * contains a copy of the game's own picture and a short list of choices.
 * Replies are four numbers, never commands, paths or script source.
 *
 * The adventure map stays open between turns. At each step we take the two
 * ordinary saves and the variables used for comparing changes afterwards.
 */

enum { StopPlay, Press, Back, NextDay, PlayComputers, Pan, Choose, Help, TestBattle };
typedef struct { int kind, x, y, keys; } Gesture;
static int promptNumber, windowNumber;

static Gesture askPlayer(const char* kind, const char* text, const char* const* labels, int count, int marks)
{
    FILE* file;
    int i, number;
    DWORD start;
    Gesture answer;
    if (dialogPreview <= 0) writePicture(HERE "preview.raw");
    file = fopen(HERE "prompt.tmp", "wb");
    if (!file) fail("cannot write the player's prompt");
    fprintf(file, "%d\t%s\t%d\t%d\t%s\n", ++promptNumber, kind, count, marks, field(text));
    for (i = 0; i < count; ++i) fprintf(file, "%s\n", field(labels[i]));
    if (fclose(file) || !MoveFileA(HERE "prompt.tmp", HERE "prompt.txt"))
        fail("cannot show the player's prompt");
    start = GetTickCount();
    while (!(file = fopen(HERE "reply.txt", "rb"))) {
        if (GetFileAttributesA(HERE "cancel") != INVALID_FILE_ATTRIBUTES) fail("play cancelled");
        if (GetTickCount() - start > 480000) fail("eight minutes without a choice");
        Sleep(40);
        InterlockedExchange(&patience, allowance);
    }
    if (fscanf(file, "%d%d%d%d%d", &number, &answer.kind, &answer.x, &answer.y, &answer.keys) != 5
        || number != promptNumber || (answer.keys & ~0x225))
        fail("bad reply to prompt %d", promptNumber);
    fclose(file);
    if (!DeleteFileA(HERE "reply.txt")) fail("cannot clear the player's reply");
    if (answer.kind == Press || answer.kind == Pan)
        if ((unsigned)answer.x >= 800 || (unsigned)answer.y >= 600) fail("click outside the game");
    if (answer.kind == StopPlay && playing) fail("stopped in the middle of a move");
    return answer;
}

static int chooseRow(const char* kind, const char* question, const char* const* labels, int count, int marks)
{
    Gesture choice = askPlayer(kind, question, labels, count, marks);
    int end = !strcmp(kind, "checks") ? 1 << count : count;
    if (choice.kind != Choose || choice.x < 0 || choice.x >= end) fail("no such choice");
    return choice.x;
}

static void playView(void)
{
    const char* label = "Continue";
    chooseRow("view", "", &label, 1, 0);
}

/* Read the same answers as the "answer" lines of a case. Information and
 * quick views do not consume one. */
static int playDialog(Dialog* info, char** title)
{
    const char* labels[9], *kind = "question";
    char* copies[8] = {0};
    int buttons[9], n = 0, i, pressed;
    /* normalDialog owns and releases its strings. Copy only what the
     * prompt and its record still need once it has drawn the picture. */
    if (!(*title = _strdup(info->text.text ? info->text.text : ""))) fail("cannot copy the dialog title");
    if (info->kind == 2 || info->kind == 3) {
        labels[0] = info->kind == 2 ? "Yes" : "OK";
        labels[1] = info->kind == 2 ? "No" : "Cancel";
        buttons[0] = info->kind == 2 ? 0x7805 : 0x7802;
        buttons[1] = info->kind == 2 ? 0x7806 : 0x7801;
        n = 2;
    } else if (info->kind == 7 || info->kind == 10) {
        static const char* names[] = {"First", "Second", "Third", "Fourth", "Fifth", "Sixth", "Seventh", "Eighth"};
        for (i = 0; i < 8; ++i)
            if (info->icons[i].resource != -1) {
                if (info->icons[i].text.length && info->icons[i].text.text) {
                    if (!(copies[n] = _strdup(info->icons[i].text.text))) fail("cannot copy the dialog choice");
                    labels[n] = copies[n];
                } else labels[n] = names[n];
                buttons[n] = 0x7809 + n;
                ++n;
            }
        if (!n) fail("a choice without a picture");
        if (info->kind == 10) {
            labels[n] = "Cancel";
            buttons[n++] = 0x7801;
        }
    } else {
        kind = "message";
        labels[0] = "Continue";
        buttons[n++] = 0x7802;
    }
    dialogPreview = -1;
    showDialog(info);
    pressed = buttons[chooseRow(kind, *title, labels, n, 0)];
    for (i = 0; i < 8; ++i) free(copies[i]);
    if (!strcmp(kind, "question")) record("play\tanswer\t%d", pressed);
    return pressed;
}

static int playRows(const char* question, const char** texts, int* places, int count, int marks, int radio)
{
    const char* labels[12];
    int i, value;
    for (i = 0; i < count; ++i) labels[i] = texts[places[i]];
    value = chooseRow(radio ? "radio" : "checks", question, labels, count, marks);
    record("play\tanswer\t%d", value);
    return value;
}

/* Follow heroWindow's input order from tailWidget through prevWidget.
 * The window's own vector omits subwindows such as the combat controls. */
static int partAt(char* window, int x, int y)
{
    char* p;
    x -= I32(window + 0x18);
    y -= I32(window + 0x1C);
    for (p = PTR(window + 0x2C); p; p = PTR(p + 8)) {
        int left = *(short*)(p + 0x18), top = *(short*)(p + 0x1A);
        int part = *(short*)(p + 0x10);
        if (part > 0 && TAKES_CLICKS(p)
            && x >= left && y >= top && x < left + *(short*)(p + 0x1C) && y < top + *(short*)(p + 0x1E))
            return part;
    }
    return -1;
}

static int playWindow(const char* kind)
{
    record("play\twindow\t%d\t%s", ++windowNumber, kind);
    return windowNumber;
}

/* ERA and the port allocate different numbers for the buttons added by
 * mods. GetButtonID is the name-to-number API used by @name in a case.
 * The port resolves each name in the window where the click happened. */
static const char* playButton(int part)
{
    static const char* names[] = {
        "@bank", "@Peons", "@Stars", "@Commander", "@MessageDisabling",
        "@gem_town_menu", "@gem_town_upgrade_all", "@gem.settings.dlg",
        "@gem_allwait", "@gem_alldefend", "@sss_pre", "@sss_next", NULL
    };
    static char number[16];
    int i;
    if (part > 0)
        for (i = 0; names[i]; ++i)
            if (GetButtonID(names[i] + 1) == part) return names[i];
    snprintf(number, sizeof(number), "%d", part);
    return number;
}

static int playClick(char* window, int id, int town, int* part, int* keys)
{
    for (;;) {
        Gesture click = askPlayer(town ? "town" : "window", "", NULL, 0, 0);
        if (click.kind == Back) return 0;
        if (click.kind != Press) fail("expected a click or Back");
        *part = partAt(window, click.x, click.y);
        if (town && click.y < 374) {
            const unsigned short* buildings = (void*)PTR(window + 0x50);
            int kind = buildings[click.y * 800 + click.x];
            if (kind && kind <= 44) *part = kind - 1;
        }
        if (*part < 0) continue;
        *keys = click.keys;
        record("play\tpart\t%d\t%s\t%d", id, playButton(*part), *keys);
        return 1;
    }
}

/* Keep the exact point of a battle click. The attack direction depends
 * on which side of a hex was clicked. Return 1 when combatManager::Main
 * finished the battle, 0 to let the normal automatic loop finish it. */
static int playBattle(void)
{
    int id = playWindow("playbattle"), previous = -1;
    for (;;) {
        int turns, part, up, ended = 0;
        char* window = PTR(COMBAT + 0x132FC);
        Gesture click;
        for (turns = 0; COMBAT[0x13D68] || I32(COMBAT + 0x3C) || FN(char (THISC*)(void*), 0x4744D0)(COMBAT); ++turns) {
            if (combatMain(0, 0, 0, 0, 0, 0) == 2) return 1;
            if (turns == 100000) fail("no player's turn in battle");
        }
        if (turns || (previous >= 0 && !(previous & 0x200))) takeBattle();
        do {
            click = askPlayer("battle", "", NULL, 0, 0);
            if (click.kind == Back) return 0;
            if (click.kind != Press) fail("expected a battle click or automatic combat");
            part = click.y < 556 ? 0 : partAt(window, click.x, click.y);
            if (click.y >= 556 && part < 300)
                record("ignored\tbattle click %d,%d found widget %d", click.x, click.y, part);
        } while (click.y >= 556 && part < 300);
        record("play\tcombat\t%d\t%d\t%d\t%s\t%d", id, click.x, click.y, playButton(part), click.keys);
        hold(click.keys);
        if (!part) {
            FN(void (THISC*)(void*), 0x4EC640)(PTR(0x699530));      /* inputManager::Flush() */
            pointing = 1;
            ended = combatMain(4, click.x, click.y, 0, click.keys, 0) == 2;
            pointing = 0;
        }
        for (up = part ? firstAction(window, part, click.keys) : 0; !ended && up < ACTIONS(click.keys); ++up) {
            int what = part ? actionOf(window, part, click.keys, up) : up ? 13 : click.keys & 0x200 ? 14 : 12;
            ended = combatMain(0x200, click.x, click.y, part, click.keys, what) == 2;
        }
        hold(0);
        if (ended) return 1;
        previous = click.keys;
    }
}

/* The oracle's command interpreter is entered with text we make here. */
static void playCommand(const char* format, ...)
{
    char line[256];
    va_list list;
    va_start(list, format);
    vsnprintf(line, sizeof(line), format, list);
    va_end(list);
    record("run\t%lu\t%s", GetTickCount() - started, line);
    clearSeen();
    askedCount = 0;
    gameRan = 1;
    patience = allowance = 30000;
    runGuarded(line);
}

static int coordinate(int n)
{
    int low = n & 0x3FF;
    return low < 512 ? low : low - 1024;
}

/* A map click needs the command computed by hovering over the tile, including
 * whether a hero should move, visit an object, or fight. Go through Main
 * just as clickMap and hoverMap do. Keep the viewport and exact click point.
 */
static void playTile(Gesture click)
{
    int up;
    int msg[8] = {4, 0, 0, click.keys, click.x, click.y, 0, 0};
    hold(click.keys);
    FN(int (THISC*)(void*, int*), 0x408710)(ADV_MANAGER, msg);
    for (up = 0; up < ACTIONS(click.keys); ++up) {
        int select[8] = {0x200, up ? 13 : click.keys & 0x200 ? 14 : 12, 0, click.keys, click.x, click.y, 0, 0};
        FN(int (THISC*)(void*, int*), 0x408710)(ADV_MANAGER, select);
    }
    hold(0);
}

static void playSteps(void)
{
    int step = 0;
    playCommand("pictures first 1");
    for (;;) {
        int origin = I32(ADV_MANAGER + 0xE4), size = I32(THE_GAME + 0x1FC44);
        int x = coordinate(origin), y = coordinate(origin >> 16), z = (origin >> 26) & 15;
        int part = -1, tile = 0;
        Gesture next;
        char action[100];
        redrawMap();
        next = askPlayer("map", "", NULL, 0, 0);
        if (next.kind == StopPlay) return;
        if (next.kind == Help) strcpy(action, "key 59");
        else if (next.kind == TestBattle) strcpy(action, "battle 0 5");  /* record.py --smoke-battle */
        else if (next.kind == NextDay) strcpy(action, "endturn");
        else if (next.kind == PlayComputers) strcpy(action, "computers");
        else if (next.kind == Press || next.kind == Pan) {
            /* The radar and the adventure view, in pixels.
             * +-----------------+-----+
             * |  19 x 17 tiles  |144^2|
             * |                 |-----|
             * |                 |parts|
             * +-----------------+-----+ */
            int radar = next.x >= 630 && next.x < 774 && next.y >= 26 && next.y < 170;
            /* A left drag would wait for a mouse release. Center directly
             * for that gesture, but let the game answer a right click. */
            if (radar && !(next.keys & 0x200))
                snprintf(action, sizeof(action), "view %d %d %d", (next.x - 630) * size / 144,
                         (next.y - 26) * size / 144, z);
            else if (next.x >= 8 && next.x < 600 && next.y >= 8 && next.y < 552) {
                int col = x + next.x / 32, row = y + next.y / 32;
                if (col < 0 || row < 0 || col >= size || row >= size) continue;
                if (next.kind == Pan) snprintf(action, sizeof(action), "view %d %d %d", col, row, z);
                else {
                    tile = 1;
                    snprintf(action, sizeof(action), "mapclick %d %d %d", next.x, next.y, next.keys);
                }
            } else {
                part = radar ? 1 : partAt(PTR(ADV_MANAGER + 0x44), next.x, next.y);
                if (!radar && (part <= 1 || part == 37 || part == 38)) continue;  /* no chat */
                if (part == 12 && !(next.keys & 0x200)) strcpy(action, "computers");
                else snprintf(action, sizeof(action), "button %d%s%s%s%s", part,
                              next.keys & 1 ? " +shift" : "", next.keys & 4 ? " +ctrl" : "",
                              next.keys & 32 ? " +alt" : "", next.keys & 512 ? " +right" : "");
            }
        } else fail("unexpected action on the adventure map");
        ++step;
        windowNumber = 0;
        playCommand("case move-%04d", step);
        playCommand("save move-%04d.before.original.gm1", step);
        playCommand("variables move-%04d.before", step);
        playCommand("pictures move-%04d 1", step);
        playCommand("begin");
        playing = 1;
        playCommand("view %d %d %d", x + 9, y + 8, z);
        playCommand("pointer %d %d", next.x, next.y);
        record("play\taction\t%s", action);
        if (tile) {
            record("run\t%lu\t%s", GetTickCount() - started, action);
            playTile(next);
        } else playCommand("%s", action);
        playCommand("picture after");
        playing = 0;
        playCommand("finish");
        playCommand("save move-%04d.after.original.gm1", step);
        playCommand("variables move-%04d.after", step);
        record("play\tcomplete\t%d", step);
    }
}
