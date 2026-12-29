// The window of a commander, Y_Dlg_NPC_Show of "wog native dialogs.era", with the
// values and texts that NPC::ToText (npc.cpp 934) gives it.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "artifact.h"
#include "armygrp.h"
#include "creaturetype.h"
#include "text.h"
#include "misc.h"
#include "font.h"
#include "kb.h"
#include "advmgr.h"
#include "inputmgr.h"
#include "textresource.h"
#include "textwdgt.h"
#include "expansion.h"
#include "era.h"
#include "era_language.h"
#include "era_career.h"
#include "era_commanders.h"
#include "era_commander_window.h"
#include "era_frame.h"
#include "era_levels.h"
#include "era_rank_window.h"
#include "era_settings.h"
#include "era_window.h"
#include "bridge.h"

#include <vector>

namespace Era {

int CommanderView::modifiedPrimary(int skill) const
{
    const int base = skill == ePriSkillAttack ? stats->attack : stats->defense;
    const int bonus = who ? who->GetPrimarySkill(skill) : 0;
    return base + bonus + bonus * stats->share / 100;
}

void CommanderView::identity(std::string& name, std::string& biography, const std::string& classText) const
{
    if (!who) {
        name = GetArmyName(TCreatureType(eCreatureCommanderDefender + npc->faction), CREATURE_NAME_SINGULAR);
        biography = classText;
        return;
    }
    name = CommanderTexts::personalName(who->id, &biography).substr(0, 31);
}

// An extra skill is indexed by the pair of basic skills it requires.
static void parents(int index, int& a, int& b)
{
    for (a = 0; index >= CommanderSkills - 1 - a; ++a)
        index -= CommanderSkills - 1 - a;
    b = a + 1 + index;
}

CommanderTexts::CommanderTexts(Source source) : m_shared(source == Trainer)
{
    m_sheet = m_shared ? ResourceManager::GetSpreadsheet("znpc00.txt")
                       : ResourceManager::ExpansionSheet("znpc00.txt");
}

CommanderTexts::CommanderTexts(bool enhanced) : m_shared(false)
{
    if (classMedia())
        m_sheet = ResourceManager::ClassTable("znpc00.txt");
    else if (enhanced) {
        m_sheet = ResourceManager::GetSpreadsheet("znpc00a.txt");
        m_shared = true;
    } else
        m_sheet = ResourceManager::ExpansionSheet("znpc00.txt");
    if (!m_sheet)
        report("The texts of the commanders are missing");
}

CommanderTexts::~CommanderTexts()
{
    if (m_shared && m_sheet)
        ResourceManager::Dispose(m_sheet);
    else
        delete m_sheet;
}

const char* CommanderTexts::cell(int row, int column) const
{
    if (!m_sheet || row < 0 || row >= m_sheet->GetNumberOfRows() ||
        column < 0 || column >= m_sheet->GetNumberOfColumns(row))
        return "";
    const char* text = m_sheet->GetSpreadsheet(row, column);
    return text ? text : "";
}

std::string CommanderTexts::required(int row) const
{
    const char* text = cell(row);
    if (!text[0])
        report(format_string("znpc00.txt has no text in row %d", row).c_str());
    return text;
}

std::string CommanderTexts::notice(Notice which)
{
    return CommanderTexts(Expansion).required(which);
}

std::string CommanderTexts::guildRequirement(int level) const
{
    return required(183 + level - 1);
}

void CommanderTexts::stone(int kind, std::string& title, std::string& hint) const
{
    title = colorTags(required(251 + kind).c_str());
    hint = colorTags(required(256).c_str());
}

std::string CommanderTexts::personalName(int heroId, std::string* biography)
{
    TSpreadsheetResource* people = ResourceManager::ExpansionSheet("znpc01.txt");
    std::string name;
    if (people && heroId >= 0 && heroId < people->GetNumberOfRows() &&
        people->GetNumberOfColumns(heroId) >= (biography ? 2 : 1)) {
        name = people->GetSpreadsheet(heroId, 0);
        if (biography)
            *biography = people->GetSpreadsheet(heroId, 1);
    }
    delete people;
    if (name.empty())
        report(format_string("znpc01.txt has no text in row %d", heroId).c_str());
    return name;
}

std::string CommanderTexts::hint(Hint which) const
{
    return colorTags(cell(which));
}

std::string CommanderTexts::className(int faction) const
{
    return colorTags(cell(216 + faction));
}

std::string CommanderTexts::classStory(int faction) const
{
    return colorTags(cell(186 + faction));
}

const char* CommanderTexts::classAbility(int faction, int index) const
{
    return cell(19 + faction, index + 1);
}

std::string CommanderTexts::classAbilityHint(int faction, int index) const
{
    return colorTags(cell(10 + faction, index + 1));
}

std::string CommanderTexts::levelTitle(const std::string& name, int level) const
{
    return format_string(cell(195), name.c_str(), level);
}

void CommanderTexts::basic(int skill, int rank, bool ring, std::string& hint, std::string& text) const
{
    const int offset = skill * CommanderSkills + (ring ? 2 : rank);
    hint = colorTags(cell(100 + offset));
    text = colorTags(cell(ring ? 236 + skill : 136 + offset));
}

void CommanderTexts::extra(int index, ExtraHint state, std::string& hint, std::string& text) const
{
    if (unsigned(index) >= CommanderExtras) {
        hint = "";
        text = "";
        return;
    }
    int a, b;
    parents(index, a, b);
    const int pair = a * CommanderSkills + b;
    hint = colorTags(cell(28 + pair, state == Available ? 2 : 1));
    text = colorTags(cell(64 + pair));
}

std::string CommanderTexts::abbreviations(int abilities) const
{
    static const int skills[] = {2,10,11,5,13,9,0,3,1,4,6,7,8,12,14};
    const std::string letters = cell(199);
    std::string learned;
    for (size_t i = 0; i < sizeof(skills) / sizeof(skills[0]) && i < letters.size(); ++i)
        if (abilities & (1 << skills[i]))
            learned += letters[i];
    return learned;
}

// NPC::ToHint builds a level line, adds resistance and learned skills,
// then appends the class spell and remaining casts.
std::string CommanderTexts::battleHint(int faction, int level, int abilities, int casts,
                                      const CommanderStatsResult& stats) const
{
    if (stats.sheet == CommanderSheetCustom)
        return format_string("%s %d  %s", stats.title, level, stats.classText);
    const std::string learned = abbreviations(abilities);
    const std::string power = format_string(cell(196), level, stats.displayPower);
    const std::string traits = format_string(cell(197), power.c_str(), stats.resistance, learned.c_str());
    return format_string(cell(198), traits.c_str(), cell(1 + faction), casts);
}

// Only numbered values belong to these captions. Localized text can
// contain both a plain percent sign and an escaped one.
std::string CommanderTexts::gear(int artifact, const GearProgress& progress) const
{
    if (artifact < eArtifactAxeOfSmashing || artifact >= eArtifactWarlordsBanner)
        return "";
    int row = 226 + artifact - eArtifactAxeOfSmashing;
    int first = 0, second = 0, third = 0;
    switch (progress.bow) {
    case BowStageOrdinary:
        first = progress.bonus;
        second = progress.nextBonus;
        third = progress.winsToNext;
        break;
    case BowStageArcher:
        row = 244;
        first = progress.winsToLongShot;
        break;
    case BowStageArcherTrained:
        row = 245;
        break;
    case BowStageTrainee:
        row = 246;
        first = progress.winsToShoot;
        second = progress.winsToClearWalls;
        third = progress.winsToLongShot;
        break;
    case BowStageRanged:
        row = 247;
        first = progress.winsToClearWalls;
        second = progress.winsToLongShot;
        break;
    case BowStageWalls:
        row = 248;
        first = progress.winsToLongShot;
        break;
    case BowStageTrained:
        row = 249;
        break;
    default:
        return "";
    }
    const std::string text = fillText(cell(row), numberText(first), numberText(second), numberText(third));
    return colorTags(text.c_str());
}

// 27 wog - enhanced commanders.erm, OnGameEnter.
void skillPictures(bool enhanced)
{
    static const struct {
        const char* def;
        int frame;
        const char* picture;
    } s_pictures[] = {
        {"dlg_npc2.def", 86, "mirror2d.pcx"}, {"dlg_npc2.def", 87, "mirror2l.pcx"},
        {"dlg_npc2.def", 96, "poison2d.pcx"}, {"dlg_npc2.def", 97, "poison2l.pcx"},
        {"dlg_npc3.def", 15, "mirror3l.pcx"}, {"dlg_npc3.def", 16, "mirror3d.pcx"},
        {"dlg_npc3.def", 25, "poison3l.pcx"}, {"dlg_npc3.def", 26, "poison3d.pcx"},
        {"dlg_npc1.def", 17, "summon44.pcx"}, {"dlg_npc1.def", 5, "prayer44.pcx"},
    };
    for (int i = 0; i < sizeof(s_pictures) / sizeof(s_pictures[0]); ++i) {
        const bool there = enhanced && havePicture("of a commander", s_pictures[i].picture, false);
        ResourceManager::RedirectFrame(s_pictures[i].def, s_pictures[i].frame, there ? s_pictures[i].picture : NULL);
    }
}

namespace {
const unsigned Left = font::LEFT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;
const unsigned Middle = font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;
const unsigned Right = font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;
const font::TColor White = font::TColor(1);
const font::TColor Yellow = font::TColor(7);
const font::TColor Red = font::TColor(27);

// A skill picture with its words.
struct SkillPicture {
    int frame;
    std::string hint;
    std::string text;
};

//   +----------------------------------------------+
//   | name                                         |
//   | +----+ Level       owner        Experience   |   20 to 120 the commander behind
//   | |    | Attack                   Next level   |   a hole in the picture
//   | |    | Defense            [ ]       [ ]      |   46, 47 what its class can do
//   | +----+ ...                 Artifacts         |
//   | class  Speed             [][][][][][]        |   48 to 53
//   |      [  ] [  ] [  ] [  ] [  ] [  ]           |   54 to 59 basic skills
//   |     < [] [] [] [] [] [] >                    |   60 to 65 extra skills
//   |      [  ] [  ] [  ] [  ] [  ] [  ]           |   67 to 72, only with a choice
//   |                  [ OK ]              [X]     |
//   | hint                                         |
//   +----------------------------------------------+
class CommanderWindow : public HintWindow {
    enum Item {
        Dismiss = 3, Portrait = 6, Line = 10, Name = 11, LevelValue = 13, ClassName = 15, OwnerValue = 17,
        ExperienceValue = 19, NextValue = 21, ClassTitle = 22, GearTitle, BasicTitle, ExtraTitle,
        FirstValue = 30, ClassSkill = 46, Gear = 48, Basic = 54, Extra = 60, ChoiceTitle = 66, Choice = 67,
        Back = 220, Forward, Skip
    };
    // The dialog language table is separate from the Commander spreadsheets.
    enum DialogLabel {
        DismissLabel = 52, AttackLabel = 53, DefenseLabel = 54, HealthLabel = 55, SpeedLabel = 56,
        DamageLabel = 57, PowerLabel = 58, ResistanceLabel = 59, ShotsLabel = 60, ConfirmDismissal = 61,
        ClassLabel = 64, DeadLabel = 65, LevelLabel = 66, OwnerLabel = 67, BasicSkillsLabel = 68,
        ExtraSkillsLabel = 69, ExperienceLabel = 70, NextLevelLabel = 71, ImproveSkillLabel = 72,
        NameHint = 73, ClassSkillsLabel = 76, GearLabel = 77, ConfirmTransfer = 78
    };
    enum { Slots = CommanderSkills, DoubleClick = 300, AutoClose = 2000 };
    const CommanderView& m_view;
    CommanderTexts m_texts;
    iconWidget* m_creature;
    std::string m_classText, m_biography;
    SkillPicture m_class[2], m_basic[Slots], m_choices[Slots];
    std::vector<SkillPicture> m_extras;
    std::string m_gear[Slots];
    int m_first;      // the first extra skill that is shown
    int m_marked;     // of the choices
    u32 m_clicked, m_opened;
    CommanderReply m_reply;
    int m_number;

