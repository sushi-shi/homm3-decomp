// The mirrored random maps of HD+ (rmg_mirror.h): the names that ask for
// one, and the heroes of their prisons. The generator itself is rmg.cpp;
// what the game does on such a map is mirroredmap.cpp.
#include "rmg_mirror.h"

#include <string.h>
#include <vector>

#include "herotraits.h"
#include "Platform/Random.h"

bool IsMirrorTemplateName(const char* name)
{
    if (strncmp(name, "_mir", 4) == 0 || strncmp(name, "mir", 3) == 0
            || strncmp(name, "mt", 2) == 0)
        return true;
    return name[0] == 'h' && name[1] >= '0' && name[1] <= '9' && name[2] != '\0';
}

static const THeroID g_mirrorBarredFirst[] = {
    eHeroDesslock, eHeroIvor, eHeroRugard, eHeroFion, eHeroCharna, eHeroAjit,
    eHeroJabarkas, eHeroBron, eHeroKorbac, eHeroLacus, eHeroKalt,
    eHeroMonere, eHeroPasis
};
static const THeroID g_mirrorBarredSecond[] = {
    eHeroSirChristian, eHeroRion, eHeroGem, eHeroTorosar, eHeroPyre,
    eHeroArlach, eHeroGurnisson, eHeroGerwulf, eHeroVerdish
};
static const THeroID g_mirrorBarredThird[] = {
    eHeroRislav, eHeroUfretin, eHeroPiquedram, eHeroIgnatius, eHeroCalh,
    eHeroStraker, eHeroGalThran, eHeroLorelei, eHeroShakti, eHeroGretchin,
    eHeroTyraxor, eHeroDrakon, eHeroOris
};
static const THeroID g_mirrorBarredLast[] = {
    eHeroSirMullich, eHeroSolmyr, eHeroAislinn, eHeroDeemer, eHeroLuna
};
#define HERO_LIST(heroes) { heroes, sizeof(heroes) / sizeof(heroes[0]) }
const TMirrorBarredHeroes g_mirrorBarredHeroes[MIRROR_BARRED_LISTS] = {
    HERO_LIST(g_mirrorBarredFirst), HERO_LIST(g_mirrorBarredSecond),
    HERO_LIST(g_mirrorBarredThird), HERO_LIST(g_mirrorBarredLast)
};
#undef HERO_LIST

void TMirrorHeroPool::Clear()
{
    memset(m_free, 0, sizeof(m_free));
    memset(m_counts, 0, sizeof(m_counts));
}

void TMirrorHeroPool::Offer(THeroID hero)
{
    m_free[hero] = true;
    ++m_counts[akHeroTraits[hero].m_class];
}

void TMirrorHeroPool::Take(THeroID hero)
{
    if (m_free[hero])
        Reserve(hero);
}

void TMirrorHeroPool::Reserve(THeroID hero)
{
    m_free[hero] = false;
    --m_counts[akHeroTraits[hero].m_class];
}

void TMirrorHeroPool::BarHeroes()
{
    for (i32 list = 0; list < MIRROR_BARRED_LISTS; ++list) {
        for (i32 i = 0; i < g_mirrorBarredHeroes[list].count; ++i)
            Take(g_mirrorBarredHeroes[list].heroes[i]);
    }
}

// The heroes of a town, eight of each class.
const i32 HEROES_OF_TOWN = 16;

// The sixteen heroes of each town, without the barred ones and Lord Haart.
TMirrorPrisoners::TMirrorPrisoners()
{
    for (i32 hero = 0; hero < kNumTownTypes * HEROES_OF_TOWN; ++hero)
        m_pool.Offer(THeroID(hero));
    m_pool.BarHeroes();
    m_pool.Take(eHeroLordHaart);
    memset(m_playerTowns, 0, sizeof(m_playerTowns));
    for (i32 twin = 0; twin < kNumHeroes; ++twin)
        m_twins[twin] = eHeroNone;
}

void TMirrorPrisoners::AddPlayerTown(TTownType town)
{
    if (town >= 0 && town < kNumTownTypes)
        ++m_playerTowns[town];
}

THeroID TMirrorPrisoners::Draw()
{
    const THeroID hero = Draw(kNumHeroClasses);
    if (hero != eHeroNone)
        m_twins[hero] = Draw(akHeroTraits[hero].m_class);
    return hero;
}

THeroID TMirrorPrisoners::TwinOf(THeroID hero) const
{
    return hero == eHeroNone ? eHeroNone : m_twins[hero];
}

// The class is kNumHeroClasses for any. The hero is then out of the pool
// for good: a prison the generator drops gives neither back.
THeroID TMirrorPrisoners::Draw(i32 heroClass)
{
    const i32 kept = heroClass == kNumHeroClasses ? HEROES_KEPT : HEROES_KEPT_FROM_TWIN;
    i32 hero;
    std::vector<THeroID> candidates;
    for (hero = 0; hero < kNumHeroes; ++hero) {
        const i32 itsClass = akHeroTraits[hero].m_class;
        if ((heroClass == kNumHeroClasses || itsClass == heroClass) && m_pool.IsFree(hero)
                && kept + m_playerTowns[akHeroClassTraits[itsClass].m_townType]
                    < m_pool.CountOf(itsClass))
            candidates.push_back(THeroID(hero));
    }
    if (candidates.empty())
        return eHeroNone;
    const THeroID drawn = candidates[platform::msvcRand() % candidates.size()];
    m_pool.Take(drawn);
    return drawn;
}
