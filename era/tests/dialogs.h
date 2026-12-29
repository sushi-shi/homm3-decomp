// Input paths used by the options and help windows. DoDialog forwards mouse
// movement to the window and button presses to the widgets. Keep the window
// off screen so this exercises both paths without loading pictures or sound.
#include "era_panels.h"
#include "era_help.h"
#include "era_levels.h"
#include "levelupwindow.h"
#include "era_window.h"
#include "era_options_window.h"
#include "era_menu_list.h"
#include "university_window.h"

namespace {
class TestPanel : public Era::PanelWindow {
    virtual void build()
    {
        label(0, 0, 20, 20, "", "", 0).does(1).says("left").atOnce = true;
        label(20, 0, 20, 20, "", "", 0).does(2).says("right").atOnce = true;
    }
    virtual void act(int, int) { pressed = under(); }
    virtual void explain(int, int) { explained = under(); behind = line; }
    virtual void hinted(const std::string& hint) { line = hint; }
    int under() const { return partUnderMouse() ? partUnderMouse()->action : 0; }

public:
    int pressed, explained;
    std::string line, behind;
    TestPanel() : PanelWindow(40, 80, 40, 20, false, Bare), pressed(0), explained(0)
    {
        ready();
        refresh();
    }
};
}

static void checkDialogInput()
{
    TestPanel panel;
    message msg;
    msg.id = MESSAGE_LEFT_BUTTON_DOWN;
    msg.mouseX = 61;
    msg.mouseY = 81;
    panel.BroadcastMessage(msg);
    check(panel.pressed == 2, "the first click can open a list under a stationary mouse");
    msg.id = MESSAGE_MOUSE_MOVE;
    msg.mouseX = 59;
    panel.handle_message(msg);
    check(panel.line == "left", "moving over the next part updates the hint line");
    msg.id = MESSAGE_RIGHT_BUTTON_DOWN;
    msg.mouseX = 60;
    panel.BroadcastMessage(msg);
    check(panel.explained == 2, "the right button explains the item at the click");
    check(panel.behind == "left" && panel.line == "right", "a popup covers the previous hint until dismissed");
    msg.id = MESSAGE_MOUSE_MOVE;
    msg.mouseX = 80;
    panel.handle_message(msg);
    check(panel.line.empty(), "moving out of the window clears the hint");

    // Both level-up windows use the modifier saved on the event.
    const int confirm[] = { KEYCODE_ENTER, KEYCODE_ESCAPE, KEYCODE_SPACE };
    for (int i = 0; i < 3; ++i) {
        msg.id = MESSAGE_KEY_DOWN;
        msg.codeX = confirm[i];
        msg.qualifier = 0;
        check(!Era::levelAutoConfirm(msg), "plain confirmation leaves future levels to the player");
        msg.qualifier = MESSAGE_MODIFIER_CONTROL;
        check(Era::levelAutoConfirm(msg), "Ctrl with Enter, Escape or Space skips the remaining choices");
        msg.id = MESSAGE_KEY_UP;
        check(Era::levelAutoConfirm(msg), "a Ctrl confirmation can reach the window on key release");
    }
    msg.id = MESSAGE_KEY_DOWN;
    msg.codeX = KEYCODE_1;
    check(!Era::levelAutoConfirm(msg), "Ctrl with a skill number does not leave the window");
    msg.id = MESSAGE_WIDGET;
    msg.codeY = DIALOG_RETURN_OK;
    msg.codeX = widget::WIDGET_SELECT;
    check(Era::levelAutoConfirm(msg), "Ctrl at the moment of pressing OK skips the remaining choices");
    msg.codeX = widget::WIDGET_DESELECT;
    check(Era::levelAutoConfirm(msg), "a release carrying Ctrl also confirms the choice");
    msg.codeX = widget::WIDGET_RIGHT_SELECT;
    check(!Era::levelAutoConfirm(msg), "Ctrl with the right mouse button preserves the choice");

    Era::LevelClicks outer(gpGame->GetHero(eHeroGier));
    Era::LevelClicks nested(gpGame->GetHero(eHeroRion));
    msg.codeX = widget::WIDGET_SELECT;
    msg.codeY = TLevelUpWindow::SKILLICON_1_ID;
    msg.qualifier = 0;
    check(!outer.input(msg.codeY, msg) && !nested.input(msg.codeY, msg) &&
          msg.codeY == TLevelUpWindow::SKILLICON_1_ID,
          "The same selected icon in a nested level window starts its own double click");

    Era::PictureBox choices = { 2, NULL, 0 };
    check(choices.keyChoice(-1, KEYCODE_TAB) == 1 && choices.keyChoice(1, KEYCODE_TAB) == -1 &&
          choices.keyChoice(-1, KEYCODE_LEFT) == 0 && choices.keyChoice(0, KEYCODE_LEFT) == -1,
          "Tab and the arrows select the two ends of a pair and stop there");
    check(choices.keyChoice(-1, KEYCODE_2) == 1 && choices.keyChoice(1, KEYCODE_4) == -1,
          "only keys for a picture on the screen select it");
    choices.count = 8;
    check(choices.keyChoice(-1, KEYCODE_RIGHT) == 0 && choices.keyChoice(7, KEYCODE_TAB) == 0 &&
          choices.keyChoice(0, KEYCODE_LEFT) == 7 && choices.keyChoice(0, KEYCODE_8) == 7,
          "an eight-picture question wraps in each direction and accepts all eight number keys");

    Era::helpAboutTown(&panel, 4);
    check(Era::townForHelp(&panel) == 4, "F1 opens the town shown in the quick view");
    Era::helpAboutTown(NULL);
    TestPanel garrison;
    Era::helpAboutTown(&garrison);
    check(Era::townForHelp(&garrison) == -1 && Era::townForHelp(&panel) == -1,
          "a garrison cannot inherit the last town");
    Era::helpAboutTown(&panel, 2);
    check(Era::townForHelp(&garrison) == -1 && Era::townForHelp(&panel) == 2,
          "only the visible town owns its Help subject");
    Era::helpAboutTown(NULL);
    Era::helpAboutTown(&panel);
    check(Era::townForHelp(&panel) == -1, "reusing a town window address for a garrison is safe");
    Era::helpAboutTown(NULL);

    // WoG's native options search uses the mod's code page even with
    // an English system locale. In CP936, 0x41 can be part of a letter.
    const std::wstring cyrillic = Era::optionSearchText("  \xA8\xC6\t  42\r\n", 1251);
    check(cyrillic == Era::optionSearchText("\xB8\xE6 42", 1251) &&
          cyrillic.size() == 5 && cyrillic[0] == 0x451 && cyrillic[1] == 0x436,
          "The WoG search folds Cyrillic case and collapses whitespace");
    const std::wstring doubleByte = Era::optionSearchText("\x81\x41", 936);
    check(doubleByte.size() == 1 && doubleByte[0] == 0x4e04 && doubleByte.find(L'a') == std::wstring::npos,
          "A trailing byte in a Chinese letter does not match an ASCII search");
    check(Era::optionSearchText("\tOPTION  27  ", 99999) == L"option 27",
          "A missing WoG search code page falls back to the system");

    // ERA_HelpDialog.era, MatchesWords and SearchObjectId. Empty Ctrl+F
    // accepts all titles (0x1002cfa8 to 0x1002d191).
    check(Era::HelpQuery("").matches("ERA Help / Quick guide"), "Ctrl+F starts with the whole help library");
    const Era::HelpQuery title("guide\t eRa");
    check(title.matches("ERA Help / Quick guide") && !title.matches("ERA Help / Working examples"),
          "every word must occur in the title, in any order and case");
    const Era::HelpQuery number(" 007 ");
    check(number.matches("Artifacts / Centaur's Axe", 7) && !number.matches("ERA Help / Quick guide") &&
          !number.matches("Artifacts / Sword", 70), "a catalogue ID is a whole number, independent of title");
    check(!Era::HelpQuery("7x").matches("Artifacts / Centaur's Axe", 7) &&
          !Era::HelpQuery("4294967303").matches("Artifacts / Centaur's Axe", 7),
          "invalid or overflowing numbers cannot select a catalogue item by ID");

    // Test only the address shown in the confirmation. Never open a link.
    const std::string issues = "https://github.com/ERA-Projects/era-project-eng/issues";
    std::string target;
    check(Era::linkTarget(issues, target) == Era::PageLink && target == issues,
          "the first WoG notification shows the complete issue tracker address");
    const std::string example = "mods\\wog\\lang\\era_notifications.json";
    check(Era::linkTarget(example, target) == Era::FileLink && target.size() > example.size() &&
          !stricmp(target.c_str() + target.size() - example.size(), example.c_str()),
          "the second WoG notification shows the path to its installed JSON document");
    check(Era::linkTarget("https://example.org/{title}", target) == Era::RefusedLink &&
          Era::linkTarget("https://example.org/\n", target) == Era::RefusedLink &&
          Era::linkTarget("Mods\\WoG\\plugin.exe", target) == Era::RefusedLink,
          "notification links cannot hide their address with formatting or open a program");
}