    static int heightFor(const CommanderView& view) { return view.count ? 600 : 505; }

    void text(int x, int y, int w, int id, const std::string& line, font::TColor color, unsigned align)
    {
        append(new textWidget(x, y, w, 20, line.c_str(), dialogFont(MediumFont), color, id, align));
    }

    // A label on the left and its value on the right. The label is what the mouse finds.
    void pair(int x, int y, int w, int id, const char* label, const std::string& value, int labelOffset = 0)
    {
        text(x, y, w, id, value, White, Right);
        text(x + labelOffset, y, w, id + 1, label, Yellow, Left);
        hint(id + 1, label + (" " + value));
    }

    // The same the other way round, as in the upper lines.
    void line(int x, int y, int w, int id, const char* label, const std::string& value)
    {
        text(x, y, w, id - 1, label, Yellow, Left);
        text(x, y, w, id, value, White, Right);
        hint(id, label + (" " + value));
    }

    void picture(int x, int y, int side, int id, const char* def, int frame)
    {
        append(new iconWidget(x, y, side, side, id, def, frame));
    }

    bool wears(int artifact) const
    {
        for (int i = 0; i < Slots; ++i)
            if (m_view.npc->equipment[i] == artifact)
                return true;
        return false;
    }

    SkillPicture extra(int index, int frame, CommanderTexts::ExtraHint state) const
    {
        SkillPicture skill;
        skill.frame = frame;
        m_texts.extra(index, state, skill.hint, skill.text);
        if (m_view.stats->sheet == CommanderSheetCustom)
            skill.text = m_classText;
        return skill;
    }

