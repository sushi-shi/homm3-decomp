#include <stdio.h>

#include "struct.h"
#include "textresource.h"
#include "includes.h"
#include "window.h"
#include "widget.h"
#include "button.h"
#include "screengeometry.h"
#include "terrain.h"
#include "adventuremapwindow.h"

#include "advmgr.h"
#include "border.h"
#include "bottomviewsubwindow.h"
#include "forcefeedback.h"
#include "customcampaign.h"
#include "game.h"
#include "hdoptions.h"
#include "hdtext.h"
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
bool gbGoSoloTest = false;
bool gbGoSolo = false;
int giSoloPos = 0;

// Cheat codes use the second alphabet for ROT13.
const char* TCheatCode::a = "abcdefghijklmnopqrstuvwxyz";
const char* TCheatCode::b = "nopqrstuvwxyzabcdefghijklm";

int TAdventureMapWindow::Open(int zOrder, bool update)
{
    // Windows adds a mouse enclosure for force feedback.
    int result = heroWindow::Open(zOrder, update);
    if (result == 0) {
        RECT area;
        area.left = 0;
        area.top = 0;
        area.right = gScreen.width;
        area.bottom = gScreen.height;
        try {
            m_immersion = new force_feedback::t_enclosure(area, 10000, 16, 10000, true, false);
            m_immersion->start();
        }
        catch (const force_feedback::t_enclosure::t_create_failure&) {
        }
    }
    return result;
}

void TAdventureMapWindow::Close(bool update)
{
    delete m_immersion;
    m_immersion = NULL;
    heroWindow::Close(update);
}

// Never called.
// The executive uses heroWindow::Sleep, which counts nested sleeps.
void TAdventureMapWindow::SleepAllWidgets(bool put_to_sleep)
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        (*it)->sleep(put_to_sleep);
}