static hero* heroWithSkills(int count)
{
    hero* who = gpGame->GetHero(eHeroGier);
    who->id = eHeroGier;
    who->playerOwner = 0;
    who->numSSs = 0;
    memset(who->SSOrder, 0, sizeof(who->SSOrder));
    memset(who->SSLevel, 0, sizeof(who->SSLevel));
    for (int i = 0; i < count; ++i)
        who->GiveSS(i, 1);
    return who;
}

static void checkTenSkills()
{
    // 10SSkills.dll 0x10001030 and 0x10001810. The first eight widgets
    // are grouped by kind, the last six by skill.
    bool ids = true;
    int slot, part;
    for (int i = 0; i < 10; ++i)
        for (int k = 0; k < 3; ++k) {
            const int item = i < 8 ? 79 + i + 8 * k : 501 + (i - 8) * 3 + k;
            ids = ids && Era::skillItem(i, k) == item && Era::findSkillItem(item, slot, part) && slot == i && part == k;
        }
    check(ids && !Era::findSkillItem(500, slot, part) && !Era::findSkillItem(507, slot, part),
          "rollovers and clicks resolve the icon, name and rank of skills 1 through 10");
    hero* who = heroWithSkills(9);
    Era::SkillCard page[10];
    int pages;
    check(Era::shownSkills() == 10 && Era::maxSkills() == 10 && !Era::pagedSkills() &&
          Era::heroSkills(who, 0, page, pages) == 0 && pages == 1 && page[8].skill == 8 && page[9].skill == -1,
          "the ninth skill has a place and the tenth starts empty without a scrolling script");
    check(!type_university_window::atSkillLimit(*who), "a university can teach the tenth skill");
    who->hero_class = eClassKnight;
    i32& gold = who->get_player()->resources[GOLD];
    const i32 savedGold = gold;
    gold = type_university_window::TUITION - 1;
    const TSecondarySkill lesson = TSecondarySkill(9);
    check(!type_university_window::buySkill(*who, lesson, 0) && !who->SSLevel[lesson] &&
          gold == type_university_window::TUITION - 1, "tuition requires the entire price at purchase");
    ++gold;
    check(!type_university_window::buySkill(*who, lesson, 1) &&
          !type_university_window::buySkill(*who, eSecSkillPathfinding, 0) &&
          !type_university_window::buySkill(*who, eSecSkillNecromancy, 0) &&
          gold == type_university_window::TUITION && who->numSSs == 9,
          "a different payer, a known skill and a forbidden lesson spend nothing");
    check(type_university_window::buySkill(*who, lesson, 0) && !gold &&
          who->GiveSS(10, 1) == 0 && who->numSSs == 10 &&
          Era::heroSkills(who, 1, page, pages) == 0 && page[9].skill == 9,
          "university grants the tenth skill for one payment");
    check(type_university_window::atSkillLimit(*who), "the tenth skill closes the university offer");
    // A previous campaign scenario allowed eleven slots. Retain the skills as a crossover does.
    who->SSLevel[10] = 1;
    who->SSOrder[10] = 11;
    who->numSSs = 11;
    gold = type_university_window::TUITION;
    check(type_university_window::atSkillLimit(*who) &&
          !type_university_window::buySkill(*who, eSecSkillEagleEye, 0) &&
          gold == type_university_window::TUITION && !who->SSLevel[11] && who->numSSs == 11,
          "a crossover above the university limit keeps all skills and gold");
    gold = savedGold;
}