    SkillPicture basic(int skill, int rank, bool ring = false) const
    {
        SkillPicture one;
        one.frame = ring ? 36 + skill : skill * Slots + rank;
        if (m_view.stats->sheet == CommanderSheetCustom) {
            static const int labels[] = {AttackLabel, DefenseLabel, HealthLabel, DamageLabel, PowerLabel, SpeedLabel};
            static const char* const names[] = {"Attack", "Defense", "Health", "Damage", "Magic", "Speed"};
            one.hint = format_string("%s %d", dialogText(labels[skill], names[skill]), rank);
            one.text = m_classText;
        } else
            m_texts.basic(skill, rank, ring, one.hint, one.text);
        return one;
    }

    void values()
    {
        const CommanderStatsResult& s = *m_view.stats;
        const int attack = m_view.modifiedPrimary(ePriSkillAttack);
        const int defense = m_view.modifiedPrimary(ePriSkillDefense);
        pair(128, 69, 192, FirstValue, dialogText(AttackLabel, "Attack:"), format_string("%d (%d)", s.attack, attack));
        pair(128, 91, 192, FirstValue + 2, dialogText(DefenseLabel, "Defense:"), format_string("%d (%d)", s.defense, defense));
        pair(128, 113, 192, FirstValue + 4, dialogText(HealthLabel, "Hit Points:"), format_string("%d", s.hp));
        pair(128, 135, 192, FirstValue + 6, dialogText(DamageLabel, "Damage:"), format_string("%d - %d", s.low, s.high));
        pair(128, 157, 192, FirstValue + 8, dialogText(PowerLabel, "Magic Power:"), format_string("%d", s.displayPower));
        pair(128, 179, 192, FirstValue + 10, dialogText(ResistanceLabel, "Magic Resistance:"), format_string("%d%%", s.resistance));
        // wog native dialogs.era places the Shots value at x=128 (0x10009BAD)
        // and its label at x=129 (0x10009C17).
        pair(128, 201, 192, FirstValue + 12, dialogText(ShotsLabel, "Shots:"),
             format_string("%d", s.ranged ? s.shots : 0), 1);
        pair(128, 223, 192, FirstValue + 14, dialogText(SpeedLabel, "Speed:"), format_string("%d", s.speed));
    }

