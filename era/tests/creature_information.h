// Interface_EnhancedCreatureInformation.era in the game's creature windows.
#include "era_battle_panel.h"
#include "combatcontrolsubwindow.h"
#include "combatoptionswindow.h"
#include "viewarmywindow.h"
#include "era_creature_view.h"
#include "era_creatures.h"
#include "era_pixels.h"
#include "ResourceManager/modpicture.h"
#include "era_settings.h"
#include "border.h"
#include "textwdgt.h"

class CreatureCard : public heroWindow {
public:
    CreatureCard() : heroWindow(50, 50, 298, 311, DIALOG) {}
    ~CreatureCard() { delete_widgets(); }
    void attach() { AddWidgetsToMessageStream(); }
};

static void checkEffectColumn(army& stack, int effects)
{
    CreatureCard window;
    Era::RankSubject subject;
    subject.fighter = &stack;
    Era::settings().creatureSkills = 0;
    border* rim = new border(21, 235, 48, 34, TViewArmyWindow::CAST_BORDER_ID, widget::BITMAP_BORDER);
    border* cast = new border(21, 235, 48, 36, TViewArmyWindow::CAST_SPELL_ID, widget::BORDER);
    window.Widgets.push_back(rim);
    window.Widgets.push_back(cast);
    Era::CreatureView view(Era::BattleView, window, subject, eCreatureFaerieDragon, NULL);
    window.attach();
    Era::settings().creatureSkills = 1;
    check(rim->x + 1 == cast->x && rim->y + 1 == cast->y && cast->y == 307 &&
          rim->width == cast->width + 2 && rim->height == cast->height + 2,
          "The Faerie Dragon spell frame encloses its action after enlargement");
    const int shown = effects > 6 ? 5 : effects;
    for (int i = 0; i <= 6; ++i) {
        const army* expected = i < shown ? &stack : NULL;
        check(view.effectTarget(1000 + i) == expected && view.effectTarget(1100 + i) == expected,
              "Every visible timed effect and duration opens the same stack, never a blank place");
    }
    check(!view.effectTarget(221) && !view.effectTarget(3001) && !view.effectTarget(0x115B) &&
          (window.GetWidget(0x115B) != NULL) == (effects > 6),
          "Legacy slots stay inert and only an overflow adds the separate list button");
    if (widget* first = window.GetWidget(1000)) {
        first->hide();
        check(!view.effectTarget(1000), "An invisible spell icon cannot open the list");
    }
}

static void checkPanelLayout()
{
    heroWindow parent(0, 0, 800, 600, heroWindow::BACKDROP);
    border field(0, 0, 800, 555, 0, widget::BORDER);
    parent.AddWidget(&field, APPEND_PRIORITY);
    for (int step = 0; step < 3; ++step) {
        const bool extra = step != 1;
        Era::settings().battlePanel = extra;
        TCombatCreatureSubWindow full(1, 267, 78, 288, &parent,
                                     TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE);
        TCombatCreatureSubWindow compact(721, 429, 78, 126, &parent,
                                        TCombatOptionsWindow::CREATURE_INFO_LEVEL_COMPACT);
        check((full.m_parts != NULL) == extra && (compact.m_parts != NULL) == extra &&
              full.Height == (extra ? 374 : 288) && full.Y == (extra ? 194 : 267) &&
              compact.Y == 429 && compact.Height == 126 &&
              (parent.GetWidget(0xFA1) != NULL) == extra && (parent.GetWidget(0x1004) != NULL) == extra,
              "switching the panel off and back changes both layouts and their stats and spells");
        compact.detach();
        full.detach();
        check(parent.GetWidget(0) == &field && !parent.GetWidget(0x898) &&
              !parent.GetWidget(0xFA1) && !parent.GetWidget(0x1004),
              "removing the old panels leaves the battlefield and no stale controls");
    }
    parent.RemoveWidget(&field);
}