static void CheckAdvCheatCode(std::string& chatString)
{
    static const char trinityCode[] = "ajpgevavgl";
    static const char agentsCode[] = "ajpntragf";
    static const char lotsOfGunsCode[] = "ajpybgfbsthaf";
    static const char neoCode[] = "ajparb";
    static const char followTheWhiteRabbitCode[] = "ajpsbyybjgurjuvgrenoovg";
    static const char nebuchadnezzarCode[] = "ajparohpunqarmmne";
    static const char morpheusCode[] = "ajpzbecurhf";
    static const char oracleCode[] = "ajpbenpyr";
    static const char whatIsTheMatrixCode[] = "ajpjungvfgurzngevk";
    static const char ignoranceIsBlissCode[] = "ajpvtabenaprvfoyvff";
    static const char theConstructCode[] = "ajpgurpbafgehpg";
    static const char bluePillCode[] = "ajpoyhrcvyy";
    static const char redPillCode[] = "ajperqcvyy";
    static const char thereIsNoSpoonCode[] = "ajpgurervfabfcbba";
    static const char zionCode[] = "ajpmvba";
    // The HD edition drops this one, which saturates the colors.
    static const char phisherPriceCode[] = "ajpcuvfurecevpr";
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
    } else if (code.compare(phisherPriceCode) && !gHDOptions.active) {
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

class CAdventurMapChatEdit : public CGameChatEdit {
public:
    CAdventurMapChatEdit(
        int textWidgetX, int textWidgetY, int textWidgetWidth,
        int textWidgetHeight, int textStringSize, const char* textString,
        const char* textFontName, int colorIndex, font::EJustify justification,
        const char* backgroundIconName, int backgroundFrame, int textWidgetId,
        int textWidgetStyle, int iReadType, int textInsetX, int textInsetY)
        : CGameChatEdit(textWidgetX, textWidgetY, textWidgetWidth,
                        textWidgetHeight, textStringSize, textString,
                        textFontName, colorIndex, justification,
                        backgroundIconName, backgroundFrame, textWidgetId,
                        textWidgetStyle, iReadType, textInsetX, textInsetY)
    {
    }

    // "gosolo" enables automatic combat and saves the local player's position.
    virtual void SendChat(const char* sChat, int toWho)
    {
        std::string chatString = sChat;

        if (!gpGame->IsMultiplayer())
            CheckAdvCheatCode(chatString);

        if (chatString == "gosolo") {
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

TAdventureMapWindow::TAdventureMapWindow()
    : heroWindow(0, 0, gScreen.width, gScreen.height, BACKDROP),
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
        "iam002.def");
    newButton->set_hotkey(KEYCODE_K);
    Widgets.push_back(newButton);

    newButton = new button(
        711, 196, 32, 32, ELEVATION_TOGGLE_ID,
        "iam010.def");
    newButton->set_hotkey(KEYCODE_U);
    Widgets.push_back(newButton);

    newButton = new button(
        679, 228, 32, 32, QUEST_LOG_ID,
        "iam004.def");
    newButton->set_hotkey(KEYCODE_Q);
    Widgets.push_back(newButton);

    newButton = new button(
        711, 228, 32, 32, SLEEP_ID,
        "iam005.def");
    newButton->set_hotkey(KEYCODE_Z);
    Widgets.push_back(newButton);

    newButton = new button(
        679, 260, 32, 32, MOVE_ID,
        "iam006.def");
    newButton->set_hotkey(KEYCODE_M);
    Widgets.push_back(newButton);

    newButton = new button(
        711, 260, 32, 32, CAST_SPELL_ID,
        "iam007.def");
    newButton->set_hotkey(KEYCODE_C);
    Widgets.push_back(newButton);

    newButton = new button(
        679, 292, 32, 32, ADVENTURE_OPTIONS_ID,
        "iam008.def");
    newButton->set_hotkey(KEYCODE_A);
    Widgets.push_back(newButton);

    newButton = new button(
        711, 292, 32, 32, SYSTEM_OPTIONS_ID,
        "iam009.def");
    newButton->set_hotkey(KEYCODE_O);
    Widgets.push_back(newButton);

    newButton = new button(
        679, 324, 64, 32, NEXT_HERO_ID,
        "iam000.def");
    newButton->set_hotkey(KEYCODE_H);
    Widgets.push_back(newButton);

    newButton = new button(
        679, 356, 64, 32, END_TURN_ID,
        "iam001.def");
    newButton->set_hotkey(KEYCODE_E);
    Widgets.push_back(newButton);

    Widgets.push_back(new button(
        HERO_STRIP_LEFT, 196, HERO_STRIP_WIDTH, 16, HERO_UP_ID,
        "iam012.def"));
    Widgets.push_back(new button(
        HERO_STRIP_LEFT, 372, HERO_STRIP_WIDTH, 16, HERO_DOWN_ID,
        "iam013.def"));

    // Portraits and selection markers share the same button positions.
    int buttonWidth;
    int buttonHeight;
    int rowHeight;
    int i;
    int buttonX;
    int buttonY;
    int widgetId;
    // Never read.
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
            "imobil.def"));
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
            "imana.def"));
        ++widgetId;
        buttonY += rowHeight;
    }

    Widgets.push_back(new button(
        TOWN_STRIP_LEFT, 196, LOCATOR_PORTRAIT_WIDTH, 16, TOWN_UP_ID,
        "iam014.def"));
    Widgets.push_back(new button(
        TOWN_STRIP_LEFT, 372, LOCATOR_PORTRAIT_WIDTH, 16, TOWN_DOWN_ID,
        "iam015.def"));

    buttonX = TOWN_STRIP_LEFT;
    buttonY = LOCATOR_TOP;
    rowHeight = LOCATOR_ROW_HEIGHT;
    buttonWidth = LOCATOR_PORTRAIT_WIDTH;
    buttonHeight = LOCATOR_ROW_HEIGHT;
    widgetId = TOWN_0_ID;
    for (i = 0; i < NUM_TOWN_BUTTONS; ++i) {
        Widgets.push_back(new iconWidget(
            buttonX, buttonY, buttonWidth, buttonHeight, widgetId,
            "itpa.def"));
        ++widgetId;
        buttonY += rowHeight;
    }

    RolloverWidget = new bitmapBackedTextWidget(
        ADVENTURE_VIEW_LEFT, 556, ADVENTURE_VIEW_WIDTH, 18, NULL,
        "smalfont.fnt",
        "AdRollvr.pcx",
        font::PRIMARY, ROLLOVER_ID, font::CENTER_JUSTIFIED, widget::TEXT_WIDGET);
    Widgets.push_back(RolloverWidget);

    ChatTextWidget = new textWidget(
        54, 100, 520, 440, NULL,
        "medfont.fnt",
        font::CHAT, CHAT_TEXT_ID, font::BOTTOM_JUSTIFIED);
    Widgets.push_back(ChatTextWidget);

    chatEdit = new CAdventurMapChatEdit(
        ADVENTURE_VIEW_LEFT, 556, ADVENTURE_VIEW_WIDTH, 18, CHAT_LINE_LIMIT,
        "",
        "smalfont.fnt",
        font::WHITE, font::LEFT_JUSTIFIED,
        "AdRollvr.pcx",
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
    FitToScreen();
}

