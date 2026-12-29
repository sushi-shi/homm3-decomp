#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "creaturetype.h"
#include "armygrp.h"
#include "artifact.h"
#include "mapcell.h"
#include "creature_bank_types.h"
#include "events.h"
#include "text.h"
#include "textresource.h"
#include "spelldefs.h"
#include "sskilltraits.h"
#include "era_fate.h"
#include "philai.h"
#include "advmgr.h"
#include "misc.h"
#include "kb.h"
#include "winmgr.h"
#include "era.h"
#include "era_rule_orders.h"
#include "era_rule_sites.h"
#include "era_abyss.h"
#include "era_achievements.h"
#include "era_career.h"
#include "era_cave.h"
#include "era_officers.h"
#include "era_beasts.h"
#include "era_cells.h"
#include "era_neutral.h"
#include "era_enhancement.h"
#include "era_human_ai.h"
#include "era_sites.h"
#include "era_skills.h"
#include "era_landmarks.h"
#include "era_options.h"
#include "era_sorcery.h"
#include "era_changes.h"
#include "era_charter.h"
#include "era_creatures.h"
#include "era_dialog.h"
#include "era_frame.h"
#include "era_demolition.h"
#include "era_lang.h"
#include "era_shop.h"
#include "era_window.h"
#include "era_spell_market.h"
#include "era_visits.h"
#include "era_map_names.h"
#include "era_commanders.h"
#include "era_magic.h"
#include "module_memory.h"
#include "state.h"

#include <limits.h>
#include <string.h>
#include <string>
#include <vector>

extern const TTextResource* AdventureEventText;