static void checkTenSkillPages()
{
    hero* who = heroWithSkills(12);
    Era::SkillCard page[10];
    int pages;
    check(type_university_window::atSkillLimit(*who), "option 824 also moves the tuition limit to twelve");
    const hero before = *who;
    check(Era::heroSkills(who, -1, page, pages, true) == 1 && pages == 2 &&
          page[0].skill == 10 && page[1].skill == 11 && page[1].rank == 1 &&
          who->numSSs == before.numSSs && !memcmp(who->SSOrder, before.SSOrder, sizeof(who->SSOrder)),
          "previewing the short skill page leaves all twelve learned slots alone");
    Era::SkillCard left[8], right[8], overview[8];
    Era::sideSkills(who, 0, left);
    Era::sideSkills(who, 1, right);
    Era::sideSkills(who, -1, overview);
    bool same = true;
    for (int i = 0; i < 8; ++i)
        same = same && left[i].skill == i && right[i].skill == i && overview[i].skill == i &&
               left[i].current(who) && right[i].picture() == overview[i].picture();
    check(same, "a meeting and the kingdom use eight current skill cards on both sides");
    const int choices[2] = {Era::skillOffer(10, 2), Era::skillOffer(11, 2)};
    Era::SkillCard next[2];
    Era::HeroSheetResult sheet;
    Era::levelSkills(who, -1, choices, 2, next, sheet);
    check(next[0].picture() == choices[0] && next[1].picture() == choices[1] &&
          next[0].rank == 2 && !next[1].current(who) && who->SSLevel[10] == 1 && who->SSLevel[11] == 1,
          "level cards show each proposed rank without granting either offer");
    check(Era::shownSkills() == 10 && Era::maxSkills() == 12 && who->numSSs == 12 &&
          Era::heroSkills(who, -1, page, pages) == 1 && pages == 2 &&
          page[0].skill == 10 && page[1].skill == 11 && page[2].skill == -1 && page[9].skill == -1,
          "Secondary Skills Scrolling line 74 counts ten places before the second page");
    check(Era::heroSkills(who, 2, page, pages) == 0 && page[0].skill == 0 && page[8].skill == 8 && page[9].skill == 9 &&
          who->numSSs == 10 && who->GetNthSS(9) == 9, "scrolling back fills both added skill widgets");
    check(type_university_window::atSkillLimit(*who), "both hidden lessons count toward tuition eligibility");

    // Closing on either page recounts every learned skill, including
    // the ones that were temporarily out of the visible slots.
    playerData& owner = gpGame->player[0];
    const int count = owner.numHeroes;
    const THeroID first = owner.heroes[0];
    owner.numHeroes = 1;
    owner.heroes[0] = who->id;
    const int slots[2][12] = {
        {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 0, 0},
        {0, 0, 3, 4, 5, 6, 7, 8, 9, 10, 1, 2}
    };
    for (int last = 0; last < 2; ++last) {
        Era::heroSkills(who, last, page, pages);
        Era::countSkills(0);
        bool learned = who->numSSs == 12;
        for (int skill = 0; skill < 12; ++skill)
            learned = learned && who->SSLevel[skill] == 1 && who->SSOrder[skill] == slots[last][skill];
        check(learned, last ? "closing on the short page leaves skills zero and one without slots"
                            : "closing on the full page leaves skills ten and eleven without slots");
    }
    Era::setSkill(who, 0, 0);
    check(who->numSSs == 11 && !type_university_window::atSkillLimit(*who) &&
          who->GetNthSS(0) == 10 && who->GetNthSS(9) == 9,
          "the short page remains displayed when the Market frees a skill");
    Era::setSkill(who, 10, 0);
    check(who->numSSs == 10 && who->GetNthSS(0) == 1 && who->GetNthSS(1) == 11 &&
          who->GiveSS(eSecSkillNecromancy, 1) == 1 && who->numSSs == 11,
          "selling a visible skill fills its gap before the next lesson");
    owner.numHeroes = count;
    owner.heroes[0] = first;
}
