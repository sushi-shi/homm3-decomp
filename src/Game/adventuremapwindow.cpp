#include "era.h"
#include "era_input.h"
#include "era_editor.h"
#include "era_maps.h"
#include "era_map_names.h"
#include "era_mithril.h"
#include "era_repairs.h"
#include "era_options.h"
#include "era_town_marks.h"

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

#include "adventureoptionswindow.h"
#include "advmgr.h"
#include "border.h"
#include "bottomviewsubwindow.h"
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
#include "era_quest_log.h"
#include "resourcedisplay.h"
#include "resourcemanager.h"
#include "singleselectionwindow.h"
#include "systemoptionswindow.h"
#include "text.h"
#include "textntry.h"
#include "textwdgt.h"
#include "town.h"
#include "townmgr_globals.h"
#include "winmgr.h"
#include "era_frame.h"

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
    // The hero list's scroll arrows, above and below its five rows.
    LOCATOR_ARROW_HEIGHT = 16,
    HERO_UP_TOP = LOCATOR_TOP - LOCATOR_ARROW_HEIGHT,
    HERO_DOWN_TOP = LOCATOR_TOP
        + TAdventureMapWindow::NUM_HERO_BUTTONS * LOCATOR_ROW_HEIGHT,
    SELECTION_PANEL_LEFT = 605
};

// The frame of imobil.def and imana.def that shows an empty bar.
enum { EMPTY_BAR_FRAME = 0 };

// GoSolo remembers the local player's position while the computer plays.
bool gbGoSoloTest = false;
bool gbGoSolo = false;
i32 giSoloPos = 0;

// Cheat codes use the second alphabet for ROT13.
const char* TCheatCode::a = "abcdefghijklmnopqrstuvwxyz";
const char* TCheatCode::b = "nopqrstuvwxyzabcdefghijklm";

// Never called.
// The executive uses heroWindow::Sleep, which counts nested sleeps.
void TAdventureMapWindow::SleepAllWidgets(bool put_to_sleep)
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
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
    i32 i;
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
        i32 increment = currentHero->GetExperienceIncrement();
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
        // Retail bug: the radius is too short for the largest map. Six
        // tiles in the bottom right corner of each level stay hidden.
        Era::cheatVisibility(Era::RevealCheat);
        if (currentHero)
            gpAdvManager->Reseed();
        gpAdvManager->RedrawAdvScreen();
    } else if (code.compare(ignoranceIsBlissCode)) {
        cheatUsed = true;
        Era::cheatVisibility(Era::HideCheat);
        gpGame->ResetAllPlayerVisibility();
        if (currentHero)
            gpAdvManager->Reseed();
        gpAdvManager->RedrawAdvScreen();
    } else if (code.compare(theConstructCode)) {
        cheatUsed = true;
        if (Era::plugins())
            Era::cheatResources(gpCurPlayer->color);
        else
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
    } else if (code.compare(phisherPriceCode) && !gHDOptions.active) {
        ResourceManager::SaturatedGraphicsEasterEgg = !ResourceManager::SaturatedGraphicsEasterEgg;
        if (!ResourceManager::SaturatedGraphicsEasterEgg)
            ResourceManager::RemapGraphics();
        else
            ResourceManager::SaturateGraphics();
        gpAdvManager->RedrawAdvScreen();
    }

    if (cheatUsed) {
        // Retail bug: the original draws the hero's new spell points and
        // movement in memory only.
        gpAdvManager->advWindow->UpdateHeroLocator(-1, true, true);
        chatString = (*GameText)[GENERAL_TEXT_CHEATER];
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.set_cheated(true);
    }
}

void Era::enterSolo()
{
    if (!gbRemoteOn)
        giCurWatchPlayerBit = ALL_PLAYERS_MASK;
    gbGoSolo = true;
    giSoloPos = gpGame->GetLocalPlayerGamePos();
    gConfig.AutoBallista = true;
    gConfig.AutoCatapult = true;
    gConfig.AutoCreatures = true;
    gConfig.AutoFirstAidTent = true;
    gConfig.AutoSpells = true;
    gConfig.iCombatSpeed = Era::plugins() ? COMBAT_SPEED_ERA_FASTEST : COMBAT_SPEED_FAST;
    gConfig.walkSpeed[0] = TSystemOptionsWindow::HERO_SPEED_JUMP;
    gConfig.walkSpeed[1] = TSystemOptionsWindow::HERO_SPEED_JUMP;
}

