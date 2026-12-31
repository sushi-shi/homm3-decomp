#include "era_battle_hooks.h"
#include "era_none.h"
#include "recruit.h"
#include "era_world_impl.h"
#include "townmgr.h"
#include "advmgr.h"
#include "era_hero_view.h"
#include "adventuremapwindow.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "inputmgr.h"
#include "kb.h"
#include "misc.h"
#include "prefs.h"
#include "remote.h"
#include "slider.h"
#include "soundmgr.h"
#include "text.h"
#include "textntry.h"
#include "textwdgt.h"
#include "era_creatures.h"
#include "era_dialog.h"
#include "era_stock.h"
#include "era_window.h"
#include "era_draft.h"
#include "era_frame.h"
#include "era_layout.h"
#include "era_services.h"
#include "era_strikes.h"
#include "era_town_menu.h"
#include "era_input.h"
#include "font.h"
#include "resourcemanager.h"
#include "bridge.h"
#include "text_compare.h"
#include "packed_words.h"
#include "Platform/Battery.h"
#include "Platform/Time.h"

#include <algorithm>
#include <limits.h>
#include <memory>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <time.h>
#include <vector>

namespace Era {
namespace World {
namespace {
// The name of a file without a folder, defined below.
bool plainName(const char* name);


// Dialogs hold texts of fixed size.
void copyText(char* out, unsigned size, const char* text)
{
    strncpy(out, text ? text : "", size - 1);
    out[size - 1] = 0;
}

enum { MostPictures = 8 };      // of a dialog

// Pairs of a kind and a number. False for an odd list or an unknown picture.
bool pictures(const Call& c, std::vector<type_dialog_resource>& out)
{
    if (c.listc % 2 || c.listc > 2 * MostPictures)
        return false;
    for (int i = 0; i < c.listc; i += 2) {
        const int kind = c.list[i], number = c.list[i + 1];
        const bool other = (kind == RES_COLOR && unsigned(number) <= kNumPlayers) ||
            (kind == RES_HERO && unsigned(number) < kNumHeroes) ||
            (kind == RES_TOWN_ICON && unsigned(number) < kNumTownTypes) ||
            (buildingPicture(kind) && unsigned(number) <= DWELLING_6_UPG_ID) ||
            // Luck and morale without a word below them.
            (luckOrMoralePicture(kind) && number == NORMAL_DIALOG_NO_SPECIAL) ||
            // The war machines of a hero have numbers like creatures.
            (kind == RES_MONSTER && IsSiegeWeapon(TCreatureType(lowWord(number)))) ||
            // Spell points can be a price.
            kind == RES_MANA ||
            (kind >= RES_SMALL_GOLD && kind != RES_TOWN_ICON && kind <= RES_COMMANDER_SKILL && number >= 0);
        if (!other && !validDialogPicture(kind, number))
            return false;
        addPicture(out, kind, number);
    }
    return true;
}

const char badPictures[] = "pictures are up to eight pairs of a kind and a number, see the catalog";

// The pictures of a call with the captions that follow its text.
int present(Call& c, const std::vector<type_dialog_resource>& shown, int type)
{
    std::vector<std::string> lines;
    splitRows(c.more, lines);
    const char* captions[MostPictures] = {0};
    for (unsigned i = 0; i < lines.size() && i < MostPictures; ++i)
        if (!lines[i].empty())
            captions[i] = lines[i].c_str();
    return askPictures(c.text ? c.text : "", shown, type, captions, EightPictures);
}

int show(Call& c, bool ask, bool seen)
{
    std::vector<type_dialog_resource> shown;
    if (!pictures(c, shown))
        return fault(c, badPictures);
    if (!seen)
        return refuse(c, "nobody is watching");
    const char* text = c.text ? c.text : "";
    if (!shown.empty()) {
        const int answer = present(c, shown, ask ? NORMAL_DIALOG_YESNO : NORMAL_DIALOG_DEFAULT);
        return !ask || answer == DIALOG_RETURN_ACCEPT ? Done : Refused;
    }
    NormalDialog(text, ask ? NORMAL_DIALOG_YESNO : NORMAL_DIALOG_DEFAULT);
    return !ask || gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT ? Done : Refused;
}

}

// -------------------------------------------------------------- UI, dialogs

int uiMessage(Call& c) { return show(c, false, facing()); }
int uiAsk(Call& c) { return show(c, true, facing()); }
int playerMessage(playerData& self, Call& c) { return show(c, false, present(self)); }
int playerAsk(playerData& self, Call& c) { return show(c, true, present(self)); }

int playerChoose(playerData& self, Call& c)
{
    std::vector<type_dialog_resource> shown;
    if (!pictures(c, shown) || shown.size() != 2)
        return fault(c, "a choice needs two pictures");
    if (!present(self))
        return refuse(c, "nobody can answer");
    const int answer = askPictures(c.text, shown, NORMAL_DIALOG_CHOOSE, NULL);
    return answer == DIALOG_RETURN_CHOICE_1 ? number(c, 1) : answer == DIALOG_RETURN_CHOICE_2 ? number(c, 2)
                                            : refuse(c, "no choice was made");
}

int uiChoose(Call& c)
{
    std::vector<type_dialog_resource> shown;
    if (!pictures(c, shown) || shown.empty())
        return fault(c, badPictures);
    if (!facing())
        return refuse(c, "nobody can answer");
    std::unique_ptr<Box> box(new Box);
    if (strlen(c.text) >= sizeof(box->text))
        return fault(c, "the text is too long");
    beginBox(*box, c.args[2] ? BoxChooseOrCancel : BoxChoose, c.text);
    box->wide = true;
    for (unsigned i = 0; i < shown.size(); ++i) {
        boxPicture(*box, shown[i].resource, shown[i].qualifier);
        // Next to creatures with a number one without it shows a zero.
        if (shown[i].resource == RES_MONSTER && highWord(shown[i].qualifier))
            box->zeros = true;
    }
    const int answer = showBox(*box);
    return answer > 0 ? number(c, answer) : refuse(c, "cancelled");
}

int uiFlag(Call& c)
{
    if (c.listc > kNumPlayers)
        return fault(c, "a scenario has eight colors");
    for (int i = 0; i < c.listc; ++i)
        if (unsigned(c.list[i]) >= kNumPlayers)
            return fault(c, "a color is 0 red to 7 pink");
    if (!facing())
        return refuse(c, "nobody can answer");
    const int color = askFlag(c.text ? c.text : "", c.list, c.listc, c.more && *c.more ? c.more : NULL);
    return color >= NO_PLAYER ? number(c, color) : refuse(c, "cancelled");
}

int uiPick(Call& c)
{
    std::vector<std::string> lines;
    splitRows(c.more, lines);
    if (lines.empty() || lines.size() > 256)
        return fault(c, "a list needs 1 to 256 rows");
    if (!facing())
        return refuse(c, "nobody can answer");
    const int row = pickRow(c.text, lines);
    return row >= 0 ? number(c, row + 1) : refuse(c, "cancelled");
}

int uiRadio(Call& c)
{
    enum { Most = 12 };
    std::vector<std::string> rows;
    splitRows(c.more, rows);
    if (rows.empty() || rows.size() > Most || c.args[2] < 1 || c.args[2] > int(rows.size()))
        return fault(c, "a list with one mark needs 1 to 12 rows, and the mark is on one of them");
    if (!facing())
        return refuse(c, "nobody can answer");
    const char* lines[Most];
    for (unsigned i = 0; i < rows.size(); ++i)
        lines[i] = rows[i].c_str();
    const int row = askRadio(c.text, lines, rows.size(), c.args[2] - 1);
    return row >= 0 ? number(c, row + 1) : refuse(c, "cancelled");
}

enum { MostNumbers = 4 };       // in one line

// Keep a custom set atomic. Cancelling or entering only part of a line
// leaves all of the current values in force.
static bool enterRates(const char* prompt, const char* title, int* values, int count, int maximum)
{
    Box box;
    beginBox(box, BoxLine, prompt);
    box.cancel = true;
    strncpy(box.title, title, sizeof(box.title) - 1);
    int i, entered[MostNumbers];
    if (count < 1 || count > MostNumbers)
        return false;
    for (i = 0; i < count; ++i)
        sprintf(box.line + strlen(box.line), "%s%d", i ? " " : "", values[i]);
    BoxResult result;
    if (showBox(box, result) < 0)
        return false;
    char* at = result.line;
    for (i = 0; i < count; ++i) {
        while (*at == ' ') ++at;
        if (*at < '0' || *at > '9')
            return false;
        const long value = strtol(at, &at, 10);
        if (value < 0 || value > maximum || (*at && *at != ' '))
            return false;
        entered[i] = int(value);
    }
    while (*at == ' ') ++at;
    if (*at)
        return false;
    for (i = 0; i < count; ++i)
        values[i] = entered[i];
    return true;
}

int uiNumbers(Call& c)
{
    int values[MostNumbers];
    int i;
    if (c.listc < 1 || c.listc > MostNumbers || c.args[3] < 0)
        return fault(c, "a line holds one to four numbers from 0");
    if (!facing())
        return refuse(c, "nobody can answer");
    for (i = 0; i < c.listc; ++i)
        values[i] = c.list[i];
    if (!enterRates(c.text, c.more, values, c.listc, c.args[3]))
        return refuse(c, "cancelled");
    for (i = 0; i < c.listc; ++i)
        append(c, values[i]);
    return Done;
}

int uiCheck(Call& c)
{
    std::unique_ptr<Box> box(new Box);
    std::vector<std::string> rows;
    int i;
    splitRows(c.more, rows);
    const int most = sizeof(box->rows) / sizeof(box->rows[0]);
    if (rows.empty() || int(rows.size()) > most)
        return fault(c, "a list with check marks needs 1 to 12 rows");
    if (strlen(c.text) >= sizeof(box->text))
        return fault(c, "the text is too long");
    if (!facing())
        return refuse(c, "nobody can answer");
    beginBox(*box, BoxCheck, c.text);
    box->count = int(rows.size());
    for (i = 0; i < box->count; ++i)
        copyText(box->rows[i], sizeof(box->rows[i]), rows[i].empty() ? " " : rows[i].c_str());
    for (i = 0; i < c.listc; ++i) {
        if (c.list[i] < 1 || c.list[i] > box->count)
            return fault(c, "a mark belongs to a row of the list");
        box->marks[c.list[i] - 1] = true;
    }
    BoxResult result;
    showBox(*box, result);
    for (i = 0; i < box->count; ++i)
        if (result.marks[i])
            append(c, i + 1);
    return Done;
}

// Both write into the line of WoG's own window, IF:D, below the text.
int uiAmount(Call& c)
{
    const int low = c.args[2], high = c.args[3];
    if (low < 0 || high < low)
        return fault(c, "an amount needs a range from 0 upward");
    if (!facing())
        return refuse(c, "nobody can answer");
    for (;;) {
        char line[64];
        if (!askText(c.text, c.more, line, sizeof(line)))
            return refuse(c, "cancelled");
        const long long amount = strtoll(line, NULL, 10);
        if (*line && !line[strspn(line, "0123456789")] && amount >= low && amount <= high)
            return number(c, int(amount));
    }
}

int uiInput(Call& c)
{
    char line[64];
    if (c.args[2] < 1 || c.args[2] >= int(sizeof(line)))
        return fault(c, "a line holds 1 to 63 characters");
    if (!facing())
        return refuse(c, "nobody can answer");
    // The window has no line to write into without words above it.
    const char* prompt = *c.more ? c.more : " ";
    return askText(c.text, prompt, line, c.args[2] + 1) ? words(c, line) : refuse(c, "cancelled");
}

int uiPopup(Call& c)
{
    std::vector<type_dialog_resource> shown;
    if (!pictures(c, shown))
        return fault(c, badPictures);
    if (shown.empty())
        NormalDialog(c.text, NORMAL_DIALOG_POPUP);
    else
        present(c, shown, NORMAL_DIALOG_POPUP);
    return Done;
}

int uiCreature(Call& c)
{
    if (!findCreature(c.args[0]) || c.args[1] < 0 || c.args[1] > SHRT_MAX)
        return fault(c, "expected a creature of this game and a count up to 32767");
    if (!watching())
        return refuse(c, "nobody is watching");
    i16 count = short(c.args[1]);
    int x, y;
    placeAtClick(RECRUIT_QUICK_WIDTH, RECRUIT_QUICK_HEIGHT, x, y);
    QuickViewRecruit(TCreatureType(c.args[0]), &count, x, y);
    return Done;
}

int uiShop(Call& c)
{
    hero* buyer = findHero(c.args[0]);
    if (!buyer || c.listc < 2 || c.listc % 2 || c.listc > 2 * StockSelection::Pages)
        return fault(c, "a shop needs a hero and up to four pairs of a creature and a count");
    StockSelection choice;
    for (int i = 0; i < c.listc; i += 2) {
        if (!findCreature(c.list[i]) || c.list[i + 1] < 0)
            return fault(c, "an offer is a creature of this game and a count");
        choice.add(c.list[i], c.list[i + 1]);
    }
    const playerData* payer = findPlayer(buyer->playerOwner);
    if (!payer || !facing())
        return refuse(c, "nobody can choose");
    chooseStock(*buyer, *payer, choice);
    for (int page = 0; page < choice.pages(); ++page)
        append(c, choice.chosen(page));
    return Done;
}

// The game keeps its short sounds as .82m, the mods theirs as .wav.
static bool soundName(const char* name)
{
    const unsigned size = strlen(name);
    if (size > 4 && size < 32 && !compareIgnoringCase(name + size - 4, ".82m"))
        return strspn(name, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") == size - 4;
    return size && validSample(name, size + 1);
}

int uiSound(Call& c)
{
    if (!soundName(c.text))
        return fault(c, "a sound is the name of a .wav or .82m file without a folder");
    if (gpCombatManager && gpCombatManager->IsQuickCombat())
        return refuse(c, "the battle is not shown");
    launch_sample(c.text);
    return Done;
}

int uiLog(Call& c)
{
    if (!battleOpen() || gpCombatManager->IsQuickCombat() || !gpCombatManager->mainWindow)
        return refuse(c, "no battle is shown");
    gpCombatManager->mainWindow->combat_message(c.text, true, false);
    return Done;
}

int uiFound(Call& c)
{
    if (unsigned(c.args[1]) > NUM_RESOURCES || c.args[2] < 0)
        return fault(c, "goods are a resource 0 to 7 and an amount");
    if (!watching() || !gpAdvManager || !gpAdvManager->advWindow)
        return refuse(c, "the adventure map is not shown");
    gpAdvManager->BVResMsg(c.text, c.args[1], c.args[2]);
    return Done;
}

int uiChat(Call& c)
{
    chatMan.QuietMsg(c.text);
    return Done;
}

int uiClock(Call& c)
{
    const time_t now = platform::currentTime();
    const tm& time = *localtime(&now);
    sprintf(c.reply, "%02d:%02d:%02d", time.tm_hour, time.tm_min, time.tm_sec);
    return Done;
}

int uiBattery(Call& c) { return number(c, platform::batteryCharge()); }

int uiPressed(Call& c)
{
    if (c.args[0] <= 0 || c.args[0] > KEYCODE_F12)
        return fault(c, "unknown key, see the catalog");
    return number(c, heldKey(c.args[0]));
}

int uiTurnPage(Call& c)
{
    if (c.args[0] != 1 && c.args[0] != -1)
        return fault(c, "a step is 1 or -1");
    return changeSkillPage(c.args[0]) ? Done : refuse(c, "no pages can be turned now");
}

int uiHeld(Call& c) { return number(c, holding_artifact.type == eArtifactNone ? -1 : int(holding_artifact.type)); }

int uiRelease(Call& c)
{
    if (holding_artifact.type == eArtifactNone)
        return refuse(c, "nothing hangs on the mouse pointer");
    holding_artifact.type = eArtifactNone;
    if (gpMouseManager)
        gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER, mouseManager::DEFAULT_SET);
    return Done;
}

int uiLook(Call& c)
{
    const type_point at = squarePoint(c.args[0]);
    if (squareOf(at.x, at.y, at.z) != c.args[0] || c.args[1] < 0 || c.args[1] > 5000)
        return fault(c, "a look needs a square and a time up to 5000");
    if (!watching() || !gpAdvManager)
        return refuse(c, "nobody is watching");
    gpAdvManager->showPlace(at, c.args[1]);
    gpAdvManager->ForceNewHover();
    return Done;
}

int uiRefresh(Call& c)
{
    if (!watching())
        return refuse(c, "nobody is watching");
    refreshDialog();
    if (gpAdvManager && gpWindowManager->GetTopWindow() == gpAdvManager->advWindow)
        refreshMapResources();
    return Done;
}

int uiOpen(Call& c)
{
    if (!strcmp(c.text, "load"))
        return askLoad() ? Done : refuse(c, "the adventure map is not in front");
    if (!strcmp(c.text, "townMenu"))
        return watching() && gpTownManager && gpTownManager->currTown && townMenu(*gpTownManager->currTown, false) ?
            Done : refuse(c, "no town is open");
    return fault(c, "unknown panel");
}

// ------------------------------------------------- buttons of a rule on a screen

static bool copyName(ScreenButton& one, const char* name)
{
    memset(&one, 0, sizeof(one));
    copyText(one.name, sizeof(one.name), name);
    return *name && strlen(name) < sizeof(one.name);
}

int uiShortcut(Call& c)
{
    if (draftScreen() < 0)
        return refuse(c, "no screen is opening");
    if (!*c.text || strlen(c.text) >= sizeof(((Clicked*)0)->button) || c.args[1] <= 0 || c.args[1] > KEYCODE_F12)
        return fault(c, "a shortcut needs the name of a button and a key of the catalog");
    addDraftKey(c.text, c.args[1]);
    return Done;
}

int uiButton(Call& c)
{
    const int screen = draftScreen();
    ScreenButton one;
    if (screen != HeroScreen && screen != TownScreen && screen != BattleScreen && screen != TownMenuScreen)
        return refuse(c, "no screen that takes buttons is opening");
    if (!copyName(one, c.text) || strlen(c.more) >= sizeof(one.sprite))
        return fault(c, "a button needs a name of up to 23 characters and a .def file");
    if (!ResourceManager::PointToSpriteResource(c.more))
        return refuse(c, "the picture is missing");
    CSprite* sprite = ResourceManager::GetSprite(c.more);
    strcpy(one.sprite, c.more);
    one.x = c.args[2];
    one.y = c.args[3];
    one.width = sprite->GetWidth();
    one.height = sprite->GetHeight();
    ResourceManager::Dispose(sprite);
    if (one.x < 0 || one.y < 0)
        return fault(c, "the button lies outside the screen");
    return number(c, addDraft(one));
}

int uiRow(Call& c)
{
    ScreenButton one;
    if (draftScreen() != OptionsScreen)
        return refuse(c, "the options are not opening");
    if (!copyName(one, c.text) || !*c.more || strlen(c.more) >= sizeof(one.caption))
        return fault(c, "a row needs a name of up to 23 characters and a caption");
    strcpy(one.caption, c.more);
    return number(c, addDraft(one));
}

ScreenButton* findButton(int id) { return draftButton(id); }

// A text that is too long for the screen is a mistake of the script.
static int keepText(Call& c, char* out, unsigned size)
{
    if (strlen(c.text) >= size)
        return fault(c, "the text is too long for a button");
    strcpy(out, c.text);
    return Done;
}

int uiGlyph(Call& c)
{
    if (!plainName(c.text) || unsigned(c.args[1]) > 255)
        return fault(c, "a letter has the name of its font and a number up to 255");
    font* letters = ResourceManager::GetFont(c.text);
    if (!letters)
        return refuse(c, "the font is missing");
    const std::string drawn = letters->LetterText(static_cast<unsigned char>(c.args[1]));
    ResourceManager::Dispose(letters);
    return words(c, drawn.c_str());
}

int buttonName(ScreenButton& self, Call& c) { return words(c, self.name); }
int buttonCaption(ScreenButton& self, Call& c) { return words(c, self.caption); }
int buttonCaptionSet(ScreenButton& self, Call& c) { return keepText(c, self.caption, sizeof(self.caption)); }
int buttonHint(ScreenButton& self, Call& c) { return words(c, self.hint); }
int buttonHintSet(ScreenButton& self, Call& c) { return keepText(c, self.hint, sizeof(self.hint)); }
int buttonHelp(ScreenButton& self, Call& c) { return words(c, self.help); }
int buttonHelpSet(ScreenButton& self, Call& c) { return keepText(c, self.help, sizeof(self.help)); }
enum { CoversNothing = 0, Labels = 3 };
// The labels of the hero screen that a button can hide.
static const struct { const char* name; int id; } s_labels[Labels] = {
    { "", CoversNothing }, { "questLog", THeroScreenWindow::QUEST_LOG_LABEL_ID }, { "dismiss", THeroScreenWindow::DISMISS_LABEL_ID }
};

int buttonCovers(ScreenButton& self, Call& c)
{
    int i = 0;
    while (i < Labels - 1 && s_labels[i].id != self.covers)
        ++i;
    return words(c, s_labels[i].name);
}

int buttonCoversSet(ScreenButton& self, Call& c)
{
    for (int i = 0; i < Labels; ++i)
        if (!strcmp(c.text, s_labels[i].name) && (!i || draftScreen() == HeroScreen)) {
            self.covers = s_labels[i].id;
            return Done;
        }
    return fault(c, "a button covers `questLog` or `dismiss` on the hero screen");
}

int buttonKey(ScreenButton& self, Call& c) { return number(c, self.key); }
int buttonBeside(ScreenButton& self, Call& c) { return number(c, self.beside); }

int buttonKeySet(ScreenButton& self, Call& c)
{
    if (c.args[0] < 0 || c.args[0] > KEYCODE_F12)
        return fault(c, "unknown key, see the catalog");
    self.key = c.args[0];
    return Done;
}

int buttonBesideSet(ScreenButton& self, Call& c)
{
    self.beside = c.args[0] != 0;
    return Done;
}

// -------------------------------------------------------- a window of a rule

// One item is one or more widgets of the game, numbered from
// First + number * Parts:
//
//   text, picture, icon, button, outline   Main
//   label, entry                           Main and the line around it, Edge
//   list                                   Edge, Mark, Slider and the rows
//
//   +-Edge------------+-+
//   | row             |^|
//   |+-Mark----------+| |   RowPixels for each row. The slider is there
//   || marked row    ||#|   only when more rows exist than are in sight.
//   |+---------------+|v|
//   +-----------------+-+
struct WindowItem {
    enum Type { Text, Label, Entry, Picture, Icon, Button, List, Outline, Figure, HintLine, Scroller };
    enum { First = 1000, Parts = 40, Main = 0, Edge = 1, Mark = 2, Slider = 3, Row = 4, MostRows = Parts - Row,
           RowPixels = 20, SliderPixels = 16 };
    ScriptWindow* window;
    int number;
    Type type;
    std::string help, hint, picture;
    int x, y, width, height, color, letters, flag;
    int layout;      // its number in a layout, -1 for an item of the rule
    bool clickable, inspectable, visible, enabled, pictured;
    std::vector<int> keys;
    // Of a list. `marked` counts from 1, `top` is the first row in sight.
    std::vector<std::string> rows;
    int marked, top;