namespace Era {
bool snapshotVisit(Adventure& v, const hero& visitor, const type_point& p,
                   bool human, int origin, int object, int subtype)
{
    if (!snapshotWallet(v.wallet, visitor.playerOwner) || !snapshotArmy(v.army, visitor))
        return false;
    v.object = object;
    v.subtype = subtype;
    v.x = p.x;
    v.y = p.y;
    v.z = p.z;
    v.origin = origin;
    v.human = human;
    v.hero = visitor.id;
    v.level = visitor.Level;
    v.day = gpGame->get_current_turn();
    v.week = (gpGame->month - 1) * 4 + gpGame->week;
    return true;
}

namespace {

// Diplomacy reports only an outcome and a square. Keep the receiver
// on the visit stack so a nested battle cannot replace its caller.
AdventureVisit* s_visit;

// The site masks include the high bit for a hero's 32nd visit.
u32 usedPlaces(const hero& who, int object)
{
    switch (object) {
    case ARENA: return who.ArenaFlags;
    case DEFENSE_TOWER: return who.DefenseTowerFlags;
    case GARDEN_OF_REVELATION: return who.GardenOfRevelationFlags;
    case LIBRARY: return who.LibraryFlags;
    case MAGIC_SCHOOL: return who.MagicSchoolFlags;
    case MERC_CAMP: return who.MercCampFlags;
    case POWER_SCHOOL: return who.PowerSchoolFlags;
    case WAR_SCHOOL: return who.WarSchoolFlags;
    }
    return 0;
}

bool shrineKind(int kind)
{
    return kind == SHRINE1 || kind == SHRINE2 || kind == SHRINE3;
}

bool market(const NewmapCell& cell)
{
    return cell.type == AbyssPlace && cell.objectIndex == SpellMarket;
}

bool numbered(const NewmapCell& cell)
{
    return cell.type == AbyssPlace &&
        (cell.objectIndex == Colosseum || cell.objectIndex == Gazebo || cell.objectIndex == SpellMarket);
}

bool hasLink(const NewmapCell& cell)
{
    return numbered(cell) || cell.type == LITH_TWOWAY;
}

bool snapshot(Adventure& v, const hero& visitor, const NewmapCell& cell, const type_point& p,
              bool human, int origin)
{
    return snapshotVisit(v,visitor,p,human,origin,cell.type,cell.objectIndex);
}

void copyText(char* out, int size, const char* text)
{
    if (text) {
        strncpy(out, text, size - 1);
        out[size - 1] = 0;
    }
}

void spellFact(AdventureSpell& out, const hero& visitor, int spell, bool value)
{
    if (unsigned(spell) >= kNumSpells)
        return;
    out.id = spell;
    out.level = akSpellTraits[spell].m_level;
    out.known = visitor.is_in_spellbook(SpellID(spell));
    if (value)
        out.value = AI_get_spell_value(&visitor, SpellID(spell));
    copyText(out.name, sizeof(out.name), akSpellTraits[spell].m_name);
}

// A lesson comes from the live object. A right click has an observer but
// need not have a selected hero, so only expose the subject and seen bit.
void describeLesson(AdventureOffer& e, const NewmapCell& cell, const hero* visitor)
{
    if (!cell.is_trigger || cell.object_type_index < 0)
        return;
    SiteLesson& lesson = e.lesson;
    int id;
    switch (cell.GetScholarAward()) {
    case const_scholar_primary_skill:
        id = cell.GetScholarPrimarySkill();
        if (unsigned(id) >= kNumPrimarySkills)
            return;
        lesson.kind = SubjectPrimary;
        copyText(lesson.name,sizeof(lesson.name),gStatNames[id]);
        if (visitor)
            lesson.full = visitor->GetStoredPrimarySkill(id) >= (archRepairs() ? 255 : 127);
        break;
    case const_scholar_secondary_skill:
        id = cell.GetScholarSecondarySkill();
        if (unsigned(id) >= kNumSecSkills)
            return;
        lesson.kind = SubjectSecondary;
        copyText(lesson.name,sizeof(lesson.name),akSSkillTraits[id].m_name);
        if (visitor) {
            lesson.mastery = visitor->SSLevel[id];
            lesson.full = visitor->numSSs >= maxSkills();
        }
        break;
    case const_scholar_spell:
        id = cell.GetScholarSpell();
        if (unsigned(id) >= kNumSpells)
            return;
        lesson.kind = SubjectSpell;
        copyText(lesson.name,sizeof(lesson.name),akSpellTraits[id].m_name);
        if (visitor)
            spellFact(e.spells[0],*visitor,id,false);
        break;
    default:
        return;
    }
    lesson.topic = id;
    e.used = (read(ScholarSeen,cell.object_type_index) & (1 << e.visit.wallet.player)) != 0;
    if (visitor) {
        lesson.human = gpGame->IsHuman(visitor->playerOwner);
        lesson.discount = discount(visitor);
        lesson.blocked = fated(visitor,ScholarForbidden);
    }
}

void describeHut(SiteLesson& lesson, const hero& h, int skill, bool human)
{
    if (unsigned(skill) >= kNumSecSkills)
        return;
    lesson.kind = SubjectSecondary;
    lesson.topic = skill;
    lesson.human = human;
    lesson.mastery = h.SSLevel[skill];
    lesson.full = learnedSkills(&h) >= maxSkills();
    copyText(lesson.name,sizeof(lesson.name),akSSkillTraits[skill].m_name);
}

bool prepareCompanion(Commander& result, hero& h, const CompanionLesson& pupil,
                      const NewmapCell& cell, int topic, const AdventureChange& change)
{
    CompanionLesson live = {0};
    if (!describeCompanion(live,&h,result) || memcmp(&live,&pupil,sizeof(live)))
        return false;
    const int skill = change.trait;
    if (change.training == LessonGrantRevive) {
        if (cell.type != SANCTUARY || live.status != PupilDead || change.mark || skill)
            return false;
        result.status = 1;
        return true;
    }
    const bool hut = cell.type == WITCH_HUT && topic >= 0;
    if (!hut) {
        if (!isPowerStone(&cell))
            return false;
        if (change.mark == VisitMarkStone) {
            if (live.status != PupilAlive)
                return !change.training && !skill;
            if (change.training != LessonGrantBoost || live.enhanced || skill >= 4 ||
                result.stones[skill] > 100000-change.points)
                return false;
            result.stones[skill] += change.points;
            return true;
        }
        if (change.mark != VisitMarkSpentStone || !live.enhanced || live.status != PupilAlive)
            return false;
        if (!change.training)
            return !skill; // All eligible skills or abilities were already learned.
    }
    if (live.status != PupilAlive)
        return false;
    if (change.training == LessonGrantAbility) {
        const int bit = 1 << skill;
        if (result.abilities & bit)
            return false;
        result.abilities |= bit;
        return true;
    }
    if (change.training != LessonGrantRank || skill >= 6 || live.skills[skill] >= 5 ||
        (hut && (live.lessons & (1 << topic))))
        return false;
    int count = 0;
    for (int i = 0; i < 6; ++i)
        if (live.skills[i] > 0)
            ++count;
    if (!live.skills[skill] && count >= live.limit)
        return false;
    if (skill == 4)
        result.resistanceRank = result.skills[skill]+1;  // CO:S6
    ++result.skills[skill];
    if (hut)
        result.lessons |= 1 << topic;
    return true;
}

bool sameLesson(const AdventureOffer& offer, const hero& h, const NewmapCell& cell, const AdventureChange& change)
{
    AdventureOffer now = {{0}};
    now.visit.wallet.player = h.playerOwner;
    describeLesson(now,cell,&h);
    const SiteLesson& subject = now.lesson;
    if (subject.kind == SubjectNone || subject.kind != offer.lesson.kind ||
        subject.topic != offer.lesson.topic || subject.mastery != offer.lesson.mastery ||
        subject.full != offer.lesson.full || subject.discount != offer.lesson.discount ||
        subject.blocked || subject.human != offer.lesson.human ||
        now.spells[0].level != offer.spells[0].level || now.spells[0].known != offer.spells[0].known)
        return false;
    if (change.mark == VisitMarkSeen)
        return true;
    if (change.promote != (subject.kind == SubjectSecondary) ||
        change.teach != (subject.kind == SubjectSpell ? 1 : 0))
        return false;
    for (int i=0; i<4; ++i)
        if (change.primary[i] != int(subject.kind == SubjectPrimary && i == subject.topic))
            return false;
    return !change.promote || (subject.mastery < eMasteryExpert && (subject.mastery || !subject.full));
}

// Engine ratios travel as ten-thousandths. Prices and the points being
// valued belong to the offer, so changing either needs no new host code.
int rate(double value)
{
    if (value <= 0)
        return 0;
    return value >= INT_MAX / 10000.0 ? INT_MAX : int(value * 10000.0 + 0.5);
}

// Only the entrance carries the weekly charge and the visitor mask.
// A side tile still shows the rule once this player knows it.
void describeCover(AdventureOffer& e, const NewmapCell& cell)
{
    const Adventure& v = e.visit;
    const int player = v.wallet.player;
    if (unsigned(player) >= kNumPlayers || !veil())
        return;
    if (cell.is_trigger && cell.object_type_index >= 0) {
        const int id = cell.object_type_index;
        e.used = read(CoverWeek,id) == v.week;
        e.seen = (read(CoverVisitors,id) & (1 << player)) != 0;
    }
    e.known = read(CoverKnown,player) != 0;
    if (unsigned(v.hero) < kNumHeroes) {
        const int expiry = read(CoverExpiry,v.hero);
        e.remaining = expiry > v.day ? expiry - v.day : 0;
    }
}

bool describe(AdventureOffer& e, const hero& visitor, const NewmapCell& cell,
              const type_point& p, bool human, int origin, bool value)
{
    if (!snapshot(e.visit, visitor, cell, p, human, origin))
        return false;
    e.spells[0].id = e.spells[1].id = -1;
    e.book = visitor.IsWieldingArtifact(eArtifactSpellbook);
    e.wisdom = visitor.SSLevel[eSecSkillWisdom];
    e.freeSpell = siteSpell(&cell);
    const bool permanent = value && cell.type == PYRAMID &&
        (cell.objectIndex == 9 || cell.objectIndex == 24 || cell.objectIndex == 32 || cell.objectIndex == 62);
    for (int i = 0; i < 4; ++i)
        e.primary[i] = permanent ? innateSkill(&visitor,i) : visitor.GetStoredPrimarySkill(i);
    if (shrineKind(cell.type))
        spellFact(e.spells[0], visitor, cell.GetShrineSpell(), value);
    if (cell.type == SCHOLAR)
        describeLesson(e,cell,&visitor);
    if (cell.type == COVER_OF_DARKNESS)
        describeCover(e,cell);
    if (cell.type == WITCH_HUT)
        describeHut(e.lesson,visitor,cell.get_witch_skill(),human);
    if (value && cell.type == PYRAMID && (cell.objectIndex == 32 || cell.objectIndex == 62)) {
        // Both schools save the skill of the day in the low five bits.
        const int stock = read(LandmarkState,tile(p)*8+1);
        const int skill = stock & 31;
        if (stock && skill < kNumSecSkills) {
            SiteLesson& subject = e.lesson;
            subject.kind = SubjectSecondary;
            subject.topic = skill;
            subject.mastery = visitor.SSLevel[skill];
            subject.full = learnedSkills(&visitor) >= maxSkills();
            copyText(subject.name,sizeof(subject.name),akSSkillTraits[skill].m_name);
        }
        e.experienceValue = rate(visitor.turnExperienceToRVRatio);
        e.experienceIncrement = visitor.GetExperienceIncrement();
        e.goldValue = rate(gpGame->player[visitor.playerOwner].ai.resource_value[GOLD]);
    }
    if (cell.type == TRAINING_GROUNDS)
        e.used = (visitor.TrainingGroundFlags & (1UL << cell.GetItemId())) != 0;
    if (cell.type == TREASURE_CHEST && !cell.objectIndex && !cell.TreasureIsArtifact()) {
        e.experienceFactor = rate(visitor.GetExperienceBonusFactor());
        if (value) {
            e.experienceValue = rate(visitor.turnExperienceToRVRatio);
            e.goldValue = rate(gpGame->player[visitor.playerOwner].ai.resource_value[GOLD]);
        }
    }
    if (!numbered(cell))
        return true;
    if (unsigned(cell.extraInfo) >= 32768)
        return false;
    e.used = read(market(cell) ? MarketVisit : AbyssVisit, abyssVisitKey(cell, visitor.id)) != 0;
    if (value)
        e.goldValue = rate(gpGame->player[visitor.playerOwner].ai.resource_value[GOLD]);
    if (market(cell)) {
        for (int shelf = 0; shelf < 2; ++shelf)
            spellFact(e.spells[shelf], visitor, marketSpell(&cell, shelf), value);
    } else {
        e.experienceFactor = rate(visitor.GetExperienceBonusFactor());
        if (value) {
            e.experienceValue = rate(visitor.turnExperienceToRVRatio);
            e.experienceIncrement = visitor.GetExperienceIncrement();
        }
    }
    return true;
}

bool allowedSpell(int spell)
{
    return spell != eSpellTitansLightningBolt && !gpGame->m_spellDisabledInfo[spell] && !optionBan(spell);
}

void describeArtifact(AdventureUse& e, const hero& visitor, const NewmapCell& cell)
{
    e.goods.kind = GoodsArtifact;
    e.goods.artifact = cell.GetArtifactIndex();
    e.seed = scriptSeed();
    e.luck = visitor.SSLevel[eSecSkillLuck];
    for (int i = 0; i < kNumSpells; ++i) {
        e.catalog.allowed[i] = allowedSpell(i) &&
            (e.goods.artifact != eArtifactSpellbook || !visitor.is_in_spellbook(SpellID(i)));
        e.catalog.levels[i] = akSpellTraits[i].m_level;
        if (e.offer.visit.human)
            copyText(e.catalog.names[i], sizeof(e.catalog.names[i]), akSpellTraits[i].m_name);
    }
}

void message(AdventureUse& e, int index, const char* text)
{
    copyText(e.messages[index], sizeof(e.messages[index]), text);
}

void describeText(AdventureUse& e, const NewmapCell& cell)
{
    if (cell.type == TREASURE_CHEST && !cell.objectIndex && AdventureEventText)
        message(e,0,(*AdventureEventText)[ADV_EVENT_TEXT_TREASURE_GOLD_OR_EXPERIENCE]);
    if (shrineKind(cell.type)) {
        if (AdventureEventText) {
            message(e,0,(*AdventureEventText)[ADV_EVENT_TEXT_SHRINE1_PREFIX + cell.type - SHRINE1]);
            message(e,1,(*AdventureEventText)[ADV_EVENT_TEXT_SHRINE_SPELL_KNOWN_SUFFIX]);
            message(e,2,(*AdventureEventText)[ADV_EVENT_TEXT_SHRINE_NO_SPELLBOOK_SUFFIX]);
            message(e,4,(*AdventureEventText)[ADV_EVENT_TEXT_SHRINE_NO_WISDOM_SUFFIX]);
        }
        if (cell.objectIndex > 0 && cell.type != SHRINE3) {
            const std::string prefix = placeKey(cell.type, cell.objectIndex) + ".text.";
            const std::string key = prefix + "visit";
            const char* visit = findModText(key);
            if (visit && key != visit)
                message(e,0,visit);
            if (cell.type == SHRINE2) {
                const std::string level = prefix + "level";
                const char* text = findModText(level);
                message(e,3,text ? text : level.c_str());
            }
        }
    } else if (market(cell)) {
        const char* const names[] = { "visit", "noSpells", "noMoney", "noWisdom", "noSpellBook", "learned", "visited" };
        const std::string prefix = placeKey(cell.type, cell.objectIndex) + ".text.";
        copyText(e.title, sizeof(e.title), marketName(&cell));
        for (int i = 0; i < 7; ++i) {
            const std::string key = prefix + names[i];
            const char* text = findModText(key);
            message(e,i,text ? text : key.c_str());
        }
    } else if (numbered(cell)) {
        copyText(e.title, sizeof(e.title), abyssName(cell.type, cell.objectIndex));
        for (int i = 0; i < 3; ++i)
            message(e,i,abyssMessage(cell.objectIndex, i));
    }
}

bool validIcon(const Picture& icon)
{
    return icon.kind == -1 || validDialogPicture(icon.kind,icon.id);
}

int show(const AdventureUseResult& r, int type, int special = NORMAL_DIALOG_NO_SPECIAL)
{
    if (r.badge) {
        const int kind = havePicture("of a Power Stone","Dlg_NPC2.def",true) ? RES_COMMANDER_SKILL : -1;
        PictureWords words;
        words.add(RES_COMMANDER_SKILL,r.badge,r.caption,r.hint);
        NormalDialog(r.text,type,DIALOG_CENTER,DIALOG_CENTER,kind,r.badge);
        return gpWindowManager->dialogReturn;
    }
    NormalDialog(r.text, type, DIALOG_CENTER, DIALOG_CENTER, r.pictures[0].kind, r.pictures[0].id,
                 r.pictures[1].kind, r.pictures[1].id, special, 0, r.pictures[2].kind, r.pictures[2].id);
    return gpWindowManager->dialogReturn;
}

void see(NewmapCell& cell, int player)
{
    if (cell.type == SCHOLAR) {
        const int id = cell.object_type_index;
        store(ScholarSeen,id,read(ScholarSeen,id) | (1 << player));
        return;
    }
    const GlobalInfoFlags flags[] = { Shrine1Info, Shrine2Info, Shrine3Info };
    gpGame->SetInfoFlag(flags[cell.type - SHRINE1], player);
    cell.SetCellVisited(player);
}

} // namespace

bool quoteAdventure(AdventureGoods& out, const hero& h, const NewmapCell& cell, const type_point& p,
                    bool human, int origin, bool follow)
{
    AdventureQuote e = {{0}};
    if (!plugins() || unsigned(h.id) >= kNumHeroes || !snapshot(e.visit,h,cell,p,human,origin))
        return false;
    AdventureGoods& goods = e.goods;
    goods.resource = -1;
    goods.unit = 1;
    if (cell.type == TREASURE_CHEST && !cell.objectIndex && !cell.TreasureIsArtifact()) {
        goods.kind = GoodsChest;
        goods.resource = GOLD;
        goods.unit = 500;
        goods.limit = 15;
        goods.original = cell.treasure_info.gold_amount;
        e.progress = read(Achievements,h.id * 16 + TreasureHunter);
    } else if (cell.type == RESOURCE || cell.type == CAMPFIRE) {
        const bool fire = cell.type == CAMPFIRE;
        goods.kind = fire ? GoodsFire : GoodsPile;
        goods.resource = cachedMithril(&cell) ? NUM_RESOURCES :
            fire ? int(cell.GetCampfireResource()) : int(cell.objectIndex);
        if (unsigned(goods.resource) > NUM_RESOURCES)
            return false;
        goods.original = pileSize(&cell);
        goods.unit = goods.resource == GOLD ? GOLD_PER_PILE_UNIT : 1;
        goods.limit = fire ? SHRT_MAX : cell.IsCustomized() ? (1 << 19)-1 : INT_MAX / goods.unit;
        e.progress = read(Achievements,h.id * 16 + Collector);
    } else if (cell.type == CREATURE_BANK) {
        goods.kind = GoodsBank;
        goods.resource = GOLD;
        goods.original = cell.get_creature_bank().resources[GOLD];
        goods.limit = INT_MAX;
    }
    if (goods.original < 0 || goods.original > goods.limit)
        return false;
    goods.quantity = goods.original;
    goods.movement = max(0,int(h.currMobility));
    goods.saved = read(StepStart,h.id);
    e.classes = advancedClasses() && unsigned(h.hero_class) < kNumHeroClasses;
    if (e.classes)
        adventurer(&h,e.leader);
    e.computer = !gpGame->IsHuman(h.playerOwner);
    e.difficulty = gpGame->sSetup.difficulty;
    e.sorcery = h.SSLevel[eSecSkillSorcery];
    e.wealthy = read(HermitWealth,h.id) >= 3;
    e.month = max(1,int(gpGame->month));
    e.notices = human && goods.kind == GoodsPile && showMessage(h.playerOwner,SorceryNotice);
    e.follow = follow;
    copyText(e.name,sizeof(e.name),h.name);

    // Every increase is in the units of the object. Additions reserved
    // for pickup cannot be multiplied by a later listener.
    int pending = 0;
    Listener listener;
    for (bool more = firstListener(onAdventureQuote,listener); more; more = nextListener(listener)) {
        AdventureQuoteResult r = {0};
        if (!emitOne(listener,e,r))
            continue;
        if ((r.refund && (goods.saved < goods.movement || r.refund > goods.saved-goods.movement-goods.refund)) ||
            ((r.increase || r.atPickup) && goods.kind == GoodsNone)) {
            rejectRequest(listener,"invalid offer increase or travel refund");
            continue;
        }
        goods.refund += r.refund;
        goods.quantity += min(r.increase,goods.limit-goods.quantity);
        pending += min(r.atPickup,goods.limit-pending);
        if (r.prompt[0])
            copyText(goods.prompt,sizeof(goods.prompt),r.prompt);
        if (r.notice[0]) {
            copyText(goods.notice,sizeof(goods.notice),r.notice);
            goods.noticeAmount = goods.quantity * goods.unit;
        }
    }
    goods.quantity += min(pending,goods.limit-goods.quantity);
    out = goods;
    return true;
}

// A committed pickup uses the same quantity that EraseObj records.
// A bank or fire keeps the increased stock for Complete to distribute.
static void applyGoods(hero& h, NewmapCell& cell, const AdventureGoods& goods)
{
    if (goods.refund)
        h.currMobility = goods.movement + goods.refund;
    if (goods.kind == GoodsPile || goods.quantity != goods.original) {
        if (goods.kind == GoodsFire || goods.kind == GoodsPile)
            setPile(&cell,goods.quantity);
        if (goods.kind == GoodsChest)
            cell.treasure_info.gold_amount = goods.quantity;
        if (goods.kind == GoodsBank)
            cell.get_creature_bank().resources[GOLD] = goods.quantity;
    }
}

void priceApproach(hero& h, NewmapCell& cell, const type_point& p, bool human, int origin, bool follow)
{
    AdventureGoods goods = {0};
    if (quoteAdventure(goods,h,cell,p,human,origin,follow))
        applyGoods(h,cell,goods);
}

AdventureVisit::AdventureVisit(const hero& h, const NewmapCell& cell, const type_point& point,
                               bool human, bool adjacent)
    : m_actor(MemoryActor::forHero(h.id,h.playerOwner)), m_outer(s_visit),
      m_resolution(MonsterPending), m_unit(-1), m_count(0), m_gift(-1), m_claimed(false),
      m_standardMonster(cell.type == MONSTER && !cell.IsCustomized()),
      m_id(h.id), m_player(h.playerOwner),
      m_x(point.x), m_y(point.y), m_z(point.z), m_kind(cell.type), m_subtype(cell.objectIndex),
      m_instance(cell.is_trigger ? int(cell.object_type_index) : -1),
      m_number(hasLink(cell) ? cell.extraInfo : -1), m_origin(adjacent ? 1 : m_outer ? 2 : 0),
      m_outcome(OutcomeNormal), m_choice(0), m_beforeMana(h.mana), m_amount(-1),
      m_day(gpGame ? gpGame->get_current_turn() : 0),
      m_active(plugins() && unsigned(h.id) < kNumHeroes && unsigned(h.playerOwner) < kNumPlayers),
      m_human(human), m_pickup(false), m_phase(Opening), m_flags(0),
      m_mine(-1), m_owner(-1), m_spell(-1), m_skill(-1), m_mastery(0), m_town(-1),
      m_book(false), m_known(false), m_stocked(false), m_market(false)
{
    s_visit = this;
    if (!m_active)
        return;
    if (m_kind == MONSTER && (Rules::available(Rules::EncounterEnd) || handles(onAdventureEnd))) {
        m_unit = cell.objectIndex;
        m_count = cell.monster_info.qty;
    }
    m_flags = usedPlaces(h,m_kind);
    m_market = isMarketOfTime(&cell);
    if (m_kind == DRAGON_CITY || m_kind == CREATURE_BANK) {
        m_stocked = !cell.creature_bank_info.empty;
    } else if (shrineKind(m_kind)) {
        m_spell = cell.GetShrineSpell();
        m_book = h.IsWieldingArtifact(eArtifactSpellbook);
        m_known = unsigned(m_spell) < kNumSpells && h.is_in_spellbook(SpellID(m_spell));
    } else if (m_kind == MINE && unsigned(cell.extraInfo) < gpGame->minePool.size()) {
        m_mine = cell.extraInfo;
        m_owner = gpGame->minePool[m_mine].playerOwner;
    } else if (m_kind == WITCH_HUT && unsigned(cell.get_witch_skill()) < kNumSecSkills) {
        m_skill = cell.get_witch_skill();
        m_mastery = h.SSLevel[m_skill];
    } else if (m_kind == TOWN) {
        const int town = gpGame->GetTownId(point.x,point.y,point.z);
        if (unsigned(town) < gpGame->townPool.size())
            m_town = gpGame->GetTown(town)->townType;
    }
}

AdventureVisit::~AdventureVisit()
{
    s_visit = m_outer;
}

// Snapshot the gift before EraseObj removes its map entry. Accept a
// single result for this square, including a recruit dismissed immediately.
void resolveMonsters(MonsterOutcome outcome, const type_point& point)
{
    AdventureVisit* v = s_visit;
    if (!v || !v->m_active || v->m_phase != AdventureVisit::AtSite || v->m_kind != MONSTER ||
        v->m_resolution != MonsterPending || !v->m_actor.sameMap() ||
        v->m_x != point.x || v->m_y != point.y || v->m_z != point.z)
        return;
    v->m_resolution = outcome;
    v->m_gift = monsterGiftAt(point);
}

bool AdventureVisit::same(const NewmapCell& cell) const
{
    return cell.type == m_kind && cell.objectIndex == m_subtype &&
        (cell.is_trigger ? int(cell.object_type_index) : -1) == m_instance &&
        (!hasLink(cell) || cell.extraInfo == m_number) &&
        (m_kind != WITCH_HUT || cell.get_witch_skill() == m_skill);
}

bool AdventureVisit::refresh(hero*& visitor, NewmapCell*& cell, bool requireObject) const
{
    if (!m_active)
        return true;
    if (!m_actor.current())
        return false;
    visitor = gpGame->GetHero(THeroID(m_id));
    cell = gpGame->get_cell(type_point(m_x,m_y,m_z));
    return visitor && visitor->playerOwner == m_player && cell && (!requireObject || same(*cell));
}

bool AdventureVisit::resume(hero*& h, NewmapCell*& cell, bool requireObject)
{
    if (!m_active || m_actor.current())
        return refresh(h,cell,requireObject);
    if (!m_actor.sameMap() || gpGame->get_current_turn() != m_day)
        return false;
    const MemoryActor survivor = MemoryActor::forHero(m_id,m_player);
    if (!survivor.current())
        return false;
    NewmapCell* target = gpGame->get_cell(type_point(m_x,m_y,m_z));
    if (!target || (requireObject && !same(*target)))
        return false;
    m_actor = survivor;
    return refresh(h,cell,requireObject);
}

bool AdventureVisit::preparePile(hero*& h, NewmapCell*& cell)
{
    if (!refresh(h,cell) || cell->type != RESOURCE || !prepareResourcePile(cell))
        return false;
    // A hand-placed Mithril pickup is converted to another resource
    // when the option is off. This is the one authorized type change.
    m_subtype = cell->objectIndex;
    return true;
}

void AdventureVisit::approach(hero& h, NewmapCell& cell, bool follow) const
{
    // Ordinary pickups are priced in use(), after any fight or consent.
    if (m_kind == RESOURCE || (m_kind == TREASURE_CHEST && !m_subtype && !cell.TreasureIsArtifact()))
        return;
    if (m_active && m_actor.current() && same(cell))
        priceApproach(h,cell,type_point(m_x,m_y,m_z),m_human,m_origin,follow);
}

void AdventureVisit::refuse()
{
    m_outcome = OutcomeRefused;
}

namespace {
bool marketplace(const NewmapCell& cell)
{
    return cell.type == TOWN && unsigned(cell.extraInfo) < gpGame->townPool.size() &&
        gpGame->GetTown(cell.extraInfo)->HasBuilding(MARKETPLACE_ID,true);
}

bool paymentRequested(const ResourceDelta& payment)
{
    for (int i = 0; i <= NUM_RESOURCES; ++i)
        if (payment.change[i])
            return true;
    return false;
}

bool onlyGuards(const AdventureEnterResult& r)
{
    if (r.task || r.block || r.enemy != -1 || r.count || r.ask || r.item || r.cargo ||
        r.text[0] || r.found[0] || r.declined[0] || r.rememberRaid || paymentRequested(r.payment))
        return false;
    for (int i = 0; i < 16; ++i)
        if (r.memory[i].write)
            return false;
    return true;
}
}

bool AdventureVisit::enter()
{
    if (m_phase != Opening)
        return false;
    if (!m_active)
        return true;
    const type_point p(m_x,m_y,m_z);
    if (moduleSetting("monster_artifacts") > 0) {
        hero* h;
        NewmapCell* cell;
        if (!refresh(h,cell))
            return false;
        const int item = claimSpoils(*h);
        if (item != eArtifactNone && m_human && refresh(h,cell))
            NormalDialog("Your troops deliver a recovered artifact.",NORMAL_DIALOG_DEFAULT,
                         DIALOG_CENTER,DIALOG_CENTER,RES_ARTIFACT,item);
        if (!refresh(h,cell))
            return false;
    }
    Listener listener;
    for (bool more = firstListener(onAdventureEnter, listener); more; more = nextListener(listener)) {
        hero* h;
        NewmapCell* cell;
        if (!refresh(h,cell))
            return false;
        AdventureEnter e = {{0}};
        AdventureEnterResult r = {0};
        r.enemy = -1;
        if (!snapshot(e.visit,*h,*cell,p,m_human,m_origin) || !readMemory(listener,m_actor,e.memory))
            continue;
        e.mapRules = activeMapRules();
        e.lastRaid = read(RogueRaid,m_player);
        if (cell->type == MINE && !depleted(cell->extraInfo))
            snapshotGuards(e.guard,*cell,p);
        e.classes = advancedClasses() && unsigned(h->hero_class) < kNumHeroClasses;
        e.market = marketplace(*cell);
        for (int item = 0; item < 8; ++item)
            e.cargo[item] = max(0,read(CaveGoods,m_id*8+item));
        e.water = cell->GroundSet == eTerrainWater;
        copyText(e.name,sizeof(e.name),h->name);
        if (!emitOne(listener,e,r))
            continue;
        if (guardEdits(r.guard)) {
            if (!refresh(h,cell) || !activeListener(listener))
                return false;
            if (e.guard.kind != GuardKindMine || !onlyGuards(r) || gpGame->get_current_turn() != e.visit.day ||
                depleted(cell->extraInfo) || !applyGuards(e.guard,r.guard,*cell,p))
                rejectRequest(listener,"invalid guard change on entry");
            continue;
        }
        const bool fight = r.count != 0;
        if ((fight && (r.block || !gpAdvManager || !unitAvailable(r.enemy))) ||
            (!fight && r.enemy != -1) || (r.block && (r.cargo || paymentRequested(r.payment))) ||
            (r.ask && (fight || r.block || !r.text[0])) || r.cargo > e.cargo[r.item] ||
            (r.task && (fight || r.block)) ||
            ((r.task == EntryTaskClue || r.task == EntryTaskTrail) && (m_kind != OBELISK || !m_human)) ||
            (r.task == EntryTaskMonsters && m_kind != MONSTER) ||
            ((r.task == EntryTaskClue || r.task == EntryTaskOpal) && !e.classes) ||
            (r.rememberRaid && (!fight || e.lastRaid == e.visit.day)) ||
            !canAdjust(e.visit.wallet,r.payment)) {
            rejectRequest(listener,"inconsistent encounter or payment");
            continue;
        }
        if (r.ask && m_human) {
            NormalDialog(r.text,NORMAL_DIALOG_YESNO);
            if (!refresh(h,cell) || !activeListener(listener))
                return false;
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT) {
                if (r.declined[0])
                    NormalDialog(r.declined,NORMAL_DIALOG_DEFAULT);
                continue;
            }
        }
        if (fight) {
            if (m_human && r.text[0])
                NormalDialog(r.text,NORMAL_DIALOG_DEFAULT,-1,-1,RES_MONSTER,r.enemy);
            if (!refresh(h,cell) || !activeListener(listener))
                return false;
            int count = r.count;
            gpAdvManager->CombatMonsterEvent(h,TCreatureType(r.enemy),&count,cell,p,
                                            eCreatureNone,0,0,eCreatureNone,0,0);
            if (!resume(h,cell) || !activeListener(listener))
                return false;
        }
        const int cargo = m_id*8 + r.item;
        if (gpGame->get_current_turn() != e.visit.day ||
            (r.cargo && (read(CaveGoods,cargo) != e.cargo[r.item] || marketplace(*cell) != (e.market != 0))) ||
            (r.rememberRaid && read(RogueRaid,m_player) != e.lastRaid) ||
            !canAdjust(e.visit.wallet,r.payment)) {
            rejectRequest(listener,"encounter changed before settlement");
            continue;
        }
        PendingMemory pending;
        const int rows = walletRows(e.visit.wallet,r.payment) + (r.rememberRaid && !e.lastRaid) -
            int(r.cargo && r.cargo == e.cargo[r.item]);
        if (!prepareMemory(listener,m_actor,e.memory,r.memory,pending,rows))
            continue;
        if (r.cargo)
            store(CaveGoods,cargo,e.cargo[r.item] - r.cargo);
        applyChange(e.visit.wallet,r.payment);
        if (r.rememberRaid)
            store(RogueRaid,m_player,e.visit.day);
        commitMemory(pending);
        if (r.block) {
            refuse();
            if (m_human && r.text[0])
                NormalDialog(r.text,NORMAL_DIALOG_DEFAULT);
            return false;
        }
        if (m_human && r.found[0] && r.payment.change[GOLD]) {
            NormalDialog(r.found,NORMAL_DIALOG_DEFAULT,-1,-1,GOLD,r.payment.change[GOLD]);
            if (!refresh(h,cell) || !activeListener(listener))
                return false;
        }
        if (r.ask && m_human && paymentRequested(r.payment))
            refreshMapResources();
        switch (r.task) {
        case EntryTaskClue: officerClue(cell->extraInfo); break;
        case EntryTaskOpal: officerOpal(h); break;
        case EntryTaskTrail: caveTrail(h,p); break;
        case EntryTaskMonsters:
            m_unit = cell->objectIndex;
            m_count = cell->monster_info.qty;
            break;
        case EntryTaskRemember: rememberSite(*h,cell,p); break;
        }
    }
    m_phase = AtSite;
    return true;
}