    void title(int x, int y, int w, int id, const char* label)
    {
        text(x, y, w, id, label, Yellow, Middle);
        hint(id, label);
    }

    void skills()
    {
        const Commander& npc = *m_view.npc;
        const bool standard = m_view.stats->sheet == CommanderSheetStandard;
        const bool ring = standard && wears(155);
        int i;
        for (i = 0; i < Slots; ++i) {
            m_basic[i] = basic(i, npc.skills[i], ring && npc.skills[i] < 2);
            picture(40 + i * 96, 270, 70, Basic + i, "Dlg_NPC2.def", m_basic[i].frame);
            hint(Basic + i, m_basic[i].hint);
        }
        // First the extra skills it has, then the ones it could learn.
        for (i = 0; i < CommanderExtras; ++i)
            if (npc.abilities & 1 << i)
                m_extras.push_back(extra(i, 2 * i + 1, CommanderTexts::Standard));
        // The pair of basic skills predicts eligibility only in the standard rules.
        for (i = 0; standard && i < CommanderExtras; ++i) {
            int a, b;
            parents(i, a, b);
            if (!(npc.abilities & 1 << i) && npc.skills[a] && npc.skills[b])
                m_extras.push_back(extra(i, 2 * i + 2, CommanderTexts::Available));
        }
        for (i = 0; i < Slots; ++i)
            picture(57 + i * 93, 367, 46, Extra + i, "Dlg_NPC3.def", 0);
        if (m_extras.size() > Slots) {
            scroller(32, Back, "hsbtns3.def", KEYCODE_A, KEYCODE_LEFT);
            scroller(577, Forward, "hsbtns5.def", KEYCODE_D, KEYCODE_RIGHT);
        }
        scroll(0);
    }