static void checkCreaturePanel()
{
    Maps::PlaceTexts labels("{\"eci.combat_dialog\":{\"active\":\"active\",\"wait\":\"waiting\","
                           "\"def\":\"defends\",\"done\":\"moved\"}}");
    TestBattle context;
    army& stack = context.battle->Armies[0][0];
    stack.Init(eCreaturePikeman, 12, NULL, COMBAT_ATTACKER, 0, 87, 1);
    stack.numTroops = 8;
    stack.sMonInfo.hitPoints = 20;
    stack.residualDamage = 3;
    stack.sMonInfo.numShots = 5;
    stack.sMonInfo.m_numSpells = 2;
    stack.retaliationCount = 200;
    stack.sMonInfo.attributes |= creatureDone | creatureDefending | creatureWaiting;
    typedef Era::PanelNumbers Lines;
    const Lines waiting(stack);
    check(waiting.text[Lines::HealthLeft] == "17" && waiting.text[Lines::Dead] == "4" &&
          waiting.text[Lines::State] == "waiting" && waiting.text[Lines::Retaliations] == "200" &&
          waiting.text[Lines::Shots] == "-" && waiting.text[Lines::Casts] == "2",
          "The panel reports health, losses, action, retaliations, shots and casts");
    stack.retaliationCount = 201;
    stack.sMonInfo.attributes &= ~creatureWaiting;
    stack.sMonInfo.attributes |= creatureShootingArmy;
    stack.numTroops = 15;
    const Lines defending(stack);
    check(defending.text[Lines::State] == "defends" && defending.text[Lines::Retaliations] == "99+" &&
          defending.text[Lines::Shots] == "5" && defending.text[Lines::Dead] == "0",
          "Defending takes priority over moved and extra troops do not give negative losses");
    stack.numTroops = 0;
    stack.sMonInfo.attributes &= ~creatureDefending;
    const Lines gone(stack);
    check(gone.text[Lines::HealthLeft] == "0" && gone.text[Lines::State] == "moved",
          "No health remains after the last unit dies");
    stack.sMonInfo.attributes &= ~creatureDone;
    check(Lines(stack).text[Lines::State] == "active", "A stack with its turn left is active");

    typedef Era::StackSpells Effects;
    stack.numTroops = 1;
    int i;
    for (i = 0; i < 6; ++i)
        stack.spellInfluence[eSpellShield + i] = 50;
    const Effects six(stack, Effects::Window);
    check(six.count == 6 && six.inColumn() == 6 && six.spells[0] == eSpellShield,
          "Six effects fit one column in spell order");
    for (; i < 13; ++i)
        stack.spellInfluence[eSpellShield + i] = 50;
    stack.spellInfluence[eSpellBind] = -1;
    const Effects list(stack, Effects::Window), panel(stack, Effects::Panel);
    check(list.count == 14 && list.inColumn() == 5 && list.spells[13] == eSpellBind,
          "A longer list keeps five pictures and the button for all effects");
    check(panel.count == 12 && panel.spells[0] == eSpellShield + 12 && panel.spells[11] == eSpellShield + 1,
          "The side panel shows the highest twelve spell numbers with positive durations");

    TTextResource* words = ResourceManager::GetText("genrltxt.txt");
    check(words != NULL, "Load the game's spell duration messages");
    if (words) {
        const TTextResource* previous = GameText;
        GameText = words;
        checkPanelLayout();
        for (i = 0; i < 13; ++i)
            stack.spellInfluence[eSpellShield + i] = 0;
        stack.spellInfluence[eSpellBind] = 0;
        checkEffectColumn(stack, 0);
        for (i = 0; i < 7; ++i) {
            stack.spellInfluence[eSpellShield + i] = 50;
            if (i == 0 || i >= 5)
                checkEffectColumn(stack, i + 1);
        }
        stack.spellInfluence[eSpellBind] = -1;
        border icon(0, 0, 24, 18, 1, widget::BITMAP_BORDER);
        check(Era::describeSpell(icon, stack, eSpellShield) == "x50" &&
              strstr(icon.get_help_text(), "50 rounds") &&
              !strcmp(icon.get_rclick_text(), akSpellTraits[eSpellShield].m_description[0]),
              "A timed spell shows its rounds and the description for a right click");
        check(Era::describeSpell(icon, stack, eSpellBind).empty() && strstr(icon.get_help_text(), "binder") &&
              Era::describeSpell(icon, stack, eSpellBerserk).empty() && strstr(icon.get_help_text(), "next attack") &&
              Era::describeSpell(icon, stack, eSpellDisruptiveRay).empty() &&
              strstr(icon.get_help_text(), "end of combat"),
              "Bind, Berserk and Disrupting Ray name what ends the spell");
        textWidget label;
        const int shown = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
        Era::setSpellRounds(label, icon, Era::describeSpell(icon, stack, eSpellBind));
        check(label.Text.empty() && !(label.status & shown),
              "An indefinite effect leaves no label to intercept the mouse");
        Era::setSpellRounds(label, icon, Era::describeSpell(icon, stack, eSpellShield));
        check(label.Text == "x50" && (label.status & shown) == shown &&
              !strcmp(label.get_help_text(), icon.get_help_text()) &&
              !strcmp(label.get_rclick_text(), icon.get_rclick_text()),
              "A timed effect restores the duration and both hints");
        Era::setSpellRounds(label, icon, "");
        check(label.Text.empty() && !(label.status & shown),
              "An empty slot clears the old count and leaves its area inactive");
        GameText = previous;
        ResourceManager::Dispose(words);
    }
}