// The widgets above are laid out for 800 x 600. A larger screen widens the
// map, the chat lines and the rollover bar, keeps the right-hand panel at
// the right edge and the bottom bar at the bottom edge.
//
//     0      8                       600          800
//   8 +------+------------------------+------------+
//     |      | map                    | panel      |  x += stretchX
//     |      |  width  += stretchX    |            |
//     |      |  height += stretchY    |            |
// 556 |      +- rollover, chat entry -+            |  y += stretchY
// 575 +-- resource bar and date -------------------+  y += stretchY
//
// A taller panel (gScreen.panelExtraHeight) moves its button block and
// the town list's down arrow down by as much; the hero and town lists
// get the room above them. The panel itself, x from 600:
//
//     196 +-----------------+-----------+-----------+
//         | hero list       | buttons   | town list |  rows 196..388
//         | (8 slots on a   | 78..142   | (7 slots) |  buttons and the
//         |  taller panel)  | y 228..388| down arrow|  down arrow +64
//     389 +-----------------+-----------+-----------+
//         | hero or town summary (bottom view), +64             |
//
// The extra slots and buttons of the taller panel stand at
// TALL_PANEL_HERO_SLOT_Y, TALL_PANEL_TOWN_SLOT_Y and
// TALL_PANEL_BUTTONS_Y (adventuremapwindow.h).
void TAdventureMapWindow::FitToScreen()
{
    const int stretchX = gScreen.stretchX;
    const int stretchY = gScreen.stretchY;
    if (stretchX == 0 && stretchY == 0)
        return;
    const int panelLeft = 600;
    const int barTop = 575;
    const int buttonBlockLeft = 678;
    const int buttonBlockRight = 742;
    const int buttonBlockTop = 227;
    const int buttonBlockBottom = 389;
    for (widget* w = headWidget; w; w = w->nextWidget) {
        if (gScreen.panelExtraHeight
            && ((w->x >= buttonBlockLeft && w->x <= buttonBlockRight
                 && w->y > buttonBlockTop && w->y < buttonBlockBottom)
                || w->id == TOWN_DOWN_ID))
            w->y = static_cast<short>(w->y + gScreen.panelExtraHeight);

        if (w == MapWidget || w == ChatTextWidget) {
            w->width = static_cast<short>(w->width + stretchX);
            w->height = static_cast<short>(w->height + stretchY);
        } else if (w == chatEdit || w == RolloverWidget) {
            w->width = static_cast<short>(w->width + stretchX);
            w->y = static_cast<short>(w->y + stretchY);
        } else if (w->y >= barTop) {
            w->y = static_cast<short>(w->y + stretchY);
            if (w->x >= panelLeft)
                w->x = static_cast<short>(w->x + stretchX);
        } else if (w->x >= panelLeft) {
            w->x = static_cast<short>(w->x + stretchX);
        }
    }
    chatEdit->textWidth = static_cast<short>(chatEdit->textWidth + stretchX);
    chatEdit->textY = static_cast<short>(chatEdit->textY + stretchY);
    ResourceDisplay->Y += stretchY;
}

TAdventureMapWindow::~TAdventureMapWindow()
{
    if (ResourceDisplay)
        delete ResourceDisplay;
    ClearBottomView();
    delete_widgets();
}

void TAdventureMapWindow::animate_bottom_view(bool in_background)
{
    if (in_background && !animate_in_background)
        return;
    if (bottom_view)
        bottom_view->animate();
}

