// Campaign files, scenario bonuses and progress between maps.
#include "era.h"
#include "era_none.h"
#include "era_maps.h"
#include "era_machines.h"
#include "era_fate.h"
#include "era_emissary.h"

#include <fstream>
#include <set>
#include "text.h"

#include <algorithm>
#include <sstream>
#include <string.h>

#include "includes.h"
#include "soundmgr.h"
#include "bitset_iterator.h"
#include "terrain.h"
#include "hero.h"
#include "abstractfile.h"

namespace {
// Let the campaign reader treat a stream buffer as a file.
class TStreamBufFile : public TAbstractFile {
public:
    TStreamBufFile(std::streambuf* newBuffer, bool exact = false)
        : m_buffer(newBuffer), m_exact(exact) {}
    virtual u32 read(void* data, u32 size);
    virtual u32 write(const void* data, u32 size);

    std::streambuf* m_buffer;
    bool m_exact;
};
} // namespace

#include "customcampaign.h"

#include "artifact.h"
#include "map_io.h"
#include "castle.h"
#include "gzinflatebuf.h"
#include "bitmap16.h"
#include "campaignmap.h"
#include "campaignmovie.h"
#include "campaignmusic.h"
#include "campaignwindow.h"
#include "creaturetype.h"
#include "difficulty.h"
#include "era_creatures.h"
#include "font.h"
#include "game.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "mirroredmap.h"
#include "misc.h"
#include "original_sort.h"
#include "prefs.h"
#include "resourcemanager.h"
#include "lodfile.h"
#include "sample.h"
#include "smackmgr.h"
#include "sskilltraits.h"
#include "text_compare.h"
#include "textresource.h"
#include "town.h"
#include "winmgr.h"
#include "Platform/File.h"
#include "Platform/Folder.h"
#include "Platform/Sound.h"
#include "canvas.h"

// The event building index is remapped before this lookup.
const char* g_campaignBuildingIconNames[kNumTownTypes][MAX_BUILDING_TYPE] = {
    {
    "BoCsMag1.pcx", "BoCsMag2.pcx", "BoCsMag3.pcx", "BoCsMag4.pcx", "BoCsMag5.pcx", "BoCsTav1.pcx", "BoCsDock.pcx", "BoCsCas1.pcx",
    "BoCsCas2.pcx", "BoCsCas3.pcx", "BoCsHal1.pcx", "BoCsHal2.pcx", "BoCsHal3.pcx", "BoCsHal4.pcx", "BoCsMrk1.pcx", "BoCsMrk2.pcx",
    "BoCsBlak.pcx", "BoCsLite.pcx", "BoCsGr1H.pcx", "BoCsGr2H.pcx", "", "BoCsCv2S.pcx", "BoCsTav2.pcx", "",
    // Retail bug: both Archers' Towers show the Marketplace and the Resource
    // Silo. The upgraded Barracks look like the plain ones. The game's files
    // hold the right pictures, "BoCsCrs1.pcx", "BoCsCrs2.pcx" and
    // "BoCsSwd2.pcx", but nothing uses them.
    "", "", "BoCsHoly.pcx", "", "", "", "BoCsPik1.pcx", "BoCsMrk1.pcx",
    "BoCsGr1.pcx", "BoCsSwd1.pcx", "BoCsMon1.pcx", "BoCsCv1.pcx", "BoCsAng1.pcx", "BoCsPik2.pcx", "BoCsMrk2.pcx", "BoCsGr2.pcx",
    "BoCsSwd1.pcx", "BoCsMon2.pcx", "BoCsCv2.pcx", "BoCsAng2.pcx"
},
    {
    "BoRMag1.pcx", "BoRMag2.pcx", "BoRMag3.pcx", "BoRMag4.pcx", "BoRMag5.pcx", "BoRTav.pcx", "", "BoRCas1.pcx",
    "BoRCas2.pcx", "BoRCas3.pcx", "BoRHal1.pcx", "BoRHal2.pcx", "BoRHal3.pcx", "BoRHal4.pcx", "BoRMrk1.pcx", "BoRMrk2.pcx",
    // Retail bug: the Treasury, second to last here, has no picture.
    "BoRAid.pcx", "BoRGar1.pcx", "BoRDwf1h.pcx", "BoRDwf2h.pcx", "", "BoRGar2.pcx", "", "",
    "BoRTre1h.pcx", "BoRTre2h.pcx", "BoRHoly.pcx", "", "", "", "BoRCen1.pcx", "BoRDwf1.pcx",
    "BoRElf1.pcx", "BoRPeg1.pcx", "BoRTre1.pcx", "BoRUni1.pcx", "BoRDra1.pcx", "BoRCen2.pcx", "BoRDwf2.pcx", "BoRElf2.pcx",
    "BoRPeg2.pcx", "BoRTre2.pcx", "BoRUni2.pcx", "BoRDra2.pcx"
},
    {
    // Retail bug: the forts, the halls, the Lookout Tower and the Skyship
    // show a placeholder. Their files are called "BoTCast1.pcx",
    // "BoTHall1.pcx", "BoTCastW.pcx" and "BoTGrail.pcx". ERA mends the
    // Lookout Tower, see get_bonus_image_name.
    "BoTGld1.pcx", "BoTGld2.pcx", "BoTGld3.pcx", "BoTGld4.pcx", "BoTGld5.pcx", "BoTTav.pcx", "", "BoTCas1.pcx",
    "BoTCas2.pcx", "BoTCas3.pcx", "BoTHal1.pcx", "BoTHal2.pcx", "BoTHal3.pcx", "BoTHal4.pcx", "BoTMark.pcx", "BoTMarkS.pcx",
    "BoTBlack.pcx", "BoTMarkA.pcx", "BoTGa1H.pcx", "BoTGa2h.pcx", "", "BoTCasW.pcx", "BoTGldL.pcx", "BoTGldW.pcx",
    "", "", "BoTHoly.pcx", "", "", "", "BoTGrem1.pcx", "BoTGar1.pcx",
    "BoTGolm1.pcx", "BoTMag1.pcx", "BoTGen1.pcx", "BoTNaga1.pcx", "BoTTit1.pcx", "BoTGrem2.pcx", "BoTGar2.pcx", "BoTGolm2.pcx",
    "BoTMag2.pcx", "BoTGen2.pcx", "BoTNaga2.pcx", "BoTTit2.pcx"
},
    {
    "BoIMag1.pcx", "BoIMag2.pcx", "BoIMag3.pcx", "BoIMag4.pcx", "BoIMag5.pcx", "BoITav.pcx", "", "BoICas1.pcx",
    "BoICas2.pcx", "BoICas3.pcx", "BoIHal1.pcx", "BoIHal2.pcx", "BoIHal3.pcx", "BoIHal4.pcx", "BoIMrk1.pcx", "BoIMrk2.pcx",
    "BoIBlak.pcx", "", "BoIImpH.pcx", "BoIImp2H.pcx", "", "BoICasB.pcx", "BoICasG.pcx", "BoIMagO.pcx",
    "BoIHndH.pcx", "BoIHnd2H.pcx", "BoIHoly.pcx", "", "", "", "BoIImp1.pcx", "BoIGog1.pcx",
    "BoIHnd1.pcx", "BoIDmn1.pcx", "BoIPit1.pcx", "BoIEfr1.pcx", "BoIDvl1.pcx", "BoIImp2.pcx", "BoIGog2.pcx", "BoIHnd2.pcx",
    "BoIDmn2.pcx", "BoIPit2.pcx", "BoIEfr2.pcx", "BoIDvl2.pcx"
},
    {
    "BoNmage1.pcx", "BoNmage2.pcx", "BoNmage3.pcx", "BoNmage4.pcx", "BoNmage5.pcx", "BoNtav.pcx", "BoNship.pcx", "BoNcast1.pcx",
    "BoNcast2.pcx", "BoNcast3.pcx", "BoNhall1.pcx", "BoNhall2.pcx", "BoNhall3.pcx", "BoNhall4.pcx", "BoNmark1.pcx", "BoNmark2.pcx",
    "BoNsmith.pcx", "BoNshrod.pcx", "BoNskelH.pcx", "BoNskelH.pcx", "", "BoNnecro.pcx", "BoNskelT.pcx", "",
    "", "", "BoNholyG.pcx", "", "", "", "BoNskel1.pcx", "BoNzomb1.pcx",
    "BoNwigh1.pcx", "BoNvamp1.pcx", "BoNlich1.pcx", "BoNbkni1.pcx", "BoNbone1.pcx", "BoNskel2.pcx", "BoNzomb2.pcx", "BoNwigh2.pcx",
    "BoNvamp2.pcx", "BoNlich2.pcx", "BoNbkni2.pcx", "BoNbone2.pcx"
},
    {
    "BoDmage1.pcx", "BoDmage2.pcx", "BoDmage3.pcx", "BoDmage4.pcx", "BoDmage5.pcx", "BoDtav.pcx", "", "BoDcas1.pcx",
    "BoDcas2.pcx", "BoDcas3.pcx", "BoDhall1.pcx", "BoDhall2.pcx", "BoDhall3.pcx", "BoDhall4.pcx", "BoDmark1.pcx", "BoDmark2.pcx",
    "BoDsmith.pcx", "BoDmarkA.pcx", "BoDtrogH.pcx", "BoDtrogH.pcx", "", "BoDvort.pcx", "BoDport.pcx", "BoDacad.pcx",
    "", "", "BoDholy.pcx", "", "", "", "BoDtrog1.pcx", "BoDharp1.pcx",
    "BoDbeh1.pcx", "BoDmedu1.pcx", "BoDmino1.pcx", "BoDmant1.pcx", "BoDdrag1.pcx", "BoDtrog2.pcx", "BoDharp2.pcx", "BoDbeh2.pcx",
    "BoDmedu2.pcx", "BoDmino2.pcx", "BoDmant2.pcx", "BoDdrag2.pcx"
},
    {
    "BoSmage1.pcx", "BoSmage2.pcx", "BoSmage3.pcx", "BoSmage4.pcx", "BoSmage5.pcx", "BoStav1.pcx", "", "BoScas1.pcx",
    "BoScas2.pcx", "BoScas3.pcx", "BoShall1.pcx", "BoShall2.pcx", "BoShall3.pcx", "BoShall4.pcx", "BoSmrk1.pcx", "BoSmrk2.pcx",
    "BoSblak1.pcx", "BoSescap.pcx", "BoSgob1h.pcx", "BoSgob2h.pcx", "", "BoSmrk1c.pcx", "BoSblak2.pcx", "BoSvahal.pcx",
    "", "", "BoSholy.pcx", "", "", "", "BoSgob1.pcx", "BoSwolf1.pcx",
    "BoSorc1.pcx", "BoSogre1.pcx", "BoSroc1.pcx", "BoScyc1.pcx", "BoSbeh1.pcx", "BoSgob2.pcx", "BoSwolf2.pcx", "BoSorc2.pcx",
    "BoSogre2.pcx", "BoSroc2.pcx", "BoScyc2.pcx", "BoSbeh2.pcx"
},
    {
    "BoFmage1.pcx", "BoFmage2.pcx", "BoFmage3.pcx", "BoFmage4.pcx", "BoFmage5.pcx", "BoFtav.pcx", "BoFship.pcx", "BoFcast1.pcx",
    "BoFcast2.pcx", "BoFcast3.pcx", "BoFhall1.pcx", "BoFhall2.pcx", "BoFhall3.pcx", "BoFhall4.pcx", "BoFmark1.pcx", "BoFmark2.pcx",
    "BoFapoth.pcx", "BoFcage.pcx", "BoFgno1h.pcx", "BoFgno2h.pcx", "", "BoFcastD.pcx", "BoFcastA.pcx", "",
    "", "", "BoFgrail.pcx", "", "", "", "BoFgnol1.pcx", "BoFlizr1.pcx",
    "BoFfly1.pcx", "BoFbas1.pcx", "BoFgorg1.pcx", "BoFwyvr1.pcx", "BoFhydr1.pcx", "BoFgnol2.pcx", "BoFlizr2.pcx", "BoFfly2.pcx",
    "BoFbas2.pcx", "BoFgorg2.pcx", "BoFwyvr2.pcx", "BoFhydr2.pcx"
},
    {
    "BoEgld1.pcx", "BoEgld2.pcx", "BoEgld3.pcx", "BoEgld4.pcx", "BoEgld5.pcx", "BoEtav.pcx", "BoEship.pcx", "BoEcast1.pcx",
    // Retail bug: the Marketplace and the Garden of Life show a placeholder.
    // Their files are called "BoEmark.pcx", "BoEhrd1.pcx" and "BoEhrd2.pcx".
    "BoEcast2.pcx", "BoEcast3.pcx", "BoEhall1.pcx", "BoEhall2.pcx", "BoEhall3.pcx", "BoEhall4.pcx", "BoEmark1.pcx", "BoEmarkS.pcx",
    "BoEblack.pcx", "BoEmarkA.pcx", "BoDhrd1.pcx", "BoDhrd2.pcx", "", "BoEuniv.pcx", "", "",
    "", "", "BoEgrail.pcx", "", "", "", "BoEdn_0.pcx", "BoEdn_1.pcx",
    "BoEdn_2.pcx", "BoEdn_3.pcx", "BoEdn_4.pcx", "BoEdn_5.pcx", "BoEdn_6.pcx", "BoEup_0.pcx", "BoEup_1.pcx", "BoEup_2.pcx",
    "BoEup_3.pcx", "BoEup_4.pcx", "BoEup_5.pcx", "BoEup_6.pcx"
}
};

