#include "va.h"

#include <stdio.h>

#include "struct.h"
#include "textresource.h"
#include "includes.h"
#include "window.h"
#include "widget.h"
#include "button.h"
#include "terrain.h"
#include "adventuremapwindow.h"

#include "advmgr.h"
#include "border.h"
#include "bottomviewsubwindow.h"
#include "forcefeedback.h"
#include "customcampaign.h"
#include "game.h"
#include "hero.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "mousemgr.h"
#include "prefs.h"
#include "puzzlewindow.h"
#include "quest.h"
#include "remote.h"
#include "seerhut.h"
#include "resourcedisplay.h"
#include "resourcemanager.h"
#include "systemoptionswindow.h"
#include "text.h"
#include "textntry.h"
#include "textwdgt.h"
#include "town.h"
#include "townmgr_globals.h"
#include "winmgr.h"

// The hero strip has a movement bar on the left and a mana bar on the right.
// The town strip contains only the portraits.
enum ELocatorLayout {
    HERO_STRIP_LEFT = 609,
    TOWN_STRIP_LEFT = 747,
    LOCATOR_TOP = 212,
    LOCATOR_ROW_HEIGHT = 32,
    LOCATOR_PORTRAIT_WIDTH = 48,
    LOCATOR_BAR_WIDTH = 8,
    HERO_PORTRAIT_LEFT = HERO_STRIP_LEFT + LOCATOR_BAR_WIDTH,
    HERO_STRIP_WIDTH = LOCATOR_PORTRAIT_WIDTH + 2 * LOCATOR_BAR_WIDTH,
    SELECTION_PANEL_LEFT = 605
};

// GoSolo remembers the local player's position while the computer plays.
DATA(0x00691208) bool gbGoSoloTest = false;
DATA(0x00691209) bool gbGoSolo = false;
DATA(0x0069120c) int giSoloPos = 0;

// Cheat codes use the second alphabet for ROT13.
DATA(0x0065f220)
const char* TCheatCode::a = "abcdefghijklmnopqrstuvwxyz";
DATA(0x0065f224)
const char* TCheatCode::b = "nopqrstuvwxyzabcdefghijklm";

VA(0x00401400, 0xC5)
MAC_ADDRESS(0x00026c, 0x20)
OD_ADDRESS(0x41acf0, 0xf9)
int TAdventureMapWindow::Open(int zOrder, bool update)
{
    // Windows adds a mouse enclosure for force feedback.
    int result = heroWindow::Open(zOrder, update);
    if (result == 0) {
        RECT area;
        area.left = 0;
        area.top = 0;
        area.right = SCREEN_WIDTH;
        area.bottom = SCREEN_HEIGHT;
        try {
            m_immersion = new force_feedback::t_enclosure(area, 10000, 16, 10000, true, false);
            m_immersion->start();
        }
        catch (const force_feedback::t_enclosure::t_create_failure&) {
        }
    }
    return result;
}

VA(0x004014d0, 0x3C)
MAC_ADDRESS(0x00028c, 0x20)
OD_ADDRESS(0x41ae30, 0x5c)
void TAdventureMapWindow::Close(bool update)
{
    delete m_immersion;
    m_immersion = NULL;
    heroWindow::Close(update);
}

// Dead in retail (never called; SoD 3.1 /Od 0x41af00, unconfirmed in Complete):
// The executive uses heroWindow::Sleep, which counts nested sleeps.
DC_ADDRESS(0x000370, 0x3e)
OD_ADDRESS(0x41af00, 0x4e)
DC_LOC(52, 5)
void TAdventureMapWindow::SleepAllWidgets(bool put_to_sleep)
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        (*it)->sleep(put_to_sleep);
}