bool AdventureVisit::commit(const Listener& listener, const AdventureOffer& offer, const int* memory,
                            const AdventureChange& change, const AdventureUse* use,
                            const SearchDecision* search)
{
    const AdventureCache* cache = use ? &use->cache : NULL;
    PendingArmy troops;
    hero* h;
    NewmapCell* cell;
    const Adventure& visit = offer.visit;
    if (!refresh(h,cell,use || change.mark || change.teach || change.cast) || !activeListener(listener) ||
        gpGame->get_current_turn() != visit.day || h->Level != visit.level ||
        (search && (read(LootChoice,m_player) != search->before || h->currMobility != search->movement)) ||
        !canAdjust(visit.wallet,change.payment) || !troops.prepare(m_id,m_player,visit.army,change.army) ||
        h->mana > SHRT_MAX - change.mana || h->experience > INT_MAX - change.experience) {
        rejectRequest(listener,"visitor, payment or reward changed");
        return false;
    }
    for (int i = 0; i < 4; ++i) {
        if (change.primary[i] && (h->GetStoredPrimarySkill(i) != offer.primary[i] ||
            offer.primary[i] > (archRepairs() ? 255 : 127) - change.primary[i])) {
            rejectRequest(listener,"primary skill changed or at capacity");
            return false;
        }
    }

    const type_point p(m_x,m_y,m_z);
    const int index = tile(p);
    const bool reveal = change.mark == VisitMarkSeen && m_kind == SCHOLAR;
    const bool study = m_kind == WITCH_HUT && (change.promote || change.forgetSkill);
    Commander trained;
    if (study || (m_kind == WITCH_HUT && change.training)) {
        bool present;
        {
            Uncovered bare(cell);
            present = same(*cell);
        }
        const SiteLesson& subject = offer.lesson;
        if (!present || m_kind != WITCH_HUT || m_skill < 0 || subject.topic != m_skill ||
            subject.kind != SubjectSecondary || h->SSLevel[m_skill] != subject.mastery ||
            (study && ((use && use->companion.status == PupilAlive) || change.promote == change.forgetSkill ||
                       (change.promote && (subject.mastery >= eMasteryExpert ||
                        (!subject.mastery && learnedSkills(h) >= maxSkills()))) ||
                       (change.forgetSkill && !subject.mastery))) ||
            (change.training && (!use || use->companion.status != PupilAlive || change.mark))) {
            rejectRequest(listener,"lesson or pupil changed");
            return false;
        }
    }
    const bool stone = change.mark == VisitMarkStone || change.mark == VisitMarkSpentStone;
    if ((stone && !isPowerStone(cell)) || (change.points && change.training != LessonGrantBoost) ||
        ((stone || change.training) && (!use ||
         !prepareCompanion(trained,*h,use->companion,*cell,m_skill,change)))) {
        rejectRequest(listener,"Commander or site changed before the grant");
        return false;
    }
    const bool weekly = change.mark == VisitMarkWeekly;
    if (weekly) {
        AdventureOffer now = {{0}};
        now.visit = visit;
        describeCover(now,*cell);
        if (!use || m_kind != COVER_OF_DARKNESS || !veil() || m_instance < 0 ||
            now.used != offer.used || now.remaining != offer.remaining ||
            (change.duration && (now.used || change.duration <= now.remaining))) {
            rejectRequest(listener,"weekly charge or cover changed");
            return false;
        }
    }
    if ((change.duration && !weekly) ||
        (change.promote && !study && change.mark != VisitMarkLesson) ||
        (change.forgetSkill && !study) ||
        ((reveal || change.mark == VisitMarkLesson) &&
         (!use || m_kind != SCHOLAR || !sameLesson(offer,*h,*cell,change))) ||
        (change.teach && m_kind == SCHOLAR && change.mark != VisitMarkLesson) ||
        ((change.mark == VisitMarkSeen || change.mark == VisitMarkToday) && !reveal && !shrineKind(m_kind)) ||
        (change.mark == VisitMarkToday && read(ShrineDay,index) == visit.day) ||
        (change.mark == VisitMarkUsed && (!numbered(*cell) || offer.used ||
                              read(market(*cell) ? MarketVisit : AbyssVisit,abyssVisitKey(*cell, m_id)))) ||
        (change.take && (!change.teach || change.mark != VisitMarkUsed || !market(*cell)))) {
        rejectRequest(listener,"invalid or already used site");
        return false;
    }
    if (change.cast && (!use || !offer.freeSpell || offer.freeSpell != siteSpell(cell) ||
        (m_human ? !gpAdvManager || gpGame->GetCurrHero() != h :
                   offer.freeSpell != eSpellFlight && offer.freeSpell != eSpellWaterWalk))) {
        rejectRequest(listener,"unavailable adventure spell or caster");
        return false;
    }
    const int shelf = change.teach - 1;
    if (change.teach) {
        AdventureOffer now = {{0}};
        if (!describe(now,*h,*cell,p,m_human,m_origin,false) || !offer.book || !now.book ||
            offer.wisdom != now.wisdom || offer.spells[shelf].id < 0 ||
            offer.spells[shelf].known ||
            now.spells[0].known != offer.spells[0].known || now.spells[1].known != offer.spells[1].known ||
            now.spells[0].id != offer.spells[0].id || now.spells[1].id != offer.spells[1].id ||
            (market(*cell) && !change.take)) {
            rejectRequest(listener,"spell or shelf changed");
            return false;
        }
    }

    int rows = walletRows(visit.wallet,change.payment) - int(change.take);
    if (search)
        rows += (search->preference != 0) - (search->before != 0);
    if (harvestEdits(change.harvest) && (!use || change.mark || change.payment.change[NUM_RESOURCES] ||
        !checkHarvest(use->harvest,change.harvest,*cell,m_player,rows))) {
        rejectRequest(listener,"invalid harvest or the owner or stock changed");
        return false;
    }
    if (weekly) {
        rows += !read(CoverVisitors,m_instance) + !read(CoverKnown,m_player);
        if (change.duration)
            rows += !read(CoverWeek,m_instance) + !read(CoverExpiry,m_id);
    }
    if (reveal && !read(ScholarSeen,cell->object_type_index))
        ++rows;
    if (change.mark == VisitMarkUsed || (change.mark == VisitMarkToday && !read(ShrineDay,index)))
        ++rows;
    if (change.mark == VisitMarkCache) {
        if (!cache || !checkCache(*cache,visit,change,*h,rows)) {
            rejectRequest(listener,"unavailable cache prize or changed stock");
            return false;
        }
    } else if (change.prize != CacheNone || change.curses) {
        rejectRequest(listener,"cache prize without a cache");
        return false;
    }
    const AdventureGoods* pickup = change.mark == VisitMarkPickup && use ? &use->goods : NULL;
    const bool item = pickup && pickup->kind == GoodsArtifact && cell->type == ARTIFACT &&
        unsigned(pickup->artifact) < kNumArtifactTypes && pickup->artifact == cell->GetArtifactIndex() &&
        h->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY;
    if (change.unique && !item) {
        rejectRequest(listener,"unique pickup requires the offered artifact");
        return false;
    }
    for (int spell = 0; spell < kNumSpells; ++spell)
        if (change.learn[spell] && (!item || (pickup->artifact != eArtifactSpellbook && !h->HasArtifact(eArtifactSpellbook)) ||
            !use->catalog.allowed[spell] || !allowedSpell(spell))) {
            rejectRequest(listener,"unavailable spell on pickup");
            return false;
        }
    if (change.mark == VisitMarkPickup) {
        const bool chest = pickup && pickup->kind == GoodsChest && cell->type == TREASURE_CHEST &&
            !cell->objectIndex && !cell->TreasureIsArtifact() &&
            int(cell->treasure_info.gold_amount) == pickup->original;
        const bool pile = pickup && pickup->kind == GoodsPile && cell->type == RESOURCE &&
            pickup->resource == (cachedMithril(cell) ? NUM_RESOURCES : int(cell->objectIndex)) &&
            pileSize(cell) == pickup->original &&
            change.payment.change[pickup->resource] == pickup->quantity * pickup->unit;
        if ((!item && !chest && !pile) || (pickup->refund && h->currMobility != pickup->movement)) {
            rejectRequest(listener,"pickup changed before collection");
            return false;
        }
        if (pile && cachedMithril(cell))
            --rows;
    }
    PendingMemory pending;
    if (change.training)
        rows += CommanderFields;
    rows += troops.rows();
    if (!prepareMemory(listener,m_actor,memory,change.memory,pending,rows))
        return false;

    if (search) {
        h->currMobility -= search->cost;
        if (search->notice) {
            // The search result shows the spent movement and the old purse.
            // Revalidate the whole offer after the modal before crediting it.
            std::vector<type_dialog_resource> pictures;
            if (change.payment.change[GOLD] > 0)
                addPicture(pictures,GOLD,change.payment.change[GOLD]);
            for (int i = 0; i <= NUM_RESOURCES; ++i)
                if (i != GOLD && change.payment.change[i] > 0)
                    addPicture(pictures,i,change.payment.change[i]);
            showPictures(search->notice,pictures,false);
            if (!refresh(h,cell,false) || h->currMobility != search->movement - search->cost)
                return false;
            h->currMobility = search->movement;
            SearchDecision accepted = *search;
            accepted.notice = NULL;
            return commit(listener,offer,memory,change,use,&accepted);
        }
        if (search->before != search->preference)
            store(LootChoice,m_player,search->preference);
    }

    if (change.promote && !study && !h->GiveSS(offer.lesson.topic,1)) {
        rejectRequest(listener,"secondary lesson no longer available");
        return false;
    }
    if (change.mark == VisitMarkLesson)
        m_pickup = true;
    // Giving the authorized item can still fail when its slot is unavailable.
    // Avoid assembly dialogs until the complete offer has committed.
    if (item && !(change.unique && h->HasArtifact(TArtifact(pickup->artifact))) &&
        !h->GiveArtifact(type_artifact(TArtifact(pickup->artifact)),false,false)) {
        rejectRequest(listener,"artifact cannot be received");
        return false;
    }
    // Free a sold slot before inserting new rows at the trailer limit.
    if (change.take) {
        const int first = cell->extraInfo * 2;
        if (shelf == 0)
            store(MarketSpell,first,offer.spells[1].id + 1);
        store(MarketSpell,first + 1,0);
    }
    if (change.mark == VisitMarkCache || stone) {
        if (!stone)
            consumeCache(p,m_id,change.curses);
        if (change.mark == VisitMarkSpentStone)
            cell->objectIndex = m_subtype = 6;
        // EraseObj records a 500-gold ordinary chest while the prize replaces the gold.
        cell->treasure_info.is_artifact = 0;
        cell->treasure_info.gold_amount = 1;
        m_pickup = true;
    }
    if (pickup) {
        // A converted pile must expose the visible subtype of the award.
        if (pickup->kind == GoodsPile && pickup->resource == NUM_RESOURCES) {
            store(MithrilCache,cell->object_type_index,0);
            cell->objectIndex = m_subtype = NUM_RESOURCES;
        }
        applyGoods(*h,*cell,*pickup);
        m_amount = pickup->quantity * pickup->unit;
        m_pickup = true;
    }
    if (study)
        setSkill(h,m_skill,change.forgetSkill ? 0 : offer.lesson.mastery + 1);
    if (change.training)
        saveCommander(m_id,trained);
    if (harvestEdits(change.harvest))
        applyHarvest(use->harvest,change.harvest,*cell,m_player);
    applyChange(visit.wallet,change.payment);
    troops.apply();
    if (change.mark == VisitMarkSeen)
        see(*cell,m_player);
    if (change.mark == VisitMarkUsed)
        store(market(*cell) ? MarketVisit : AbyssVisit,abyssVisitKey(*cell, m_id),1);
    if (change.mark == VisitMarkToday)
        store(ShrineDay,index,visit.day);
    if (weekly) {
        store(CoverVisitors,m_instance,read(CoverVisitors,m_instance) | (1 << m_player));
        store(CoverKnown,m_player,1);
        if (change.duration) {
            store(CoverWeek,m_instance,visit.week);
            store(CoverExpiry,m_id,visit.day + change.duration);
        }
    }
    commitMemory(pending);
    h->mana += change.mana;
    for (int skill = 0; skill < 4; ++skill)
        if (change.primary[skill])
            h->AdjustPrimarySkill(skill,change.primary[skill]);
    if (change.teach)
        h->AddSpell(offer.spells[shelf].id);
    if (item)
        for (int id = 0; id < kNumSpells; ++id)
            if (change.learn[id])
                h->AddSpell(id);
    if (change.prize != CacheNone)
        givePrize(*h,*cache,change);
    // A pickup waits for EraseAndFizzle. End notices precede level choices.
    if (change.experience && refresh(h,cell,false))
        h->GiveExperience(change.experience,!use || m_pickup ? DEFER_LEVEL_CHECK : CHECK_LEVEL_NOW,m_human);
    if (change.cast && refresh(h,cell) && offer.freeSpell == siteSpell(cell)) {
        const SpellID spell = SpellID(offer.freeSpell);
        const int mana = h->mana;
        if (m_human) {
            gpAdvManager->CastSpell(spell);
        } else {
            const TSkillMastery level = h->get_spell_level(spell,h->get_location_special_terrain());
            if (spell == eSpellFlight && !(h->flags & hero::HERO_FLAG_IN_BOAT))
                h->Fly(level);
            if (spell == eSpellWaterWalk && !h->CanWalkOnWater(false))
                h->WalkOnWater(level);
        }
        // A map spell may open another encounter, teleport or end the map.
        if (refresh(h,cell,false))
            h->mana = short(mana);
    }
    return true;
}