// A campaign movie number selects both a SmackOptions row and a
// narration file. The video IDs are not sequential.
const i32 g_campaignVideoIds[CAMPAIGN_MOVIE_COUNT] = { 38, 39, 40, 45, 46, 47, 41, 42, 43, 48, 49, 50, 51, 55, 62, 56, 57, 58, 52, 53, 54, 59, 60, 61, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 102, 103, 104, 105, 106, 107, 113, 114, 115, 116, 117, 97, 98, 99, 100, 101, 108, 109, 110, 111, 112, 118, 119, 120, 121, 122, 136, 137, 138, 139, 140, 123, 124, 125, 126, 127, 128, 129, 130, 131, 132, 133, 134, 135 };
const char* const CampaignVoice[CAMPAIGN_MOVIE_COUNT] = { "g1a", "g1b", "g1c", "e1a", "e1b", "e1c", "n1a", "n1b", "n1c_d", "g2a", "g2b", "g2c", "g2d", "e2a", "e2Ae", "e2b", "e2c", "e2d", "g3a", "g3b", "g3c", "s1a", "s1b", "s1c", "ABvoAB1", "ABvoAB2", "ABvoAB3", "ABvoAB4", "ABvoAB5", "ABvoAB6", "ABvoAB7", "ABvoAB8", "ABvoAB9", "ABvoDB1", "ABvoDB2", "ABvoDB3", "ABvoDB4", "ABvoDB5", "ABvoDS1", "ABvoDS2", "ABvoDS3", "ABvoDS4", "ABvoDS5", "ABvoFL1", "ABvoFL2", "ABvoFL3", "ABvoFL4", "ABvoFL5", "ABvoFW1", "ABvoFW2", "ABvoFW3", "ABvoFW4", "ABvoFW5", "ABvoPF1", "ABvoPF2", "ABvoPF3", "ABvoPF4", "H3x2BBa", "H3x2BBb", "H3x2BBc", "H3x2BBd", "H3x2BBe", "H3x2BBf", "H3x2ELa", "H3x2ELb", "H3x2ELc", "H3x2ELd", "H3x2ELe", "H3x2HSa", "H3x2HSb", "H3x2HSc", "H3x2HSd", "H3x2HSe", "H3x2NBa", "H3x2NBb", "H3x2NBc", "H3x2NBd", "H3x2NBe", "H3x2RNa", "H3x2RNb", "H3x2RNc", "H3x2RNd", "H3x2RNe", "H3x2SPa", "H3x2SPb", "H3x2SPc", "H3x2SPd", "H3x2SPe", "H3x2UAa", "H3x2UAb", "H3x2UAc", "H3x2UAd", "H3x2UAe", "H3x2UAf", "H3x2UAg", "H3x2UAh", "H3x2UAi", "H3x2UAj", "H3x2UAk", "H3x2UAl", "H3x2UAm" };

// Pool indices for the seven original campaigns in old saves.
static const i32 g_legacyCampaignScenarioIndices[CAMPAIGN_AB][4] = {
    {0, 0, 0, 0},
    {0, 0, 0, 0},
    {0, 1, 0, 0},
    {0, 0, 0, 0},
    {0, 1, 0, 0},
    {0, 0, 0, 0},
    {0, 0, 0, 0}
};

// Copying primary skills temporarily swaps the slots before the catapult.
static const i32 g_crossoverPrimaryArtifactSlots = eArtifactSlotWarMachine4;
static const i32 g_mutareCrossoverSkillBonus = 4;
static const i32 g_xeronCrossoverPatrolRadius = 10;

// Movie 17 and every movie from 24 onward except 69 begin 100 pixels lower.
// Only movie 100 plays without looping.
static const i32 g_campaignVideoLowered = 0x11;
static const i32 g_campaignVideoFirstLowered = 0x18;
static const i32 g_campaignVideoRaised = 0x45;
static const i32 g_campaignVideoLoweredY = 100;
static const i32 g_campaignVideoNoLoop = 100;
// The subtitle strip's scroll margin and colour.
static const i32 g_campaignSubtitleScrollMargin = 0x4d;
static const i32 g_campaignSubtitleColor = 0x11f;
static const i32 g_campaignLingerMs = 3000;
static const i32 g_campaignVideoLingerMs = 5000;

namespace {
u32 TStreamBufFile::read(void* data, u32 size)
{
    const u32 count = m_buffer->sgetn(static_cast<char*>(data), size);
    if (m_exact && count != size)
        throw TGzInflateBuf::TDataError();
    return count;
}

u32 TStreamBufFile::write(const void* data, u32 size)
{
    return m_buffer->sputn(static_cast<const char*>(data), size);
}

i32 hero_power(const hero& this_hero)
{
    i32 pri_skill = this_hero.get_primary_skill_total();
    i32 sec_skill = 0;
    for (i32 skill = 0; skill < kNumSecSkills; ++skill)
        sec_skill += this_hero.SSLevel[skill];
    return pri_skill + sec_skill;
}

class f_compare_heroes {
public:
    bool operator()(const hero& lhs, const hero& rhs);
};

// Rank by power, then experience, then hero ID, highest first.
bool f_compare_heroes::operator()(const hero& lhs, const hero& rhs)
{
    i32 leftValue = hero_power(lhs);
    i32 rightValue = hero_power(rhs);
    if (leftValue != rightValue)
        return leftValue > rightValue;
    leftValue += lhs.experience;
    rightValue += rhs.experience;
    if (leftValue != rightValue)
        return leftValue > rightValue;
    return lhs.id > rhs.id;
}
}  // namespace

t_start_bonus::~t_start_bonus()
{
}

// The strongest-hero choice keeps the first hero in a tie. The
// generated-hero choice uses the first entry in the player's list.
static hero* getCampaignBonusHero(i32 heroSelector, i32 whichPlayer)
{
    hero* result = NULL;
    playerData* player = &gpGame->player[whichPlayer];
    switch (heroSelector) {
    case kMostPowerfulHero: {
        for (i32 heroIndex = 0; heroIndex < player->numHeroes; ++heroIndex) {
            hero* candidate = gpGame->GetHero(player->heroes[heroIndex]);
            if (!result || hero_power(*result) < hero_power(*candidate))
                result = candidate;
        }
        return result;
    }
    case kGeneratedHero:
        if (player->numHeroes == 0)
            return NULL;
        return gpGame->GetHero(player->heroes[0]);
    case eHeroNone:
        return NULL;
    }
    result = gpGame->GetHero(THeroID(heroSelector));
    if (result->playerOwner != whichPlayer)
        return NULL;
    return result;
}

void t_start_bonus::update(TTownType)
{
}

// A fixed ID or one of the three selectors (strongest, generated,
// nobody). A different number would be used as a hero pool index.
static i32 readBonusHero(TAbstractFile* file, bool checkFile)
{
    const i32 id = read_short(file);
    if (checkFile && (id < kMostPowerfulHero || id >= kNumHeroes))
        throw TGzInflateBuf::TDataError();
    return id;
}

void t_start_spell_bonus::read(TAbstractFile* file, bool checkFile)
{
    m_hero = readBonusHero(file, checkFile);
    m_spell = read_uchar(file);
    if (checkFile && m_spell >= kNumSpells)
        throw TGzInflateBuf::TDataError();
}

// Among the starting bonuses, only buildings use bitmap images.
// Spells and the other bonuses select a sprite frame.
bool t_start_spell_bonus::bonus_is_bitmap() const
{
    return false;
}

const char* t_start_spell_bonus::get_bonus_image_name() const
{
    return "SpellBon.def";
}

i32 t_start_spell_bonus::get_bonus_frame() const
{
    return m_spell;
}

void t_start_spell_bonus::give_bonus(i32 whichPlayer)
{
    hero* target = getCampaignBonusHero(m_hero, whichPlayer);
    if (target == NULL)
        return;
    target->AddSpell(m_spell);
}

std::string t_start_spell_bonus::get_right_click_text() const
{
    return format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_ITEM_FORMAT], akSpellTraits[m_spell].m_name);
}

std::string t_start_spell_scroll_bonus::get_right_click_text() const
{
    return format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_SCROLL_FORMAT], akSpellTraits[m_spell].m_name);
}

void t_start_spell_scroll_bonus::give_bonus(i32 whichPlayer)
{
    hero* target = getCampaignBonusHero(m_hero, whichPlayer);
    if (target == NULL)
        return;
    // The campaign stores the spell ID for the scroll in one unsigned byte.
    type_artifact scroll(static_cast<SpellID>(m_spell));
    target->GiveArtifact(scroll, false, false);
}

// Two Restoration of Erathia scenarios send the bonus straight to
// a town of the creature's faction when the player owns one.
void t_start_creature_bonus::give_bonus(i32 whichPlayer)
{
    playerData* player = &gpGame->player[whichPlayer];
    i32 i;
    t_campaign_state* campaign = &gpGame->sCampaign;
    town* garrison;
    if ((campaign->getCurrentCampaign() == CAMPAIGN_GOOD2 &&
         campaign->get_scenario_id() == GAME_SCENARIO_0) ||
        (campaign->getCurrentCampaign() == CAMPAIGN_GOOD3 &&
         campaign->get_scenario_id() == GAME_SCENARIO_1)) {
        TTownType faction = gpGame->get_creature_alignment(m_creature);
        for (i = 0; i < player->numTowns; ++i) {
            garrison = gpGame->GetTown(player->towns[i]);
            if (garrison->townType == faction) {
                garrison->get_army().Add(m_creature, m_count);
                return;
            }
        }
    }
    hero* target = getCampaignBonusHero(m_hero, whichPlayer);
    if (target == NULL)
        return;
    if (target->heroArmy.Add(m_creature, m_count) != 0)
        return;
    for (i = 0; i < player->numHeroes; ++i) {
        target = gpGame->GetHero(player->heroes[i]);
        if (target->heroArmy.Add(m_creature, m_count) != 0)
            return;
    }
    for (i = 0; i < player->numTowns; ++i) {
        garrison = gpGame->GetTown(player->towns[i]);
        if (garrison->get_army().Add(m_creature, m_count) != 0)
            return;
    }
}

void t_start_creature_bonus::read(TAbstractFile* file, bool checkFile)
{
    m_hero = readBonusHero(file, checkFile);
    const i32 creature = read_short(file);
    if (checkFile && u32(creature) >= kNumCreatureAndSiegeWeaponTypes)
        throw TGzInflateBuf::TDataError();
    m_creature = TCreatureType(creature);
    m_count = read_ushort(file);
}

bool t_start_creature_bonus::bonus_is_bitmap() const
{
    return false;
}

const char* t_start_creature_bonus::get_bonus_image_name() const
{
    return "twcrport.def";
}

i32 t_start_creature_bonus::get_bonus_frame() const
{
    return m_creature + CREATURE_PORTRAIT_FIRST_FRAME;
}

std::string t_start_creature_bonus::get_right_click_text() const
{
    return format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_QUANTITY_FORMAT], m_count,
                         GetArmyName(m_creature, m_count));
}

void t_start_building_bonus::read(TAbstractFile* file, bool checkFile)
{
    m_building = read_uchar(file);
    if (checkFile && m_building >= TOWN_EVENT_BUILDING_SLOTS)
        throw TGzInflateBuf::TDataError();
}

bool t_start_building_bonus::bonus_is_bitmap() const
{
    return true;
}

const char* t_start_building_bonus::get_bonus_image_name() const
{
    // Data/Redirections/Missing/era.json. A scenario does not run yet here.
    if (m_town == eTownTower && m_building == const_watchtower && Era::installed())
        return "BoTCastW.pcx";
    return g_campaignBuildingIconNames[m_town][m_building];
}

void t_start_building_bonus::give_bonus(i32 whichPlayer)
{
    town* target = NULL;
    playerData* player = &gpGame->player[whichPlayer];
    t_campaign_state* campaign = &gpGame->sCampaign;
    CMapHeaderData::TPlayerSlotAttributes* slot =
        &gpGame->sMapHeader.PlayerSlotAttributes[whichPlayer];
    if (player->numTowns == 0)
        return;
    if (campaign->getCurrentCampaign() == CAMPAIGN_GOOD2
        && campaign->get_scenario_id() == GAME_SCENARIO_3
        && m_building == MAGE_GUILD_ID) {
        for (i32 townIndex = 0; townIndex < player->numTowns; ++townIndex) {
            target = gpGame->GetTown(player->towns[townIndex]);
            target->BuildBuilding(m_building, false, false);
        }
        return;
    }
    if (slot->m_hasMainTown) {
        i32 townId = gpGame->GetTownId(slot->CastleLoc.x, slot->CastleLoc.y,
                                       slot->CastleLoc.z);
        if (townId >= 0)
            target = gpGame->GetTown(townId);
    }
    if (target == NULL)
        target = gpGame->GetTown(player->towns[0]);
    if (m_building >= DWELLING_0_UPG_ID)
        target->BuildBuilding(m_building - kNumCreatureTypesPerTown, false, false);
    target->BuildBuilding(m_building, false, false);
}

i32 t_start_building_bonus::get_bonus_frame() const
{
    return 0;
}

std::string t_start_building_bonus::get_right_click_text() const
{
    return format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_ITEM_FORMAT],
                         GetBuildingName(m_town, m_building));
}

void t_start_building_bonus::update(TTownType town)
{
    // A valid event slot may have no building in this faction. The table
    // uses MAX_BUILDING_TYPE for these gaps, past the last icon and name.
    if ((u32(town) >= kNumTownTypes || u32(m_building) >= TOWN_EVENT_BUILDING_SLOTS) &&
        Era::installed())
        throw TGzInflateBuf::TDataError();
    m_town = town;
    m_building = g_eventBuildingIds[m_town][m_building];
    if (u32(m_building) >= MAX_BUILDING_TYPE && Era::installed())
        throw TGzInflateBuf::TDataError();
}

bool t_start_artifact_bonus::bonus_is_bitmap() const
{
    return false;
}

const char* t_start_artifact_bonus::get_bonus_image_name() const
{
    return "ArtifBon.def";
}

i32 t_start_artifact_bonus::get_bonus_frame() const
{
    return m_artifact;
}

std::string t_start_artifact_bonus::get_right_click_text() const
{
    return format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_ITEM_FORMAT],
                         akArtifactTraits[m_artifact].m_name);
}

void t_start_artifact_bonus::give_bonus(i32 whichPlayer)
{
    hero* target = getCampaignBonusHero(m_hero, whichPlayer);
    if (target == NULL)
        return;
    TArtifact id = static_cast<TArtifact>(m_artifact);
    type_artifact granted(id);
    target->GiveArtifact(granted, false, false);
}

void t_start_artifact_bonus::read(TAbstractFile* file, bool checkFile)
{
    m_hero = readBonusHero(file, checkFile);
    m_artifact = read_short(file);
    if (checkFile && u32(m_artifact) >= kNumArtifactTypes)
        throw TGzInflateBuf::TDataError();
}

bool t_start_primary_skill_bonus::bonus_is_bitmap() const
{
    return false;
}

const char* t_start_primary_skill_bonus::get_bonus_image_name() const
{
    return "PSkilBon.def";
}

// Keep the first largest positive bonus. Use frame zero if there is none.
i32 t_start_primary_skill_bonus::get_bonus_frame() const
{
    i32 skill;
    i32 best = 0;
    i32 bestValue = 0;
    for (skill = 0; skill < kNumPrimarySkills; ++skill) {
        if (m_skills[skill] > bestValue) {
            bestValue = m_skills[skill];
            best = skill;
        }
    }
    return best;
}