VA(0x00402450, 0x5D3)
DC_ADDRESS(0x0003b0, 0x4ec)
MAC_ADDRESS(0x0002ac, 0x69c)  // anchor-global
OD_ADDRESS(0x41ca70, 0x6f3)
DC_LOC(63, 156)
static void CheckAdvCheatCode(std::string& chatString)
{
    DATA(0x0063a480) static const char trinityCode[] = "ajpgevavgl";
    DATA(0x0063a48c) static const char agentsCode[] = "ajpntragf";
    DATA(0x0063a498) static const char lotsOfGunsCode[] = "ajpybgfbsthaf";
    DATA(0x0063a4a8) static const char neoCode[] = "ajparb";
    DATA(0x0063a4b0) static const char followTheWhiteRabbitCode[] = "ajpsbyybjgurjuvgrenoovg";
    DATA(0x0063a4c8) static const char nebuchadnezzarCode[] = "ajparohpunqarmmne";
    DATA(0x0063a4dc) static const char morpheusCode[] = "ajpzbecurhf";
    DATA(0x0063a4e8) static const char oracleCode[] = "ajpbenpyr";
    DATA(0x0063a4f4) static const char whatIsTheMatrixCode[] = "ajpjungvfgurzngevk";
    DATA(0x0063a508) static const char ignoranceIsBlissCode[] = "ajpvtabenaprvfoyvff";
    DATA(0x0063a51c) static const char theConstructCode[] = "ajpgurpbafgehpg";
    DATA(0x0063a52c) static const char bluePillCode[] = "ajpoyhrcvyy";
    DATA(0x0063a538) static const char redPillCode[] = "ajperqcvyy";
    DATA(0x0063a544) static const char thereIsNoSpoonCode[] = "ajpgurervfabfcbba";
    DATA(0x0063a558) static const char zionCode[] = "ajpmvba";
    DATA(0x0063a560) static const char phisherPriceCode[] = "ajpcuvfurecevpr";
    hero* currentHero = gpGame->GetCurrHero();
    int i;
    bool cheatUsed = false;
    TCheatCode code(chatString.c_str());

    if (code.compare(trinityCode)
        && currentHero) {
        cheatUsed = true;
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            if (currentHero->heroArmy.armies[i] == eCreatureNone)
                currentHero->heroArmy.Add(eCreatureArchangel, 5, i);
        }
        gpAdvManager->UpdBottomView(true, true, true);
    } else if (code.compare(agentsCode)
               && currentHero) {
        cheatUsed = true;
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            if (currentHero->heroArmy.armies[i] == eCreatureNone)
                currentHero->heroArmy.Add(eCreatureBlackKnight, 10, i);
        }
        gpAdvManager->UpdBottomView(true, true, true);
    } else if (code.compare(lotsOfGunsCode)
               && currentHero) {
        cheatUsed = true;
        if (!currentHero->HasArtifact(eArtifactAmmoCart)) {
            currentHero->GiveArtifact(eArtifactAmmoCart, false, false);
        }
        if (!currentHero->HasArtifact(eArtifactBallista)) {
            currentHero->GiveArtifact(eArtifactBallista, false, false);
        }
        if (!currentHero->HasArtifact(eArtifactFirstAidTent)) {
            currentHero->GiveArtifact(eArtifactFirstAidTent, false, false);
        }
    } else if (code.compare(neoCode)
               && currentHero) {
        cheatUsed = true;
        int increment = currentHero->GetExperienceIncrement();
        currentHero->GiveExperience(increment);
    } else if (code.compare(followTheWhiteRabbitCode)
               && currentHero) {
        cheatUsed = true;
        currentHero->flags |= hero::HERO_FLAG_CHEAT_LUCK;
        gpAdvManager->UpdBottomView(true, true, true);
    } else if (code.compare(nebuchadnezzarCode)
               && currentHero) {
        cheatUsed = true;
        // Retail bug: this cheat doesn't redraw the hero's movement bar or
        // the route arrows. They show the old movement until something else
        // refreshes them. The level cheat above leaves the hero's old skills
        // in the info box in the same way.
        currentHero->flags |= hero::HERO_FLAG_CHEAT_MOVEMENT;
        currentHero->currMobility = currentHero->GetMobility();
        currentHero->maxMobility = currentHero->currMobility;
    } else if (code.compare(morpheusCode)
               && currentHero) {
        cheatUsed = true;
        currentHero->flags |= hero::HERO_FLAG_CHEAT_MORALE;
        gpAdvManager->UpdBottomView(true, true, true);
    } else if (code.compare(oracleCode)) {
        cheatUsed = true;
        gpCurPlayer->extraPuzzlePieces = TPuzzleWindow::PUZZLE_PIECE_COUNT;
        gpAdvManager->ViewPuzzle();
    } else if (code.compare(whatIsTheMatrixCode)) {
        cheatUsed = true;
        for (int level = 0; level < gpGame->GetNumMapLevels(); level++)
            // Retail bug: the radius is too short for the largest map. Six
            // tiles in the bottom right corner of each level stay hidden.
            gpGame->SetVisibility(0, 0, level, giCurPlayer, CHEAT_VISIBILITY_RADIUS, false);
        if (currentHero)
            gpAdvManager->Reseed();
        gpAdvManager->RedrawAdvScreen();
    } else if (code.compare(ignoranceIsBlissCode)) {
        cheatUsed = true;
        for (int level = 0; level < gpGame->GetNumMapLevels(); level++)
            gpGame->ResetVisibility(0, 0, level, NO_PLAYER,
                                    CHEAT_VISIBILITY_RADIUS);
        gpGame->ResetAllPlayerVisibility();
        if (currentHero)
            gpAdvManager->Reseed();
        gpAdvManager->RedrawAdvScreen();
    } else if (code.compare(theConstructCode)) {
        cheatUsed = true;
        for (i = 0; i < NUM_RESOURCES; i++)
            gpCurPlayer->resources[i] +=
                i == GOLD ? CHEAT_GOLD_BONUS : CHEAT_RESOURCE_BONUS;
        gpAdvManager->advWindow->UpdateResourceDisplay(true, true);
    } else if (code.compare(bluePillCode)) {
        cheatUsed = true;
        CheckEndGame(END_GAME_FORCE_DEFEAT);
    } else if (code.compare(redPillCode)) {
        cheatUsed = true;
        CheckEndGame(END_GAME_FORCE_VICTORY);
    } else if (code.compare(thereIsNoSpoonCode)
               && currentHero) {
        cheatUsed = true;
        // Retail bug: this lowers the points of a hero who has more.
        currentHero->mana = CHEAT_SPELL_POINTS;
        if (!currentHero->IsWieldingArtifact(eArtifactSpellbook)) {
            currentHero->GiveArtifact(type_artifact(eArtifactSpellbook));
        }
        for (i = 0; i < kNumSpells; i++)
            currentHero->AddSpell(i);
        gpAdvManager->UpdBottomView(true, true, true);
    } else if (code.compare(zionCode)) {
        cheatUsed = true;
        townCheat = !townCheat;
    } else if (code.compare(phisherPriceCode)) {
        ResourceManager::SaturatedGraphicsEasterEgg = !ResourceManager::SaturatedGraphicsEasterEgg;
        if (!ResourceManager::SaturatedGraphicsEasterEgg)
            ResourceManager::RemapGraphics();
        else
            ResourceManager::SaturateGraphics();
        gpAdvManager->RedrawAdvScreen();
    }

    if (cheatUsed) {
        chatString = (*GameText)[GENERAL_TEXT_CHEATER];
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.set_cheated(true);
    }
}

// Evidence: The Chinese build emits both methods after the window
// constructor that first uses this class.
class CAdventurMapChatEdit : public CGameChatEdit {
public:
    DC_ADDRESS(0x003274, 0x98)
    DC_LOC(257, 2)
    CAdventurMapChatEdit(
        int textWidgetX, int textWidgetY, int textWidgetWidth,
        int textWidgetHeight, int textStringSize, char* textString,
        char* textFontName, int colorIndex, font::EJustify justification,
        char* backgroundIconName, int backgroundFrame, int textWidgetId,
        int textWidgetStyle, int iReadType, int textInsetX, int textInsetY)
        : CGameChatEdit(textWidgetX, textWidgetY, textWidgetWidth,
                        textWidgetHeight, textStringSize, textString,
                        textFontName, colorIndex, justification,
                        backgroundIconName, backgroundFrame, textWidgetId,
                        textWidgetStyle, iReadType, textInsetX, textInsetY)
    {
    }

    // "gosolo" enables automatic combat and saves the local player's position.
    //
    // Chinese SoD 3.1 scans chat for cheats even in multiplayer. English
    // SoD 3.1 and Complete skip that step in multiplayer.
    VA(0x004022e0, 0x167)
    DC_ADDRESS(0x00330c, 0x108)
    MAC_ADDRESS(0x003e74, 0x118)  // anchor-string("gosolo") + anchor-callee(CheckAdvCheatCode)
    DC_LOC(261, 51)
    virtual void SendChat(const char* sChat, int toWho)
    {
        std::string chatString = sChat;

        if (!gpGame->IsMultiplayer())
            CheckAdvCheatCode(chatString);

        if (chatString == DATA_COMPGEN(0x0065f3cc, advChatGoSolo, "gosolo")) {
            if (!gbRemoteOn)
                giCurWatchPlayerBit = ALL_PLAYERS_MASK;
            gbGoSolo = true;
            giSoloPos = gpGame->GetLocalPlayerGamePos();
            gConfig.AutoBallista = 1;
            gConfig.AutoCatapult = 1;
            gConfig.AutoCreatures = 1;
            gConfig.AutoFirstAidTent = 1;
            gConfig.AutoSpells = 1;
            gConfig.iCombatSpeed = COMBAT_SPEED_FAST;
            gConfig.walkSpeed[0] = TSystemOptionsWindow::HERO_SPEED_JUMP;
            gConfig.walkSpeed[1] = TSystemOptionsWindow::HERO_SPEED_JUMP;
        }

        ::SendChat(chatString.c_str(), toWho);
        SendChatCleanup();
    }
};

