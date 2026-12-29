#include "book.h"

namespace Era::Native {
namespace {
// The game owns key bindings, windows, the active player and all edits.
// Only these private numeric view and control IDs cross the DLL boundary.
enum Screen { Adventure, Battle, HeroScreen, Options = 8 };
enum Sheet { HeroView, Preview, Meeting, Overview, Level };
enum Control { SkillIcon, Primary, Button };
enum Phase { Start, Accept, Input };
enum Command { Notice = 2, Confirm, Number, Improve, Preference, Page };
enum LevelStep { Award = 2 };
enum LevelAction { Grant = 3 };

void mode(const Book&, const ScreenCommand& e, ScreenCommandResult& r)
{
    if (e.screen!=Battle || e.device!=InputKeyboard || !e.down || e.alt || e.ctrl || e.key!=PressDigit ||
        !e.localSide || e.actor<0 || e.actor==creature::astralSpiritA ||
        e.actor==creature::astralSpiritD || e.digit<1 || e.digit>3) return;
    r.action=RequestMode;
    r.mode=e.digit==1 ? SwitchToMelee : e.digit==2 ? SwitchToRanged : SwitchToMagic;
}

void saveKey(const Book&, const ScreenCommand& e, ScreenCommandResult& r)
{
    if (e.screen!=Adventure || e.device!=InputKeyboard || !e.down || e.network ||
        e.alt || e.ctrl || e.shift || (e.key!=PressS && e.key!=PressF5)) return;
    r.action=RequestSave;
    r.save=e.key==PressS ? WriteSaveS : WriteSaveF5;
}

void slot(const Book&, const Save& e, SaveResult& r)
{
    // Keep file identifiers independent of notification text and language.
    const std::string player="P"+std::to_string(e.color+1)+" ";
    if (e.key==WriteSaveF5) {
        label(r.slot,player+"Quick");
        label(r.notice,"Quicksaved.");
    } else {
        const std::string day=std::to_string(e.weekday);
        label(r.slot,player+(e.key==WriteSaveS ? "Day " : "End ")+day);
        if (e.key==WriteSaveS) label(r.notice,"Saved for day "+day+".");
    }
}

void wallpaper(const Book&, const Scenario&, ScenarioResult& r) { r.wallpapers=1; }

void movement(const Book&, const HeroBar& e, HeroBarResult& r)
{
    if (e.spells) return;
    label(r.text,std::string("{")+e.name+"}\n\nMovement remaining: "+std::to_string(e.points)+
        (e.visited ? "\nVisited the Stables this week." : "\nHas not visited the Stables this week."));
}

void mana(const Book&, const HeroBar& e, HeroBarResult& r)
{
    if (!e.spells) return;
    label(r.text,std::string("{")+e.name+"}\n\nSpell points remaining: "+std::to_string(e.points)+
        (e.visited ? "\nUsed a Magic Well today." : "\nHas not used a Magic Well today."));
}

void reorder(const Book&, const Reorder& e, ReorderResult& r)
{
    // first is the scroll offset. Both commands address the whole list.
    if (e.selected>0) r.action=e.alt ? 1 : e.shift ? 2 : 0;
}

void sign(const Book&, const SignPost&, SignPostResult& r)
{
    label(r.ask,"Leave a new message on this sign?");
    label(r.title,"Write on the sign");
}

void renameEntity(const Book&, const Rename& e, RenameResult& r)
{
    if (e.owner<0 || e.owner!=e.player) return;
    const std::string kind=e.kind==0 ? "hero" : "town";
    label(r.hint,"Click to rename your "+kind+".");
    label(r.title,std::string("Rename ")+e.name);
    label(r.prompt,"Choose a new name for this "+kind+".");
}
void renameHero(const Book& b, const Rename& e, RenameResult& r)
{
    if (e.kind==0) renameEntity(b,e,r);
}
void renameTown(const Book& b, const Rename& e, RenameResult& r)
{
    if (e.kind==1) renameEntity(b,e,r);
}

void preferences(const Book&, const MapOptions&, MapOptionsResult& r) { r.messages=1; }

void messages(const Book& b, const MessageMenu&, MessageMenuResult& r)
{
    label(r.title,"Mute for this player");
    if (b.selected("treasure_sense")) label(r.rows[0],"Sorcery treasure reports");
    if (b.selected("cards_of_prophecy")) label(r.rows[1],"Cards of Prophecy reports");
    if (b.selected("battle_choice")) label(r.rows[2],"Quick Combat prompt (use normal settings)");
    for (const auto& row:r.rows) if (row[0]) return;
    label(r.none,"No optional reports are enabled in this game.");
}

void options(const Book&, const ScreenControls& e, ScreenControlsResult& r)
{
    if (e.screen!=Options || e.room<1) return;
    auto& button=r.items[r.count++];
    label(button.name,"messages");
    label(button.caption,"Messages");
    label(button.help,"Choose optional messages to silence for this player.");
}

void openMessages(const Book&, const ScreenCommand& e, ScreenCommandResult& r)
{
    if (e.screen!=Options || e.device!=InputLeft || e.down || std::strcmp(e.button,"messages")) return;
    r.action=RequestPanel;
    r.panel=OpenMessages;
}

constexpr int point=100;
int credits(const Book& b,int rank)
{
    return b.measure("custom_primary",Metric::Reward,point,std::clamp(rank,0,3),0,1,1000);
}

std::string points(int amount)
{
    char out[64];
    std::snprintf(out,sizeof out,"%d.%02d",amount/point,amount%point);
    return out;
}

std::string balance(int amount) { return points(amount)+" primary points available"; }

void bank(const Book& b, const HeroLevel& e, HeroLevelResult& r)
{
    if (e.phase!=Award || !e.human || e.setup || e.third || e.banked || b.has("third_class")) return;
    r.action=Grant;
    r.credit=credits(b,e.scholar);
}

void showBalance(const Book& b, const HeroSheet& e, HeroSheetResult& r)
{
    if (e.view==Level && e.banked && !b.has("third_class"))
        label(r.primary,balance(e.credit)+"\nShift-click a primary skill to spend points.");
}

void spend(const Book& b, const HeroCommand& e, HeroCommandResult& r)
{
    if (e.view!=HeroView || e.control!=Primary || !e.down || e.right || !e.shift ||
        e.held>=0 || e.owner<0 || e.owner!=e.viewer || b.has("third_class")) return;
    const int limit=std::min(e.credit/point,e.room);
    if (limit<=0) {
        r.action=Notice;
        label(r.prompt,e.room<=0 ? "This skill has reached its limit." : balance(e.credit)+".");
        return;
    }
    r.price=point;
    r.amount=limit;
    if (e.phase==Start) {
        r.action=Confirm;
        label(r.prompt,"Improve this primary skill?\n"+balance(e.credit)+".");
    } else if (e.phase==Accept) {
        r.action=Number;
        label(r.title,balance(e.credit));
        label(r.prompt,"How many points should be spent? (1-"+std::to_string(limit)+")");
    } else if (e.phase==Input) {
        r.action=Improve;
        r.amount=std::min(limit,e.amount);
    }
}

void necromancy(const Book&, const HeroCommand& e, HeroCommandResult& r)
{
    if ((e.view!=HeroView && e.view!=Meeting) || e.control!=SkillIcon || e.part!=0 ||
        e.skill!=skill::necromancy || !e.mastery || e.held>=0 || !e.ctrl || !e.down ||
        e.right || e.owner<0 || e.owner!=e.viewer) return;
    if (e.phase==Start) {
        r.action=Confirm;
        label(r.prompt,e.disabled ? "Resume raising the dead after battle?" :
                                    "Stop raising the dead after battle for this hero?");
    } else if (e.phase==Accept) r.action=Preference;
    else return;
    r.disable=!e.disabled;
}

// The skill ID follows it across every view. SSOrder is a preference.
// Unplaced skills follow the ordered ones, keeping ties in skill ID order.
using Skills=std::vector<int>;
Skills learned(const int* levels, const int* order, int warfare)
{
    Skills ids;
    for (int id=0;id<28;++id) {
        if (warfare && id!=warfare &&
            (id==skill::ballistics || id==skill::artillery || id==skill::firstAid)) continue;
        if (levels[id]>0) ids.push_back(id);
    }
    const auto place=[&](int id){ return order[id]>0 ? order[id] : 29; };
    std::stable_sort(ids.begin(),ids.end(),[&](int a,int b){ return place(a)<place(b); });
    return ids;
}

bool pageable(const Book& b)
{
    const int limit=b.limit("skills");
    return b.has("secondary_skills_scrolling") || b.has("hidden_skills") || (limit>8 && limit!=10);
}

void sheet(const Book& b, const HeroSheet& e, HeroSheetResult& r)
{
    if (r.layout || e.view>Level || e.places<=0) return;
    const bool level=e.view==Level;
    const Skills ids=level ? Skills(e.choices,e.choices+e.offers) : learned(e.mastery,e.order,e.warfare);
    r.layout=1;
    r.total=int(ids.size());
    r.pages=1;
    if (pageable(b) && (e.view==HeroView || e.view==Preview))
        r.pages=std::max(1,(r.total+e.places-1)/e.places);
    r.page=(e.requested%r.pages+r.pages)%r.pages;
    const int at=r.page*e.places;
    for (int i=0;i<e.places && at+i<r.total;++i) {
        HeroSlot& slot=r.slots[i];
        slot.skill=ids[at+i];
        slot.rank=level ? e.promotions[i] : e.ranks[slot.skill];
    }
}

void arrows(const Book&, const ScreenControls& e, ScreenControlsResult& r)
{
    if (e.screen!=HeroScreen || e.room<2) return;
    for (int i=0;i<2;++i) {
        auto& button=r.items[r.count++];
        label(button.name,i ? "next_skills" : "previous_skills");
        label(button.sprite,i ? "ScrollDown.def" : "ScrollUp.def");
        label(button.hint,i ? "Next skill page (Page Down)" : "Previous skill page (Page Up)");
        label(button.help,button.hint);
        button.x=302;
        button.y=277+i*48;
        button.width=12;
        button.height=44;
        button.optional=1;
    }
}

void turnPage(const Book&, const HeroCommand& e, HeroCommandResult& r)
{
    if (e.view!=HeroView || e.control!=Button || e.phase!=Start || e.down || e.right ||
        e.ctrl || e.shift || e.alt || e.held>=0) return;
    if (!std::strcmp(e.button,"previous_skills")) r.page=-1;
    if (!std::strcmp(e.button,"next_skills")) r.page=1;
    if (r.page) r.action=Page;
}

int picture(const HiddenSkill& e,int id)
{
    return 3*(id+1)+std::clamp(e.level[id],1,3)-1;
}

void hidden(const Book&, const HiddenSkill& e, HiddenSkillResult& r)
{
    // Aliases have already been suppressed by the game. The count here
    // is the number of places on one page, not the total capacity.
    Skills ids=learned(e.level,e.order,0);
    const int size=int(ids.size());
    if (e.click==0) {
        if (size<=e.count) {
            label(r.text,std::string(e.hero)+" has no additional skills.");
            return;
        }
        const int from=e.count+e.step*8;
        label(r.text,std::string("{")+e.hero+"}\nAdditional skills");
        for (int i=0;i<8 && from+i<size;++i) r.pictures[i]=picture(e,ids[from+i]);
        r.more=from+8<size;
    } else if (e.click==1) {
        if (size<2) return;
        std::rotate(ids.begin(),ids.end()-1,ids.end());
        int ordered=0;
        for (int id:ids) ordered+=e.order[id]>0;
        for (int i=0;i<size;++i) r.order[ids[i]]=i<ordered ? i+1 : 0;
    } else {
        label(r.text,"There are no additional skills to bring forward.");
        if (e.slot<1 || e.slot>e.count || e.slot>size) return;
        const auto candidate=std::find(ids.begin(),ids.end(),e.step);
        if (candidate==ids.end() || candidate-ids.begin()<e.count) return;
        r.found=1;
        r.other=ids[e.slot-1];
        r.pictures[0]=picture(e,e.step);
        r.pictures[1]=picture(e,r.other);
        label(r.text,std::string("Exchange ")+e.names[r.other]+" with "+e.names[e.step]+"?");
    }
}

// Both layouts use the same rates. A custom skill curve replaces the
// standard figure, while separate effects contribute additional lines.
std::string percentage(int basis)
{
    char value[24];
    if (basis%100==0) std::snprintf(value,sizeof value,"%d%%",basis/100);
    else std::snprintf(value,sizeof value,"%d.%02d%%",basis/100,basis%100);
    return value;
}

void skillInfo(const Book& b, const Description& e, DescriptionResult& r)
{
    if (e.rank<1 || e.rank>3 || b.has("advanced_classes")) return;
    if (b.has("warfare") && (e.id==skill::artillery || e.id==skill::ballistics || e.id==skill::firstAid))
        return;
    const int n=e.rank;
    const std::string rank=std::to_string(n);
    const auto curve=b.data.skillRates.find(e.id);
    bool replace=b.has("compact_skill_text") || curve!=b.data.skillRates.end();
    const auto rate=[&](int percent) {
        return percentage(curve==b.data.skillRates.end() ? percent*100 : curve->second[n-1]);
    };
    std::string brief, additions;
    const auto extra=[&](const char* name,const std::string& line) {
        if (b.selected(name)) additions+="\n"+line;
    };
    switch (e.id) {
    case skill::pathfinding:
        replace|=b.has("terrain_costs");
        brief=b.has("terrain_costs") ? "Reduce terrain penalties by "+rank+"/3." :
              "Reduce the terrain movement penalty by "+rate(n*25)+".";
        extra("marching","Minimum army speed for land travel: "+std::to_string(b.measure("marching",Metric::Limit,0,n,0,0,20))+".");
        break;
    case skill::archery: brief="Ranged damage +"+rate(n==1 ? 10 : n==2 ? 25 : 50)+"."; break;
    case skill::logistics: brief="Land movement +"+rate(10*n)+"."; break;
    case skill::scouting:
        brief="Sight radius +"+rank+".";
        extra("scouts","Recruit "+std::to_string(2*n-1)+" Rogues daily after day one, plus one per Speculum or Spyglass. Ctrl-click Scouting to toggle recruitment.");
        extra("espionage","Gain a spy on leveling. Click Scouting to deploy spies to visible rival towns for reports and theft."
            +std::string(n>=2 ? " Sabotage buildings." : "")+(n>=3 ? " Raid garrisons and dwellings or defend a town." : ""));
        extra("night_patrols","Night patrols search "+std::to_string(4*n)+" more sectors.");
        break;
    case skill::diplomacy:
        brief="Negotiate with weaker armies. Surrender cost -"+rate(20*n)+".";
        extra("diplomatic_prices","Adventure prices -"+rate(5*n)+".");
        break;
    case skill::navigation:
        brief="Sea movement +"+rate(50*n)+".";
        extra("seamanship","At sea, Attack and Defense +"+std::to_string(b.measure("seamanship",Metric::Power,0,n,0,0,3))+".");
        break;
    case skill::leadership:
        brief="Morale +"+rank+".";
        extra("leadership","Each living troop kind grows by "+rate(2*n)+" weekly, rounded down.");
        break;
    case skill::wisdom: brief="Learn spells through level "+std::to_string(n+2)+"."; break;
    case skill::mysticism:
        brief="Recover "+std::to_string(n+1)+" spell points each morning.";
        if (b.selected("meditation") || b.has("mysticism"))
            additions+="\nRecover at least "+rate(5*n)+" of maximum mana daily.";
        if (b.has("mysticism")) {
            std::string insight="Forecast the coming week.";
            if (n>=2) insight+=" Spend all mana and movement to preview guild spells.";
            if (n==3) {
                const int cost=b.measure("mysticism",Metric::Cost,0,0,0,0,SHRT_MAX);
                insight+=" Inspect nearby enemy heroes for "+std::to_string(cost)+" mana.";
            }
            extra("mysticism",insight);
        }
        if (b.has("mana_seal")) {
            const int available=b.measure("mana_seal",Metric::Power,10000,n,0,0,10000);
            extra("mana_seal","Seal "+percentage(10000-available)+" of the enemy hero's mana for battle.");
        }
        break;
    case skill::luck:
        brief="Luck +"+rank+".";
        if (b.has("lucky_troops")) {
            const int count=b.measure("lucky_troops",Metric::Limit,7,n,0,0,7);
            const int chance=b.measure("lucky_troops",Metric::Chance,0,n);
            extra("lucky_troops","Up to "+std::to_string(count)+" allied stacks each have a "+percentage(chance)+
                  " chance of +2 Attack, +2 Defense and Fortune in the first round.");
        }
        break;
    case skill::ballistics:
        brief=n==1 ? "Aim one catapult shot." : "Aim two catapult shots.";
        if (b.has("siege_mastery"))
            extra("siege_mastery","Defending fortifications deal "+
                  percentage(b.measure("siege_mastery",Metric::Power,10000,n))+" of normal damage.");
        break;
    case skill::eagleEye:
        brief=rate(30+10*n)+" chance to learn enemy spells through level "+std::to_string(n+1)+".";
        if (b.has("counterspell"))
            extra("counterspell",percentage(b.measure("counterspell",Metric::Chance,0,n))+
                " chance to counter helpful enemy magic, before artifact bonuses.");
        break;
    case skill::necromancy:
        replace|=b.has("fallen_allies");
        if (b.has("fallen_allies"))
            brief="Raise "+std::to_string(b.measure("fallen_allies",Metric::Power,0,n,0,0,100))+"% of your own casualties.";
        else brief="Raise "+rate(10*n)+" of enemy casualties.";
        extra("disable_necromancy","Ctrl-click the skill icon to suspend or resume raising.");
        break;
    case skill::estates:
        brief="Receive "+std::to_string(125<<(n-1))+" gold daily.";
        extra("stewards","Add "+rate(n*5)+" of recurring kingdom gold income each morning.");
        break;
    case skill::fireMagic: case skill::airMagic: case skill::waterMagic: case skill::earthMagic:
        brief=n==1 ? "Pay less mana for spells of this school." :
              "Pay less mana and cast at "+std::string(e.rankName)+" mastery.";
        break;
    case skill::scholar:
        brief="Exchange spells through level "+std::to_string(n+1)+".";
        if (!b.has("third_class")) extra("custom_primary","Earn "+points(credits(b,n))+" primary points per level.");
        break;
    case skill::tactics:
        replace|=b.has("forced_march");
        brief=b.has("forced_march") ? "Army speed +"+std::to_string(b.measure("forced_march",Metric::Power,0,n,0,0,3))+" instead of deployment." :
              "Rearrange troops within "+std::to_string(2*n+1)+" hexes of the edge.";
        break;
    case skill::artillery:
        brief=std::string(n==1 ? "Aim one" : "Aim two")+" ballista shots. "+rate(25+25*n)+
              " chance to double damage. Aim arrow towers.";
        extra("opening_artillery","The ballista can fire before the first turn.");
        break;
    case skill::learning:
        brief="Experience +"+rate(5*n)+".";
        extra("self_education","At dusk spend 100 remaining movement per "+std::to_string(n*10)+" experience.");
        break;
    case skill::offence: brief="Melee damage +"+rate(10*n)+"."; break;
    case skill::armorer: brief="Physical damage taken -"+rate(5*n)+"."; break;
    case skill::intelligence: brief="Spell points +"+rate(25<<(n-1))+"."; break;
    case skill::sorcery:
        brief="Spell damage +"+rate(5*n)+".";
        extra("critical_sorcery",std::to_string(10*n)+"% chance to add half the spell's base damage.");
        extra("treasure_sense",std::string("Inspect nearby treasure.")+(n>=2 ? " Increase resource rewards." : ""));
        break;
    case skill::resistance:
        brief="Magic resistance "+rate(5<<(n-1))+".";
        extra("magic_resistance","Prevent "+std::to_string(5*n)+"% of base spell damage.");
        extra("resistance_set","The Garniture, Surcoat and Boots together add "+
              std::to_string(b.measure("resistance_set",Metric::Chance,0)/100)+"% without the Orb of Vulnerability.");
        if (b.has("disarm")) {
            const int stacks=b.measure("disarm",Metric::Limit,0,n,0,0,7);
            extra("disarm","Downgrade up to "+std::to_string(stacks)+" wandering monster stacks.");
        }
        break;
    case skill::firstAid:
        brief="Control the tent. Heal up to "+std::to_string((n+1)*25)+" HP.";
        if (b.has("medicine")) {
            const int heal=b.measure("medicine",Metric::Power,0,n,0,0,10000);
            const int hp=b.measure("medicine",Metric::Health,0,n,0,0,100);
            brief="Control the tent. Heal up to "+std::to_string(25+heal)+" HP.";
            replace=true;
            extra("medicine","Living troops gain "+std::to_string(hp)+" HP. Specialists count one extra rank.");
        }
        extra("first_aid","A tent can rescue casualties after victory.");
        extra("field_hospital","Deploy additional tents and cast Cure when healing.");
        break;
    default: return;
    }
    const std::string heading=std::string("{")+e.rankName+" "+b.name(thingSkill,e.id)+"}\n\n";
    if (replace || std::strlen(r.text)+additions.size()>=511)
        label(r.text,heading+brief+additions);
    else if (!additions.empty()) label(r.text,std::string(r.text)+"\n"+additions);
}

void descriptions(const Book& b, const Description& e, DescriptionResult& r)
{
    if (e.kind==2) {
        skillInfo(b,e,r);
        return;
    }
    if (e.kind!=1) return;
    // Keep artifact names stable for quest setup. Item systems supply
    // their own changes. Include effects attached by the ordinary rules.
    std::string text=r.text;
    const auto extra=[&](const char* key,const std::string& note) {
        if (b.selected(key) && text.find(note)==std::string::npos && text.size()+1+note.size()<=639)
            text+="\n"+note;
    };
    switch (e.id) {
    case item::emblemOfCognizance: extra("weekly_dividend","Weekly income of 15 gold per permanent soldier, up to 10,000."); break;
    case item::charmOfMana: case item::talismanOfMana: case item::mysticOrbOfMana:
        extra("mana_artifacts","Daily restoration of at least "+std::to_string(3*(e.id-item::charmOfMana+1))+"% of maximum mana."); break;
    case item::statesmansMedal: extra("diplomatic_prices","Adventure prices -10%."); break;
    case item::garnitureOfInterference: case item::surcoatOfCounterpoise: case item::bootsOfPolarity:
        extra("resistance_set","Wear the Garniture, Surcoat and Boots together for +"+
              std::to_string(b.measure("resistance_set",Metric::Chance,0)/100)+"% resistance unless either hero has the Orb of Vulnerability.");
        if (e.id==item::surcoatOfCounterpoise) extra("elemental_ward","Halve incoming spell damage.");
        break;
    case item::ringOfVitality: case item::ringOfLife: case item::vialOfLifeblood: case item::elixirOfLife: {
        const int weight=e.id==item::elixirOfLife?5:e.id==item::vialOfLifeblood?2:1;
        const int gain=b.measure("life_relics",Metric::Health,0,weight,0,0,100);
        extra("life_relics","Add "+std::to_string(gain)+"% health to living troops"+
              (weight==5?" in place of its components.":"."));
        break;
    }
    case item::badgeOfCourage: extra("careers","Can supply a missing point for a career while equipped."); break;
    case item::armorOfTheDamned: extra("damned_armor","Each fifth level gained while worn raises every primary skill by one."); break;
    case item::ogresClubOfHavoc: extra("club_of_havoc","7% chance to stun a living enemy in melee."); break;
    case item::vampiresCowl: extra("vampire_cowl","Recover 1 HP per 100 damage dealt to living troops."); break;
    }
    label(r.text,text);
}
}

void controls(Book& b)
{
    b.system("attack_modes",mode);
    b.system("quick_savings",saveKey,slot);
    b.system("random_wallpaper",wallpaper);
    b.system("movement_bar",movement);
    b.system("mana_bar",mana);
    b.system("list_reordering",reorder);
    b.system("rename_hero",renameHero);
    b.system("rename_town",renameTown);
    b.system("signs",sign);
    b.system("message_settings",preferences,messages,options,openMessages);
    b.system("custom_primary",bank,showBalance,spend);
    b.metrics("custom_primary",{Metric::Reward});
    b.priority("custom_primary",onHeroLevel,430);
    b.priority("custom_primary",onHeroCommand,200);
    b.system("disable_necromancy",necromancy);
    b.priority("disable_necromancy",onHeroCommand,300);
    b.system("secondary_skills_scrolling");
    b.system("hidden_skills",hidden);
    if (pageable(b)) {
        b.add("skill_pages",arrows);
        b.add("skill_pages",turnPage);
    }
    if (!b.enabled.empty()) {
        b.add("hero_sheet",sheet);
        b.priority("hero_sheet",onHeroSheet,-100);
    }
    b.system("skill_text");
    b.system("compact_skill_text");
    if (b.has("skill_text") || b.has("compact_skill_text")) {
        b.add("skill_text",descriptions);
        b.priority("skill_text",onDescription,500);
    }
}
}
