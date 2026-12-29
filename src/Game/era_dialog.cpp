#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "advmgr.h"
#include "adventuremapwindow.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "townmgr.h"
#include "swapmgr.h"
#include "global.h"
#include "hero.h"
#include "border.h"
#include "button.h"
#include "palette.h"
#include "dialogbox.h"
#include "resourcemanager.h"
#include "textscroller.h"
#include "kb.h"
#include "message.h"
#include "text.h"
#include "textntry.h"
#include "winmgr.h"
#include "mousemgr.h"
#include "era.h"
#include "era_skills.h"
#include "era_classes.h"
#include "era_bank.h"
#include "era_dialog.h"
#include "era_window.h"
#include "bridge.h"
#include "state.h"
#include "inputmgr.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "era_creatures.h"
#include "spelldefs.h"

#include <string.h>
#include <stdlib.h>

namespace Era {
// Keep ERA choices and input fields inside the same native frame.
// +-------------------+     +-------------------+
// |      Prompt       |     |       Title       |
// |   [ OK ] Label    |     |       Prompt      |
// |   [ OK ] Label    |     |   [___________]   |
// |     [Cancel]      |     |  [ OK ] [Cancel]  |
// +-------------------+     +-------------------+
class MenuDialog : public TDialogBox {
protected:
    enum { Margin = 24, ButtonWidth = 64, ButtonHeight = 32, Gap = 12,
           RowSpace = 8, Footer = 64, MaxWidth = 9 * EDGE_SIZE };

    MenuDialog() : TDialogBox(SAVEBACK | DIALOG | DROP_SHADOW) {}

    void append(widget* item)
    {
        Widgets.push_back(item);
        AddWidget(item, -1);
    }

    // The frame is built from whole 64-pixel tiles. Size it before
    // centering the window so the rounding leaves equal margins.
    static int tiled(int size)
    {
        return (size + EDGE_SIZE - 1) / EDGE_SIZE * EDGE_SIZE;
    }

    static int frameWidth(int contentWidth)
    {
        return max(5 * EDGE_SIZE, min(MaxWidth, tiled(contentWidth + 2 * Margin)));
    }

    void centerFrame(int panelWidth, int contentHeight)
    {
        int panelHeight = min(tiled(Margin + contentHeight + Footer), SCREEN_HEIGHT / EDGE_SIZE * EDGE_SIZE);
        Setup((SCREEN_WIDTH - panelWidth) / 2, (SCREEN_HEIGHT - panelHeight) / 2,
              panelWidth, panelHeight);
    }