VA(0x00401510, 0xCB5)
DC_ADDRESS(0x00089c, 0x300)
MAC_ADDRESS(0x000a34, 0x15e0)
OD_ADDRESS(0x41b000, 0x10fd)
DC_LOC(318, 169)
TAdventureMapWindow::TAdventureMapWindow()
    : heroWindow(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, BACKDROP),
      topHero(0),
      topTown(0),
      m_immersion(NULL)
{
    animate_in_background = false;
    ChatTextWidget = NULL;

    Widgets.reserve(NWIDGETS);

    Widgets.push_back(new border(
        ADVENTURE_VIEW_LEFT, ADVENTURE_VIEW_TOP,
        ADVENTURE_VIEW_WIDTH, ADVENTURE_VIEW_HEIGHT, MAP_ID, widget::BORDER));
    MapWidget = Widgets.back();
    Widgets.push_back(new border(
        ADVENTURE_RADAR_LEFT, ADVENTURE_RADAR_TOP,
        ADVENTURE_RADAR_SIZE, ADVENTURE_RADAR_SIZE, RADAR_ID, widget::BORDER));
    RadarWidget = Widgets.back();
    Widgets.push_back(new border(SELECTION_PANEL_LEFT, 389, 188, 182,
                                 SELECTION_WINDOW_ID, widget::BORDER));

    button* newButton = new button(
        679, 196, 32, 32, KINGDOM_OVERVIEW_ID,
        DATA_COMPGEN(0x0065F3C0, adventureIam002, "iam002.def"));
    newButton->set_hotkey(KEYCODE_K);
    Widgets.push_back(newButton);

    newButton = new button(
        711, 196, 32, 32, ELEVATION_TOGGLE_ID,
        DATA_COMPGEN(0x0065F268, adventureIam010, "iam010.def"));
    newButton->set_hotkey(KEYCODE_U);
    Widgets.push_back(newButton);

    newButton = new button(
        679, 228, 32, 32, QUEST_LOG_ID,
        DATA_COMPGEN(0x0065F3B4, adventureIam004, "iam004.def"));
    newButton->set_hotkey(KEYCODE_Q);
    Widgets.push_back(newButton);

    newButton = new button(
        711, 228, 32, 32, SLEEP_ID,
        DATA_COMPGEN(0x0065F250, adventureIam005, "iam005.def"));
    newButton->set_hotkey(KEYCODE_Z);
    Widgets.push_back(newButton);

    newButton = new button(
        679, 260, 32, 32, MOVE_ID,
        DATA_COMPGEN(0x0065F3A8, adventureIam006, "iam006.def"));
    newButton->set_hotkey(KEYCODE_M);
    Widgets.push_back(newButton);

    newButton = new button(
        711, 260, 32, 32, CAST_SPELL_ID,
        DATA_COMPGEN(0x0065F39C, adventureIam007, "iam007.def"));
    newButton->set_hotkey(KEYCODE_C);
    Widgets.push_back(newButton);

    newButton = new button(
        679, 292, 32, 32, ADVENTURE_OPTIONS_ID,
        DATA_COMPGEN(0x0065F390, adventureIam008, "iam008.def"));
    newButton->set_hotkey(KEYCODE_A);
    Widgets.push_back(newButton);

    newButton = new button(
        711, 292, 32, 32, SYSTEM_OPTIONS_ID,
        DATA_COMPGEN(0x0065F384, adventureIam009, "iam009.def"));
    newButton->set_hotkey(KEYCODE_O);
    Widgets.push_back(newButton);

    newButton = new button(
        679, 324, 64, 32, NEXT_HERO_ID,
        DATA_COMPGEN(0x0065F378, adventureIam000, "iam000.def"));
    newButton->set_hotkey(KEYCODE_H);
    Widgets.push_back(newButton);

    newButton = new button(
        679, 356, 64, 32, END_TURN_ID,
        DATA_COMPGEN(0x0065F36C, adventureIam001, "iam001.def"));
    newButton->set_hotkey(KEYCODE_E);
    Widgets.push_back(newButton);

    Widgets.push_back(new button(
        HERO_STRIP_LEFT, 196, HERO_STRIP_WIDTH, 16, HERO_UP_ID,
        DATA_COMPGEN(0x0065F360, adventureIam012, "iam012.def")));
    Widgets.push_back(new button(
        HERO_STRIP_LEFT, 372, HERO_STRIP_WIDTH, 16, HERO_DOWN_ID,
        DATA_COMPGEN(0x0065F354, adventureIam013, "iam013.def")));

    // Portraits and selection markers share the same button positions.
    int buttonWidth;
    int buttonHeight;
    int rowHeight;
    int i;
    int buttonX;
    int buttonY;
    int widgetId;
    // Dead in retail (never read; SoD 3.1 /Od 0x41b8bd, confirmed in Complete):
    // This string lives through widget creation but stays empty.
    std::string unusedText;

    buttonX = HERO_PORTRAIT_LEFT;
    buttonY = LOCATOR_TOP;
    rowHeight = LOCATOR_ROW_HEIGHT;
    buttonWidth = LOCATOR_PORTRAIT_WIDTH;
    buttonHeight = LOCATOR_ROW_HEIGHT;
    widgetId = HERO_0_ID;
    for (i = 0; i < NUM_HERO_BUTTONS; ++i) {
        m_heroPortraits[i] = new bitmapBorder(
            buttonX, buttonY, buttonWidth, buttonHeight, widgetId, NULL, widget::BITMAP_BORDER);
        Widgets.push_back(m_heroPortraits[i]);
        ++widgetId;
        buttonY += rowHeight;
    }

    buttonY = LOCATOR_TOP;
    for (i = 0; i < NUM_HERO_BUTTONS; ++i) {
        m_heroLocators[i] = new bitmapBorder(
            buttonX, buttonY, buttonWidth, buttonHeight,
            HERO_LOCATOR_0_ID + i, NULL, widget::BITMAP_BORDER);
        Widgets.push_back(m_heroLocators[i]);
        buttonY += rowHeight;
    }

    buttonX = HERO_STRIP_LEFT + 1;
    buttonY = LOCATOR_TOP + 1;
    rowHeight = LOCATOR_ROW_HEIGHT;
    buttonWidth = LOCATOR_BAR_WIDTH;
    buttonHeight = LOCATOR_ROW_HEIGHT;
    widgetId = HERO_MOVEMENT_0_ID;
    for (i = 0; i < NUM_HERO_BUTTONS; ++i) {
        Widgets.push_back(new iconWidget(
            buttonX, buttonY, buttonWidth, buttonHeight, widgetId,
            DATA_COMPGEN(0x0065F348, adventureImobil, "imobil.def")));
        ++widgetId;
        buttonY += rowHeight;
    }

    buttonX = HERO_PORTRAIT_LEFT + LOCATOR_PORTRAIT_WIDTH + 1;
    buttonY = LOCATOR_TOP + 1;
    rowHeight = LOCATOR_ROW_HEIGHT;
    buttonWidth = LOCATOR_BAR_WIDTH;
    buttonHeight = LOCATOR_ROW_HEIGHT;
    widgetId = HERO_MANA_0_ID;
    for (i = 0; i < NUM_HERO_BUTTONS; ++i) {
        Widgets.push_back(new iconWidget(
            buttonX, buttonY, buttonWidth, buttonHeight, widgetId,
            DATA_COMPGEN(0x0065F33C, adventureImana, "imana.def")));
        ++widgetId;
        buttonY += rowHeight;
    }

    Widgets.push_back(new button(
        TOWN_STRIP_LEFT, 196, LOCATOR_PORTRAIT_WIDTH, 16, TOWN_UP_ID,
        DATA_COMPGEN(0x0065F330, adventureIam014, "iam014.def")));
    Widgets.push_back(new button(
        TOWN_STRIP_LEFT, 372, LOCATOR_PORTRAIT_WIDTH, 16, TOWN_DOWN_ID,
        DATA_COMPGEN(0x0065F324, adventureIam015, "iam015.def")));

    buttonX = TOWN_STRIP_LEFT;
    buttonY = LOCATOR_TOP;
    rowHeight = LOCATOR_ROW_HEIGHT;
    buttonWidth = LOCATOR_PORTRAIT_WIDTH;
    buttonHeight = LOCATOR_ROW_HEIGHT;
    widgetId = TOWN_0_ID;
    for (i = 0; i < NUM_TOWN_BUTTONS; ++i) {
        Widgets.push_back(new iconWidget(
            buttonX, buttonY, buttonWidth, buttonHeight, widgetId,
            DATA_COMPGEN(0x0065F318, adventureItpa, "itpa.def")));
        ++widgetId;
        buttonY += rowHeight;
    }

    RolloverWidget = new bitmapBackedTextWidget(
        ADVENTURE_VIEW_LEFT, 556, ADVENTURE_VIEW_WIDTH, 18, NULL,
        DATA_COMPGEN(0x0065F2F8, adventureSmallFont, "smalfont.fnt"),
        DATA_COMPGEN(0x0065F308, adventureRolloverBack, "AdRollvr.pcx"),
        font::PRIMARY, ROLLOVER_ID, font::CENTER_JUSTIFIED, widget::TEXT_WIDGET);
    Widgets.push_back(RolloverWidget);

    ChatTextWidget = new textWidget(
        54, 100, 520, 440, NULL,
        DATA_COMPGEN(0x0065F2EC, adventureMediumFont, "medfont.fnt"),
        font::CHAT, CHAT_TEXT_ID, font::BOTTOM_JUSTIFIED);
    Widgets.push_back(ChatTextWidget);

    chatEdit = new CAdventurMapChatEdit(
        ADVENTURE_VIEW_LEFT, 556, ADVENTURE_VIEW_WIDTH, 18, CHAT_LINE_LIMIT,
        DATA_COMPGEN(0x00691210, adventureRolloverEmptyText, ""),
        DATA_COMPGEN(0x0065F2F8, adventureChatSmallFont, "smalfont.fnt"),
        font::WHITE, font::LEFT_JUSTIFIED,
        DATA_COMPGEN(0x0065F308, adventureChatBackground, "AdRollvr.pcx"),
        0, CHAT_EDIT_ID, widget::TEXT_ENTRY_WIDGET, 0, 7, 5);
    Widgets.push_back(chatEdit);

    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }

    bottom_view = NULL;
    ResourceDisplay = new TResourceDisplay(this, false);
}