class CAdventurMapChatEdit : public CGameChatEdit {
public:
    CAdventurMapChatEdit(
        i32 textWidgetX, i32 textWidgetY, i32 textWidgetWidth,
        i32 textWidgetHeight, i32 textStringSize, const char* textString,
        const char* textFontName, i32 colorIndex, font::EJustify justification,
        const char* backgroundIconName, i32 backgroundFrame, i32 textWidgetId,
        i32 textWidgetStyle, i32 iReadType, i32 textInsetX, i32 textInsetY)
        : CGameChatEdit(textWidgetX, textWidgetY, textWidgetWidth,
                        textWidgetHeight, textStringSize, textString,
                        textFontName, colorIndex, justification,
                        backgroundIconName, backgroundFrame, textWidgetId,
                        textWidgetStyle, iReadType, textInsetX, textInsetY)
    {
    }

    // "gosolo" enables automatic combat and saves the local player's position.
    virtual void SendChat(const char* sChat, i32 toWho)
    {
        std::string chatString = sChat;

        if (Era::cheatCodes())
            CheckAdvCheatCode(chatString);

        if (chatString == "gosolo" && !Era::cheatsDisabled())
            Era::enterSolo();

        ::SendChat(chatString.c_str(), toWho);
        SendChatCleanup();
    }
};