std::string t_start_primary_skill_bonus::get_right_click_text() const
{
    std::string list;
    i32 stat;
    i32 remaining = 0;
    for (stat = 0; stat < kNumPrimarySkills; ++stat)
        if (m_skills[stat] > 0)
            ++remaining;
    for (stat = 0; stat < kNumPrimarySkills; ++stat) {
        if (m_skills[stat] > 0) {
            list += format_string(
                "+%d %s",
                m_skills[stat], gStatNames[stat]);
            --remaining;
            if (remaining == 1)
                list += (*GameText)[GENERAL_TEXT_LIST_AND];
            else if (remaining > 0)
                list += ", ";
        }
    }
    list = format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_ITEM_FORMAT], list.c_str());
    return list;
}

// Add each delta to the hero's clamped skill value.
void t_start_primary_skill_bonus::give_bonus(i32 whichPlayer)
{
    hero* target = getCampaignBonusHero(m_hero, whichPlayer);
    if (target == NULL)
        return;
    for (i32 stat = 0; stat < kNumPrimarySkills; ++stat)
        target->SetPrimarySkill(stat, target->GetPrimarySkill(stat) + m_skills[stat]);
}

void t_start_primary_skill_bonus::read(TAbstractFile* file, bool checkFile)
{
    m_hero = readBonusHero(file, checkFile);
    file->read(m_skills, sizeof(m_skills));
}

bool t_start_secondary_skill_bonus::bonus_is_bitmap() const
{
    return false;
}

const char* t_start_secondary_skill_bonus::get_bonus_image_name() const
{
    return "SSkilBon.def";
}

// SSkilBon.def starts with Basic Pathfinding at frame zero.
i32 t_start_secondary_skill_bonus::get_bonus_frame() const
{
    return m_skill * kNumMasteries + m_level - 1;
}

std::string t_start_secondary_skill_bonus::get_right_click_text() const
{
    return format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_SKILL_FORMAT],
                         gSecondarySkillLevels[m_level - 1],
                         akSSkillTraits[m_skill].m_name);
}

// GiveSS claims a slot only when learning a new skill. A higher
// existing level is kept.
void t_start_secondary_skill_bonus::give_bonus(i32 whichPlayer)
{
    hero* target = getCampaignBonusHero(m_hero, whichPlayer);
    if (target == NULL)
        return;
    if (target->SSLevel[m_skill] > m_level)
        return;
    if (target->SSLevel[m_skill] == eMasteryNone)
        target->GiveSS(m_skill, m_level);
    else
        target->SSLevel[m_skill] = m_level;
}

void t_start_secondary_skill_bonus::read(TAbstractFile* file, bool checkFile)
{
    m_hero = readBonusHero(file, checkFile);
    m_skill = read_uchar(file);
    m_level = read_uchar(file);
    if (checkFile && (m_skill >= kNumSecSkills || m_level < eMasteryBasic || m_level > kNumMasteries))
        throw TGzInflateBuf::TDataError();
}

bool t_start_resource_bonus::bonus_is_bitmap() const
{
    return false;
}

const char* t_start_resource_bonus::get_bonus_image_name() const
{
    return "BoRes.def";
}

i32 t_start_resource_bonus::get_bonus_frame() const
{
    // BoRes.def has seven individual icons, then two group icons
    // for wood and ore (7) and the four rare resources (8).
    if (m_resource >= 0)
        return m_resource;
    if (m_resource == kWoodAndOre)
        return 7;
    return 8;
}

// The two groups have their own labels. Unknown selections pass a
// null name through to format_string.
std::string t_start_resource_bonus::get_right_click_text() const
{
    const char* name = NULL;
    switch (m_resource) {
    case WOOD:
    case MERCURY:
    case ORE:
    case SULFUR:
    case CRYSTAL:
    case GEMS:
    case GOLD:
        name = gResourceNames[m_resource];
        break;
    case kWoodAndOre:
        name = (*GameText)[GENERAL_TEXT_CAMPAIGN_WOOD_AND_ORE];
        break;
    case kRareResources:
        name = (*GameText)[GENERAL_TEXT_CAMPAIGN_RARE_RESOURCES];
        break;
    case const_no_resource:
        break;
    }
    return format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_QUANTITY_FORMAT], m_amount, name);
}

void t_start_resource_bonus::give_bonus(i32 whichPlayer)
{
    playerData* player = &gpGame->player[whichPlayer];
    switch (m_resource) {
    case WOOD:
    case MERCURY:
    case ORE:
    case SULFUR:
    case CRYSTAL:
    case GEMS:
    case GOLD:
        player->resources[m_resource] += m_amount;
        break;
    case kWoodAndOre:
        player->resources[WOOD] += m_amount;
        player->resources[ORE] += m_amount;
        break;
    case kRareResources:
        player->resources[MERCURY] += m_amount;
        player->resources[SULFUR] += m_amount;
        player->resources[CRYSTAL] += m_amount;
        player->resources[GEMS] += m_amount;
        break;
    case const_no_resource:
        break;
    }
}

void t_start_resource_bonus::read(TAbstractFile* file, bool checkFile)
{
    m_resource = read_char(file);
    if (checkFile && (m_resource < kWoodAndOre || m_resource >= NUM_RESOURCES))
        throw TGzInflateBuf::TDataError();
    m_amount = read_long(file);
}

t_scenario_start_options::~t_scenario_start_options()
{
}

// Bonus and starting-hero choices use the latest pool when the map
// can carry something over. A crossover choice names its own pool.
i32 t_scenario_start_options::get_hero_pool_id(
    const t_scenario& scenario, i32 which) const
{
    if (scenario.has_carryover(get_start_position(which)))
        return gpGame->sCampaign.get_last_hero_pool_id();
    return -1;
}

// Only available scenarios reserve heroes. A list without a choice
// still checks the implicit player using the -1 sentinel.
bool t_scenario_start_options::uses_hero_pool(
    const t_scenario& scenario, i32 value) const
{
    if (!scenario.available())
        return false;

    i32 count = get_bonus_count();
    if (count == 0) {
        if (get_hero_pool_id(scenario, -1) == value)
            return true;
    } else {
        for (i32 choice = 0; choice < count; ++choice)
            if (get_hero_pool_id(scenario, choice) == value)
                return true;
    }
    return false;
}

// Only t_start_hero_options overrides the default.
THeroID t_scenario_start_options::get_start_hero(i32 which) const
{
    return eHeroNone;
}

t_bonus_options::~t_bonus_options()
{
    for (u32 i = 0; i < m_bonuses.size(); ++i)
        delete m_bonuses[i];
}

i32 t_bonus_options::get_bonus_count() const
{
    return m_bonuses.size();
}

i32 t_bonus_options::get_start_position(i32 which) const
{
    return m_player;
}

void t_bonus_options::read(TAbstractFile* file, bool checkFile)
{
    i32 count;
    m_player = read_uchar(file);
    count = read_uchar(file);
    if (checkFile && count > kMaxStartingChoices)
        throw TGzInflateBuf::TDataError();
    while (count--) {
        t_start_bonus* bonus;
        switch (read_uchar(file)) {
        case eBonusSpell:
            bonus = new t_start_spell_bonus;
            break;
        case eBonusCreature:
            bonus = new t_start_creature_bonus;
            break;
        case eBonusBuilding:
            bonus = new t_start_building_bonus;
            break;
        case eBonusArtifact:
            bonus = new t_start_artifact_bonus;
            break;
        case eBonusSpellScroll:
            bonus = new t_start_spell_scroll_bonus;
            break;
        case eBonusPrimarySkill:
            bonus = new t_start_primary_skill_bonus;
            break;
        case eBonusSecondarySkill:
            bonus = new t_start_secondary_skill_bonus;
            break;
        case eBonusResource:
            bonus = new t_start_resource_bonus;
            break;
        default:
            // The payload size depends on the type. No reader can
            // skip an unknown bonus and locate the next field.
            throw TGzInflateBuf::TDataError();
        }
        m_bonuses.push_back(bonus);
        bonus->read(file, checkFile);
    }
}

void t_bonus_options::setup_map(t_scenario& scenario)
{
    t_campaign_state* campaign = &gpGame->sCampaign;
    if (campaign->get_bonus_choice() < m_bonuses.size())
        m_bonuses[campaign->get_bonus_choice()]->give_bonus(m_player);
}

void t_bonus_options::update(NewSMapHeader& header)
{
    for (u32 i = 0; i < m_bonuses.size(); ++i)
        m_bonuses[i]->update(header.PlayerSlotAttributes[m_player].m_mainTownType);
}

i32 t_bonus_options::get_bonus_frame(i32 which) const
{
    return m_bonuses[which]->get_bonus_frame();
}

bool t_bonus_options::bonus_is_bitmap(i32 which) const
{
    return m_bonuses[which]->bonus_is_bitmap();
}

const char* t_bonus_options::get_bonus_image_name(const t_campaign_state& campaign,
                                                 i32 which) const
{
    return m_bonuses[which]->get_bonus_image_name();
}

std::string t_bonus_options::get_right_click_text(t_campaign_header& campaign,
                                                 i32 which) const
{
    return m_bonuses[which]->get_right_click_text();
}

const hero* t_crossover_options::get_first_carryover_hero(
    const t_campaign_state& campaign, i32 which) const
{
    i32 scenario = m_choices[which].m_scenario;
    i32 slot = campaign.get_scenario(scenario).m_index;
    if (slot < 0 && Era::installed())
        return NULL;
    const std::vector<hero>& pool = campaign.get_hero_pool(slot);
    if (!pool.size())
        return NULL;
    return &pool[0];
}

bool t_crossover_options::bonus_is_bitmap(i32 which) const
{
    return true;
}

i32 t_crossover_options::get_bonus_count() const
{
    return m_choices.size();
}

const char* t_crossover_options::get_bonus_image_name(const t_campaign_state& campaign,
                                                     i32 which) const
{
    const hero* first = get_first_carryover_hero(campaign, which);
    if (first == NULL)
        return "hpl000kn.pcx";
    return akHeroTraits[first->portrait].m_large_portrait_name;
}

i32 t_crossover_options::get_bonus_frame(i32 which) const
{
    return 0;
}

// Show the last completed map to supply this pool. It can differ
// from the one named by the choice.
std::string t_crossover_options::get_right_click_text(t_campaign_header& campaign,
                                                     i32 which) const
{
    t_campaign_state* currentCampaign = &gpGame->sCampaign;
    i32 scenario = m_choices[which].m_scenario;
    i32 slot = currentCampaign->get_scenario(scenario).m_index;
    scenario = currentCampaign->get_pool_scenario(slot);
    // A replacement campaign can refer to an unplayed map even when
    // it has the same number of regions as the original.
    if ((slot < 0 || scenario < 0) && Era::installed())
        return "";

    NewSMapHeader mapHeader;
    campaign.get_map_header(scenario, mapHeader);
    return format_string(
        (*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_MAP_HEROES_FORMAT],
        mapHeader.Name.shown(MAP_TEXT_NAME, campaign.get_map(scenario)));
}

// A negative selection uses the first player's slot.
i32 t_crossover_options::get_start_position(i32 which) const
{
    if (which < 0)
        which = 0;
    return m_choices[which].m_player;
}

void t_crossover_options::read(TAbstractFile* file, bool checkFile)
{
    i32 count;
    count = read_uchar(file);
    if (checkFile && (!count || count > kMaxStartingChoices))
        throw TGzInflateBuf::TDataError();
    while (count--) {
        t_crossover_option choice;
        choice.m_player = read_uchar(file);
        choice.m_scenario = read_uchar(file);
        m_choices.push_back(choice);
    }
}

void t_crossover_options::update(NewSMapHeader& header)
{
}

void t_crossover_options::setup_map(t_scenario& scenario)
{
}

i32 t_crossover_options::get_hero_pool_id(
    const t_scenario& scenario, i32 which) const
{
    i32 index = m_choices[which].m_scenario;
    return gpGame->sCampaign.get_scenario(index).m_index;
}

bool t_crossover_options::uses_hero_pool(
    const t_scenario& scenario, i32 value) const
{
    for (u32 choice = 0; choice < m_choices.size(); ++choice)
        if (get_hero_pool_id(scenario, choice) == value)
            return true;
    return false;
}

bool t_start_hero_options::bonus_is_bitmap(i32 which) const
{
    return true;
}

i32 t_start_hero_options::get_bonus_count() const
{
    return m_choices.size();
}

const char* t_start_hero_options::get_bonus_image_name(const t_campaign_state& campaign,
                                                      i32 which) const
{
    THeroID heroId = m_choices[which].m_hero;
    if (heroId == eHeroNone)
        return "CBONN1A3.pcx";
    return akHeroTraits[m_choices[which].m_hero].m_large_portrait_name;
}

i32 t_start_hero_options::get_bonus_frame(i32 which) const
{
    return 0;
}

std::string t_start_hero_options::get_right_click_text(t_campaign_header& campaign, i32 which) const
{
    THeroID heroId = m_choices[which].m_hero;
    if (heroId == eHeroNone)
        return (*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_RANDOM_HERO];
    return format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_ITEM_FORMAT],
                         akHeroTraits[heroId].m_name);
}

// No bonus is chosen until the player clicks one, and a scenario without
// bonuses asks with -1: both use the first choice, as the crossover list
// does. The original read the entry before the list.
i32 t_start_hero_options::get_start_position(i32 which) const
{
    if (which < 0)
        which = t_campaign_state::BRIEFING_CHOICE_FIRST;
    return m_choices[which].m_player;
}

// Unlike the crossover choices, this list is cleared before loading.
void t_start_hero_options::read(TAbstractFile* file, bool checkFile)
{
    i32 count;
    count = read_char(file);
    if (count < 0 || (checkFile && (!count || count > kMaxStartingChoices)))
        throw TGzInflateBuf::TDataError();
    m_choices.clear();
    while (count--) {
        t_start_hero_option choice;
        choice.m_player = read_char(file);
        choice.m_hero = THeroID(read_short(file));
        m_choices.push_back(choice);
    }
}

// A negative selection uses the first choice, as above.
THeroID t_start_hero_options::get_start_hero(i32 which) const
{
    if (which < 0)
        which = 0;
    return m_choices[which].m_hero;
}

void t_start_hero_options::setup_map(t_scenario& scenario)
{
}

void t_start_hero_options::update(NewSMapHeader& header)
{
}

// A loose chapter may be only partly installed. Grow the string with
// the bytes we can read, so a broken length cannot reserve the heap.
static std::string readCampaignText(TAbstractFile* file, bool checkFile)
{
    if (!checkFile)
        return read_string32(file);

    std::string text;
    u32 left = read_ulong(file);
    while (left) {
        char bytes[512];
        u32 count = left < sizeof(bytes) ? left : sizeof(bytes);
        file->read(bytes, count);
        text.append(bytes, count);
        left -= count;
    }
    return text;
}

void t_campaign_movie::read(TAbstractFile* infile, bool checkFile)
{
    m_video = read_uchar(infile);
    m_audio = read_uchar(infile);
    if (checkFile && (m_video >= CAMPAIGN_MOVIE_COUNT || m_audio >= CAMPAIGN_MUSIC_CUE_COUNT))
        throw TGzInflateBuf::TDataError();
    m_subtitles = readCampaignText(infile, checkFile);
}