VA_COMPGEN(0x00402ae0, 0x21, SCALAR_DELETING_DTOR, TAdventureMapWindow)

VA(0x00402b10, 0x77)
DC_ADDRESS(0x000b9c, 0x54)
MAC_ADDRESS(0x002160, 0x94)
OD_ADDRESS(0x41d750, 0x97)
DC_LOC(489, 14)
TAdventureMapWindow::~TAdventureMapWindow()
{
    if (ResourceDisplay)
        delete ResourceDisplay;
    ClearBottomView();
    delete_widgets();
}

VA(0x00402b90, 0x24)
DC_ADDRESS(0x000bf0, 0x2a)
MAC_ADDRESS(0x0021f4, 0x4c)
OD_ADDRESS(0x41d810, 0x52)
DC_LOC(505, 7)
void TAdventureMapWindow::animate_bottom_view(bool in_background)
{
    if (in_background && !animate_in_background)
        return;
    if (bottom_view)
        bottom_view->animate();
}

VA(0x00402bc0, 0x4E)
DC_ADDRESS(0x000c1c, 0x40)
MAC_ADDRESS(0x002240, 0x80)
OD_ADDRESS(0x41d880, 0x89)
DC_LOC(514, 10)
void TAdventureMapWindow::draw_bottom_view(bool update)
{
    if (!bottom_view)
        return;
    bottom_view->Draw(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    if (update)
        gpWindowManager->UpdateScreen(bottom_view->X, bottom_view->Y,
            bottom_view->Width, bottom_view->Height);
}

VA(0x00402c10, 0x3C)
DC_ADDRESS(0x000c5c, 0x1e)
MAC_ADDRESS(0x0022c0, 0x3c)
OD_ADDRESS(0x41d930, 0x29)
DC_LOC(526, 4)
void TAdventureMapWindow::set_bottom_view(type_bottom_view_window* new_view)
{
    ClearBottomView();
    bottom_view = new_view;
}

VA(0x00402c50, 0x218)
DC_ADDRESS(0x000c7c, 0x10c)
MAC_ADDRESS(0x0022fc, 0x220)
OD_ADDRESS(0x41d970, 0x2cd)
DC_LOC(532, 73)
int TAdventureMapWindow::convertID2HelpID(int id) const
{
    int helpID;

    if (id < 0)
        return -1;

    switch (id) {
    case RADAR_ID:
        helpID = HELP_RADAR;
        break;
    case SELECTION_WINDOW_ID:
        helpID = HELP_SELECTION_WINDOW;
        break;
    case KINGDOM_OVERVIEW_ID:
        helpID = HELP_KINGDOM_OVERVIEW;
        break;
    case ELEVATION_TOGGLE_ID:
        helpID = HELP_ELEVATION_TOGGLE;
        break;
    case QUEST_LOG_ID:
        helpID = HELP_QUEST_LOG;
        break;
    case SLEEP_ID:
        helpID = HELP_SLEEP;
        break;
    case MOVE_ID:
        helpID = HELP_MOVE;
        break;
    case CAST_SPELL_ID:
        helpID = HELP_CAST_SPELL;
        break;
    case ADVENTURE_OPTIONS_ID:
        helpID = HELP_ADVENTURE_OPTIONS;
        break;
    case SYSTEM_OPTIONS_ID:
        helpID = HELP_SYSTEM_OPTIONS;
        break;
    case NEXT_HERO_ID:
        helpID = HELP_NEXT_HERO;
        break;
    case END_TURN_ID:
        helpID = HELP_END_TURN;
        break;
    case HERO_UP_ID:
        helpID = HELP_HERO_UP;
        break;
    case HERO_DOWN_ID:
        helpID = HELP_HERO_DOWN;
        break;

    case HERO_0_ID:
    case HERO_1_ID:
    case HERO_2_ID:
    case HERO_3_ID:
    case HERO_4_ID:
    case HERO_MOVEMENT_0_ID:
    case HERO_MOVEMENT_1_ID:
    case HERO_MOVEMENT_2_ID:
    case HERO_MOVEMENT_3_ID:
    case HERO_MOVEMENT_4_ID:
    case HERO_MANA_0_ID:
    case HERO_MANA_1_ID:
    case HERO_MANA_2_ID:
    case HERO_MANA_3_ID:
    case HERO_MANA_4_ID:
    case HERO_LOCATOR_0_ID:
    case HERO_LOCATOR_1_ID:
    case HERO_LOCATOR_2_ID:
    case HERO_LOCATOR_3_ID:
    case HERO_LOCATOR_4_ID:
        helpID = HELP_HERO;
        break;

    case TOWN_UP_ID:
        helpID = HELP_TOWN_UP;
        break;
    case TOWN_DOWN_ID:
        helpID = HELP_TOWN_DOWN;
        break;
    case TOWN_0_ID:
    case TOWN_1_ID:
    case TOWN_2_ID:
    case TOWN_3_ID:
    case TOWN_4_ID:
        helpID = HELP_TOWN;
        break;

    case TResourceDisplay::GOLD_ID:
    case TResourceDisplay::GOLD_ICON_ID:
        helpID = TResourceDisplay::HELP_GOLD;
        break;
    case TResourceDisplay::WOOD_ID:
    case TResourceDisplay::WOOD_ICON_ID:
        helpID = TResourceDisplay::HELP_WOOD;
        break;
    case TResourceDisplay::MERCURY_ID:
    case TResourceDisplay::MERCURY_ICON_ID:
        helpID = TResourceDisplay::HELP_MERCURY;
        break;
    case TResourceDisplay::ORE_ID:
    case TResourceDisplay::ORE_ICON_ID:
        helpID = TResourceDisplay::HELP_ORE;
        break;
    case TResourceDisplay::SULFUR_ID:
    case TResourceDisplay::SULFUR_ICON_ID:
        helpID = TResourceDisplay::HELP_SULFUR;
        break;
    case TResourceDisplay::CRYSTAL_ID:
    case TResourceDisplay::CRYSTAL_ICON_ID:
        helpID = TResourceDisplay::HELP_CRYSTAL;
        break;
    case TResourceDisplay::GEMS_ID:
    case TResourceDisplay::GEMS_ICON_ID:
        helpID = TResourceDisplay::HELP_GEMS;
        break;
    case TResourceDisplay::DAY_ID:
        helpID = TResourceDisplay::HELP_DAY;
        break;
    case ROLLOVER_ID:
        helpID = HELP_ROLLOVER;
        break;
    default:
        helpID = -1;
        break;
    }
    return helpID;
}

VA(0x00402e70, 0x195)
DC_ADDRESS(0x000d88, 0x14e)
MAC_ADDRESS(0x00251c, 0x204)
OD_ADDRESS(0x41dcf0, 0x239)
DC_LOC(609, 64)
bool TAdventureMapWindow::ProcessRightSelect(const message& msg)
{
    playerData* player = gpGame->GetLocalPlayer();

    switch (msg.codeY) {
    case HERO_0_ID:
    case HERO_1_ID:
    case HERO_2_ID:
    case HERO_3_ID:
    case HERO_4_ID:
    case HERO_LOCATOR_0_ID:
    case HERO_LOCATOR_1_ID:
    case HERO_LOCATOR_2_ID:
    case HERO_LOCATOR_3_ID:
    case HERO_LOCATOR_4_ID: {
        const int rightEdge = SELECTION_PANEL_LEFT;
        const int quickViewWidth = QUICK_VIEW_WIDTH;
        // Dead in retail (never read; SoD 3.1 /Od 0x41dd49, unconfirmed in Complete):
        // The quick view height is still initialized alongside its width.
        const int quickViewHeight = QUICK_VIEW_HEIGHT;
        int slot;
        if (msg.codeY < HERO_LOCATOR_0_ID)
            slot = msg.codeY - HERO_0_ID;
        else
            slot = msg.codeY - HERO_LOCATOR_0_ID;

        widget* portrait = GetWidget(msg.codeY);
        if (!portrait)
            return false;

        if (topHero + slot >= player->numHeroes)
            return false;

        int centerY = portrait->y + portrait->height / 2;
        gpAdvManager->HeroQuickView(player->heroes[topHero + slot],
            rightEdge - quickViewWidth / 2, centerY, false);
        return true;
    }

    case TOWN_0_ID:
    case TOWN_1_ID:
    case TOWN_2_ID:
    case TOWN_3_ID:
    case TOWN_4_ID: {
        const int rightEdge = SELECTION_PANEL_LEFT;
        const int quickViewWidth = QUICK_VIEW_WIDTH;
        // Dead in retail (never read; SoD 3.1 /Od 0x41de01, unconfirmed in Complete):
        // The quick view height is still initialized alongside its width.
        const int quickViewHeight = QUICK_VIEW_HEIGHT;
        widget* portrait = GetWidget(msg.codeY);
        if (!portrait)
            return false;

        int centerY = portrait->y + portrait->height / 2;
        gpAdvManager->TownQuickView(player->towns[topTown + msg.codeY - TOWN_0_ID],
            rightEdge - quickViewWidth / 2, centerY, false);
        return true;
    }

    default: {
        int helpID = convertID2HelpID(msg.codeY);
        if (helpID < 0)
            return false;

        int width;
        int height;
        const char* text = gAdventureWindowHelp[helpID].RightClick;
        get_quickview_size(text, &width, &height);
        int dialogX = advManager::ADVENTURE_SCREEN_WIDTH - width - 16;
        int dialogY = (SCREEN_HEIGHT - height) / 2 - 10;
        NormalDialog(text, NORMAL_DIALOG_POPUP, dialogX, dialogY);
        return true;
    }
    }
}

VA(0x00403010, 0x20A)
DC_ADDRESS(0x000ed8, 0x204)
MAC_ADDRESS(0x002720, 0x2ec)
OD_ADDRESS(0x41dfc0, 0x2bb)
DC_LOC(678, 123)
bool TAdventureMapWindow::ProcessHover(int hx, int hy)
{
    DATA(0x0065f228)
    static int lastIMHoverID = NO_WIDGET_ID;

    playerData* player = gpGame->GetLocalPlayer();
    if (chatEdit->focus)
        return true;

    int hoverID = findWidget(hx, hy);
    if (hoverID != lastIMHoverID) {
        const char* rolloverText = DATA_COMPGEN(
            0x00691210, adventureRolloverEmptyText, "");
        lastIMHoverID = hoverID;

        if (hoverID == NO_WIDGET_ID) {
            gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        } else {
            switch (hoverID) {
            case HERO_0_ID:
            case HERO_1_ID:
            case HERO_2_ID:
            case HERO_3_ID:
            case HERO_4_ID:
            case HERO_MOVEMENT_0_ID:
            case HERO_MOVEMENT_1_ID:
            case HERO_MOVEMENT_2_ID:
            case HERO_MOVEMENT_3_ID:
            case HERO_MOVEMENT_4_ID:
            case HERO_MANA_0_ID:
            case HERO_MANA_1_ID:
            case HERO_MANA_2_ID:
            case HERO_MANA_3_ID:
            case HERO_MANA_4_ID:
            case HERO_LOCATOR_0_ID:
            case HERO_LOCATOR_1_ID:
            case HERO_LOCATOR_2_ID:
            case HERO_LOCATOR_3_ID:
            case HERO_LOCATOR_4_ID: {
                THeroID heroID;
                if (hoverID >= HERO_0_ID && hoverID <= HERO_4_ID)
                    heroID = player->heroes[
                        topHero + hoverID - HERO_0_ID];
                else if (hoverID >= HERO_MOVEMENT_0_ID
                         && hoverID <= HERO_MOVEMENT_4_ID)
                    heroID = player->heroes[
                        topHero + hoverID - HERO_MOVEMENT_0_ID];
                else if (hoverID >= HERO_MANA_0_ID
                         && hoverID <= HERO_MANA_4_ID)
                    heroID = player->heroes[
                        topHero + hoverID - HERO_MANA_0_ID];
                else
                    heroID = player->heroes[
                        topHero + hoverID - HERO_LOCATOR_0_ID];

                if (heroID != eHeroNone) {
                    hero* mapHero = gpGame->GetHero(heroID);
                    sprintf(gText,
                        (*GameText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                        mapHero->name, mapHero->get_class_name());
                    rolloverText = gText;
                }
                break;
            }

            case TOWN_0_ID:
            case TOWN_1_ID:
            case TOWN_2_ID:
            case TOWN_3_ID:
            case TOWN_4_ID: {
                int townID = player->towns[
                    topTown + hoverID - TOWN_0_ID];
                if (townID != NO_TOWN_ID) {
                    const town* mapTown = gpGame->GetTown(townID);
                    sprintf(gText, DATA_COMPGEN(
                        0x0065f3d4, adventureTownRolloverFormat, "%s, %s"),
                        mapTown->cName.c_str(), mapTown->GetTypeName());
                    rolloverText = gText;
                }
                break;
            }

            case TResourceDisplay::WOOD_ID:
            case TResourceDisplay::MERCURY_ID:
            case TResourceDisplay::ORE_ID:
            case TResourceDisplay::SULFUR_ID:
            case TResourceDisplay::CRYSTAL_ID:
            case TResourceDisplay::GEMS_ID:
            case TResourceDisplay::GOLD_ID:
            case TResourceDisplay::DAY_ID:
            case TResourceDisplay::WOOD_ICON_ID:
            case TResourceDisplay::MERCURY_ICON_ID:
            case TResourceDisplay::ORE_ICON_ID:
            case TResourceDisplay::SULFUR_ICON_ID:
            case TResourceDisplay::CRYSTAL_ICON_ID:
            case TResourceDisplay::GEMS_ICON_ID:
            case TResourceDisplay::GOLD_ICON_ID:
                break;
            default:
                int helpID = convertID2HelpID(hoverID);
                if (helpID >= 0)
                    rolloverText = gAdventureWindowHelp[helpID].Rollover;
                break;
            }
        }

        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
            ROLLOVER_ID, reinterpret_cast<int>(rolloverText));
        DrawWindow(false, ROLLOVER_ID, ROLLOVER_ID);
        gpWindowManager->UpdateScreen(RolloverWidget->x + x,
            RolloverWidget->y + y, RolloverWidget->width,
            RolloverWidget->height);
    }
    return true;
}

VA(0x00403220, 0x59)
DC_ADDRESS(0x0010dc, 0x4)
MAC_ADDRESS(0x002a1c, 0x94)
OD_ADDRESS(0x41e3b0, 0x78)
DC_LOC(805, 2)  // DC stub
void TAdventureMapWindow::DoHeroKnob(bool up)
{
    playerData* player = gpGame->GetLocalPlayer();
    if (up) {
        if (topHero > 0)
            topHero--;
    } else {
        if (topHero < player->numHeroes - NUM_HERO_BUTTONS)
            topHero++;
    }
    UpdateHeroLocators();
}

VA(0x00403280, 0x59)
DC_ADDRESS(0x0010e0, 0x4)
MAC_ADDRESS(0x002ab0, 0x94)
OD_ADDRESS(0x41e450, 0x78)
DC_LOC(827, 2)  // DC stub
void TAdventureMapWindow::DoTownKnob(bool up)
{
    playerData* player = gpGame->GetLocalPlayer();
    if (up) {
        if (topTown > 0)
            topTown--;
    } else {
        if (topTown < player->numTowns - NUM_TOWN_BUTTONS)
            topTown++;
    }
    UpdateTownLocators();
}

VA(0x004032e0, 0x134)
DC_ADDRESS(0x0010e4, 0x4)
MAC_ADDRESS(0x002b44, 0x204)
OD_ADDRESS(0x41e4f0, 0x1e9)
DC_LOC(853, 2)  // DC stub
void TAdventureMapWindow::UpdateHeroLocators(int top, bool drawWin,
                                             bool update)
{
    playerData* player = gpGame->GetLocalPlayer();
    if (!player->IsHuman())
        return;

    if (top >= 0 && (top < topHero || top >= topHero + NUM_HERO_BUTTONS)) {
        if (top > player->numHeroes - NUM_HERO_BUTTONS)
            top = player->numHeroes - NUM_HERO_BUTTONS;
        if (top < 0)
            top = 0;
        topHero = top;
    }

    int i;
    for (i = 0; i < NUM_HERO_BUTTONS; i++)
        UpdateHeroLocator(i, false, false);

    if (!topHero)
        WidgetSetStatus(HERO_UP_ID, widget::WIDGET_DIMMED);
    else
        WidgetClearStatus(HERO_UP_ID, widget::WIDGET_DIMMED);

    if (player->numHeroes <= topHero + NUM_HERO_BUTTONS)
        WidgetSetStatus(HERO_DOWN_ID, widget::WIDGET_DIMMED);
    else
        WidgetClearStatus(HERO_DOWN_ID, widget::WIDGET_DIMMED);

    if (drawWin) {
        DrawWindow(false);

        for (int slot = 0; slot < NUM_HERO_BUTTONS; slot++) {
            THeroID heroId = player->heroes[topHero + slot];
            if (heroId != eHeroNone && !gbAllBlack
                && heroId == player->currHero) {
                m_heroLocators[slot]->set_visible(true);
                m_heroLocators[slot]->SetImage("hpsyyy.pcx");
                m_heroLocators[slot]->Draw();
                break;
            }
        }
    }

    if (update)
        gpWindowManager->UpdateScreen();
}

VA(0x00403420, 0x131)
DC_ADDRESS(0x0010e8, 0x4)
MAC_ADDRESS(0x002d48, 0x208)
OD_ADDRESS(0x41e7b0, 0x1d0)
DC_LOC(914, 2)  // DC stub
void TAdventureMapWindow::UpdateTownLocators(int top, bool drawWin,
                                             bool update)
{
    playerData* player = gpGame->GetLocalPlayer();
    if (!player->IsHuman())
        return;

    if (top >= 0 && (top < topTown || top >= topTown + NUM_TOWN_BUTTONS)) {
        if (top > player->numTowns - NUM_TOWN_BUTTONS)
            top = player->numTowns - NUM_TOWN_BUTTONS;
        if (top < 0)
            top = 0;
        topTown = top;
    }

    int i;
    for (i = 0; i < NUM_TOWN_BUTTONS; i++)
        UpdateTownLocator(i, false, false);

    if (!topTown)
        WidgetSetStatus(TOWN_UP_ID, widget::WIDGET_DIMMED);
    else
        WidgetClearStatus(TOWN_UP_ID, widget::WIDGET_DIMMED);

    if (player->numTowns <= topTown + NUM_TOWN_BUTTONS)
        WidgetSetStatus(TOWN_DOWN_ID, widget::WIDGET_DIMMED);
    else
        WidgetClearStatus(TOWN_DOWN_ID, widget::WIDGET_DIMMED);

    if (drawWin) {
        DrawWindow(false);

        for (int slot = 0; slot < NUM_TOWN_BUTTONS; slot++) {
            int townId = player->towns[topTown + slot];
            if (townId != NO_TOWN_ID && !gbAllBlack
                && townId == player->currTown) {
                BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
                                 TOWN_0_ID + slot, 1);
                DrawWindow(false, TOWN_0_ID + slot, TOWN_0_ID + slot);
                break;
            }
        }
    }

    if (update)
        gpWindowManager->UpdateScreen();
}