void TAdventureMapWindow::draw_bottom_view(bool update)
{
    if (!bottom_view)
        return;
    bottom_view->Draw(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    if (update)
        gpWindowManager->UpdateScreen(bottom_view->X, bottom_view->Y,
            bottom_view->Width, bottom_view->Height);
}

void TAdventureMapWindow::set_bottom_view(type_bottom_view_window* new_view)
{
    ClearBottomView();
    bottom_view = new_view;
}

// A portrait and its highlight open the same quick view. The movement
// and mana bars share the hero's rollover and help, but open no preview.
static int heroPortraitSlot(int id)
{
    typedef TAdventureMapWindow Window;
    if (id >= Window::HERO_0_ID && id <= Window::HERO_4_ID)
        return id - Window::HERO_0_ID;
    if (id >= Window::HERO_LOCATOR_0_ID && id <= Window::HERO_LOCATOR_4_ID)
        return id - Window::HERO_LOCATOR_0_ID;
    return -1;
}

static int heroRolloverSlot(int id)
{
    typedef TAdventureMapWindow Window;
    if (id >= Window::HERO_MOVEMENT_0_ID && id <= Window::HERO_MOVEMENT_4_ID)
        return id - Window::HERO_MOVEMENT_0_ID;
    if (id >= Window::HERO_MANA_0_ID && id <= Window::HERO_MANA_4_ID)
        return id - Window::HERO_MANA_0_ID;
    return heroPortraitSlot(id);
}

int TAdventureMapWindow::convertID2HelpID(int id) const
{
    if (heroRolloverSlot(id) >= 0)
        return HELP_HERO;
    if (id >= TOWN_0_ID && id <= TOWN_4_ID)
        return HELP_TOWN;

    switch (id) {
    case RADAR_ID:
        return HELP_RADAR;
    case SELECTION_WINDOW_ID:
        return HELP_SELECTION_WINDOW;
    case KINGDOM_OVERVIEW_ID:
        return HELP_KINGDOM_OVERVIEW;
    case ELEVATION_TOGGLE_ID:
        return HELP_ELEVATION_TOGGLE;
    case QUEST_LOG_ID:
        return HELP_QUEST_LOG;
    case SLEEP_ID:
        return HELP_SLEEP;
    case MOVE_ID:
        return HELP_MOVE;
    case CAST_SPELL_ID:
        return HELP_CAST_SPELL;
    case ADVENTURE_OPTIONS_ID:
        return HELP_ADVENTURE_OPTIONS;
    case SYSTEM_OPTIONS_ID:
        return HELP_SYSTEM_OPTIONS;
    case NEXT_HERO_ID:
        return HELP_NEXT_HERO;
    case END_TURN_ID:
        return HELP_END_TURN;
    case HERO_UP_ID:
        return HELP_HERO_UP;
    case HERO_DOWN_ID:
        return HELP_HERO_DOWN;

    case TOWN_UP_ID:
        return HELP_TOWN_UP;
    case TOWN_DOWN_ID:
        return HELP_TOWN_DOWN;
    case TResourceDisplay::GOLD_ID:
    case TResourceDisplay::GOLD_ICON_ID:
        return TResourceDisplay::HELP_GOLD;
    case TResourceDisplay::WOOD_ID:
    case TResourceDisplay::WOOD_ICON_ID:
        return TResourceDisplay::HELP_WOOD;
    case TResourceDisplay::MERCURY_ID:
    case TResourceDisplay::MERCURY_ICON_ID:
        return TResourceDisplay::HELP_MERCURY;
    case TResourceDisplay::ORE_ID:
    case TResourceDisplay::ORE_ICON_ID:
        return TResourceDisplay::HELP_ORE;
    case TResourceDisplay::SULFUR_ID:
    case TResourceDisplay::SULFUR_ICON_ID:
        return TResourceDisplay::HELP_SULFUR;
    case TResourceDisplay::CRYSTAL_ID:
    case TResourceDisplay::CRYSTAL_ICON_ID:
        return TResourceDisplay::HELP_CRYSTAL;
    case TResourceDisplay::GEMS_ID:
    case TResourceDisplay::GEMS_ICON_ID:
        return TResourceDisplay::HELP_GEMS;
    case TResourceDisplay::DAY_ID:
        return TResourceDisplay::HELP_DAY;
    case ROLLOVER_ID:
        return HELP_ROLLOVER;
    default:
        return -1;
    }
}

bool TAdventureMapWindow::ProcessRightSelect(const message& msg)
{
    playerData* player = gpGame->GetLocalPlayer();
    // HD: a hero's movement bar names its movement points.
    if (advManager::ShowsAdventureHints() && msg.codeY >= HERO_MOVEMENT_0_ID
        && msg.codeY <= HERO_MOVEMENT_4_ID) {
        const int slot = topHero + msg.codeY - HERO_MOVEMENT_0_ID;
        if (slot >= player->numHeroes || player->heroes[slot] == eHeroNone)
            return false;
        const hero* mapHero = gpGame->GetHero(player->heroes[slot]);
        sprintf(gText,
                HDText("MovementPoints1", "%s%s{Movement Points:}   %d {/} %d"),
                mapHero->name, "\n\n", mapHero->currMobility,
                mapHero->maxMobility);
        NormalDialog(gText, NORMAL_DIALOG_POPUP);
        return true;
    }
    const int heroSlot = heroPortraitSlot(msg.codeY);
    if (heroSlot >= 0 || (msg.codeY >= TOWN_0_ID && msg.codeY <= TOWN_4_ID)) {
        widget* portrait = GetWidget(msg.codeY);
        if (!portrait)
            return false;
        if (heroSlot >= 0 && topHero + heroSlot >= player->numHeroes)
            return false;

        // The high-resolution layout opens the quick view 16 pixels
        // farther left.
        const int centerX = gScreen.stretchX + SELECTION_PANEL_LEFT
            - QUICK_VIEW_WIDTH / 2 - (gScreen.highResolutionLayout ? 16 : 0);
        const int centerY = portrait->y + portrait->height / 2;
        if (heroSlot >= 0)
            gpAdvManager->HeroQuickView(player->heroes[topHero + heroSlot], centerX, centerY, false);
        else
            gpAdvManager->TownQuickView(player->towns[topTown + msg.codeY - TOWN_0_ID],
                                        centerX, centerY, false);
        return true;
    }

    int helpID = convertID2HelpID(msg.codeY);
    if (helpID < 0)
        return false;

    int width;
    int height;
    const char* text = gAdventureWindowHelp[helpID].RightClick;
    get_quickview_size(text, &width, &height);
    // Help for a panel button opens left of the panel; the high-resolution
    // layout centres it on the screen instead.
    int dialogX = gScreen.highResolutionLayout
        ? DIALOG_CENTER : advManager::ADVENTURE_SCREEN_WIDTH - width - 16;
    int dialogY = (gScreen.height - height) / 2 - 10;
    NormalDialog(text, NORMAL_DIALOG_POPUP, dialogX, dialogY);
    return true;
}

// The widget the status bar last described.
static int g_lastHoverId = NO_WIDGET_ID;

void TAdventureMapWindow::ForgetHover()
{
    g_lastHoverId = NO_WIDGET_ID;
}

bool TAdventureMapWindow::ProcessHover(int hx, int hy)
{

    playerData* player = gpGame->GetLocalPlayer();
    if (chatEdit->focus)
        return true;

    const int hoverID = findWidget(hx, hy);
    if (hoverID == g_lastHoverId)
        return true;
    g_lastHoverId = hoverID;

    const char* rolloverText = "";
    const int heroSlot = heroRolloverSlot(hoverID);
    if (hoverID == NO_WIDGET_ID) {
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    } else if (heroSlot >= 0) {
        THeroID heroID = player->heroes[topHero + heroSlot];
        if (heroID != eHeroNone) {
            hero* mapHero = gpGame->GetHero(heroID);
            sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                    mapHero->name, mapHero->get_class_name());
            if (advManager::ShowsAdventureHints()) {
                const std::string name = gText;
                sprintf(gText,
                        HDText("MovementPoints2",
                               "%s  {(Movement Points:}  %d{ / }%d{)}"),
                        name.c_str(), mapHero->currMobility,
                        mapHero->maxMobility);
            }
            rolloverText = gText;
        }
    } else if (hoverID >= TOWN_0_ID && hoverID <= TOWN_4_ID) {
        int townID = player->towns[topTown + hoverID - TOWN_0_ID];
        if (townID != NO_TOWN_ID) {
            const town* mapTown = gpGame->GetTown(townID);
            sprintf(gText, "%s, %s", mapTown->cName.c_str(), mapTown->GetTypeName());
            rolloverText = gText;
        }
    } else if (hoverID < TResourceDisplay::WOOD_ID || hoverID > TResourceDisplay::GOLD_ICON_ID) {
        // Resource totals, date and icons have right-click help only.
        int helpID = convertID2HelpID(hoverID);
        if (helpID >= 0)
            rolloverText = gAdventureWindowHelp[helpID].Rollover;
    }

    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
        ROLLOVER_ID, reinterpret_cast<int>(rolloverText));
    DrawWindow(false, ROLLOVER_ID, ROLLOVER_ID);
    gpWindowManager->UpdateScreen(RolloverWidget->x + x,
        RolloverWidget->y + y, RolloverWidget->width,
        RolloverWidget->height);
    return true;
}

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