namespace {
bool validOffer(const AdventureUseResult& r)
{
    if (!validIcon(r.pictures[0]) || !validIcon(r.pictures[1]) || !validIcon(r.pictures[2]) ||
        (r.pictures[2].kind >= 0 && (r.mode != AdventureConfirm || r.pictures[1].kind < 0)) ||
        !validIcon(r.options[0].receipt) || !validIcon(r.options[1].receipt))
        return false;
    if (r.badge && ((r.mode != AdventureGive && r.mode != AdventureConfirm) ||
        r.pictures[0].kind >= 0 || r.pictures[1].kind >= 0))
        return false;
    const int first = r.options[0].id, second = r.options[1].id;
    if (r.mode == AdventureRefuse)
        return !first && !second && !r.pick;
    if (!first || first == second || (r.pick && r.pick != first && r.pick != second))
        return false;
    if (r.mode == AdventureConfirm)
        return true;
    if (r.mode == AdventureSelect && !second)
        return false;
    if (r.mode == AdventureChoose || r.mode == AdventureSelect)
        return r.pictures[0].kind >= 0 && (r.pictures[1].kind >= 0) == bool(second);
    return !second;
}

int selectOption(const AdventureUseResult& r, bool human, const AdventureGoods& goods)
{
    if (r.mode == AdventureGive)
        return 0;
    if (!human)
        return !r.pick ? -1 : r.pick == r.options[0].id ? 0 : 1;
    if (r.mode == AdventureConfirm) {
        const int answer = show(r,NORMAL_DIALOG_YESNO);
        return answer == DIALOG_RETURN_ACCEPT ? 0 :
               answer == DIALOG_RETURN_DECLINE && r.options[1].id ? 1 : -1;
    }
    if (r.mode == AdventureSelect) {
        const bool ordinary = goods.kind == GoodsChest && !goods.prompt[0];
        if (ordinary && gpAdvManager) {
            gpAdvManager->OverrideBottomView(advManager::BVTYPE_NONE,advManager::BOTTOM_VIEW_DEFAULT_TIME);
            gpAdvManager->UpdBottomView(false,true,true);
        }
        return show(r,NORMAL_DIALOG_CHOOSE,ordinary ? NORMAL_DIALOG_SHOW_OR_TEXT : NORMAL_DIALOG_NO_SPECIAL)
            == DIALOG_RETURN_CHOICE_2 ? 1 : 0;
    }
    std::vector<type_dialog_resource> pictures;
    for (int i = 0; i < 2; ++i)
        if (r.options[i].id)
            addPicture(pictures,r.pictures[i].kind,r.pictures[i].id);
    const int answer = askPictures(r.text,pictures,NORMAL_DIALOG_CHOOSE_OPTIONAL,NULL);
    return answer == DIALOG_RETURN_CHOICE_1 ? 0 :
           answer == DIALOG_RETURN_CHOICE_2 && r.options[1].id ? 1 : -1;
}
}