VA(0x00403560, 0x23E)
DC_ADDRESS(0x0010ec, 0x4)
MAC_ADDRESS(0x002f50, 0x3a4)
OD_ADDRESS(0x41ea00, 0x2fb)
DC_LOC(972, 2)  // DC stub
void TAdventureMapWindow::UpdateHeroLocator(int which, bool drawWinSect,
                                            bool update)
{
    playerData* player = gpGame->GetLocalPlayer();

    if (which < 0) {
        int currentHero = player->currHero;
        if (currentHero != eHeroNone) {
            for (int slot = 0; slot < NUM_HERO_BUTTONS; slot++) {
                if (currentHero == player->heroes[topHero + slot]) {
                    which = slot;
                    break;
                }
            }
        }
        if (which < 0)
            return;
    }

    THeroID heroId = player->heroes[topHero + which];
    // Dead in retail (never used; SoD 3.1 /Od 0x41ea87, unconfirmed in Complete):
    // Both icon updates go through BroadcastMessage.
    message msg;
    if (heroId == eHeroNone || gbAllBlack) {
        m_heroPortraits[which]->SetImage("hpsxxx.pcx");
        WidgetClearStatus(HERO_0_ID + which, widget::WIDGET_ACTIVE);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
            HERO_MOVEMENT_0_ID + which, 0);
        WidgetClearStatus(HERO_MOVEMENT_0_ID + which, widget::WIDGET_ACTIVE);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
            HERO_MANA_0_ID + which, 0);
        WidgetClearStatus(HERO_MANA_0_ID + which, widget::WIDGET_ACTIVE);
    } else {
        hero* thisHero = gpGame->GetHero(heroId);
        WidgetSetStatus(HERO_0_ID + which, widget::WIDGET_ACTIVE);
        m_heroPortraits[which]->SetImage(
            akHeroTraits[thisHero->portrait].m_small_portrait_name);
        WidgetSetStatus(HERO_MOVEMENT_0_ID + which, widget::WIDGET_ACTIVE);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
            HERO_MOVEMENT_0_ID + which, thisHero->GetMobilityFrame());
        WidgetSetStatus(HERO_MANA_0_ID + which, widget::WIDGET_ACTIVE);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
            HERO_MANA_0_ID + which, thisHero->GetManaFrame());
    }

    m_heroLocators[which]->set_visible(
        heroId != eHeroNone && !gbAllBlack
        && heroId == player->currHero);

    if (drawWinSect) {
        DrawWindow(false, HERO_0_ID + which, HERO_0_ID + which);
        DrawWindow(false, HERO_MOVEMENT_0_ID + which, HERO_MOVEMENT_0_ID + which);
        DrawWindow(false, HERO_MANA_0_ID + which, HERO_MANA_0_ID + which);
        if (heroId != eHeroNone && !gbAllBlack
            && heroId == player->currHero) {
            m_heroLocators[which]->SetImage("hpsyyy.pcx");
            m_heroLocators[which]->set_visible(true);
            m_heroLocators[which]->Draw();
        }
        if (update)
            gpWindowManager->UpdateScreen(
                HERO_STRIP_LEFT, LOCATOR_ROW_HEIGHT * which + LOCATOR_TOP,
                LOCATOR_PORTRAIT_WIDTH, LOCATOR_ROW_HEIGHT);
    }
}

