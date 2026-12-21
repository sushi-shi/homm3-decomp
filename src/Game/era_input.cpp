#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_repairs.h"
#include "era_festival.h"
#include "era_town_menu.h"
#include "era_enhancement.h"
#include "era_difficulty.h"
#include "era_career.h"
#include "era_modes.h"
#include "era_creatures.h"
#include "era_input.h"
#include "era_ranks.h"
#include "findpath.h"
#include "adventuremapwindow.h"
#include "combatwindow.h"
#include "remote.h"
#include "era_editor.h"
#include "era_trainer.h"
#include "era_options.h"
#include "army.h"
#include "cmbtmgr.h"
#include "inputmgr.h"
#include "message.h"
#include "widget.h"
#include "advmgr.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static int s_clicks;
static type_point s_pointer(-1, -1, -1);

static void notice(const char* line)
{
    if (line[0])
        NormalDialog(line, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
}

void ready(bool loading)
{
    checkSpeed();
    if (!loading) repairMonsters();
    festivalDay(loading,true);
    s_clicks=0;
    startTrainer(false,false);
    s_pointer = type_point(-1, -1, -1);
    if (!handles(onWorldReady))
        return;
    WorldReady e = {0};
    WorldReadyResult r = {{0}};
    e.loading = loading;
    e.generated = generatedMap();
    e.campaign = gbInCampaign;
    strncpy(e.name, gpGame->sMapHeader.Name.c_str(), sizeof(e.name) - 1);
    e.width = e.height = gpGame->sMapHeader.Size;
    e.levels = gpGame->sMapHeader.HasTwoLayers ? 2 : 1;
    e.day = gpGame->get_current_turn();
    e.difficulty = gpGame->sSetup.difficulty;
    for (int i = 0; i < kNumPlayers; ++i) {
        e.players[i].occupied = !gpGame->playerDead[i];
        e.players[i].human = gpGame->player[i].IsHuman();
        e.players[i].color = i;
    }
    if (emit(e, r)) {
        startTrainer(r.trainer!=0,r.coordinates!=0);
        notice(r.notice);
    }
}

void battleSetup(combatManager& battle, const type_point& pos, int city, bool siege)
{
    if (trainingOption(Multicast))
        battle.DebugNoSpellLimit=true;
    if (!handles(onBattleSetup))
        return;
    BattleSetup e = { pos.x, pos.y, pos.z, battle.Heroes[0] ? battle.Heroes[0]->id : -1,
        battle.Heroes[1] ? battle.Heroes[1]->id : -1, city, !battle.IsQuickCombat(),
        pos.is_valid() ? gpGame->get_cell(pos)->GroundSet : -1, siege };
    BattleSetupResult r = {0};
    if (emit(e, r) && e.visible)
        notice(r.notice);
}

bool chat(std::string& line, bool battle, bool repeatClick)
{
    if (!handles(onChatCommand) || gpGame->IsMultiplayer() || line.size() >= 256)
        return false;
    ChatCommand e = {0};
    ChatCommandResult r = {0};
    e.battle = battle;
    e.repeatClick = repeatClick;
    strcpy(e.input, line.c_str());
    e.x = e.y = e.z = e.object = e.subtype = -1;
    if (!battle && s_pointer.is_valid()) {
        const NewmapCell* cell = gpGame->get_cell(s_pointer);
        e.x = s_pointer.x;
        e.y = s_pointer.y;
        e.z = s_pointer.z;
        e.object = cell->type;
        e.subtype = cell->objectIndex;
    }
    hero* who = NULL;
    if (battle) {
        if (gpCombatManager && unsigned(gpCombatManager->currControl) < 2)
            who = gpCombatManager->Heroes[gpCombatManager->currControl];
    } else if (gpCurPlayer)
        who = gpGame->GetCurrHero();
    e.hero = who ? who->id : -1;
    for (int i = 0; i < 7; ++i) {
        e.units[i] = who ? who->heroArmy.armies[i] : -1;
        e.amounts[i] = who ? who->heroArmy.numTroops[i] : 0;
    }
    if (who) {
        strncpy(e.name, who->name, sizeof(who->name));
        e.level = who->Level;
        e.experience = who->experience;
        e.mana = who->mana;
        e.movement = who->currMobility;
        for (int j = 0; j < 4; ++j)
            e.primary[j] = who->GetPrimarySkill(j);
    }
    if (!emit(e, r) || !r.action)
        return false;
    if (r.action == 1) {
        notice(r.notice);
        line.erase();
        return true;
    }
    // Let the game apply the action and mark its normal cheat state.
    static const char* const codes[] = {
        "", "", "nwczion", "nwctrinity", "nwclotsofguns", "nwcneo",
        "nwcnebuchadnezzar", "nwcoracle", "nwcwhatisthematrix",
        "nwctheconstruct", "nwcthereisnospoon", "nwcagents", "nwcbluepill",
        "nwcredpill", "nwcfollowthewhiterabbit", "nwcignoranceisbliss",
        "nwcmorpheus", "gosolo"
    };
    if (unsigned(r.action) < sizeof(codes) / sizeof(*codes))
        line = codes[r.action];
    return false;
}

static bool panel(PanelInfo& e)
{
    PanelInfoResult r={0};
    if (!emit(e,r) || !r.message[0])
        return false;
    NormalDialog(r.message,NORMAL_DIALOG_POPUP);
    return true;
}

std::string dateHelp(const char* original)
{
    if (!handles(onPanelInfo))
        return original;
    SYSTEMTIME time;
    SYSTEM_POWER_STATUS power;
    GetLocalTime(&time);
    PanelInfo e={0};
    e.hour=time.wHour;
    e.minute=time.wMinute;
    e.second=time.wSecond;
    e.battery=GetSystemPowerStatus(&power) && power.BatteryLifePercent<=100 &&
              !(power.BatteryFlag&128) ? power.BatteryLifePercent : -1;
    PanelInfoResult r={0};
    if (!emit(e,r) || !r.message[0])
        return original;
    return std::string(original)+"\n\n"+r.message;
}

static bool mapCommand(int action,hero* active,const type_point& pos)
{
    if (!gpAdvManager || !gpCurPlayer || !gpCurPlayer->IsLocalHuman() ||
        gpGame->IsMultiplayer() || unsigned(pos.x)>=MAP_WIDTH ||
        unsigned(pos.y)>=MAP_HEIGHT || unsigned(pos.z)>=gpGame->GetNumMapLevels())
        return false;
    if (action==18) {
        if (!active || active->playerOwner!=giCurPlayer || !gpSearchArray)
            return false;
        type_point p=active->get_location();
        if (p.x==pos.x && p.y==pos.y && p.z==pos.z)
            return quickHeroScreen(active);
        gpAdvManager->SeedTo(pos);
        const pathCell* dest=gpSearchArray->get_cell(pos,false);
        PanelInfo e={1};
        strncpy(e.name,active->name,sizeof(e.name)-1);
        e.cost=dest && dest->visited ? dest->cost : -1;
        e.available=active->currMobility;
        return panel(e);
    }
    const NewmapCell* cell=gpAdvManager->GetCell(pos);
    if (!cell || cell->type!=HERO || !cell->is_trigger)
        return false;
    for (int i=0; i<gpCurPlayer->numHeroes; ++i) {
        THeroID id=gpCurPlayer->heroes[i];
        if (id<0 || id!=cell->extraInfo)
            continue;
        hero* target=gpGame->GetHero(id);
        if (!target || target==active || target->playerOwner!=giCurPlayer)
            return false;
        if (action==19) {
            gpAdvManager->SetHeroContext(id,0,false,true);
            return true;
        }
        // Keep the hero screen's loss and last-hero guards for map dismissal.
        if (target->obscures_town() || (!gpCurPlayer->numTowns && gpCurPlayer->numHeroes<=1) ||
            gpGame->sMapHeader.m_lossCondition.CheckForDefeatedHeroLoss(target))
            return false;
        std::string text=std::string("Dismiss ")+target->name+"?";
        NormalDialog(text.c_str(),NORMAL_DIALOG_YESNO);
        if (gpWindowManager->dialogReturn==DIALOG_RETURN_ACCEPT) {
            target->Deallocate(true,false);
            gpAdvManager->Reseed(0,0);
            gpAdvManager->UpdateRadar(true,true,false,false,false);
            gpAdvManager->advWindow->UpdateHeroLocators(-1,true,true);
            gpAdvManager->RedrawAdvScreen(true,true);
        }
        return true;
    }
    return false;
}

bool cancelWalk(const army& stack,int goal)
{
    if (!handles(onStackWalk) || goal!=stack.gridIndex)
        return false;
    StackWalk e={stack.armyType,stack.Is(creatureDoubleWide),stack.gridIndex,goal};
    StackWalkResult r={0};
    return emit(e,r) && r.cancel;
}

static bool surrenderPanel(combatManager& battle)
{
    int side=battle.currControl;
    if (unsigned(side)>=2 || unsigned(battle.iPlayer[side])>=kNumPlayers || !battle.Heroes[side])
        return false;
    PanelInfo e={2};
    e.available=gpGame->player[battle.iPlayer[side]].resources[GOLD];
    e.cost=battle.Heroes[1-side] ? battle.get_surrender_cost() : -1;
    return panel(e);
}

// Windows sends Alt combinations as system keys. Only claim shortcuts
// belonging to the current screen. In particular, keep the system menu
// on Alt+Space outside a local battle with group orders enabled.
bool altShortcut(unsigned key)
{
    if (!gpWindowManager || !gpWindowManager->lastActive || !handles(onScreenInput))
        return false;
    heroWindow* top = gpWindowManager->lastActive;
    if (gpAdvManager && top == gpAdvManager->advWindow)
        return gpCurPlayer && gpCurPlayer->IsLocalHuman() && gpAdvManager->advWindow->chatEdit &&
               !gpAdvManager->advWindow->chatEdit->focus && trainerShortcut(key);
    if (gpCombatManager && top == gpCombatManager->mainWindow &&
        (key == 'W' || key == 'D' || key == VK_SPACE) && handles(onGroupOrder)) {
        combatManager& battle = *gpCombatManager;
        return unsigned(battle.currControl) < 2 && battle.IsLocalHuman[battle.currControl] &&
               (!battle.mainWindow->m_chatEdit || !battle.mainWindow->m_chatEdit->focus);
    }
    return false;
}

bool screenInput(Screen screen, const message& msg, hero* selected, const type_point* pointer,bool* quickLoad)
{
    if (!handles(onScreenInput))
        return false;
    ScreenInput e = {0};
    ScreenInputResult r = {0};
    if (msg.id == MESSAGE_KEY_DOWN || msg.id == MESSAGE_KEY_UP) {
        e.down = msg.id == MESSAGE_KEY_DOWN;
        e.key = MapVirtualKeyA(msg.codeX & 255, 1) & 255;
        e.widget = -1;
    } else if (msg.id == MESSAGE_WIDGET && (msg.codeX == widget::WIDGET_SELECT ||
               msg.codeX == widget::WIDGET_RIGHT_SELECT || msg.codeX == widget::WIDGET_DESELECT)) {
        e.down = msg.codeX != widget::WIDGET_DESELECT;
        e.device = (msg.qualifier & MESSAGE_MODIFIER_RIGHT) || msg.codeX == widget::WIDGET_RIGHT_SELECT ? 2 : 1;
        e.widget = msg.codeY;
    } else
        return false;
    e.screen = screen;
    e.shift = (msg.qualifier & MESSAGE_MODIFIER_SHIFT_KEYS) != 0;
    e.ctrl = (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) != 0;
    e.alt = (msg.qualifier & MESSAGE_MODIFIER_ALT) != 0;
    e.x = msg.mouseX;
    e.y = msg.mouseY;
    e.hero = selected ? selected->id : -1;
    e.player = giCurPlayer;
    if (pointer)
        s_pointer = *pointer;
    e.scanner=trainingOption(Scanner);
    e.tool=currentTool();
    e.localSide=screen==BattleScreen && gpCombatManager && unsigned(gpCombatManager->currControl)<2 &&
        gpCombatManager->IsLocalHuman[gpCombatManager->currControl];
    e.actor=e.localSide ? selectedUnit(*gpCombatManager) : -1;
    e.cheatMode=read(CheatMode,0);
    e.enhancements=enhancements();
    e.heldA=screen==TownScreen && (GetKeyState('A')&0x8000)!=0;
    if (screen==BattleScreen && gpCombatManager && e.device==2 && (e.widget==0 || e.widget==1)) {
        combatManager& b=*gpCombatManager;
        int side=b.lastCellIndex-combatManager::LEFT_GENERAL_GRIDINDEX;
        if (unsigned(side)<2 && b.Heroes[side]) {
            e.general=side+1;
            e.friendly=b.IsLocalHuman[side]!=0;
        }
    }
    e.magicWeek=read(CurrentMagicWeek,0);
    if (screen==AdventureScreen && e.device==2 && e.widget==3 &&
        advancedClasses() && unsigned(giCurPlayer)<kNumPlayers) {
        for (int i=0; i<8; ++i) {
            int value=i==7 ? read(Mithril,giCurPlayer) : gpGame->player[giCurPlayer].resources[i];
            e.stockChanges[i]=value-read(PreviousStock,giCurPlayer*8+i);
        }
    }
    e.clicks=r.clicks=s_clicks;
    if (!emit(e, r))
        return false;
    s_clicks=r.clicks;
    if (r.action==17 && screen==AdventureScreen && quickLoad && !gpGame->IsMultiplayer() &&
        gpCurPlayer && gpCurPlayer->IsLocalHuman()) {
        *quickLoad=true;
        return true;
    }
    if (r.action>=18 && r.action<=20 && screen==AdventureScreen && pointer && e.down)
        return mapCommand(r.action,selected,*pointer);
    if (r.action==21 && screen==HeroScreen && selected && selected->playerOwner==giCurPlayer &&
        e.widget>=68 && e.widget<=74 && heroWin && !heroWin->m_tavernPreview &&
        bannerSlot(selected,e.widget-68,true)) {
        heroWin->SetupHeroView();
        heroWin->DrawWindow(true,0,32767);
        return true;
    }
    if (r.action==22 && e.general>0)
        return quickHeroScreen(gpCombatManager->Heroes[e.general-1]);
    if (r.action==23 && e.localSide)
        return surrenderPanel(*gpCombatManager);
    if (screen==TownScreen && (r.action==15 || r.action==16))
        return townControl(e.widget,r.action==15);
    if (screen==AdventureScreen && r.action==14)
        return enhancementMenu();
    if (e.localSide && (r.action==12 || r.action==13))
        return orderAll(*gpCombatManager,r.action==12);
    if (screen==AdventureScreen && r.action==11 && pointer)
        return portalTour(*pointer);
    if (screen==AdventureScreen && r.action==10)
        return difficultyMenu();
    if (screen==HeroScreen && r.action==9)
        return careerInfo(selected,r.selection);
    if (e.localSide && r.action>=6 && r.action<=8)
        return switchMode(*gpCombatManager,r.action-5);
    notice(r.notice);
    if ((r.action==4 || r.action==5) && gpCurPlayer && (e.localSide || gpCurPlayer->IsLocalHuman()) &&
        !gpGame->IsMultiplayer() && edit(r.action==5,selected,pointer,r.entry,r.selection)) {
        if (screen==AdventureScreen && gpAdvManager) {
            gpAdvManager->ForceNewHover();
            gpAdvManager->RedrawAdvScreen(true,true);
        }
        return true;
    }
    if (screen == AdventureScreen && gpCurPlayer && gpCurPlayer->IsLocalHuman()) {
        if (r.action == 1 || r.action == 2)
            return saveGame(r.action == 1 ? ShortcutS : ShortcutF5);
        if (r.action == 3 && e.device && e.down && pointer && pointer->is_valid()) {
            std::string line;
            return chat(line, false, true);
        }
    }
    return r.consume != 0;
}
}