// Compare the text as one widget and as separate labels with the same
// letters drawn using explicit colors. Each sample has room for two rows.
static bool sameHighlight(font& letters, const char* text, const std::string& expected)
{
    const int height = 2 * letters.fs.height + 4;
    Bitmap16Bit samples(250, 3 * height);
    samples.FillRect(0, 0, 250, 3 * height, 0);
    letters.DrawBoundedString(expected.c_str(), &samples, 0, 0, 250, height, font::PRIMARY, font::LEFT_JUSTIFIED);
    letters.DrawBoundedString(text, &samples, 0, height, 250, height, font::PRIMARY, font::LEFT_JUSTIFIED);
    std::vector<std::string> lines;
    letters.wrap_text(text, 250, lines);
    if (lines.empty() || lines.size() > 2)
        return false;
    for (int i = 0; i < lines.size(); ++i)
        letters.DrawBoundedString(lines[i].c_str(), &samples, 0, 2 * height + i * letters.fs.height,
                                  250, letters.fs.height + 4, font::PRIMARY, font::LEFT_JUSTIFIED);
    const int size = height * samples.GetPitch();
    return !memcmp(samples.GetMap(), samples.GetMap(0, height), size) &&
           !memcmp(samples.GetMap(), samples.GetMap(0, 2 * height), size);
}