VA(0x004037a0, 0x117)
DC_ADDRESS(0x0010f0, 0x4)
MAC_ADDRESS(0x0032f4, 0x1ac)
OD_ADDRESS(0x41ee40, 0x165)
DC_LOC(1043, 2)  // DC stub
void TAdventureMapWindow::UpdateTownLocator(int which, bool drawWinSect,
                                            bool update)
{
    playerData* player = gpGame->GetLocalPlayer();
    int townId = player->towns[topTown + which];

    if (which >= player->numTowns || gbAllBlack) {
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
            TOWN_0_ID + which, 0);
        WidgetClearStatus(TOWN_0_ID + which, widget::WIDGET_ACTIVE);
    } else {
        WidgetSetStatus(TOWN_0_ID + which, widget::WIDGET_ACTIVE);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
            TOWN_0_ID + which, gpGame->GetTown(townId)->GetPortraitFrame(true));
    }

    if (drawWinSect) {
        DrawWindow(false, TOWN_0_ID + which, TOWN_0_ID + which);
        if (which < player->numTowns && !gbAllBlack
            && townId == player->currTown) {
            BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
                             TOWN_0_ID + which, 1);
            DrawWindow(false, TOWN_0_ID + which, TOWN_0_ID + which);
        }
        if (update)
            gpWindowManager->UpdateScreen(
                TOWN_STRIP_LEFT, LOCATOR_ROW_HEIGHT * which + LOCATOR_TOP,
                LOCATOR_PORTRAIT_WIDTH, LOCATOR_ROW_HEIGHT);
    }
}