TAdventureMapWindow::TAdventureMapWindow()
    : heroWindow(0, 0, gScreen.width, gScreen.height, BACKDROP),
      topHero(0),
      topTown(0)
{
    animate_in_background = false;
    // Another game: its saves have no name yet.
    g_saveNamed = false;
    // The HD edition's taller panel lists eight heroes and seven towns.
    const bool tallPanel = gScreen.panelExtraHeight != 0;
    m_heroSlots = tallPanel ? TALL_PANEL_HERO_SLOTS : NUM_HERO_BUTTONS;
    m_townSlots = tallPanel ? TALL_PANEL_TOWN_SLOTS : NUM_TOWN_BUTTONS;
    i32 slot;
    for (slot = 0; slot < TALL_PANEL_HERO_SLOTS; ++slot) {
        m_heroPortraits[slot] = NULL;
        m_heroLocators[slot] = NULL;
    }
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

    if (!tallPanel) {
        Widgets.push_back(new button(
            HERO_STRIP_LEFT, HERO_UP_TOP, HERO_STRIP_WIDTH,
            LOCATOR_ARROW_HEIGHT, HERO_UP_ID, "iam012.def"));
        Widgets.push_back(new button(
            HERO_STRIP_LEFT, HERO_DOWN_TOP, HERO_STRIP_WIDTH,
            LOCATOR_ARROW_HEIGHT, HERO_DOWN_ID, "iam013.def"));
    }

    // Portraits and selection markers share the same button positions.
    i32 buttonWidth;
    i32 buttonHeight;
    i32 rowHeight;
    i32 i;
    i32 buttonX;
    i32 buttonY;
    i32 widgetId;
    // Never read.
    // This string lives through widget creation but stays empty.
    std::string unusedText;

    // Without scroll arrows the taller panel's hero list starts higher.
    const i32 heroListTop = tallPanel ? TALL_PANEL_HERO_SLOT_Y : LOCATOR_TOP;
    buttonX = HERO_PORTRAIT_LEFT;
    buttonY = heroListTop;
    rowHeight = LOCATOR_ROW_HEIGHT;
    buttonWidth = LOCATOR_PORTRAIT_WIDTH;
    buttonHeight = LOCATOR_ROW_HEIGHT;
    widgetId = HERO_0_ID;
    for (i = 0; i < m_heroSlots; ++i) {
        m_heroPortraits[i] = new bitmapBorder(
            buttonX, buttonY, buttonWidth, buttonHeight, widgetId, NULL, widget::BITMAP_BORDER);
        Widgets.push_back(m_heroPortraits[i]);
        ++widgetId;
        buttonY += rowHeight;
    }

    buttonY = heroListTop;
    for (i = 0; i < m_heroSlots; ++i) {
        m_heroLocators[i] = new bitmapBorder(
            buttonX, buttonY, buttonWidth, buttonHeight,
            HERO_LOCATOR_0_ID + i, NULL, widget::BITMAP_BORDER);
        Widgets.push_back(m_heroLocators[i]);
        buttonY += rowHeight;
    }

    buttonX = HERO_STRIP_LEFT + 1;
    buttonY = heroListTop + 1;
    rowHeight = LOCATOR_ROW_HEIGHT;
    buttonWidth = LOCATOR_BAR_WIDTH;
    buttonHeight = LOCATOR_ROW_HEIGHT;
    widgetId = HeroMovementId(0);
    for (i = 0; i < m_heroSlots; ++i) {
        Widgets.push_back(new iconWidget(
            buttonX, buttonY, buttonWidth, buttonHeight, widgetId,
            "imobil.def"));
        ++widgetId;
        buttonY += rowHeight;
    }

    buttonX = HERO_PORTRAIT_LEFT + LOCATOR_PORTRAIT_WIDTH + 1;
    buttonY = heroListTop + 1;
    rowHeight = LOCATOR_ROW_HEIGHT;
    buttonWidth = LOCATOR_BAR_WIDTH;
    buttonHeight = LOCATOR_ROW_HEIGHT;
    widgetId = HeroManaId(0);
    for (i = 0; i < m_heroSlots; ++i) {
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
    widgetId = TownIconId(0);
    for (i = 0; i < m_townSlots; ++i) {
        Widgets.push_back(new iconWidget(
            buttonX, buttonY, buttonWidth, buttonHeight, widgetId,
            "itpa.def"));
        ++widgetId;
        buttonY += rowHeight;
    }

    // The HD edition draws the status bar, and the chat line over it, from
    // its own strip, which the widened bar repeats.
    const char* const barStrip =
        gHDOptions.active && ResourceManager::FindOverrideFile("adrollvr_b.bmp")
            ? "adrollvr_b.pcx" : "AdRollvr.pcx";
    RolloverWidget = new bitmapBackedTextWidget(
        ADVENTURE_VIEW_LEFT, 556, ADVENTURE_VIEW_WIDTH, 18, NULL,
        "smalfont.fnt",
        barStrip,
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
        barStrip,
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
    FitToScreen();
    ResourceDisplay = new TResourceDisplay(this, TResourceDisplay::BAR_MAP);
    if (Era::resourceBar() && ResourceDisplay->HasRoomForMithril()
        && Era::havePicture("of the adventure map", "SMALmith.def", true))
        ResourceDisplay->AddMithril();
    if (tallPanel)
        AddTallPanelButtons();
}

// The taller panel's buttons under Kingdom Overview: View World, the
// opponents' replay, the puzzle map and Dig, and Scenario Information in
// the place the Adventure Options button moved to; that button stays,
// without size, for its key.
//
//   679  711
//   [KO] [UG]   196
//   [VW] [RP]   228
//   [PZ] [DG]   260
//   ...
//   [SI] [SO]   356
void TAdventureMapWindow::AddTallPanelButtons()
{
    struct TPanelButton {
        i32 x;
        i32 y;
        i32 id;
        const char* sprite;
    };
    const TPanelButton buttons[] = {
        { TALL_PANEL_BUTTONS_X, TALL_PANEL_BUTTONS_Y, VIEW_WORLD_BUTTON_ID,
          "iam_view.def" },
        { TALL_PANEL_BUTTONS_X + TALL_PANEL_STEP, TALL_PANEL_BUTTONS_Y,
          REPLAY_BUTTON_ID, "iam_turn.def" },
        { TALL_PANEL_BUTTONS_X, TALL_PANEL_BUTTONS_Y + TALL_PANEL_STEP,
          PUZZLE_BUTTON_ID, "iam_puz.def" },
        { TALL_PANEL_BUTTONS_X + TALL_PANEL_STEP,
          TALL_PANEL_BUTTONS_Y + TALL_PANEL_STEP, DIG_BUTTON_ID, "iam_dig.def" },
        { TALL_PANEL_BUTTONS_X, OPTIONS_BUTTON_Y + gScreen.panelExtraHeight,
          SCENARIO_INFO_BUTTON_ID, "iam008.def" }
    };
    widget* options = GetWidget(ADVENTURE_OPTIONS_ID);
    if (options) {
        options->width = 0;
        options->height = 0;
    }
    for (i32 i = 0; i < static_cast<i32>(sizeof(buttons) / sizeof(buttons[0])); ++i) {
        button* added = new button(gScreen.stretchX + buttons[i].x, buttons[i].y,
                                   TALL_PANEL_BUTTON_SIZE, TALL_PANEL_BUTTON_SIZE,
                                   buttons[i].id, buttons[i].sprite);
        Widgets.push_back(added);
        AddWidget(added, APPEND_PRIORITY);
    }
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
// 575 +-- resource bar and date -------------------+  TResourceDisplay
//                                                     places itself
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
// TALL_PANEL_HERO_SLOT_Y, LOCATOR_TOP and TALL_PANEL_BUTTONS_Y
// (adventuremapwindow.h).
void TAdventureMapWindow::FitToScreen()
{
    const i32 stretchX = gScreen.stretchX;
    const i32 stretchY = gScreen.stretchY;
    if (stretchX == 0 && stretchY == 0)
        return;
    const i32 panelLeft = ADVENTURE_VIEW_RIGHT;
    const i32 buttonBlockLeft = 678;
    const i32 buttonBlockRight = 742;
    const i32 buttonBlockTop = 227;
    const i32 buttonBlockBottom = PANEL_LISTS_BOTTOM;
    for (widget* w = headWidget; w; w = w->nextWidget) {
        if (gScreen.panelExtraHeight
            && ((w->x >= buttonBlockLeft && w->x <= buttonBlockRight
                 && w->y > buttonBlockTop && w->y < buttonBlockBottom)
                || w->id == TOWN_DOWN_ID))
            w->y = static_cast<i16>(w->y + gScreen.panelExtraHeight);

        if (w == MapWidget || w == ChatTextWidget) {
            w->width = static_cast<i16>(w->width + stretchX);
            w->height = static_cast<i16>(w->height + stretchY);
        } else if (w == chatEdit || w == RolloverWidget) {
            w->width = static_cast<i16>(w->width + stretchX);
            w->y = static_cast<i16>(w->y + stretchY);
        } else if (w->x >= panelLeft) {
            w->x = static_cast<i16>(w->x + stretchX);
        }
    }
    chatEdit->textWidth = static_cast<i16>(chatEdit->textWidth + stretchX);
    chatEdit->textY = static_cast<i16>(chatEdit->textY + stretchY);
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
i32 TAdventureMapWindow::HeroSlotOf(i32 id, bool withBars) const
{
    i32 slot = NO_LIST_SLOT;
    if (id >= HeroPortraitId(0) && id < HeroPortraitId(m_heroSlots))
        slot = id - HeroPortraitId(0);
    else if (id >= HeroLocatorId(0) && id < HeroLocatorId(m_heroSlots))
        slot = id - HeroLocatorId(0);
    else if (withBars && id >= HeroMovementId(0) && id < HeroMovementId(m_heroSlots))
        slot = id - HeroMovementId(0);
    else if (withBars && id >= HeroManaId(0) && id < HeroManaId(m_heroSlots))
        slot = id - HeroManaId(0);
    return slot;
}

// The taller panel's buttons share the Adventure Options window's help.
static i32 tall_button_help(i32 id)
{
    switch (id) {
    case TAdventureMapWindow::VIEW_WORLD_BUTTON_ID:
        return TAdventureOptionsWindow::HELP_VIEW_WORLD;
    case TAdventureMapWindow::PUZZLE_BUTTON_ID:
        return TAdventureOptionsWindow::HELP_VIEW_PUZZLE;
    case TAdventureMapWindow::SCENARIO_INFO_BUTTON_ID:
        return TAdventureOptionsWindow::HELP_VIEW_SCENARIO;
    case TAdventureMapWindow::DIG_BUTTON_ID:
        return TAdventureOptionsWindow::HELP_DIG;
    case TAdventureMapWindow::REPLAY_BUTTON_ID:
        return TAdventureOptionsWindow::HELP_REPLAY;
    }
    return -1;
}

i32 TAdventureMapWindow::TownSlotOf(i32 id) const
{
    if (id >= TownIconId(0) && id < TownIconId(m_townSlots))
        return id - TownIconId(0);
    return NO_LIST_SLOT;
}

i32 TAdventureMapWindow::convertID2HelpID(i32 id) const
{
    if (HeroSlotOf(id, true) >= 0)
        return HELP_HERO;
    if (TownSlotOf(id) >= 0)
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
    if (advManager::ShowsAdventureHints()
        && msg.codeY >= HeroMovementId(0)
        && msg.codeY < HeroMovementId(m_heroSlots)) {
        const THeroID heroId = Era::listedHero(player,
            topHero + msg.codeY - HeroMovementId(0));
        if (heroId == eHeroNone)
            return false;
        const hero* mapHero = gpGame->GetHero(heroId);
        sprintf(gText,
                HDText("MovementPoints1", "%s%s{Movement Points:}   %d {/} %d"),
                mapHero->get_name(), "\n\n", mapHero->currMobility,
                mapHero->maxMobility);
        NormalDialog(gText, NORMAL_DIALOG_POPUP);
        return true;
    }
    const i32 heroSlot = HeroSlotOf(msg.codeY);
    const i32 townSlot = TownSlotOf(msg.codeY);
    if (heroSlot >= 0 || townSlot >= 0) {
        widget* portrait = GetWidget(msg.codeY);
        if (!portrait)
            return false;
        if (heroSlot >= 0 && topHero + heroSlot >= player->numHeroes)
            return false;

        // The high-resolution layout opens the quick view 16 pixels
        // farther left.
        const i32 centerX = gScreen.stretchX + SELECTION_PANEL_LEFT
            - QUICK_VIEW_WIDTH / 2 - (gScreen.highResolutionLayout ? 16 : 0);
        const i32 centerY = portrait->y + portrait->height / 2;
        if (heroSlot >= 0)
            gpAdvManager->HeroQuickView(Era::listedHero(player, topHero + heroSlot), centerX, centerY, false);
        else
            gpAdvManager->TownQuickView(Era::listedTown(player, topTown + townSlot),
                                        centerX, centerY, false);
        return true;
    }

    if (tall_button_help(msg.codeY) >= 0) {
        NormalDialog(gAdventureOptionsHelp[tall_button_help(msg.codeY)].RightClick,
                     NORMAL_DIALOG_POPUP);
        return true;
    }

    if (msg.codeY == TResourceDisplay::MITHRIL_ICON_ID) {
        NormalDialog(TResourceDisplay::MithrilHelp(), NORMAL_DIALOG_POPUP);
        return true;
    }

    i32 helpID = convertID2HelpID(msg.codeY);
    if (helpID < 0)
        return false;

    i32 width;
    i32 height;
    const char* text = gAdventureWindowHelp[helpID].RightClick;
    std::string info;
    if (msg.codeY == TResourceDisplay::DAY_ID) {
        info = Era::dateHelp(text);
        text = info.c_str();
    }
    get_quickview_size(text, &width, &height);
    // Help for a panel button opens left of the panel; the high-resolution
    // layout centres it on the screen instead.
    i32 dialogX = gScreen.highResolutionLayout
        ? DIALOG_CENTER : advManager::ADVENTURE_SCREEN_WIDTH - width - 16;
    i32 dialogY = (gScreen.height - height) / 2 - 10;
    NormalDialog(text, NORMAL_DIALOG_POPUP, dialogX, dialogY);
    return true;
}

// The widget the status bar last described.
static i32 g_lastHoverId = NO_WIDGET_ID;

void TAdventureMapWindow::ForgetHover()
{
    g_lastHoverId = NO_WIDGET_ID;
}

bool TAdventureMapWindow::ProcessHover(i32 hx, i32 hy)
{

    playerData* player = gpGame->GetLocalPlayer();
    if (chatEdit->focus)
        return true;

    const i32 hoverID = findWidget(hx, hy);
    const bool balance = Era::resourceHint(hoverID);
    if (!balance && hoverID == g_lastHoverId)
        return true;
    g_lastHoverId = hoverID;

    const char* rolloverText = "";
    const i32 heroSlot = HeroSlotOf(hoverID, true);
    if (balance) {
        rolloverText = gText;
    } else if (hoverID == NO_WIDGET_ID) {
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    } else if (heroSlot >= 0) {
        THeroID heroID = Era::listedHero(player, topHero + heroSlot);
        if (heroID != eHeroNone) {
            hero* mapHero = gpGame->GetHero(heroID);
            sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                    mapHero->get_name(), mapHero->get_class_name());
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
    } else if (TownSlotOf(hoverID) >= 0) {
        i32 townID = Era::listedTown(player, topTown + TownSlotOf(hoverID));
        if (townID != NO_TOWN_ID) {
            const town* mapTown = gpGame->GetTown(townID);
            sprintf(gText, "%s, %s", mapTown->get_name(), mapTown->GetTypeName());
            rolloverText = gText;
        }
    } else if (tall_button_help(hoverID) >= 0) {
        rolloverText = gAdventureOptionsHelp[tall_button_help(hoverID)].Rollover;
    } else if (hoverID < TResourceDisplay::WOOD_ID || hoverID > TResourceDisplay::GOLD_ICON_ID) {
        // The ordinary resource bar has right-click help only.
        i32 helpID = convertID2HelpID(hoverID);
        if (helpID >= 0)
            rolloverText = gAdventureWindowHelp[helpID].Rollover;
    }

    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
        ROLLOVER_ID, reinterpret_cast<intptr_t>(rolloverText));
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
        if (topHero < player->numHeroes - m_heroSlots)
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
        if (topTown < player->numTowns - m_townSlots)
            topTown++;
    }
    UpdateTownLocators();
}

void TAdventureMapWindow::UpdateHeroLocators(i32 top, bool drawWin,
                                             bool update)
{
    playerData* player = gpGame->GetLocalPlayer();
    if (!player->IsHuman())
        return;

    if (top >= 0 && (top < topHero || top >= topHero + m_heroSlots)) {
        if (top > player->numHeroes - m_heroSlots)
            top = player->numHeroes - m_heroSlots;
        if (top < 0)
            top = 0;
        topHero = top;
    }

    i32 i;
    for (i = 0; i < m_heroSlots; i++)
        UpdateHeroLocator(i, false, false);

    if (!topHero)
        WidgetSetStatus(HERO_UP_ID, widget::WIDGET_DIMMED);
    else
        WidgetClearStatus(HERO_UP_ID, widget::WIDGET_DIMMED);

    if (player->numHeroes <= topHero + m_heroSlots)
        WidgetSetStatus(HERO_DOWN_ID, widget::WIDGET_DIMMED);
    else
        WidgetClearStatus(HERO_DOWN_ID, widget::WIDGET_DIMMED);

    if (drawWin) {
        DrawWindow(false);

        for (i32 slot = 0; slot < m_heroSlots; slot++) {
            THeroID heroId = Era::listedHero(player, topHero + slot);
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
    Era::markMapTowns(*this, drawWin, update);
}

void TAdventureMapWindow::UpdateTownLocators(i32 top, bool drawWin,
                                             bool update)
{
    playerData* player = gpGame->GetLocalPlayer();
    if (!player->IsHuman())
        return;

    if (top >= 0 && (top < topTown || top >= topTown + m_townSlots)) {
        if (top > player->numTowns - m_townSlots)
            top = player->numTowns - m_townSlots;
        if (top < 0)
            top = 0;
        topTown = top;
    }

    i32 i;
    for (i = 0; i < m_townSlots; i++)
        UpdateTownLocator(i, false, false);

    if (!topTown)
        WidgetSetStatus(TOWN_UP_ID, widget::WIDGET_DIMMED);
    else
        WidgetClearStatus(TOWN_UP_ID, widget::WIDGET_DIMMED);

    if (player->numTowns <= topTown + m_townSlots)
        WidgetSetStatus(TOWN_DOWN_ID, widget::WIDGET_DIMMED);
    else
        WidgetClearStatus(TOWN_DOWN_ID, widget::WIDGET_DIMMED);

    if (drawWin) {
        DrawWindow(false);

        for (i32 slot = 0; slot < m_townSlots; slot++) {
            i32 townId = Era::listedTown(player, topTown + slot);
            if (townId != NO_TOWN_ID && !gbAllBlack
                && townId == player->currTown) {
                BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
                                 TownIconId(slot), town::SELECTED_TOWN_FRAME);
                DrawWindow(false, TownIconId(slot), TownIconId(slot));
                break;
            }
        }
    }

    if (update)
        gpWindowManager->UpdateScreen();
    Era::markMapTowns(*this, drawWin, update);
}

void TAdventureMapWindow::UpdateHeroLocator(i32 which, bool drawWinSect,
                                            bool update)
{
    playerData* player = gpGame->GetLocalPlayer();

    if (which < 0) {
        const THeroID currentHero = player->currHero;
        if (currentHero != eHeroNone) {
            for (i32 slot = 0; slot < m_heroSlots; slot++) {
                if (currentHero == Era::listedHero(player, topHero + slot)) {
                    which = slot;
                    break;
                }
            }
        }
        if (which < 0)
            return;
    }

    THeroID heroId = Era::listedHero(player, topHero + which);
    // Unused.
    // Both icon updates go through BroadcastMessage.
    message msg;
    if (heroId == eHeroNone || gbAllBlack) {
        m_heroPortraits[which]->SetImage("hpsxxx.pcx");
        WidgetClearStatus(HeroPortraitId(which), widget::WIDGET_ACTIVE);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
            HeroMovementId(which), EMPTY_BAR_FRAME);
        WidgetClearStatus(HeroMovementId(which), widget::WIDGET_ACTIVE);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
            HeroManaId(which), EMPTY_BAR_FRAME);
        WidgetClearStatus(HeroManaId(which), widget::WIDGET_ACTIVE);
    } else {
        hero* thisHero = gpGame->GetHero(heroId);
        WidgetSetStatus(HeroPortraitId(which), widget::WIDGET_ACTIVE);
        m_heroPortraits[which]->SetImage(
            akHeroTraits[thisHero->portrait].m_small_portrait_name);
        WidgetSetStatus(HeroMovementId(which), widget::WIDGET_ACTIVE);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
            HeroMovementId(which), thisHero->GetMobilityFrame());
        WidgetSetStatus(HeroManaId(which), widget::WIDGET_ACTIVE);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
            HeroManaId(which), thisHero->GetManaFrame());
    }

    m_heroLocators[which]->set_visible(
        heroId != eHeroNone && !gbAllBlack
        && heroId == player->currHero);

    if (drawWinSect) {
        DrawWindow(false, HeroPortraitId(which), HeroPortraitId(which));
        DrawWindow(false, HeroMovementId(which), HeroMovementId(which));
        DrawWindow(false, HeroManaId(which), HeroManaId(which));
        if (heroId != eHeroNone && !gbAllBlack
            && heroId == player->currHero) {
            m_heroLocators[which]->SetImage("hpsyyy.pcx");
            m_heroLocators[which]->set_visible(true);
            m_heroLocators[which]->Draw();
        }
        // Retail bug: the original shows the row by the portrait's width.
        // The portrait's right edge and the bar of spell points stay as
        // they were on the screen.
        if (update)
            gpWindowManager->UpdateScreen(
                gScreen.stretchX + HERO_STRIP_LEFT,
                LOCATOR_ROW_HEIGHT * which
                    + (TallPanel() ? TALL_PANEL_HERO_SLOT_Y : LOCATOR_TOP),
                HERO_STRIP_WIDTH, LOCATOR_ROW_HEIGHT);
    }
}