// Stack experience gives the ability text a label per line. Rainbow keeps
// the label color in those strings even when the words have no color tags.
static void checkCreatureLabels()
{
    const unsigned red = Bitmap16Bit::red_mask, green = Bitmap16Bit::green_mask, blue = Bitmap16Bit::blue_mask;
    ResourceManager::SetPixelFormat(0xf800, 0x07e0, 0x001f);
    // The full-size WoG Fix Lite replacement has transparent pixels
    // around (17,37) and red cloth around (33,21). These are opposite
    // to the staff in the original DEF at the same two sample points.
    CSprite* artifacts = ResourceManager::GetSprite("Artifact.def");
    check(artifacts && artifacts->HasFrame(0, eArtifactWarlordsBanner), "Load the stack artifact pictures");
    if (artifacts) {
        Bitmap16Bit* medal = Era::smallFrame(*artifacts, eArtifactWarlordsBanner, 24, 24, 1);
        check(!*medal->GetMap(10, 20) && *medal->GetMap(12, 9) && *medal->GetMap(17, 12) &&
              !*medal->GetMap(0, 0) && !*medal->GetMap(23, 23),
              "The small banner keeps the replacement cloth and transparent edges");
        delete medal;
        ResourceManager::RedirectFrame("Artifact.def", eArtifactWarlordsBanner, "missing-banner-test.pcx");
        medal = Era::smallFrame(*artifacts, eArtifactWarlordsBanner, 24, 24, 1);
        ResourceManager::RedirectFrame("Artifact.def", eArtifactWarlordsBanner, NULL);
        check(*medal->GetMap(10, 20) && *medal->GetMap(12, 9) && !*medal->GetMap(17, 12),
              "Without replacement art small pictures fall back to the original DEF");
        delete medal;
        ResourceManager::Dispose(artifacts);
    }
    font* tiny = ResourceManager::GetFont("tiny.fnt");
    check(tiny != NULL, "Load the tiny font for the ability labels");
    if (tiny) {
        const std::string first = "Immune to jousting bonus.";
        const std::string second = "Flies. +1 morale. Hates devils.";
        std::vector<std::string> lines;
        tiny->wrap_text((first + "\n" + second).c_str(), 250, lines);
        check(lines.size() == 2 && lines[0] == "\x0b" + first + "\x1f" &&
              lines[1] == "\x0b" + second + "\x1f",
              "Each wrapped ability line stores the widget's color");
        if (lines.size() == 2) {
            const std::string labels[4] = { first, lines[0], "\x0e" + first + "\x1f", "\x0e" + lines[0] + "\x1f" };
            Bitmap16Bit samples(250, 80);
            samples.FillRect(0, 0, 250, 80, 0);
            for (int i = 0; i < 4; ++i)
                tiny->DrawBoundedString(labels[i].c_str(), &samples, 0, 20 * i, 250, 20,
                                        font::PRIMARY, font::CENTER_JUSTIFIED);
            const int size = 20 * samples.GetPitch();
            check(!memcmp(samples.GetMap(), samples.GetMap(0, 20), size) &&
                  memcmp(samples.GetMap(), samples.GetMap(0, 40), size) &&
                  !memcmp(samples.GetMap(), samples.GetMap(0, 60), size),
                  "The default ink draws exactly like ordinary text, even inside a red tag");
        }
        tiny->wrap_text("No \x0e" "jousting\x1f bonus.", 250, lines);
        check(lines.size() == 1 && lines[0] == "\x0bNo\x1f \x0e" "jousting\x1f \x0b" "bonus.\x1f",
              "Spaces between ordinary and colored words stay outside the color tags");
        const std::string bright = "\x03\x07\x07\x08";
        const char* nested = "{A {B} C} D";
        const char* colored = "\x0e" "A {B}\nC\x1f D";
        const std::string prefix = "\x0e" "A\x1f " + bright + "B\x1f\n";
        const bool previous = font::SetOldClosingBracketOpt(false);
        check(sameHighlight(*tiny, nested, bright + "A B C\x1f D"),
              "The inner closing brace restores the outer highlight");
        check(sameHighlight(*tiny, colored, prefix + "\x0e" "C\x1f D"),
              "A closing brace restores the surrounding red text across a line break");
        font::SetOldClosingBracketOpt(true);
        check(sameHighlight(*tiny, nested, bright + "A B\x1f C D"),
              "The old closing brace ends both nested highlights");
        check(sameHighlight(*tiny, colored, prefix + "C D"),
              "The old closing brace clears the surrounding red color too");
        check(sameHighlight(*tiny, "\x0e" "A \x0f" "B\x1f C\x1f", "\x0e" "A\x1f \x0f" "B\x1f \x0e" "C\x1f"),
              "An explicit closing tag still pops only its own color");
        font::SetOldClosingBracketOpt(previous);
        tiny->wrap_text("Next {round\n(1)} begins.", 250, lines);
        check(lines.size() == 2 && lines[0] == "\x0bNext\x1f " + bright + "round\x1f" &&
              lines[1] == bright + "(1)\x1f \x0b" "begins.\x1f",
              "A wrapped highlight reopens on the next line and restores ordinary ink after the brace");
        if (lines.size() == 2) {
            Bitmap16Bit label(250, 20);
            label.FillRect(0, 0, 250, 20, 0);
            tiny->DrawBoundedString(lines[1].c_str(), &label, 0, 0, 250, 20, font::PRIMARY, font::LEFT_JUSTIFIED);
            const unsigned short ink = TPalette16::Pixel(255, 231, 148);
            bool found = false;
            for (int row = 0; row < 20 && !found; ++row)
                for (int col = 0; col < 250; ++col)
                    if (*label.GetMap(col, row) == ink)
                        found = true;
            check(found, "The battle log's round number uses Rainbow's opaque ffe794ff");
        }
        const int exact = tiny->LineWidth("No xx");
        tiny->wrap_text("No {xx}", exact, lines);
        check(lines.size() == 1 && lines[0] == "\x0bNo\x1f " + bright + "xx\x1f",
              "The braces of a highlight take no room in an exact fit");
        tiny->wrap_text("No {xx}", exact - 1, lines);
        check(lines.size() == 2 && lines[1] == bright + "xx\x1f",
              "One pixel less moves the whole highlighted word to the next line");
        tiny->wrap_text("No xx", tiny->LineWidth("No x"), lines);
        check(lines.size() == 2 && lines[0] == "\x0bNo \x1f" && lines[1] == "\x0bxx\x1f",
              "A word that starts to fit leaves its separator inside the previous color span");
        tiny->wrap_text("No xx", tiny->LineWidth("No "), lines);
        check(lines.size() == 2 && lines[0] == "\x0bNo\x1f" && lines[1] == "\x0bxx\x1f",
              "A word with no room for its first letter leaves no separator");
        tiny->wrap_text("Shoots. ", 250, lines);
        check(lines.size() == 1 && lines[0] == "\x0bShoots.\x1f",
              "The Lizardman's ability label ends before the trailing space in CRTRAITS");
        ResourceManager::Dispose(tiny);
    }
    ResourceManager::SetPixelFormat(red, green, blue);
}