t_scenario::t_scenario()
{
    m_prologue = NULL;
    m_epilogue = NULL;
    m_options = NULL;
    memset(m_crossoverHeroCounts, 0, sizeof(m_crossoverHeroCounts));
}

t_scenario::~t_scenario()
{
    if (m_prologue != NULL)
        delete m_prologue;
    if (m_epilogue != NULL)
        delete m_epilogue;
    if (m_options != NULL)
        delete m_options;
}

// If a campaign hero displaces a map hero, transfer the setup to a
// replacement of the same class if possible. Retire the old placement
// even when no replacement is available.
void game::rehomeCampaignHeroSetup(THeroID heroId)
{
    HeroExtra& setup = heroExtraPool[heroId];
    if (setup.location.x < 0)
        return;

    const THeroTraits& traits = akHeroTraits[heroId];
    THeroClass heroClass = traits.m_class;
    THeroID newHeroId = GetNewHeroId(setup.Owner, kNumHeroClasses, true, heroClass);
    if (newHeroId == eHeroNone) {
        setup.location.x = -1;
        return;
    }

    HeroExtra& newSetup = heroExtraPool[newHeroId];
    newSetup = setup;
    newSetup.id = newHeroId;
    setup.location.x = -1;
    heroAllocInfo[newHeroId] = setup.Owner;
    heroAllocInfo[heroId] = hero::HERO_AVAILABILITY_RESERVED;
    if (newSetup.PortraitNumber == heroId)
        newSetup.PortraitNumber = newHeroId;
}

void t_campaign_state::DoPreLoadCustomization() const
{
    u32 poolIndex;
    u32 heroIndex;
    for (poolIndex = carryover_pool.size(); poolIndex--;) {
        const std::vector<hero>& pool = carryover_pool[poolIndex];
        for (heroIndex = pool.size(); heroIndex--;)
            gpGame->heroAllocInfo[pool[heroIndex].id] =
                hero::HERO_AVAILABILITY_RESERVED;
    }

    for (poolIndex = carryover_pool.size(); poolIndex--;) {
        const std::vector<hero>& pool = carryover_pool[poolIndex];
        for (heroIndex = pool.size(); heroIndex--;) {
            gpGame->rehomeCampaignHeroSetup(pool[heroIndex].id);
        }
    }
}

// The campaign mask names the 145 original troops. Expansion units
// have no entry, even when the following artifact bits are set.
void t_scenario::copyCrossoverArmy(const armyGroup& source, armyGroup& destination) const
{
    destination.Initialize();
    for (i32 i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        const i32 type = source.armies[i];
        if (u32(type) < m_crossoverCreatures.size() && m_crossoverCreatures[type])
            destination.Add(TCreatureType(type), source.numTroops[i], Era::NoSlot);
    }
}

// Worn and packed items both follow the campaign selection. Only a
// chapter retaining the complete inventory can carry unlisted items.
void t_scenario::copyCrossoverArtifacts(const hero& source, hero& destination) const
{
    TArtifactSlot slot;
    if (m_retainArtifacts) {
        for (slot = const_first_artifact_slot; slot < kNumArtifactSlots;
             slot = TArtifactSlot(slot + 1)) {
            if (destination.get_artifact(slot).type != eArtifactNone)
                destination.remove_artifact(slot);
        }
    }
    for (slot = const_first_artifact_slot; slot < kNumArtifactSlots;
         slot = TArtifactSlot(slot + 1)) {
        const type_artifact& artifact = source.get_artifact(slot);
        if (artifact.type == eArtifactNone)
            continue;
        if (!m_retainArtifacts) {
            if (u32(artifact.type) >= m_crossoverArtifacts.size() || !m_crossoverArtifacts[artifact.type])
                continue;
            if (destination.get_artifact(slot).type != eArtifactNone)
                destination.remove_artifact(slot);
        }
        destination.equip_artifact(artifact, slot);
    }

    if (m_retainArtifacts) {
        while (destination.get_number_in_backpack(true) > 0) {
            destination.remove_backpack_artifact(
                static_cast<i16>(destination.get_last_backpack_index()));
        }
    }
    for (i32 index = 0; index < HERO_BACKPACK_CAPACITY; ++index) {
        const type_artifact& item = source.get_backpack(index);
        if (item.type == eArtifactNone)
            continue;
        if (m_retainArtifacts ||
            (u32(item.type) < m_crossoverArtifacts.size() && m_crossoverArtifacts[item.type]))
            destination.add_to_backpack(item);
    }
}

// Copy a carried hero to the live pool and place it at the placeholder.
// The scenario controls which skills, creatures, spells and artifacts survive.
bool t_scenario::initializeCrossoverHero(
    t_hero_placeholder* placeholder, hero* sourceHero)
{
    if (!Era::checkStartingHeroSlot(placeholder->m_owner))
        return false;
    CObject* object = placeholder->m_object;
    i32 index;
    hero* currentHero = gpGame->GetHero(sourceHero->id);
    t_campaign_state* currentCampaign = &gpGame->sCampaign;
    currentHero->m_mapIdentifier = 0;
    currentHero->id = sourceHero->id;
    Era::transferHero(*currentHero, placeholder->m_owner);
    TArtifactSlot slot;

    if (currentCampaign->getCurrentCampaign() == CAMPAIGN_SLAYER
        && (currentCampaign->get_scenario_id() == GAME_SCENARIO_0
            || currentCampaign->get_scenario_id() == GAME_SCENARIO_1)
        && (currentCampaign->get_scenario(GAME_SCENARIO_0).m_completed
            || currentCampaign->get_scenario(GAME_SCENARIO_1).m_completed)) {
        m_crossoverCreatures.reset();
    }

    if (m_retainXp) {
        currentHero->experience = sourceHero->experience;
        currentHero->Level = sourceHero->Level;
    }

    if (m_retainPskills) {
        type_artifact savedArtifacts[g_crossoverPrimaryArtifactSlots];
        std::fill(savedArtifacts,
                  savedArtifacts + g_crossoverPrimaryArtifactSlots,
                  eArtifactNone);

        for (slot = const_first_artifact_slot; slot < g_crossoverPrimaryArtifactSlots;
             slot = TArtifactSlot(slot + 1)) {
            type_artifact artifact = currentHero->get_artifact(slot);
            if (artifact.type != eArtifactNone) {
                savedArtifacts[slot] = artifact;
                currentHero->remove_artifact(slot);
            }
        }

        for (slot = const_first_artifact_slot; slot < g_crossoverPrimaryArtifactSlots;
             slot = TArtifactSlot(slot + 1)) {
            type_artifact artifact = sourceHero->get_artifact(slot);
            if (artifact.type != eArtifactNone)
                currentHero->equip_artifact(artifact, slot);
        }

        for (index = 0; index < kNumPrimarySkills; ++index) {
            currentHero->SetPrimarySkill(
                index, sourceHero->GetPrimarySkill(index));
        }
        Era::leavePoints(currentHero);

        for (slot = const_first_artifact_slot; slot < g_crossoverPrimaryArtifactSlots;
             slot = TArtifactSlot(slot + 1)) {
            type_artifact artifact = currentHero->get_artifact(slot);
            if (artifact.type != eArtifactNone)
                currentHero->remove_artifact(slot);
        }

        for (slot = const_first_artifact_slot; slot < g_crossoverPrimaryArtifactSlots;
             slot = TArtifactSlot(slot + 1)) {
            if (savedArtifacts[slot].type != eArtifactNone)
                currentHero->equip_artifact(savedArtifacts[slot], slot);
        }
    }

    if (m_retainSskills) {
        currentHero->numSSs = sourceHero->numSSs;
        memcpy(currentHero->SSLevel, sourceHero->SSLevel,
               sizeof(currentHero->SSLevel));
        memcpy(currentHero->SSOrder, sourceHero->SSOrder,
               sizeof(currentHero->SSOrder));
    }

    i32 triggerX;
    i32 triggerY;
    object->FindTrigger(triggerX, triggerY);
    currentHero->mapX = static_cast<i16>(triggerX);
    currentHero->mapY = static_cast<i16>(triggerY);
    currentHero->mapZ = object->z;
    currentHero->playerOwner = placeholder->m_owner;
    currentHero->hero_class = sourceHero->hero_class;
    currentHero->patrolRadius = MAP_HERO_NO_PATROL;
    currentHero->patrolX = hero::kPatrolNone;
    strcpy(currentHero->name, sourceHero->name);
    currentHero->portrait = sourceHero->portrait;

    if (gbInCampaign) {
        if (currentCampaign->getCurrentCampaign() == CAMPAIGN_BLOOD
            && currentCampaign->get_scenario_id() == GAME_SCENARIO_3
            && sourceHero->id == eHeroMutare) {
            currentHero->portrait = eHeroMutareDrake;
            currentHero->SetPrimarySkill(
                ePriSkillAttack, currentHero->GetPrimarySkill(ePriSkillAttack)
                    + g_mutareCrossoverSkillBonus);
            currentHero->SetPrimarySkill(
                ePriSkillDefense, currentHero->GetPrimarySkill(ePriSkillDefense)
                    + g_mutareCrossoverSkillBonus);
        }
        if (currentCampaign->getCurrentCampaign() == CAMPAIGN_AB
            && (currentCampaign->get_scenario_id() == GAME_SCENARIO_6
                || currentCampaign->get_scenario_id() == GAME_SCENARIO_7)
            && sourceHero->id == eHeroXeron) {
            currentHero->patrolRadius = g_xeronCrossoverPatrolRadius;
            currentHero->patrolX = static_cast<u8>(triggerX);
            currentHero->patrolY = static_cast<u8>(triggerY);
        }
    }

    copyCrossoverArmy(sourceHero->heroArmy, currentHero->heroArmy);
    if (currentHero->heroArmy.get_creature_total() == 0)
        gpGame->SetRandomHeroArmies(currentHero->id, false, false);

    if (m_retainSpellbook) {
        currentHero->clear_spellbook();
        for (i32 spell = 0; spell < kNumSpells; ++spell) {
            if (sourceHero->is_in_spellbook(SpellID(spell)))
                currentHero->AddSpell(spell);
        }
        if (!m_retainArtifacts
            && sourceHero->get_artifact(eArtifactSlotSpellbook).type
                == eArtifactSpellbook
            && currentHero->get_artifact(eArtifactSlotSpellbook).type
                == eArtifactNone) {
            currentHero->equip_artifact(eArtifactSpellbook, eArtifactSlotAny);
        }
    }

    copyCrossoverArtifacts(*sourceHero, *currentHero);
    // The scenario chooses which equipment crosses. The new profile
    // independently decides whether extra copies travel with it.
    i32 retained = 0;
    for (i32 machine = 0; machine < 3; ++machine)
        if (m_retainArtifacts || m_crossoverArtifacts[eArtifactBallista + machine])
            retained |= 1 << machine;
    Era::transferMachines(*sourceHero, *currentHero, retained);

    currentHero->set_sex(sourceHero->get_sex());
    if (sourceHero->has_custom_bio()) {
        currentHero->set_custom_bio(sourceHero->get_biography());
    }

    currentHero->mana = static_cast<i16>(currentHero->GetMaxMana());
    currentHero->currMobility = currentHero->GetMobility();
    currentHero->maxMobility = currentHero->currMobility;

    type_point heroLocation = currentHero->get_location();
    --heroLocation.x;
    if (heroLocation.x >= 0) {
        NewmapCell* cell = gpGame->get_cell(heroLocation);
        if (cell->type == TOWN && cell->is_trigger)
            --currentHero->mapX;
    }

    i32 heroCount = gpGame->player[currentHero->playerOwner].numHeroes;
    gpGame->player[currentHero->playerOwner].heroes[heroCount] = currentHero->id;
    ++gpGame->player[currentHero->playerOwner].numHeroes;
    currentHero->obscure_cell();
    gpGame->heroAllocInfo[currentHero->id] = currentHero->playerOwner;
    gpGame->m_heroPoolMap[currentHero->id][currentHero->playerOwner] = true;
    gpGame->SetVisibility(currentHero->mapX, currentHero->mapY, currentHero->mapZ,
                          currentHero->playerOwner, currentHero->GetVisibility(), true);
    gpGame->sCampaign.use_hero(currentHero->id);
    return true;
}

// Search the most recent pools first.
hero* t_campaign_state::find_hero(THeroID heroId)
{
    for (i32 poolIndex = carryover_pool.size(); poolIndex--;) {
        std::vector<hero>& pool = carryover_pool[poolIndex];
        for (i32 heroIndex = pool.size(); heroIndex--;) {
            if (pool[heroIndex].id == heroId)
                return &pool[heroIndex];
        }
    }
    return NULL;
}

// The first hero who can accept the artifact gets it.
static void offerArtifactToPlayerHeroes(const type_artifact& artifact,
                                       i32 player)
{
    i32 playerHero;
    playerData& recipient = gpGame->player[player];
    for (playerHero = 0; playerHero < recipient.numHeroes; ++playerHero) {
        hero* target = gpGame->GetHero(recipient.heroes[playerHero]);
        if (target->GiveArtifact(artifact, false, false))
            break;
    }
}

// Generate a hero of the player's alignment for an unnamed placeholder.
// Otherwise move the existing setup before placing the specified hero.
bool t_scenario::placeStartingHero(
    t_hero_placeholder* placeholder)
{
    i32 owner = placeholder->m_owner;
    if (!Era::checkStartingHeroSlot(owner))
        return false;
    THeroID heroId = placeholder->m_heroId;
    if (heroId == eHeroNone) {
        heroId = gpGame->GetStartingHeroId(
            gpGame->sSetup.alignment[owner], owner, 0);
        if (heroId == eHeroNone)
            return false;
    } else {
        gpGame->rehomeCampaignHeroSetup(heroId);
    }

    if (gpGame->sSetup.startingHero[owner] == eHeroNone)
        gpGame->sSetup.startingHero[owner] = heroId;

    CObject* object = placeholder->m_object;
    hero* currentHero = gpGame->GetHero(heroId);
    currentHero->initialize(heroId);
    currentHero->m_mapIdentifier = 0;

    i32 triggerX;
    i32 triggerY;
    object->FindTrigger(triggerX, triggerY);
    currentHero->mapX = static_cast<i16>(triggerX);
    currentHero->mapY = static_cast<i16>(triggerY);
    currentHero->mapZ = object->z;
    currentHero->playerOwner = placeholder->m_owner;
    gpGame->SetRandomHeroArmies(currentHero->id, false, false);
    currentHero->currMobility = currentHero->GetMobility();
    currentHero->maxMobility = currentHero->currMobility;

    type_point heroLocation = currentHero->get_location();
    --heroLocation.x;
    if (heroLocation.x >= 0) {
        NewmapCell* cell = gpGame->get_cell(heroLocation);
        if (cell->type == TOWN && cell->is_trigger)
            --currentHero->mapX;
    }

    i32 heroCount = gpGame->player[currentHero->playerOwner].numHeroes;
    gpGame->player[currentHero->playerOwner].heroes[heroCount] = currentHero->id;
    ++gpGame->player[currentHero->playerOwner].numHeroes;
    currentHero->obscure_cell();
    gpGame->heroAllocInfo[currentHero->id] = currentHero->playerOwner;
    gpGame->m_heroPoolMap[currentHero->id][currentHero->playerOwner] = true;
    gpGame->SetVisibility(currentHero->mapX, currentHero->mapY, currentHero->mapZ,
                          currentHero->playerOwner, currentHero->GetVisibility(), true);
    return true;
}