bool AdventureVisit::use(bool collecting)
{
    if (m_phase == Finished || m_pickup || m_choice)
        return false;
    if (!m_active || (!collecting && (m_kind == ARTIFACT || m_kind == OBELISK || m_kind == SANCTUARY)))
        return true;
    if (!collecting && m_kind != MAGIC_WELL && !shrineKind(m_kind) && Rules::available(Rules::Visit)) {
        hero* current;
        NewmapCell* object;
        if (!refresh(current, object) || Rules::visit(*current, *object, type_point(m_x, m_y, m_z), m_human))
            return false;
    }
    if (m_kind != WITCH_HUT)
        return offer(false,NULL);

    // Script 14 can replace a human's ordinary lesson. Script 12 has
    // a separate pupil and runs even when the hero refused the lesson.
    hero* h;
    NewmapCell* cell;
    if (!refresh(h,cell))
        return false;
    cell->SetCellVisited(m_player);
    const bool ordinary = offer(false,NULL);
    if (ordinary && refresh(h,cell))
        gpGame->SetInfoFlag(WitchHutInfo,giCurPlayer);
    if (m_skill >= 0 && refresh(h,cell)) {
        const int choice = m_choice, outcome = m_outcome;
        offer(true,NULL);
        m_choice = choice;
        m_outcome = outcome;
    }
    return ordinary;
}