static bool hasSkillImage(const Era::RankSubject& subject, int frame)
{
    std::vector<Era::RankAbility> icons;
    std::string banner;
    if (!Era::rankAbilities(subject, icons, banner))
        return false;
    for (int i = 0; i < icons.size(); ++i)
        if (icons[i].picture == frame)
            return true;
    return false;
}

static void checkCommanderCard(hero* lead, bool reuse, bool icons)
{
    const char* text = "[Goblin] L:2,MP:6,MR:25%[MPRS]\nCasts Cure/Bless (2)";
    const char* concise = "[Goblin] L:2,MP:6,MR:25%\nCasts Cure/Bless (2)";
    TCreatureTypeTraits& kind = Era::creatureTable[eCreatureCommanderAttacker];
    const char* previous = kind.special_ability;
    kind.special_ability = text;
    CreatureCard window;
    if (reuse)
        window.Widgets.push_back(Era::abilityText(text, Era::ArmyView));
    const Era::RankSubject subject;
    Era::CreatureView view(Era::ArmyView, window, subject, eCreatureCommanderAttacker, lead);
    window.attach();
    textWidget* label = static_cast<textWidget*>(window.GetWidget(NO_WIDGET_ID));
    check(label && label->Text == (icons ? concise : text) &&
          (window.GetWidget(0x1194) != NULL) == icons &&
          (window.GetWidget(0x1197) != NULL) == icons,
          "Only the displayed Commander skills replace their own initials in reused and new descriptions");
    kind.special_ability = previous;
}