VA(0x004038c0, 0xEC)
DC_ADDRESS(0x0010f4, 0x40)
MAC_ADDRESS(0x0034a0, 0x174)
OD_ADDRESS(0x41f000, 0x167)
DC_LOC(1080, 2)
void TAdventureMapWindow::HighlightLocators(bool update)
{
    playerData* player = gpGame->GetLocalPlayer();

    int i;
    for (i = 0; i < NUM_TOWN_BUTTONS; i++) {
        int townId = player->towns[topTown + i];
        if (townId != NO_TOWN_ID && !gbAllBlack
            && townId == player->currTown) {
            BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
                             TOWN_0_ID + i, 1);
            DrawWindow(update, TOWN_0_ID + i, TOWN_0_ID + i);
            break;
        }
    }

    for (i = 0; i < NUM_HERO_BUTTONS; i++)
        m_heroLocators[i]->set_visible(false);

    for (i = 0; i < NUM_HERO_BUTTONS; i++) {
        THeroID heroId = player->heroes[topHero + i];
        if (heroId != eHeroNone && !gbAllBlack
            && heroId == player->currHero) {
            m_heroLocators[i]->set_visible(true);
            m_heroLocators[i]->SetImage("hpsyyy.pcx");
            m_heroLocators[i]->Draw();
            break;
        }
    }
}

VA(0x004039b0, 0x1EA)
DC_ADDRESS(0x001134, 0x4)
MAC_ADDRESS(0x003614, 0x2b0)  // ; MAC_ABSTRACTION_FROM(tokens1:283a696f3572,30.7692): unchanged body; CodeWarrior collateral of the DC EGameResource return restored on ExtraInfoUnion::GetCampfireResource (mapcell.h)
OD_ADDRESS(0x41f1c0, 0x18f)
DC_LOC(1119, 2)  // DC stub
void TAdventureMapWindow::UpdateQuestLogButton(bool update)
{
    bool enabled = false;
    int player = gpGame->GetLocalPlayerGamePos();

    if (gpGame->player[player].IsLocalHuman()) {
        unsigned i;
        for (i = 0; i < gpGame->worldMap.SeerHutList.size(); i++) {
            TSeerHut& hut = gpGame->worldMap.SeerHutList[i];
            if (hut.has_log_text() && hut.has_quest(player)) {
                enabled = true;
                break;
            }
        }

        for (i = 0; i < gpGame->worldMap.m_questGuardList.size(); i++) {
            type_quest_guard& guard = gpGame->worldMap.m_questGuardList[i];
            if (guard.has_log_text() && guard.has_quest(player)) {
                enabled = true;
                break;
            }
        }
    }

    widget* questButton = GetWidget(QUEST_LOG_ID);
    if (questButton) {
        questButton->enable(enabled);
        questButton->Draw();
        if (update)
            gpWindowManager->UpdateScreen(questButton->x, questButton->y,
                questButton->width, questButton->height);
    }
}