    void scroller(int x, int id, const char* def, int key, int arrow)
    {
        if (!havePicture("of a commander", def, true))
            return;
        CSprite* sprite = ResourceManager::GetSprite(def);
        button* arrowButton = new button(x, 370, sprite->GetWidth(), sprite->GetHeight(), id, def, 0, 1, false, key);
        ResourceManager::Dispose(sprite);
        arrowButton->set_hotkey(arrow);
        append(arrowButton);
    }

    void scroll(int first)
    {
        m_first = first;
        for (int i = 0; i < Slots; ++i) {
            const bool shown = first + i < int(m_extras.size());
            iconWidget* icon = static_cast<iconWidget*>(GetWidget(Extra + i));
            icon->set_visible(shown);
            if (!shown)
                continue;
            icon->SetIconFrame(m_extras[first + i].frame);
            hint(Extra + i, m_extras[first + i].hint);
        }
        // The arrows stay on the sheet at both ends of the list.
        // 0x10007E26 and 0x10007E49 call widget::enable (slot 9).
        if (GetWidget(Back))
            GetWidget(Back)->enable(first > 0);
        if (GetWidget(Forward))
            GetWidget(Forward)->enable(first + Slots < int(m_extras.size()));
    }

    void choices()
    {
        if (!m_view.count)
            return;
        text(133, 422, 366, ChoiceTitle, dialogText(ImproveSkillLabel, "Choose a skill to improve:"), Yellow, Middle);
        for (int i = 0; i < m_view.count; ++i) {
            const int skill = m_view.choices[i];
            // Right click uses DlgNPC.Next even when the window marks
            // this choice with NextActive (wog native dialogs.era+8503).
            if (skill < CommanderSkills)
                m_choices[i] = basic(skill, m_view.npc->skills[skill] + 1);
            else {
                const int index = skill - CommanderSkills;
                m_choices[i] = extra(index, 72 + 2 * index, CommanderTexts::Standard);
            }
            picture(40 + i * 96, 445, 70, Choice + i, "Dlg_NPC2.def", 0);
            hint(Choice + i, m_choices[i].hint);
            frameChoice(i, i == 0);
        }
        m_marked = 0;
    }

    void frameChoice(int i, bool marked)
    {
        const int skill = m_view.choices[i];
        int frame = m_choices[i].frame;
        if (marked)
            frame = skill < CommanderSkills ? 42 + skill * 5 + m_view.npc->skills[skill] : frame + 1;
        static_cast<iconWidget*>(GetWidget(Choice + i))->SetIconFrame(frame);
    }

    void mark(int i)
    {
        frameChoice(m_marked, false);
        frameChoice(i, true);
        m_marked = i;
        DrawWindow(true);
    }