static void checkCreatureSkills()
{
    Era::Settings& options = Era::settings();
    hero* lead = gpGame->GetHero(eHeroRion);
    lead->playerOwner = 0;
    lead->heroArmy.Initialize();
    lead->heroArmy.Add(eCreaturePikeman, 10, 0);
    Era::RankSubject army, hire;
    army.group = &lead->heroArmy;
    army.slot = 0;
    hire.unit = eCreaturePikeman;
    // The Pikeman gains a two-hex attack at rank five (crexpbon.txt, 0 f B).
    check(hasSkillImage(army, 24), "The gray breath attack is visible on a new stack");
    options.inactiveCreatureSkills = 0;
    check(!hasSkillImage(army, 24) && hasSkillImage(hire, 24),
          "Hiding inactive abilities leaves the recruitment preview complete");
    Era::veteran(lead->heroArmy, 0, 100000, true);
    check(hasSkillImage(army, 23), "The veteran stack retains the active breath attack");
    options.creatureSkills = 0;
    Era::RankSheet sheet;
    check(!hasSkillImage(army, 23) && !hasSkillImage(hire, 24) && Era::rankSheet(army, sheet),
          "Hiding creature skills leaves the experience report available");

    Era::Commander officer = {0};
    check(Era::commanderState(lead, officer) && officer.status == 1, "The hero has a Commander");
    officer.abilities = (1 << 2) | (1 << 14);
    Era::saveCommander(lead->id, officer);
    std::vector<Era::RankAbility> pictures;
    Era::commanderExtras(NULL, lead, pictures);
    check(pictures.size() == 2 && pictures[0].picture == 5 && pictures[1].picture == 29,
          "Commander skills have their own pictures and switch");
    pictures.clear();
    officer.abilities = (1 << 2) | (1 << 4) | (1 << 10) | (1 << 11);
    Era::saveCommander(lead->id, officer);
    checkCommanderCard(lead, true, true);
    checkCommanderCard(lead, false, true);
    options.commanderSkills = 0;
    checkCommanderCard(lead, true, false);
    checkCommanderCard(lead, false, false);
    Era::commanderExtras(NULL, lead, pictures);
    check(pictures.empty(), "The Commander skills switch hides the pictures");
}

