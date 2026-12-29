#include "era_abyss.h"

namespace MagicLook {
static NewmapCell* target;

static void changeTarget(TNormalDialogInfo info)
{
    Headless::onDialog(info);
    target->object_type_index=int(target->object_type_index)+1;
}

static void visit(const hero& sample, NewmapCell& c, const type_point& point)
{
    hero& mage=*gpGame->GetHero(sample.id);
    const hero old=mage;
    mage=sample;
    const int seat=mage.playerOwner;
    const int player=giCurPlayer;
    playerData* current=gpCurPlayer;
    const THeroID selected=gpGame->player[seat].currHero;
    const bool dead=gpGame->playerDead[seat];
    giCurPlayer=seat;
    gpCurPlayer=&gpGame->player[seat];
    gpCurPlayer->currHero=mage.id;
    gpGame->playerDead[seat]=false;
    advManager* manager=gpAdvManager;
    static advManager view;
    gpAdvManager=&view;
    view.map=&gpGame->worldMap;
    c.type=POWER_SCHOOL;
    c.extraInfo=3;
    const int id=c.object_type_index;
    mage.currMobility=120;
    mage.PowerSchoolFlags=0;
    const int power=mage.GetStoredPrimarySkill(ePriSkillPower);

    // Replace the object on the same square while accepting the offer.
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    target=&c;
    void (*dialog)(TNormalDialogInfo)=DoNormalDialog;
    Headless::replace(dialog,changeTarget);
    check(Era::inspectAdventure(&mage,point,true) && c.object_type_index==id+1 &&
          Headless::answers.empty() && mage.GetStoredPrimarySkill(ePriSkillPower)==power &&
          mage.currMobility==120 && !mage.PowerSchoolFlags,
          "Replacing the remote target during a question cancels its visit");
    Headless::replace(dialog,Headless::onDialog);
    target=NULL;
    c.object_type_index=id;

    // DoAIEvent spends one point on entry. An accepted visit must cancel
    // that charge while leaving the ordinary one-time lesson in force.
    check(Era::inspectAdventure(&mage,point,false) && mage.currMobility==120 &&
          mage.GetStoredPrimarySkill(ePriSkillPower)==power+1 && mage.PowerSchoolFlags==8,
          "A remote AI visit grants the Star Axis lesson without moving");
    check(Era::inspectAdventure(&mage,point,false) && mage.currMobility==120 &&
          mage.GetStoredPrimarySkill(ePriSkillPower)==power+1,
          "A second AI visit cannot claim the same Star Axis lesson again");
    gpAdvManager=manager;
    gpGame->playerDead[seat]=dead;
    gpCurPlayer->currHero=selected;
    gpCurPlayer=current;
    giCurPlayer=player;
    mage=old;
}
}

// WoG Sorcery with flaggable mills enabled. The ordinary sorcery profile
// separately checks a map using only the legacy square owner.
static void checkFixMagic()
{
    hero mage;
    mage.initialize(eHeroSolmyr);
    mage.playerOwner=3;
    mage.Level=13;
    mage.SSLevel[eSecSkillSorcery]=eMasteryExpert;
    mage.mapX=7;
    mage.mapY=19;
    mage.mapZ=0;
    const type_point point(16,19,0);
    NewmapCell& c=*gpGame->worldMap.cell(16,19,0);
    const NewmapCell saved=c;
    unsigned short& bits=*GetMapExtraPtr(16,19,0);
    const unsigned short fog=bits;
    bits=8;
    c.objectIndex=0;
    c.object_type_index=9;
    c.is_trigger=true;
    const int owner=Era::read(Era::SiteOwner,9);
    const TAdventureObjectType sites[]={WATER_WHEEL, Era::Warehouse};
    for (int i=0;i<2;++i) {
        c.type=sites[i];
        c.extraInfo=0;
        Era::store(Era::SiteOwner,9,mage.playerOwner+1);
        Headless::silence();
        Headless::answers.push_back(DIALOG_RETURN_DECLINE);
        check(Era::flaggedSite(c.type) && !Era::inspectAdventure(&mage,point,true) && Headless::answers.size()==1,
              "Owned empty wheels and warehouses need no remote visit");
        Era::store(Era::SiteOwner,9,6);
        check(Era::inspectAdventure(&mage,point,true) && Headless::answers.empty() &&
              Era::read(Era::SiteOwner,9)==6 && !c.extraInfo,
              "Expert Sorcery offers an empty enemy site and declining preserves its owner");
    }
    c.type=TREE_OF_KNOWLEDGE;
    c.extraInfo=0;
    mage.TreeOfKnowledgeFlags=0;
    Headless::silence();
    check(!Era::inspectAdventure(&mage,point,true) && c.PlayerKnowsCell(mage.playerOwner) &&
          !mage.TreeOfKnowledgeFlags && Headless::said.empty(),
          "Tree inspection reveals its price to normal help without claiming the lesson");
    MagicLook::visit(mage,c,point);
    c.type=CAMPFIRE;
    c.extraInfo=0;
    Era::setPile(&c,5);
    Era::AdventureGoods goods = {0};
    gpGame->playerDead[mage.playerOwner] = false;
    check(Era::quoteAdventure(goods,mage,c,point,true) && goods.quantity==5 &&
          !goods.notice[0] && Era::pileSize(&c)==5,
          "Campfires keep their ordinary quantity");
    Headless::silence();
    Era::store(Era::SiteOwner,9,owner);
    c=saved;
    bits=fog;
}