void TAdventureMapWindow::UpdateHeroLocator(int which, bool drawWinSect,
                                            bool update)
{
    playerData* player = gpGame->GetLocalPlayer();

    if (which < 0) {
        const THeroID currentHero = player->currHero;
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
    // Unused.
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
                gScreen.stretchX + HERO_STRIP_LEFT,
                LOCATOR_ROW_HEIGHT * which + LOCATOR_TOP,
                LOCATOR_PORTRAIT_WIDTH, LOCATOR_ROW_HEIGHT);
    }
}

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
                gScreen.stretchX + TOWN_STRIP_LEFT,
                LOCATOR_ROW_HEIGHT * which + LOCATOR_TOP,
                LOCATOR_PORTRAIT_WIDTH, LOCATOR_ROW_HEIGHT);
    }
}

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

// The Surface/Underworld button's picture for each level of the view, and
// the level it shows.
static const char* const g_elevationToggleSprites[2] = { "iam010.def", "iam003.def" };
static int g_elevationToggleLevel = -1;

bool TAdventureMapWindow::SetElevationToggleImage(int level)
{
    if (level != g_elevationToggleLevel) {
        g_elevationToggleLevel = level;
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_NAME,
            ELEVATION_TOGGLE_ID, reinterpret_cast<int>(g_elevationToggleSprites[level]));
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_PLAYER_PALETTE_COLORS,
            ELEVATION_TOGGLE_ID, gpGame->GetLocalPlayerGamePos());
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_DRAW,
            ELEVATION_TOGGLE_ID, 0);
        WidgetSetStatus(ELEVATION_TOGGLE_ID, widget::WIDGET_UPDATE);
        return true;
    }
    return false;
}

