struct RankCurve {
    const char* name;
    int value[5];
    const char* effect;
};

constexpr RankCurve curves[]={
    {"Pathfinding",{25,60,75,75,75},"Reduces terrain penalties and raises first-round speed."},
    {"Archery",{10,25,50,65,75},"Increases ranged damage."},
    {"Logistics",{15,20,25,30,35},"Increases movement over land."},
    {"Scouting",{1,2,3,4,5},"Extends sight and improves the chance to discover hidden rewards."},
    {"Diplomacy",{20,24,28,32,35},"May attract recruits after a battle."},
    {"Nobility",{20,30,40,80,100},"Improves travel at sea, recruitment in towns and chest rewards."},
    {"Leadership",{1,2,3,4,5},"Improves morale. High ranks unite more factions."},
    {"Wisdom",{3,4,5,5,5},"Allows study of higher-level spells."},
    {"Mysticism",{5,10,15,20,25},"Restores flat mana plus a share of maximum mana."},
    {"Luck",{1,2,3,4,5},"Improves luck and the damage of lucky blows."},
    {"Ballistics",{50,75,100,150,200},"Improves siege engines and accuracy."},
    {"Eagle Eye",{50,65,75,85,100},"Learns opposing spells and powers magic artillery."},
    {"Necromancy",{10,20,30,40,50},"Raises fallen troops. The final percentage including equipment is halved."},
    {"Estates",{250,500,750,1000,2000},"Provides daily gold and a chance for resources after battle."},
    {"Fire Magic",{},"Improves Fire spells. High mastery adds battlefield effects."},
    {"Air Magic",{},"Improves Air spells. High mastery adds battlefield effects."},
    {"Water Magic",{},"Improves Water spells. High mastery adds battlefield effects."},
    {"Earth Magic",{},"Improves Earth spells. High mastery adds battlefield effects."},
    {"Scholar",{3,4,5,7,10},"Teaches spells and shares mana between heroes."},
    {"Warfare",{1,1,2,3,4},"Improves troop positioning and battle statistics."},
    {"Artillery",{50,100,150,250,500},"Improves the ballista."},
    {"Learning",{20,30,40,60,75},"Increases experience and can grant extra lessons at training sites."},
    {"Offense",{10,20,30,35,40},"Increases melee damage."},
    {"Armorer",{5,10,15,20,25},"Reduces physical damage."},
    {"Intelligence",{25,50,75,100,125},"Increases maximum mana."},
    {"Sorcery",{10,20,30,40,50},"Improves spell damage."},
    {"Resistance",{10,15,20,25,30},"Improves resistance to hostile magic."},
    {"First Aid",{30,50,75,150,250},"Improves tent healing and rescues survivors after battle."}
};

int rankValue(int skill,int rank)
{
    return rank>0 ? curves[skill].value[std::min(rank,5)-1] : 0;
}

// AC calls Tactics "Warfare" on its own. In a combined game that name
// belongs to the single skill that trains all three machines.
const char* lessonName(const Book& b,int id)
{
    if (b.has("warfare")) {
        if (warfareSkill(id)) return "Warfare";
        if (id==skill::tactics) return "Tactics";
    }
    return curves[id].name;
}

void classScenario(const Book&, const Scenario&, ScenarioResult& r)
{
    r.advanced=1;
    r.moraleTop=6;
    r.moraleMax=std::max(6,r.moraleMax);
    r.moraleRoll=33;
    r.badMoraleRoll=10;
    r.disableEagleEye=0;
}

void machines(const Book&,const Creature& e,CreatureResult& r)
{
    if (e.id==creature::ballista) {
        r.attack=6;
        r.minDamage=3;
        r.maxDamage=5;
    } else if (e.id==creature::firstAidTent || e.id==creature::ammoCart) {
        r.hitPoints=150;
        r.cost[resource::gold]=1000;
    }
}

constexpr int undeadTypes[]={56,58,60,62,64,66};
constexpr int raisingRates[]={100,80,55,30,25,15};

bool canRaise(int rank,int index)
{
    return index>=1 && index<=5 && rank>=std::min(5,index+2);
}

