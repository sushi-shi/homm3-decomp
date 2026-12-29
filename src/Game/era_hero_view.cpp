// One read-only skill projection for the hero, meeting, kingdom and level windows.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "sskilltraits.h"
#include "text.h"
#include "kb.h"
#include "message.h"
#include "inputmgr.h"
#include "winmgr.h"
#include "era.h"
#include "era_actor.h"
#include "era_buttons.h"
#include "era_dialog.h"
#include "era_window.h"
#include "era_career.h"
#include "era_hero_view.h"
#include "era_spies.h"
#include "era_inventory.h"
#include "era_machines.h"
#include "era_options.h"
#include "era_repairs.h"
#include "era_rule_events.h"
#include "era_skills.h"
#include "era_ten_skills.h"
#include "bridge.h"
#include "state.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

namespace Era {

const char* SkillCard::name() const
{
    return label[0] ? label : skill >= 0 ? akSSkillTraits[skill].m_name : "";
}

const char* SkillCard::rankText() const
{
    return grade[0] ? grade : rankName(rank);
}

int SkillCard::picture() const
{
    return skill < 0 ? -1 : skillOffer(skill, rank);
}

bool SkillCard::current(const hero* who) const
{
    return skill >= 0 && rank > 0 && skillRank(who, skill) == rank;
}

bool pagedSkills()
{
    return skillPages() > 1 && handles(onHeroSheet);
}

void snapshotHeroSheet(HeroSheet& e, const hero& who, int view, int places)
{
    e.view = view;
    e.id = unsigned(who.id) < kNumHeroes ? who.id : -1;
    e.owner = unsigned(who.playerOwner) < kNumPlayers ? who.playerOwner : -1;
    int viewer = gpGame ? gpGame->GetLocalPlayerGamePos() : -1;
    e.viewer = unsigned(viewer) < kNumPlayers ? viewer : -1;
    e.raisingDisabled = e.owner >= 0 && e.owner == e.viewer && necromancyDisabled(e.id);
    e.pageLimit = skillPages();
    e.places = places;
    e.count = min(who.numSSs, kNumSecSkills);
    e.limit = maxSkills();
    e.warfare = warfareIcon(&who);
    e.level = who.Level;
    for (int i = 0; i < kNumSecSkills; ++i) {
        e.order[i] = who.SSOrder[i] <= kNumSecSkills ? who.SSOrder[i] : 0;
        e.mastery[i] = who.SSLevel[i];
        e.ranks[i] = skillRank(&who, i);
    }
    for (int j = 0; j < 3; ++j)
        e.choices[j] = -1;
}

namespace {
// Do not let an invalid subscriber expose a duplicate, invented skill or
// a more attractive rank. A later subscriber gets the last accepted sheet.
bool validSheet(const HeroSheet& e, const HeroSheetResult& r, int learned)
{
    if (e.view == SheetCareer) {
        if (r.layout || r.total)
            return false;
        for (int i = 0; i < kNumSecSkills; ++i)
            if (r.career.permitted[i] && (e.ranks[i] < 3 || e.ranks[i] >= 5))
                return false;
    }
    if (r.book.available) {
        if (e.view != SheetOfficer || r.layout || r.total)
            return false;
        bool inBook[kNumSpells] = {false};
        for (int j = 0; j < 14; ++j) {
            const int spell = r.book.spells[j];
            if (inBook[spell])
                return false;
            inBook[spell] = true;
        }
    }
    if (e.view == SheetDetails) {
        if (r.layout || r.total)
            return false;
        int picture = r.detail.picture, item = r.detail.item;
        if (!(picture == -1 && !item) && !(picture >= 11 && picture <= 13 && !item) &&
            !(picture == 9 && item < kNumSpells) &&
            !(picture == 20 && item < 3 * kNumSecSkills + 3) &&
            !(picture == 21 && item < kNumCreatureAndSiegeWeaponTypes))
            return false;
    }
    const bool level = e.view == SheetLevel;
    const bool pages = e.view == SheetHero || e.view == SheetPreview;
    if (r.page >= r.pages || (level && r.layout && r.total != e.offers) ||
        (!level && r.total > learned) || (!pages && r.pages != 1))
        return false;
    if (pages && r.pages > max(1, e.pageLimit))
        return false;
    if (pages && r.layout && e.pageLimit > 1 && (!e.places || r.total != learned ||
        r.pages != max(1, (learned + e.places - 1) / e.places)))
        return false;
    const int visible = r.layout ? min(e.places, r.total - r.page * e.places) : 0;
    if (visible < 0)
        return false;
    bool seen[kNumSecSkills] = {false};
    for (int i = 0; i < 10; ++i) {
        const HeroSlot& slot = r.slots[i];
        const int id = slot.skill;
        if (i >= visible) {
            if (id != -1 || slot.rank || slot.label[0] || slot.grade[0])
                return false;
        } else {
            if (id < 0 || !slot.rank || seen[id])
                return false;
            if (level) {
                if (id != e.choices[i] || slot.rank != e.promotions[i])
                    return false;
            } else if (slot.rank != e.ranks[id] ||
                       (e.warfare && warfareMember(id) && e.warfare != id))
                return false;
            seen[id] = true;
        }
    }
    return true;
}

} // namespace

bool projectHeroSheet(const HeroSheet& e, HeroSheetResult& result, int learned)
{
    memset(&result, 0, sizeof(result));
    result.pages = 1;
    result.detail.picture = -1;
    for (int i = 0; i < 10; ++i)
        result.slots[i].skill = -1;
    Listener who;
    if (!firstListener(onHeroSheet, who))
        return false;
    do {
        HeroSheetResult next = result;
        if (emitOne(who, e, next)) {
            if ((!result.layout || next.layout) && (!result.book.available || next.book.available) &&
                validSheet(e, next, learned))
                result = next;
            else
                rejectRequest(who, "invalid skill order or rank");
        }
    } while (nextListener(who));
    return e.view == SheetCareer || e.view == SheetDetails || e.view == SheetOfficer || result.layout != 0;
}

bool heroDetail(const hero& h, const HeroDetail& input, DetailNote& note)
{
    HeroSheet e = {0};
    snapshotHeroSheet(e, h, SheetDetails, 0);
    e.detail = input;
    if (input.topic == TopicLuck)
        snapshotClassFacts(h, e.career);
    strncpy(e.hero, h.name, sizeof(e.hero) - 1);
    HeroSheetResult result;
    if (!projectHeroSheet(e, result, 0) || !result.detail.text[0])
        return false;
    note = result.detail;
    return true;
}

namespace {
void makeCards(const HeroSheetResult& result, SkillCard* cards, int count)
{
    for (int i = 0; i < count; ++i) {
        const HeroSlot& slot = result.slots[i];
        cards[i].skill = slot.skill;
        cards[i].rank = slot.rank;
        strcpy(cards[i].label, slot.label);
        strcpy(cards[i].grade, slot.grade);
    }
}

// Supplies the original controls when no runtime is active.
void nativeCards(hero* who, SkillCard* cards, int count, const int* offers)
{
    memset(cards, 0, sizeof(*cards) * count);
    for (int i = 0; i < count; ++i) {
        if (offers) {
            cards[i].skill = offers[i] < 0 ? -1 : offeredSkill(offers[i]);
            cards[i].rank = offers[i] < 0 ? 0 : offeredRank(offers[i]);
        } else {
            cards[i].skill = i < who->numSSs ? who->GetNthSS(i) : -1;
            cards[i].rank = skillRank(who, cards[i].skill);
        }
    }
}

} // namespace

int heroSkills(hero* who, int requested, SkillCard* cards, int& pages, bool preview)
{
    const int size = shownSkills();
    pages = 1;
    HeroSheet e = {0};
    HeroSheetResult r;
    if (handles(onHeroSheet)) {
        snapshotHeroSheet(e, *who, preview ? SheetPreview : SheetHero, size);
        e.requested = requested;
        if (projectHeroSheet(e, r, learnedSkills(who))) {
            makeCards(r, cards, size);
            pages = r.pages;
            return r.page;
        }
    }
    nativeCards(who, cards, size, NULL);
    return 0;
}

void sideSkills(hero* who, int side, SkillCard* cards)
{
    if (handles(onHeroSheet)) {
        HeroSheet e = {0};
        snapshotHeroSheet(e, *who, side < 0 ? SheetOverview : SheetMeeting, kNumSecSkillsPerHero);
        e.side = side < 0 ? 0 : side;
        HeroSheetResult r;
        if (projectHeroSheet(e, r, learnedSkills(who))) {
            makeCards(r, cards, kNumSecSkillsPerHero);
            return;
        }
    }
    nativeCards(who, cards, kNumSecSkillsPerHero, NULL);
}

void levelSkills(hero* who, int primary, const int* offers, int places, SkillCard* cards, HeroSheetResult& words)
{
    if (handles(onHeroSheet)) {
        HeroSheet e = {0};
        snapshotHeroSheet(e, *who, SheetLevel, places);
        strncpy(e.hero, who->name, sizeof(e.hero) - 1);
        const char* profession = unsigned(who->hero_class) < kNumHeroClasses ? who->get_class_name() : NULL;
        if (profession)
            strncpy(e.profession, profession, sizeof(e.profession) - 1);
        e.cap = max(0, levelCap());
        e.banked = primary < 0;
        if (unsigned(primary) < kNumPrimarySkills && gStatNames[primary])
            strncpy(e.primary, gStatNames[primary], sizeof(e.primary) - 1);
        if (e.banked && e.id >= 0)
            e.credit = read(PrimaryCredit, e.id);
        for (int i = 0; i < places && offers[i] >= 0; ++i) {
            ++e.offers;
            e.choices[i] = offeredSkill(offers[i]);
            e.promotions[i] = offeredRank(offers[i]);
        }
        if (projectHeroSheet(e, words, 0)) {
            makeCards(words, cards, places);
            return;
        }
    } else {
        memset(&words, 0, sizeof(words));
    }
    nativeCards(who, cards, places, offers);
}

// Displaced skills in older saves may have no slot. Read the complete
// learned list before changing a slot, so a failed page cannot lose one.
void recountSkills(hero& who)
{
    if (!pagedSkills())
        return;
    HeroSheet e = {0};
    snapshotHeroSheet(e, who, SheetHero, shownSkills());
    const int learned = learnedSkills(&who);
    HeroSheetResult r;
    if (!projectHeroSheet(e, r, learned) || r.page != 0)
        return;
    int order[kNumSecSkills], n = 0;
    bool seen[kNumSecSkills] = {false};
    const int pages = r.pages;
    for (int page = 0; page < pages; ++page) {
        e.requested = page;
        if (page && (!projectHeroSheet(e, r, learned) || r.page != page || r.pages != pages))
            return;
        for (int i = 0; i < e.places && r.slots[i].skill >= 0; ++i) {
            const int id = r.slots[i].skill;
            if (seen[id])
                return;
            order[n++] = id;
            seen[id] = true;
        }
    }
    if (n != learned)
        return;
    who.numSSs = min(learned, maxSkills());
    memset(who.SSOrder, 0, sizeof(who.SSOrder));
    for (int slot = 0; slot < who.numSSs; ++slot)
        who.SSOrder[order[slot]] = (unsigned char)(slot + 1);
}

// OW:H includes garrisons. Recount all heroes of the selected player.
void countSkills(int player)
{
    if (!pagedSkills() || unsigned(player) >= kNumPlayers)
        return;
    for (int i = 0; i < kNumHeroes; ++i) {
        hero& who = *gpGame->GetHero(THeroID(i));
        if (who.playerOwner == player)
            recountSkills(who);
    }
}

bool necromancyDisabled(int id)
{
    return unsigned(id) < kNumHeroes && hasProvider("raising_preference") &&
           read(DisableNecromancy, id) == 1;
}

namespace {
void qualifiers(HeroCommand& e, bool right, int modifiers)
{
    e.down = true;
    e.ctrl = (modifiers & MESSAGE_MODIFIER_CONTROL_KEYS) != 0;
    e.shift = (modifiers & MESSAGE_MODIFIER_SHIFT_KEYS) != 0;
    e.alt = (modifiers & MESSAGE_MODIFIER_ALT) != 0;
    e.right = right;
}

bool skillDisabled(const HeroCommand& e)
{
    return e.skill == eSecSkillNecromancy && necromancyDisabled(e.hero);
}

bool ownsPreference(const Listener& listener, const HeroCommand& e)
{
    return e.control == ControlSkill && e.part == SkillPartPicture && e.down && !e.right &&
           e.skill == eSecSkillNecromancy && provides(listener, "raising_preference");
}

} // namespace

// Reacquire the selected actor after every modal call. The same owner and
// slot on a reloaded map are not the same command.
class HeroAuthority {
    MemoryActor m_actor;
    int m_turn, m_page;
    heroWindow* m_window;
    THeroScreenWindow* m_hero;
    unsigned char m_order[kNumSecSkills];

public:
    HeroAuthority(const hero& h)
        : m_actor(MemoryActor::forHero(h.id, h.playerOwner)),
          m_turn(gpGame->get_current_turn()), m_page(heroWin ? heroWin->m_skillPage : 0),
          m_window(gpWindowManager ? gpWindowManager->lastActive : NULL), m_hero(heroWin)
    {
        memcpy(m_order, h.SSOrder, sizeof(m_order));
    }