    int id(int part) const { return First + number * Parts + part; }
    int inSight() const { return min(height / int(RowPixels), int(MostRows)); }
    int highestTop() const { return max(0, int(rows.size()) - inSight()); }
};

// The window stays on the screen between two waits. DoDialog runs the
// message loop of each wait without a window of its own, which puts all
// windows to sleep, so this one wakes itself up for the time of the loop.
class ScriptWindow : public FrameWindow {
    std::vector<WindowItem*> m_items;
    std::unique_ptr<ArrowCursor> m_cursor;
    WindowItem* m_clicked;
    // The item under the mouse, the line that tells its hint, and the figures.
    WindowItem* m_hovered;
    WindowItem* m_line;
    std::vector<WindowItem*> m_figures;
    // The item of the last click and when it came.
    WindowItem* m_recent;
    u32 m_recently;
    bool m_changed, m_asleep, m_cancel, m_doubled, m_right;
    static ScriptWindow* s_waiting;

    static int relay(message& msg)
    {
        ScriptWindow& self = *s_waiting;
        if (self.m_asleep)
            self.Sleep(self.m_asleep = false);
        msg.window = &self;
        if (msg.id != MESSAGE_MOUSE_MOVE || gbSendMouseMoveMessages) {
            if (self.BroadcastMessage(msg) == MESSAGE_DISPATCH_CONSUME)
                return MESSAGE_DISPATCH_CONSUME;
            msg.window = &self;
        }
        const int answer = self.handle_message(msg);
        if (answer == MESSAGE_DISPATCH_FORWARD)
            self.Sleep(self.m_asleep = true);
        return answer;
    }