// Assign stronger carried heroes to higher-rated placeholders first.
namespace {
class f_compare_placeholders {
public:
    bool operator()(const t_hero_placeholder& left,
                    const t_hero_placeholder& right)
    {
        return left.m_powerRating > right.m_powerRating;
    }
};
}  // namespace

// Named placeholders take precedence. Hand remaining heroes to the
// selected player's unnamed placeholders in descending power order.
// Make sure a hero occupies the loss condition's trigger if required.
bool t_scenario::convert_placeholders()
{
    t_campaign_state* campaign = &gpGame->sCampaign;
    i32 choice = campaign->get_bonus_choice();
    i32 player = m_options->get_start_position(choice);
    i32 slot = m_options->get_hero_pool_id(*this, choice);
    campaign->get_scenario().m_index = slot;

    std::vector<hero> heroes;
    std::vector<t_hero_placeholder> placeholders =
        gpGame->worldMap.m_heroPlaceholders;
    u32 placeholderIndex;
    i32 carried;
    t_hero_placeholder* placeholder;
    hero* carriedHero;
    CObject* object;
    i32 triggerX;
    i32 triggerY;
    if (placeholders.size() == 0)
        return true;

    originalSort(placeholders.begin(), placeholders.end(),
                 f_compare_placeholders());

    if (slot >= 0)
        heroes = campaign->get_hero_pool(slot);

    for (placeholderIndex = 0; placeholderIndex < placeholders.size();
         ++placeholderIndex) {
        placeholder = &placeholders[placeholderIndex];
        if (placeholder->m_heroId == eHeroNone)
            continue;

        for (carried = heroes.size(); carried--;) {
            if (heroes[carried].id == placeholder->m_heroId)
                break;
        }
        if (carried >= 0)
            heroes.erase(heroes.begin() + carried);

        carriedHero = campaign->find_hero(placeholder->m_heroId);
        if (carriedHero && !initializeCrossoverHero(placeholder, carriedHero))
            return false;
    }

    if (heroes.size() > 0) {
        for (placeholderIndex = 0; placeholderIndex < placeholders.size();
             ++placeholderIndex) {
            placeholder = &placeholders[placeholderIndex];
            if (placeholder->m_heroId != eHeroNone)
                continue;
            if (placeholder->m_owner != player)
                continue;
            if (!initializeCrossoverHero(placeholder, &heroes[0]))
                return false;
            heroes.erase(heroes.begin());
            if (heroes.size() == 0)
                break;
        }
    }

    if (gpGame->sMapHeader.m_lossCondition.Type
            == eLCLoseHero) {
        type_point lossHero(gpGame->sMapHeader.m_lossCondition.HeroX,
                            gpGame->sMapHeader.m_lossCondition.HeroY,
                            gpGame->sMapHeader.m_lossCondition.HeroZ);
        NewmapCell* cell = gpGame->get_cell(lossHero);
        if (!cell->is_trigger || cell->type != HERO) {
            for (placeholderIndex = 0; placeholderIndex < placeholders.size();
                 ++placeholderIndex) {
                placeholder = &placeholders[placeholderIndex];
                object = placeholder->m_object;
                object->FindTrigger(triggerX, triggerY);
                if (triggerX == lossHero.x && triggerY == lossHero.y
                    && object->z == lossHero.z) {
                    return placeStartingHero(placeholder);
                }
            }
        }
    }

    // Retail bug: the last placeholder visited may belong to a different
    // player from the one who still has no heroes.
    if (gpGame->player[player].numHeroes == 0)
        return placeStartingHero(placeholder);
    return true;
}

// Handoff and pool pruning collect equipped items before backpack items.
static void collectCrossoverArtifacts(std::vector<type_artifact>& artifacts,
                                      const hero& sourceHero)
{
    i32 slot;
    i32 packSlot;
    type_artifact artifact;
    for (slot = 0; slot < kNumArtifactSlots; ++slot) {
        artifact = sourceHero.get_artifact(TArtifactSlot(slot));
        if (artifact.type != eArtifactNone)
            artifacts.push_back(artifact);
    }
    for (packSlot = 0; packSlot < HERO_BACKPACK_CAPACITY; ++packSlot) {
        artifact = sourceHero.get_backpack(packSlot);
        if (artifact.type != eArtifactNone)
            artifacts.push_back(artifact);
    }
}

// Add items held by unplaced heroes to a copy of the artifact pool.
// Offer eligible items to the player's heroes before applying the bonus.
void t_scenario::setup_map()
{
    t_campaign_state* campaign = &gpGame->sCampaign;
    i32 choice = campaign->get_bonus_choice();
    i32 player = m_options->get_start_position(choice);
    i32 slot = m_options->get_hero_pool_id(*this, choice);
    if (slot >= 0) {
        std::vector<hero>& heroes = campaign->get_hero_pool(slot);
        type_artifact artifact(eArtifactNone);
        u32 itemIndex;
        std::vector<type_artifact> artifacts = campaign->get_artifact_pool(slot);

        for (itemIndex = 0; itemIndex < heroes.size(); ++itemIndex) {
            hero& carried = heroes[itemIndex];
            if (gpGame->heroAllocInfo[carried.id]
                != hero::HERO_AVAILABILITY_RESERVED)
                continue;
            collectCrossoverArtifacts(artifacts, carried);
        }

        for (itemIndex = 0; itemIndex < artifacts.size(); ++itemIndex) {
            artifact = artifacts[itemIndex];
            if (u32(artifact.type) < m_crossoverArtifacts.size() && m_crossoverArtifacts[artifact.type])
                offerArtifactToPlayerHeroes(artifact, player);
        }
    }

    m_options->setup_map(*this);
}

// The map header starts a new compressed block at the scenario offset.
bool t_scenario::get_map_header(
    std::streambuf& stream, NewSMapHeader& mapHeader, i32 which)
{
    stream.pubseekoff(m_offset, std::ios::beg, std::ios::in);
    TGzInflateBuf inflateBuf(&stream, Era::installed());
    TStreamBufFile file(&inflateBuf);
    return mapHeader.Read(&file, which) >= 0;
}

void t_scenario::get_reserved_heroes(bool* wanted) const
{
    for (u32 placeholderIndex = 0;
         placeholderIndex < m_heroPlaceholders.size(); ++placeholderIndex)
        wanted[m_heroPlaceholders[placeholderIndex]] = true;
}

// Find the largest quota among the possible starting players.
i32 t_scenario::getMaxCrossoverHeroes() const
{
    i32 option;
    i32 player;
    i32 best = 0;
    if (!valid())
        return 0;
    i32 count = m_options->get_bonus_count();
    if (count == 0) {
        player = m_options->get_start_position(-1);
        best = m_crossoverHeroCounts[player];
    } else {
        for (option = m_options->get_bonus_count(); option--;) {
            player = m_options->get_start_position(option);
            best = max(best, m_crossoverHeroCounts[player]);
        }
    }
    return best;
}

void t_scenario::update(NewSMapHeader& mapHeader)
{
    m_options->update(mapHeader);
    m_heroPlaceholders = mapHeader.m_placeholders;
    for (i32 slotIndex = 0; slotIndex < kNumPlayers; ++slotIndex)
        m_crossoverHeroCounts[slotIndex] =
            mapHeader.PlayerSlotAttributes[slotIndex].m_numPlaceholders;
}

bool t_scenario::uses_pool(i32 pool) const
{
    if (!valid())
        return false;
    return m_options->uses_hero_pool(*this, pool);
}

// Each scenario describes a compressed map, prerequisites, movies,
// carryover rules and starting options. Older files store only 129
// artifact bits.
void t_scenario::read(TAbstractFile* infile, i32 numScenarios, i32 campaignVersion, bool checkFile)
{
    m_name = readCampaignText(infile, checkFile);

    m_mapDataSize = read_ulong(infile);

    i32 prerequisiteBits = 0;
    infile->read(&prerequisiteBits, (numScenarios + 7) / 8);
    DECODE_LITTLE_ENDIAN_LONG(prerequisiteBits);
    i32 prereq;
    bool required;
    for (prereq = 0; prereq < numScenarios; ++prereq) {
        required = (prerequisiteBits & (1 << prereq)) != 0;
        m_prerequisites.push_back(required);
    }

    m_regionColor = read_char(infile);
    m_difficulty = read_char(infile);

    m_regionDesc = readCampaignText(infile, checkFile);

    if (!read_uchar(infile)) {
        m_prologue = NULL;
    } else {
        m_prologue = new t_campaign_movie;
        m_prologue->read(infile, checkFile);
    }

    if (!read_uchar(infile)) {
        m_epilogue = NULL;
    } else {
        m_epilogue = new t_campaign_movie;
        m_epilogue->read(infile, checkFile);
    }

    u8 flags = read_uchar(infile);
    m_retainXp = (flags & (1 << 0)) != 0;
    m_retainPskills = (flags & (1 << 1)) != 0;
    m_retainSskills = (flags & (1 << 2)) != 0;
    m_retainSpellbook = (flags & (1 << 3)) != 0;
    m_retainArtifacts = (flags & (1 << 4)) != 0;

    m_crossoverCreatures = read_bitset<kNumCreatureTypes>(infile);

    if (campaignVersion >= CAMPAIGN_FORMAT_SOD) {
        m_crossoverArtifacts = read_bitset<kNumArtifacts>(infile);
    } else {
        std::bitset<kNumABArtifacts> legacyArtifacts = read_bitset<kNumABArtifacts>(infile);
        std::copy(begin(legacyArtifacts), end(legacyArtifacts),
                  begin(m_crossoverArtifacts));
    }

    const i32 kind = read_uchar(infile);
    switch (kind) {
    case eOptionsBonus:
        m_options = new t_bonus_options;
        break;
    case eOptionsCrossoverScenario:
        m_options = new t_crossover_options;
        break;
    case eOptionsStartingHero:
        m_options = new t_start_hero_options;
        break;
    default:
        m_options = NULL;
        break;
    }
    if (m_options)
        m_options->read(infile, checkFile && valid());
    else if (valid())
        throw TGzInflateBuf::TDataError();
    if (checkFile && valid()) {
        // Only a fixed player's bonus list can be empty (HC8).
        const i32 count = get_bonus_count();
        const i32 choicesToCheck = count ? count : 1;
        for (i32 i = 0; i < choicesToCheck; ++i) {
            if (u32(get_starting_position(i)) >= kNumPlayers)
                throw TGzInflateBuf::TDataError();
            if (kind == eOptionsCrossoverScenario) {
                t_crossover_options* choices = static_cast<t_crossover_options*>(m_options);
                if (u32(choices->m_choices[i].m_scenario) >= u32(numScenarios))
                    throw TGzInflateBuf::TDataError();
            } else if (kind == eOptionsStartingHero) {
                const THeroID id = m_options->get_start_hero(i);
                if (id != eHeroNone && u32(id) >= kNumHeroes)
                    throw TGzInflateBuf::TDataError();
            }
        }
    }
}

bool t_scenario::start(
    std::streambuf& stream, i32 option)
{
    i32 position = get_starting_position(option);
    gpGame->player[position].isHuman = true;
    gpGame->player[position].isLocal = true;
    gMirroredMap.Clear();

    THeroID playerHeroFaces[kNumPlayers];
    i32 i;
    for (i = 0; i < static_cast<i32>(sizeof(playerHeroFaces) / sizeof(playerHeroFaces[0])); ++i)
        playerHeroFaces[i] = eHeroNone;
    playerHeroFaces[position] = m_options->get_start_hero(option);
    gpGame->SetupFirstPlayer();

    stream.pubseekoff(m_offset, std::ios::beg, std::ios::in);
    TGzInflateBuf inflateBuf(&stream, Era::installed());
    TStreamBufFile file(&inflateBuf);
    return gpGame->start_map(file, playerHeroFaces, this, GAME_TYPE_DEFAULT);
}

t_campaign_header::t_campaign_header(
    const char* filename)
{
    m_fileName = filename;
    m_stream = NULL;
    m_fileError = CAMPAIGN_FILE_OK;
}

t_campaign_header::~t_campaign_header()
{
    clear();
}

void t_campaign_header::clear()
{
    for (u32 scenarioIndex = 0;
         scenarioIndex < m_scenarios.size(); ++scenarioIndex)
        delete m_scenarios[scenarioIndex];
    m_scenarios.clear();
    close();
}

void t_campaign_header::close()
{
    if (m_stream) {
        delete m_stream;
        m_stream = NULL;
    }
}

bool t_campaign_header::get_map_header(
    i32 which, NewSMapHeader& mapHeader)
{
    if (!open())
        return false;
    t_scenario* scenario = m_scenarios[which];
    return scenario->get_map_header(*m_stream, mapHeader, which) || !Era::installed();
}

// Mark the heroes still needed by unfinished scenarios.
void t_campaign_header::get_reserved_heroes(
    bool* wanted) const
{
    memset(wanted, 0, kNumHeroes);
    for (u32 mapIndex = 0; mapIndex < m_scenarios.size(); ++mapIndex) {
        if (!gpGame->sCampaign.get_scenario(mapIndex).m_completed)
            m_scenarios[mapIndex]->get_reserved_heroes(wanted);
    }
}

i32 t_campaign_header::get_valid_scenario_count() const
{
    u32 i;
    i32 numMaps = 0;
    for (i = 0; i < m_scenarios.size(); ++i) {
        if (m_scenarios[i]->valid())
            ++numMaps;
    }
    return numMaps;
}

