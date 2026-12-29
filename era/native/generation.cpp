#include "book.h"
#include "ranks.h"
#include <climits>
#include <iterator>

namespace Era::Native {
bool bannedScroll(const Book&, int);

namespace {
enum Object {
    BorderGuard=9, Keymaster=10, Bank=16, Dwelling=17, GroupDwelling=20,
    Prison=62, Pyramid=63, Seer=83, Scroll=93, Warehouse=142, Academy=144, Guild=213
};

// The host reads zaobjts.txt first. These definitions supply the additional
// draws and the limits shared by its pictures. A type row precedes all its
// variants. A missing limit inherits the parent, while zero bans the draw.
struct Definition {
    int kind, variant;
    int value=-1, density=-1, zone=-1, map=-1;
    const char* owner=nullptr;
    bool enabled=true;
};
constexpr Definition definitions[] = {
    {BorderGuard,-1,-1,-1,-1,-1,nullptr,false},
    {Keymaster,-1,-1,-1,-1,-1,nullptr,false},
    {Bank,-1,-1,-1,5},
    {Bank,11,1500,80}, {Bank,12,1000,100},
    {Bank,13,15000,50,-1,-1,nullptr,false}, {Bank,14,15000,50,-1,-1,nullptr,false},
    {Bank,15,15000,50,-1,-1,nullptr,false}, {Bank,16,15000,50,-1,-1,nullptr,false},
    {Bank,17,1500,80}, {Bank,18,1500,80}, {Bank,19,1500,80}, {Bank,20,1500,80},
    {Bank,21,2500,100}, {Bank,24,5000,50}, {Bank,25,1500,100,-1,-1,nullptr,false},
    {Bank,26,4000,20}, {Bank,27,1500,100}, {Bank,28,7000,100,-1,-1,nullptr,false},
    {Bank,29,1500,100}, {Bank,30,3500,80}, {Bank,31,9500,70},
    {Dwelling,95}, {Dwelling,96}, {Dwelling,97}, {Dwelling,98}, {Dwelling,99}, {Dwelling,100},
    {GroupDwelling,-1,-1,20}, {GroupDwelling,0}, {GroupDwelling,1},
    {55,-1,-1,-1,4}, {57,-1,-1,-1,1},
    {Pyramid,-1,-1,-1,1,256}, {Pyramid,0,-1,-1,3},
    {Pyramid,2,4000,80,-1,-1,"potion_fountains"},
    {Pyramid,3,7000,60,3,-1,"mysterious_dwelling"},
    {Pyramid,8,4000,100,-1,-1,"junk_merchant"},
    {Pyramid,9,8000,40,-1,-1,"arcane_tower"},
    {Pyramid,10,9000,30,-1,-1,"sphinxes"},
    {Pyramid,11,9000,30,-1,-1,"sphinxes"},
    {Pyramid,12,9000,30,-1,-1,"sphinxes"},
    {Pyramid,13,9000,30,-1,-1,"sphinxes"},
    {Pyramid,14,9000,30,-1,-1,"magic_mushrooms"},
    {Pyramid,15,10000,20,-1,-1,"death_chamber"},
    {Pyramid,18,9000,30,-1,-1,"magic_mushrooms"},
    {Pyramid,20,10000,20,-1,-1,"transformation_altar"},
    {Pyramid,21,10000,20,-1,-1,"summoning_stones"},
    {Pyramid,22,9000,30,-1,-1,"forgotten_shrine"},
    {Pyramid,23,9000,30,-1,-1,"magic_mushrooms"},
    {Pyramid,24,4000,50,-1,-1,"alms_house"},
    {Pyramid,29,9000,30,-1,-1,"magic_mushrooms"},
    {Pyramid,32,8000,30,-1,-1,"battle_academy"},
    {Pyramid,33,8000,30,-1,-1,"palace_of_dreams"},
    {Pyramid,48,3000,100,-1,-1,"potion_fountains"},
    {Pyramid,50,10000,20,-1,-1,"living_skull"},
    {Pyramid,51,10000,30,-1,-1,"market_of_time"},
    {Pyramid,52,5000,50,-1,-1,"artificer"},
    {Pyramid,57,6000,30,2,-1,"adventure_cave"},
    {Pyramid,62,10000,30,3,-1,"school_of_wizardry"},
    {Pyramid,65,10000,30,-1,-1,"emerald_tower"},
    {Pyramid,66,9000,40,-1,-1,"mirror"},
    {84,-1,-1,-1,5}, {88,0,-1,-1,6}, {89,-1,-1,-1,4}, {90,-1,-1,-1,3},
    {Scroll,1,-1,-1,6,96}, {Scroll,2,-1,-1,5,64}, {Scroll,3,-1,-1,4,48},
    {Scroll,4,5000,-1,3,32}, {Scroll,5,8000,-1,2,24}, {Scroll,6,12500,-1,1,16},
    {95,-1,-1,-1,2}, {97,-1,-1,-1,1}, {99,-1,-1,-1,1}, {100,-1,-1,-1,4},
    {102,-1,-1,-1,5}, {109,-1,-1,-1,4}, {112,-1,-1,-1,4},
    {Warehouse,0,2250,30,1}, {Warehouse,1,2500,30,1}, {Warehouse,2,2250,30,1},
    {Warehouse,3,2500,30,1}, {Warehouse,4,2500,30,1}, {Warehouse,5,2500,30,1},
    {Warehouse,6,6000,30,1}, {Warehouse,7,6000,30,1},
    {Academy,2,3000,50,-1,32}, {Academy,6,1500,50,2,32},
    {Guild,-1,1000,50,1}, {Guild,0}
};

// Object rows carry six bytes per mask. These buildings occupy the
// first three rows at most, with one trigger in the first row.
//
//   Black Tower      passable #    entrance E
//   #.######         .E......
//   ########         ........
//   ########         ........
struct Picture {
    int kind, variant;
    const char* name;
    int walk, visit, allowed, terrain, category=0;
};
constexpr Picture objects[] = {
    {Bank,21,"SANCT_WT.def",0x3f3fff,0x80,0x100,0x100},
    {Bank,24,"avmnsion.def",0x1fffff,0x40,0x1ff,0x0ff},
    {Bank,25,"avbone02.def",0x1f3fff,0x40,0x1ff,0x010},
    {Bank,26,"avredtwr.def",0xdfdfff,0x20,0x1ff,0x0ff},
    {Bank,27,"avblktwr.def",0xbfffff,0x40,0x1ff,0x0e3},
    {Bank,27,"avblktgr.def",0xbfffff,0x40,0x1ff,0x014},
    {Bank,27,"avblktsn.def",0xbfffff,0x40,0x1ff,0x008},
    {Bank,28,"avivtow1.def",0x3fffff,0x80,0x1ff,0x008},
    {Bank,28,"avivtow2.def",0x3fffff,0x80,0x1ff,0x002},
    {Bank,29,"avcmetry.def",0x1fffff,0x40,0x0c1,0x0c1},
    {Bank,29,"avcmetrs.def",0x1fffff,0x40,0x008,0x008},
    {Bank,29,"avcmetrh.def",0x1fffff,0x40,0x034,0x034},
    {Bank,30,"AVXbnk90.def",0x3fffff,0x80,0x1ff,0x0f7},
    {Bank,30,"AVXbnk9s.def",0x3fffff,0x80,0x1ff,0x008},
    {Bank,31,"AVXbnk80.def",0xbfffff,0x40,0x1ff,0x0ff},
    // The last six single-unit dwellings appear only in zobjcts.txt.
    {Dwelling,95,"ZAVG173.def",0x3f3fff,0x80,0x1ff,0x0ff},
    {Dwelling,96,"ZAVG192.def",0x3fffff,0x80,0x1ff,0x0ff},
    {Dwelling,97,"ZAVG193.def",0x3fffff,0x40,0x1ff,0x0ff},
    {Dwelling,98,"ZAVG194.def",0x3fffff,0x80,0x1ff,0x0ff},
    {Dwelling,99,"ZAVG195.def",0x1f1fff,0x40,0x1ff,0x0ff},
    {Dwelling,100,"ZAVG196.def",0x3fffff,0x40,0x1ff,0x0ff},
    {Warehouse,0,"avwrhswd.def",0x3fffff,0x80,0x1ff,0x0ff},
    {Warehouse,1,"avwrhsmc.def",0x3fffff,0x80,0x1ff,0x0ff},
    {Warehouse,2,"avwrhsor.def",0x3fffff,0x80,0x1ff,0x0ff},
    {Warehouse,3,"avwrhssf.def",0x3fffff,0x80,0x1ff,0x0ff},
    {Warehouse,4,"avwrhscr.def",0x3fffff,0x80,0x1ff,0x0ff},
    {Warehouse,5,"avwrhsgm.def",0x3fffff,0x80,0x1ff,0x0ff},
    {Warehouse,6,"avwrhsgl.def",0x3fffff,0x80,0x1ff,0x0ff},
    {Warehouse,7,"avwrhsmt.def",0x3fffff,0x80,0x1ff,0x0ff},
    {Academy,2,"AVSmgarn.def",0x1f1fff,0x40,0x1ff,0x0ff},
    {Academy,6,"AVXgazeb.def",0xbfffff,0x40,0x1ff,0x0ff}
};
constexpr Picture snow[] = {
    {38,0,"AVSidol0.def",0x7fffff,0x80,0x1ff,0x0f7},
    {38,0,"Z358O2.def",0x7fffff,0x80,0x1ff,0x008},
    {41,0,"AVSlibr0.def",0x0f3fff,0x40,0x1ff,0x0f7},
    {41,0,"Z358O3.def",0x0f3fff,0x40,0x1ff,0x008},
    {95,0,"AVXtvrn0.def",0x3fffff,0x40,0x1ff,0x0f7},
    {95,0,"Z358O7.def",0x3fffff,0x40,0x1ff,0x008},
    {100,0,"AVSgzbo0.def",0x7fffff,0x80,0x1ff,0x0f7},
    {100,0,"Z358O1.def",0x7fffff,0x80,0x1ff,0x008},
    {102,0,"Z358O6.def",0xbfffff,0x40,0x1ff,0x008},
    {103,0,"AvTCave.def",0x1fbfff,0x40,0x0ff,0x0f7},
    {103,0,"z358o5.def",0x1fbfff,0x40,0x0ff,0x008},
    {112,0,"AVMwndd0.def",0xbfffff,0x40,0x1ff,0x0f7},
    {113,0,"AVSwtch0.def",0xbfffff,0x40,0x1ff,0x0f7},
    {113,0,"Z358O4.def",0xbfffff,0x40,0x1ff,0x008}
};
constexpr Picture fixes[] = {
    {Pyramid,66,"sfzerk.def",0x3fffff,0x80,0x1ff,0x0ff,1},
    {25,0,"AVSutop0.def",0x8f830f,0x40,0x1ff,0x0f7},
    {25,0,"UtopiaSN.def",0x8f830f,0x40,0x1ff,0x008},
    {25,0,"UtopiaWt.def",0x8f830f,0x40,0x1ff,0x100},
    {35,0,"AVXhils0.def",0x3fffff,0x80,0x1ff,0x002},
    {35,0,"AVXhilm0.def",0x3fffff,0x80,0x1ff,0x010},
    {35,0,"AVXhilr0.def",0x3fffff,0x80,0x1ff,0x020},
    {35,0,"AVXhilu0.def",0x3fffff,0x80,0x1ff,0x040},
    {35,0,"AVXhill0.def",0x3fffff,0x80,0x1ff,0x080},
    {84,0,"AVXgyne0.def",0x1fffff,0x40,0x1ff,0x005},
    {84,0,"AVXgysw0.def",0x1fffff,0x40,0x1ff,0x010},
    {94,0,"AVXstbl1.def",0x3fffff,0x80,0x1ff,0x008},
    {96,0,"AVStmpl0.def",0x3fffff,0x40,0x1ff,0x0f7},
    {96,0,"AVStmpl1.def",0x3fffff,0x40,0x1ff,0x008},
    {104,0,"AVSuniv0.def",0x0f0f8f,0x40,0x1ff,0x0f7},
    {104,0,"AVSuniv1.def",0x0f0f8f,0x40,0x1ff,0x008},
    {108,0,"AVXtomb0.def",0x3fffff,0x80,0x1ff,0x0f7},
    {108,0,"AVXtomb1.def",0x3fffff,0x80,0x1ff,0x008}
};

void profile(const Book& b, const GenerationProfile& e, GenerationProfileResult& r)
{
    static_assert(std::size(definitions) <= std::size(GenerationProfileResult{}.definitions));
    r.expansionHeroes=b.has("extension_heroes") || b.has("advanced_classes");
    r.blocked[Prison]=1;
    r.mapLimit=e.mapLimit;
    r.zoneLimit=e.zoneLimit;
    r.snow=std::size(snow);
    r.fixes=std::size(fixes);
    r.count=0;
    for (const auto& d:definitions) {
        auto& key=r.definitions[r.count++];
        key={d.kind,d.variant,0,0};
        for (const auto& p:objects)
            key.pictures+=(p.kind==d.kind && p.variant==d.variant);
    }
}

const Picture* templateRow(const GenerationTemplate& e)
{
    if (e.source==TemplateSourceSnow && unsigned(e.index)<std::size(snow)) return &snow[e.index];
    if (e.source==TemplateSourceFixes && unsigned(e.index)<std::size(fixes)) return &fixes[e.index];
    if (e.source==TemplateSourceObject) {
        int n=e.index;
        for (const auto& p:objects)
            if (p.kind==e.kind && p.variant==e.variant && n--==0) return &p;
    }
    return nullptr;
}

void picture(const Book&, const GenerationTemplate& e, GenerationTemplateResult& r)
{
    r.use=0;
    if (e.configured) {
        if (e.valid) {
            r.picture=e.picture;
            r.use=1;
        }
        return;
    }
    const auto* p=templateRow(e);
    if (!p) return;
    auto& out=r.picture;
    label(out.name,p->name);
    out.kind=p->kind;
    out.variant=p->variant;
    out.category=p->category;
    out.flat=0;
    out.allowed=p->allowed;
    out.terrain=p->terrain;
    for (int i=0;i<6;++i) {
        out.walk[i]=i<3 ? (p->walk>>(16-8*i))&255 : 255;
        out.visit[i]=i==0 ? p->visit : 0;
    }
    r.use=1;
}

void heroes(const Book&, const GenerationHeroes& e, GenerationHeroesResult& r)
{
    for (int id=0;id<156;++id)
        r.allowed[id]=e.original ? e.classic[id] && (e.campaign || !e.special[id]) :
            e.campaign || (e.expansion[id] && !e.special[id]);
}

void seat(const Book&, const GenerationSeat& e, GenerationSeatResult& r)
{
    r.legal=e.legal & (e.original ? 0xff : 0x1ff);
    r.town=e.town;
    r.hero=-1;
    r.bonus=e.bonus;
    if (!e.saved) return;
    if (r.town<0 && unsigned(e.savedTown)<9 && (r.legal & (1<<e.savedTown)))
        r.town=e.savedTown;
    if (r.bonus==3 && unsigned(e.savedBonus)<=3)
        r.bonus=e.savedBonus;
    if (r.town>=0 && unsigned(e.savedHero)<156)
        r.hero=e.savedHero;
}

void selection(const Book&, const GenerationSelection& e, GenerationSelectionResult& r)
{
    int seats[9]{};
    for (int pos=0;pos<8;++pos) {
        if (unsigned(e.towns[pos])<9) seats[e.towns[pos]]|=1<<pos;
        r.chosen[pos]=-1;
    }
    for (int id=0;id<156;++id) {
        int mask=unsigned(e.classes[id])<18 ? seats[e.classes[id]/2] : 0;
        if (e.generated && !(e.roster[id] && e.preview[id])) mask=0;
        r.players[id]=mask & e.players[id];
    }

    // A live choice wins over any remembered one, even across seats.
    bool used[156]{};
    for (const int* choices : {e.chosen,e.remembered}) {
        for (int pos=0;pos<8;++pos) {
            const int id=choices[pos];
            if (r.chosen[pos]<0 && unsigned(id)<156 && !used[id] && (r.players[id] & (1<<pos))) {
                r.chosen[pos]=id;
                used[id]=true;
            }
        }
    }
}

void spells(const Book& b, const GenerationSpells& e, GenerationSpellsResult& r)
{
    // Travel gets its own scroll draw. Level seven excludes water
    // travel on landlocked maps, including from school-based boxes.
    enum { SummonBoat=0, ScuttleBoat=1, Fly=6, WaterWalk=7, DimensionDoor=8, TownPortal=9 };
    for (int id=0;id<70;++id) {
        int level=e.levels[id];
        if (!e.water && (id==SummonBoat || id==ScuttleBoat || id==WaterWalk)) level=7;
        else if (id==Fly || id==WaterWalk || id==DimensionDoor || id==TownPortal) level=6;
        const bool available=!e.disabled[id] && !bannedScroll(b,id) && level>=1;
        r.levels[id]=level;
        r.scrolls[id]=available && e.hasSchool[id] && level<=6;
        r.boxes[id]=available && level<=5;
    }
}

void residents(const Book&, const GenerationDwelling& e, GenerationDwellingResult& r)
{
    for (int i=0;i<4;++i)
        r.creatures[i]=i==0 || e.kind==GroupDwelling ? e.creatures[i] : -1;
    const int frames=e.frames>0 && e.frames<=e.limit ? e.frames : e.standard;
    r.frame=unsigned(e.frame)<unsigned(frames) ? e.frame : e.variant<frames ? e.variant : -1;
    r.imageFrame=unsigned(e.imageFrame)<=65535 ? e.imageFrame : 0;
}

void creatureDefaults(const Book& b, const CreatureDefaults& e, CreatureDefaultsResult& r)
{
    if (b.has("world_generation")) {
        r.tiers[creature::iceElemental]=2;
        r.tiers[creature::magmaElemental]=4;
        r.tiers[creature::energyElemental]=3;
    }
    if (e.generating) return;
    // Rank training grants a Centaur the use of its bow later.
    r.shots[creature::centaur]=e.ranks ? 0 : 12;
    if (e.ranks) r.shooters[creature::centaur]=1;
    r.shots[creature::centaurCaptain]=12;
}

bool dwellingEnabled(const Book& b, int variant)
{
    if (variant<80 || variant>100) return true;
    return b.has(variant<89 ? "elite_dwellings" : "wild_dwellings");
}

// A single dwelling uses its configured price per creature. The Conflux
// and Golem Factory use the mean weekly value over their four slots. Only
// the first resident determines which zone can take the building.
void offer(const Book& b, const GenerationOffer& e, GenerationOfferResult& r)
{
    std::fill(std::begin(r.prices),std::end(r.prices),-1);
    const auto& first=e.units[0];
    const bool single=e.kind==Dwelling;
    if (first.id<0 || first.town<-1 || first.town>=9 || (single && !dwellingEnabled(b,e.variant)))
        return;
    int64_t total=0;
    const int slots=single ? 1 : 4;
    for (int i=0;i<slots;++i) {
        const auto& unit=e.units[i];
        if (unit.id<0 || unit.town>=9) continue;
        const int64_t ai=single && e.value>=0 ? e.value : unit.value;
        const int64_t weekly=std::min<int64_t>(INT_MAX,ai*unit.growth);
        total+=weekly;
        if (unit.town>=0 && e.towns>0) {
            const int matching=e.counts[unit.town];
            total+=weekly*matching/e.towns+ai*(single ? matching : e.towns)/2;
        }
    }
    r.prices[first.town+1]=int(std::clamp<int64_t>(total/slots,-1,INT_MAX));
}

void row(const Book& b, const GenerationRow& e, GenerationRowResult& r)
{
    const auto& o=e.overrides;
    const bool configured=e.kind!=Seer &&
        (o.enabled>=0 || o.mapLimit>=0 || o.zoneLimit>=0 || o.value>=-1 || o.hasDensity);
    r.install=configured || e.extended || (e.variant==-1 && (e.commonMap>=0 || e.commonZone>=0));
    auto& v=r.values;
    v=e.inherited;
    const Definition* entry=nullptr;
    for (const auto& d:definitions)
        if (d.kind==e.kind && d.variant==e.variant) {
            entry=&d;
            r.install=1;
            v.enabled&=d.enabled;
            if (d.zone>=0) v.zoneLimit=d.zone;
            if (d.map>=0) v.mapLimit=d.map;
            if (d.value>=0) v.value=d.value;
            if (d.density>=0) v.density=d.density;
            break;
        }

    // A linked site rule may request scattering for another existing
    // Pyramid subtype. Give it a normal draw without a numeric WoG option.
    const bool site=e.kind==Pyramid && e.variant>0;
    if (site && !entry && e.optionValue) {
        r.install=1;
        if (v.value<0) v.value=5000;
        if (v.density<0) v.density=50;
    }
    if (configured) {
        if (o.enabled>=0) v.enabled=o.enabled!=0;
        if (o.mapLimit>=0) v.mapLimit=o.mapLimit;
        if (o.zoneLimit>=0) v.zoneLimit=o.zoneLimit;
        if (o.value>=-1) v.value=o.value;
        if (o.hasDensity) v.density=o.density;
    }
    r.perKind=v.zoneLimit>=0;
    if (v.mapLimit<0) v.mapLimit=e.commonMap;
    if (v.zoneLimit<0) v.zoneLimit=e.commonZone;
    if (e.kind==GroupDwelling && e.variant>=0 && v.value<0) {
        int64_t sum=0;
        for (int amount:e.creatureValues) sum+=amount;
        v.value=int(std::min<int64_t>(INT_MAX,sum));
    }

    // The generator already has every standard single-unit dwelling.
    // In particular, adding 80..100 again would give each two chances.
    r.order=GenerationOrderOrdinary;
    if (e.kind==Dwelling && !dwellingEnabled(b,e.variant)) {
        r.install=1;
        v.enabled=0;
    } else if (e.kind==Scroll && e.variant==6) {
        r.order=GenerationOrderLast;
    } else if (e.variant>=0 && e.pictured) {
        if (site) {
            if (e.optionValue || (entry && entry->owner && b.has(entry->owner)))
                r.order=GenerationOrderExtra;
        } else if (e.kind==Bank && e.variant>=11 && e.variant<=20) {
            if (b.has("wild_banks")) r.order=GenerationOrderExtra;
        } else if ((entry && (e.kind==Bank || e.kind==GroupDwelling ||
                              e.kind==Warehouse || e.kind==Academy || e.kind==Guild)) ||
                   (e.extended && (v.value>0 || v.density>0))) {
            r.order=GenerationOrderExtra;
        }
    }
}

int page(int kind, int subtype)
{
    enum { Places, Learning, Income, Banks, Dwellings, Prisons, Landmarks, Treasure, Boxes };
    switch (kind) {
    case 7: case 13: case 14: case 22: case 28: case 30: case 31: case 35: case 38: case 48:
    case 49: case 51: case 56: case 57: case 58: case 60: case 64: case 78: case 80: case 94:
    case 95: case 96: case 97: case 99: case 105: case 106: case 108: case 110: case Guild:
        return Places;
    case 2: case 4: case 23: case 32: case 41: case 47: case 61: case 81: case 88: case 89:
    case 90: case 92: case 100: case 102: case 104: case 107: case 113:
        return Learning;
    case 39: case 55: case 109: case 112: case Warehouse: return Income;
    case Bank: case 24: case 25: case 84: case 85: return Banks;
    case Dwelling: case GroupDwelling: return Dwellings;
    case Prison: return Prisons;
    case Pyramid: return subtype ? Landmarks : Learning;
    case Academy: return subtype==2 || subtype==6 ? Learning : Places;
    case 12: case 29: case 76: case 79: case 82: case 86: case 101: return Treasure;
    case 6: return Boxes;
    default: return -1;
    }
}

void edit(const Book&, const GenerationEdit& e, GenerationEditResult& r)
{
    const auto& v=e.values;
    r.page=page(e.kind,e.subtype);
    r.enabled=v.enabled;
    r.mapLimit=v.mapLimit;
    r.zoneLimit=v.zoneLimit;
    r.value=v.value;
    r.density=v.density;
    r.extraRolls=0;
    if (e.mode==GenerationModeRoll) {
        // The host previews seven words from the settings stream. Only
        // a nonzero multiplier consumes its corresponding shift word.
        r.enabled=e.rolls[0]&1;
        r.mapLimit=v.mapLimit>100 ? e.rolls[1]%100 : e.rolls[1]%std::max(v.mapLimit,2);
        r.zoneLimit=v.zoneLimit>100 ? e.rolls[2]%100/2 : e.rolls[2]%std::max(v.zoneLimit,2);
        int next=3;
        const auto amount=[&](int original) {
            const int base=std::max(2,original);
            const int factor=e.rolls[next++]%15;
            if (!factor) return base;
            const int shift=e.rolls[next++]%5;
            return int(std::min<int64_t>(INT_MAX,(int64_t(base)*factor)>>shift));
        };
        r.value=amount(v.value);
        r.density=amount(v.density);
        r.extraRolls=next-5;
    }
    if (e.mode!=GenerationModeGenerate) {
        r.mapLimit=std::clamp(r.mapLimit,0,std::max(e.typeLimit,0));
        r.zoneLimit=std::clamp(r.zoneLimit,0,r.mapLimit);
    }
    if (!r.mapLimit || !r.zoneLimit || !r.density || r.density<-1) r.enabled=0;
    r.value=std::max(-1,r.value);
    r.density=std::clamp(r.density,-1,99999);
}
}

void generation(Book& b)
{
    b.system("world_generation",profile,picture,heroes,seat,selection,spells,offer,row,edit);
    // Portraits are also needed for dwellings added to authored maps.
    if (!b.installed.empty()) b.add("dwelling_portraits",residents);
    if (b.has("world_generation") || persistentRanks(b)) b.add("creature_defaults",creatureDefaults);
}
}