    static void scrolled(int state, heroWindow* window)
    {
        ScriptWindow& self = *static_cast<ScriptWindow*>(window);
        for (unsigned i = 0; i < self.m_items.size(); ++i) {
            WindowItem& item = *self.m_items[i];
            slider* bar = item.type == WindowItem::List ?
                static_cast<slider*>(self.GetWidget(item.id(WindowItem::Slider))) : NULL;
            if (bar && bar->currentState != item.top)
                self.scroll(item, bar->currentState);
        }
        self.DrawWindow(true);
    }

    // The item that a widget belongs to.
    WindowItem* touched(int id)
    {
        const unsigned at = unsigned(id - WindowItem::First) / WindowItem::Parts;
        return id >= WindowItem::First && at < m_items.size() ? m_items[at] : NULL;
    }

    // The first item of a layout with a number stands for all that share it,
    // such as a picture and the button on it, or the two buttons under each
    // other for Enter and Escape.
    WindowItem* itemOf(int id)
    {
        WindowItem* item = touched(id);
        return item && item->layout >= 0 ? laidOut(item->layout) : item;
    }

    void scroll(WindowItem& item, int top)
    {
        item.top = max(0, min(top, item.highestTop()));
        for (int i = 0; i < item.inSight(); ++i) {
            textWidget* row = static_cast<textWidget*>(GetWidget(item.id(WindowItem::Row + i)));
            const unsigned at = item.top + i;
            row->SetText(at < item.rows.size() ? item.rows[at].c_str() : "");
        }
        widget* mark = GetWidget(item.id(WindowItem::Mark));
        const int line = item.marked - 1 - item.top;
        const bool shown = item.visible && item.marked && unsigned(line) < unsigned(item.inSight());
        if (shown)
            mark->y = short(item.y + 1 + line * WindowItem::RowPixels);
        mark->set_visible(shown);
        m_changed = true;
    }