VA(0x00403ba0, 0x47)
DC_ADDRESS(0x001138, 0x4)
MAC_ADDRESS(0x0038c4, 0x80)
OD_ADDRESS(0x41f570, 0x61)
DC_LOC(1153, 2)  // DC stub
void TAdventureMapWindow::UpdateSleepButton(const hero* thisHero)
{
    bool enabled = false;
    if (thisHero)
        enabled = true;
    if (!gpCurPlayer->IsLocalHuman())
        enabled = false;

    BroadcastMessage(MESSAGE_WIDGET,
        enabled ? widget::WIDGET_CLEAR_STATUS : widget::WIDGET_SET_STATUS,
        SLEEP_ID, widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
}

VA(0x00403bf0, 0x4C)
DC_ADDRESS(0x00113c, 0x4c)
MAC_ADDRESS(0x003944, 0x94)
OD_ADDRESS(0x41f5f0, 0x6b)
DC_LOC(1171, 16)
void TAdventureMapWindow::UpdateSpellButton(const hero* this_hero)
{
    bool enabled = false;
    if (gpCurPlayer->IsLocalHuman() && this_hero) {
        if (this_hero->playerOwner < 0)
            return;
        enabled = true;
    }

    BroadcastMessage(MESSAGE_WIDGET,
        enabled ? widget::WIDGET_CLEAR_STATUS : widget::WIDGET_SET_STATUS,
        CAST_SPELL_ID, widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
}

VA(0x00403c40, 0x78)
DC_ADDRESS(0x001188, 0x4)
MAC_ADDRESS(0x0039d8, 0xcc)
OD_ADDRESS(0x41f680, 0x8a)
DC_LOC(1190, 2)  // DC stub
bool TAdventureMapWindow::SetElevationToggleImage(int level)
{
    DATA(0x0065f22c)
    static const char* button_sprites[2] = { "iam010.def", "iam003.def" };

    DATA(0x0065f234) static int current_level = -1;
    if (level != current_level) {
        current_level = level;
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_NAME,
            ELEVATION_TOGGLE_ID, reinterpret_cast<int>(button_sprites[level]));
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_PLAYER_PALETTE_COLORS,
            ELEVATION_TOGGLE_ID, gpGame->GetLocalPlayerGamePos());
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_DRAW,
            ELEVATION_TOGGLE_ID, 0);
        WidgetSetStatus(ELEVATION_TOGGLE_ID, widget::WIDGET_UPDATE);
        return true;
    }
    return false;
}

// The Sleep and Wake buttons share a widget. Swap the hotkey with the image.
VA(0x00403cc0, 0x215)
DC_ADDRESS(0x00118c, 0x4)
MAC_ADDRESS(0x003aa4, 0xf4)  // anchor-global
OD_ADDRESS(0x41f730, 0xb0)
DC_LOC(1216, 2)  // DC stub
void TAdventureMapWindow::SetSleepImage(int image)
{
    DATA(0x0065f238)
    static const char* button_sprites[2] = { "iam005.def", "iam011.def" };

    DATA(0x0063a570)
    static const int button_keys[2] = { KEYCODE_Z, KEYCODE_W };

    DATA(0x0065f240) static int current_image = -1;
    if (image != current_image) {
        current_image = image;
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_NAME,
            SLEEP_ID, reinterpret_cast<int>(button_sprites[image]));
        BroadcastMessage(MESSAGE_WIDGET,
            widget::WIDGET_SET_PLAYER_PALETTE_COLORS, SLEEP_ID,
            gpGame->GetLocalPlayerGamePos());
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_DRAW, SLEEP_ID, 0);
        WidgetSetStatus(SLEEP_ID, widget::WIDGET_UPDATE);

        button* sleepButton = static_cast<button*>(GetWidget(SLEEP_ID));
        sleepButton->clear_hotkeys();
        sleepButton->set_hotkey(button_keys[image]);
    }
}

VA(0x00403ee0, 0x1F)
DC_ADDRESS(0x001190, 0x2c)
MAC_ADDRESS(0x003b98, 0x54)
OD_ADDRESS(0x41f840, 0x5c)
DC_LOC(1244, 7)
void TAdventureMapWindow::ClearBottomView()
{
    if (bottom_view) {
        delete bottom_view;
        bottom_view = NULL;
    }
}

// Dreamcast updates the screen separately. Windows delegates both steps.
VA(0x00403f00, 0x1E)
DC_ADDRESS(0x0011bc, 0x38)
MAC_ADDRESS(0x003bec, 0x30)  // anchor-global
OD_ADDRESS(0x41f8c0, 0x38)
DC_LOC(1253, 10)
void TAdventureMapWindow::UpdateResourceDisplay(bool draw, bool update)
{
    if (!draw)
        update = false;
    ResourceDisplay->Update(draw, update);
}

VA(0x00403f20, 0x3F)
DC_ADDRESS(0x0011f4, 0x44)
MAC_ADDRESS(0x003c1c, 0x78)
OD_ADDRESS(0x41f910, 0x69)
DC_LOC(1265, 6)
void TAdventureMapWindow::DrawChatText(bool update)
{
    DrawWindow(false, CHAT_TEXT_ID, CHAT_TEXT_ID);
    if (update)
        gpWindowManager->UpdateScreen(ChatTextWidget->x, ChatTextWidget->y,
            ChatTextWidget->width, ChatTextWidget->height);
}

// Original: TAdvMenu::SetAdvWinButtonPalette. In Windows this is a file-local
// helper. Chinese SoD calls it directly at all ten sites in UpdateButtons.
DC_ADDRESS(0x001238, 0x22)
MAC_ADDRESS(0x003c94, 0x4c)
DC_LOC(1273, 9)
static void SetAdvWinButtonPalette(int id, int player)
{
    widget* w = gpAdvManager->advWindow->GetWidget(id);
    if (w)
        static_cast<button*>(w)->SetPlayerPaletteColors(player);
}

VA(0x00403f60, 0x144)
DC_ADDRESS(0x00125c, 0x28)
MAC_ADDRESS(0x003ce0, 0xfc)
OD_ADDRESS(0x41f9a0, 0xcf)
DC_LOC(1284, 2)
void TAdventureMapWindow::UpdateButtons(bool draw, bool update)
{
    int player = gpGame->GetLocalPlayerGamePos();

    SetAdvWinButtonPalette(KINGDOM_OVERVIEW_ID, player);
    SetAdvWinButtonPalette(ELEVATION_TOGGLE_ID, player);
    SetAdvWinButtonPalette(QUEST_LOG_ID, player);
    SetAdvWinButtonPalette(SLEEP_ID, player);
    SetAdvWinButtonPalette(MOVE_ID, player);
    SetAdvWinButtonPalette(CAST_SPELL_ID, player);
    SetAdvWinButtonPalette(ADVENTURE_OPTIONS_ID, player);
    SetAdvWinButtonPalette(SYSTEM_OPTIONS_ID, player);
    SetAdvWinButtonPalette(NEXT_HERO_ID, player);
    SetAdvWinButtonPalette(END_TURN_ID, player);

    if (draw)
        DrawWindow(update, KINGDOM_OVERVIEW_ID, END_TURN_ID);
}

VA(0x004040b0, 0x38)
MAC_ADDRESS(0x003ddc, 0x20)
void TAdventureMapWindow::OnSleep(bool goToSleep)
{
    heroWindow::OnSleep(goToSleep);

    if (goToSleep) {
        if (m_immersion)
            m_immersion->stop();
    } else {
        if (m_immersion)
            m_immersion->start();
    }
}

VA_COMPGEN(0x00404410, 0xCB, BITSET_XRAN, Bitset10)

VA_COMPGEN(0x00404BD0, 0x108, BASIC_STRING_COPY, char)

VA_COMPGEN(0x00404dc0, 0x9, STD_CONSTRUCT, widget_ptr)