void necromancy(const Book& b,const HeroCommand& e,HeroCommandResult& r)
{
    if (e.view!=SheetDetails || e.skill!=skill::necromancy || !e.interactive ||
        !e.mastery || !enabled(b,UndeadChoices)) return;
    const auto& text=b.text.advanced_classes.training;
    if (e.phase==CommandStart) {
        r.action=CommandChoose;
        label(r.prompt,text.chooseUndead());
    } else if (e.phase==CommandInput && e.amount>=1 && e.amount<=6) {
        r.action=CommandPreference;
        if (canRaise(e.mastery,e.amount-1)) r.amount=e.amount-1;
    } else return;
    r.count=7;
    r.cancel=6;
    label(r.choices[0].label,text.usualUndead(b.name(thingUnits,e.value)));
    for (int i=1;i<=5;++i) {
        const str::creature undead{b.name(thingUnits,undeadTypes[i])};
        const num::rate rate{raisingRates[i]};
        label(r.choices[i].label,canRaise(e.mastery,i)?text.raiseUndead(undead,rate):
            text.lockedUndead(undead,rate,str::rank{rankName[std::min(5,i+2)]}));
    }
    label(r.choices[6].label,"Cancel");
}

void skillRules(const Book& b,const SkillRules& e,SkillRulesResult& r)
{
    static constexpr int percentMana[]={0,5,6,7,8,10};
    static constexpr int supply[]={0,2,5,20};
    const int n=e.rank;
    for (int i=0;i<28;++i) r.skill[i]=rankValue(i,n);
    r.specialist=3;
    r.aim=r.unity=std::max(0,n-2);
    r.manaPercent=percentMana[n];
    r.movementSupplies=n<=3 ? 100*n : 0;
    r.manaSupplies=n<=3 ? supply[n] : 0;
    r.minLand=n==5 ? 1900 : n==4 ? 1700 : 0;
    r.deploy=enabled(b,Deployment);
    r.raiseOther=enabled(b,UndeadChoices);
    for (int i=1;i<6;++i)
        if (canRaise(n,i)) {
            r.undead[i]=undeadTypes[i];
            r.raiseRate[i]=raisingRates[i];
        }
    r.teach=n==5 ? 5 : n ? std::min(4,n+1) : 0;
    r.learn=n ? std::min(5,n+1) : 0;
}

void manaRecovery(const Book&, const ManaRecovery& e, ManaRecoveryResult& r)
{
    enum Phase { Rate, Rules, Before, Ordinary, After, Display };
    if (e.phase==Rate || e.phase==Before) return;
    r.mode=3; // Supplement ordinary regeneration after the guild refill.
    if (e.phase==Rules) return;
    const int ordinary=(!e.mysticism || e.specialist)+e.charm+2*e.talisman+3*e.orb;
    if (e.phase==Ordinary) {
        r.rate=ordinary;
        return;
    }
    const int n=1+e.flat+percent(e.maximum,e.percent)+e.supply+
        3*e.charm+4*e.talisman+5*e.orb+e.well*(200+e.maximum/5)+
        (e.specialist ? e.level/2 : 0)+(e.mysticism>0);
    if (e.phase==Display) r.rate=n+ordinary;
    else r.mana=std::max(e.mana,std::min({32767,e.maximum,e.mana+n}));
}

void terrain(const Book&, const TerrainCost& e,TerrainCostResult& r)
{
    if (e.pathfinder>=0 && oneOf(e.surface,{3,4,5,7}))
        r.cost[3]=std::max(1,95-e.pathfinder/2);
}

void diplomacyScan(const Book& b,const MapScan& e,MapScanResult& r)
{
    if (e.stage==SiteStageDiplomacy && !enabled(b,ClassicDiplomacy)) {
        r.count=1;
        r.kinds[0]=54;
    }
}

void disposition(const Book& b,const MapSite& e,MapSiteResult& r)
{
    if (e.stage==SiteStageDiplomacy && e.monster.mood && !enabled(b,ClassicDiplomacy)) {
        r.action=SiteActionMood;
        r.mood=10;
    }
}