    void messageText(const char* text, int top, int space, int textHeight, font::TColor color, int id)
    {
        int span = width - 2 * Margin;
        if (textHeight > space)
            append(new type_text_scroller(text, Margin, top, span, space, "medfont.fnt", color, slider::BROWN));
        else
            append(new textWidget(Margin, top, span, space, text, "medfont.fnt", color, id,
                                  font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    }

    void cancelButton(int center)
    {
        append(new button(center - ButtonWidth / 2, height - Footer + RowSpace + 1,
                          ButtonWidth, 30, DIALOG_RETURN_CANCEL, "iCancel.def", 0, 1, true,
                          KEYCODE_ESCAPE, 2));
    }
};

class ChoiceDialog : public MenuDialog {
    const char* const* m_details;
    int m_count;

public:
    // Eleven rows of one line each fill the tallest frame.
    enum { MaxRows = 11 };

    ChoiceDialog(const char* question, const char* const* options, int count,
                 const char* const* details)
        : m_details(details), m_count(count)
    {
        font* face = ResourceManager::GetFont("medfont.fnt");
        int longest = 0;
        int rowHeight = ButtonHeight + RowSpace;
        for (int i = 0; i < count; ++i) {
            if (!options[i])
                continue;
            int labelWidth = face->LongestLineWidth(options[i]);
            longest = max(longest, labelWidth);
            if (labelWidth > MaxWidth - 2 * Margin - ButtonWidth - Gap || strchr(options[i], '\n'))
                rowHeight = max(rowHeight, 2 * face->fs.height + RowSpace);
        }

        // Center the button and label columns as a unit. Short labels
        // start just as close to their buttons as the longest one.
        int rowWidth = ButtonWidth + Gap + longest;
        int promptWidth = question ? face->LongestLineWidth(question) : 0;
        int panelWidth = frameWidth(max(rowWidth, promptWidth));
        int questionWidth = panelWidth - 2 * Margin;
        int lines = question ? face->LineLength(question, questionWidth) : 0;
        int textHeight = max(1, lines) * face->fs.height;
        ResourceManager::Dispose(face);

        int rows = count * rowHeight;
        centerFrame(panelWidth, textHeight + RowSpace + rows);
        int first = height - Footer - rows;
        messageText(question, Margin, first - Margin - RowSpace, textHeight, font::HEADING, 100);

        int buttonX = max(Margin, (panelWidth - rowWidth) / 2);
        int labelX = buttonX + ButtonWidth + Gap;
        for (int row = 0; row < count; ++row) {
            int top = first + rowHeight * row;
            append(new button(buttonX, top + (rowHeight - ButtonHeight) / 2, ButtonWidth, ButtonHeight,
                              500 + row, "iOk6432.def", 0, 1, true, 2 + row, 2));
            append(new textWidget(labelX, top, panelWidth - Margin - labelX, rowHeight,
                                  options[row], "medfont.fnt", font::PRIMARY, 101 + row,
                                  font::LEFT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
        }
        cancelButton(width / 2);
    }

    virtual int handle_message(message& msg)
    {
        if (m_details && msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_RIGHT_SELECT) {
            int index = msg.codeY - (msg.codeY >= 500 ? 500 : 101);
            if (index >= 0 && index < m_count && m_details[index]) {
                NormalDialog(m_details[index], NORMAL_DIALOG_POPUP, -1, -1,
                             -1, 0, -1, 0, -1, 0, -1, 0);
                return MESSAGE_DISPATCH_CONSUME;
            }
        }
        if (msg.id != MESSAGE_WIDGET || msg.codeX != widget::WIDGET_DESELECT ||
            (msg.codeY != DIALOG_RETURN_CANCEL && (msg.codeY < 500 || msg.codeY >= 500 + m_count)))
            return MESSAGE_DISPATCH_CONSUME;
        gpWindowManager->dialogReturn = msg.codeY;
        msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
};

int choose(const char* question, const char* const* choices, int count)
{
    return chooseDetails(question, choices, count, NULL);
}

int chooseDetails(const char* question, const char* const* choices, int count, const char* const* details)
{
    if (count < 1 || count > ChoiceDialog::MaxRows)
        return -1;
    ChoiceDialog dialog(question, choices, count, details);
    gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
    dialog.DoModal(false);
    int id = gpWindowManager->dialogReturn - 500;
    return id >= 0 && id < count ? id : -1;
}

// UN:R1 at 0x7313C4 calls 0x7126EA to redraw the two lists and the
// bottom panel. The camera and radar stay where they were.
void refreshMapLocators()
{
    if (!gpAdvManager || !gpAdvManager->advWindow)
        return;
    gpAdvManager->advWindow->UpdateHeroLocators();
    gpAdvManager->advWindow->UpdateTownLocators();
    gpAdvManager->UpdBottomView(true, true, true);
}

// UN:R2 at 0x7313CE calls 0x71274B. Even while the bank is open
// in town, the game draws the adventure map's resource bar.
void refreshMapResources()
{
    if (gpAdvManager && gpAdvManager->advWindow)
        gpAdvManager->advWindow->UpdateResourceDisplay(true, true);
}

// UN:R4 updates the row of town icons before painting the panorama.
void refreshTown()
{
    if (!gpTownManager || !gpTownManager->currTown || !gpTownManager->townWindow)
        return;
    gpTownManager->townWindow->UpdateTownLocators();
    gpTownManager->RedrawTownScreen();
}

// SN:D dispatches by the front window. For example, an adventure
// encounter can still own the map while an unrelated dialog covers it.
// The explicit UN:R commands above also run behind another window.
void refreshDialog()
{
    heroWindow* top = gpWindowManager ? gpWindowManager->TopWindow() : NULL;
    if (!top)
        return;
    if (gpAdvManager && top == gpAdvManager->advWindow)
        refreshMapLocators();
    else if (gpTownManager && top == gpTownManager->townWindow)
        refreshTown();
    else if (top == heroWin)
        refreshHero();
    else if (gpCombatManager && top == gpCombatManager->mainWindow) {
        if (!gpCombatManager->IsQuickCombat())
            gpCombatManager->PowEffect(eSpellEffectNone, 0);
    } else
        swapManager::RefreshMeeting(top);
}

// UN:R5/1/1 R7/0/1 holds the adventure hourglass even when a window opens.
// R7/0/0 R5/0/0 releases it and selects the default arrow.
void setMapWait(bool waiting)
{
    if (!gpMouseManager || gpMouseManager->status != baseManager::STATUS_ACTIVE)
        return;
    if (waiting)
        gpMouseManager->SetPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);
    gpMouseManager->ShowPointer(false);
    gpMouseManager->bNoChangePointer = waiting;
    if (!waiting)
        gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER, mouseManager::DEFAULT_SET);
}

void addPicture(std::vector<type_dialog_resource>& pictures, int kind, int number)
{
    type_dialog_resource one;
    one.resource = EGameResource(kind);
    one.qualifier = number;
    pictures.push_back(one);
}

// Bars of mithril. Without WoG's pictures the game has only small ones.
static void useBars(type_dialog_icon& icon, int number)
{
    icon.set(ABANDONED, number);
    CSprite* sprite = ResourceManager::GetSprite(icon.m_spriteName.c_str());
    const bool large = ABANDONED < sprite->GetNumFrames();
    ResourceManager::Dispose(sprite);
    if (large)
        return;
    icon.m_spriteName = "BoRes.def";
    icon.m_spriteFrameIndex = 8;
    sprite = ResourceManager::GetSprite(icon.m_spriteName.c_str());
    icon.m_spriteWidth = sprite->GetWidth() + 2;
    icon.m_spriteHeight = sprite->GetHeight() + 2;
    ResourceManager::Dispose(sprite);
}

// IF:Q uses Request3Pic (0x4F6C00), IF:N uses Display8Dialog (0x4F7D20).
int askPictures(const char* text, const std::vector<type_dialog_resource>& pictures, int type,
                const char (*captions)[24], PictureLayout layout)
{
    TNormalDialogInfo info;
    info.dialog_text = text;
    info.timeout = 0;
    info.x = info.y = DIALOG_CENTER;
    info.width = 256;
    info.height = 128;
    info.text_widget_x = layout == EightPictures ? 25 : 20;
    info.text_widget_y = 30;
    info.iMBType = type;
    info.iSpecial = NORMAL_DIALOG_NO_SPECIAL;
    for (int i = 0; i < TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT; ++i) {
        type_dialog_icon& icon = info.icons[i];
        if (i >= pictures.size()) {
            icon.set(const_no_resource, -1);
            continue;
        }
        const int number = pictures[i].qualifier;
        if (pictures[i].resource == ABANDONED)
            useBars(icon, number);
        else
            icon.set(pictures[i].resource, number);
        if (captions) {
            icon.m_text = captions[i];
            icon.m_textWidth = max(icon.m_spriteWidth, 50);
            icon.m_textHeight = captions[i][0] ? smallFont->fs.height : 0;
        }
    }
    CalculateNormalDialogSize(info);
    DoNormalDialog(info);
    return gpWindowManager->dialogReturn;
}

bool showPictures(const char* text, const std::vector<type_dialog_resource>& pictures, int kind,
                  PictureLayout layout)
{
    return askPictures(text, pictures, kind, NULL, layout) == DIALOG_RETURN_ACCEPT && kind == NORMAL_DIALOG_YESNO;
}

bool showPictures(const char* text, const std::vector<type_dialog_resource>& pictures, bool ask,
                  PictureLayout layout)
{
    return showPictures(text, pictures, int(ask ? NORMAL_DIALOG_YESNO : NORMAL_DIALOG_DEFAULT), layout);
}

bool validDialogPicture(int kind, int number)
{
    if (kind == RES_SPELL)
        return unsigned(number) < kNumSpells;
    if (kind == RES_ARTIFACT)
        return unsigned(number) < kNumArtifactTypes;
    if (kind == RES_MONSTER)
        return unitAvailable(number & 0xffff);
    if (kind == RES_SECONDARY_SKILL)
        return number >= 3 && number < 3 + 3 * kNumSecSkills;
    if (kind == RES_MANA)
        return number >= 0;
    if (kind >= RES_GOOD_LUCK && kind <= RES_BAD_MORALE)
        return unsigned(number) <= 3;
    return unsigned(kind) <= NUM_RESOURCES || kind == RES_EXPERIENCE ||
        (kind >= RES_PRIMARY_SKILL_ATTACK && kind <= RES_PRIMARY_SKILL_KNOWLEDGE);
}

// Inactive fields stay zero, including pictures after the stated count.
// Gold and other resource pictures may carry a negative price.
bool validPrompt(const Prompt& prompt)
{
    if (unsigned(prompt.count)>8 || (prompt.caption[0] && (prompt.count!=1 || prompt.wide)))
        return false;
    for (int i=0; i<8; ++i) {
        const BoxItem& icon=prompt.pictures[i];
        if (i<prompt.count ? !validDialogPicture(icon.kind,icon.number) : (icon.kind || icon.number))
            return false;
    }
    if (prompt.kind==PromptAmount)
        return prompt.text[0] && !prompt.count && !prompt.wide && prompt.minimum>=0 && prompt.minimum<=prompt.maximum;
    if (prompt.title[0] || prompt.minimum || prompt.maximum)
        return false;
    if (prompt.kind==PromptNone)
        return !prompt.text[0] && !prompt.count && !prompt.wide;
    return (prompt.kind==PromptNotice || prompt.kind==PromptQuestion) && prompt.text[0];
}

// One submitted line is one reply. The listener can request another
// attempt, subject to the same limit as every other continuation.
int showPrompt(const Prompt& prompt)
{
    if (prompt.kind==PromptAmount) {
        char line[64];
        if (!askText(prompt.text,prompt.title,line,sizeof(line)) || !*line ||
            line[strspn(line,"0123456789")])
            return -1;
        const unsigned long amount=strtoul(line,NULL,10);
        return amount>=unsigned(prompt.minimum) && amount<=unsigned(prompt.maximum) ? int(amount) : -1;
    }
    std::vector<type_dialog_resource> pictures;
    for (int i=0; i<prompt.count; ++i)
        addPicture(pictures,prompt.pictures[i].kind,prompt.pictures[i].number);
    if (prompt.caption[0]) {
        const int type=prompt.kind==PromptQuestion ? NORMAL_DIALOG_YESNO : NORMAL_DIALOG_DEFAULT;
        const int answer=askPictures(prompt.text,pictures,type,&prompt.caption);
        return prompt.kind==PromptNotice || answer==DIALOG_RETURN_ACCEPT ? 1 : 0;
    }
    bool yes=showPictures(prompt.text,pictures,prompt.kind==PromptQuestion,
                          prompt.wide || prompt.count>3 ? EightPictures : ThreePictures);
    return prompt.kind==PromptNotice || yes ? 1 : 0;
}

namespace {
// A locator records the entity ID plus one. The underlying player arrays
// retain their order for turn processing and automatic hero selection.
struct LocatorList {
    int rows[playerData::TOWN_SLOT_COUNT];
    int count, base;

    LocatorList(const playerData& p, bool towns)
        : count(0), base((2 * p.color + int(towns)) * playerData::TOWN_SLOT_COUNT)
    {
        const int n = towns ? p.numTowns : p.numHeroes;
        const int limit = towns ? playerData::TOWN_SLOT_COUNT : playerData::HERO_SLOT_COUNT;
        if (n <= 0 || n > limit)
            return;
        bool owned[256] = {false};
        int i;
        for (i = 0; i < n; ++i) {
            const int id = towns ? int(p.towns[i]) : int(p.heroes[i]);
            if (unsigned(id) < 256)
                owned[id] = true;
        }
        // Skip heroes who left and captured towns. New arrivals follow
        // the surviving list in ordinary acquisition order.
        for (i = 0; i < limit; ++i) {
            const int saved = read(LocatorOrder, base + i);
            if (!saved)
                break;
            if (saved > 0 && saved <= 256 && owned[saved - 1]) {
                rows[count++] = saved - 1;
                owned[saved - 1] = false;
            }
        }
        for (i = 0; i < n; ++i) {
            const int id = towns ? int(p.towns[i]) : int(p.heroes[i]);
            if (unsigned(id) < 256 && owned[id]) {
                rows[count++] = id;
                owned[id] = false;
            }
        }
    }

    int at(int row) const { return unsigned(row) < unsigned(count) ? rows[row] : -1; }
};
}

THeroID listedHero(const playerData* player, int row)
{
    if (!player || unsigned(row) >= playerData::HERO_SLOT_COUNT)
        return eHeroNone;
    if (!handles(onReorder))
        return player->heroes[row];
    return THeroID(LocatorList(*player, false).at(row));
}

int listedTown(const playerData* player, int row)
{
    if (!player || unsigned(row) >= playerData::TOWN_SLOT_COUNT)
        return -1;
    if (!handles(onReorder))
        return player->towns[row];
    return LocatorList(*player, true).at(row);
}

int locatorRow(const playerData* player, bool towns, int id)
{
    if (!handles(onReorder))
        return towns ? player->FindTown(id) : player->FindHero(THeroID(id));
    const LocatorList list(*player, towns);
    for (int i = 0; i < list.count; ++i)
        if (list.rows[i] == id)
            return i;
    return -1;
}

bool reorder(playerData* player, bool towns, int first, int selected, int modifiers)
{
    if (!handles(onReorder) || !player || !player->IsLocalHuman() || player->color != giCurPlayer)
        return false;
    LocatorList list(*player, towns);
    if (selected < 0 || selected >= list.count || first < 0 || first >= list.count)
        return false;
    Reorder e = { towns, selected, first, (modifiers & MESSAGE_MODIFIER_SHIFT_KEYS) != 0,
                  (modifiers & MESSAGE_MODIFIER_ALT) != 0 };
    ReorderResult r = {0};
    if ((!e.shift && !e.alt) || !emit(e, r) || !r.action)
        return false;
    const int entry = list.rows[selected];
    int i;
    if (r.action == 1)
        list.rows[selected] = list.rows[0];
    else
        for (i = selected; i > 0; --i)
            list.rows[i] = list.rows[i-1];
    list.rows[0] = entry;
    for (i = 0; i < list.count; ++i)
        store(LocatorOrder, list.base + i, list.rows[i] + 1);
    for (; i < playerData::TOWN_SLOT_COUNT && read(LocatorOrder, list.base + i); ++i)
        store(LocatorOrder, list.base + i, 0);
    return true;
}

bool requestName(NameKind kind, int owner, const char* name, RenameResult& result)
{
    Rename e = {0};
    e.player = gpGame->GetLocalPlayerGamePos();
    if (!handles(onRename) || owner != e.player || owner != giCurPlayer ||
        unsigned(owner) >= kNumPlayers || !gpGame->IsLocalHuman(owner) || strlen(name) >= sizeof(e.name))
        return false;
    e.kind = kind;
    e.owner = owner;
    strcpy(e.name, name);
    return emit(e, result);
}

bool nameHint(NameKind kind, int owner, const char* name, char* hint)
{
    RenameResult result = {{0}};
    if (!requestName(kind, owner, name, result) || !result.hint[0])
        return false;
    strcpy(hint, result.hint);
    return true;
}

class InputDialog : public MenuDialog {
    textEntryWidget* field;

public:
    InputDialog(const char* title, const char* prompt, int limit)
    {
        font* face = ResourceManager::GetFont("medfont.fnt");
        int panelWidth = frameWidth(max(face->LongestLineWidth(title), face->LongestLineWidth(prompt)));
        int span = panelWidth - 2 * Margin;
        int titleHeight = max(1, face->LineLength(title, span)) * face->fs.height;
        int promptHeight = max(1, face->LineLength(prompt, span)) * face->fs.height;
        ResourceManager::Dispose(face);

        centerFrame(panelWidth, titleHeight + RowSpace + promptHeight + Gap + ButtonHeight + RowSpace);
        int fieldTop = height - Footer - RowSpace - ButtonHeight;
        int promptTop = Margin + titleHeight + RowSpace;
        messageText(title, Margin, titleHeight, titleHeight, font::HEADING, 101);
        messageText(prompt, promptTop, fieldTop - Gap - promptTop, promptHeight, font::PRIMARY, 102);

        append(new coloredBorderFrame(Margin, fieldTop, span, ButtonHeight, NO_WIDGET_ID,
                                      gGamePalette->Palette[coloredBorderFrame::SELECTION_COLOR],
                                      widget::COLORED_BORDER));
        field = new textEntryWidget(Margin + RowSpace, fieldTop + 1, span - 2 * RowSpace, ButtonHeight - 2,
                                    limit + 1, "", "medfont.fnt", font::WHITE,
                                    font::LEFT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
                                    NULL, 0, 100, 0, textEntryWidget::READ_TYPE_INSET, 0, 0);
        field->type = textEntryWidget::DISPLAY_TYPE_SCROLLED;
        append(field);
        append(new button(width / 2 - Gap - ButtonWidth, height - Footer + RowSpace,
                          ButtonWidth, ButtonHeight, DIALOG_RETURN_OK, "iOk6432.def", 0, 1, true,
                          KEYCODE_ENTER, 2));
        cancelButton(width / 2 + Gap + ButtonWidth / 2);
        SetFocus(100);
        field->SetAutoDraw(true);
    }

    virtual int handle_message(message& msg)
    {
        if (msg.id != MESSAGE_WIDGET || msg.codeX != widget::WIDGET_DESELECT ||
            (msg.codeY != DIALOG_RETURN_OK && msg.codeY != DIALOG_RETURN_CANCEL))
            return MESSAGE_DISPATCH_CONSUME;
        gpWindowManager->dialogReturn = msg.codeY;
        msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }

    const char* value() { return field->GetText(); }
};

// Takes an empty line as an answer. Only Cancel returns false.
bool askLine(const char* title, const char* prompt, char* output, int capacity)
{
    InputDialog dialog(title, prompt, capacity-1);
    gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
    dialog.DoModal(false);
    if (gpWindowManager->dialogReturn != DIALOG_RETURN_OK)
        return false;
    strncpy(output, dialog.value(), capacity-1);
    output[capacity-1] = 0;
    return true;
}

bool textInput(const char* title, const char* prompt, char* output, int capacity)
{
    return askLine(title, prompt, output, capacity) && *output;
}

int numberInput(const char* title, const char* prompt, int maximum)
{
    int result = boundedInput(title,prompt,1,maximum);
    return result < 0 ? 0 : result;
}

int boundedInput(const char* title, const char* prompt, int minimum, int maximum)
{
    if (maximum < minimum)
        return -1;
    for (;;) {
        InputDialog dialog(title, prompt, 10);
        gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
        dialog.DoModal(false);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_OK)
            return -1;
        const char* input = dialog.value();
        if (*input && !input[strspn(input, "0123456789")]) {
            double amount = atof(input);
            if (amount >= minimum && amount <= maximum)
                return int(amount);
        }
    }
}

bool rename(NameKind kind, int owner, const char* name, std::string& result)
{
    RenameResult text = {{0}};
    if (!requestName(kind, owner, name, text) || !text.prompt[0])
        return false;
    // The name of a hero has room for twelve signs and loses the rest.
    char value[64];
    if (!askText(text.title, text.prompt, value, kind == HeroName ? 13 : sizeof(value)) ||
        !value[strspn(value," \t\r\n")])
        return false;
    // Both names can later become format strings. Keep the old name if
    // either editor supplies a percent sign.
    if (strchr(value, '%')) {
        report("The new name holds the sign %. The old name stays.");
        return false;
    }
    if (!gpGame || owner != giCurPlayer || owner != gpGame->GetLocalPlayerGamePos() ||
        !gpGame->IsLocalHuman(owner))
        return false;
    result = value;
    return true;
}
}
