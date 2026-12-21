#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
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
#include "era.h"
#include "era_skills.h"
#include "era_classes.h"
#include "era_bank.h"
#include "bridge.h"
#include "state.h"
#include "inputmgr.h"
#include "town.h"
#include "artifact.h"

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
            (msg.codeY != DIALOG_RETURN_CANCEL && (msg.codeY < 500 || msg.codeY >= 508)))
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
    if (count < 1 || count > 8)
        return -1;
    ChoiceDialog dialog(question, choices, count, details);
    gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
    dialog.DoModal(false);
    int id = gpWindowManager->dialogReturn - 500;
    return id >= 0 && id < count ? id : -1;
}

bool necromancyDisabled(int id)
{
    return handles(onSkillClick) && id >= 0 && read(DisableNecromancy, id) == 1;
}

bool skillClick(hero* who, int skill)
{
    if (!handles(onSkillClick) || who->playerOwner < 0 ||
        who->playerOwner != gpGame->GetLocalPlayerGamePos() ||
        !(gpInputManager->GetCurrQuals() & MESSAGE_MODIFIER_CONTROL_KEYS))
        return false;
    SkillClick e = { skill, who->SSLevel[skill], necromancyDisabled(who->id) };
    SkillClickResult r = {{0}};
    if (!emit(e, r) || !r.prompt[0])
        return false;
    NormalDialog(r.prompt, NORMAL_DIALOG_YESNO, -1, -1, RES_HERO, who->portrait,
                 -1, 0, -1, 0, -1, 0);
    if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT && skill == eSecSkillNecromancy)
        store(DisableNecromancy, who->id, r.disable);
    return true;
}

bool reorder(playerData* player, bool towns, int first, int selected, int modifiers)
{
    int count = towns ? player->numTowns : player->numHeroes;
    if (selected < 0 || selected >= count || first < 0 || first >= count)
        return false;
    Reorder e = { towns, selected, first, (modifiers & MESSAGE_MODIFIER_SHIFT_KEYS) != 0,
                  (modifiers & MESSAGE_MODIFIER_ALT) != 0 };
    ReorderResult r = {-1};
    if ((!e.shift && !e.alt) || !emit(e, r) || r.swapWith < 0 || r.swapWith >= count)
        return false;
    if (towns) {
        signed char slot = player->towns[selected];
        player->towns[selected] = player->towns[r.swapWith];
        player->towns[r.swapWith] = slot;
    } else {
        THeroID slot = player->heroes[selected];
        player->heroes[selected] = player->heroes[r.swapWith];
        player->heroes[r.swapWith] = slot;
    }
    return true;
}

static int scrollSlot(const hero* who, int spell)
{
    for (int i = 0; i < kNumArtifactSlots + HERO_BACKPACK_CAPACITY; ++i) {
        const type_artifact& item = i < kNumArtifactSlots
            ? who->get_artifact(TArtifactSlot(i)) : who->get_backpack(i - kNumArtifactSlots);
        if (item.type == eArtifactSpellScroll && item.spell == spell)
            return i;
    }
    return -1;
}

bool studySpell(hero* who, int spell, long& gold, int price)
{
    if (spell < 0 || spell >= kNumSpells || price < 0 || gold < price ||
        !who->IsWieldingArtifact(eArtifactSpellbook) || who->is_in_spellbook(SpellID(spell)))
        return false;
    int slot = scrollSlot(who, spell);
    if (slot < 0)
        return false;
    if (slot < kNumArtifactSlots)
        who->remove_artifact(TArtifactSlot(slot));
    else
        who->remove_backpack_artifact(short(slot - kNumArtifactSlots));
    who->AddSpell(spell);
    gold -= price;
    return true;
}

