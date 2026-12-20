#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "artifact.h"
#include "era.h"
#include "bridge.h"

#include <limits.h>
#include <string.h>

namespace Era {
extern TArtifactTraits (&artifactTable)[kNumArtifactTypes];
extern TArtifactComboTraits (&recipeTable)[kNumCombinationArtifacts];
static ArtifactResult g_effects[kNumArtifactTypes];
static bool g_backpack;

void resetRecipes()
{
    g_backpack = false;
    memset(g_effects, 0, sizeof(g_effects));
    for (int i = 0; i < kNumArtifactTypes; ++i)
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
    for (int i = 0; i < r.count; ++i) {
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
        }
    }
    if (!e.gloves && !e.boots && !e.admiral && !e.captain && !e.necklace)
        return 0;
    BackpackResult r = {0};
    return emit(e, r) ? r.movement : 0;
}
}
