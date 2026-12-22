#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "artifact.h"
#include "era.h"
#include "era_relics.h"
#include "era_gear.h"
#include "era_inventory.h"
#include "state.h"
#include "spelldefs.h"
#include "inputmgr.h"
#include "message.h"
#include "kb.h"
#include "winmgr.h"
#include "text.h"
#include "bridge.h"

#include <limits.h>
#include <string.h>

namespace Era {
enum UseCase { Manual, Morning, BeforeCombat };

static bool consume(hero* who, int index, bool pack, bool ask, UseCase phase, int pass, int enemy)
{
    if (!handles(onSacrifice) || !who || who->id < 0 || who->id >= kNumHeroes ||
        who->playerOwner < 0 || index < 0 || index >= (pack ? HERO_BACKPACK_CAPACITY : kNumArtifactSlots) ||
        (!pack && index >= eArtifactSlotWarMachine1 && index <= eArtifactSlotSpellbook))
        return false;
    type_artifact item = pack ? who->get_backpack(index) : who->get_artifact(TArtifactSlot(index));
    if (item.type < 0 || item.type >= kNumArtifactTypes)
        return false;
    const TArtifactTraits& t = akArtifactTraits[item.type];
    int today = gpGame->get_current_turn();
    int bonus = today <= read(BannerExpiry, who->id) ? read(BannerSpeed, who->id) : 0;
    Sacrifice e = { phase, gpGame->sSetup.difficulty, who->Level, enemy, who->mana, who->GetMaxMana(),
        who->SSLevel[eSecSkillLearning], bonus, item.type, t.m_class,
        t.m_targetCombo >= 0 || t.m_comboType >= 0, -1 };
    if (item.type == eArtifactSpellScroll) {
        if (item.spell < 0 || item.spell >= kNumSpells)
            return false;
        e.spell = item.spell;
        const TSpellTraits& spell = akSpellTraits[item.spell];
        e.level = spell.m_level;
        if (spell.m_name)
            strncpy(e.name, spell.m_name, sizeof(e.name) - 1);
    }
    e.passId = pass;
    SacrificeResult r = {0};
    if (!emit(e, r) || !r.consume || (!r.experience && !r.mana && !(r.move && r.days)))
        return false;
    if (ask) {
        if (!r.prompt[0])
            return false;
        NormalDialog(r.prompt, NORMAL_DIALOG_YESNO, -1, -1,
                     e.spell >= 0 ? RES_SPELL : RES_ARTIFACT,
                     e.spell >= 0 ? e.spell : e.item, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return true;
    }
    // Remove this exact slot before a level-up can reopen the hero window.
    if (pack)
        who->remove_backpack_artifact(short(index));
    else
        who->remove_artifact(TArtifactSlot(index));
    if (r.mana) {
        int value = who->mana + r.mana;
        who->mana = short(value < SHRT_MAX ? value : SHRT_MAX);
    }
    if (r.days && r.move) {
        store(BannerSpeed, who->id, r.move);
        store(BannerExpiry, who->id, today + r.days);
    }
    if (r.experience)
        who->GiveExperience(r.experience, true, false);
    return true;
}

bool sacrifice(hero* who, int index, bool pack, bool ask)
{
    return consume(who, index, pack, ask, Manual, 0, 0);
}

bool controlItem(hero* who, int index, bool pack)
{
    return who->playerOwner >= 0 && who->playerOwner == gpGame->GetLocalPlayerGamePos() &&
        (gpInputManager->GetCurrQuals() & MESSAGE_MODIFIER_CONTROL_KEYS) &&
        (sacrifice(who, index, pack, true) || showEnsemble(who,index,pack));
}

void useSupplies(hero* who, const hero* enemy)
{
    if (!handles(onSacrifice) || !who || who->playerOwner < 0 || who->belongs_to_human() ||
        (enemy && (enemy->playerOwner < 0 || !enemy->belongs_to_human())))
        return;
    for (int pass = 0; pass < 3; ++pass) {
        for (int i = 0; i < HERO_BACKPACK_CAPACITY; ++i) {
            if (who->get_backpack(i).type == eArtifactNone)
                continue;
            if (consume(who, i, true, false, enemy ? BeforeCombat : Morning,
                        pass, enemy ? enemy->Level : 0))
                break;
        }
    }
}

void dailyItems(hero* who)
{
    dailyRelics(who);
    if (!handles(onSacrifice))
        return;
    int day = gpGame->get_current_turn();
    if (day <= 1)
        return;
    int bonus = read(BannerSpeed, who->id);
    if (day <= read(BannerExpiry, who->id) && bonus > 0 && bonus <= 10000)
        who->currMobility += bonus;
    else if (bonus) {
        store(BannerSpeed, who->id, 0);
        store(BannerExpiry, who->id, 0);
    }
    useSupplies(who, NULL);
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
    int total = 0;
    bool slotCovered = false;
    int capacities[15] = {0};
    int i;
    for (i = 0; i < r.count; ++i) {
        int id = r.parts[i];
        const TArtifactTraits& part = artifactTable[id];
        int mask = part.m_allowableSlotMask;
        if (!mask || part.m_targetCombo >= 0 || part.m_comboType >= 0 ||
            id == r.product || parts[id] || part.m_cost < 0 || part.m_cost > INT_MAX - total)
            return;
        // Recipes must fit a hero, must leave a slot for their result and
        // cannot form cycles or consume the same equipped piece twice.
        if (++capacities[mask] > part.getAllowableSlots().count())
            return;
        if (mask == product.m_allowableSlotMask)
            slotCovered = true;
        parts[id] = true;
        total += part.m_cost;
    }
    if (!slotCovered)
        return;
    recipeTable[slot] = TArtifactComboTraits(TArtifact(r.product), parts);
    product.m_comboType = slot;
    product.m_cost = total;
    for (i = 0; i < r.count; ++i)
        artifactTable[r.parts[i]].m_targetCombo = slot;
}

void configureRecipes()
{
    g_backpack = handles(onBackpack);
    if (!handles(onCombination))
        return;
    for (int i = kNumStockCombinations; i < kNumCombinationArtifacts; ++i) {
        Combination e = { i - kNumStockCombinations };
        CombinationResult r = { -1 };
        if (emit(e, r))
            install(i, r);
    }
}

int artifactSpell(int id)
{
    return g_effects[id].spell;
}

int artifactBonus(int id, int skill)
{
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
    if (!e.gloves && !e.boots && !e.admiral && !e.captain && !e.necklace)
        return 0;
    BackpackResult r = {0};
    return emit(e, r) ? r.movement : 0;
}
}