    static WindowItem::Type typeOf(char kind)
    {
        switch (kind) {
        case 'P': return WindowItem::Picture;
        case 'D': return WindowItem::Icon;
        case 'B': return WindowItem::Button;
        case 'E': return WindowItem::Entry;
        case 'S': return WindowItem::Scroller;
        default: return WindowItem::Text;
        }
    }

    int finishWait(message& msg, WindowItem* item, bool mouse = true, bool right = false)
    {
        const u32 now = GameTime::Get();
        m_doubled = mouse && item && item == m_recent && now - m_recently < DoubleClick;
        m_recent = mouse ? item : NULL;
        m_recently = now;
        m_clicked = item;
        m_right = right;
        return finish(msg, DIALOG_RETURN_OK);
    }

    void hover(int mouseX, int mouseY)
    {
        WindowItem* item = itemOf(findWidget(mouseX, mouseY));
        if (item == m_hovered)
            return;
        m_hovered = item;
        tellHint();
        DrawWindow(true);
    }

    void tellHint()
    {
        if (m_line)
            static_cast<textWidget*>(find(*m_line, WindowItem::Main))->SetText(m_hovered ? m_hovered->hint.c_str() : "");
    }

    void animate()
    {
        if (m_figures.empty() || !GameTime::IsPast(glTimers[GLOBAL_ANIMATION_TIMER_SLOT]))
            return;
        for (unsigned i = 0; i < m_figures.size(); ++i)
            static_cast<iconWidget*>(find(*m_figures[i], WindowItem::Main))->NextRandomFrame();
        DrawWindow(true);
        glTimers[GLOBAL_ANIMATION_TIMER_SLOT] = GameTime::NextFrameTime(glTimers[GLOBAL_ANIMATION_TIMER_SLOT], 100);
    }

    void explain(const WindowItem& item)
    {
        if (item.pictured && item.type == WindowItem::Icon)
            showFrame(item.picture.c_str(), static_cast<iconWidget*>(find(item, WindowItem::Main))->Frame, item.help);
        else
            NormalDialog(item.help.c_str(), NORMAL_DIALOG_POPUP);
    }

public:
    const int serial;
    // Whose window it is outside the own turn.
    const playerData* const player;

    ScriptWindow(int w, int h, int number, const playerData* whose)
        : FrameWindow(-1, -1, w, h), m_clicked(NULL), m_hovered(NULL), m_line(NULL), m_recent(NULL), m_recently(0),
          m_changed(false), m_asleep(true), m_cancel(false), m_doubled(false), m_right(false), serial(number),
          player(whose)
    {
        frame(gpGame->GetLocalPlayerGamePos(), false);
    }

    // The places of a sheet are those of the 800 by 600 layout. Below 0 the
    // window is centered.
    static int placed(int at, int origin) { return at >= 0 ? at + origin : at; }

    // No window is higher than the screen. What lies below its end is hidden.
    ScriptWindow(const char* file, const TSpreadsheetResource* sheet, int at, bool shadow, int number)
        : FrameWindow(placed(SheetRow(sheet, at).number(SheetRow::Left), gScreen.originX),
                      placed(SheetRow(sheet, at).number(SheetRow::Top), gScreen.originY),
                      SheetRow(sheet, at).number(SheetRow::Width),
                      min(SheetRow(sheet, at).number(SheetRow::Height), int(gScreen.height)), shadow),
          m_clicked(NULL), m_hovered(NULL), m_line(NULL), m_recent(NULL), m_recently(0),
          m_changed(false), m_asleep(true), m_cancel(false), m_doubled(false), m_right(false), serial(number),
          player(NULL)
    {
        const SheetRow head(sheet, at);
        background(file, head.text(SheetRow::WindowPicture), head.number(SheetRow::WindowColor));
        for (int i = at + 1; i < sheet->GetNumberOfRows() && m_items.size() < MostLaidOut; ++i) {
            const SheetRow row(sheet, i);
            if (row.kind() == '#')
                break;
            widget* one = layoutWidget(file, row, WindowItem::First + m_items.size() * WindowItem::Parts);
            if (!one)
                continue;
            WindowItem* item = add(typeOf(row.kind()), row.number(SheetRow::Left), row.number(SheetRow::Top),
                                   row.number(SheetRow::Width), row.number(SheetRow::Height));
            item->layout = row.number(SheetRow::Id);
            item->hint = layoutHint(row);
            if (item->type == WindowItem::Text)
                item->color = row.number(SheetRow::TextColor);
            else
                item->picture = row.text(SheetRow::Content);
            append(one);
            if (item->y + item->height > height && height == gScreen.height)
                reveal(*item, false);
        }
        m_line = head.number(SheetRow::WindowHintItem) > 0 ? laidOut(head.number(SheetRow::WindowHintItem)) : NULL;
        // The achievements of WoG tell their line in a field to write in.
        if (m_line && m_line->type != WindowItem::Text && m_line->type != WindowItem::Entry)
            m_line = NULL;
        // The table has a filler where nothing is told yet.
        tellHint();
    }

    virtual ~ScriptWindow()
    {
        if (status == VISIBLE)
            gpWindowManager->RemoveWindow(this);
        for (unsigned i = 0; i < m_items.size(); ++i)
            delete m_items[i];
    }

    WindowItem* item(unsigned number) { return number < m_items.size() ? m_items[number] : NULL; }
    // Items of a layout can share a number, such as a picture and its caption.
    // `types` picks one of them, a bit for each type.
    WindowItem* laidOut(int number, unsigned types = ~0u)
    {
        for (unsigned i = 0; i < m_items.size(); ++i)
            if (m_items[i]->layout == number && (types >> m_items[i]->type & 1))
                return m_items[i];
        return NULL;
    }
    bool rightClicked() const { return m_right; }
    void changed() { m_changed = true; }
    bool doubled() const { return m_doubled; }
    void figure(WindowItem* item) { m_figures.push_back(item); }
    void hintLine(WindowItem* item, bool foot)
    {
        m_line = item;
        if (foot)
            addHintFoot();
    }
    void hinted(const WindowItem* item)
    {
        if (item == m_hovered)
            tellHint();
        m_changed = true;
    }
    bool shown() const { return status == VISIBLE; }