    int leave(message& msg, CommanderReply reply, int number)
    {
        m_reply = reply;
        m_number = number;
        return finish(msg, DIALOG_RETURN_OK);
    }

    static bool agrees(const std::string& question, int artifact = -1)
    {
        NormalDialog(question.c_str(), NORMAL_DIALOG_YESNO, -1, -1, artifact < 0 ? -1 : int(RES_ARTIFACT), artifact);
        return gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT;
    }

    // True when the window has to close.
    bool press(int item)
    {
        const int gear = item - Gear, choice = item - Choice;
        if (unsigned(gear) < Slots && !m_view.leveled && m_view.commands) {
            if (!agrees(m_gear[gear] + "\n\n" + dialogText(ConfirmTransfer, "Pass this Artifact to the Hero? "
                                        "Warning: Incremental bonuses (if any) will be LOST!"), m_view.npc->equipment[gear]))
                return false;
            m_reply = CommanderGives;
            m_number = gear;
            return true;
        }
        if (unsigned(choice) >= unsigned(m_view.count))
            return false;
        const u32 now = GameTime::Get();
        if (choice == m_marked && now - m_clicked < DoubleClick) {
            m_number = choice;
            return true;
        }
        mark(choice);
        m_clicked = now;
        return false;
    }

    void explain(int item) const
    {
        const int gear = item - Gear, basicOne = item - Basic, extraOne = item - Extra, choice = item - Choice;
        if (item == Dismiss)
            showPopup(modText("wnd.dlg_commander.bttn_dismiss_rmc"));
        else if (item == Skip)
            showPopup(skipHint());
        else if (item == Portrait || item == Name)
            showPopup(m_biography.c_str());
        else if (item == ClassName || (item == ClassTitle && m_view.stats->sheet == CommanderSheetCustom))
            showPopup(m_classText.c_str());
        else if (item == ClassSkill || item == ClassSkill + 1)
            showFrame("Dlg_NPC1.def", m_class[item - ClassSkill].frame, m_class[item - ClassSkill].text);
        else if (unsigned(gear) < Slots)
            showPopup(m_gear[gear].c_str(), RES_ARTIFACT, m_view.npc->equipment[gear]);
        else if (unsigned(basicOne) < Slots)
            showFrame("Dlg_NPC2.def", m_basic[basicOne].frame, m_basic[basicOne].text);
        else if (unsigned(extraOne) < Slots)
            showFrame("Dlg_NPC3.def", m_extras[m_first + extraOne].frame, m_extras[m_first + extraOne].text);
        else if (unsigned(choice) < unsigned(m_view.count))
            showFrame("Dlg_NPC2.def", m_choices[choice].frame, m_choices[choice].text);
    }