bool AdventureVisit::offer(bool companion, const Listener* again)
{
    const type_point p(m_x,m_y,m_z);
    AdventureGoods goods = {0};
    hero* visitor;
    NewmapCell* target;
    if (!refresh(visitor,target))
        return false;
    if ((m_kind == RESOURCE || (m_kind == TREASURE_CHEST && !m_subtype && !target->TreasureIsArtifact())) &&
        !quoteAdventure(goods,*visitor,*target,p,m_human,m_origin)) {
        refuse();
        return false;
    }
    CompanionLesson pupil = {0};
    if (companion || m_kind == SANCTUARY || isPowerStone(target)) {
        Commander c;
        describeCompanion(pupil,visitor,c);
        if (companion && pupil.status != PupilAlive)
            return false;
    }
    std::string notes[3];
    if (m_human && isPowerStone(target) && pupil.status != PupilDisabled) {
        const int stone = m_subtype-7;
        if (pupil.status != PupilAlive) {
            // QuickDialog (wog native dialogs.era+EFB2) shows Text3 as caption
            // and keeps Pic1Hint for a right click.
            const int row = (pupil.status == PupilDead ? 206 : 214) + stone;
            notes[0] = wogText(row);
            notes[1] = wogText(row+4);
            notes[2] = wogText(205);
        } else if (!pupil.enhanced) {
            notes[0] = colorTags(commanderText(251+stone).c_str());
            notes[1] = notes[2] = colorTags(commanderText(256).c_str());
        }
    }
    Listener listener;
    if (again)
        listener = *again;
    bool more = again ? activeListener(listener) : firstListener(onAdventureUse,listener);
    for (; more; more = !again && nextListener(listener)) {
        hero* h;
        NewmapCell* cell;
        if (!refresh(h,cell))
            return false;
        AdventureUse e = {{{0}}};
        e.goods = goods;
        AdventureUseResult r = {0};
        r.pictures[0].kind = r.pictures[1].kind = r.pictures[2].kind = -1;
        r.options[0].receipt.kind = r.options[1].receipt.kind = -1;
        if (!describe(e.offer,*h,*cell,p,m_human,m_origin,!m_human) ||
            !readMemory(listener,m_actor,e.memory))
            continue;
        copyText(e.name,sizeof(e.name),h->name);
        e.companion = pupil;
        snapshotHarvest(e.harvest,*cell,m_player);
        if (m_kind == ARTIFACT)
            describeArtifact(e,*h,*cell);
        if (m_kind == TREASURE_CHEST && (m_subtype == 1 || m_subtype == 5)) {
            describeCache(e.cache,*h,*cell,p);
            if (AdventureEventText)
                copyText(e.cache.full,sizeof(e.cache.full),(*AdventureEventText)[ADV_EVENT_TEXT_BACKPACK_FULL]);
        }
        if (m_human) {
            describeText(e,*cell);
            if (isPowerStone(cell))
                for (int line = 0; line < 3; ++line)
                    message(e,line,notes[line].c_str());
        }
        if (!emitOne(listener,e,r) || r.mode == AdventurePass)
            continue;
        static const VisitCards none = {{0}};
        if (r.mode == AdventureCards || memcmp(&r.cards,&none,sizeof(none)) ||
            (r.mode != AdventureNormal && !validOffer(r)) ||
            (r.see && r.mode != AdventureRefuse && m_kind != SCHOLAR)) {
            rejectRequest(listener,"invalid offer, choice ID or picture");
            continue;
        }
        if (r.see) {
            AdventureChange seen = {{0}};
            seen.mark = VisitMarkSeen;
            if (!commit(listener,e.offer,e.memory,seen,&e))
                continue;
        }
        if (r.mode == AdventureNormal)
            return true;
        if (r.mode == AdventureRefuse) {
            refuse();
            if (m_human && r.text[0])
                show(r,NORMAL_DIALOG_DEFAULT);
            return false;
        }
        const int chosen = selectOption(r,m_human,goods);
        if (chosen < 0) {
            m_outcome = OutcomeCancelled;
            return false;
        }
        const AdventureOption& option = r.options[chosen];
        // A toll leaves exit selection to the game. A troop exchange
        // leaves the dwelling's ordinary recruitment available as well.
        const bool dwelling = m_kind == CREATURE_GENERATOR_1 || m_kind == CREATURE_GENERATOR_4;
        const bool crop = harvestEdits(option.change.harvest);
        if ((option.proceed && (option.change.mark || (!crop && !dwelling && m_kind != LITH_TWOWAY))) ||
            (crop && option.proceed == e.harvest.cached)) {
            rejectRequest(listener,"cannot continue this visit");
            refuse();
            return false;
        }
        if (companion && !option.change.training) {
            rejectRequest(listener,"the Commander needs a training choice");
            return false;
        }
        if (option.again && (again || companion || m_kind != WITCH_HUT ||
                             e.offer.lesson.mastery || !option.change.promote)) {
            rejectRequest(listener,"only a first lesson can offer the next rank");
            refuse();
            return false;
        }
        if (option.denied[0]) {
            refuse();
            if (m_human)
                NormalDialog(option.denied,NORMAL_DIALOG_DEFAULT,DIALOG_CENTER,DIALOG_CENTER,
                             option.receipt.kind,option.receipt.id);
            return false;
        }
        if (!commit(listener,e.offer,e.memory,option.change,&e)) {
            // A displayed choice already claimed this visit. A stale
            // selection cannot prompt again or fall back to a free reward.
            if (crop || option.proceed || option.change.mark == VisitMarkCache || option.change.mark == VisitMarkPickup ||
                option.change.mark == VisitMarkStone || option.change.mark == VisitMarkSpentStone ||
                (m_human && r.mode != AdventureGive)) {
                refuse();
                return false;
            }
            continue;
        }
        m_outcome = OutcomeAccepted;
        m_choice = option.id;
        if (m_human && refresh(h,cell)) {
            for (int slot = 0; slot < 7; ++slot)
                if (option.change.army[slot].kind != VisitUnitUnchanged) {
                    refreshDialog();
                    break;
                }
            if (crop)
                reportHarvest(e.harvest,option.change.harvest,m_kind);
            if (r.mode == AdventureGive && r.text[0])
                show(r,NORMAL_DIALOG_DEFAULT);
            else if (option.after[0]) {
                const Picture& icon = option.receipt.kind < 0 ? r.pictures[chosen] : option.receipt;
                NormalDialog(option.after,NORMAL_DIALOG_DEFAULT,DIALOG_CENTER,DIALOG_CENTER,icon.kind,icon.id);
            }
            if (option.change.prize == CacheMine && gpAdvManager && refresh(h,cell) &&
                unsigned(e.cache.mine) < gpGame->minePool.size()) {
                const mine& site = gpGame->minePool[e.cache.mine];
                gpAdvManager->showPlace(type_point(site.mapX,site.mapY,site.mapZ),1000);
            }
        }
        if (option.again && refresh(h,cell)) {
            offer(false,&listener);
            if (m_choice == option.id)
                m_outcome = OutcomeAccepted;
        }
        return option.proceed;
    }
    if (m_kind == PYRAMID || m_kind == MARKET_OF_TIME || m_kind == FOUNTAIN_OF_FORTUNE)
        return landmark();
    return true;
}

void AdventureVisit::readProgress(AdventureEnd& e, const hero& h, NewmapCell& cell) const
{
    // A town may have replaced a bank or a hero may now stand on the site.
    // Look under the visitor only while reading facts. Never dispatch there.
    Uncovered bare(&cell);
    e.sameObject = same(cell);
    e.remaining = cell.type;
    AdventureProgress& p = e.progress;
    p.scholar = read(Achievements,m_id*16 + MapScholar);
    p.previousFlags = int(m_flags);
    p.flags = int(usedPlaces(h,m_kind));
    p.spell = m_spell;
    p.book = m_book;
    p.known = m_known;
    p.learned = unsigned(m_spell) < kNumSpells && h.is_in_spellbook(SpellID(m_spell));
    p.skill = m_skill;
    p.previousSkill = m_mastery;
    if (m_skill >= 0)
        p.mastery = h.SSLevel[m_skill];
    p.stocked = m_stocked;
    p.empty = (cell.type == DRAGON_CITY || cell.type == CREATURE_BANK) && cell.creature_bank_info.empty;
    p.previousOwner = m_owner;
    p.owner = p.resource = -1;
    if (unsigned(m_mine) < gpGame->minePool.size()) {
        p.owner = gpGame->minePool[m_mine].playerOwner;
        p.resource = gpGame->minePool[m_mine].type;
        p.inspector = read(Achievements,m_id*16 + Inspector);
    }
    p.computer = !gpGame->IsHuman(m_player);
    p.difficulty = gpGame->sSetup.difficulty;
}

