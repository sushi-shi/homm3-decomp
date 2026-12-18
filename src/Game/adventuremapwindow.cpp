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
#include "quest.h"
#include "remote.h"
#include "seerhut.h"
#include "resourcedisplay.h"
#include "resourcemanager.h"
#include "text.h"
#include "textntry.h"
#include "textwdgt.h"
#include "town.h"
#include "townmgr_globals.h"
#include "winmgr.h"

// 0x6a56e4 is gAdventureWindowHelp[0].RightClick, not another array.
// Dreamcast's gQuickViewText belongs to the distinct object-name table.

// The GoSolo state, adventuremapwindow.obj's in Dreamcast (.data, zeros, in
// this order) and in retail, behind the walk-ordered .bss. gbGoSoloTest is
// the GoSolo combat-display gate; StartLocalPlayerTurn and StartMP3 test
// gbGoSolo; StartLocalPlayerTurn restores giSoloPos's player after GoSolo.
DATA(0x00691208) bool gbGoSoloTest = false;
DATA(0x00691209) bool gbGoSolo = false;
DATA(0x0069120c) int giSoloPos = 0;

// Dreamcast Game.h names both substitution alphabets. The encoder reads only
// the second; the first is the adjacent data it was written beside.
DATA(0x0065f220)
const char* TCheatCode::a = "abcdefghijklmnopqrstuvwxyz";
DATA(0x0065f224)
const char* TCheatCode::b = "nopqrstuvwxyzabcdefghijklm";

// Retail's gosolo handler at 0x4022e0 calls Dinkumware's string assignment
// at 0x404150. The shared <string> body expands here and remains emitted
// in advmgr, whose retail callers also use it; its enrollment lives there.

VA(0x00401400, 0xC5)
MAC_ADDRESS(0x00026c, 0x20)
OD_ADDRESS(0x41acf0, 0xf9)
int TAdventureMapWindow::Open(int zOrder, bool update)
{
    // Mac's override at 0:0x26c only forwards to heroWindow::Open;
    // the immersion mouse-effect lifetime belongs to Windows.
    int result = heroWindow::Open(zOrder, update);
    if (result == 0) {
        RECT area;
        area.left = 0;
        area.top = 0;
        area.right = WINDOW_SCREEN_WIDTH;
        area.bottom = WINDOW_SCREEN_HEIGHT;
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
    // Mac 0:0x28c has only the base close call, without immersion teardown.
    delete m_immersion;
    m_immersion = NULL;
    heroWindow::Close(update);
}

// Dead in retail (never called; SoD 3.1 /Od 0x41af00, unconfirmed in
// Complete): nothing calls it, so the linker drops its body.
// This older loop sleeps or wakes every widget directly. The executive
// already calls the inherited heroWindow::Sleep with its nesting counter.
//
// Evidence: the Dreamcast name also matches the Chinese jump to 0x41af00
// between Close and the constructor.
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
    // Every cheat code is its own array in source order (the combat copies
    // of shared codes are separate objects).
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
        currentHero->GiveExperience(increment, 1, true);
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
        gpCurPlayer->extraPuzzlePieces = 48;
        gpAdvManager->ViewPuzzle();
    } else if (code.compare(whatIsTheMatrixCode)) {
        cheatUsed = true;
        for (int level = 0; level < gpGame->GetNumMapLevels(); level++)
            gpGame->SetVisibility(0, 0, level, giCurPlayer, 200, false);
        if (currentHero)
            gpAdvManager->Reseed(0, 0);
        gpAdvManager->RedrawAdvScreen(true, false);
    } else if (code.compare(ignoranceIsBlissCode)) {
        cheatUsed = true;
        for (int level = 0; level < gpGame->GetNumMapLevels(); level++)
            gpGame->ResetVisibility(0, 0, level, -1, 200);
        gpGame->ResetAllPlayerVisibility();
        if (currentHero)
            gpAdvManager->Reseed(0, 0);
        gpAdvManager->RedrawAdvScreen(true, false);
    } else if (code.compare(theConstructCode)) {
        cheatUsed = true;
        for (i = 0; i < NUM_RESOURCES; i++)
            gpCurPlayer->resources[i] +=
                i == GOLD ? 100000 : 100;
        gpAdvManager->advWindow->UpdateResourceDisplay(true, true);
    } else if (code.compare(bluePillCode)) {
        cheatUsed = true;
        CheckEndGame(2);
    } else if (code.compare(redPillCode)) {
        cheatUsed = true;
        CheckEndGame(1);
    } else if (code.compare(thereIsNoSpoonCode)
               && currentHero) {
        cheatUsed = true;
        currentHero->mana = 999;
        if (!currentHero->IsWieldingArtifact(eArtifactSpellbook)) {
            currentHero->GiveArtifact(type_artifact(eArtifactSpellbook), true, true);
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
        gpAdvManager->RedrawAdvScreen(true, false);
    }

    if (cheatUsed) {
        // DC line211 calls TTextResource::operator[] here; the getText path
        // goes together with the shared cheat marker.
        chatString = (*GameText)[GENERAL_TEXT_CHEATER];
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.set_cheated(true);
    }
}

