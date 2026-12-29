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
#include "advmgr.h"
#include "cmbtmgr.h"
#include "townmgr.h"
#include "recruit.h"
#include "exec.h"
#include "misc.h"
#include "resourcemanager.h"
#include "expansion.h"
#include "textresource.h"
#include "era.h"
#include "era_language.h"
#include "era_enhancement.h"
#include "era_career.h"
#include "era_classes.h"
#include "era_demolition.h"
#include "era_wog_text.h"
#include "era_visits.h"
#include "era_dialog.h"
#include "era_forest.h"
#include "era_frame.h"
#include "era_options.h"
#include "singleselectionpopups.h"
#include "textwdgt.h"
#include "era_town_menu.h"
#include "era_repairs.h"
#include "era_trainer.h"
#include "bridge.h"
#include "state.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <string>

// WoG's option 4, "Players can demolish towns" (casdem.cpp): the right mouse
// button on a building of the own town. A hero must visit it.
//
//     whole --> cracked --> damaged --> wrecked     one step for each building,
//       ^          |           |           |        until somebody builds
//       +----------+-----------+-----------+
//       |                                  | last building
//       |      ghosts gone or hired        v
//       +------------------------------ haunted house, nobody's town
namespace Era {
namespace {
enum { GhostDays=6, GhostCount=5, Buildings=44, TownRows=45 };
// What the game keeps of a town. Destroyed and Player belong to the last building.
enum Ruin { State, Date, Count, Destroyed, Player, Ghosts, RUIN_FIELDS=8 };
enum { Haunted=-1, Whole=0, Wrecked=3 };

int ruin(const town& city,Ruin what) { return read(TownRuin,city.id*RUIN_FIELDS+what); }
void ruin(const town& city,Ruin what,int value) { store(TownRuin,city.id*RUIN_FIELDS+what,value); }

TSpreadsheetResource* sheet(TSpreadsheetResource*& kept,const char* name)
{
    if (!kept) {
        kept=ResourceManager::ExpansionSheet(name);
        if (!kept)
            report((std::string("Demolition of towns: the table ")+name+" is missing").c_str());
    }
    return kept;
}

const char* entry(TSpreadsheetResource* table,int row,int column)
{
    return table && row<table->GetNumberOfRows() && column<table->GetNumberOfColumns(row)
        ? table->GetRow(row)[column] : "";
}

const char* messageRow(int row)
{
    static TSpreadsheetResource* table;
    return entry(sheet(table,"zmess00.txt"),row,0);
}

}

const char* wogText(Wog::Message message) { return messageRow(message); }

namespace Wog {
const char* emissarySkill(int kind) { return messageRow(55 + kind); }

// FillCurseStruct (0x754F71) skips ten rows after curse 40.
const char* curseName(int kind) { return messageRow(kind + (kind > 40 ? 90 : 80)); }

const char* powerStoneName(int subtype) { return messageRow(PyramidName + subtype); }

// Each block holds four notices followed by the corresponding right-click hints.
const char* powerStoneNotice(int stone, bool dead) { return messageRow((dead ? 206 : 214) + stone); }
const char* powerStoneHint(int stone, bool dead) { return messageRow((dead ? 210 : 218) + stone); }

// ZMESS00.TXT selects the matching block of SpDescr.txt (0x703F43-0x703F9A).
bool russianSpellDescriptions() { return messageRow(0)[0] == 'R'; }
}

namespace {
// The columns of a building: six resources that are left over, then these.
enum { CostColumn=9, NeededColumn, ExperienceColumn, ArmyColumn };
const char* building(int townType,int code,int column)
{
    static TSpreadsheetResource* table;
    return entry(sheet(table,"ztbuild.txt"),townType*TownRows+code+2,column);
}

int demand(int townType,int code,int column)
{
    return atoi(building(townType,code,column));
}

int common(int row,int column)
{
    static TSpreadsheetResource* table;
    return atoi(entry(sheet(table,"ztcommn.txt"),row,column));
}

int leaveCost(int dwelling)
{
    static TSpreadsheetResource* table;
    return atoi(entry(sheet(table,"ztbatle.txt"),dwelling+2,5));
}

void say(const char* line) { NormalDialog(line,NORMAL_DIALOG_DEFAULT); }

int show(const char* line,int type,int first,int number,int second=const_no_resource,int amount=0)
{
    NormalDialog(line,type,DIALOG_CENTER,DIALOG_CENTER,first,number,second,amount,
                 NORMAL_DIALOG_NO_SPECIAL,0);
    return gpWindowManager->dialogReturn;
}

bool s_asking;

bool agreed(const char* line,int first,int number,int second=const_no_resource,int amount=0)
{
    s_asking=true;
    const int answer=show(line,NORMAL_DIALOG_YESNO,first,number,second,amount);
    s_asking=false;
    return answer==DIALOG_RETURN_ACCEPT;
}

i32& gold() { return gpGame->player[giCurPlayer].resources[GOLD]; }

// Asks for the price. A refusal and an empty purse are the same.
bool paid(int price)
{
    if (gold()<price) {
        show(wogText(Wog::NotEnoughGold),NORMAL_DIALOG_DEFAULT,GOLD,price);
        return false;
    }
    if (!agreed(wogText(Wog::ConfirmPayment),GOLD,price))
        return false;
    gold()-=price;
    return true;
}

// The buildings that towns of every kind may have, and those of each kind.
void adaptTown(town& city,int townType)
{
    static const unsigned kinds[kNumTownTypes]={
        0xC46FFBEF,0xC76FFBBF,0xC4EFFBBF,0xC7EDFBBF,0xC46FFBFF,0xC4EFFBBF,0xC4EFFBA7,0xC46FFBE7,0xC42FFBFF};
    const __int64 high=__int64(0xFFF)<<32;
    city.permit(high|0xC403FBFF,0x03EC0040);
    city.permit(high|kinds[townType],0);
}

void changeKind(town& city,int townType)
{
    city.townType=static_cast<signed char>(townType);
    gpGame->get_cell(city.get_location())->objectIndex=static_cast<short>(townType);
}

// The level of the dwelling whose creatures live in a building, or 0. Hordes
// depend on the town. 8 to 14 are the upgraded ones.
int dwellers(int townType,int code)
{
    static const int horde[4][kNumTownTypes]={
        {3,2,2,1,1,1,1,1,1},{10,9,9,8,8,8,8,8,8},{0,5,0,3,0,0,0,0,0},{0,12,0,10,0,0,0,0,0}};
    if (code==HORDE_ID || code==HORDE_UPG_ID)
        return horde[code-HORDE_ID][townType];
    if (code==HORDE_2_ID || code==HORDE_2_UPG_ID)
        return horde[2+code-HORDE_2_ID][townType];
    return code>=DWELLING_0_ID ? code-DWELLING_0_ID+1 : 0;
}

// What stands again when an upgrade falls. Dwellings leave nothing.
int remains(int code)
{
    if (code>MAGE_GUILD_ID && code<=MAGE_GUILD5_ID)
        return code-1;
    if (code==CASTLE_CITADEL_ID || code==CASTLE_CASTLE_ID)
        return code-1;
    if (code>HALL_VILLAGE_ID && code<=HALL_CAPITOL_ID)
        return code-1;
    return -1;
}

bool s_homeFight;
struct HomeFight {
    HomeFight() { s_homeFight=true; }
    ~HomeFight() { s_homeFight=false; }
};

bool drivenOut(town& city,hero* who,TCreatureType kind,int count)
{
    HomeFight here;
    const type_point point=city.get_location();
    int left=count;
    return gpAdvManager->CombatMonsterEvent(who,kind,&left,gpGame->get_cell(point),point,
                                            eCreatureNone,0,0,eCreatureNone,0,0)==COMBAT_WINNER_LEFT;
}

// The inhabitants take money or a battle. True when nobody is left.
bool emptied(town& city,hero* who,int level)
{
    if (!level)
        return true;
    short& inside=city.population[level-1];
    if (!inside)
        return true;
    const int count=inside;
    const TCreatureType kind=gDwellingType[city.townType][level-1];
    const int price=count*leaveCost(level-1), picture=MAKELONG(kind,count);
    if (gold()<price)
        show(wogText(Wog::NotEnoughGold),NORMAL_DIALOG_DEFAULT,GOLD,price,RES_MONSTER,picture);
    else if (agreed(wogText(Wog::PayInhabitants),GOLD,price,RES_MONSTER,picture)) {
        gold()-=price;
        inside=0;
        return true;
    }
    if (!agreed(wogText(Wog::FightInhabitants),RES_MONSTER,picture))
        return false;
    const int lost=trainingOption(Builder) ? 0 : common(3,1);
    if (who->currMobility<lost) {
        say(wogText(Wog::NotEnoughMovement));
        return false;
    }
    who->currMobility=max(0,who->currMobility-lost);
    if (!drivenOut(city,who,kind,count)) {
        if (city.occupyingHero < 0 && gpTownManager && gpTownManager->currTown == &city) {
            gpTownManager->RebuildStrips();
            refreshTown();
        }
        say(wogText(Wog::InhabitantsWon));
        return false;
    }
    inside=0;
    return true;
}

// SetBonRes pays each salvage row once and shows the credited amounts
// two at a time, including the four rare resources in the top dwelling.
void leftOver(int townType,int code)
{
    i32* own=gpGame->player[giCurPlayer].resources;
    int waiting=-1, amount=0;
    bool more=false;
    for (int i=0; i<GOLD; ++i) {
        const int found=atoi(building(townType,code,i+1));
        if (found<=0 || own[i]>=INT_MAX)
            continue;
        const int credit=own[i]>INT_MAX-found ? INT_MAX-own[i] : found;
        own[i]+=credit;
        if (waiting<0) {
            waiting=i;
            amount=credit;
        } else {
            show(wogText(more ? Wog::MoreSalvage : Wog::Salvage),NORMAL_DIALOG_DEFAULT,waiting,amount,i,credit);
            more=true;
            waiting=-1;
        }
    }
    if (waiting>=0)
        show(wogText(more ? Wog::MoreSalvage : Wog::Salvage),NORMAL_DIALOG_DEFAULT,waiting,amount);
}

// The Grail goes into the hero's backpack.
//     1 carried away, 0 the hero wants to destroy it, -1 nothing happens
int dismantle(hero* who,int extra)
{
    const int price=common(4,1);
    if (!agreed(wogText(Wog::RecoverGrail),GOLD,price,RES_ARTIFACT,eArtifactHolyGrail))
        return 0;
    int place=0;
    while (place<HERO_BACKPACK_CAPACITY && who->get_backpack(place).type!=eArtifactNone)
        ++place;
    if (place==HERO_BACKPACK_CAPACITY) {
        say(wogText(Wog::BackpackFull));
        return -1;
    }
    if (!paid(price+extra))
        return -1;
    who->add_to_backpack(type_artifact(eArtifactHolyGrail));
    return 1;
}

int s_look;             // the state of the town that gets a new picture
bool s_demolishing;

struct Demolishing {
    Demolishing() { s_demolishing=true; }
    ~Demolishing() { s_demolishing=false; }
};

// The left mouse button on the haunted house: ghosts for the visiting hero.
void hireGhosts(town& city,hero* who)
{
    const int count=ruin(city,Ghosts);
    if (!count) {
        say(wogText(Wog::NoGhosts));
        return;
    }
    if (gpGame->get_current_turn()-ruin(city,Destroyed)<GhostDays) {
        say(wogText(Wog::GhostsNotReady));
        return;
    }
    short left=static_cast<short>(count);
    recruitUnit* window=new recruitUnit(&who->heroArmy,false,eCreatureGhost,&left,eCreatureNone,NULL,
                                        eCreatureNone,NULL,eCreatureNone,NULL);
    if (!window)
        MemError();
    gpExec->DoDialog(window);
    delete window;
    if (left!=count) {
        city.clearBuildings();
        gpTownManager->BuildObj(BLACKSMITH_ID);
    }
    ruin(city,Ghosts,left);
}

// Any kind of town for Jeddite ("wog native dialogs.era", _Dlg_ChooseCastleReBuild).
// The .def has two pictures for each town, the first with a fort.
//
//   +-----------------------+
//   |         title         |
//   |  [0] [1] [2] [3] [4]  |   64 pixels a town, the marked one has a
//   |    [5] [6] [7] [8]    |   yellow frame
//   |     [ OK ] [Cancel]   |
//   +-----------------------+
class RebuildWindow : public FrameWindow {
    enum { Town = 10, Mark = 20, Rim = 30, FirstRow = 5, Step = 64 };
    int m_kind;

public:
    RebuildWindow() : FrameWindow(-1,-1,356,312), m_kind(-1)
    {
        frame(gpGame->GetLocalPlayerGamePos(),false);
        append(new textWidget(20,20,316,60,dialogText(21, "Choose a type of a Castle to be built"),dialogFont(BigFont),font::HEADING,
                              NO_WIDGET_ID,font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
        for (int i=0; i<kNumTownTypes; ++i) {
            const int x=i<FirstRow ? 17+i*Step : 49+(i-FirstRow)*Step, y=i<FirstRow ? 87 : 162;
            outline(x+1,y+1,62,68,Rim+i,dark());
            outline(x,y,64,70,Mark+i,yellow());
            GetWidget(Mark+i)->set_visible(false);
            append(new iconWidget(x+3,y+3,58,64,Town+i,"itpt.def",i*2));
        }
        okay(108,height-54,DIALOG_RETURN_OK,"iOkay.def",KEYCODE_ENTER);
        okay(184,height-54,DIALOG_RETURN_CANCEL,"iCancel.def",KEYCODE_ESCAPE);
        GetWidget(DIALOG_RETURN_OK)->enable(false);
    }

    virtual int handle_message(message& msg)
    {
        if (msg.id != MESSAGE_WIDGET)
            return MESSAGE_DISPATCH_CONSUME;
        const int kind=msg.codeY-Town;
        if (msg.codeX == widget::WIDGET_DESELECT &&
            (msg.codeY == DIALOG_RETURN_OK || msg.codeY == DIALOG_RETURN_CANCEL))
            return finish(msg,msg.codeY);
        if (unsigned(kind) >= kNumTownTypes)
            return MESSAGE_DISPATCH_CONSUME;
        if (msg.codeX == widget::WIDGET_SELECT) {
            if (m_kind >= 0)
                GetWidget(Mark+m_kind)->set_visible(false);
            m_kind=kind;
            GetWidget(Mark+kind)->set_visible(true);
            GetWidget(DIALOG_RETURN_OK)->enable(true);
            DrawWindow(true);
        } else if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
            CTownDlg popup(true);
            popup.CreateWin(ResourceManager::GetSprite("itpa.def"),kind*2+2,TTownType(kind));
            popup.DoModal(false);
        }
        return MESSAGE_DISPATCH_CONSUME;
    }

    // The kind of town, or -1.
    int choose()
    {
        show();
        return gpWindowManager->dialogReturn == DIALOG_RETURN_OK ? m_kind : -1;
    }
};

// Another faction may move into the ruin with its hero. The ruin stays when Jeddite
// takes none: -1.
// A choice of faction is only a proposal until the visitor qualifies and pays.
int newKind(const town& city,const hero* who)
{
    const THeroSpecificAbility& talent=akHeroSpecificAbilities[who->id];
    int kind=city.townType;
    if (talent.m_type==eHeroAbilityWoG && talent.m_subject==eWoGTowns) {
        kind=RebuildWindow().choose();
        if (kind<0)
            return kind;
    } else if (who->hero_class/2!=kind) {
        const int own=who->hero_class/2;
        if (show(wogText(Wog::ChooseFaction),NORMAL_DIALOG_CHOOSE,RES_BUILDING_TT_0+kind,HALL_VILLAGE_ID,
                 RES_BUILDING_TT_0+own,HALL_VILLAGE_ID)!=DIALOG_RETURN_CHOICE_1)
            kind=own;
    }
    return kind;
}

// CastleCheckDemolition. False leaves the click to the game.
bool demolish(town& city,int code,const char* info)
{
    const int today=gpGame->get_current_turn(), type=city.townType;
    hero* who=city.occupyingHero>=0 ? gpGame->GetHero(city.occupyingHero) : NULL;
    const bool restore=code==BLACKSMITH_ID && !hasHall(city);
    int kind=type;
    std::string question;
    if (restore) {
        if (ruin(city,Ghosts)) {
            if (today-ruin(city,Destroyed)>=GhostDays)
                show(wogText(Wog::RemoveGhosts),NORMAL_DIALOG_DEFAULT,RES_MONSTER,eCreatureGhost);
            else
                say(wogText(Wog::GhostsNotReady));
            return true;
        }
        if (!agreed(wogText(Wog::RestoreHall),RES_BUILDING_TT_0+type,HALL_VILLAGE_ID))
            return true;
        if (who)
            kind=newKind(city,who);
        if (kind<0)
            return true;
        question=wogText(Wog::ConfirmRestoration);
    } else {
        if (code == HALL_VILLAGE_ID && city.garrisonHero >= 0) {
            const char* message = findModText("wog.demolition.garrison");
            say(message ? message : "Move the garrison hero out before demolishing the Village Hall.");
            return true;
        }
        const char* needed=building(type,code,NeededColumn);
        if (strlen(needed)<Buildings)
            return false;
        for (int i=0; i<Buildings; ++i)
            if (needed[i]=='1' && city.HasBuilding(i,false))
                return false;
        question=info;
        question+=wogText(Wog::DemolitionWarning);
        question+=wogText(Wog::ConfirmDemolition);
    }
    if (!agreed(question.c_str(),RES_BUILDING_TT_0+type,code))
        return true;

    if (!who) {
        say(wogText(Wog::VisitorRequired));
        return true;
    }
    const int before=ruin(city,Date)==today ? ruin(city,Count) : 0;
    if (!trainingOption(Builder) && before>=common(1,1)) {
        say(wogText(Wog::DailyDemolitionLimit));
        return true;
    }
    if (who->experience<demand(type,code,ExperienceColumn)) {
        say(wogText(Wog::HeroTooInexperienced));
        return true;
    }
    __int64 health=0;
    for (int i=0; i<armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        if (who->heroArmy.armies[i]!=eCreatureNone)
            health+=__int64(akCreatureTypeTraits[who->heroArmy.armies[i]].hitPoints)*who->heroArmy.numTroops[i];
    if (health<demand(type,code,ArmyColumn)) {
        say(wogText(Wog::ArmyTooWeak));
        return true;
    }

    const int next=common(2,before+1);
    int price=next+atoi(building(type,code,CostColumn));
    const int grail=code==HOLY_GRAIL_ID ? dismantle(who,next) : 0;
    if (grail<0)
        return true;
    if (grail)
        price=0;
    if (!emptied(city,who,dwellers(type,code)))
        return true;
    if (price && !paid(price))
        return true;

    city.demolish(type_building_id(code));
    if (remains(code)>=0)
        city.mark(type_building_id(remains(code)));
    if (code<=MAGE_GUILD5_ID) {
        city.mageLevel=static_cast<signed char>(code);
        for (int level=code; level<MAGE_GUILD_LEVELS; ++level)
            city.maxTownSpellAvailable[level]=0;
    }
    // The game builds the hall of this town once more, which shows the town
    // and takes the building of the day.
    int hall=0;
    for (int j=HALL_CAPITOL_ID; j>=HALL_VILLAGE_ID; --j) {
        if (city.HasBuilding(j,false))
            hall=j;
        city.demolish(type_building_id(j));
    }
    if (restore) {
        ruin(city,Ghosts,0);
        ruin(city,State,Whole);
        city.clearBuildings();
        if (kind!=type)
            adaptTown(city,kind);
        changeKind(city,kind);
        hall=HALL_VILLAGE_ID;
    } else {
        if (hall)
            ruin(city,State,min(int(Wrecked),max(0,ruin(city,State))+1));
        else {
            ruin(city,State,Haunted);
            ruin(city,Destroyed,today);
            ruin(city,Ghosts,GhostCount);
            ruin(city,Player,giCurPlayer);
        }
        ruin(city,Date,today);
        ruin(city,Count,before+1);
    }
    if (!hall) {
        hall=BLACKSMITH_ID;
        city.clearBuildings();
    }
    {
        Demolishing now;
        if (gpTownManager && gpTownManager->currTown == &city && gpTownManager->townWindow)
            gpTownManager->BuildObj(hall);
        else
            city.BuildBuilding(hall, true, true);
    }
    if (!grail)
        leftOver(type,code);
    return true;
}

bool closedFor(const town& city,int player,const hero* visitor = NULL,bool notify = false)
{
    if (ruin(city,State)!=Haunted)
        return false;
    AdventureQuery e = {{{0}}};
    const type_point p = city.get_location();
    Adventure& site = e.offer.visit;
    site.object = TOWN;
    site.subtype = city.townType;
    site.x = p.x;
    site.y = p.y;
    site.z = p.z;
    e.access.haunted = true;
    e.access.owner = city.playerOwner;
    e.access.garrison = city.garrisonHero >= 0;
    e.access.destroyed = ruin(city,Destroyed);
    e.access.destroyer = ruin(city,Player);
    e.access.duration = GhostDays;
    return adventureBlocked(e,player,visitor,notify,Wog::RuinBlocked);
}
}

bool hasHall(const town& city)
{
    for (int i=HALL_VILLAGE_ID; i<=HALL_CAPITOL_ID; ++i)
        if (city.HasBuilding(i,false))
            return true;
    return false;
}

bool demolition() { return plugins() && engine().demolition; }

// The picture comes with GEM.
const char* yesButton() { return s_asking && archRepairs() ? "iDemo.def" : "iOkay.def"; }
bool homeFight() { return s_homeFight; }

// CastleSkipDemolition
void townRepaired(town& city)
{
    if (!plugins())
        return;
    ruin(city,State,Whole);
    ruin(city,Ghosts,0);
}

// A workshop can release a handled click to the native demolition
// question after the visitor and current town have been checked again.
bool townClick(town& city,int code,bool right,const char* info)
{
    bool resume=false;
    if (right && buildingCommand(city,code,&resume) && !resume)
        return true;
    if (!demolition() || unsigned(code)>=Buildings || !gpGame->IsLocalHuman(giCurPlayer) ||
        city.playerOwner!=giCurPlayer || unsigned(city.townType)>=kNumTownTypes)
        return false;
    // CastleCheckDemolition returns directly at 0x5D4617. A refusal
    // leaves the panorama on the same frame. Changes already redraw
    // the town through BuildObj (0x5D6E80), including hired ghosts.
    if (right)
        return demolish(city,code,info);
    if (code!=BLACKSMITH_ID || ruin(city,State)!=Haunted || city.occupyingHero<0)
        return false;
    hireGhosts(city,gpGame->GetHero(city.occupyingHero));
    return true;
}

bool needsRestoration(const town& city)
{
    return plugins() && ruin(city,State)==Haunted && !hasHall(city);
}

// AIStartBuilding, casdem.cpp 1328. Commit only after the town has
// paid for the hall, before BuildBuilding draws the new village.
void restoreRuin(town& city)
{
    if (!plugins())
        return;
    if (!needsRestoration(city)) {
        if (ruin(city,State)>0)
            ruin(city,State,Whole);
        return;
    }
    const int id=city.occupyingHero>=0 ? city.occupyingHero : city.garrisonHero;
    hero* who=unsigned(id)<kNumHeroes ? gpGame->GetHero(THeroID(id)) : NULL;
    const int ghosts=ruin(city,Ghosts);
    if (who && ghosts)
        for (int i=0; i<armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
            if (who->heroArmy.armies[i]==eCreatureNone) {
                who->heroArmy.armies[i]=eCreatureGhost;
                who->heroArmy.numTroops[i]=ghosts;
                break;
            }
    townRepaired(city);
    if (who && unsigned(who->hero_class)<2*kNumTownTypes && who->hero_class/2!=city.townType) {
        city.demolish(BLACKSMITH_ID);
        changeKind(city,who->hero_class/2);
        adaptTown(city,city.townType);
    }
}

const char* ruinPicture(int townType)
{
    static const char* const names[4][kNumTownTypes]={
        {"AVCcast1.def","AVCramp1.def","AVCtowr1.def","AVCinfr1.def","AVCnecr1.def","AVCdung1.def",
         "AVCstrn1.def","AVCfort1.def","AVCconf1.def"},
        {"AVCcast2.def","AVCramp2.def","AVCtowr2.def","AVCinfr2.def","AVCnecr2.def","AVCdung2.def",
         "AVCstrn2.def","AVCfort2.def","AVCconf2.def"},
        {"AVCcast3.def","AVCramp3.def","AVCtowr3.def","AVCinfr3.def","AVCnecr3.def","AVCdung3.def",
         "AVCstrn3.def","AVCfort3.def","AVCconf3.def"},
        {"AVCcast4.def","AVCramp4.def","AVCtowr4.def","AVCinfr4.def","AVCnecr4.def","AVCdung4.def",
         "AVCstrn4.def","AVCfort4.def","AVCconf4.def"}};
    if (!s_look || unsigned(townType)>=kNumTownTypes)
        return NULL;
    const char* name=names[s_look<0 ? 3 : min(s_look,3)-1][townType];
    if (ResourceManager::PointToSpriteResource(name))
        return name;
    report((std::string("Demolition of towns: the picture ")+name+" is missing").c_str());
    return NULL;
}

// After every building the town gets the picture of its state. The plugin "game
// bug fixes extended" shows the ruin after a demolition without a fort.
// A successful restoration has already marked the town whole, even
// while the demolition dialog is still winding down.
bool showTown(town& city)
{
    if (!plugins())
        return false;
    NewmapCell* cell=gpGame->get_cell(city.get_location());
    if (unsigned(cell->objectIndex)>=kNumTownTypes)
        return false;
    const int state=ruin(city,State);
    s_look=s_demolishing && state!=Whole && !city.HasBuilding(CASTLE_FORT_ID,true) ? Haunted : state;
    gpGame->ConvertObject(cell);
    s_look=0;
    return true;
}

// A saved ruin can still contain a garrison hero. Use the same constraints
// as MoveHeroFromGarrison. If its visitor stands in the exit, or the roster
// is full, the owner keeps the town until the hero can move to the map.
static bool evacuate(town& city)
{
    if (city.garrisonHero < 0)
        return true;
    if (city.occupyingHero >= 0 || gpGame->player[city.playerOwner].numHeroes >= maxHeroes() ||
        (!unarmedSpeed() && !city.get_army().HasCreatures()))
        return false;
    city.remove_garrison_hero();
    return city.garrisonHero < 0;
}

// CastleExit
void leaveTowns()
{
    if (!plugins())
        return;
    bool told=false;
    for (int i=0; i<gpGame->townPool.size(); ++i) {
        town& city=gpGame->townPool[i];
        if (city.playerOwner!=giCurPlayer || ruin(city,State)!=Haunted)
            continue;
        if (!evacuate(city))
            continue;
        const bool open=gpGame->get_current_turn()-ruin(city,Destroyed)>=GhostDays;
        if (!told)
            say(wogText(open ? Wog::RuinOpen : Wog::RuinClosed));
        told=true;
        city.Deallocate();
        if (!open)
            gpGame->get_cell(city.get_location())->IsBlocked=1;
    }
}

// DaylyCastle, in the turn of every player.
void ruinMorning(int player)
{
    if (!plugins())
        return;
    for (int i=0; i<gpGame->townPool.size(); ++i) {
        town& city=gpGame->townPool[i];
        if (ruin(city,State)!=Haunted)
            continue;
        setFire(city.get_location());
        if (city.playerOwner>=0 && evacuate(city))
            city.Deallocate();
        gpGame->get_cell(city.get_location())->IsBlocked=closedFor(city,player);
    }
}

bool ruinClosed(const NewmapCell& cell)
{
    return plugins() && cell.type==TOWN && cell.is_trigger && cell.extraInfo<gpGame->townPool.size() &&
        closedFor(gpGame->townPool[cell.extraInfo],giCurPlayer);
}

// Enter2Castle
bool refusedByRuin(const hero* who,const type_point& point,bool human)
{
    if (!plugins())
        return false;
    const int id=gpGame->GetTownId(point.x,point.y,point.z);
    return unsigned(id) < gpGame->townPool.size() &&
        closedFor(gpGame->townPool[id],who->playerOwner,who,human);
}
}