void AdventureVisit::readEncounter(AdventureEnd& e, hero& h) const
{
    e.movement = h.currMobility;
    e.preference = read(LootChoice,m_player);
    e.experienceRoom = INT_MAX - max(0,int(h.experience));
    AdventureEncounter& band = e.encounter;
    band.outcome = m_resolution;
    band.creature = m_unit;
    band.count = m_count;
    band.artifact = m_gift;
    band.taken = m_claimed;
    if (m_resolution == MonsterPending)
        return;
    if (m_gift >= eArtifactCentaursAxe && !m_claimed)
        band.room = h.get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY ||
            h.can_equip_artifact(TArtifact(m_gift),eArtifactSlotAny);
    e.mithril = mithrilEnhancements();
    band.learning = h.SSLevel[eSecSkillLearning];
    if (unitAvailable(m_unit)) {
        const TCreatureTypeTraits& type = akCreatureTypeTraits[m_unit];
        band.hp = type.hitPoints;
        band.price = type.cost[GOLD];
        copyText(band.name,sizeof(band.name),GetArmyName(TCreatureType(m_unit),1));
    }
}

bool AdventureVisit::validTask(const AdventureEnd& e, const AdventureEndResult& r) const
{
    if ((r.text[0] && !validIcon(r.picture)) || (r.gain && !handles(onAchievement)) ||
        (r.gain && r.merit == Collector && (m_kind != RESOURCE || unsigned(m_subtype) > NUM_RESOURCES)) ||
        (r.gift && (m_resolution == MonsterPending || m_claimed || m_gift < eArtifactCentaursAxe)) ||
        (r.search.mode == SearchModeAsk && (!m_human || !r.search.prompt[0])) ||
        r.search.cost > max(0,e.movement) ||
        (r.forget && (r.task != VisitTaskMonsters || e.remaining == MONSTER)))
        return false;
    switch (r.task) {
    case VisitTaskTown: return m_kind == DRAGON_CITY && e.sameObject && gpAdvManager;
    case VisitTaskMonsters: return m_kind == MONSTER;
    case VisitTaskPassage: return m_kind == LITH_TWOWAY && !m_human;
    case VisitTaskReview: return e.classes != 0;
    default: return true;
    }
}

// A search is an optional paid offer. Even a declined offer can remember
// a preference, but must not charge movement or give any part of the loot.
bool AdventureVisit::settle(const Listener& listener, const AdventureOffer& offer,
                            const AdventureEnd& e, const AdventureEndResult& r)
{
    if (r.search.mode == SearchModePass)
        return commit(listener,offer,e.memory,r.change);
    if (r.search.mode == SearchModeSkip)
        return false;
    SearchDecision decision = {e.movement,r.search.cost,e.preference,e.preference,NULL};
    if (r.search.mode == SearchModeAsk) {
        const char* labels[4];
        for (int i = 0; i < 4; ++i) {
            labels[i] = r.search.options[i].label;
            if (!labels[i][0]) {
                rejectRequest(listener,"missing search choice");
                return false;
            }
        }
        const int chosen = askRadio(r.search.prompt,labels,4,r.search.focus);
        if (unsigned(chosen) >= 4)
            return false;
        const SearchChoice& answer = r.search.options[chosen];
        decision.preference = answer.preference;
        if (!answer.accept) {
            AdventureChange none = {{0}};
            decision.cost = 0;
            commit(listener,offer,e.memory,none,NULL,&decision);
            return false;
        }
    }
    if (m_human && r.text[0])
        decision.notice = r.text;
    return commit(listener,offer,e.memory,r.change,NULL,&decision);
}

void AdventureVisit::complete(const AdventureEndResult& r)
{
    hero* h;
    NewmapCell* cell;
    if (!refresh(h,cell,false))
        return;
    if (r.gift) {
        m_claimed = true;
        if (!h->GiveArtifact(type_artifact(TArtifact(m_gift)),true,true)) {
            holdSpoils(m_player,m_gift);
            if (m_human)
                NormalDialog("Your troops will deliver the artifact at your next visit with room to carry it.",
                             NORMAL_DIALOG_DEFAULT,DIALOG_CENTER,DIALOG_CENTER,RES_ARTIFACT,m_gift);
            return;
        }
        if (!refresh(h,cell,false))
            return;
    }
    if (m_human && r.text[0] && r.search.mode == SearchModePass) {
        NormalDialog(r.text,NORMAL_DIALOG_DEFAULT,-1,-1,r.picture.kind,r.picture.id);
        if (!refresh(h,cell,false))
            return;
    }
    if (m_human && r.search.mode != SearchModePass)
        refreshMapResources();
    if (r.change.experience) {
        h->CheckLevel();
        if (!refresh(h,cell,false))
            return;
    }
    if (r.gain) {
        achieve(h,Merit(r.merit),m_human,r.gain,m_kind == RESOURCE ? m_subtype : 0,max(0,m_amount));
        if (!refresh(h,cell,false))
            return;
    }
    const type_point p(m_x,m_y,m_z);
    switch (r.task) {
    case VisitTaskReview:
        reviewCareer(h,m_human);
        break;
    case VisitTaskTown: {
        type_point entrance;
        if (same(*cell) && buildTown(h,cell,p,true,&entrance) && refresh(h,cell,false)) {
            gpGame->SetupAdjacentMons();
            gpAdvManager->TeleportTo(h,entrance,NULL,false,true,false);
        }
        break;
    }
    case VisitTaskMonsters:
        if (r.forget && refresh(h,cell,false) && cell->type != MONSTER)
            forgetTroops(p);
        break;
    case VisitTaskPassage:
        aiPassage(h,p);
        break;
    case VisitTaskRemember:
        rememberSite(*h,cell,p);
        break;
    }
}

void AdventureVisit::finish()
{
    hero* h;
    NewmapCell* cell;
    if (!m_active || m_phase == Finished || !resume(h,cell,false))
        return;
    const bool arrived = m_phase == AtSite;
    m_phase = Finished;
    const type_point p(m_x,m_y,m_z);
    // A supplemental service never consumes the normal spell lesson.
    if (shrineKind(m_kind) && Rules::available(Rules::Visit)) {
        if (arrived && gpGame->get_current_turn() == m_day && same(*cell))
            Rules::visit(*h, *cell, p, m_human);
    }
    if (m_standardMonster && Rules::available(Rules::EncounterEnd) &&
        arrived && m_count > 0 && gpGame->get_current_turn() == m_day &&
        (m_resolution == MonsterDefeated || m_resolution == MonsterFled))
        Rules::cleared(*h, p, m_human, m_unit, m_count, m_resolution == MonsterFled);
    // Native receipts still follow the rule's award. A shrine can
    // teach a spell and refill mana, a band can leave gold and an item.
    Listener listener;
    for (bool more = firstListener(onAdventureEnd, listener); more; more = nextListener(listener)) {
        if (!refresh(h,cell,false))
            return;
        AdventureEnd e = {{0}};
        AdventureEndResult r = {{{0}}};
        r.picture.kind = -1;
        if (!snapshot(e.visit,*h,*cell,p,m_human,m_origin) || !readMemory(listener,m_actor,e.memory))
            continue;
        e.visit.object = m_kind;
        e.visit.subtype = m_subtype;
        e.arrived = arrived;
        e.collected = m_amount >= 0;
        e.amount = max(0,m_amount);
        e.currentPlayer = m_player == giCurPlayer;
        e.outcome = m_outcome;
        e.choice = m_choice;
        e.beforeMana = m_beforeMana;
        e.mana = h->mana;
        e.knowledge = h->GetStoredPrimarySkill(ePriSkillKnowledge);
        e.intelligence = h->SSLevel[eSecSkillIntelligence];
        const THeroSpecificAbility& ability = akHeroSpecificAbilities[m_id];
        e.specialty = ability.m_type == eHeroAbilitySecondarySkill ? int(ability.m_subject) : -1;
        e.specialist = e.specialty == eSecSkillIntelligence;
        e.lastDay = read(ShrineDay,tile(p));
        e.town = m_town;
        e.market = m_market;
        e.classes = advancedClasses() && unsigned(h->hero_class) < kNumHeroClasses;
        copyText(e.name,sizeof(e.name),h->name);
        e.learning = skillRank(h,eSecSkillLearning);
        readProgress(e,*h,*cell);
        readEncounter(e,*h);
        AdventureOffer offer = {{0}};
        offer.visit = e.visit;
        if (e.sameObject && m_kind == WITCH_HUT)
            describeHut(offer.lesson,*h,m_skill,m_human);
        for (int i = 0; i < 4; ++i) {
            e.room[i] = primaryRoom(h,i);
            offer.primary[i] = h->GetStoredPrimarySkill(i);
        }
        if (!emitOne(listener,e,r))
            continue;
        if (!validTask(e,r)) {
            rejectRequest(listener,"invalid post-visit operation");
            continue;
        }
        if (settle(listener,offer,e,r))
            complete(r);
    }
}

// Like the Learning Stone visit, the AI and Sorcery ask for the award
// before Learning. Each listener sees the last valid amount.
int adventureExperience(const hero& h, const NewmapCell& cell, const type_point& p, bool human)
{
    if (cell.type != TRAINING_GROUNDS || (h.TrainingGroundFlags & (1UL << cell.GetItemId())))
        return 0;
    int amount = Rules::heroValue(h, Rules::Experience, 1000, 0, 10000000, cell.type, cell.objectIndex);
    if (!handles(onAdventureQuery))
        return amount;
    AdventureQuery e = {{{0}}};
    if (!describe(e.offer,h,cell,p,human,0,false))
        return amount;
    e.purpose = QueryPurposeExperience;
    Listener listener;
    for (bool more = firstListener(onAdventureQuery,listener); more; more = nextListener(listener)) {
        AdventureQueryResult r = {0};
        r.value = amount;
        if (!emitOne(listener,e,r))
            continue;
        if (unsigned(r.value) > 10000000) {
            rejectRequest(listener,"experience outside 0 to 10000000");
            continue;
        }
        amount = r.value;
    }
    return amount;
}

static void inspectVisitor(AdventureQuery& e, int player, const hero* visitor)
{
    Adventure& site = e.offer.visit;
    site.hero = visitor ? visitor->id : -1;
    site.level = visitor ? visitor->Level : 0;
    site.human = unsigned(player) < kNumPlayers && gpGame->IsHuman(player);
    site.day = gpGame->get_current_turn();
    site.week = (gpGame->month - 1) * 4 + gpGame->week;
    if (!snapshotWallet(site.wallet,player))
        site.wallet.player = player;
    if (!visitor || !snapshotArmy(site.army,*visitor))
        for (int i = 0; i < 7; ++i)
            site.army[i].unit = -1;
    e.offer.spells[0].id = e.offer.spells[1].id = -1;
}

