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
#include "era_difficulty.h"
#include "ai_profile.h"
#include "kbwin.h"
#include "era_start_options.h"
#include "era_window.h"
#include "era_neutral.h"
#include "era_mixed.h"
#include "era_setup.h"
#include "remote.h"
#include "advmgr.h"
#include "philai.h"
#include "era_ranks.h"
#include "spelldefs.h"
#include "era_creatures.h"
#include "era_sites.h"
#include "era_skills.h"
#include "era_repairs.h"
#include "creature_bank.h"
#include "resourcemanager.h"
#include "bridge.h"
#include "state.h"

#include <limits.h>
#include <string.h>

namespace Era {

// Zero denotes an unset option. The map stores its choices and delivery dates.
enum Choice { ChosenAI, ChosenGuards, RedoDay, PaidDay, ChosenNeutrals=11, DoubledStart=13,
              LastDay, ChosenReward, QuietBattle, NoticeDay, PendingAI };

void challenge(Challenge& options)
{
    options.day=max(1,int(gpGame->get_current_turn()));
    const int pending=read(ChallengeChoice,PendingAI);
    options.ai=pending && options.day>read(ChallengeChoice,RedoDay) ?
               pending-1 : read(ChallengeChoice,ChosenAI)-1;
    options.guards=read(ChallengeChoice,ChosenGuards)-1;
    options.neutrals=read(ChallengeChoice,ChosenNeutrals)-1;
    options.reward=read(ChallengeChoice,ChosenReward)-1;
    options.doubled=read(ChallengeChoice,DoubledStart)!=0;
}

// ---------------------------------------------------------------- the options

static void noteOptions()
{
    if (!handles(onDifficultyMenu))
        return;
    DifficultyMenu e={{0}};
    challenge(e.options);
    e.note=true;
    DifficultyMenuResult r={{0}};
    if (emit(e,r))
        chatMan.AddChat("%s",r.text);
}

static int editAid(int current, bool opening)
{
    const char* rows[6];
    int i;
    for (i=0;i<6;++i)
        rows[i]=Rivals::allowance(i).name;
    const int tier=askRadio("Computer aid for this map",rows,6,Rivals::level(current));
    if (tier<0) return current;
    if (!tier) return Rivals::schedule(0,0,1,0);
    const int choices[]={Rivals::Recovery,Rivals::Lessons,Rivals::RestrictDoor,Rivals::Opening};
    Box box;
    beginBox(box,BoxCheck,"Computer aid options");
    strcpy(box.rows[0],"Return half of surviving stacks' losses after an attack");
    strcpy(box.rows[1],"Provide a spell book and four basic spells");
    strcpy(box.rows[2],"Replace Dimension Door with Fly");
    strcpy(box.rows[3],"Give starting troops and stock the first three dwellings");
    box.count=opening ? 4 : 3;
    for (i=0;i<box.count;++i)
        box.marks[i]=(current&choices[i])!=0;
    BoxResult result;
    showBox(box,result);
    int flags=0;
    for (i=0;i<box.count;++i)
        if (result.marks[i]) flags|=choices[i];
    int days[2]={Rivals::payday(current),Rivals::rise(current)};
    if (!opening && days[1]<=gpGame->get_current_turn())
        days[1]=0;
    if (!enterRates("When should daily aid start and when should it rise one level? Use map days from 1 to 999. Enter 0 for no rise.",
                    "Start day   Rise day",days,2,999) ||
        !days[0] || (days[1] && (days[1]<days[0] || (!opening && days[1]<=gpGame->get_current_turn())))) {
        NormalDialog("Aid unchanged. Choose a start day and an optional rise on or after it.", NORMAL_DIALOG_DEFAULT);
        return current;
    }
    return Rivals::schedule(tier,flags,days[0],days[1]);
}

void startOptions()
{
    if (!handles(onDifficultyMenu))
        return;
    int plan=Rivals::schedule(1+max(0,min(4,int(gpGame->sSetup.difficulty))),
                              Rivals::Recovery|Rivals::Opening|Rivals::Lessons,1,0);
    for (int player=0;!gbRemoteOn && player<kNumPlayers;++player)
        if (gpGame->IsLocalHuman(player)) {
            plan=editAid(plan,true);
            break;
        }
    store(ChallengeChoice,ChosenAI,plan+1);
    noteOptions();
}

bool difficultyMenu()
{
    if (gbRemoteOn || unsigned(giCurPlayer)>=kNumPlayers || !gpGame->IsLocalHuman(giCurPlayer))
        return false;
    if (handles(onTrainingMenu)) {
        int choice=1;
        if (handles(onDifficultyMenu)) {
            const char* rows[]={"Computer aid","Troop training","Keep settings"};
            choice=askRadio("Map settings",rows,3,0);
        }
        if (choice==1)
            chooseTrainingRates();
        if (choice!=0)
            return true;
    }
    if (!handles(onDifficultyMenu))
        return false;
    DifficultyMenu e={{0}};
    challenge(e.options);
    // The options are closed on the first day as well.
    e.locked=e.options.day==1 || read(ChallengeChoice,RedoDay)==e.options.day;
    DifficultyMenuResult r={{0}};
    if (!emit(e,r))
        return true;
    NormalDialog(r.text,e.locked ? NORMAL_DIALOG_DEFAULT : NORMAL_DIALOG_YESNO);
    if (e.locked || gpWindowManager->dialogReturn!=DIALOG_RETURN_ACCEPT)
        return true;
    // Never switch the active rate halfway through the player order.
    store(ChallengeChoice,RedoDay,e.options.day);
    store(ChallengeChoice,PendingAI,editAid(e.options.ai,false)+1);
    return true;
}

// ----------------------------------------------------------- computer players

// The effect of Dimension Door is gone while a computer player moves.
static void closeDoors(bool closed)
{
    static int s_effect[4];
    static bool s_closed;
    if (closed==s_closed)
        return;
    int* effect=const_cast<TSpellTraits&>(akSpellTraits[eSpellDimensionWalk]).m_mastery_bonus;
    for (int i=0;i<4;++i) {
        if (closed)
            s_effect[i]=effect[i];
        effect[i]=closed ? 0 : s_effect[i];
    }
    s_closed=closed;
}

void restoreDimensionDoor()
{
    closeDoors(false);
}

// The map already owns every choice. Only the temporary spell effect
// depends on which player's turn was saved.
void loadOptions()
{
    if (!handles(onDifficultyMenu))
        return;
    Challenge current={0};
    challenge(current);
    closeDoors(current.ai>=0 && (current.ai&Rivals::RestrictDoor) &&
               unsigned(giCurPlayer)<kNumPlayers && !gpGame->IsHuman(giCurPlayer));
}

// Record the day and the chosen level before experience can enter HeroLevel.
bool beginActorOrder(const Listener& listener, const Turn& e, const TurnActors& plan)
{
    const int current = e.options.ai >= 0 ? e.options.ai : moduleSetting(listener.module);
    if (((plan.claim || plan.publish || plan.doors) &&
         (plan.scope != TurnScopeComputers || !subscribed(onDifficultyMenu,listener.module))) ||
        (plan.doors == DoorOrderClosed && e.players[e.player].human) ||
        (plan.claim && read(ChallengeChoice,LastDay) == e.options.day) ||
        (!plan.publish && plan.ai) ||
        (plan.publish && (!plan.claim || plan.ai < 0 || plan.ai == INT_MAX ||
         ((plan.ai ^ current) & ~7) || (plan.ai & 7) > 5))) {
        rejectRequest(listener, "invalid or repeated daily difficulty request");
        return false;
    }
    if (plan.claim) {
        store(ChallengeChoice,LastDay,e.options.day);
        if (read(ChallengeChoice,PendingAI) && e.options.day>read(ChallengeChoice,RedoDay)) {
            store(ChallengeChoice,ChosenAI,e.options.ai+1);
            store(ChallengeChoice,PendingAI,0);
        }
    }
    if (plan.publish)
        store(ChallengeChoice,ChosenAI,plan.ai+1);
    return true;
}

void finishActorOrder(const TurnActors& plan)
{
    if (plan.doors != DoorOrderUnchanged)
        closeDoors(plan.doors == DoorOrderClosed);
}

void rivalReceipts(Turn& e)
{
    if (e.phase != TurnPhaseBegin || unsigned(e.player) >= kNumPlayers)
        return;
    e.receipts.assisted = max(0,read(ChallengeChoice,LastDay));
    e.receipts.paid = max(0,read(ChallengeChoice,PaidDay+e.player));
    e.receipts.notice = max(0,read(ChallengeChoice,NoticeDay));
}

// Payday and a rise can fall on the same day. Record their shared
// delivery before entering the dialog, and post the chat line first.
bool postTurnNotice(const Listener& listener, const Turn& e, const TurnResult& r)
{
    if (r.dailyNotice) {
        if (!subscribed(onDifficultyMenu,listener.module) || read(ChallengeChoice,NoticeDay)==e.day ||
            (!*r.chat && r.prompt.kind!=PromptNotice)) {
            rejectRequest(listener,"a daily notice needs an undelivered rival announcement");
            return false;
        }
        store(ChallengeChoice,NoticeDay,e.day);
    }
    if (*r.chat)
        chatMan.AddChat("%s",r.chat);
    return true;
}
}