static void checkGarrisonBanner()
{
    hero* lead = gpGame->GetHero(eHeroRion);
    hero* other = gpGame->GetHero(eHeroCuthbert);
    lead->heroArmy.Initialize();
    lead->heroArmy.Add(eCreaturePikeman, 10, 0);
    check(Era::dropOnStack(lead, 0, eArtifactWarlordsBanner), "Give a banner to Rion's Pikemen");
    gpGame->garrisonPool.resize(gpGame->garrisonPool.size() + 1);
    garrison& post = gpGame->garrisonPool.back();
    post.garrisonArmy.Initialize();
    post.mapX = eHeroCuthbert;
    post.mapY = 1;
    post.mapZ = 0;
    lead->heroArmy.Swap(0, &post.garrisonArmy, 2);
    Era::RankSubject guard;
    guard.group = &post.garrisonArmy;
    guard.slot = 2;
    Era::RankSheet sheet;
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    check(Era::rankSheet(guard, sheet) && sheet.bearer < 0 && sheet.banners == 1 &&
          !Era::returnBanner(guard, false) && Headless::answers.size() == 1,
          "A garrison at (3,1) cannot pass its banner to a hero");
    check(!Era::dismissTroops(post.garrisonArmy, 2) && Era::rankSheet(guard, sheet) && sheet.banners == 1,
          "Dismissing a stationed stack cannot discard a banner without a hero recipient");
    post.mapY = 0;
    check(!Era::returnBanner(guard, true) && !Era::returnBanner(guard, false) &&
          Headless::answers.size() == 1 && Era::rankSheet(guard, sheet) && sheet.banners == 1 &&
          !other->HasArtifact(eArtifactWarlordsBanner),
          "A garrison at (3,0) cannot pass a banner to hero 3");
    gpGame->minePool.resize(gpGame->minePool.size() + 1);
    mine& shaft = gpGame->minePool.back();
    shaft.mapX = eHeroCuthbert;
    shaft.mapY = 0;
    shaft.m_guards.Initialize();
    post.garrisonArmy.Swap(2, &shaft.m_guards, 2);
    guard.group = &shaft.m_guards;
    check(!Era::returnBanner(guard, false) && Headless::answers.size() == 1 &&
          Era::rankSheet(guard, sheet) && sheet.banners == 1,
          "The mine's position identifies no hero who could take the banner");
    gpGame->townPool.resize(gpGame->townPool.size() + 1);
    town& city = gpGame->townPool.back();
    city.mapX = eHeroCuthbert;
    city.mapY = 0;
    city.ownTroops().Initialize();
    shaft.m_guards.Swap(2, &city.ownTroops(), 2);
    guard.group = &city.ownTroops();
    check(!Era::returnBanner(guard, false) && Headless::answers.size() == 1 &&
          Era::rankSheet(guard, sheet) && sheet.banners == 1 && !other->HasArtifact(eArtifactWarlordsBanner),
          "Town troops cannot send an equipped banner to the hero matching their column");
    city.ownTroops().Swap(2, &lead->heroArmy, 0);
    gpGame->townPool.pop_back();
    gpGame->minePool.pop_back();
    gpGame->garrisonPool.pop_back();
    guard.group = &lead->heroArmy;
    guard.slot = 0;
    check(!Era::returnBanner(guard, true) && Headless::answers.size() == 1 &&
          !Era::returnBanner(guard, false) && Headless::answers.empty() &&
          Era::rankSheet(guard, sheet) && sheet.banners == 1,
          "An upgrade preview and a declined return leave the equipped banner alone");
    const int key = lead->id * 7;
    Era::store(Era::StackBanner, key, 6);
    Era::store(Era::BannerCount, key, 3);
    for (int i = 0; i < HERO_BACKPACK_CAPACITY; ++i)
        lead->add_to_backpack(type_artifact(eArtifactBootsOfSpeed), -1);
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    check(!Era::returnBanner(guard, false) && Headless::answers.empty() &&
          Era::rankSheet(guard, sheet) && sheet.banners == 3 && sheet.banner == 5,
          "A full backpack leaves all three banners and the experience bonus equipped");
    lead->remove_backpack_artifact(0);
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    check(Era::returnBanner(guard, false) && Headless::answers.empty() &&
          lead->HasArtifact(eArtifactWarlordsBanner) && !other->HasArtifact(eArtifactWarlordsBanner),
          "A hero's own rank window returns one banner to the free backpack slot");
    {
        TGzFile save("state-test.gz", "wb6");
        check(Era::saveState(&save), "Save an army after returning one banner");
    }
    Era::clearState();
    {
        TGzFile save("state-test.gz", "rb");
        check(Era::loadState(&save) && Era::rankSheet(guard, sheet) && sheet.banners == 2 && sheet.banner == 5,
              "The other two banners retain their selected bonus after loading");
    }
    Era::removeStack(lead->heroArmy, 0);
    Headless::silence();
}