void TAdventureMapWindow::UpdateTownLocator(i32 which, bool drawWinSect,
                                            bool update)
{
    playerData* player = gpGame->GetLocalPlayer();
    i32 townId = Era::listedTown(player, topTown + which);
    // The taller panel counts the list from its top and skips an empty
    // entry.
    const bool empty = TallPanel()
        ? topTown + which >= player->numTowns || townId == NO_TOWN_ID
        : which >= player->numTowns || townId == NO_TOWN_ID;

    if (empty || gbAllBlack) {
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
            TownIconId(which), town::EMPTY_TOWN_FRAME);
        WidgetClearStatus(TownIconId(which), widget::WIDGET_ACTIVE);
    } else {
        WidgetSetStatus(TownIconId(which), widget::WIDGET_ACTIVE);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
            TownIconId(which), gpGame->GetTown(townId)->GetPortraitFrame(true));
    }

    if (drawWinSect) {
        DrawWindow(false, TownIconId(which), TownIconId(which));
        if (!empty && !gbAllBlack && townId == player->currTown) {
            BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
                             TownIconId(which), town::SELECTED_TOWN_FRAME);
            DrawWindow(false, TownIconId(which), TownIconId(which));
        }
        if (update)
            gpWindowManager->UpdateScreen(
                gScreen.stretchX + TOWN_STRIP_LEFT,
                LOCATOR_ROW_HEIGHT * which + LOCATOR_TOP,
                LOCATOR_PORTRAIT_WIDTH, LOCATOR_ROW_HEIGHT);
    }
    Era::markMapTown(*this, which, drawWinSect, drawWinSect && update);
}