    // The button of "wog native dialogs.era" for many levels at once.
    void skipButton(int top)
    {
        if (!havePicture("of a commander", "iOKAL.def", true))
            return;
        append(new SkipFrame(211, top - 3, 68, 34));
        append(new button(213, top, 64, 30, Skip, "iOKAL.def", 0, 1, false, 0));
        hint(Skip, skipHint());
    }

public:
    CommanderWindow(const CommanderView& view)
        : HintWindow(634, heightFor(view), Line), m_view(view), m_texts(view.enhanced), m_creature(NULL),
          m_first(0), m_marked(-1), m_clicked(0), m_opened(GameTime::Get()), m_reply(CommanderClosed), m_number(-1)
    {
        const Commander& npc = *view.npc;
        const int kind = npc.faction;
        const int buttons = height - 76;
        int i;
        skillPictures(view.enhanced);

        append(new bitmapBorder(20, 70, 100, 130, 4, CreatureBackgroundNames[kind + 1], widget::BITMAP_BORDER));
        // wog native dialogs.era 0x10008BD6 starts widget 5 on walking
        // frame zero. Its first timer tick advances that same sequence.
        m_creature = new iconWidget(-130, -80, 100, 130, 5,
                                    akCreatureTypeTraits[eCreatureCommanderAttacker + kind].m_sprite_name, 0, cs_walk,
                                    false, 18, widget::ICON_WIDGET);
        append(m_creature);
        PictureItem* back = new PictureItem(0, 0, width, height, 1, view.count ? "Dlg_NPCu.pcx" : "Dlg_NPCn.pcx",
                                            widget::BITMAP_BORDER);
        back->SetPlayerPaletteColors(view.who && view.who->playerOwner >= 0 ? int(view.who->playerOwner)
                                                                            : gpGame->GetLocalPlayerGamePos());
        append(back);
        // It does not end the window by itself: handle_message() first takes the marked skill.
        button* okayButton = new button(285, buttons, 64, 30, DIALOG_RETURN_OK, "iOkay.def", 0, 1, false, KEYCODE_ESCAPE);
        okayButton->set_hotkey(KEYCODE_ENTER);
        if (!view.leveled)
            okayButton->set_hotkey(KEYCODE_SPACE);
        append(okayButton);
        hint(DIALOG_RETURN_OK, modText(view.leveled ? "wnd.dlg_commander.bttn_lvlup_hint"
                                                    : "wnd.dlg_commander.bttn_exit_hint"));
        if (view.leveled && view.many)
            skipButton(buttons);
        // The button is visible even on an enemy's sheet (0x10008E45).
        append(new button(564, buttons, 51, 35, Dismiss, "Dlg_NPCdel.def", 0, 1, false, KEYCODE_DELETE));
        if (npc.status != 1 || !view.commands)
            GetWidget(Dismiss)->enable(false);
        hint(Dismiss, dialogText(DismissLabel, "Dismiss Commander"));
        append(new textWidget(20, 70, 100, 130, "", dialogFont(MediumFont), White, Portrait, Middle));
        hint(Portrait, m_texts.hint(CommanderTexts::Portrait));
        append(new bitmapBackedTextWidget(8, height - 26, width - 16, 18, "", dialogFont(SmallFont), "AdRollvr.pcx", White,
                                          Line, Middle, widget::TEXT_WIDGET));
        if (npc.status == 2) {
            const char* dead = dialogText(DeadLabel, "!!! DEAD !!!");
            text(131, 18, 370, 8, dead, Red, Left);
            text(131, 18, 370, 9, dead, Red, Right);
        }

        const bool custom = view.stats->sheet == CommanderSheetCustom;
        m_classText = custom ? std::string(view.stats->description[0] ? view.stats->description : view.stats->classText)
                             : m_texts.classStory(kind);
        std::string name;
        view.identity(name, m_biography, m_classText);
        text(131, 18, 370, Name, view.leveled ? m_texts.levelTitle(name, npc.level + 1) : name,
             Yellow, Middle);
        hint(Name, dialogText(NameHint, "The Name of your Commander"));
        line(22, 46, 96, LevelValue, dialogText(LevelLabel, "Level:"), format_string("%d", npc.level + 1));
        text(16, 205, 110, 14, dialogText(ClassLabel, "Commander Class:"), Yellow, Middle);
        text(16, 220, 110, ClassName, custom ? std::string(view.stats->title) : m_texts.className(kind), White, Middle);
        hint(ClassName, m_texts.hint(CommanderTexts::Class));
        line(128, 46, 192, OwnerValue, dialogText(OwnerLabel, "Hero owner:"), view.who ? view.who->name : "");
        line(330, 46, 284, ExperienceValue, dialogText(ExperienceLabel, "Experience:"), format_string("%d", npc.experience));
        line(330, 68, 284, NextValue, dialogText(NextLevelLabel, "Next Level At:"), format_string("%d", view.stats->next));
        if (custom) {
            append(new textWidget(336, 90, 272, 66, view.stats->classText, dialogFont(MediumFont), Yellow,
                                  ClassTitle, Middle));
            hint(ClassTitle, view.stats->title);
        } else {
            title(377, 90, 192, ClassTitle, dialogText(ClassSkillsLabel, "Class specific skills"));
            title(133, 246, 366, BasicTitle, dialogText(BasicSkillsLabel, "Basic skills set of your Commander (may have 4 out of 6)"));
            title(133, 343, 366, ExtraTitle, dialogText(ExtraSkillsLabel, "Extra skills set of your Commander (may have 6 out of 15)"));
        }
        title(377, 159, 192, GearTitle, dialogText(GearLabel, "Artifacts"));
        values();
        for (i = 0; !custom && i < 2; ++i) {
            m_class[i].frame = 2 * kind + i;
            m_class[i].hint = m_texts.classAbilityHint(kind, i);
            m_class[i].text = !i && view.stats->classText[0] ? std::string(view.stats->classText)
                : colorTags(m_texts.classAbility(kind, i));
            picture(i ? 504 : 395, 113, 43, ClassSkill + i, "Dlg_NPC1.def", m_class[i].frame);
            hint(ClassSkill + i, m_class[i].hint);
        }
        for (i = 0; i < Slots; ++i) {
            if (npc.equipment[i] < 0)
                continue;
            m_gear[i] = m_texts.gear(npc.equipment[i], view.stats->gear[i]);
            picture(330 + i * 48, 184, 45, Gear + i, "artifact.def", npc.equipment[i]);
            hint(Gear + i, m_texts.hint(CommanderTexts::Artifact));
        }
        skills();
        choices();
    }

