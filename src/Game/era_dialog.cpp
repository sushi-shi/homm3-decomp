#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "button.h"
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
// The labels may wrap over two lines. Use the existing OK and cancel
// buttons so that a profile needs no custom interface assets.
class ChoiceDialog : public TDialogBox {
    const char* const* m_details;
    int m_count;
    void append(widget* item)
    {
        Widgets.push_back(item);
        AddWidget(item, -1);
    }

public:
    enum { PanelWidth = 9 * EDGE_SIZE, QuestionWidth = PanelWidth - 48, RowHeight = 48 };

    // Setup rounds both dimensions up to whole frame tiles. Reserve space
    // for the cancel button and margins before fitting the question.
    static int panelHeight(int count, int textHeight)
    {
        int needed = 28 + textHeight + RowHeight * count + 64;
        int tiles = (needed + EDGE_SIZE - 1) / EDGE_SIZE;
        return min(tiles, SCREEN_HEIGHT / EDGE_SIZE) * EDGE_SIZE;
    }

    ChoiceDialog(const char* question, const char* const* options, int count,
                 const char* const* details, int textHeight, int panel)
        : TDialogBox((SCREEN_WIDTH - PanelWidth) / 2, (SCREEN_HEIGHT - panel) / 2,
                     PanelWidth, panel, SAVEBACK | DIALOG | DROP_SHADOW),
          m_details(details), m_count(count)
    {
        int first = panel - 64 - count * RowHeight;
        int space = first - 28;
        int center = font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;
        if (textHeight > space)
            append(new type_text_scroller(question, 24, 20, QuestionWidth, space,
                                          "medfont.fnt", font::HEADING, slider::BROWN));
        else
            append(new textWidget(24, 20, QuestionWidth, space, question, "medfont.fnt",
                                  font::HEADING, 100, center, 0, 8));
        for (int i = 0; i < count; ++i) {
            int y = first + RowHeight * i;
            append(new button(28, y + 8, 64, 32, 500 + i, "iOk6432.def", 0, 1, true, 2 + i, 2));
            append(new textWidget(105, y, PanelWidth - 132, RowHeight, options[i], "medfont.fnt",
                                  font::PRIMARY, 101 + i, center, 0, 8));
        }
        append(new button((PanelWidth - 64) / 2, panel - 56, 64, 30, DIALOG_RETURN_CANCEL,
                          "iCancel.def", 0, 1, true, KEYCODE_ESCAPE, 2));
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
    font* face = ResourceManager::GetFont("medfont.fnt");
    int lines = question ? face->LineLength(question, ChoiceDialog::QuestionWidth) : 0;
    int textHeight = max(1, lines) * face->fs.height;
    ResourceManager::Dispose(face);
    ChoiceDialog dialog(question, choices, count, details, textHeight,
                        ChoiceDialog::panelHeight(count, textHeight));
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

class InputDialog : public TDialogBox {
    textEntryWidget* field;
    void append(widget* item)
    {
        Widgets.push_back(item);
        AddWidget(item, -1);
    }

public:
    InputDialog(const char* title, const char* prompt, int limit)
        : TDialogBox((SCREEN_WIDTH - 448) / 2, (SCREEN_HEIGHT - 192) / 2,
                     448, 192, SAVEBACK | DIALOG | DROP_SHADOW)
    {
        append(new textWidget(24, 21, 400, 27, title, "medfont.fnt",
                              font::HEADING, 101, font::CENTER_JUSTIFIED, 0, 8));
        append(new textWidget(24, 50, 400, 30, prompt, "medfont.fnt",
                              font::PRIMARY, 102, font::CENTER_JUSTIFIED, 0, 8));
        field = new textEntryWidget(32, 85, 384, 26, limit + 1, "", "medfont.fnt",
                                    font::WHITE, 5, NULL, 0, 100, 0, 4, 0, 0);
        field->type = textEntryWidget::DISPLAY_TYPE_SCROLLED;
        append(field);
        append(new button(64, 130, 64, 32, DIALOG_RETURN_OK,
                          "iOk6432.def", 0, 1, true, KEYCODE_ENTER, 2));
        append(new button(320, 130, 64, 30, DIALOG_RETURN_CANCEL,
                          "iCancel.def", 0, 1, true, KEYCODE_ESCAPE, 2));
        SetFocus(100);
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