namespace {
// WoG's Shadow of Death page requests these names in campaign order.
// The requested name travels in the save. Only the file lookup falls
// back to Complete, per WoG/Data/Redirections/Missing/era.json.
const char* const wogCampaignNames[CAMPAIGN_CUSTOM - CAMPAIGN_CRAG] = {
    "Zc3.h3c", "Zc4.h3c", "Zc1.h3c", "Zc2.h3c", "Zc5.h3c", "Zc6.h3c", "Zc7.h3c"
};

struct CampaignFileLess {
    bool operator()(const std::string& a, const std::string& b) const
    {
        return compareIgnoringCase(a.c_str(), b.c_str()) < 0;
    }
};

bool openGameFile(std::filebuf& file, const std::string& path)
{
    char hostPath[4096];
    return platform::resolvePath(path.c_str(), hostPath, sizeof(hostPath))
        && file.open(hostPath, std::ios::in | std::ios::binary);
}

void openCampaignFile(std::filebuf& file, const std::string& name)
{
    // Keep explicit paths under the same rules as Complete. Only search
    // other installations for bare campaign names.
    if (name.find_first_of("\\/:") != std::string::npos) {
        std::string path(name);
        if (path.find_first_of("\\/") != 0 && (path.size() < 2 || path[1] != ':'))
            path.insert(0, "Maps\\");
        openGameFile(file, path);
        return;
    }
    std::vector<std::string> folders;
    Era::mapFolders(folders);
    for (u32 i = 0; i < folders.size(); ++i)
        if (openGameFile(file, folders[i] + "\\" + name))
            return;
}

LODFile* openCampaignResource(std::filebuf& file, const std::string& name)
{
    openCampaignFile(file, name);
    return file.is_open() ? NULL : ResourceManager::PointToBitmapResource(name.c_str());
}
} // namespace

void t_campaign_header::list_files(std::vector<std::string>& names)
{
    std::vector<std::string> folders;
    Era::mapFolders(folders);
    std::set<std::string, CampaignFileLess> seen;
    names.clear();
    for (u32 i = 0; i < folders.size(); ++i) {
        platform::FoundFile info;
        const intptr_t search = platform::findFirst((folders[i] + "\\*.h3c").c_str(), &info);
        if (search == -1)
            continue;
        do {
            if (seen.insert(info.name).second)
                names.push_back(info.name);
        } while (platform::findNext(search, &info));
        platform::closeFind(search);
    }
}

// Look in campaign folders first, then in the bitmap archives. Read the campaign
// header once, then open the maps to update their starting options and
// hero placeholders. An empty region uses no space in the second
// part of the file.
//
//   Campaign file with maps in regions 0 and 2
//
//   +------------------------------+-----------------+-----------------+
//   | header and all three regions | compressed map 0| compressed map 2|
//   +------------------------------+-----------------+-----------------+
//                                  ^                 ^
//                          region 0 start     region 1 and 2 start
//                                  |<- map 0 bytes ->|
bool t_campaign_header::open()
{
    if (m_stream)
        return true;

    clear();

    std::filebuf* fileBuf = new std::filebuf;
    // Built-in campaigns can come from the archive even when Maps is
    // absent.
    const char* resourceName = m_fileName.c_str();
    LODFile* resource = openCampaignResource(*fileBuf, m_fileName);
    if (!resource && !fileBuf->is_open() && Era::installed()) {
        for (i32 i = CAMPAIGN_CRAG; i < CAMPAIGN_CUSTOM; ++i) {
            if (compareIgnoringCase(resourceName, wogCampaignNames[i - CAMPAIGN_CRAG]) == 0) {
                resourceName = campaignMapNames[i];
                resource = openCampaignResource(*fileBuf, resourceName);
                break;
            }
        }
    }
    const bool looseFile = fileBuf->is_open();
    if (looseFile) {
        m_stream = fileBuf;
    } else {
        delete fileBuf;
        if (!resource) {
            m_fileError = CAMPAIGN_FILE_OPEN_FAILED;
            return false;
        }
        i32 resourceSize;
        if (Era::installed()) {
            // The archive selected above can be campaigns_data.pac.
            // Looking up the size in the stock archives can use another
            // copy's length or walk past the list if there is no copy.
            const LODEntry* entry = resource->getItemIndex(resourceName);
            if (!entry || entry->size <= 0) {
                m_fileError = CAMPAIGN_FILE_DAMAGED;
                return false;
            }
            resourceSize = entry->size;
        } else {
            resourceSize = ResourceManager::GetBitmapResourceSize(resourceName);
        }
        std::string data(resourceSize, 0);
        if (ResourceManager::ReadFromResource(resource, &data[0], resourceSize) && Era::installed()) {
            m_fileError = CAMPAIGN_FILE_DAMAGED;
            return false;
        }
        m_stream = new std::stringbuf(data, std::ios::in);
    }

    m_fileError = CAMPAIGN_FILE_OK;
    try {
        // Unknown bonus and option types invalidate the stream in
        // every format, including legacy campaigns in the archives.
        if (readHeader(looseFile && Era::installed()))
            return true;
    } catch (const TGzInflateBuf::TDataError&) {
        // The chooser skips damaged files. A saved game can retry
        // after the user replaces the file.
    }
    clear();
    if (m_fileError == CAMPAIGN_FILE_OK)
        m_fileError = CAMPAIGN_FILE_DAMAGED;
    return false;
}

bool t_campaign_header::readHeader(bool checkFile)
{
    i32 i;
    i32 numScenarios;
    t_scenario* scenario;
    {
        TGzInflateBuf inflateBuf(m_stream, checkFile);
        TStreamBufFile streamFile(&inflateBuf, checkFile);
        m_campaignVersion = read_long(&streamFile);
        if (m_campaignVersion < CAMPAIGN_FORMAT_EXPANDED_CREATURES) {
            m_fileError = CAMPAIGN_FILE_VERSION_UNSUPPORTED;
            return false;
        }
        m_regionMap = read_uchar(&streamFile);
        if (checkFile && (m_regionMap == 0 || m_regionMap >= kNumShadowOfDeathCampaigns))
            return false;
        m_campaignName = readCampaignText(&streamFile, checkFile);
        if (m_campaignName.empty())
            m_campaignName = (*GameText)[GENERAL_TEXT_UNNAMED];
        m_campaignDesc = readCampaignText(&streamFile, checkFile);
        m_variableDifficulty = read_char(&streamFile) != 0;
        if (m_campaignVersion < CAMPAIGN_FORMAT_AB)
            m_campaignMusic = CAMPAIGN_MUSIC_LEGACY_CUE;
        else
            m_campaignMusic = read_char(&streamFile);
        if (checkFile && u32(m_campaignMusic) >= CAMPAIGN_MUSIC_CUE_COUNT)
            return false;
        numScenarios = akCampaignMapTraits[m_regionMap].m_numRegions;
        for (i = 0; i < numScenarios; ++i) {
            scenario = new t_scenario;
            m_scenarios.push_back(scenario);
            scenario->read(&streamFile, numScenarios, m_campaignVersion, checkFile);
        }
    }

    i32 mapOffset = m_stream->pubseekoff(0, std::ios::cur, std::ios::in);
    i32 end = 0;
    if (checkFile) {
        end = m_stream->pubseekoff(0, std::ios::end, std::ios::in);
        if (mapOffset < 0 || end < mapOffset)
            return false;
    }
    NewSMapHeader mapHeader;
    for (i = 0; i < numScenarios; ++i) {
        scenario = m_scenarios[i];
        scenario->set_start(mapOffset);
        if (checkFile && u32(scenario->get_size()) > u32(end - mapOffset))
            return false;
        if (!scenario->valid())
            continue;
        if (checkFile && (u32(scenario->get_color()) >= kNumPlayers ||
                          u32(scenario->get_difficulty()) >= GAME_DIFFICULTY_COUNT))
            return false;
        mapOffset += scenario->get_size();
        if (!scenario->get_map_header(*m_stream, mapHeader, i) && checkFile)
            return false;
        scenario->update(mapHeader);
    }
    return true;
}

// A save stores the filename. A different Maps folder or a missing
// WoG replacement can put a different region count under that name.
bool t_campaign_header::openForProgress(const t_campaign_state& state, bool useSavedChoice)
{
    if (!open())
        return false;
    if (Era::installed()) {
        m_fileError = CAMPAIGN_FILE_STATE_MISMATCH;
        const u32 index = state.get_scenario_id();
        if (m_scenarios.size() != state.m_mapScores.size() ||
            index >= m_scenarios.size() || !m_scenarios[index]->valid())
            return false;
        // A restart reuses the saved choice as a hero or pool index.
        // On the next map the briefing will ask for a new choice.
        if (useSavedChoice) {
            u32 count = m_scenarios[index]->get_bonus_count();
            if (count && u32(state.get_bonus_choice()) >= count)
                return false;
        }
        m_fileError = CAMPAIGN_FILE_OK;
    }
    return true;
}

void t_campaign_header::showError() const
{
    const i32 text = m_fileError == CAMPAIGN_FILE_OPEN_FAILED
        ? GENERAL_TEXT_FILE_OPEN_ERROR_FORMAT : GENERAL_TEXT_CAMPAIGN_FILE_PARSE_ERROR_FORMAT;
    NormalDialog(format_string((*GameText)[text], m_fileName.c_str()).c_str(), NORMAL_DIALOG_DEFAULT);
}

void t_campaign_header::startMusic()
{
    const char* name = g_campaignMusicTraits[m_campaignMusic].m_name;
    gpSoundManager->StartMP3(name);
}

bool t_scenario::available() const
{
    for (u32 i = 0; i < m_prerequisites.size(); ++i)
        if (m_prerequisites[i]
            && !gpGame->sCampaign.get_scenario(i).m_completed)
            return false;
    return true;
}

// A scenario without map data counts as completed and stays unavailable.
// Other scenarios become available once all their prerequisites are complete.
void t_campaign_header::compute_scenario_flags(bool* available)
{
    for (u32 i = 0; i < m_scenarios.size(); ++i) {
        t_scenario* scenario = m_scenarios[i];
        available[i] = true;
        if (!scenario->valid()) {
            available[i] = false;
            gpGame->sCampaign.get_scenario(i).m_completed = true;
        } else if (!scenario->available())
            available[i] = false;
    }
}

void t_scenario::show_movie(bool epilogue, const TMapOfText& map)
{
    t_campaign_movie* text;
    if (epilogue)
        text = m_epilogue;
    else
        text = m_prologue;
    if (text == NULL)
        return;
    text->play(text->m_subtitles.shown(
        epilogue ? MAP_TEXT_EPILOGUE : MAP_TEXT_PROLOGUE, map));
}

// Wait for the movie, narration and subtitles to finish. Either mouse
// button or any key except F4 skips the rest.
void t_campaign_movie::play(const char* subtitles)
{
    if (m_video < 0)
        return;

    i32 videoY = 0;
    if (m_video == g_campaignVideoLowered
        || (m_video >= g_campaignVideoFirstLowered
            && m_video != g_campaignVideoRaised))
        videoY = g_campaignVideoLoweredY;

    VideoOpen(g_campaignVideoIds[m_video], 0, videoY, 0, 0,
              m_video != g_campaignVideoNoLoop, false, true);

    bool finished = false;
    bool speechStarted = false;
    bool textDone;
    i32 mp3Started = 0;
    i32 savedVolume = gConfig.musicOn;
    const i32 SCROLL_INTERVAL = 0x8e;
    i32 nextScroll = GameTime::Get() + SCROLL_INTERVAL;
    message msg;
    // The subtitle strip scrolls up one pixel per 142 ms tick.
    // The extra line lets the first line slide into the frame.
    //
    //   strip bitmap                    screen, in pixels
    //   +-------------------+
    //   |                   |          (96,510)
    //   |--- scrollY -------|             +-------------------+
    //   |    608 x 82       |-----------> |     subtitles     |
    //   |-------------------|             +-------------------+
    //   |   remaining text  |
    //   +-------------------+
    const i32 SCROLL_STEP = 1;
    const i32 STRIP_WIDTH = 608;
    const i32 STRIP_HEIGHT = 82;
    const i32 STRIP_X = 96;
    const i32 STRIP_Y = 510;
    i32 textHeight = bigFont->LineLength(subtitles, STRIP_WIDTH)
                      * bigFont->fs.height;
    Bitmap16Bit* strip = NULL;
    i32 scrollY = 0;
    i32 scrollDelay = bigFont->fs.height;
    bool speechDone;
    bool videoDone = false;
    i32 textEnd;
    i32 speechEnd;
    i32 videoEnd;
    bool redraw = true;
    const char* speechName = NULL;
    const char* music = NULL;
    sample* speech;

    if (gpGame->sCampaign.getCurrentCampaign()
        != CAMPAIGN_CUSTOM) {
        speechName = CampaignVoice[m_video];
        if (!*speechName)
            speechName = NULL;
    }
    if (m_audio != -1)
        music = g_campaignMusicTraits[m_audio].m_name;

    // The movie plays on the canvas, with the backdrop round it.
    TScreenView().FillRect(0, 0, LAYOUT_WIDTH, LAYOUT_HEIGHT, kBlackPixel);
    DrawScreenBackdrop();

    if (*subtitles && (gConfig.VideoSubtitles || !speechName)) {
        if (textHeight < STRIP_HEIGHT)
            textHeight = STRIP_HEIGHT;
        strip = new Bitmap16Bit(STRIP_WIDTH,
                                textHeight + bigFont->fs.height);
        if (!strip)
            MemError();
        strip->FillRect(0, 0, strip->GetWidth(), strip->GetHeight(), 0);
        bigFont->DrawBoundedString(subtitles, strip, 0, 0,
                                     strip->GetWidth(), strip->GetHeight(),
                                     font::TColor(g_campaignSubtitleColor), font::CENTER_JUSTIFIED);
    }

    if (!speechName)
        speech = NULL;
    else
        speech = ResourceManager::GetSample(speechName);

    gpInputManager->Flush();
    gpWindowManager->UpdateScreen();

    if (strip) {
        textDone = false;
    } else {
        textDone = true;
        textEnd = GameTime::Get();
    }

    // Retail bug: without a speech sample the timeout below reads
    // speechEnd before it has been set.
    if (!speech) {
        speechDone = true;
    } else {
        speechDone = false;
        speechEnd = GameTime::Get();
    }

    if (!SmackManager::g_playingSmackState.m_smack2) {
        videoDone = true;
        videoEnd = GameTime::Get();
    }

    while (!finished) {
        PollSound();
        Process1WindowsMessage();
        if (VideoNeedsUpdate())
            VideoDrawRects();

        if (GameTime::IsPast(nextScroll)) {
            if (strip) {
                TScreenView canvas;
                if (redraw) {
                    if (scrollDelay)
                        scrollDelay -= SCROLL_STEP;
                    else if (scrollY < textHeight
                                            - g_campaignSubtitleScrollMargin)
                        scrollY += SCROLL_STEP;
                }
                // Retail bug: this clears screen coordinates on the strip
                // itself. For a short strip the rectangle lies outside it.
                strip->FillRect(STRIP_X, STRIP_Y, STRIP_WIDTH, STRIP_HEIGHT, 0);
                if (scrollDelay) {
                    strip->Draw(0, 0, STRIP_WIDTH, STRIP_HEIGHT - scrollDelay,
                                canvas.GetMap(),
                                STRIP_X, scrollDelay + STRIP_Y,
                                canvas.GetWidth(),
                                canvas.GetHeight(),
                                canvas.GetPitch(),
                                false);
                } else if (scrollY < textHeight - STRIP_HEIGHT) {
                    strip->Draw(0, scrollY, STRIP_WIDTH, STRIP_HEIGHT,
                                canvas.GetMap(),
                                STRIP_X, STRIP_Y,
                                canvas.GetWidth(),
                                canvas.GetHeight(),
                                canvas.GetPitch(),
                                false);
                } else {
                    if (!textDone)
                        textEnd = GameTime::Get();
                    textDone = true;
                    strip->Draw(0, scrollY, STRIP_WIDTH, STRIP_HEIGHT,
                                canvas.GetMap(),
                                STRIP_X, STRIP_Y,
                                canvas.GetWidth(),
                                canvas.GetHeight(),
                                canvas.GetPitch(),
                                false);
                }
                if (redraw) {
                    canvas.Update(STRIP_X, STRIP_Y, STRIP_WIDTH,
                                  STRIP_HEIGHT);
                    redraw = false;
                }
            }

            if (!speechStarted && (mp3Started || m_audio == -1)
                && speech) {
                gpSoundManager->MemorySample(speech);
                speechStarted = true;
            } else if (mp3Started) {
                if (speech && !speechDone) {
                    speechDone = gpSoundManager->DigitalReport(
                                      speech->memSample.memHSample,
                                      soundManager::SAMPLE_INFO_PLAYING)
                                  == 0;
                    if (speechDone)
                        speechEnd = GameTime::Get();
                }
            } else if (music && gpSoundManager->MusicStreamStatus()
                                    != platform::soundPlaying) {
                // No stream counts as not playing.
                // Retail bug: at the lowest music volume the half is zero,
                // so the film has no music.
                gConfig.musicOn /= 2;
                gpSoundManager->StartMP3(music);
                mp3Started = 1;
            }

            if (gConfig.VideoSubtitles)
                redraw = true;
            if (!videoDone && !SmackManager::g_playingSmackState.m_smack) {
                videoDone = true;
                videoEnd = GameTime::Get();
            }
            nextScroll = GameTime::Get() + SCROLL_INTERVAL;

            if (speechDone
                && GameTime::ElapsedSince(speechEnd)
                       >= g_campaignLingerMs
                && textDone
                && GameTime::ElapsedSince(textEnd)
                       >= g_campaignLingerMs
                && videoDone
                && GameTime::ElapsedSince(videoEnd)
                       >= g_campaignVideoLingerMs)
                finished = true;
        }

        msg = gpInputManager->GetEvent();
        switch (msg.id) {
        case MESSAGE_KEY_DOWN:
            if (msg.codeX == KEYCODE_F4)
                break;
            // fall through
        case MESSAGE_LEFT_BUTTON_DOWN:
        case MESSAGE_RIGHT_BUTTON_DOWN:
            finished = true;
        }
    }

    if (speech) {
        gpSoundManager->StopSample(speech->memSample.memHSample);
        ResourceManager::Dispose(speech);
    }
    if (strip)
        delete strip;
    gConfig.musicOn = savedVolume;
    VideoClose();
}

