#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "artifact.h"
#include "era.h"
#include "era_classes.h"
#include "era_fate.h"
#include "era_relics.h"
#include "era_gear.h"
#include "era_inventory.h"
#include "era_machines.h"
#include "era_engineering.h"
#include "era_dialog.h"
#include "spelldefs.h"
#include "text.h"
#include "bridge.h"
#include "state.h"

#include <limits.h>
#include <string.h>

namespace Era {

// Match GiveArtifact and add_to_backpack without equipping the prize,
// changing bonuses or opening a combination dialog.
bool canReceiveArtifact(const hero* who, int id, bool backpackOnly)
{
    if (!who || unsigned(id) >= kNumArtifactTypes || !akArtifactTraits[id].m_name)
        return false;
    int i;
    if (!backpackOnly)
        for (i = 0; i < kNumArtifactSlots; ++i)
            if (who->can_equip_artifact(TArtifact(id), TArtifactSlot(i)))
                return true;
    if (who->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY ||
        id == eArtifactCatapult || id == eArtifactBallista ||
        id == eArtifactAmmoCart || id == eArtifactFirstAidTent)
        return false;
    for (i = 0; i < HERO_BACKPACK_CAPACITY; ++i)
        if (who->get_backpack(i).type == eArtifactNone)
            return true;
    return false;
}

// HE:A3, wog-erm.cpp:7044 and Erm.pas:6463. The first matching copy
// leaves an empty place. For a scroll, both the item and spell must match.
bool takeFromBag(hero* who, const type_artifact& item)
{
    if (item.type == eArtifactNone)
        return false;
    for (int i = 0; i < HERO_BACKPACK_CAPACITY; ++i) {
        const type_artifact& entry = who->get_backpack(i);
        if (entry.type == item.type && entry.spell == item.spell) {
            who->clearBackpackSlot(i);
            return true;
        }
    }
    return false;
}

// Remove a worn match through the regular path so a combination also
// releases its component slots, skills and spells.
bool takeArtifact(hero* who, const type_artifact& item, bool wornFirst)
{
    if (item.type == eArtifactNone)
        return false;
    if (!wornFirst && takeFromBag(who, item))
        return true;
    for (int i = 0; i < kNumArtifactSlots; ++i) {
        const type_artifact& entry = who->get_artifact(TArtifactSlot(i));
        if (entry.type == item.type && entry.spell == item.spell) {
            who->remove_artifact(TArtifactSlot(i));
            return true;
        }
    }
    return wornFirst && takeFromBag(who, item);
}

static const type_artifact* atSlot(const hero& h, int slot, bool packed)
{
    if (unsigned(slot) >= unsigned(packed ? HERO_BACKPACK_CAPACITY : kNumArtifactSlots))
        return NULL;
    const type_artifact& item = packed ? h.get_backpack(slot) : h.get_artifact(TArtifactSlot(slot));
    if (unsigned(item.type) >= kNumArtifactTypes ||
        (item.type == eArtifactSpellScroll && unsigned(item.spell) >= kNumSpells))
        return NULL;
    return &item;
}

static int equippedMachines(const hero& h, const HeroCommand& e)
{
    return e.artifact.packed ? 0 : machineAmount(&h, e.slot - eArtifactSlotWarMachine1);
}

bool artifactControl(const hero& h, HeroCommand& e)
{
    ArtifactControl& view = e.artifact;
    const type_artifact* item = atSlot(h, e.slot, view.packed != 0);
    if (!item)
        return false;
    const TArtifactTraits& t = akArtifactTraits[item->type];
    view.item = item->type;
    view.machines = equippedMachines(h, e);
    if (e.right && !view.packed)
        snapshotGear(&h, view.gear);
    view.quality = t.m_class;
    view.switches = read(GearDisabled, h.id);
    view.learning = h.SSLevel[eSecSkillLearning];
    view.spell = -1;
    if (item->type == eArtifactSpellScroll) {
        view.spell = item->spell;
        const TSpellTraits& spell = akSpellTraits[item->spell];
        view.level = spell.m_level;
        if (spell.m_name)
            strncpy(view.name, spell.m_name, sizeof(view.name) - 1);
    }
    if (t.m_description)
        strncpy(e.description, t.m_description, sizeof(e.description) - 1);
    return true;
}

static bool sameItem(const hero& h, int slot, bool packed, int item, int spell)
{
    const type_artifact* current = atSlot(h, slot, packed);
    return current && item == current->type &&
        spell == (current->type == eArtifactSpellScroll ? current->spell : -1);
}

bool currentArtifact(const hero& h, const HeroCommand& e)
{
    const ArtifactControl& view = e.artifact;
    return sameItem(h, e.slot, view.packed != 0, view.item, view.spell) &&
           view.machines == equippedMachines(h, e) &&
           read(GearDisabled, h.id) == view.switches && view.learning == h.SSLevel[eSecSkillLearning] &&
           view.quality == akArtifactTraits[view.item].m_class &&
           (view.spell < 0 || view.level == akSpellTraits[view.spell].m_level);
}

bool useRequested(const ItemUse& use)
{
    return use.gain || use.slot || use.packed || use.amount || use.days;
}

bool canUseItem(const hero& h, const ItemUse& use, int item, int spell)
{
    if (unsigned(h.id) >= kNumHeroes || unsigned(h.playerOwner) >= kNumPlayers || !use.amount ||
        (!use.packed && use.slot >= eArtifactSlotWarMachine1 && use.slot <= eArtifactSlotSpellbook) ||
        !sameItem(h, use.slot, use.packed != 0, item, spell))
        return false;
    if (use.gain == ItemGainMovement)
        return use.days > 0 && use.amount <= 10000;
    if (use.days)
        return false;
    return use.gain == ItemGainMana ||
           (use.gain == ItemGainExperience && h.experience <= INT_MAX - use.amount);
}

bool removeSelectedItem(hero& h, const ItemUse& use, int item, int spell)
{
    if ((!use.packed && use.slot >= eArtifactSlotWarMachine1 && use.slot <= eArtifactSlotSpellbook) ||
        !sameItem(h, use.slot, use.packed != 0, item, spell))
        return false;
    if (use.packed)
        h.clearBackpackSlot(use.slot);
    else
        h.remove_artifact(TArtifactSlot(use.slot));
    return true;
}

bool useItem(hero& h, const ItemUse& use, int item, int spell)
{
    if (!canUseItem(h, use, item, spell))
        return false;
    const int amount = use.gain == ItemGainExperience ? min(use.amount, experienceRoom(h)) : use.amount;
    if (amount <= 0)
        return false;
    // Reserve the temporary effect before taking the item. A full table
    // must not cost a banner. Level rewards can rearrange the backpack.
    if (use.gain == ItemGainMovement && !startBanner(&h, use.amount, use.days))
        return false;
    if (!removeSelectedItem(h, use, item, spell))
        return false;
    if (use.gain == ItemGainMana)
        h.mana = short(min(int(SHRT_MAX), h.mana + use.amount));
    else if (use.gain == ItemGainExperience)
        h.GiveExperience(amount, true, false);
    return true;
}

extern TArtifactTraits (&artifactTable)[kNumArtifactTypes];
extern TArtifactComboTraits (&recipeTable)[kNumCombinationArtifacts];
static ArtifactResult g_effects[kNumArtifactTypes];
static bool g_backpack;

void resetRecipes()
{
    g_backpack = false;
    memset(g_effects, 0, sizeof(g_effects));
    int i;
    for (i = 0; i < kNumArtifactTypes; ++i)
        g_effects[i].spell = -1;
    for (i = kNumStockCombinations; i < kNumCombinationArtifacts; ++i)
        recipeTable[i] = TArtifactComboTraits();
}

void itemEffects(int id, const ArtifactResult& effects)
{
    if (id >= kNumArtifacts && !artifactTable[id].m_allowableSlotMask)
        return;
    g_effects[id] = effects;
    if (effects.spell >= 0)
        artifactTable[id].m_givesSpells = true;
}

static void install(int slot, const CombinationResult& r)
{
    if (r.product < 0 || r.count < 2)
        return;
    TArtifactTraits& product = artifactTable[r.product];
    if (!product.m_allowableSlotMask || product.m_comboType >= 0 || product.m_targetCombo >= 0)
        return;

    std::bitset<kNumArtifactTypes> parts;
    bool slotCovered = false;
    int capacities[15] = {0};
    int i;
    for (i = 0; i < r.count; ++i) {
        int id = r.parts[i];
        const TArtifactTraits& part = artifactTable[id];
        int mask = part.m_allowableSlotMask;
        if (!mask || part.m_targetCombo >= 0 || part.m_comboType >= 0 ||
            id == r.product || parts[id])
            return;
        // Recipes must fit a hero, must leave a slot for their result and
        // cannot form cycles or consume the same equipped piece twice.
        if (++capacities[mask] > part.getAllowableSlots().count())
            return;
        if (mask == product.m_allowableSlotMask)
            slotCovered = true;
        parts[id] = true;
    }
    if (!slotCovered)
        return;
    recipeTable[slot] = TArtifactComboTraits(TArtifact(r.product), parts);
    product.m_comboType = slot;
    for (i = 0; i < r.count; ++i)
        artifactTable[r.parts[i]].m_targetCombo = slot;
}

void configureRecipes()
{
    g_backpack = handles(onBackpack);
    // BuildUpNewComboArts: the Barbarian Lord's Axe of Ferocity has four parts.
    if (plugins()) {
        CombinationResult axe = {eArtifactBarbarianLordsAxeOfFerocity, 4,
            {eArtifactOgresClubOfHavoc, eArtifactTargOfTheRampagingOgre,
             eArtifactCrownOfTheSupremeMagi, eArtifactTunicOfTheCyclopsKing}};
        install(kNumStockCombinations, axe);
    }
    for (int i = kNumStockCombinations; i < kNumCombinationArtifacts; ++i) {
        Combination e = { i - kNumStockCombinations };
        CombinationResult r = { -1 };
        if (handles(onCombination) && emit(e, r) && r.product >= 0)
            install(i, r);
    }
}

int duplicateSlot(const hero* who,int item)
{
    if (unsigned(item)>=kNumArtifactTypes || !g_effects[item].stowDuplicate || !running())
        return -1;
    const int player=unsigned(who->playerOwner)<kNumPlayers ? who->playerOwner : giCurPlayer;
    if (g_effects[item].stowDuplicate==1 && (unsigned(player)>=kNumPlayers || !gpGame->IsHuman(player)))
        return -1;
    for (int i=0; i<kNumArtifactSlots; ++i)
        if (who->get_artifact(TArtifactSlot(i)).type==item)
            return i;
    return -1;
}

int artifactSpell(int id)
{
    return g_effects[id].spell;
}

int artifactBonus(int id, int skill)
{
    // BuildUpNewComboArts: the Crimson Shield of Retribution defends as well.
    if (id == eArtifactCrimsonShieldOfRetribution && skill == ePriSkillDefense && plugins())
        return g_effects[id].stats[skill]+2;
    return g_effects[id].stats[skill];
}

bool freeAttack(const hero* who)
{
    for (int slot = 0; slot < kNumArtifactSlots; ++slot) {
        TArtifact item = who->get_artifact(TArtifactSlot(slot)).type;
        if (item >= 0 && g_effects[item].freeAttack)
            return true;
    }
    return false;
}

int packIncome(const hero* who, int id)
{
    if (!g_effects[id].backpackIncome)
        return 0;
    int count = 0;
    for (int i = 0; i < HERO_BACKPACK_CAPACITY; ++i)
        if (who->get_backpack(i).type == id)
            ++count;
    return count;
}

int packMobility(const hero* who, bool sea)
{
    if (!g_backpack)
        return 0;
    Backpack e = { sea };
    for (int i = 0; i < HERO_BACKPACK_CAPACITY; ++i) {
        TArtifact id = who->get_backpack(i).type;
        switch (id) {
        case eArtifactEquestriansGloves: e.gloves = !who->IsWieldingArtifact(id); break;
        case eArtifactBootsOfSpeed: e.boots = !who->IsWieldingArtifact(id); break;
        case eArtifactAdmiralsHat: e.admiral = !who->IsWieldingArtifact(id); break;
        case eArtifactSeaCaptainsHat: e.captain = !who->IsWieldingArtifact(id); break;
        case eArtifactNecklaceOfOceanGuidance: e.necklace = !who->IsWieldingArtifact(id); break;
        default: break;
        }
    }
    // A packed Admiral's Hat fills only missing sea bonuses. An equipped
    // part has already contributed through the normal mobility formula.
    if (e.admiral) {
        e.captain = !who->IsWieldingArtifact(eArtifactSeaCaptainsHat);
        e.necklace = !who->IsWieldingArtifact(eArtifactNecklaceOfOceanGuidance);
    }
    if (!e.gloves && !e.boots && !e.captain && !e.necklace)
        return 0;
    BackpackResult r = {0};
    return emit(e, r) ? r.movement : 0;
}
}