// A map hint, restriction or quote takes the first complete answer.
// Experience is additive and uses the separate fold above.
bool answerQuery(const AdventureQuery& e, AdventureQueryResult& r)
{
    Listener listener;
    for (bool more = firstListener(onAdventureQuery,listener); more; more = nextListener(listener)) {
        AdventureQueryResult answer = {0};
        if (!emitOne(listener,e,answer) || !answer.handled)
            continue;
        if (e.purpose == QueryPurposeTerms && unsigned(answer.value) > 90) {
            rejectRequest(listener,"discount outside 0 to 90 percent");
            continue;
        }
        if (e.purpose == QueryPurposeUpgrade && unsigned(answer.value) > 300) {
            rejectRequest(listener,"upgrade price outside 0 to 300 percent");
            continue;
        }
        r = answer;
        return true;
    }
    return false;
}

bool adventureBlocked(AdventureQuery& e, int player, const hero* visitor, int message)
{
    e.purpose = QueryPurposeAccess;
    inspectVisitor(e,player,visitor);
    AdventureQueryResult r = {0};
    if (!answerQuery(e,r) || !r.blocked)
        return false;
    if (message)
        NormalDialog(r.hint[0] ? r.hint : wogText(message),NORMAL_DIALOG_DEFAULT);
    return true;
}

// The same worn set and actual Diplomacy rank price an outside purchase,
// a Hill Fort upgrade and a Scholar's offer. A monster also supplies the
// current mood. Previews pass a copy so looking cannot change the map.
static int quoteTerms(const hero* who, NewmapCell* monster)
{
    if (!handles(onAdventureQuery))
        return 0;
    AdventureQuery e = {{{0}}};
    e.purpose = QueryPurposeTerms;
    inspectVisitor(e,who ? who->playerOwner : -1,who);
    Adventure& site = e.offer.visit;
    site.x = site.y = site.z = -1;
    site.object = monster ? MONSTER : NOTHING;
    if (monster) {
        site.subtype = monster->objectIndex;
        e.disposition = monsterMood(*monster);
    }
    if (who) {
        e.mastery = who->SSLevel[eSecSkillDiplomacy];
        for (int i = eArtifactStatesmansMedal; i <= eArtifactAmbassadorsSash; ++i)
            if (who->IsWieldingArtifact(TArtifact(i)))
                ++e.artifacts;
    }
    AdventureQueryResult r = {0};
    if (!answerQuery(e,r))
        return 0;
    if (monster && r.mood)
        monster->monster_info.disposition = r.mood;
    return r.value;
}

int discount(const hero* who)
{
    if (!who)
        return 0;
    const int quoted = quoteTerms(who,NULL);
    if (!Rules::available(Rules::Price))
        return quoted;
    // A native quote takes a percent. Apply the same posted-price rules
    // as a Luau bill, including equipment and learned skill modifiers.
    return 100 - Rules::heroValue(*who, Rules::Price, 100-quoted, 10, 100);
}

// A single quote covers every slot. Only the local price sheet changes,
// never the upgrade table shared by the Hill Fort and other dwellings.
int UpgradeVisit::quote(const hero* who, bool human, int (&targets)[7]) const
{
    int i;
    for (i = 0; i < 7; ++i)
        targets[i] = eCreatureNone;
    if (!who || !handles(onAdventureQuery))
        return -1;
    AdventureQuery e = {{{0}}};
    e.purpose = QueryPurposeUpgrade;
    inspectVisitor(e,who->playerOwner,who);
    Adventure& site = e.offer.visit;
    site.human = human;
    site.x = site.y = site.z = site.subtype = -1;
    site.object = NOTHING;
    for (i = 0; i < 4; ++i)
        e.stock.recruits[i].unit = unitAvailable(creatures[i]) ? creatures[i] : eCreatureNone;
    for (i = 0; i < 7; ++i) {
        const int unit = e.offer.visit.army[i].unit;
        e.upgrades[i] = unitAvailable(unit) ?
            gpGame->get_upgraded_creature_type(TCreatureType(unit)) : eCreatureNone;
    }
    e.difficulty = gpGame->sSetup.difficulty;
    e.discount = discount(who);
    AdventureQueryResult r = {0};
    if (!answerQuery(e,r))
        return -1;
    bool any = false;
    for (i = 0; i < 7; ++i) {
        if (r.upgrades[i] && site.army[i].count > 0 && unitAvailable(e.upgrades[i]) &&
            e.upgrades[i] != site.army[i].unit) {
            targets[i] = e.upgrades[i];
            any = true;
        }
    }
    return any ? r.value : -1;
}

void bargainMonster(const hero* who, NewmapCell* cell)
{
    if (cell && cell->type == MONSTER)
        quoteTerms(who,cell);
}

bool queryAdventure(AdventureQuery& e, AdventureQueryResult& r, const hero* visitor,
                    const NewmapCell& cell, const type_point& point, int observer)
{
    if (!plugins())
        return false;
    if (visitor) {
        const bool human = e.purpose == QueryPurposeJoin ?
            unsigned(visitor->playerOwner) < kNumPlayers && gpGame->IsHuman(visitor->playerOwner) :
            e.purpose != QueryPurposeValue;
        if (!describe(e.offer,*visitor,cell,point,human,0,e.purpose == QueryPurposeValue))
            return false;
    } else {
        Adventure& view = e.offer.visit;
        view.object = cell.type;
        view.subtype = cell.objectIndex;
        view.x = point.x;
        view.y = point.y;
        view.z = point.z;
        view.hero = -1;
        view.human = unsigned(observer) < kNumPlayers;
        if (!snapshotWallet(view.wallet,observer))
            view.wallet.player = observer;
        view.day = gpGame->get_current_turn();
        view.week = (gpGame->month - 1) * 4 + gpGame->week;
        if (cell.type == COVER_OF_DARKNESS)
            describeCover(e.offer,cell);
        for (int i = 0; i < 7; ++i)
            view.army[i].unit = -1;
        e.offer.spells[0].id = e.offer.spells[1].id = -1;
    }
    describeLandmark(e.landmark,cell,visitor,point);
    return answerQuery(e,r);
}

i32 adventureValue(const hero& h, const NewmapCell& cell, const type_point& p)
{
    AdventureQuery e = {{{0}}};
    AdventureQueryResult r = {0};
    return queryAdventure(e,r,&h,cell,p) ? r.value : 0;
}

bool adventurePopup(const NewmapCell* cell, const type_point& p, int observer)
{
    if (!plugins() || !cell || (cell->type != SCHOLAR && cell->type != OBELISK) ||
        !cell->is_trigger || unsigned(observer) >= kNumPlayers)
        return false;
    AdventureQuery e = {{{0}}};
    if (!snapshotWallet(e.offer.visit.wallet,observer))
        return false;
    Adventure& v = e.offer.visit;
    v.object = cell->type;
    v.subtype = cell->objectIndex;
    v.x = p.x;
    v.y = p.y;
    v.z = p.z;
    v.hero = -1;
    v.human = true;
    v.day = gpGame->get_current_turn();
    v.week = (gpGame->month - 1) * 4 + gpGame->week;
    e.offer.spells[0].id = e.offer.spells[1].id = -1;
    if (cell->type == OBELISK) {
        if (unsigned(cell->extraInfo) >= sizeof(gpGame->obeliskPool) ||
            !(gpGame->obeliskPool[cell->extraInfo] & (1 << observer)))
            return false;
        e.offer.used = true;
        e.offer.freeSpell = siteSpell(cell);
        copyText(e.hint,sizeof(e.hint),gQuickViewText[cell->type]);
    } else {
        describeLesson(e.offer,*cell,NULL);
    }
    if (!e.offer.used)
        return false;
    e.purpose = QueryPurposePopup;
    Listener listener;
    for (bool more = firstListener(onAdventureQuery,listener); more; more = nextListener(listener)) {
        AdventureQueryResult r = {0};
        r.picture.kind = -1;
        if (emitOne(listener,e,r) && r.handled && r.hint[0] && validIcon(r.picture)) {
            NormalDialog(r.hint,NORMAL_DIALOG_POPUP,-1,-1,r.picture.kind,r.picture.id,-1,0,-1,0,-1,0);
            return true;
        }
    }
    return false;
}

// Inspect a known lesson after the ordinary map or Sorcery preview. A
// spectator can read a known hut even when no visitor is selected.
static bool hutText(const hero* visitor, const NewmapCell* cell, const type_point& p,
                    int observer, bool popup, AdventureQueryResult& r)
{
    if (!plugins() || !cell || cell->type != WITCH_HUT || !cell->is_trigger ||
        unsigned(observer) >= kNumPlayers || !cell->PlayerKnowsCell(observer) ||
        unsigned(cell->get_witch_skill()) >= kNumSecSkills || !unitAvailable(eCreatureCommanderAttacker))
        return false;
    AdventureQuery e = {{{0}}};
    e.purpose = popup ? QueryPurposePopup : QueryPurposeHint;
    e.offer.used = true;
    if (!visitor) {
        SiteLesson& subject = e.offer.lesson;
        subject.kind = SubjectSecondary;
        subject.topic = cell->get_witch_skill();
        copyText(subject.name,sizeof(subject.name),akSSkillTraits[subject.topic].m_name);
    }
    Commander c;
    describeCompanion(e.companion,visitor,c);
    copyText(e.hint,sizeof(e.hint),popup ? gQuickViewText[WITCH_HUT] : gText);
    return queryAdventure(e,r,visitor,*cell,p,observer) && r.hint[0];
}

bool hutPopup(const hero* visitor, const NewmapCell* cell, const type_point& p, int observer)
{
    AdventureQueryResult r = {0};
    if (!hutText(visitor,cell,p,observer,true,r))
        return false;
    showPopup(r.hint);
    return true;
}

void adventureHint(const hero* h, const NewmapCell* cell, const type_point& p, bool popup, int observer)
{
    if (!plugins() || !cell)
        return;
    if (!popup && cell->type == WITCH_HUT) {
        AdventureQueryResult result = {0};
        if (hutText(h,cell,p,mapInfoPlayer(),false,result))
            copyText(gText,sizeof(gText),result.hint);
        return;
    }
    if (cell->type == COVER_OF_DARKNESS) {
        if (!veil() || unsigned(observer) >= kNumPlayers || cell->object_type_index < 0)
            return;
        h = NULL;
    } else if (!h || !cell->is_trigger || (!numbered(*cell) && !shrineKind(cell->type))) {
        return;
    }
    AdventureQuery e = {{{0}}};
    AdventureQueryResult r = {0};
    e.purpose = popup ? QueryPurposePopup : QueryPurposeHint;
    copyText(e.hint,sizeof(e.hint),gText);
    if (queryAdventure(e,r,h,*cell,p,observer))
        copyText(gText,sizeof(gText),r.hint);
}

} // namespace Era