static void checkCreatureInformation()
{
    // The full and compact panels use actual LOD bitmaps and shrink every
    // spell frame as they attach. Report an incomplete test installation
    // before constructing a panel with null art.
    if (!ResourceManager::Open(false, true, NULL) ||
        !ResourceManager::PointToBitmapResource("CCrPop.pcx") ||
        !ResourceManager::PointToBitmapResource("SpellInf.pcx") ||
        !ResourceManager::PointToSpriteResource("spellint.def")) {
        check(false, "stage the battle panel bitmaps and spell sprites with era/tests/traits.py");
        return;
    }
    ResourceManager::SetPixelFormat(0xf800, 0x07e0, 0x001f);
    Era::Settings& options = Era::settings();
    const Era::Settings saved = options;
    Era::resetSettings();
    check(Era::viewEnlarged(Era::BattleView) && Era::viewEnlarged(Era::ArmyView) &&
          Era::viewEnlarged(Era::KindView) && options.creatureSkills && options.inactiveCreatureSkills &&
          options.commanderSkills && options.battlePanel, "The seven creature information switches start on");

    options.battleDialog = 0;
    check(!Era::viewEnlarged(Era::BattleView) && Era::viewEnlarged(Era::ArmyView) &&
          Era::viewEnlarged(Era::KindView), "Only the battle window returns to its original size");
    options.armyDialog = 0;
    check(!Era::viewEnlarged(Era::ArmyView) && Era::viewEnlarged(Era::KindView),
          "The army and recruitment windows have separate switches");
    options.recruitmentDialog = 0;
    check(!Era::viewEnlarged(Era::KindView) && Era::panelTop(267, true) == 194 &&
          Era::panelHeight(288, true) == 374 && Era::panelTop(43, true) == 0,
          "The larger battle panel works separately and stays on screen");
    const char* description = "Flies.\n\nNo retaliation.\nHates Devils.\nResurrects.";
    textWidget* compact = Era::abilityText(description, Era::ArmyView);
    font* tiny = ResourceManager::GetFont("tiny.fnt");
    check(compact->x == 22 && compact->y == 234 && compact->width == 192 && compact->height == 41 &&
          tiny && compact->Font == tiny && compact->Text == description,
          "The compact WoG window shifts the original label and keeps every line break");
    ResourceManager::Dispose(tiny);
    delete compact;
    check(Era::panelTop(429, false) == 429 && Era::panelHeight(126, false) == 126,
          "The spells-only panel keeps its size and position");
    options.battlePanel = 0;
    check(Era::panelTop(267, true) == 267 && Era::panelHeight(288, true) == 288,
          "The original panel returns when the switch is off");

    // Defaults in the release at 0x10027768. Zero and outlying values go through ReadDescriptionRect.
    Era::resetSettings();
    const Era::CreatureDescription usual;
    int across;
    check(usual.left == 24 && usual.top == 185 && usual.width == 250 && usual.height == 110 &&
          usual.alignment == 0 && usual.commanderSize(15, across) == 24 && across == 9,
          "The default description fits nine Commander skills across");
    options.descriptionX = -40;
    options.descriptionY = options.descriptionWidth = options.descriptionHeight = 0;
    options.descriptionAlignment = 2;
    const Era::CreatureDescription restored;
    check(restored.left == 8 && restored.top == 189 && restored.width == 250 && restored.height == 55 &&
          restored.alignment == 2, "Zero restores the fallback values and the left edge stops at eight");
    options.descriptionX = 230;
    options.descriptionWidth = options.descriptionHeight = 800;
    options.descriptionY = 229;
    const Era::CreatureDescription narrow;
    check(narrow.width == 48 && narrow.height == 72 && narrow.commanderSize(4, across) == 22 && across == 2,
          "The last column belongs to spells and the Commander icons shrink to fit");
    options.descriptionX = options.descriptionY = 800;
    const Era::CreatureDescription corner;
    check(corner.left == 262 && corner.top == 287 && corner.width == 16 && corner.height == 14 &&
          !corner.commanderSize(1, across), "A Commander keeps the words if no icon fits above them");

    Era::resetSettings();
    checkCreaturePanel();
    checkCreatureLabels();
    checkGarrisonBanner();
    checkCreatureSkills();

    Era::endScenario();
    check(!Era::plugins() && Era::viewEnlarged(Era::KindView) &&
          !Era::viewEnlarged(Era::BattleView) && !Era::viewEnlarged(Era::ArmyView),
          "The F1 creature catalogue opens the large recruitment window without a map");
    options.recruitmentDialog = 0;
    check(Era::nativeCreatureDialogs(Era::KindView) && !Era::viewEnlarged(Era::KindView),
          "The catalogue respects the recruitment switch and keeps the WoG ability text");
    options.recruitmentDialog = 1;
    gbRemoteOn = 1;
    check(!Era::nativeCreatureDialogs(Era::KindView) && !Era::viewEnlarged(Era::KindView),
          "A network game keeps the original creature window");
    gbRemoteOn = 0;
    options = saved;
}