void t_campaign_header::show_movie(i32 which, bool epilogue)
{
    gpSoundManager->StopAllSamples(STOP_MUSIC_TOO);
    t_scenario* scenario = m_scenarios[which];
    scenario->show_movie(epilogue, get_map(which));
}

bool t_campaign_header::start_scenario(
    i32 which, i32 option)
{
    t_scenario* scenario = m_scenarios[which];
    try {
        return scenario->start(*m_stream, option);
    } catch (const TGzInflateBuf::TDataError&) {
        if (!Era::installed())
            throw;
        gbInNewGameSetup = false;
        Era::endScenario();
        m_fileError = CAMPAIGN_FILE_DAMAGED;
        return false;
    }
}

t_scenario_state::t_scenario_state()
    : m_completed(false), m_days(0), m_score(0), m_index(-1), m_completeOrder(0)
{
}

// On disk the completion order precedes the pool index.
void t_scenario_state::read(TAbstractFile* infile)
{
    m_completed = read_uchar(infile) != 0;
    m_days = read_ulong(infile);
    m_score = read_ulong(infile);
    m_completeOrder = read_char(infile);
    m_index = read_char(infile);
}

void t_scenario_state::write(TAbstractFile* outfile)
{
    write_uchar(outfile, m_completed);
    write_ulong(outfile, m_days);
    write_ulong(outfile, m_score);
    write_char(outfile, m_completeOrder);
    write_char(outfile, m_index);
}

t_campaign_state::t_campaign_state()
{
    bIsCheater = false;
    bSecretActive = 0;
    iCurMap = -1;
    NumMapRegions = -1;
    briefing_choice = BRIEFING_CHOICE_NONE;
    iCurrentCampaign = CAMPAIGN_NONE;
    m_crossoverArrayIndex = -1;
    memset(bCampaignCompleted, 0, sizeof(bCampaignCompleted));
}

static bool shadowOfDeathCampaign(i32 campaign)
{
    return campaign >= CAMPAIGN_CRAG && campaign < CAMPAIGN_CUSTOM;
}

void t_campaign_state::selectCampaign(i32 campaignIndex, const char* filename)
{
    i32 scenarioIndex;

    Era::clearState();
    m_mapScores.clear();
    iCurMap = 0;
    iCurrentCampaign = campaignIndex;
    m_crossoverArrayIndex = -1;
    if (shadowOfDeathCampaign(campaignIndex) &&
        Era::installed() && compareIgnoringCase(filename, campaignMapNames[campaignIndex]) == 0)
        filename = wogCampaignNames[campaignIndex - CAMPAIGN_CRAG];
    CampaignFilename = filename;
    carryover_pool.clear();

    t_campaign_header campaign(filename);
    campaign.open();
    i32 count = campaign.get_region_count();
    t_scenario_state blank;
    for (scenarioIndex = 0; scenarioIndex < count; ++scenarioIndex)
        m_mapScores.push_back(blank);
}

bool t_campaign_state::campaign_won() const
{
    for (u32 i = 0; i < m_mapScores.size(); ++i) {
        if (!m_mapScores[i].m_completed)
            return false;
    }
    return true;
}

// Record the win, remove previously placed heroes from their old pools
// and collect the human player's surviving heroes and garrisons. Some
// scenarios also carry named heroes from other sides.
void t_campaign_state::set_won(
    const t_campaign_header& header)
{
    t_scenario_state& scenario = m_mapScores[iCurMap];

    if (scenario.m_completed) {
        return;
    }

    scenario.m_days = gpGame->get_current_turn();
    scenario.m_completed = true;
    scenario.m_score = gpGame->get_map_score();
    scenario.m_completeOrder = 0;

    if (scenario.m_index < 0) {
        scenario.m_index = carryover_pool.size();
        carryover_pool.push_back(std::vector<hero>());
        carryover_artifact.push_back(std::vector<type_artifact>());
    }

    m_crossoverArrayIndex = scenario.m_index;

    i32 index;
    for (index = 0; index < m_mapScores.size(); ++index) {
        if (m_mapScores[index].m_completed
            && m_mapScores[index].m_completeOrder > scenario.m_completeOrder) {
            scenario.m_completeOrder = m_mapScores[index].m_completeOrder;
        }
    }
    ++scenario.m_completeOrder;

    for (index = 0; index < assigned_carryover.size(); ++index) {
        THeroID heroId = assigned_carryover[index];
        i32 pool = carryover_pool.size();
        i32 which;
        while (pool--) {
            std::vector<hero>& pooled = carryover_pool[pool];
            which = pooled.size();
            while (which--) {
                if (pooled[which].id == heroId) {
                    break;
                }
            }
            if (which >= 0) {
                pooled.erase(pooled.begin() + which);
                break;
            }
        }
    }

    std::vector<hero>& crossover = carryover_pool[m_crossoverArrayIndex];

    Era::expireArtifactLocks();
    i32 gamePos;
    for (gamePos = 0; gamePos < kNumPlayers; ++gamePos) {
        if (gpGame->player[gamePos].IsHuman()) {
            break;
        }
    }

    playerData* player = &gpGame->player[gamePos];
    for (index = 0; index < player->numHeroes; ++index) {
        crossover.push_back(*gpGame->GetHero(player->heroes[index]));
    }

    for (index = 0; index < player->numTowns; ++index) {
        town* thisTown = gpGame->GetTown(player->towns[index]);
        if (thisTown->garrisonHero >= 0) {
            crossover.push_back(*gpGame->GetHero(thisTown->garrisonHero));
        }
    }

    if (iCurrentCampaign == CAMPAIGN_AB
        && iCurMap == GAME_SCENARIO_6) {
        if (gpGame->GetHero(eHeroXeron)->playerOwner != gamePos) {
            crossover.push_back(*gpGame->GetHero(eHeroXeron));
        }
    }
    if (iCurrentCampaign == CAMPAIGN_FINAL
        && iCurMap == GAME_SCENARIO_7) {
        if (gpGame->GetHero(eHeroGem)->playerOwner != gamePos) {
            crossover.push_back(*gpGame->GetHero(eHeroGem));
        }
        if (gpGame->GetHero(eHeroCragHack)->playerOwner != gamePos) {
            crossover.push_back(*gpGame->GetHero(eHeroCragHack));
        }
        if (gpGame->GetHero(eHeroGelu)->playerOwner != gamePos) {
            crossover.push_back(*gpGame->GetHero(eHeroGelu));
        }
        if (gpGame->GetHero(eHeroYog)->playerOwner != gamePos) {
            crossover.push_back(*gpGame->GetHero(eHeroYog));
        }
    }

    for (index = 0; index < crossover.size(); ++index)
        Era::carryHero(crossover[index]);
    carryover_artifact[m_crossoverArrayIndex].clear();

    if (campaign_won()) {
        bCampaignCompleted[iCurrentCampaign] = true;
        if (iCurrentCampaign >= CAMPAIGN_AB
            && iCurrentCampaign < CAMPAIGN_CRAG && !bIsCheater) {
            if (get_score() >= 350) {
                bSecretActive = 1;
            }
        }
    }

    trim_hero_pools(header);
}

// Keep heroes named by unfinished scenarios and enough of the strongest
// remaining heroes for the largest future quota. Collect items from heroes left behind.
void t_campaign_state::trim_hero_pools(const t_campaign_header& header)
{
    bool wanted[kNumHeroes];
    i32 pool;
    i32 index;
    i32 keepCount;
    header.get_reserved_heroes(wanted);

    pool = carryover_pool.size();
    while (pool--) {
        std::vector<hero>& pooled = carryover_pool[pool];
        std::vector<hero> kept;

        index = pooled.size();
        while (index--) {
            if (wanted[pooled[index].id]) {
                kept.push_back(pooled[index]);
                pooled.erase(pooled.begin() + index);
            }
        }

        keepCount = 0;
        for (index = 0; index < header.get_region_count(); ++index) {
            const t_scenario* scenario =
                header.get_scenario(index);
            if (m_mapScores[index].m_completed)
                continue;
            if (!scenario->valid() || !scenario->uses_pool(pool))
                continue;
            keepCount = max(keepCount, scenario->getMaxCrossoverHeroes());
        }

        std::sort(pooled.begin(), pooled.end(), f_compare_heroes());

        for (index = 0; index < keepCount && pooled.size() > 0; ++index) {
            kept.push_back(pooled[0]);
            pooled.erase(pooled.begin());
        }

        index = pooled.size();
        while (index--)
            collectCrossoverArtifacts(carryover_artifact[pool], pooled[index]);

        std::sort(kept.begin(), kept.end(), f_compare_heroes());
        pooled = kept;
    }
}

// Later entries win ties in completion order. Return the index in the
// score table, which can differ from the requested crossover slot.
// For example, an old Neutral 1 save assigns the first and third
// scenarios to the same pair of hero and artifact pools.
//
//    m_mapScores          m_index
//       [0] ---------+
//       [2] ---------+------ 0 ------> carryover_pool[0], carryover_artifact[0]
//       [1] ---------------- 1 ------> carryover_pool[1], carryover_artifact[1]
i32 t_campaign_state::get_pool_scenario(i32 slot) const
{
    i32 score;
    i32 source = -1;
    for (score = 0; score < m_mapScores.size(); ++score) {
        if (!m_mapScores[score].m_completed
            || m_mapScores[score].m_index != slot)
            continue;
        if (source >= 0
            && m_mapScores[score].m_completeOrder
                   < m_mapScores[source].m_completeOrder)
            continue;
        source = score;
    }
    return source;
}

void t_campaign_state::show_prolog(t_campaign_header& header)
{
    header.show_movie(iCurMap, false);
}

void t_campaign_state::show_epilog(t_campaign_header& header)
{
    header.show_movie(iCurMap, true);
    if (iCurrentCampaign == CAMPAIGN_NEUTRAL1
        && m_mapScores[GAME_SCENARIO_0].m_completed
        && m_mapScores[GAME_SCENARIO_1].m_completed
        && !m_mapScores[GAME_SCENARIO_2].m_completed) {
        header.show_movie(GAME_SCENARIO_2, false);
    }
}