    WindowItem* add(WindowItem::Type type, int x, int y, int w, int h)
    {
        if (m_items.size() >= MostLaidOut)
            return NULL;
        WindowItem* item = new WindowItem;
        item->window = this;
        item->number = m_items.size();
        item->type = type;
        item->x = x;
        item->y = y;
        item->width = w;
        item->height = h;
        item->color = font::PRIMARY;
        item->letters = CatalogTextSizeMedium;
        item->clickable = type == WindowItem::Label || type == WindowItem::Button || type == WindowItem::List;
        item->visible = item->enabled = true;
        item->inspectable = false;
        item->layout = NotSet;
        item->marked = item->top = 0;
        item->flag = NO_PLAYER;
        item->pictured = false;
        m_items.push_back(item);
        m_changed = true;
        return item;
    }

    void part(widget* one) { append(one); }
    void edge(const WindowItem& item)
    {
        outline(item.x, item.y, item.width, item.height, item.id(WindowItem::Edge), dull());
    }
    // A frame marks what it surrounds and leaves the mouse to it.
    void thin(const WindowItem& item)
    {
        outline(item.x, item.y, item.width, item.height, item.id(WindowItem::Main), dull());
        find(item, WindowItem::Main)->send_message(widget::WIDGET_CLEAR_STATUS, widget::WIDGET_ACTIVE);
    }