bool study(town& current)
{
    if (!handles(onStudy) || current.playerOwner < 0 ||
        current.playerOwner != gpGame->GetLocalPlayerGamePos())
        return false;
    hero* who = gpGame->GetHero(current.occupyingHero);
    Study e = { 0, who != NULL, who && who->IsWieldingArtifact(eArtifactSpellbook),
                current.mageLevel, -1 };
    StudyResult r = {{0}};
    if (!emit(e, r))
        return false;
    if (r.notice[0] || !who || !e.book) {
        if (r.notice[0])
            NormalDialog(r.notice, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return true;
    }
    long& gold = gpGame->player[current.playerOwner].resources[GOLD];
    bool found = false;
    for (int spell = 0; spell < kNumSpells; ++spell) {
        if (scrollSlot(who, spell) < 0)
            continue;
        e.phase = 1;
        e.spell = spell;
        e.known = who->is_in_spellbook(SpellID(spell));
        e.level = akSpellTraits[spell].m_level;
        e.mana = akSpellTraits[spell].m_manaCost[0];
        memset(&r, 0, sizeof(r));
        if (!emit(e, r) || !r.ask[0])
            continue;
        found = true;
        NormalDialog(r.ask, NORMAL_DIALOG_YESNO, -1, -1, RES_SPELL, spell, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            continue;
        if (gold < r.price)
            NormalDialog(r.insufficient, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        else
            studySpell(who, spell, gold, r.price);
    }
    if (!found) {
        memset(&r, 0, sizeof(r));
        e.phase = 2;
        if (emit(e, r) && r.notice[0])
            NormalDialog(r.notice, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }
    return true;
}

bool pagedSkills()
{
    return handles(onHeroSkills);
}

int heroSkills(hero* current, int requested, int* visible, int& totalPages)
{
    totalPages = 1;
    int i;
    for (i = 0; i < kNumSecSkillsPerHero; ++i)
        visible[i] = i < current->numSSs ? current->GetNthSS(i) : -1;
    if (!pagedSkills())
        return 0;

    HeroSkills e;
    e.requested = requested;
    e.warfare = warfareIcon(current);
    for (int id = 0; id < kNumSecSkills; ++id)
        e.mastery[id] = current->SSLevel[id];
    HeroSkillsResult r = {0, 1};
    for (i = 0; i < kNumSecSkillsPerHero; ++i)
        r.skills[i] = visible[i];
    if (!emit(e, r) || r.page >= r.pages)
        return 0;
    for (i = 0; i < kNumSecSkillsPerHero; ++i)
        if (r.skills[i] >= 0 && !e.mastery[r.skills[i]])
            return 0;
    for (i = 0; i < kNumSecSkillsPerHero; ++i)
        visible[i] = r.skills[i];
    totalPages = r.pages;
    return r.page;
}

bool requestName(NameKind kind, int owner, const char* name, RenameResult& result)
{
    Rename e = {0};
    e.player = gpGame->GetLocalPlayerGamePos();
    if (owner < 0 || owner != e.player || !handles(onRename) || strlen(name) >= sizeof(e.name))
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

bool textInput(const char* title, const char* prompt, char* output, int capacity)
{
    InputDialog dialog(title, prompt, capacity-1);
    gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
    dialog.DoModal(false);
    if (gpWindowManager->dialogReturn != DIALOG_RETURN_OK || !*dialog.value())
        return false;
    strncpy(output, dialog.value(), capacity-1);
    output[capacity-1] = 0;
    return true;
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

bool primaryClick(hero* who, int primary)
{
    if (!handles(onSpendPrimary) || who->playerOwner != giCurPlayer)
        return false;
    SpendPrimary e = { read(PrimaryCredit, who->id), primary };
    SpendPrimaryResult r = {{0}};
    if (!emit(e, r) || !r.prompt[0])
        return false;
    NormalDialog(r.prompt, r.amount ? NORMAL_DIALOG_YESNO : NORMAL_DIALOG_DEFAULT,
                 -1, -1, RES_PRIMARY_SKILL_ATTACK + primary, r.amount, -1, 0, -1, 0, -1, 0);
    if (!r.amount || gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
        return true;
    InputDialog dialog(r.title, r.prompt, 2);
    dialog.DoModal(false);
    if (gpWindowManager->dialogReturn == DIALOG_RETURN_OK) {
        const char* input = dialog.value();
        if (*input && !input[strspn(input, "0123456789")]) {
            int amount = atoi(input);
            spendPrimary(who, primary, amount < r.amount ? amount : r.amount);
        }
    }
    return true;
}

bool rename(NameKind kind, int owner, const char* name, std::string& result)
{
    RenameResult text = {{0}};
    if (!requestName(kind, owner, name, text) || !text.prompt[0])
        return false;
    const unsigned limit = kind == HeroName ? 12 : 31;
    InputDialog dialog(text.title, text.prompt, limit);
    dialog.DoModal(false);
    if (gpWindowManager->dialogReturn != DIALOG_RETURN_OK)
        return false;
    const char* value = dialog.value();
    // Some original call sites pass names as format strings.
    if (!*value || strlen(value) > limit || strpbrk(value, "%{}\r\n"))
        return false;
    result = value;
    return true;
}
}