void TAdventureMapWindow::HighlightLocators(bool update)
{
    playerData* player = gpGame->GetLocalPlayer();

    i32 i;
    for (i = 0; i < m_townSlots; i++) {
        i32 townId = Era::listedTown(player, topTown + i);
        if (townId != NO_TOWN_ID && !gbAllBlack
            && townId == player->currTown) {
            BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_FRAME,
                             TownIconId(i), town::SELECTED_TOWN_FRAME);
            DrawWindow(update, TownIconId(i), TownIconId(i));
            break;
        }
    }

    for (i = 0; i < m_heroSlots; i++)
        m_heroLocators[i]->set_visible(false);

    for (i = 0; i < m_heroSlots; i++) {
        THeroID heroId = Era::listedHero(player, topHero + i);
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
    i32 player = gpGame->GetLocalPlayerGamePos();

    if (gpGame->player[player].IsLocalHuman()) {
        u32 i;
        for (i = 0; i < gpGame->worldMap.SeerHutList.size(); i++) {
            TSeerHut& hut = gpGame->worldMap.SeerHutList[i];
            if (Era::questRow(hut, player)) {
                enabled = true;
                break;
            }
        }

        for (i = 0; i < gpGame->worldMap.m_questGuardList.size(); i++) {
            type_quest_guard& guard = gpGame->worldMap.m_questGuardList[i];
            if (Era::questRow(guard, player)) {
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
enum { NO_LEVEL_SHOWN = -1 };
static const char* const g_elevationToggleSprites[MAP_LEVELS_WITH_UNDERGROUND] =
    { "iam010.def", "iam003.def" };
static i32 g_elevationToggleLevel = NO_LEVEL_SHOWN;

bool TAdventureMapWindow::SetElevationToggleImage(i32 level)
{
    if (level != g_elevationToggleLevel) {
        g_elevationToggleLevel = level;
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_NAME,
            ELEVATION_TOGGLE_ID, reinterpret_cast<intptr_t>(g_elevationToggleSprites[level]));
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_PLAYER_PALETTE_COLORS,
            ELEVATION_TOGGLE_ID, gpGame->GetLocalPlayerGamePos());
        // Not with a message, as in SetSleepImage.
        DrawWindow(false, ELEVATION_TOGGLE_ID, ELEVATION_TOGGLE_ID);
        WidgetSetStatus(ELEVATION_TOGGLE_ID, widget::WIDGET_UPDATE);
        return true;
    }
    return false;
}

// A sleeping window's widgets take no messages, so the button is changed
// directly.
void TAdventureMapWindow::PresetElevationToggleImage(i32 level)
{
    button* toggle = static_cast<button*>(GetWidget(ELEVATION_TOGGLE_ID));
    if (level == g_elevationToggleLevel || !toggle)
        return;
    g_elevationToggleLevel = level;
    toggle->SetSprite(g_elevationToggleSprites[level]);
    toggle->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
}

// The Sleep and Wake buttons share a widget. Swap the hotkey with the image.
void TAdventureMapWindow::SetSleepImage(i32 image)
{
    static const char* button_sprites[2] = { "iam005.def", "iam011.def" };

    static const i32 button_keys[2] = { KEYCODE_Z, KEYCODE_W };

    static i32 current_image = -1;
    if (image != current_image) {
        current_image = image;
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_ICON_NAME,
            SLEEP_ID, reinterpret_cast<intptr_t>(button_sprites[image]));
        BroadcastMessage(MESSAGE_WIDGET,
            widget::WIDGET_SET_PLAYER_PALETTE_COLORS, SLEEP_ID,
            gpGame->GetLocalPlayerGamePos());
        // Retail bug: the original's message draws every widget, the
        // background last, over the hero's panel, the resources and the
        // marked portrait. The next popup saves that picture and puts it
        // on the screen.
        DrawWindow(false, SLEEP_ID, SLEEP_ID);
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
    if (!Era::redrawAdventureResources(gScreen.height))
        return;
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
static void SetAdvWinButtonPalette(i32 id, i32 player)
{
    widget* w = gpAdvManager->advWindow->GetWidget(id);
    if (w)
        static_cast<button*>(w)->SetPlayerPaletteColors(player);
}

void TAdventureMapWindow::UpdateButtons(bool draw, bool update)
{
    i32 player = gpGame->GetLocalPlayerGamePos();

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
    if (TallPanel()) {
        for (i32 id = VIEW_WORLD_BUTTON_ID; id <= SCENARIO_INFO_BUTTON_ID; ++id)
            SetAdvWinButtonPalette(id, player);
        DrawWindow(update, VIEW_WORLD_BUTTON_ID, SCENARIO_INFO_BUTTON_ID);
    }
}