    // The rows are widgets for as long as the window lives. Only the
    // slider comes and goes with the number of rows.
    void buildList(WindowItem& item)
    {
        edge(item);
        const int span = item.width - WindowItem::SliderPixels;
        outline(item.x + 1, item.y + 1, span - 2, WindowItem::RowPixels, item.id(WindowItem::Mark), yellow());
        for (int i = 0; i < item.inSight(); ++i)
            append(new textWidget(item.x + 6, item.y + 1 + i * WindowItem::RowPixels, span - 10, WindowItem::RowPixels, "",
                                  "smalfont.fnt", font::PRIMARY, item.id(WindowItem::Row + i),
                                  font::LEFT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
        slider* bar = new slider(item.x + item.width - WindowItem::SliderPixels, item.y, WindowItem::SliderPixels,
                                 item.height, item.id(WindowItem::Slider), 1, scrolled, slider::BROWN);
        append(bar);
        fillList(item);
    }

    void fillList(WindowItem& item)
    {
        slider* bar = static_cast<slider*>(GetWidget(item.id(WindowItem::Slider)));
        bar->SetResolution(item.highestTop() + 1);
        bar->set_visible(item.visible && item.highestTop() > 0);
        if (item.marked > int(item.rows.size()))
            item.marked = 0;
        scroll(item, item.top);
        bar->SetState(item.top);
    }

    void markRow(WindowItem& item, int row)
    {
        item.marked = row;
        int top = item.top;
        if (row && row - 1 < top)
            top = row - 1;
        else if (row && row > top + item.inSight())
            top = row - item.inSight();
        scroll(item, top);
        static_cast<slider*>(GetWidget(item.id(WindowItem::Slider)))->SetState(item.top);
    }

    widget* find(const WindowItem& item, int part) { return GetWidget(item.id(part)); }

    void place(WindowItem& item, int x, int y)
    {
        for (int i = 0; i < WindowItem::Parts; ++i)
            if (widget* one = find(item, i)) {
                one->x = short(one->x + x - item.x);
                one->y = short(one->y + y - item.y);
            }
        item.x = x;
        item.y = y;
        m_changed = true;
    }

    void reveal(WindowItem& item, bool shown)
    {
        item.visible = shown;
        for (int i = 0; i < WindowItem::Parts; ++i)
            if (widget* one = find(item, i))
                one->set_visible(shown);
        if (item.type == WindowItem::List)
            fillList(item);
        if (item.type == WindowItem::Outline)
            find(item, WindowItem::Main)->send_message(widget::WIDGET_CLEAR_STATUS, widget::WIDGET_ACTIVE);
        m_changed = true;
    }

    void enableItem(WindowItem& item, bool on)
    {
        item.enabled = on;
        for (int i = 0; i < WindowItem::Parts; ++i)
            if (widget* one = find(item, i))
                one->enable(on);
        m_changed = true;
    }

    void cancelButton() { m_cancel = true; }

    virtual int handle_message(message& msg)
    {
        if (const int steps = takeWheel()) {
            int mouseX, mouseY;
            gpMouseManager->MouseCoords(mouseX, mouseY);
            WindowItem* list = itemOf(findWidget(mouseX, mouseY));
            if (list && list->type == WindowItem::List) {
                scroll(*list, list->top - steps);
                static_cast<slider*>(find(*list, WindowItem::Slider))->SetState(list->top);
                DrawWindow(true);
            }
        }
        if (msg.id == MESSAGE_KEY_DOWN)
            for (unsigned i = 0; i < m_items.size(); ++i) {
                const WindowItem& one = *m_items[i];
                if (one.clickable && one.enabled && one.visible &&
                    std::find(one.keys.begin(), one.keys.end(), int(msg.codeX)) != one.keys.end())
                    return finishWait(msg, itemOf(one.id(WindowItem::Main)), false);
            }
        if (msg.id == MESSAGE_KEY_DOWN && msg.codeX == KEYCODE_ESCAPE && !m_cancel)
            return finishWait(msg, NULL);
        if (msg.id == MESSAGE_MOUSE_MOVE && m_line)
            hover(msg.mouseX, msg.mouseY);
        animate();
        WindowItem* item = msg.id == MESSAGE_WIDGET ? itemOf(msg.codeY) : NULL;
        if (!item)
            return MESSAGE_DISPATCH_CONSUME;
        if (msg.codeX == widget::WIDGET_RIGHT_SELECT && item->inspectable)
            return finishWait(msg, item, true, true);
        if (msg.codeX == widget::WIDGET_RIGHT_SELECT && !item->help.empty()) {
            explain(*item);
            return MESSAGE_DISPATCH_CONSUME;
        }
        const bool clickable = item->clickable || touched(msg.codeY)->clickable;
        if (msg.codeX != widget::WIDGET_DESELECT || !clickable || !item->enabled)
            return MESSAGE_DISPATCH_CONSUME;
        if (item->type == WindowItem::List) {
            const int part = msg.codeY - item->id(WindowItem::Row);
            const int row = item->top + part + 1;
            if (part < 0 || row > int(item->rows.size()))
                return MESSAGE_DISPATCH_CONSUME;
            markRow(*item, row);
        }
        if (item->type == WindowItem::List || item->type == WindowItem::Label)
            clickSound();
        return finishWait(msg, item);
    }

    void reveal()
    {
        if (status != VISIBLE) {
            m_cursor.reset(new ArrowCursor);
            gpWindowManager->AddWindow(this, APPEND_PRIORITY, true);
        } else if (m_changed) {
            DrawWindow(true);
        }
        m_changed = false;
    }

    // The item that was clicked, NULL after Escape.
    WindowItem* wait()
    {
        reveal();
        m_clicked = NULL;
        m_asleep = true;
        takeWheel();
        ScriptWindow* outer = s_waiting;
        s_waiting = this;
        gpWindowManager->DoDialog(NULL, relay);
        s_waiting = outer;
        return m_clicked;
    }

    // Beside the mouse, for as long as the right button is down.
    void peek()
    {
        placeAtClick(width, height, x, y);
        gpWindowManager->DoQuickView(this);
        m_changed = false;
    }

    // The numbers of widgets end below those of the frame, see WindowItem::id.
    enum { MostLaidOut = 700 };
};

ScriptWindow* ScriptWindow::s_waiting;

namespace {
enum { MostWindows = 8, ItemBase = 1024 };
std::vector<ScriptWindow*> s_windows;
int s_serial;

int given(Call& c, const WindowItem* item)
{
    return item ? number(c, item->window->serial * ItemBase + item->number) : fault(c, "a window holds at most 700 items");
}

bool inside(const ScriptWindow& self, int x, int y, int w, int h)
{
    return x >= 0 && y >= 0 && w > 0 && h > 0 && w <= self.width && h <= self.height &&
        x <= self.width - w && y <= self.height - h;
}

const char outside[] = "the item does not fit into the window";

bool isSprite(const char* name)
{
    const int size = strlen(name);
    return size > 4 && !compareIgnoringCase(name + size - 4, ".def");
}

// The name of a file without a folder.
bool plainName(const char* name)
{
    return *name && strlen(name) < 16 && !strpbrk(name, "\\/:*?\"<>|");
}

const unsigned middle = font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;

int addButton(ScriptWindow& self, Call& c, const char* name, int key)
{
    CSprite* sprite = ResourceManager::GetSprite(name);
    const int w = sprite->GetWidth(), h = sprite->GetHeight();
    ResourceManager::Dispose(sprite);
    if (!inside(self, c.args[0], c.args[1], w, h))
        return fault(c, outside);
    WindowItem* item = self.add(WindowItem::Button, c.args[0], c.args[1], w, h);
    if (item) {
        item->picture = name;
        self.part(new button(item->x, item->y, w, h, item->id(WindowItem::Main), name, button::eButtonNormal,
                             button::eButtonSelected, false, key));
        if (key == KEYCODE_ESCAPE)
            self.cancelButton();
    }
    return given(c, item);
}

}

WindowScope::WindowScope() : m_open(s_windows.size()) {}

WindowScope::~WindowScope()
{
    while (s_windows.size() > m_open) {
        delete s_windows.back();
        s_windows.pop_back();
    }
}

ScriptWindow* findWindow(int id)
{
    for (unsigned i = 0; i < s_windows.size(); ++i)
        if (s_windows[i]->serial == id)
            return s_windows[i];
    return NULL;
}

WindowItem* findItem(int id)
{
    ScriptWindow* window = findWindow(id / ItemBase);
    return window ? window->item(id % ItemBase) : NULL;
}

static int openWindow(Call& c, const playerData* player)
{
    enum { Least = 128 };
    if (c.args[0] < Least || c.args[1] < Least || c.args[0] > LAYOUT_WIDTH || c.args[1] > LAYOUT_HEIGHT)
        return fault(c, "a window has at least 128 by 128 pixels and at most 800 by 600");
    if (player ? !present(*player) : !facing())
        return refuse(c, "nobody is watching");
    if (s_windows.size() >= MostWindows)
        return refuse(c, "too many windows are open");
    ScriptWindow* window = new ScriptWindow(c.args[0], c.args[1], ++s_serial, player);
    s_windows.push_back(window);
    return number(c, window->serial);
}

int uiWindow(Call& c) { return openWindow(c, NULL); }
int playerWindow(playerData& self, Call& c) { return openWindow(c, &self); }

int uiLayout(Call& c)
{
    if (!plainName(c.text))
        return fault(c, "a layout is the name of a file without a folder");
    if (!facing())
        return refuse(c, "nobody is watching");
    if (s_windows.size() >= MostWindows)
        return refuse(c, "too many windows are open");
    if (!ResourceManager::PointToBitmapResource(c.text))
        return refuse(c, "the file is not installed");
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(c.text);
    const int at = layoutRow(sheet, c.args[1]);
    ScriptWindow* window = at < 0 ? NULL : new ScriptWindow(c.text, sheet, at, c.args[2] == 0, ++s_serial);
    ResourceManager::Dispose(sheet);
    if (!window)
        return fault(c, "the file has no window with this number");
    s_windows.push_back(window);
    return number(c, window->serial);
}

int windowPart(ScriptWindow& self, Call& c)
{
    WindowItem* item = self.laidOut(c.args[0]);
    return handle(c, item ? self.serial * ItemBase + item->number : -1);
}

int windowRight(ScriptWindow& self, Call& c) { return number(c, self.rightClicked()); }

int windowShow(ScriptWindow& self, Call& c)
{
    if (!watching())
        return refuse(c, "nobody is watching");
    if (s_windows.back() != &self)
        return fault(c, "a newer window is open, close it first");
    self.reveal();
    return Done;
}

int windowPeek(ScriptWindow& self, Call& c)
{
    if (!watching())
        return refuse(c, "nobody is watching");
    if (s_windows.back() != &self || self.shown())
        return fault(c, "only a new window can be a popup");
    self.peek();
    return Done;
}

int windowWidth(ScriptWindow& self, Call& c) { return number(c, self.width); }
int windowHeight(ScriptWindow& self, Call& c) { return number(c, self.height); }

int windowText(ScriptWindow& self, Call& c)
{
    if (!inside(self, c.args[0], c.args[1], c.args[2], c.args[3]))
        return fault(c, outside);
    WindowItem* item = self.add(WindowItem::Text, c.args[0], c.args[1], c.args[2], c.args[3]);
    if (item)
        self.part(new textWidget(item->x, item->y, item->width, item->height, colorTags(c.text).c_str(), "medfont.fnt",
                                 font::PRIMARY, item->id(WindowItem::Main), middle));
    return given(c, item);
}

int windowPicture(ScriptWindow& self, Call& c)
{
    if (!plainName(c.text))
        return fault(c, "a picture is the name of a file without a folder");
    const bool sprite = isSprite(c.text);
    if (!havePicture("of a rule", c.text, sprite))
        return refuse(c, "the picture is missing");
    widget* one = sprite ? static_cast<widget*>(new iconWidget(0, 0, 0, 0, 0, c.text))
        : new PictureItem(0, 0, 0, 0, 0, c.text, widget::BITMAP_BORDER);
    int w = one->GetRealWidth(), h = one->GetRealHeight();
    if (const ModPicture* picture = sprite ? NULL : ResourceManager::GetModPicture(c.text)) {
        w = picture->width;
        h = picture->height;
    }
    if (!inside(self, c.args[0], c.args[1], w, h)) {
        delete one;
        return fault(c, outside);
    }
    WindowItem* item = self.add(sprite ? WindowItem::Icon : WindowItem::Picture, c.args[0], c.args[1], w, h);
    if (!item) {
        delete one;
        return given(c, item);
    }
    item->picture = c.text;
    one->id = short(item->id(WindowItem::Main));
    one->x = short(item->x);
    one->y = short(item->y);
    one->width = short(w);
    one->height = short(h);
    self.part(one);
    return given(c, item);
}

int windowIcon(ScriptWindow& self, Call& c)
{
    std::vector<type_dialog_resource> shown;
    c.list[0] = c.args[2];
    c.list[1] = c.args[3];
    c.listc = 2;
    if (!pictures(c, shown))
        return fault(c, "this picture is not in the catalog");
    type_dialog_icon icon;
    icon.set(shown[0].resource, shown[0].qualifier);
    if (!havePicture("of a rule", icon.m_spriteName.c_str(), true))
        return refuse(c, "the picture is missing");
    iconWidget* one = new iconWidget(c.args[0], c.args[1], 0, 0, 0, icon.m_spriteName.c_str(), icon.m_spriteFrameIndex);
    const int w = one->GetRealWidth(), h = one->GetRealHeight();
    WindowItem* item = NULL;
    const bool fits = inside(self, c.args[0], c.args[1], w, h);
    if (fits)
        item = self.add(WindowItem::Icon, c.args[0], c.args[1], w, h);
    if (!item) {
        delete one;
        return fits ? given(c, item) : fault(c, outside);
    }
    item->picture = icon.m_spriteName;
    one->id = short(item->id(WindowItem::Main));
    one->width = short(w);
    one->height = short(h);
    self.part(one);
    return given(c, item);
}

int windowButton(ScriptWindow& self, Call& c)
{
    if (!plainName(c.text) || !isSprite(c.text))
        return fault(c, "a button is drawn by a .def file");
    if (c.args[3] < 0 || c.args[3] > KEYCODE_F12)
        return fault(c, "unknown key, see the catalog");
    if (!havePicture("of a rule", c.text, true))
        return refuse(c, "the picture is missing");
    return addButton(self, c, c.text, c.args[3]);
}

int windowOkay(ScriptWindow& self, Call& c) { return addButton(self, c, "iOkay.def", KEYCODE_ENTER); }
int windowCancel(ScriptWindow& self, Call& c) { return addButton(self, c, "iCancel.def", KEYCODE_ESCAPE); }

int windowLabel(ScriptWindow& self, Call& c)
{
    enum { Height = 22 };
    if (!inside(self, c.args[0], c.args[1], c.args[2], Height))
        return fault(c, outside);
    WindowItem* item = self.add(WindowItem::Label, c.args[0], c.args[1], c.args[2], Height);
    if (item) {
        self.edge(*item);
        self.part(new bitmapBackedTextWidget(item->x + 1, item->y + 1, item->width - 2, Height - 2, c.text, "smalfont.fnt",
                                             "AdRollvr.pcx", font::PRIMARY, item->id(WindowItem::Main), middle,
                                             widget::TEXT_WIDGET));
    }
    return given(c, item);
}

int windowList(ScriptWindow& self, Call& c)
{
    enum { Narrowest = 64, MostRows = 1000 };
    std::vector<std::string> rows;
    splitRows(c.text, rows);
    if (!inside(self, c.args[0], c.args[1], c.args[2], c.args[3]) || c.args[2] < Narrowest ||
        c.args[3] < WindowItem::RowPixels)
        return fault(c, outside);
    if (rows.size() > MostRows)
        return fault(c, "a list has at most 1000 rows");
    WindowItem* item = self.add(WindowItem::List, c.args[0], c.args[1], c.args[2], c.args[3]);
    if (item) {
        item->rows.swap(rows);
        self.buildList(*item);
    }
    return given(c, item);
}

int windowEntry(ScriptWindow& self, Call& c)
{
    enum { Height = 20, Narrowest = 32, Longest = 250 };
    if (!inside(self, c.args[0], c.args[1], c.args[2], Height) || c.args[2] < Narrowest)
        return fault(c, outside);
    if (c.args[3] < 1 || c.args[3] > Longest)
        return fault(c, "a line holds 1 to 250 characters");
    WindowItem* item = self.add(WindowItem::Entry, c.args[0], c.args[1], c.args[2], Height);
    if (item) {
        self.edge(*item);
        textEntryWidget* field = new textEntryWidget(item->x + 2, item->y + 1, item->width - 4, Height - 2, c.args[3] + 1,
                                                     "", "medfont.fnt", font::PRIMARY,
                                                     font::LEFT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, NULL, 0,
                                                     item->id(WindowItem::Main), 0, textEntryWidget::READ_TYPE_INSET, 0, 0);
        field->type = textEntryWidget::DISPLAY_TYPE_SCROLLED;
        self.part(field);
        self.SetFocus(item->id(WindowItem::Main));
        field->SetAutoDraw(true);
    }
    return given(c, item);
}

int windowOutline(ScriptWindow& self, Call& c)
{
    if (!inside(self, c.args[0], c.args[1], c.args[2], c.args[3]))
        return fault(c, outside);
    WindowItem* item = self.add(WindowItem::Outline, c.args[0], c.args[1], c.args[2], c.args[3]);
    if (item)
        self.thin(*item);
    return given(c, item);
}

int windowCreature(ScriptWindow& self, Call& c)
{
    enum { Width = 100, Height = 130 };
    if (!unitAvailable(c.args[2]))
        return fault(c, "unknown creature");
    if (!inside(self, c.args[0], c.args[1], Width, Height))
        return fault(c, outside);
    WindowItem* item = self.add(WindowItem::Figure, c.args[0], c.args[1], Width, Height);
    if (item) {
        const TCreatureTypeTraits& t = akCreatureTypeTraits[c.args[2]];
        const int town = Catalog::creatureCommander(c.args[2]) ? Catalog::creatureCommanderFaction(c.args[2]) : int(t.townType);
        self.part(new bitmapBorder(item->x, item->y, Width, Height, item->id(WindowItem::Edge),
                                   CreatureBackgroundNames[town + 1], widget::BITMAP_BORDER));
        self.part(new iconWidget(item->x, item->y, Width, Height, item->id(WindowItem::Main), t.m_sprite_name, 0, cs_walk,
                                 false, 0, widget::ICON_WIDGET_CREATURE));
        self.figure(item);
    }
    return given(c, item);
}

int windowHintLine(ScriptWindow& self, Call& c)
{
    enum { Height = 18 };
    if (!inside(self, c.args[0], c.args[1], c.args[2], Height))
        return fault(c, outside);
    WindowItem* item = self.add(WindowItem::HintLine, c.args[0], c.args[1], c.args[2], Height);
    if (item) {
        // At the foot of a window the frame has a place for the line.
        const bool foot = self.height - (item->y + Height) <= 8;
        if (foot)
            self.part(new textWidget(item->x, item->y, item->width, Height, "", "smalfont.fnt", font::PRIMARY,
                                     item->id(WindowItem::Main), middle));
        else
            self.part(new bitmapBackedTextWidget(item->x, item->y, item->width, Height, "", "smalfont.fnt", "AdRollvr.pcx",
                                                 font::PRIMARY, item->id(WindowItem::Main), middle, widget::TEXT_WIDGET));
        self.hintLine(item, foot);
    }
    return given(c, item);
}

int windowDoubled(ScriptWindow& self, Call& c) { return number(c, self.doubled()); }

int windowWait(ScriptWindow& self, Call& c)
{
    if (self.player ? !present(*self.player) : !watching())
        return refuse(c, "nobody is watching");
    if (s_windows.back() != &self)
        return fault(c, "a newer window is open, close it first");
    WindowItem* clicked = self.wait();
    return clicked ? given(c, clicked) : refuse(c, "the player left the window");
}

int windowClose(ScriptWindow& self, Call&)
{
    // A window that was opened later lies over this one.
    for (;;) {
        ScriptWindow* top = s_windows.back();
        const bool last = top == &self;
        s_windows.pop_back();
        delete top;
        if (last)
            return Done;
    }
}

// ----------------------------------------------------------- items in a window

enum { Texts = 1 << WindowItem::Text | 1 << WindowItem::Label | 1 << WindowItem::Entry, Lists = 1 << WindowItem::List,
       Pictures = 1 << WindowItem::Picture | 1 << WindowItem::Icon, Frames = 1 << WindowItem::Icon | 1 << WindowItem::Button };

// The item itself, or in a layout the one with the same number that is of
// these types.
static WindowItem& among(WindowItem& self, unsigned types)
{
    WindowItem* other = self.layout < 0 || (types >> self.type & 1) ? NULL : self.window->laidOut(self.layout, types);
    return other ? *other : self;
}

static textWidget* textOf(WindowItem& self)
{
    WindowItem& item = among(self, Texts);
    return Texts >> item.type & 1 ? static_cast<textWidget*>(item.window->find(item, WindowItem::Main)) : NULL;
}

// A layout of a mod can hold another kind of item than a rule expects. The
// change is left out then, and the log tells.
static int misfit(const WindowItem& self, Call& c, const char* why)
{
    if (self.layout < 0)
        return fault(c, why);
    char line[128];
    sprintf(line, "Item %d of a layout: %s", self.layout, why);
    report(line);
    return refuse(c, why);
}

int itemText(WindowItem& self, Call& c)
{
    if (self.type == WindowItem::List) {
        std::string all;
        for (unsigned i = 0; i < self.rows.size(); ++i)
            all += (i ? "\n" : "") + self.rows[i];
        return words(c, all.c_str());
    }
    const textWidget* text = textOf(self);
    return text ? words(c, text->Text.c_str()) : fault(c, "this item has no text");
}

int itemTextSet(WindowItem& self, Call& c)
{
    if (self.type == WindowItem::List) {
        splitRows(c.text, self.rows, '\n');
        self.window->fillList(self);
        return Done;
    }
    textWidget* text = textOf(self);
    if (text)
        text->SetText(self.type == WindowItem::Entry ? c.text : colorTags(c.text).c_str());
    else if (self.type == WindowItem::Button)
        static_cast<button*>(self.window->find(self, WindowItem::Main))->SetText(c.text);
    else
        return misfit(self, c, "this item has no text");
    self.window->changed();
    return Done;
}

int itemFrame(WindowItem& self, Call& c)
{
    WindowItem& item = among(self, Frames);
    if (item.type != WindowItem::Icon)
        return fault(c, "only a .def picture has frames");
    return number(c, static_cast<iconWidget*>(item.window->find(item, WindowItem::Main))->Frame);
}

int itemFrameSet(WindowItem& self, Call& c)
{
    WindowItem& item = among(self, Frames);
    if (item.type != WindowItem::Icon && item.type != WindowItem::Button)
        return misfit(self, c, "only a .def picture has frames");
    CSprite* sprite = ResourceManager::GetSprite(item.picture.c_str());
    const int frames = sprite->GetNumFrames();
    ResourceManager::Dispose(sprite);
    if (unsigned(c.args[0]) >= unsigned(frames))
        return misfit(self, c, "the picture has no such frame");
    widget* one = item.window->find(item, WindowItem::Main);
    if (item.type == WindowItem::Icon)
        static_cast<iconWidget*>(one)->SetIconFrame(c.args[0]);
    else
        static_cast<button*>(one)->SetFrames(c.args[0], min(c.args[0] + 1, frames - 1));
    item.window->changed();
    return Done;
}

int itemPicture(WindowItem& self, Call& c) { return words(c, among(self, Pictures).picture.c_str()); }

int itemPictureSet(WindowItem& self, Call& c)
{
    WindowItem& item = among(self, Pictures);
    const bool sprite = item.type != WindowItem::Picture;
    if (sprite && item.type != WindowItem::Icon && item.type != WindowItem::Button)
        return misfit(self, c, "this item is no picture");
    if (!plainName(c.text) || isSprite(c.text) != sprite)
        return misfit(self, c, "a picture keeps its type, .def or .pcx");
    if (!havePicture("of a rule", c.text, sprite))
        return refuse(c, "the picture is missing");
    item.picture = c.text;
    item.window->find(item, WindowItem::Main)->send_message(sprite ? widget::WIDGET_SET_ICON_NAME
        : widget::WIDGET_SET_IMAGE, reinterpret_cast<intptr_t>(item.picture.c_str()));
    item.window->changed();
    return Done;
}

int itemX(WindowItem& self, Call& c) { return number(c, self.x); }
int itemY(WindowItem& self, Call& c) { return number(c, self.y); }

int itemXSet(WindowItem& self, Call& c)
{
    if (!inside(*self.window, c.args[0], self.y, self.width, self.height))
        return fault(c, outside);
    self.window->place(self, c.args[0], self.y);
    return Done;
}

int itemYSet(WindowItem& self, Call& c)
{
    if (!inside(*self.window, self.x, c.args[0], self.width, self.height))
        return fault(c, outside);
    self.window->place(self, self.x, c.args[0]);
    return Done;
}

int itemCentered(WindowItem& self, Call& c)
{
    const textWidget* text = textOf(self);
    return text ? number(c, (text->Justify & font::CENTER_JUSTIFIED) != 0) : fault(c, "this item has no text");
}

int itemCenteredSet(WindowItem& self, Call& c)
{
    textWidget* text = textOf(self);
    if (!text)
        return fault(c, "this item has no text");
    text->Justify = (c.args[0] ? font::CENTER_JUSTIFIED : font::LEFT_JUSTIFIED) | font::VERT_CENTER_JUSTIFIED;
    self.window->changed();
    return Done;
}

int itemColor(WindowItem& self, Call& c) { return number(c, self.color); }

int itemColorSet(WindowItem& self, Call& c)
{
    textWidget* text = textOf(self);
    if (!text || c.args[0] < 0 || c.args[0] > 255)
        return fault(c, "only a text has a color from 0 to 255");
    self.color = c.args[0];
    text->SetColor(font::TColor(c.args[0]));
    self.window->changed();
    return Done;
}

static const char* const s_letters[] = { "smalfont.fnt", "medfont.fnt", "bigfont.fnt" };

int itemSize(WindowItem& self, Call& c)
{
    const textWidget* text = textOf(self);
    return text ? number(c, self.letters) : fault(c, "this item has no text");
}

int itemSizeSet(WindowItem& self, Call& c)
{
    textWidget* text = textOf(self);
    if (!text || c.args[0] < CatalogTextSizeSmall || c.args[0] > int(sizeof(s_letters) / sizeof(s_letters[0])))
        return fault(c, "a text has the size 1 to 3");
    self.letters = c.args[0];
    font* before = text->Font;
    text->Font = ResourceManager::GetFont(s_letters[c.args[0] - 1]);
    ResourceManager::Dispose(before);
    self.window->changed();
    return Done;
}

int itemVisible(WindowItem& self, Call& c) { return number(c, self.visible); }
int itemVisibleSet(WindowItem& self, Call& c)
{
    WindowItem* item;
    for (unsigned i = 0; (item = self.window->item(i)) != NULL; ++i)
        if (item == &self || (self.layout >= 0 && item->layout == self.layout))
            self.window->reveal(*item, c.args[0] != 0);
    return Done;
}

int itemEnabled(WindowItem& self, Call& c) { return number(c, self.enabled); }
int itemEnabledSet(WindowItem& self, Call& c)
{
    WindowItem* item;
    for (unsigned i = 0; (item = self.window->item(i)) != NULL; ++i)
        if (item == &self || (self.layout >= 0 && item->layout == self.layout))
            self.window->enableItem(*item, c.args[0] != 0);
    return Done;
}

int itemClickable(WindowItem& self, Call& c) { return number(c, self.clickable); }
int itemClickableSet(WindowItem& self, Call& c)
{
    self.clickable = c.args[0] != 0;
    return Done;
}

int itemRow(WindowItem& self, Call& c)
{
    return self.type == WindowItem::List ? number(c, self.marked) : fault(c, "only a list has rows");
}

int itemRowSet(WindowItem& self, Call& c)
{
    if (self.type != WindowItem::List || unsigned(c.args[0]) > self.rows.size())
        return fault(c, "this item has no such row");
    self.window->markRow(self, c.args[0]);
    return Done;
}

int itemInspectable(WindowItem& self, Call& c) { return number(c, self.inspectable); }
int itemInspectableSet(WindowItem& self, Call& c)
{
    self.inspectable = c.args[0] != 0;
    return Done;
}

int itemWidth(WindowItem& self, Call& c) { return number(c, self.width); }
int itemHeight(WindowItem& self, Call& c) { return number(c, self.height); }

int itemWidthSet(WindowItem& self, Call& c)
{
    if (self.type == WindowItem::List || !inside(*self.window, self.x, self.y, c.args[0], self.height))
        return fault(c, outside);
    self.width = c.args[0];
    self.window->find(self, WindowItem::Main)->width = short(self.width);
    self.window->changed();
    return Done;
}

int itemHeightSet(WindowItem& self, Call& c)
{
    if (self.type == WindowItem::List || !inside(*self.window, self.x, self.y, self.width, c.args[0]))
        return fault(c, outside);
    self.height = c.args[0];
    self.window->find(self, WindowItem::Main)->height = short(self.height);
    self.window->changed();
    return Done;
}

int itemHelp(WindowItem& self, Call& c) { return words(c, self.help.c_str()); }
int itemHelpSet(WindowItem& self, Call& c)
{
    self.help = c.text;
    return Done;
}

int itemPictured(WindowItem& self, Call& c) { return number(c, self.pictured); }
int itemPicturedSet(WindowItem& self, Call& c)
{
    if (self.type != WindowItem::Icon)
        return fault(c, "only a .def picture can be explained with itself");
    self.pictured = c.args[0] != 0;
    return Done;
}

int itemHint(WindowItem& self, Call& c) { return words(c, self.hint.c_str()); }
int itemHintSet(WindowItem& self, Call& c)
{
    self.hint = c.text;
    self.window->hinted(&self);
    return Done;
}

int itemFlush(WindowItem& self, Call& c)
{
    const textWidget* text = textOf(self);
    return text ? number(c, (text->Justify & font::RIGHT_JUSTIFIED) != 0) : fault(c, "this item has no text");
}

int itemFlushSet(WindowItem& self, Call& c)
{
    textWidget* text = textOf(self);
    if (!text)
        return fault(c, "this item has no text");
    text->Justify = (c.args[0] ? font::RIGHT_JUSTIFIED : font::LEFT_JUSTIFIED) | font::VERT_CENTER_JUSTIFIED;
    self.window->changed();
    return Done;
}

int itemFlag(WindowItem& self, Call& c) { return number(c, self.flag); }
int itemFlagSet(WindowItem& self, Call& c)
{
    if (self.type != WindowItem::Picture || unsigned(c.args[0]) >= kNumPlayers)
        return fault(c, "a .pcx picture takes on the colors of a player 0 to 7");
    self.flag = c.args[0];
    static_cast<PictureItem*>(self.window->find(self, WindowItem::Main))->SetPlayerPaletteColors(self.flag);
    self.window->changed();
    return Done;
}

int itemPress(WindowItem& self, Call& c)
{
    if (c.args[0] <= 0 || c.args[0] > KEYCODE_F12)
        return fault(c, "unknown key, see the catalog");
    self.keys.push_back(c.args[0]);
    return Done;
}

}
}