    hero* current(const HeroCommand& e) const
    {
        if (!m_actor.current() || gpGame->get_current_turn() != m_turn ||
            giCurPlayer != e.owner || gpGame->GetLocalPlayerGamePos() != e.owner ||
            !gpGame->IsLocalHuman(e.owner) || holding_artifact.type != e.held ||
            heroWin != m_hero || (m_window && (!gpWindowManager || gpWindowManager->lastActive != m_window)))
            return NULL;
        if (e.view == SheetHero && heroWin && (heroWin->m_tavernPreview || heroWin->m_quickView ||
            heroWin->m_skillHero != e.hero || heroWin->m_skillPage != m_page))
            return NULL;
        hero* h = gpGame->GetHero(THeroID(e.hero));
        if (e.control == ControlArtifact && !currentArtifact(*h, e))
            return NULL;
        if (e.control == ControlPrimary && (h->GetStoredPrimarySkill(e.slot) != e.value ||
            primaryRoom(h, e.slot) != e.room || read(PrimaryCredit, e.hero) != e.credit))
            return NULL;
        if (e.control == ControlSkill && (memcmp(m_order, h->SSOrder, sizeof(m_order)) ||
            skillRank(h, e.skill) != e.mastery || skillDisabled(e) != bool(e.disabled)))
            return NULL;
        return h;
    }
};

hero* selectedHero(const HeroAuthority& authority, const HeroCommand& command)
{
    return authority.current(command);
}

namespace {
bool priceFits(const Listener& listener, const HeroCommand& e, const HeroCommandResult& r)
{
    return e.control == ControlPrimary && e.down && !e.right &&
           provides(listener, "primary_credit") && r.amount > 0 && r.amount <= e.room &&
           r.price > 0 && r.amount <= e.credit / r.price;
}

bool artifactOffer(const HeroCommand& e, const HeroCommandResult& r)
{
    if (!e.down || r.title[0] || r.amount || r.price || r.delay || r.count || r.cancel)
        return false;
    const ArtifactControl& view = e.artifact;
    if (r.mask)
        return e.right && !view.packed && !(r.mask & (r.mask - 1)) &&
               bool(r.disable) == !(view.switches & r.mask) && !useRequested(r.use);
    if (r.disable || r.use.slot != e.slot || r.use.packed != view.packed)
        return false;
    if (r.use.gain == ItemGainDiscard)
        return e.view == SheetHero && !e.right && view.machines && r.use.amount == view.machines && !r.use.days;
    return canUseItem(*gpGame->GetHero(THeroID(e.hero)), r.use, view.item, view.spell);
}

bool validCommandPrompt(const Listener& listener, const HeroCommand& e, const HeroCommandResult& r)
{
    if (!r.prompt[0] || r.page)
        return false;
    if (r.action == CommandNotice)
        return !r.amount && !r.price && !r.disable;
    if (e.control == ControlArtifact)
        return artifactOffer(e, r);
    if (e.control == ControlPrimary)
        return !r.disable && priceFits(listener, e, r);
    return ownsPreference(listener, e) && !r.price && !r.amount && r.disable != e.disabled;
}

void askCommand(hero& h, const HeroCommand& e, const HeroCommandResult& r)
{
    const int kind = r.action == CommandConfirm ? NORMAL_DIALOG_YESNO :
                     (e.control == ControlSkill || e.control == ControlArtifact) && e.right ?
                     NORMAL_DIALOG_POPUP : NORMAL_DIALOG_DEFAULT;
    if (e.control == ControlArtifact) {
        const ArtifactControl& view = e.artifact;
        NormalDialog(r.prompt, kind, -1, -1, view.spell >= 0 ? RES_SPELL : RES_ARTIFACT,
                     view.spell >= 0 ? view.spell : view.item);
    } else if (e.control == ControlPrimary)
        NormalDialog(r.prompt, kind, -1, -1, RES_PRIMARY_SKILL_ATTACK + e.slot, r.amount);
    else if (e.skill == eSecSkillNecromancy)
        NormalDialog(r.prompt, kind, -1, -1, RES_MONSTER, h.getNecromancyCreature());
    else
        NormalDialog(r.prompt, kind);
}

// A cancelled prompt ends the click. Only its author can receive an
// affirmative reply. The learner, amount and price must still match.
void finishCommand(const Listener& listener, const HeroAuthority& authority,
                   HeroCommand& e, const HeroCommandResult& offer)
{
    hero* h = authority.current(e);
    if (!h || !activeListener(listener))
        return;
    e.phase = CommandAccept;
    HeroCommandResult answer = {0};
    if (!emitOne(listener, e, answer))
        return;
    if (e.control == ControlArtifact) {
        if (answer.action != (offer.mask ? CommandPreference : CommandConsumeItem) ||
            answer.prompt[0] || answer.page || answer.mask != offer.mask || answer.disable != offer.disable ||
            memcmp(&answer.use, &offer.use, sizeof(offer.use)) || !artifactOffer(e, answer)) {
            rejectRequest(listener, "the equipment answer changed the proposed item or effect");
            return;
        }
        h = authority.current(e);
        if (!h)
            return;
        if (answer.mask)
            store(GearDisabled, e.hero, e.artifact.switches ^ answer.mask);
        else if (answer.use.gain == ItemGainDiscard) {
            dropMachine(h, e.slot - eArtifactSlotWarMachine1);
            refreshDialog();
        } else if (useItem(*h, answer.use, e.artifact.item, e.artifact.spell) &&
                   (e.view == SheetHero || e.right))
            refreshDialog();
        return;
    }
    if (answer.mask || useRequested(answer.use)) {
        rejectRequest(listener, "an item requires an equipment click");
        return;
    }
    if (e.control == ControlSkill) {
        if (answer.action != CommandPreference || !ownsPreference(listener, e) || answer.disable != offer.disable ||
            answer.amount || answer.price || answer.page || answer.prompt[0] || answer.title[0]) {
            rejectRequest(listener, "invalid skill preference");
            return;
        }
        if (authority.current(e)) {
            store(DisableNecromancy, e.hero, answer.disable);
            refreshDialog();
        }
        return;
    }
    if (answer.action != CommandNumber || !answer.prompt[0] || !answer.title[0] ||
        answer.page || answer.disable || answer.amount != offer.amount || answer.price != offer.price) {
        rejectRequest(listener, "invalid skill purchase question");
        return;
    }
    e.amount = numberInput(answer.title, answer.prompt, answer.amount);
    if (!e.amount || !activeListener(listener) || !authority.current(e))
        return;
    e.phase = CommandInput;
    HeroCommandResult change = {0};
    if (!emitOne(listener, e, change))
        return;
    if (change.action != CommandImprove || change.mask || useRequested(change.use) ||
        change.price != offer.price || change.amount > offer.amount ||
        change.amount > e.amount || !priceFits(listener, e, change) || change.page || change.disable ||
        change.prompt[0] || change.title[0]) {
        rejectRequest(listener, "invalid skill price or quantity");
        return;
    }
    h = authority.current(e);
    if (h) {
        store(PrimaryCredit, e.hero, e.credit - change.amount * change.price);
        h->AdjustPrimarySkill(e.slot, change.amount);
        refreshDialog();
    }
}
} // namespace

// Browsing a second page only changes this window, including in previews.
bool changeSkillPage(int delta)
{
    if (!heroWin || !pagedSkills() || holding_artifact.type != eArtifactNone || !delta)
        return false;
    heroWin->m_skillPage += delta;
    heroWin->SetupHeroView();
    heroWin->DrawWindow(true, 0, 32767);
    return true;
}

static bool sendCommand(hero* who, HeroCommand& e, const ButtonOwner* owner, bool* exchange)
{
    if (!who || !gpGame || unsigned(who->id) >= kNumHeroes || gpGame->GetHero(THeroID(who->id)) != who)
        return false;
    const bool lesson = e.view == SheetHero && e.control == ControlSkill && e.part == SkillPartPicture &&
                        e.down && !e.right && !e.shift && !e.alt && Rules::trainingOffered(who);
    Listener listener;
    if (!lesson && !handles(onHeroCommand))
        return false;
    e.hero = who->id;
    e.owner = who->playerOwner;
    e.viewer = gpGame->GetLocalPlayerGamePos();
    e.held = holding_artifact.type;
    const bool held = e.held != eArtifactNone;
    const bool pageButton = owner && e.control == ControlButton && e.view == SheetHero && pagedSkills();
    if ((held && (e.control != ControlArtifact || e.view != SheetHero || e.right)) ||
        (!pageButton && (e.owner < 0 || e.owner != e.viewer)) ||
        (e.view != SheetHero && e.view != SheetMeeting))
        return false;
    if (e.control == ControlArtifact) {
        if (!artifactControl(*who, e) || (held && !e.artifact.machines))
            return false;
    } else if (e.control == ControlPrimary) {
        if (e.view != SheetHero || unsigned(e.slot) >= kNumPrimarySkills)
            return false;
        e.credit = read(PrimaryCredit, e.hero);
        e.room = primaryRoom(who, e.slot);
        e.value = who->GetStoredPrimarySkill(e.slot);
    } else if (e.control == ControlSkill) {
        if (!e.mastery || unsigned(e.skill) >= kNumSecSkills ||
            unsigned(e.slot) >= unsigned(e.view == SheetMeeting ? kNumSecSkillsPerHero : shownSkills()))
            return false;
        e.disabled = skillDisabled(e);
        if (e.skill == eSecSkillEstates)
            e.estatesBonus = estatesBonus(*who);
        const char* text = akSSkillTraits[e.skill].m_levelDescriptions[min(3, e.mastery) - 1];
        if (text)
            strncpy(e.description, text, sizeof(e.description) - 1);
    }
    HeroAuthority authority(*who);
    // A bound button can page through a preview. It never grants control
    // over a hero who is absent, belongs to another player or cannot act.
    const bool browsing = e.owner < 0 || e.owner != e.viewer || !authority.current(e);
    if (browsing && !pageButton)
        return false;
    for (bool more = firstListener(onHeroCommand, listener); more; more = nextListener(listener)) {
        if (owner && (owner->generation != listener.generation || owner->module != listener.module))
            continue;
        HeroCommandResult r = {0};
        if (!emitOne(listener, e, r))
            continue;
        if (browsing && r.action != CommandPage)
            continue;
        if ((r.mask || useRequested(r.use)) && (r.action != CommandConfirm || e.control != ControlArtifact)) {
            rejectRequest(listener, "an item requires a separate equipment confirmation");
            continue;
        }
        if (r.action == CommandPass || r.action == CommandConsume) {
            if (!r.price && !r.amount && !r.disable && !r.page && !r.prompt[0] && !r.title[0]) {
                if (r.action == CommandConsume)
                    return true;
                continue;
            }
        } else if (r.action == CommandAssignment) {
            if (!r.price && !r.amount && !r.disable && !r.page && !r.prompt[0] && !r.title[0] &&
                !r.count && !r.cancel && !r.delay && heroAssignment(authority, e, listener))
                return true;
        } else if (r.action == CommandPage) {
            if (pageButton && !r.price && !r.amount && !r.disable && !r.prompt[0] && !r.title[0])
                return changeSkillPage(r.page);
        } else if ((r.action == CommandNotice || r.action == CommandConfirm) && validCommandPrompt(listener, e, r)) {
            if (exchange)
                *exchange = useRequested(r.use) || (r.action == CommandNotice && e.control == ControlArtifact);
            askCommand(*who, e, r);
            if (r.action == CommandConfirm && gpWindowManager &&
                gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
                finishCommand(listener, authority, e, r);
            return true;
        }
        rejectRequest(listener, "unsupported hero command");
    }
    // A native command may own the normal click (e.g. espionage).
    // Ctrl-click can still reach the skill's Luau training choices,
    // even when there are no native hero commands in this profile.
    if (lesson && Rules::training(*who, e.skill)) {
        if (authority.current(e))
            refreshDialog();
        return true;
    }
    return false;
}

bool heroCommand(hero* who, HeroCommand& e, bool* exchange)
{
    return sendCommand(who, e, NULL, exchange);
}

bool artifactClick(hero* who, int slot, bool packed, bool right, int modifiers, int side, bool* exchange)
{
    if (side < -1 || side > 1)
        return false;
    HeroCommand e = {0};
    e.control = ControlArtifact;
    e.view = side < 0 ? SheetHero : SheetMeeting;
    e.side = side < 0 ? 0 : side;
    e.slot = slot;
    e.artifact.packed = packed;
    e.skill = -1;
    qualifiers(e, right, modifiers);
    return heroCommand(who, e, exchange);
}

bool primaryClick(hero* who, int primary, int modifiers, bool right)
{
    HeroCommand e = {0};
    e.control = ControlPrimary;
    e.slot = primary;
    e.skill = -1;
    if (gpInputManager)
        modifiers |= gpInputManager->GetCurrQuals();
    qualifiers(e, right, modifiers);
    return heroCommand(who, e);
}

bool skillClick(hero* who, const SkillCard& card, int slot, int part, int modifiers, bool right, int side)
{
    HeroCommand e = {0};
    e.control = ControlSkill;
    e.slot = slot;
    e.part = part;
    e.skill = card.skill;
    e.mastery = card.rank;
    if (gpInputManager)
        modifiers |= gpInputManager->GetCurrQuals();
    if (side >= 0) {
        e.view = SheetMeeting;
        e.side = side;
    }
    qualifiers(e, right, modifiers);
    return heroCommand(who, e);
}

bool heroButton(hero* who, const ButtonOwner& button, bool down, bool right, int modifiers)
{
    HeroCommand e = {0};
    if (button.name.empty() || button.name.size() >= sizeof(e.button))
        return false;
    e.control = ControlButton;
    e.skill = -1;
    qualifiers(e, right, modifiers);
    e.down = down;
    strcpy(e.button, button.name.c_str());
    return sendCommand(who, e, &button, NULL);
}

} // namespace Era