// The old save format predates version 28. Only the campaign reader
// constructs these records.
namespace {
// The legacy stride is 0x462 bytes. The current hero spans 0x492 bytes
// and only shares some of the saved fields.
#pragma pack(push, 1)
struct t_old_hero : public type_obscuring_object {
    i16 mana;
    THeroID id;
    i8 playerOwner;
    char name[kMaxHeroNameLength + 1];
    THeroClass hero_class;
    u8 portrait;
    i32 targetX;
    i32 targetY;
    i16 targetZ;
    i16 last_magic_school_level;
    u16 target_distance;
    u8 target_is_critical;
    u8 patrolX;
    u8 patrolY;
    i8 patrolRadius;
    u8 facing;
    u8 formation;
    i32 maxMobility;
    i32 currMobility;
    i32 experience;
    i16 Level;
    u32 TrainingGroundFlags;
    u32 DefenseTowerFlags;
    u32 GardenOfRevelationFlags;
    u32 MercCampFlags;
    u32 PowerSchoolFlags;
    u32 TreeOfKnowledgeFlags;
    u32 LibraryFlags;
    u32 ArenaFlags;
    u32 MagicSchoolFlags;
    u32 WarSchoolFlags;
    u32 UniversityFlags;
    u32 Shrine1Flags;
    u32 Shrine2Flags;
    u32 Shrine3Flags;
    u8 iLevelSeed;
    u8 lastWisdom;
    armyGroup heroArmy;
    i8 SSLevel[kNumSecSkills];
    u8 SSOrder[kNumSecSkills];
    i32 numSSs;
    u32 flags;
    float turnExperienceToRVRatio;
    i8 dWalkSpellsCast;
    TSkillMastery disguiseLevel;
    TSkillMastery flightLevel;
    TSkillMastery waterWalkLevel;
    TSkillMastery identifyLevel;
    i8 moraleBonus;
    i8 luckBonus;
    u8 IsSleeping;
    i32 bounty;
    std::bitset<MAX_TOWNS_ON_MAP> TownSpecialGrantedMask;
    type_artifact equipped[kNumRoEArtifactSlots];
    type_artifact backpack[HERO_BACKPACK_CAPACITY];
    i8 backpack_count;
    u8 in_spellbook[kNumSpells];
    u8 available_spells[kNumSpells];
    i8 stats[kNumPrimarySkills];
    float aggression;
    i32 value_of_power;
    i32 value_of_duration;
    i32 value_of_knowledge;
    i32 value_of_spring;
    i32 value_of_well;
};

static void convertLegacyCampaignHero(hero& newHero,
                                      const t_old_hero& oldHero)
{
    newHero.id = oldHero.id;
    newHero.playerOwner = oldHero.playerOwner;
    strcpy(newHero.name, oldHero.name);
    newHero.hero_class = oldHero.hero_class;
    newHero.portrait = oldHero.portrait;
    newHero.last_magic_school_level = oldHero.last_magic_school_level;
    newHero.experience = oldHero.experience;
    newHero.Level = oldHero.Level;
    newHero.iLevelSeed = oldHero.iLevelSeed;
    newHero.lastWisdom = oldHero.lastWisdom;
    newHero.heroArmy = oldHero.heroArmy;
    memcpy(newHero.SSLevel, oldHero.SSLevel, sizeof(newHero.SSLevel));
    memcpy(newHero.SSOrder, oldHero.SSOrder, sizeof(newHero.SSOrder));
    newHero.numSSs = oldHero.numSSs;

    // Retail bug: the last iteration reads the first backpack item as
    // equipment for the fifth misc slot. Old heroes had only 18 slots.
    for (i32 equippedSlot = 0; equippedSlot < kNumArtifactSlots; ++equippedSlot) {
        type_artifact artifact = oldHero.equipped[equippedSlot];
        if (artifact.type != eArtifactNone)
            newHero.equip_artifact(artifact, TArtifactSlot(equippedSlot));
    }
    i32 index;
    for (index = 0; index < HERO_BACKPACK_CAPACITY; ++index) {
        type_artifact artifact = oldHero.backpack[index];
        if (artifact.type != eArtifactNone)
            newHero.add_to_backpack(artifact, index);
    }
    for (index = 0; index < kNumSpells; ++index) {
        if (oldHero.in_spellbook[index])
            newHero.AddSpell(index);
    }
    for (index = 0; index < kNumPrimarySkills; ++index)
        newHero.SetPrimarySkill(index, oldHero.stats[index]);
}

enum TCarryOverPoolNumber {
    e_pool_1 = 0,
    e_pool_2 = 1,
    e_pool_choice = 2,
    e_pool_both = 3
};

// The reader copies all five bytes straight from an old save.
struct LegacyCampaignArtifactRequirement {
    TArtifact artifact;
    i8 guard_bit;
};

struct LegacyCampaignMapTraits {
    i32 exp_cap;
    i8 num_incoming_heroes;
    i8 num_outgoing_heroes;
    TCarryOverPoolNumber incoming_hero_pool;
    TCarryOverPoolNumber outgoing_hero_pool;
    LegacyCampaignArtifactRequirement artifact_req[2];
    i8 starting_position[2];
    i8 difficulty;
};

struct t_old_campaign {
    enum { CAMPAIGN_SLOTS = 8, MAP_SLOTS = 32, POOL_COUNT = 2 };

    t_old_campaign() {}

    i8 iCurMap;
    i8 iCurrentCampaign;
    bool bIsCheater;
    u8 bSecretActive;
    u8 bCustomCampaign;
    i32 NumMapRegions;
    char CampaignFilename[61];
    u8 bScenarioChoosable[CAMPAIGN_SLOTS];
    u8 bMapChoosable[MAP_SLOTS];
    bool bMapWon[CAMPAIGN_SLOTS][MAP_SLOTS];
    i16 iCurDays[CAMPAIGN_SLOTS][MAP_SLOTS];
    i16 score[CAMPAIGN_SLOTS][MAP_SLOTS];
    // The reader promotes only seven of these eight completion flags.
    bool bCampaignCompleted[CAMPAIGN_SLOTS];
    i32 briefing_choice;
    LegacyCampaignMapTraits map_traits[CAMPAIGN_SLOTS][MAP_SLOTS];
    LegacyCampaignArtifactRequirement carryover_artifact;
    t_old_hero carryover_pool[POOL_COUNT][kMaxHeroesPerPlayer];
    i8 carryover_pool_size[POOL_COUNT];
    i8 assigned_carryover[kMaxHeroesPerPlayer];
};
#pragma pack(pop)
} // namespace

// Saves before version 28 contain a single fixed-size record. Newer
// saves count the scenarios, the paired hero and artifact pools, and
// finally the assigned heroes.
bool t_campaign_state::read(TAbstractFile* infile, i32 saveVersion)
{
    const bool check = Era::installed();
    i32 i;
    i32 inner;
    m_mapScores.clear();
    carryover_pool.clear();

    if (saveVersion < SAVE_FORMAT_EXTENDED_AB) {
        t_old_campaign saved;
        const u32 bytes = infile->read(&saved, sizeof(saved));
        // The fixed record has room for 32 scores. Its conversion table
        // covers only the original seven campaigns and four maps each.
        if (check && (bytes != sizeof(saved) || u32(saved.iCurrentCampaign) >= CAMPAIGN_AB ||
                      u32(saved.NumMapRegions) > sizeof(g_legacyCampaignScenarioIndices[0]) / sizeof(i32) ||
                      u32(saved.iCurMap) >= u32(saved.NumMapRegions) ||
                      !memchr(saved.CampaignFilename, 0, sizeof(saved.CampaignFilename))))
            return false;

        bIsCheater = saved.bIsCheater;
        NumMapRegions = -1;
        iCurMap = saved.iCurMap;
        iCurrentCampaign = saved.iCurrentCampaign;
        m_crossoverArrayIndex = 0;
        briefing_choice = saved.briefing_choice;
        CampaignFilename = saved.CampaignFilename;
        bSecretActive = false;

        memset(bCampaignCompleted, 0, sizeof(bCampaignCompleted));
        // Promote the seven built-in campaigns from the old eight-slot array.
        for (i = 0; i < CAMPAIGN_AB; ++i)
            bCampaignCompleted[i] = saved.bCampaignCompleted[i];

        m_mapScores.resize(saved.NumMapRegions);
        for (i = 0; i < saved.NumMapRegions; ++i) {
            t_scenario_state& scenario = m_mapScores[i];
            scenario.m_days = saved.iCurDays[iCurrentCampaign][i];
            scenario.m_index = g_legacyCampaignScenarioIndices[iCurrentCampaign][i];
            scenario.m_score = saved.score[iCurrentCampaign][i];
            scenario.m_completed = saved.bMapWon[iCurrentCampaign][i];
        }

        carryover_pool.resize(t_old_campaign::POOL_COUNT);
        carryover_artifact.resize(t_old_campaign::POOL_COUNT);

        for (i = 0; i < t_old_campaign::POOL_COUNT; ++i) {
            std::vector<hero>& heroPool = carryover_pool[i];
            if (check && u32(saved.carryover_pool_size[i]) > kMaxHeroesPerPlayer)
                return false;
            heroPool.resize(saved.carryover_pool_size[i]);

            for (inner = 0;
                 inner < saved.carryover_pool_size[i]; ++inner) {
                const t_old_hero& source = saved.carryover_pool[i][inner];
                if (check && (u32(source.id) >= kNumHeroes ||
                              source.portrait >= kNumHeroPortraits ||
                              !memchr(source.name, 0, sizeof(source.name))))
                    return false;
                convertLegacyCampaignHero(heroPool[inner], source);
            }
        }
        return true;
    }

    bIsCheater = read_uchar(infile) != 0;
    if (saveVersion >= SAVE_FORMAT_SECRET_CAMPAIGN) {
        bSecretActive = read_uchar(infile) != 0;
    } else {
        // Unreachable.
        // Saves before version 28 already returned above.
        bSecretActive = false;
    }
    iCurMap = read_uchar(infile);
    iCurrentCampaign = read_uchar(infile);
    if (saveVersion < SAVE_FORMAT_EXPANDED_CAMPAIGN_LIST
            && iCurrentCampaign == PRE36_CUSTOM_CAMPAIGN)
        iCurrentCampaign = CAMPAIGN_CUSTOM;
    if (check && u32(iCurrentCampaign) > CAMPAIGN_CUSTOM)
        return false;
    NumMapRegions = read_char(infile);
    m_crossoverArrayIndex = read_char(infile);
    briefing_choice = read_char(infile);

    CampaignFilename = read_string32(infile);
    if (saveVersion >= SAVE_FORMAT_EXPANDED_CAMPAIGN_LIST) {
        infile->read(bCampaignCompleted, sizeof(bCampaignCompleted));
    } else {
        infile->read(bCampaignCompleted, PRE36_CAMPAIGN_COUNT);
        std::fill(bCampaignCompleted + PRE36_CAMPAIGN_COUNT,
                  bCampaignCompleted + sizeof(bCampaignCompleted), false);
    }

    i32 count = read_uchar(infile);
    i32 size;
    m_mapScores.resize(count);
    for (i = 0; i < count; ++i)
        m_mapScores[i].read(infile);

    count = read_uchar(infile);
    if (check) {
        // Several scores can share one pool. Only -1 means no pool.
        if (m_crossoverArrayIndex < -1 || m_crossoverArrayIndex >= count)
            return false;
        for (i = 0; i < m_mapScores.size(); ++i)
            if (m_mapScores[i].m_index < -1 || m_mapScores[i].m_index >= count)
                return false;
    }
    carryover_pool.resize(count);
    carryover_artifact.resize(count);

    for (i = 0; i < count; ++i) {
        std::vector<hero>& heroPool = carryover_pool[i];
        size = read_uchar(infile);
        heroPool.resize(size);
        for (inner = 0; inner < size; ++inner) {
            // DoPreLoadCustomization reserves each returning ID before
            // any live hero exists. The briefing uses the portrait first.
            hero& h = heroPool[inner];
            const i32 result = h.load(infile, saveVersion);
            if (check && (result < 0 || u32(h.id) >= kNumHeroes || h.portrait >= kNumHeroPortraits))
                return false;
        }

        std::vector<type_artifact>& artifactPool = carryover_artifact[i];
        size = read_ushort(infile);
        artifactPool.resize(size);
        for (inner = 0; inner < size; ++inner) {
            artifactPool[inner].type =
                TArtifact(read_short(infile));
            artifactPool[inner].spell = SpellID(read_short(infile));
        }
    }

    count = read_uchar(infile);
    assigned_carryover.resize(count);
    for (i = 0; i < count; ++i)
        assigned_carryover[i] = THeroID(read_short(infile));
    return true;
}

// The outer pool count covers both vectors. Hero counts use a byte,
// artifact counts use a word, and assigned hero IDs use signed words.
void t_campaign_state::write(TAbstractFile* outfile)
{
    u32 index;
    u32 inner;

    write_uchar(outfile, bIsCheater);
    write_uchar(outfile, bSecretActive);
    write_uchar(outfile, iCurMap);
    write_uchar(outfile, iCurrentCampaign);
    write_char(outfile, NumMapRegions);
    write_char(outfile, m_crossoverArrayIndex);
    write_char(outfile, briefing_choice);

    write_string32(outfile, CampaignFilename);
    outfile->write(bCampaignCompleted, sizeof(bCampaignCompleted));

    write_uchar(outfile, m_mapScores.size());
    for (index = 0; index < m_mapScores.size(); ++index)
        m_mapScores[index].write(outfile);

    write_uchar(outfile, carryover_pool.size());
    for (index = 0; index < carryover_pool.size(); ++index) {
        std::vector<hero>& heroPool = carryover_pool[index];
        write_uchar(outfile, heroPool.size());
        for (inner = 0; inner < heroPool.size(); ++inner)
            heroPool[inner].save(outfile);

        std::vector<type_artifact>& artifactPool = carryover_artifact[index];
        write_ushort(outfile, artifactPool.size());
        for (inner = 0; inner < artifactPool.size(); ++inner) {
            write_short(outfile, artifactPool[inner].type);
            write_short(outfile, artifactPool[inner].spell);
        }
    }

    write_uchar(outfile, assigned_carryover.size());
    for (inner = 0; inner < assigned_carryover.size(); ++inner)
        write_short(outfile, assigned_carryover[inner]);
}

i32 t_campaign_state::get_score() const
{
    i32 totalScore = 0;
    i32 numScores = 0;

    for (u32 i = 0; i < m_mapScores.size(); ++i) {
        if (m_mapScores[i].m_completed && m_mapScores[i].m_score >= 0) {
            totalScore += m_mapScores[i].m_score;
            ++numScores;
        }
    }

    if (!numScores)
        return 0;
    return ((totalScore + numScores / 2) / numScores) * 5;
}

i32 t_campaign_state::get_total_time() const
{
    i32 totalTime = 0;

    for (u32 i = 0; i < m_mapScores.size(); ++i) {
        if (m_mapScores[i].m_completed)
            totalTime += m_mapScores[i].m_days;
    }

    return totalTime;
}

void t_campaign_state::start_scenario(i32 option)
{
    briefing_choice = option;
    assigned_carryover.clear();
    if (iCurrentCampaign == CAMPAIGN_GOOD1
        && iCurMap == GAME_SCENARIO_2)
        gpGame->sSetup.alignment[ALIGNMENT_PLAYER] = eTownInferno;
    if (iCurrentCampaign == CAMPAIGN_EVIL1
        && iCurMap == GAME_SCENARIO_2) {
        switch (option) {
        case BRIEFING_CHOICE_FIRST:
            gpGame->sSetup.alignment[ALIGNMENT_PLAYER] = eTownInferno;
            break;
        case BRIEFING_CHOICE_SECOND:
            gpGame->sSetup.alignment[ALIGNMENT_PLAYER] = eTownDungeon;
            break;
        }
    }
}