// A sleeping window's widgets take no messages, so the button is changed
// directly.
void TAdventureMapWindow::PresetElevationToggleImage(int level)
{
    button* toggle = static_cast<button*>(GetWidget(ELEVATION_TOGGLE_ID));
    if (level == g_elevationToggleLevel || !toggle)
        return;
    g_elevationToggleLevel = level;
    toggle->SetSprite(g_elevationToggleSprites[level]);
    toggle->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
}

// The Sleep and Wake buttons share a widget. Swap the hotkey with the image.
void TAdventureMapWindow::SetSleepImage(int image)
{
    static const char* button_sprites[2] = { "iam005.def", "iam011.def" };

    static const int button_keys[2] = { KEYCODE_Z, KEYCODE_W };

    static int current_image = -1;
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

void TAdventureMapWindow::ClearBottomView()
{
    if (bottom_view) {
        delete bottom_view;
        bottom_view = NULL;
    }
}

// Windows delegates both steps.
void TAdventureMapWindow::UpdateResourceDisplay(bool draw, bool update)
{
    if (!draw)
        update = false;
    ResourceDisplay->Update(draw, update);
}

void TAdventureMapWindow::DrawChatText(bool update)
{
    DrawWindow(false, CHAT_TEXT_ID, CHAT_TEXT_ID);
    if (update)
        gpWindowManager->UpdateScreen(ChatTextWidget->x, ChatTextWidget->y,
            ChatTextWidget->width, ChatTextWidget->height);
}

// In Windows this is a file-local helper.
static void SetAdvWinButtonPalette(int id, int player)
{
    widget* w = gpAdvManager->advWindow->GetWidget(id);
    if (w)
        static_cast<button*>(w)->SetPlayerPaletteColors(player);
}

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