    virtual int handle_message(message& msg)
    {
        if (m_view.leveled && m_view.many && levelAutoConfirm(msg))
            return leave(msg, CommanderSkips, -1);
        if (msg.id == MESSAGE_KEY_DOWN) {
            const int choice = msg.codeX - KEYCODE_1;
            if (unsigned(choice) < unsigned(m_view.count)) {
                mark(choice);
                m_clicked = 0;
            }
        } else if (msg.id == MESSAGE_MOUSE_MOVE) {
            hover(msg.mouseX, msg.mouseY);
        } else if (msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_SELECT) {
            if (press(msg.codeY))
                return finish(msg, DIALOG_RETURN_OK);
        } else if (msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_RIGHT_SELECT) {
            explain(msg.codeY);
        } else if (msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_DESELECT) {
            if (msg.codeY == Skip)
                return leave(msg, CommanderSkips, -1);
            if (msg.codeY == DIALOG_RETURN_OK)
                return leave(msg, CommanderClosed, m_marked);
            if (msg.codeY == Dismiss) {
                if (agrees(dialogText(ConfirmDismissal, "Do you really want to dismiss this perfect Commander?")))
                    return leave(msg, CommanderDismissed, -1);
            } else if (msg.codeY == Back || msg.codeY == Forward) {
                scroll(m_first + (msg.codeY == Back ? -1 : 1));
                DrawWindow(true);
            }
        }
        if (gbGoSolo && GameTime::Get() - m_opened >= AutoClose)
            return leave(msg, CommanderClosed, m_marked);
        if (GameTime::IsPast(glTimers[GLOBAL_ANIMATION_TIMER_SLOT])) {
            m_creature->NextRandomFrame();
            DrawWindow(true);
            glTimers[GLOBAL_ANIMATION_TIMER_SLOT] =
                GameTime::NextFrameTime(glTimers[GLOBAL_ANIMATION_TIMER_SLOT], 100);
        }
        return MESSAGE_DISPATCH_CONSUME;
    }

    CommanderReply run(int& number)
    {
        show();
        number = m_number;
        return m_reply;
    }
};

}

std::string commanderExtras(const army* actor, hero* owner, std::vector<RankAbility>& skills)
{
    if (!settings().commanderSkills)
        return "";
    int abilities = commanderAbilities(actor, owner);
    if (!abilities)
        return "";
    const CommanderTexts texts(enhancedCommanders());
    skillPictures(enhancedCommanders());
    for (int i = 0; i < CommanderExtras; ++i)
        if (abilities & 1 << i) {
            RankAbility one;
            one.picture = 2 * i + 1;
            texts.extra(i, CommanderTexts::Standard, one.hint, one.text);
            skills.push_back(one);
        }
    return texts.abbreviations(abilities);
}

CommanderReply showCommander(const CommanderView& view, int& number)
{
    if (!havePicture("of a commander", view.count ? "Dlg_NPCu.pcx" : "Dlg_NPCn.pcx", false)) {
        number = view.count ? 0 : -1;
        return CommanderClosed;
    }
    CommanderWindow window(view);
    return window.run(number);
}
}