// The chat methods are defined in the class.
//
// Evidence: in Dreamcast adventuremapwindow.cpp the cheat scanner starts at
// line 63, these two methods at 257 and 261 (the class's own lines) and the
// window constructor at 318. SoD 3.1 /Od emits the class's constructor
// (0x41c570) and SendChat (0x41c910) behind the window constructor
// (0x41b000), their first user, as Complete does.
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

    // The adventure chat handler scans the line for cheats. Complete and the
    // English builds skip the scan in multiplayer games; the Chinese build
    // scans every line.
    // The handler itself checks for "gosolo" and enables unattended play -
    // auto creatures, auto spells and all three war machines on, combat speed 2,
    // both walk speeds 4 - and latches the local player position so the adventure
    // manager knows whose turn is being watched. Outside a network game it also
    // lifts the map visibility mask.

    // The preference fields are the misc.obj block at 0x698758 whose registry
    // names prefs.h records; the five combat toggles are its +0x3c..+0x4c run.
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
                giCurWatchPlayerBit = 0xff;
            gbGoSolo = true;
            giSoloPos = gpGame->GetLocalPlayerGamePos();
            gConfig.AutoBallista = 1;
            gConfig.AutoCatapult = 1;
            gConfig.AutoCreatures = 1;
            gConfig.AutoFirstAidTent = 1;
            gConfig.AutoSpells = 1;
            gConfig.iCombatSpeed = 2;
            gConfig.walkSpeed[0] = 4;
            gConfig.walkSpeed[1] = 4;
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
    : heroWindow(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, BACKDROP),
      topHero(0),
      topTown(0),
      m_immersion(NULL)
{
    animate_in_background = false;
    ChatTextWidget = NULL;

    Widgets.reserve(NWIDGETS);

    Widgets.push_back(new border(8, 8, 592, 544, MAP_ID, 1));
    MapWidget = Widgets.back();
    Widgets.push_back(new border(630, 26, 144, 144, RADAR_ID, 1));
    RadarWidget = Widgets.back();
    Widgets.push_back(new border(605, 389, 188, 182,
                                 SELECTION_WINDOW_ID, 1));

    button* newButton = new button(
        679, 196, 32, 32, KINGDOM_OVERVIEW_ID,
        DATA_COMPGEN(0x0065F3C0, adventureIam002, "iam002.def"),
        0, 1, false, 0, 2);
    newButton->set_hotkey(KEYCODE_K);
    Widgets.push_back(newButton);

    newButton = new button(
        711, 196, 32, 32, ELEVATION_TOGGLE_ID,
        DATA_COMPGEN(0x0065F268, adventureIam010, "iam010.def"),
        0, 1, false, 0, 2);
    newButton->set_hotkey(KEYCODE_U);
    Widgets.push_back(newButton);

    newButton = new button(
        679, 228, 32, 32, QUEST_LOG_ID,
        DATA_COMPGEN(0x0065F3B4, adventureIam004, "iam004.def"),
        0, 1, false, 0, 2);
    newButton->set_hotkey(KEYCODE_Q);
    Widgets.push_back(newButton);

    newButton = new button(
        711, 228, 32, 32, SLEEP_ID,
        DATA_COMPGEN(0x0065F250, adventureIam005, "iam005.def"),
        0, 1, false, 0, 2);
    newButton->set_hotkey(KEYCODE_Z);
    Widgets.push_back(newButton);

    newButton = new button(
        679, 260, 32, 32, MOVE_ID,
        DATA_COMPGEN(0x0065F3A8, adventureIam006, "iam006.def"),
        0, 1, false, 0, 2);
    newButton->set_hotkey(KEYCODE_M);
    Widgets.push_back(newButton);

    newButton = new button(
        711, 260, 32, 32, CAST_SPELL_ID,
        DATA_COMPGEN(0x0065F39C, adventureIam007, "iam007.def"),
        0, 1, false, 0, 2);
    newButton->set_hotkey(KEYCODE_C);
    Widgets.push_back(newButton);

    newButton = new button(
        679, 292, 32, 32, ADVENTURE_OPTIONS_ID,
        DATA_COMPGEN(0x0065F390, adventureIam008, "iam008.def"),
        0, 1, false, 0, 2);
    newButton->set_hotkey(KEYCODE_A);
    Widgets.push_back(newButton);

    newButton = new button(
        711, 292, 32, 32, SYSTEM_OPTIONS_ID,
        DATA_COMPGEN(0x0065F384, adventureIam009, "iam009.def"),
        0, 1, false, 0, 2);
    newButton->set_hotkey(KEYCODE_O);
    Widgets.push_back(newButton);

    newButton = new button(
        679, 324, 64, 32, NEXT_HERO_ID,
        DATA_COMPGEN(0x0065F378, adventureIam000, "iam000.def"),
        0, 1, false, 0, 2);
    newButton->set_hotkey(KEYCODE_H);
    Widgets.push_back(newButton);

    newButton = new button(
        679, 356, 64, 32, END_TURN_ID,
        DATA_COMPGEN(0x0065F36C, adventureIam001, "iam001.def"),
        0, 1, false, 0, 2);
    newButton->set_hotkey(KEYCODE_E);
    Widgets.push_back(newButton);

    Widgets.push_back(new button(
        609, 196, 64, 16, HERO_UP_ID,
        DATA_COMPGEN(0x0065F360, adventureIam012, "iam012.def"),
        0, 1, false, 0, 2));
    Widgets.push_back(new button(
        609, 372, 64, 16, HERO_DOWN_ID,
        DATA_COMPGEN(0x0065F354, adventureIam013, "iam013.def"),
        0, 1, false, 0, 2));

    // SoD 0x41b8c6..0x41be46 reuses the geometry and counter across
    // columns. Hero locators reuse the portrait geometry and index
    // their own ID range directly. Mac starts each column at row zero.
    int buttonWidth;
    int buttonHeight;
    int rowHeight;
    int i;
    int buttonX;
    int buttonY;
    int widgetId;
    std::string unusedText;

    buttonX = 617;
    buttonY = 212;
    rowHeight = 32;
    buttonWidth = 48;
    buttonHeight = 32;
    widgetId = HERO_0_ID;
    for (i = 0; i < NUM_HERO_BUTTONS; ++i) {
        m_heroPortraits[i] = new bitmapBorder(
            buttonX, buttonY, buttonWidth, buttonHeight, widgetId, NULL, 0x800);
        Widgets.push_back(m_heroPortraits[i]);
        ++widgetId;
        buttonY += rowHeight;
    }

    buttonY = 212;
    for (i = 0; i < NUM_HERO_BUTTONS; ++i) {
        m_heroLocators[i] = new bitmapBorder(
            buttonX, buttonY, buttonWidth, buttonHeight, HERO_LOCATOR_0_ID + i, NULL, 0x800);
        Widgets.push_back(m_heroLocators[i]);
        buttonY += rowHeight;
    }

    buttonX = 610;
    buttonY = 213;
    rowHeight = 32;
    buttonWidth = 8;
    buttonHeight = 32;
    widgetId = HERO_MOVEMENT_0_ID;
    for (i = 0; i < NUM_HERO_BUTTONS; ++i) {
        Widgets.push_back(new iconWidget(
            buttonX, buttonY, buttonWidth, buttonHeight, widgetId,
            DATA_COMPGEN(0x0065F348, adventureImobil, "imobil.def"),
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        ++widgetId;
        buttonY += rowHeight;
    }

    buttonX = 666;
    buttonY = 213;
    rowHeight = 32;
    buttonWidth = 8;
    buttonHeight = 32;
    widgetId = HERO_MANA_0_ID;
    for (i = 0; i < NUM_HERO_BUTTONS; ++i) {
        Widgets.push_back(new iconWidget(
            buttonX, buttonY, buttonWidth, buttonHeight, widgetId,
            DATA_COMPGEN(0x0065F33C, adventureImana, "imana.def"),
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        ++widgetId;
        buttonY += rowHeight;
    }

    Widgets.push_back(new button(
        747, 196, 48, 16, TOWN_UP_ID,
        DATA_COMPGEN(0x0065F330, adventureIam014, "iam014.def"),
        0, 1, false, 0, 2));
    Widgets.push_back(new button(
        747, 372, 48, 16, TOWN_DOWN_ID,
        DATA_COMPGEN(0x0065F324, adventureIam015, "iam015.def"),
        0, 1, false, 0, 2));

    buttonX = 747;
    buttonY = 212;
    rowHeight = 32;
    buttonWidth = 48;
    buttonHeight = 32;
    widgetId = TOWN_0_ID;
    for (i = 0; i < NUM_TOWN_BUTTONS; ++i) {
        Widgets.push_back(new iconWidget(
            buttonX, buttonY, buttonWidth, buttonHeight, widgetId,
            DATA_COMPGEN(0x0065F318, adventureItpa, "itpa.def"),
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        ++widgetId;
        buttonY += rowHeight;
    }

    RolloverWidget = new bitmapBackedTextWidget(
        8, 556, 592, 18, NULL,
        DATA_COMPGEN(0x0065F2F8, adventureSmallFont, "smalfont.fnt"),
        DATA_COMPGEN(0x0065F308, adventureRolloverBack, "AdRollvr.pcx"),
        font::PRIMARY, ROLLOVER_ID, font::CENTER_JUSTIFIED, 8);
    Widgets.push_back(RolloverWidget);

    ChatTextWidget = new textWidget(
        54, 100, 520, 440, NULL,
        DATA_COMPGEN(0x0065F2EC, adventureMediumFont, "medfont.fnt"),
        font::CHAT, CHAT_TEXT_ID, font::BOTTOM_JUSTIFIED, 0, 8);
    // Dreamcast line 457 proves the canonical widget-vector append.
    Widgets.push_back(ChatTextWidget);

    chatEdit = new CAdventurMapChatEdit(
        8, 556, 592, 18, 127,
        DATA_COMPGEN(0x00691210, adventureRolloverEmptyText, ""),
        DATA_COMPGEN(0x0065F2F8, adventureChatSmallFont, "smalfont.fnt"),
        font::WHITE, font::LEFT_JUSTIFIED,
        DATA_COMPGEN(0x0065F308, adventureChatBackground, "AdRollvr.pcx"),
        0, CHAT_EDIT_ID, 0x100, 0, 7, 5);
    Widgets.push_back(chatEdit);

    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    bottom_view = NULL;
    ResourceDisplay = new TResourceDisplay(this, false);
}

// Slot 0 of ??_7TAdventureMapWindow@@6B@.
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
        helpID = 0;
        break;
    case SELECTION_WINDOW_ID:
        helpID = 1;
        break;
    case KINGDOM_OVERVIEW_ID:
        helpID = 2;
        break;
    case ELEVATION_TOGGLE_ID:
        helpID = 3;
        break;
    case QUEST_LOG_ID:
        helpID = 4;
        break;
    case SLEEP_ID:
        helpID = 5;
        break;
    case MOVE_ID:
        helpID = 6;
        break;
    case CAST_SPELL_ID:
        helpID = 7;
        break;
    case ADVENTURE_OPTIONS_ID:
        helpID = 8;
        break;
    case SYSTEM_OPTIONS_ID:
        helpID = 9;
        break;
    case NEXT_HERO_ID:
        helpID = 10;
        break;
    case END_TURN_ID:
        helpID = 11;
        break;
    case HERO_UP_ID:
        helpID = 12;
        break;
    case HERO_DOWN_ID:
        helpID = 13;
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
        helpID = 14;
        break;

    case TOWN_UP_ID:
        helpID = 15;
        break;
    case TOWN_DOWN_ID:
        helpID = 16;
        break;
    case TOWN_0_ID:
    case TOWN_1_ID:
    case TOWN_2_ID:
    case TOWN_3_ID:
    case TOWN_4_ID:
        helpID = 17;
        break;

    case TResourceDisplay::GOLD_ID:
    case TResourceDisplay::GOLD_ICON_ID:
        helpID = 18;
        break;
    case TResourceDisplay::WOOD_ID:
    case TResourceDisplay::WOOD_ICON_ID:
        helpID = 19;
        break;
    case TResourceDisplay::MERCURY_ID:
    case TResourceDisplay::MERCURY_ICON_ID:
        helpID = 20;
        break;
    case TResourceDisplay::ORE_ID:
    case TResourceDisplay::ORE_ICON_ID:
        helpID = 21;
        break;
    case TResourceDisplay::SULFUR_ID:
    case TResourceDisplay::SULFUR_ICON_ID:
        helpID = 22;
        break;
    case TResourceDisplay::CRYSTAL_ID:
    case TResourceDisplay::CRYSTAL_ICON_ID:
        helpID = 23;
        break;
    case TResourceDisplay::GEMS_ID:
    case TResourceDisplay::GEMS_ICON_ID:
        helpID = 24;
        break;
    case TResourceDisplay::DAY_ID:
        helpID = 25;
        break;
    case ROLLOVER_ID:
        helpID = 26;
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
        const int rightEdge = 605;
        const int quickViewWidth = 194;
        // Dead in retail (never read; SoD 3.1 /Od 0x41dd49, unconfirmed in Complete):
        // The quick view height is still initialized alongside its width.
        const int quickViewHeight = 186;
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
        const int rightEdge = 605;
        const int quickViewWidth = 194;
        // Dead in retail (never read; SoD 3.1 /Od 0x41de01, unconfirmed in Complete):
        // The quick view height is still initialized alongside its width.
        const int quickViewHeight = 186;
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
        int dialogX = 608 - width - 16;
        int dialogY = (WINDOW_SCREEN_HEIGHT - height) / 2 - 10;
        NormalDialog(text, NORMAL_DIALOG_POPUP, dialogX, dialogY,
            -1, 0, -1, 0, -1, 0, -1, 0);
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
    static int lastIMHoverID = -1;

    playerData* player = gpGame->GetLocalPlayer();
    if (chatEdit->focus)
        return true;

    int hoverID = findWidget(hx, hy);
    if (hoverID != lastIMHoverID) {
        const char* rolloverText = DATA_COMPGEN(
            0x00691210, adventureRolloverEmptyText, "");
        lastIMHoverID = hoverID;

        if (hoverID == -1) {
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
                int heroID;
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

                if (heroID != -1) {
                    hero* mapHero = gpGame->GetHero(heroID);
                    // Dreamcast adventuremapwindow.cpp:733 names operator[].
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
                if (townID != -1) {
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

        // The text pointer goes as the integer payload; BroadcastMessage owns
        // the actual message object.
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
    UpdateHeroLocators(-1, true, true);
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
    UpdateTownLocators(-1, true, true);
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
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);

        for (int slot = 0; slot < NUM_HERO_BUTTONS; slot++) {
            int heroId = player->heroes[topHero + slot];
            if (heroId != -1 && !gbAllBlack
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
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);

        for (int slot = 0; slot < NUM_TOWN_BUTTONS; slot++) {
            int townId = player->towns[topTown + slot];
            if (townId != -1 && !gbAllBlack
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

// The visibility predicate goes directly to set_visible.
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
        if (currentHero != -1) {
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

    int heroId = player->heroes[topHero + which];
    // Dead in retail (never used; SoD 3.1 /Od 0x41ea87, unconfirmed in Complete):
    // Both icon updates go through BroadcastMessage.
    message msg;
    if (heroId == -1 || gbAllBlack) {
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
        heroId != -1 && !gbAllBlack
        && heroId == player->currHero);

    if (drawWinSect) {
        DrawWindow(false, HERO_0_ID + which, HERO_0_ID + which);
        DrawWindow(false, HERO_MOVEMENT_0_ID + which, HERO_MOVEMENT_0_ID + which);
        DrawWindow(false, HERO_MANA_0_ID + which, HERO_MANA_0_ID + which);
        if (heroId != -1 && !gbAllBlack
            && heroId == player->currHero) {
            m_heroLocators[which]->SetImage("hpsyyy.pcx");
            m_heroLocators[which]->set_visible(true);
            m_heroLocators[which]->Draw();
        }
        if (update)
            gpWindowManager->UpdateScreen(609, 32 * which + 212, 48, 32);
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
            gpWindowManager->UpdateScreen(747, 32 * which + 212, 48, 32);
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
        if (townId != -1 && !gbAllBlack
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
        int heroId = player->heroes[topHero + i];
        if (heroId != -1 && !gbAllBlack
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

    // A function-local cache; the icon pointer goes directly to the
    // four-int broadcast overload.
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

// The older TAdvMenu::SetSleepImage at dc 0x2a74 calls clear_hotkeys and
// set_hotkey on consecutive button.h source lines. Preserve both wrappers.
// The function-local image cache starts at -1 (Mac initializes it lazily).
// The icon pointer goes directly to the four-int broadcast overload, whose
// body owns message construction.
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

// Complete has the !draw reset and unconditional two-argument Update only;
// DC1257's update guard and DC1261's UpdateScreen call are port-specific.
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

// Original: TAdvMenu::SetAdvWinButtonPalette.
// Mac loads the window through gpAdvManager and takes only id and player.
// SoD's UpdateButtons calls 0x41fab0 directly at all ten sites. The helper
// has no incremental jump entry. Complete inlines the calls.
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

// Platform difference: DC puts a second copy of the adventure controls in
// TAdvMenu, a modal CAdvPopup (ctor0x1284, handler0x1ab8, dtor0x1a40).
// Complete constructs the buttons directly in TAdventureMapWindow0x401510
// and updates them through0x403220..0x403f60; advManager owns dispatch.
// These additional modal methods are accounted individually in dc_only.tsv.
// Their operations survive in the persistent window; they are not missing
// standalone retail claims. SetAdvWinButtonPalette above has its own proven
// source-identity bridge and is deliberately retained as a canonical helper.

VA(0x004040b0, 0x38)
MAC_ADDRESS(0x003ddc, 0x20)
void TAdventureMapWindow::OnSleep(bool goToSleep)
{
    // Mac 0:0x3ddc forwards only; the mouse-effect edge is Windows-specific.
    heroWindow::OnSleep(goToSleep);

    if (goToSleep) {
        if (m_immersion)
            m_immersion->stop();
    } else {
        if (m_immersion)
            m_immersion->start();
    }
}

// COMDAT pairing: bitset<10>::_Xran, which terrain.h's masks (retail
// 0x401000, this compiland's opening run) are the first in link order to
// instantiate; retail keeps the one copy inside this object's range.
VA_COMPGEN(0x00404410, 0xCB, BITSET_XRAN, Bitset10)

// The exception destructors at 0x404660 and 0x404690 fold here. The
// underlying logic_error destructor is compared in objecttype.cpp.

VA_COMPGEN(0x00404BD0, 0x108, BASIC_STRING_COPY, char)

// The nine-byte _Construct writes a widget pointer into the window vector.
VA_COMPGEN(0x00404dc0, 0x9, STD_CONSTRUCT, widget_ptr)
