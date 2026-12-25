// Campaign files, scenario bonuses and progress between maps.
#include "va.h"

#include <fstream>
#include "text.h"

#include <algorithm>
#ifdef _WIN32
#include <direct.h>
#endif
#include <string.h>
#include <strstream>

#include "includes.h"
#include "soundmgr.h"
#include "bitset_iterator.h"
#include "terrain.h"
#include "hero.h"
#include "abstractfile.h"

namespace {

// Let the campaign reader treat a stream buffer as a file.
//
// Evidence: The SoD jumps for both virtuals and the constructor and destructor
// fit CustomCampaign.cpp's anonymous namespace. It precedes the private
// records in customcampaign.h. MapDoc.cpp has its own adapter.
class TStreamBufFile : public TAbstractFile {
public:
    TStreamBufFile(std::streambuf* newBuffer) : m_buffer(newBuffer) {}
    virtual unsigned int read(void* data, unsigned int size);
    virtual unsigned int write(const void* data, unsigned int size);

    std::streambuf* m_buffer;  // +4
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
#include "creaturetype.h"
#include "font.h"
#include "game.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "misc.h"
#include "prefs.h"
#include "resourcemanager.h"
#include "sample.h"
#include "smackmgr.h"
#include "sskilltraits.h"
#include "textresource.h"
#include "town.h"
#include "winmgr.h"

// The event building index is remapped before this lookup.
DATA(0x006755b8) const char* g_campaignBuildingIconNames[kNumTownTypes][MAX_BUILDING_TYPE] = {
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
    // "BoTHall1.pcx", "BoTCastW.pcx" and "BoTGrail.pcx".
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
DATA(0x0063d734) const int g_campaignVideoIds[CAMPAIGN_MOVIE_COUNT] = { 38, 39, 40, 45, 46, 47, 41, 42, 43, 48, 49, 50, 51, 55, 62, 56, 57, 58, 52, 53, 54, 59, 60, 61, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 102, 103, 104, 105, 106, 107, 113, 114, 115, 116, 117, 97, 98, 99, 100, 101, 108, 109, 110, 111, 112, 118, 119, 120, 121, 122, 136, 137, 138, 139, 140, 123, 124, 125, 126, 127, 128, 129, 130, 131, 132, 133, 134, 135 };
DATA(0x00675be8) char* CampaignVoice[CAMPAIGN_MOVIE_COUNT] = { "g1a", "g1b", "g1c", "e1a", "e1b", "e1c", "n1a", "n1b", "n1c_d", "g2a", "g2b", "g2c", "g2d", "e2a", "e2Ae", "e2b", "e2c", "e2d", "g3a", "g3b", "g3c", "s1a", "s1b", "s1c", "ABvoAB1", "ABvoAB2", "ABvoAB3", "ABvoAB4", "ABvoAB5", "ABvoAB6", "ABvoAB7", "ABvoAB8", "ABvoAB9", "ABvoDB1", "ABvoDB2", "ABvoDB3", "ABvoDB4", "ABvoDB5", "ABvoDS1", "ABvoDS2", "ABvoDS3", "ABvoDS4", "ABvoDS5", "ABvoFL1", "ABvoFL2", "ABvoFL3", "ABvoFL4", "ABvoFL5", "ABvoFW1", "ABvoFW2", "ABvoFW3", "ABvoFW4", "ABvoFW5", "ABvoPF1", "ABvoPF2", "ABvoPF3", "ABvoPF4", "H3x2BBa", "H3x2BBb", "H3x2BBc", "H3x2BBd", "H3x2BBe", "H3x2BBf", "H3x2ELa", "H3x2ELb", "H3x2ELc", "H3x2ELd", "H3x2ELe", "H3x2HSa", "H3x2HSb", "H3x2HSc", "H3x2HSd", "H3x2HSe", "H3x2NBa", "H3x2NBb", "H3x2NBc", "H3x2NBd", "H3x2NBe", "H3x2RNa", "H3x2RNb", "H3x2RNc", "H3x2RNd", "H3x2RNe", "H3x2SPa", "H3x2SPb", "H3x2SPc", "H3x2SPd", "H3x2SPe", "H3x2UAa", "H3x2UAb", "H3x2UAc", "H3x2UAd", "H3x2UAe", "H3x2UAf", "H3x2UAg", "H3x2UAh", "H3x2UAi", "H3x2UAj", "H3x2UAk", "H3x2UAl", "H3x2UAm" };

// Pool indices for the seven original campaigns in old saves.
//
// Evidence: Windows 0x63d8c8 and Mac 0x2a4698 agree.
DATA(0x0063d8c8) static const int g_legacyCampaignScenarioIndices[CAMPAIGN_AB][4] = {
    {0, 0, 0, 0},
    {0, 0, 0, 0},
    {0, 1, 0, 0},
    {0, 0, 0, 0},
    {0, 1, 0, 0},
    {0, 0, 0, 0},
    {0, 0, 0, 0}
};

// Copying primary skills temporarily swaps the slots before the catapult.
static const int g_crossoverPrimaryArtifactSlots = eArtifactSlotWarMachine4;
static const int g_mutareCrossoverSkillBonus = 4;
static const int g_xeronCrossoverPatrolRadius = 10;

// Movie 17 and every movie from 24 onward except 69 begin 100 pixels lower.
// Only movie 100 plays without looping.
//
// Evidence: entry 100 selects SmackOptions row 135 (H3x2_UAm)
// through g_campaignVideoIds. VideoOpen forwards the loop argument
// to either decoder.
static const int g_campaignVideoLowered = 0x11;
static const int g_campaignVideoFirstLowered = 0x18;
static const int g_campaignVideoRaised = 0x45;
static const int g_campaignVideoLoweredY = 100;
static const int g_campaignVideoNoLoop = 100;
// The subtitle strip's scroll margin and colour.
static const int g_campaignSubtitleScrollMargin = 0x4d;
static const int g_campaignSubtitleColor = 0x11f;
static const int g_campaignLingerMs = 3000;
static const int g_campaignVideoLingerMs = 5000;

namespace {

VA(0x00483f10, 0x17)
MAC_ADDRESS(0x091bfc, 0x30)
unsigned int TStreamBufFile::read(void* data, unsigned int size)
{
    return m_buffer->sgetn(static_cast<char*>(data), size);
}

VA(0x00483f30, 0x17)
MAC_ADDRESS(0x091c2c, 0x30)
unsigned int TStreamBufFile::write(const void* data, unsigned int size)
{
    return m_buffer->sputn(static_cast<const char*>(data), size);
}

// Evidence: Dreamcast and Android take a hero pointer. The SoD jump at 0x4ec530
// admits a private function taking the comparator's const reference.
VA(0x00483f50, 0x26)
DC_ADDRESS(0x0a8ba0, 0xcc)
MAC_ADDRESS(0x091c5c, 0xdc)
OD_ADDRESS(0x4ec530, 0x5a)
DC_LOC(3275, 11)  // game.cpp
int hero_power(const hero& this_hero)
{
    int pri_skill = this_hero.get_primary_skill_total();
    int sec_skill = 0;
    for (int skill = 0; skill < kNumSecSkills; ++skill)
        sec_skill += this_hero.SSLevel[skill];
    return pri_skill + sec_skill;
}

class f_compare_heroes {
public:
    bool operator()(const hero& lhs, const hero& rhs);
};

// Rank by power, then experience, then hero ID, highest first.
//
// Evidence: Dreamcast's qsort comparator at 0xa8c6c stops after experience.
VA(0x00483f80, 0x9B)
MAC_ADDRESS(0x091d38, 0xbc)  // retained written predicate; score/experience/hero-id ordering
OD_ADDRESS(0x4ec5a0, 0x8a)
bool f_compare_heroes::operator()(const hero& lhs, const hero& rhs)
{
    int leftValue = hero_power(lhs);
    int rightValue = hero_power(rhs);
    if (leftValue != rightValue)
        return leftValue > rightValue;
    leftValue += lhs.experience;
    rightValue += rhs.experience;
    if (leftValue != rightValue)
        return leftValue > rightValue;
    return lhs.id > rhs.id;
}

}  // namespace

// Evidence: Mac emits this destructor after f_compare_heroes. The Windows deleting
// wrapper precedes t_start_spell_bonus::read.
VA(0x00485370, 0x7)
MAC_ADDRESS(0x091df4, 0x48)
OD_ADDRESS(0x4ec650, 0x1c)
t_start_bonus::~t_start_bonus()
{
}

VA_COMPGEN(0x00484020, 0x23, SCALAR_DELETING_DTOR, t_start_bonus)

// The strongest-hero choice keeps the first hero in a tie. The
// generated-hero choice uses the first entry in the player's list.
VA(0x004840d0, 0x155)
MAC_ADDRESS(0x091e3c, 0x158)
OD_ADDRESS(0x4ec870, 0x105)
static hero* getCampaignBonusHero(int heroSelector, int whichPlayer)
{
    hero* result = NULL;
    playerData* player = &gpGame->player[whichPlayer];
    switch (heroSelector) {
    case kMostPowerfulHero: {
        for (int heroIndex = 0; heroIndex < player->numHeroes; ++heroIndex) {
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
    result = gpGame->GetHero(heroSelector);
    if (result->playerOwner != whichPlayer)
        return NULL;
    return result;
}

// Evidence: The empty update hook folds with the other one-argument no-ops.
VA(0x00485d80, 0x3)
MAC_ADDRESS(0x091f94, 0x4)
void t_start_bonus::update(TTownType)
{
}

VA(0x00484050, 0x3D)
MAC_ADDRESS(0x091f98, 0x84)
OD_ADDRESS(0x4ec6f0, 0x41)
void t_start_spell_bonus::read(TAbstractFile* file)
{
    m_hero = read_short(file);
    m_spell = read_uchar(file);
}

// Among the starting bonuses, only buildings use bitmap images.
// Spells and the other bonuses select a sprite frame.
MAC_ADDRESS(0x09201c, 0x8)
bool t_start_spell_bonus::bonus_is_bitmap() const
{
    return false;
}

VA(0x00484090, 0x6)
MAC_ADDRESS(0x092024, 0x8)
const char* t_start_spell_bonus::get_bonus_image_name() const
{
    return DATA_COMPGEN(0x00677248, spellBonusDefName, "SpellBon.def");
}

// Evidence: The spell and artifact frame getters have ordinary definitions in SoD
// and on Mac. Windows folds them at 0x557900 with GetAbortPopupMsg.
// In-class copies fold at 0x4e64f0 instead.
MAC_ADDRESS(0x09202c, 0x8)
int t_start_spell_bonus::get_bonus_frame() const
{
    return m_spell;
}

VA(0x004840a0, 0x25)
MAC_ADDRESS(0x092034, 0x40)
void t_start_spell_bonus::give_bonus(int whichPlayer)
{
    hero* target = getCampaignBonusHero(m_hero, whichPlayer);
    if (target == NULL)
        return;
    target->AddSpell(m_spell);
}

VA(0x00484230, 0x46)
MAC_ADDRESS(0x092074, 0x70)
OD_ADDRESS(0x4ec9c0, 0x5c)
std::string t_start_spell_bonus::get_right_click_text() const
{
    return format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_ITEM_FORMAT], akSpellTraits[m_spell].m_name);
}

VA(0x00484280, 0x46)
MAC_ADDRESS(0x0920e4, 0x70)
OD_ADDRESS(0x4eca40, 0x5c)
std::string t_start_spell_scroll_bonus::get_right_click_text() const
{
    return format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_SCROLL_FORMAT], akSpellTraits[m_spell].m_name);
}

VA(0x004842d0, 0x3B)
MAC_ADDRESS(0x092154, 0x58)
void t_start_spell_scroll_bonus::give_bonus(int whichPlayer)
{
    hero* target = getCampaignBonusHero(m_hero, whichPlayer);
    if (target == NULL)
        return;
    // The campaign stores the spell ID for the scroll in one unsigned byte.
    type_artifact scroll(static_cast<SpellID>(m_spell) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */);
    target->GiveArtifact(scroll, false, false);
}

// Two Restoration of Erathia scenarios send the bonus straight to
// a town of the creature's faction when the player owns one.
VA(0x00484310, 0x1D5)
MAC_ADDRESS(0x0921ac, 0x218)
void t_start_creature_bonus::give_bonus(int whichPlayer)
{
    playerData* player = &gpGame->player[whichPlayer];
    int i;
    t_campaign_state* campaign = &gpGame->sCampaign;
    town* garrison;
    if ((campaign->getCurrentCampaign() == CAMPAIGN_GOOD2 &&
         campaign->get_scenario_id() == GAME_SCENARIO_0) ||
        (campaign->getCurrentCampaign() == CAMPAIGN_GOOD3 &&
         campaign->get_scenario_id() == GAME_SCENARIO_1)) {
        TTownType faction = gpGame->get_creature_alignment(TCreatureType(m_creature));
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

VA(0x004844f0, 0x51)
MAC_ADDRESS(0x0923c4, 0xb8)
OD_ADDRESS(0x4ecde0, 0x56)
void t_start_creature_bonus::read(TAbstractFile* file)
{
    m_hero = read_short(file);
    m_creature = read_short(file);
    m_count = read_ushort(file);
}

MAC_ADDRESS(0x09247c, 0x8)
bool t_start_creature_bonus::bonus_is_bitmap() const
{
    return false;
}

VA(0x00484550, 0x6)
MAC_ADDRESS(0x092484, 0x8)
const char* t_start_creature_bonus::get_bonus_image_name() const
{
    return "twcrport.def";
}

VA(0x00484560, 0x7)
MAC_ADDRESS(0x09248c, 0xc)
OD_ADDRESS(0x4ecec0, 0x1c)
int t_start_creature_bonus::get_bonus_frame() const
{
    return m_creature + CREATURE_PORTRAIT_FIRST_FRAME;
}

VA(0x00484570, 0x7A)
MAC_ADDRESS(0x092498, 0xac)
std::string t_start_creature_bonus::get_right_click_text() const
{
    return format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_QUANTITY_FORMAT], m_count,
                         GetArmyName(m_creature, m_count));
}

VA(0x004845f0, 0x24)
MAC_ADDRESS(0x092544, 0x4c)
OD_ADDRESS(0x4ecf70, 0x2c)
void t_start_building_bonus::read(TAbstractFile* file)
{
    m_building = read_uchar(file);
}

VA(0x00484620, 0x3)
MAC_ADDRESS(0x092590, 0x8)
bool t_start_building_bonus::bonus_is_bitmap() const
{
    return true;
}

VA(0x00484630, 0x17)
MAC_ADDRESS(0x092598, 0x20)
OD_ADDRESS(0x4ecfd0, 0x2c)
const char* t_start_building_bonus::get_bonus_image_name() const
{
    return g_campaignBuildingIconNames[m_town][m_building];
}

VA(0x00484650, 0x146)
MAC_ADDRESS(0x0925b8, 0x1d0)
void t_start_building_bonus::give_bonus(int whichPlayer)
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
        for (int townIndex = 0; townIndex < player->numTowns; ++townIndex) {
            target = gpGame->GetTown(player->towns[townIndex]);
            target->BuildBuilding(m_building, false, false);
        }
        return;
    }
    if (slot->m_hasMainTown) {
        int townId = gpGame->GetTownId(slot->CastleLoc.x, slot->CastleLoc.y,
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

// Evidence: Mac 0x92788 and the SoD object place this after give_bonus.
// Its ordinary Windows copy folds at 0x5ff8d0.
MAC_ADDRESS(0x092788, 0x8)
int t_start_building_bonus::get_bonus_frame() const
{
    return 0;
}

VA(0x004847a0, 0x3C)
MAC_ADDRESS(0x092790, 0x70)
std::string t_start_building_bonus::get_right_click_text() const
{
    return format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_ITEM_FORMAT],
                         GetBuildingName(m_town, m_building));
}

VA(0x004847e0, 0x22)
MAC_ADDRESS(0x092800, 0x28)
void t_start_building_bonus::update(TTownType town)
{
    m_town = town;
    m_building = g_eventBuildingIds[m_town][m_building];
}

MAC_ADDRESS(0x092828, 0x8)
bool t_start_artifact_bonus::bonus_is_bitmap() const
{
    return false;
}

VA(0x00484810, 0x6)
MAC_ADDRESS(0x092830, 0x8)
const char* t_start_artifact_bonus::get_bonus_image_name() const
{
    return DATA_COMPGEN(0x00677258, artifactBonusDefName, "ArtifBon.def");
}

MAC_ADDRESS(0x092838, 0x8)
int t_start_artifact_bonus::get_bonus_frame() const
{
    return m_artifact;
}

VA(0x00484820, 0x40)
MAC_ADDRESS(0x092840, 0x6c)
OD_ADDRESS(0x4ed360, 0x58)
std::string t_start_artifact_bonus::get_right_click_text() const
{
    return format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_ITEM_FORMAT],
                         akArtifactTraits[m_artifact].m_name);
}

VA(0x00484860, 0x3B)
MAC_ADDRESS(0x0928ac, 0x58)
void t_start_artifact_bonus::give_bonus(int whichPlayer)
{
    hero* target = getCampaignBonusHero(m_hero, whichPlayer);
    if (target == NULL)
        return;
    // Evidence: SoD 0x4ed3d0 stores the ID separately before constructing the
    // artifact. The file reader widened it from a signed word.
    TArtifact id = static_cast<TArtifact>(m_artifact) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
    type_artifact granted(id);
    target->GiveArtifact(granted, false, false);
}

VA(0x004848a0, 0x38)
MAC_ADDRESS(0x092904, 0x8c)
OD_ADDRESS(0x4ed440, 0x3f)
void t_start_artifact_bonus::read(TAbstractFile* file)
{
    m_hero = read_short(file);
    m_artifact = read_short(file);
}

MAC_ADDRESS(0x092990, 0x8)
bool t_start_primary_skill_bonus::bonus_is_bitmap() const
{
    return false;
}

VA(0x004848e0, 0x6)
MAC_ADDRESS(0x092998, 0x8)
const char* t_start_primary_skill_bonus::get_bonus_image_name() const
{
    return DATA_COMPGEN(0x00677268, primarySkillBonusDefName, "PSkilBon.def");
}

// Keep the first largest positive bonus. Use frame zero if there is none.
VA(0x004848f0, 0x1E)
MAC_ADDRESS(0x0929a0, 0x6c)
OD_ADDRESS(0x4ed4d0, 0x60)
int t_start_primary_skill_bonus::get_bonus_frame() const
{
    int skill;
    int best = 0;
    int bestValue = 0;
    for (skill = 0; skill < kNumPrimarySkills; ++skill) {
        if (m_skills[skill] > bestValue) {
            bestValue = m_skills[skill];
            best = skill;
        }
    }
    return best;
}

VA(0x00484910, 0x275)
MAC_ADDRESS(0x092a0c, 0x19c)
OD_ADDRESS(0x4ed550, 0x1b4)
std::string t_start_primary_skill_bonus::get_right_click_text() const
{
    std::string list;
    int stat;
    int remaining = 0;
    for (stat = 0; stat < kNumPrimarySkills; ++stat)
        if (m_skills[stat] > 0)
            ++remaining;
    for (stat = 0; stat < kNumPrimarySkills; ++stat) {
        if (m_skills[stat] > 0) {
            list += format_string(
                DATA_COMPGEN(0x00677278, primarySkillBonusFormat, "+%d %s"),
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
VA(0x00484b90, 0x5D)
MAC_ADDRESS(0x092ba8, 0xf0)  // anchor-vtable (0x63da00+0x14), retail-only
void t_start_primary_skill_bonus::give_bonus(int whichPlayer)
{
    hero* target = getCampaignBonusHero(m_hero, whichPlayer);
    if (target == NULL)
        return;
    for (int stat = 0; stat < kNumPrimarySkills; ++stat)
        target->SetPrimarySkill(stat, target->GetPrimarySkill(stat) + m_skills[stat]);
}

VA(0x00484bf0, 0x31)
MAC_ADDRESS(0x092c98, 0x7c)
OD_ADDRESS(0x4ed810, 0x3e)
void t_start_primary_skill_bonus::read(TAbstractFile* file)
{
    m_hero = read_short(file);
    file->read(m_skills, sizeof(m_skills));
}

MAC_ADDRESS(0x092d14, 0x8)
bool t_start_secondary_skill_bonus::bonus_is_bitmap() const
{
    return false;
}

VA(0x00484c30, 0x6)
MAC_ADDRESS(0x092d1c, 0x8)
const char* t_start_secondary_skill_bonus::get_bonus_image_name() const
{
    return DATA_COMPGEN(0x00677280, secondarySkillBonusDefName, "SSkilBon.def");
}

// SSkilBon.def starts with Basic Pathfinding at frame zero.
VA(0x00484c40, 0xE)
MAC_ADDRESS(0x092d24, 0x18)
OD_ADDRESS(0x4ed8a0, 0x26)
int t_start_secondary_skill_bonus::get_bonus_frame() const
{
    return m_skill * kNumMasteries + m_level - 1;
}

VA(0x00484c50, 0x4B)
MAC_ADDRESS(0x092d3c, 0x80)
OD_ADDRESS(0x4ed8d0, 0x66)
std::string t_start_secondary_skill_bonus::get_right_click_text() const
{
    return format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_SKILL_FORMAT],
                         gSecondarySkillLevels[m_level - 1],
                         akSSkillTraits[m_skill].m_name);
}

// GiveSS claims a slot only when learning a new skill. A higher
// existing level is kept.
VA(0x00484ca0, 0x4F)
MAC_ADDRESS(0x092dbc, 0x6c)
void t_start_secondary_skill_bonus::give_bonus(int whichPlayer)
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

VA(0x00484cf0, 0x56)
MAC_ADDRESS(0x092e28, 0xa8)
OD_ADDRESS(0x4eda10, 0x58)
void t_start_secondary_skill_bonus::read(TAbstractFile* file)
{
    m_hero = read_short(file);
    m_skill = read_uchar(file);
    m_level = read_uchar(file);
}

VA(0x00484d50, 0x3)
MAC_ADDRESS(0x092ed0, 0x8)
bool t_start_resource_bonus::bonus_is_bitmap() const
{
    return false;
}

VA(0x00484d60, 0x6)
MAC_ADDRESS(0x092ed8, 0x8)
const char* t_start_resource_bonus::get_bonus_image_name() const
{
    return DATA_COMPGEN(0x00677290, resourceBonusDefName, "BoRes.def");
}

VA(0x00484d70, 0x15)
MAC_ADDRESS(0x092ee0, 0x24)
int t_start_resource_bonus::get_bonus_frame() const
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
VA(0x00484d90, 0x8E)
MAC_ADDRESS(0x092f04, 0xd4)
OD_ADDRESS(0x4edb10, 0xd4)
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

VA(0x00484e20, 0xDE)
MAC_ADDRESS(0x092fd8, 0xc4)
OD_ADDRESS(0x4edc20, 0x133)
void t_start_resource_bonus::give_bonus(int whichPlayer)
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

VA(0x00484f00, 0x37)
MAC_ADDRESS(0x09309c, 0x84)
OD_ADDRESS(0x4edda0, 0x3c)
void t_start_resource_bonus::read(TAbstractFile* file)
{
    m_resource = read_char(file);
    m_amount = read_long(file);
}

// Evidence: The deleting wrapper and derived destructors inline the base vptr store.
VA(0x00484f40, 0x7)
MAC_ADDRESS(0x093120, 0x48)
OD_ADDRESS(0x4ede50, 0x1c)
t_scenario_start_options::~t_scenario_start_options()
{
}

VA_COMPGEN(0x00484f50, 0x23, SCALAR_DELETING_DTOR, t_scenario_start_options)

// Bonus and starting-hero choices use the latest pool when the map
// can carry something over. A crossover choice names its own pool.
VA(0x00484f80, 0x7F)
MAC_ADDRESS(0x093168, 0xc4)
OD_ADDRESS(0x4eded0, 0x4c)
int t_scenario_start_options::get_hero_pool_id(
    const t_scenario& scenario, int which) const
{
    if (scenario.has_carryover(get_start_position(which)))
        return gpGame->sCampaign.get_last_hero_pool_id();
    return -1;
}

// Only available scenarios reserve heroes. A list without a choice
// still checks the implicit player using the -1 sentinel.
VA(0x00485000, 0x8B)
MAC_ADDRESS(0x09322c, 0xd4)
OD_ADDRESS(0x4edfc0, 0x94)
bool t_scenario_start_options::uses_hero_pool(
    const t_scenario& scenario, int value) const
{
    if (!scenario.available())
        return false;

    int count = get_bonus_count();
    if (count == 0) {
        if (get_hero_pool_id(scenario, -1) == value)
            return true;
    } else {
        for (int choice = 0; choice < count; ++choice)
            if (get_hero_pool_id(scenario, choice) == value)
                return true;
    }
    return false;
}

// Only t_start_hero_options overrides the default.
VA(0x00485090, 0x6)
MAC_ADDRESS(0x093300, 0x8)
OD_ADDRESS(0x4ee080, 0x18)
THeroID t_scenario_start_options::get_start_hero(int which) const
{
    return eHeroNone;
}

VA(0x004850a0, 0x8E)
MAC_ADDRESS(0x093308, 0xd0)
OD_ADDRESS(0x4ee0a0, 0xbc)
t_bonus_options::~t_bonus_options()
{
    for (unsigned int i = 0; i < m_bonuses.size(); ++i)
        delete m_bonuses[i];
}

VA_COMPGEN(0x00485130, 0x21, SCALAR_DELETING_DTOR, t_bonus_options)

VA(0x00485160, 0x13)
MAC_ADDRESS(0x0933d8, 0x8)
int t_bonus_options::get_bonus_count() const
{
    return m_bonuses.size();
}

VA(0x00485180, 0x6)
MAC_ADDRESS(0x0933e0, 0x8)
OD_ADDRESS(0x4ee210, 0x1b)
int t_bonus_options::get_start_position(int which) const
{
    return m_player;
}

VA(0x00485190, 0x1B0)
MAC_ADDRESS(0x0933e8, 0x260)
OD_ADDRESS(0x4ee240, 0x309)
void t_bonus_options::read(TAbstractFile* file)
{
    int count;
    m_player = read_uchar(file);
    count = read_uchar(file);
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
        }
        // Retail bug: an unknown type leaves bonus uninitialized.
        // The game still calls its reader and appends the pointer.
        bonus->read(file);
        m_bonuses.push_back(bonus);
    }
}

// Evidence: All eight concrete bonus classes share this deleting wrapper on Windows.
VA_COMPGEN(0x00485340, 0x21, SCALAR_DELETING_DTOR, t_start_spell_bonus)
MAC_COMPGEN_ADDRESS(0x093648, 0x60, SCALAR_DELETING_DTOR, t_start_spell_bonus)

// Evidence: Mac retains a deleting entry for each class.
MAC_COMPGEN_ADDRESS(0x099c38, 0x60, IMPLICIT_DTOR, t_start_resource_bonus)
MAC_COMPGEN_ADDRESS(0x099c98, 0x60, IMPLICIT_DTOR, t_start_secondary_skill_bonus)
MAC_COMPGEN_ADDRESS(0x099cf8, 0x60, IMPLICIT_DTOR, t_start_primary_skill_bonus)
MAC_COMPGEN_ADDRESS(0x099d58, 0x60, IMPLICIT_DTOR, t_start_artifact_bonus)
MAC_COMPGEN_ADDRESS(0x099db8, 0x60, IMPLICIT_DTOR, t_start_building_bonus)
MAC_COMPGEN_ADDRESS(0x099e18, 0x60, IMPLICIT_DTOR, t_start_creature_bonus)
MAC_COMPGEN_ADDRESS(0x099e78, 0x6c, IMPLICIT_DTOR, t_start_spell_scroll_bonus)

VA(0x00485380, 0x32)
MAC_ADDRESS(0x0936a8, 0x58)
void t_bonus_options::setup_map(t_scenario& scenario)
{
    t_campaign_state* campaign = &gpGame->sCampaign;
    if (campaign->get_bonus_choice() < m_bonuses.size())
        m_bonuses[campaign->get_bonus_choice()]->give_bonus(m_player);
}

VA(0x004853c0, 0x46)
MAC_ADDRESS(0x093700, 0x8c)
OD_ADDRESS(0x4eec40, 0x6c)
void t_bonus_options::update(NewSMapHeader& header)
{
    for (unsigned int i = 0; i < m_bonuses.size(); ++i)
        m_bonuses[i]->update(header.PlayerSlotAttributes[m_player].m_mainTownType);
}

VA(0x00485410, 0x15)
MAC_ADDRESS(0x09378c, 0x38)
OD_ADDRESS(0x4eecd0, 0x34)
int t_bonus_options::get_bonus_frame(int which) const
{
    return m_bonuses[which]->get_bonus_frame();
}

VA(0x00485430, 0x15)
MAC_ADDRESS(0x0937c4, 0x38)
OD_ADDRESS(0x4eed20, 0x34)
bool t_bonus_options::bonus_is_bitmap(int which) const
{
    return m_bonuses[which]->bonus_is_bitmap();
}

VA(0x00485450, 0x15)
MAC_ADDRESS(0x0937fc, 0x38)
OD_ADDRESS(0x4eed70, 0x34)
const char* t_bonus_options::get_bonus_image_name(const t_campaign_state& campaign,
                                                 int which) const
{
    return m_bonuses[which]->get_bonus_image_name();
}

VA(0x00485470, 0x27)
MAC_ADDRESS(0x093834, 0x44)
OD_ADDRESS(0x4eedc0, 0x4a)
std::string t_bonus_options::get_right_click_text(t_campaign_header& campaign,
                                                 int which) const
{
    return m_bonuses[which]->get_right_click_text();
}

// Evidence: SoD 0x4eee20 stores the scenario, slot and pool separately and
// uses the const scenario lookup. The mutable lookup at 0x4ef220 is
// a different operation. A protected helper with the caller's campaign
// reference fits the jump at 4584 in 4583..4585.
MAC_ADDRESS(0x093878, 0x4c)
const hero* t_crossover_options::get_first_carryover_hero(
    const t_campaign_state& campaign, int which) const
{
    int scenario = m_choices[which].m_scenario;
    int slot = campaign.get_scenario(scenario).m_index;
    const std::vector<hero>& pool = campaign.get_hero_pool(slot);
    if (!pool.size())
        return NULL;
    return &pool[0];
}

// Evidence: SoD 0x4eef00 emits this before the count. Windows shares the
// starting-hero predicate.
VA(0x00485a30, 0x5)
MAC_ADDRESS(0x0938c4, 0x8)
bool t_crossover_options::bonus_is_bitmap(int which) const
{
    return true;
}

VA(0x004854a0, 0x12)
MAC_ADDRESS(0x0938cc, 0x8)
int t_crossover_options::get_bonus_count() const
{
    return m_choices.size();
}

VA(0x004854c0, 0x6E)
MAC_ADDRESS(0x0938d4, 0x48)
OD_ADDRESS(0x4eef50, 0x4a)
const char* t_crossover_options::get_bonus_image_name(const t_campaign_state& campaign,
                                                     int which) const
{
    const hero* first = get_first_carryover_hero(campaign, which);
    if (first == NULL)
        return "hpl000kn.pcx";
    return akHeroTraits[first->portrait].m_large_portrait_name;
}

// Evidence: Mac and SoD emit this out of line. Windows folds the two
// zero-frame getters at 0x4ec560.
MAC_ADDRESS(0x09391c, 0x8)
int t_crossover_options::get_bonus_frame(int which) const
{
    return 0;
}

// Show the last completed map to supply this pool. It can differ
// from the one named by the choice.
//
// Evidence: Mac 0x93974 and 0x93a58 retain get_pool_scenario and get_map_header.
// SoD 0x4eefd0 reuses the scenario index and returns the formatted
// text directly. A named result adds two string copies.
VA(0x00485530, 0x260)
MAC_ADDRESS(0x093924, 0x1cc)  // anchor-callee(t_campaign_header::Load 0x488880), retail-only
OD_ADDRESS(0x4eefd0, 0xf0)
std::string t_crossover_options::get_right_click_text(t_campaign_header& campaign,
                                                     int which) const
{
    t_campaign_state* currentCampaign = &gpGame->sCampaign;
    int scenario = m_choices[which].m_scenario;
    int slot = currentCampaign->get_scenario(scenario).m_index;
    scenario = currentCampaign->get_pool_scenario(slot);

    NewSMapHeader mapHeader;
    campaign.get_map_header(scenario, mapHeader);
    return format_string(
        (*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_MAP_HEROES_FORMAT],
        mapHeader.Name.c_str());
}

// A negative selection uses the first player's slot.
VA(0x00485790, 0x17)
MAC_ADDRESS(0x093af0, 0x20)
OD_ADDRESS(0x4ef100, 0x34)
int t_crossover_options::get_start_position(int which) const
{
    if (which < 0)
        which = 0;
    return m_choices[which].m_player;
}

VA(0x004857b0, 0x1F4)
MAC_ADDRESS(0x093b10, 0xc0)
OD_ADDRESS(0x4ef150, 0x68)
void t_crossover_options::read(TAbstractFile* file)
{
    int count;
    count = read_uchar(file);
    while (count--) {
        t_crossover_option choice;
        choice.m_player = read_uchar(file);
        choice.m_scenario = read_uchar(file);
        m_choices.push_back(choice);
    }
}

// Evidence: Mac and SoD put update first. Both ordinary definitions fold with
// t_start_bonus::update at 0x485d80 on Windows.
MAC_ADDRESS(0x093bd0, 0x4)
void t_crossover_options::update(NewSMapHeader& header)
{
}

MAC_ADDRESS(0x093bd4, 0x4)
void t_crossover_options::setup_map(t_scenario& scenario)
{
}

VA(0x004859b0, 0x24)
MAC_ADDRESS(0x093bd8, 0x34)
OD_ADDRESS(0x4ef220, 0x43)
int t_crossover_options::get_hero_pool_id(
    const t_scenario& scenario, int which) const
{
    int index = m_choices[which].m_scenario;
    return gpGame->sCampaign.get_scenario(index).m_index;
}

VA(0x004859e0, 0x44)
MAC_ADDRESS(0x093c0c, 0x90)
OD_ADDRESS(0x4ef280, 0x57)
bool t_crossover_options::uses_hero_pool(
    const t_scenario& scenario, int value) const
{
    for (unsigned int choice = 0; choice < m_choices.size(); ++choice)
        if (get_hero_pool_id(scenario, choice) == value)
            return true;
    return false;
}

MAC_ADDRESS(0x093c9c, 0x8)
bool t_start_hero_options::bonus_is_bitmap(int which) const
{
    return true;
}

VA(0x00485a40, 0x13)
MAC_ADDRESS(0x093ca4, 0x8)
int t_start_hero_options::get_bonus_count() const
{
    return m_choices.size();
}

VA(0x00485a60, 0x30)
MAC_ADDRESS(0x093cac, 0x3c)
const char* t_start_hero_options::get_bonus_image_name(const t_campaign_state& campaign,
                                                      int which) const
{
    THeroID heroId = m_choices[which].m_hero;
    if (heroId == eHeroNone)
        return "CBONN1A3.pcx";
    return akHeroTraits[m_choices[which].m_hero].m_large_portrait_name;
}

MAC_ADDRESS(0x093ce8, 0x8)
int t_start_hero_options::get_bonus_frame(int which) const
{
    return 0;
}

VA(0x00485a90, 0xBA)
MAC_ADDRESS(0x093cf0, 0xa4)
std::string t_start_hero_options::get_right_click_text(t_campaign_header& campaign, int which) const
{
    THeroID heroId = m_choices[which].m_hero;
    if (heroId == eHeroNone)
        return (*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_RANDOM_HERO];
    return format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_ITEM_FORMAT],
                         akHeroTraits[heroId].m_name);
}

VA(0x00485b50, 0x10)
MAC_ADDRESS(0x093d94, 0x10)
OD_ADDRESS(0x4ef4a0, 0x26)
int t_start_hero_options::get_start_position(int which) const
{
    // Retail bug: the briefing asks with -1 before a hero is chosen. This
    // then reads memory before the list, so the ally and enemy flags can be
    // wrong or the game can crash. The crossover list above checks for this.
    return m_choices[which].m_player;
}

// Unlike the crossover choices, this list is cleared before loading.
VA(0x00485b60, 0x1FB)
MAC_ADDRESS(0x093da4, 0xe0)  // anchor-vtable (0x63db0c+0x24), retail-only
OD_ADDRESS(0x4ef4d0, 0x77)
void t_start_hero_options::read(TAbstractFile* file)
{
    int count;
    count = read_char(file);
    m_choices.clear();
    while (count--) {
        t_start_hero_option choice;
        choice.m_player = read_char(file);
        choice.m_hero = THeroID(read_short(file));
        m_choices.push_back(choice);
    }
}

VA(0x00485d60, 0x11)
MAC_ADDRESS(0x093e84, 0x14)
OD_ADDRESS(0x4ef570, 0x27)
THeroID t_start_hero_options::get_start_hero(int which) const
{
    return m_choices[which].m_hero;
}

// Evidence: The starting-hero hooks appear in the opposite order on Mac and in SoD.
MAC_ADDRESS(0x093e98, 0x4)
void t_start_hero_options::setup_map(t_scenario& scenario)
{
}

MAC_ADDRESS(0x093e9c, 0x4)
void t_start_hero_options::update(NewSMapHeader& header)
{
}

// Evidence: SoD 0x4ef5e0 and Mac 0x93ea0 place this before the scenario constructor.
// Complete expands both calls and retains read_string32 at 0x485d90.
// Mac reads the two bytes into separate slots before the subtitle string.
MAC_ADDRESS(0x093ea0, 0xa8)
void t_campaign_movie::read(TAbstractFile* infile)
{
    m_video = read_uchar(infile);
    m_audio = read_uchar(infile);
    m_subtitles = read_string32(infile);
}

VA(0x00485f50, 0x8B)
MAC_ADDRESS(0x094030, 0xa8)
OD_ADDRESS(0x4ef860, 0xd5)
t_scenario::t_scenario()
{
    m_prologue = NULL;
    m_epilogue = NULL;
    m_options = NULL;
    memset(m_crossoverHeroCounts, 0, sizeof(m_crossoverHeroCounts));
}

VA(0x00485fe0, 0x12C)
MAC_ADDRESS(0x09413c, 0x10c)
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
//
// Evidence: SoD 0x4efb50 reads setup.Owner when requesting the new hero.
// Mac 0x942cc..0x94484 reuses the destination for the copy and later
// stores. The generated assignment skips padding. The method name is inferred.
VA(0x00486110, 0x32F)
MAC_ADDRESS(0x094248, 0x290)  // anchor-caller(DoPreLoadCustomization +0x117), retail-only
void game::rehomeCampaignHeroSetup(THeroID heroId)
{
    HeroExtra& setup = heroExtraPool[heroId];
    if (setup.location.x < 0)
        return;

    const THeroTraits& traits = akHeroTraits[heroId];
    THeroClass heroClass = traits.m_class;
    // Dead in retail (never read; SoD 3.1 /Od 0x4efbab, unconfirmed in Complete):
    // The hero class determines the replacement. Its town is unused.
    TTownType townType = akHeroClassTraits[heroClass].m_townType;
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

// Evidence: Dreamcast's older fixed-array method was mutable. SoD 3.1 indexes
// the const outer and inner vectors in both passes (0x4f00c4, 0x4f00ee,
// 0x4f0130, 0x4f015a). Both loops share the counter at EBP - 0xc.
// The writes go to the game. Mac 0x94610 retains the rehome call.
VA(0x00486440, 0x145)
DC_ADDRESS(0x07d22c, 0x148)
MAC_ADDRESS(0x0944d8, 0x170)
OD_ADDRESS(0x4f0090, 0xe9)
DC_LOC(147, 49)
void t_campaign_state::DoPreLoadCustomization() const
{
    unsigned int poolIndex;
    unsigned int heroIndex;
    for (poolIndex = carryover_pool.size(); poolIndex--;) {
        const std::vector<hero>& pool = carryover_pool[poolIndex];
        for (heroIndex = pool.size(); heroIndex--;)
            gpGame->heroAllocInfo[pool[heroIndex].id] =
                hero::HERO_AVAILABILITY_RESERVED;
    }

    for (poolIndex = carryover_pool.size(); poolIndex--;) {
        const std::vector<hero>& pool = carryover_pool[poolIndex];
        for (heroIndex = pool.size(); heroIndex--;)
            gpGame->rehomeCampaignHeroSetup(pool[heroIndex].id);
    }
}

// Copy a carried hero to the live pool and place it at the placeholder.
// The scenario controls which skills, creatures, spells and artifacts survive.
MAC_COMPGEN_ADDRESS(0x09513c, 0x10, CLASS_CTOR, type_artifact)
// SoD 0x4f01c0 calls both sex accessors and the custom biography setter.
// All seven equipment loops use the slot passed to the hero methods.
// Keeping it as TArtifactSlot also expands the final use_hero push_back
// in Complete. An int slot leaves _Construct out of line (96.16%).
// A long slot also matched. The accessor signatures favor the enum.
// Mac 0x949e0 tests the campaign and scenario separately, and 0x94f30
// stores one GetMobility result to both fields. The final ID is passed
// by value in both Mac 0x9510c and SoD 0x4f0bee.
VA(0x00486590, 0xA84)
MAC_ADDRESS(0x094648, 0xaf4)  // two calls from t_scenario's 0x487290 map setup
void t_scenario::initializeCrossoverHero(
    t_hero_placeholder* placeholder, hero* sourceHero)
{
    CObject* object = placeholder->m_object;
    int index;
    hero* currentHero = gpGame->GetHero(sourceHero->id);
    t_campaign_state* currentCampaign = &gpGame->sCampaign;
    currentHero->m_mapIdentifier = 0;
    currentHero->id = sourceHero->id;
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

    int triggerX;
    int triggerY;
    object->FindTrigger(triggerX, triggerY);
    currentHero->mapX = static_cast<short>(triggerX);
    currentHero->mapY = static_cast<short>(triggerY);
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
            currentHero->patrolX = static_cast<unsigned char>(triggerX);
            currentHero->patrolY = static_cast<unsigned char>(triggerY);
        }
    }

    currentHero->heroArmy.Initialize();
    for (index = 0; index < armyGroup::ARMY_GROUP_SLOT_COUNT; ++index) {
        if (sourceHero->heroArmy.armies[index] != eCreatureNone
            && m_crossoverCreatures[sourceHero->heroArmy.armies[index]]) {
            currentHero->heroArmy.Add(sourceHero->heroArmy.armies[index],
                                      sourceHero->heroArmy.numTroops[index]);
        }
    }
    if (currentHero->heroArmy.get_creature_total() == 0)
        gpGame->SetRandomHeroArmies(currentHero->id, false, false);

    if (m_retainSpellbook) {
        currentHero->clear_spellbook();
        for (int spell = 0; spell < kNumSpells; ++spell) {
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

    if (m_retainArtifacts) {
        for (slot = const_first_artifact_slot; slot < kNumArtifactSlots;
             slot = TArtifactSlot(slot + 1)) {
            type_artifact artifact = currentHero->get_artifact(slot);
            if (artifact.type != eArtifactNone)
                currentHero->remove_artifact(slot);
        }
        for (slot = const_first_artifact_slot; slot < kNumArtifactSlots;
             slot = TArtifactSlot(slot + 1)) {
            type_artifact artifact = sourceHero->get_artifact(slot);
            if (artifact.type != eArtifactNone)
                currentHero->equip_artifact(artifact, slot);
        }
        while (currentHero->get_number_in_backpack(true) > 0) {
            currentHero->remove_backpack_artifact(
                static_cast<short>(currentHero->get_last_backpack_index()));
        }
        for (index = 0; index < HERO_BACKPACK_CAPACITY; ++index) {
            if (sourceHero->get_backpack(index).type != eArtifactNone)
                currentHero->add_to_backpack(sourceHero->get_backpack(index));
        }
    } else {
        for (slot = const_first_artifact_slot; slot < kNumArtifactSlots;
             slot = TArtifactSlot(slot + 1)) {
            type_artifact artifact = sourceHero->get_artifact(slot);
            if (artifact.type != eArtifactNone
                && m_crossoverArtifacts[artifact.type]) {
                type_artifact displaced = currentHero->get_artifact(slot);
                if (displaced.type != eArtifactNone)
                    currentHero->remove_artifact(slot);
                currentHero->equip_artifact(artifact, slot);
            }
        }
        for (index = 0; index < HERO_BACKPACK_CAPACITY; ++index) {
            type_artifact artifact = sourceHero->get_backpack(index);
            if (artifact.type != eArtifactNone
                && m_crossoverArtifacts[artifact.type]) {
                currentHero->add_to_backpack(artifact);
            }
        }
    }

    currentHero->set_sex(sourceHero->get_sex());
    if (sourceHero->has_custom_bio()) {
        currentHero->set_custom_bio(sourceHero->get_biography());
    }

    currentHero->mana = static_cast<short>(currentHero->GetMaxMana());
    currentHero->currMobility = currentHero->GetMobility();
    currentHero->maxMobility = currentHero->currMobility;

    type_point heroLocation = currentHero->get_location();
    --heroLocation.x;
    if (heroLocation.x >= 0) {
        NewmapCell* cell = gpGame->get_cell(heroLocation);
        if (cell->type == TOWN && cell->is_trigger)
            --currentHero->mapX;
    }

    int heroCount = gpGame->player[currentHero->playerOwner].numHeroes;
    gpGame->player[currentHero->playerOwner].heroes[heroCount] = currentHero->id;
    ++gpGame->player[currentHero->playerOwner].numHeroes;
    currentHero->obscure_cell();
    gpGame->heroAllocInfo[currentHero->id] = currentHero->playerOwner;
    gpGame->m_heroPoolMap[currentHero->id][currentHero->playerOwner] = true;
    gpGame->SetVisibility(currentHero->mapX, currentHero->mapY, currentHero->mapZ,
                          currentHero->playerOwner, currentHero->GetVisibility(), true);
    gpGame->sCampaign.use_hero(currentHero->id);
}

// Search the most recent pools first.
//
// Evidence: the campaign state indexes its own vector directly
// (SoD 0x4f1054). Scenario code uses get_hero_pool.
MAC_ADDRESS(0x09514c, 0x64)
hero* t_campaign_state::find_hero(THeroID heroId)
{
    for (int poolIndex = carryover_pool.size(); poolIndex--;) {
        std::vector<hero>& pool = carryover_pool[poolIndex];
        for (int heroIndex = pool.size(); heroIndex--;) {
            if (pool[heroIndex].id == heroId)
                return &pool[heroIndex];
        }
    }
    return NULL;
}

// The first hero who can accept the artifact gets it.
//
// Evidence: Mac and SoD 0x4f1c00 retain the helper. Complete expands
// it. Name inferred.
MAC_ADDRESS(0x0951b0, 0xa4)
static void offerArtifactToPlayerHeroes(const type_artifact& artifact,
                                       int player)
{
    int playerHero;
    playerData& recipient = gpGame->player[player];
    for (playerHero = 0; playerHero < recipient.numHeroes; ++playerHero) {
        hero* target = gpGame->GetHero(recipient.heroes[playerHero]);
        if (target->GiveArtifact(artifact, false, false))
            break;
    }
}

// Generate a hero of the player's alignment for an unnamed placeholder.
// Otherwise move the existing setup before placing the specified hero.
//
// Evidence: Mac and SoD keep the registration steps in both placement functions.
// Extracting a shared tail causes a call at both sites in Complete.
VA(0x00487020, 0x263)
MAC_ADDRESS(0x095254, 0x300)  // anchor-caller(0x487290's two placeholder loops), retail-only
void t_scenario::placeStartingHero(
    t_hero_placeholder* placeholder)
{
    int owner = placeholder->m_owner;
    THeroID heroId = placeholder->m_heroId;
    if (heroId == eHeroNone) {
        heroId = gpGame->GetStartingHeroId(
            gpGame->sSetup.alignment[owner], owner, 0);
    } else {
        gpGame->rehomeCampaignHeroSetup(heroId);
    }

    if (gpGame->sSetup.startingHero[owner] == eHeroNone)
        gpGame->sSetup.startingHero[owner] = heroId;

    CObject* object = placeholder->m_object;
    hero* currentHero = gpGame->GetHero(heroId);
    currentHero->initialize(static_cast<short>(heroId));
    currentHero->m_mapIdentifier = 0;

    int triggerX;
    int triggerY;
    object->FindTrigger(triggerX, triggerY);
    currentHero->mapX = static_cast<short>(triggerX);
    currentHero->mapY = static_cast<short>(triggerY);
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

    int heroCount = gpGame->player[currentHero->playerOwner].numHeroes;
    gpGame->player[currentHero->playerOwner].heroes[heroCount] = currentHero->id;
    ++gpGame->player[currentHero->playerOwner].numHeroes;
    currentHero->obscure_cell();
    gpGame->heroAllocInfo[currentHero->id] = currentHero->playerOwner;
    gpGame->m_heroPoolMap[currentHero->id][currentHero->playerOwner] = true;
    gpGame->SetVisibility(currentHero->mapX, currentHero->mapY, currentHero->mapZ,
                          currentHero->playerOwner, currentHero->GetVisibility(), true);
}

// Assign stronger carried heroes to higher-rated placeholders first.
//
// Evidence: Both private comparator signatures fit their SoD jumps and the 16
// sorting helpers. SoD emits this inline predicate at 0x4ff2d0 among
// those helpers, and the ordinary hero predicate at 0x4ec5a0.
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
//
// Evidence: SoD reads the briefing choice at 0x4f1464, takes the address of
// element zero at 0x4f1663 and calls begin only for erase at 0x4f1678.
VA(0x00487290, 0x664)
MAC_ADDRESS(0x095554, 0x450)  // anchor-caller(game::start_map +0x7ce), retail-only
void t_scenario::convert_placeholders()
{
    t_campaign_state* campaign = &gpGame->sCampaign;
    int choice = campaign->get_bonus_choice();
    int player = m_options->get_start_position(choice);
    int slot = m_options->get_hero_pool_id(*this, choice);
    campaign->get_scenario().m_index = slot;

    std::vector<hero> heroes;
    std::vector<t_hero_placeholder> placeholders =
        gpGame->worldMap.m_heroPlaceholders;
    unsigned int placeholderIndex;
    int carried;
    t_hero_placeholder* placeholder;
    hero* carriedHero;
    CObject* object;
    int triggerX;
    int triggerY;
    if (placeholders.size() == 0)
        return;

    std::sort(placeholders.begin(), placeholders.end(),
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
        if (carriedHero)
            initializeCrossoverHero(placeholder, carriedHero);
    }

    if (heroes.size() > 0) {
        for (placeholderIndex = 0; placeholderIndex < placeholders.size();
             ++placeholderIndex) {
            placeholder = &placeholders[placeholderIndex];
            if (placeholder->m_heroId != eHeroNone)
                continue;
            if (placeholder->m_owner != player)
                continue;
            initializeCrossoverHero(placeholder, &heroes[0]);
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
                    placeStartingHero(placeholder);
                    return;
                }
            }
        }
    }

    // Retail bug: the last placeholder visited may belong to a different
    // player from the one who still has no heroes.
    if (gpGame->player[player].numHeroes == 0)
        placeStartingHero(placeholder);
}

// Handoff and pool pruning collect equipped items before backpack items.
MAC_ADDRESS(0x095a78, 0xd8)
static void collectCrossoverArtifacts(std::vector<type_artifact>& artifacts,
                                      const hero& sourceHero)
{
    int slot;
    int packSlot;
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
//
// Evidence: SoD 0x4f1980 takes a reference to the hero pool, copies the artifact
// pool and reuses the same index for both passes.
VA(0x00487900, 0x2CD)
MAC_ADDRESS(0x095b50, 0x1d0)  // anchor-caller(game::start_map +0x5cb), retail-only
void t_scenario::setup_map()
{
    t_campaign_state* campaign = &gpGame->sCampaign;
    int choice = campaign->get_bonus_choice();
    int player = m_options->get_start_position(choice);
    int slot = m_options->get_hero_pool_id(*this, choice);
    if (slot >= 0) {
        std::vector<hero>& heroes = campaign->get_hero_pool(slot);
        type_artifact artifact(eArtifactNone);
        unsigned int itemIndex;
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
            if (artifact.type != eArtifactNone
                && m_crossoverArtifacts[artifact.type])
                offerArtifactToPlayerHeroes(artifact, player);
        }
    }

    m_options->setup_map(*this);
}

// The map header starts a new compressed block at the scenario offset.
VA(0x00487d30, 0x96)
MAC_ADDRESS(0x095d28, 0x9c)
OD_ADDRESS(0x4f1d70, 0xb1)
void t_scenario::get_map_header(
    std::streambuf& stream, NewSMapHeader& mapHeader, int which)
{
    stream.pubseekoff(m_offset, std::ios::beg, std::ios::in);
    TGzInflateBuf inflateBuf(&stream);
    TStreamBufFile file(&inflateBuf);
    mapHeader.Read(&file, which);
}

VA_COMPGEN(0x00487dd0, 0x23, SCALAR_DELETING_DTOR, TAbstractFile)

VA_COMPGEN(0x00487e00, 0x07, IMPLICIT_DTOR, TStreamBufFile)
MAC_COMPGEN_ADDRESS(0x095dc4, 0x54, IMPLICIT_DTOR, TStreamBufFile)

VA(0x00487e10, 0x2D)
MAC_ADDRESS(0x095e74, 0x34)
OD_ADDRESS(0x4f1fc0, 0x51)
void t_scenario::get_reserved_heroes(bool* wanted) const
{
    for (unsigned int placeholderIndex = 0;
         placeholderIndex < m_heroPlaceholders.size(); ++placeholderIndex)
        wanted[m_heroPlaceholders[placeholderIndex]] = true;
}

// Find the largest quota among the possible starting players.
//
// Evidence: Mac 0x95ea8 retains the two count calls and the zero-choice path.
MAC_ADDRESS(0x095ea8, 0x108)
int t_scenario::getMaxCrossoverHeroes() const
{
    int option;
    int player;
    int best = 0;
    if (!valid())
        return 0;
    int count = m_options->get_bonus_count();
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

// Evidence: Mac 0x95fb0 takes the scenario and map header in r3 and r4. SoD
// 0x4f2150 copies the placeholder counts directly. Complete expands
// this update in t_campaign_header::open.
MAC_ADDRESS(0x095fb0, 0xb0)
void t_scenario::update(NewSMapHeader& mapHeader)
{
    m_options->update(mapHeader);
    m_heroPlaceholders = mapHeader.m_placeholders;
    for (int slotIndex = 0; slotIndex < kNumPlayers; ++slotIndex)
        m_crossoverHeroCounts[slotIndex] =
            mapHeader.PlayerSlotAttributes[slotIndex].m_numPlaceholders;
}

MAC_ADDRESS(0x096060, 0x50)
bool t_scenario::uses_pool(int pool) const
{
    if (!valid())
        return false;
    return m_options->uses_hero_pool(*this, pool);
}

// Each scenario describes a compressed map, prerequisites, movies,
// carryover rules and starting options. Older files store only 129
// artifact bits.
//
// Evidence: SoD 0x4f2250 keeps the prerequisite bool alongside the index, stores
// each movie pointer before reading it and calls the option's virtual
// reader. Mac 0x96308..0x96370 masks the retention bits in file order.
// Literal masks in place of bit shifts change option construction in VC6.
VA(0x00487e40, 0x586)
MAC_ADDRESS(0x0960b0, 0x6f4)  // anchor-caller(t_campaign_header::Load +0x379), retail-only
OD_ADDRESS(0x4f2250, 0x547)
void t_scenario::read(TAbstractFile* infile, int numScenarios, int campaignVersion)
{
    m_name = read_string32(infile);

    m_mapDataSize = read_ulong(infile);

    int prerequisiteBits = 0;
    infile->read(&prerequisiteBits, (numScenarios + 7) / 8);
    DECODE_LITTLE_ENDIAN_LONG(prerequisiteBits);
    int prereq;
    bool required;
    for (prereq = 0; prereq < numScenarios; ++prereq) {
        required = (prerequisiteBits & (1 << prereq)) != 0;
        m_prerequisites.push_back(required);
    }

    m_regionColor = read_char(infile);
    m_difficulty = read_char(infile);

    m_regionDesc = read_string32(infile);

    if (!read_uchar(infile)) {
        m_prologue = NULL;
    } else {
        m_prologue = new t_campaign_movie;
        m_prologue->read(infile);
    }

    if (!read_uchar(infile)) {
        m_epilogue = NULL;
    } else {
        m_epilogue = new t_campaign_movie;
        m_epilogue->read(infile);
    }

    unsigned char flags = read_uchar(infile);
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

    switch (read_uchar(infile)) {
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
        m_options->read(infile);
}

VA_COMPGEN(0x004883d0, 0x21, CLASS_CTOR, t_start_hero_options)

VA_COMPGEN(0x00488400, 0x21, SCALAR_DELETING_DTOR, t_crossover_options)

VA_COMPGEN(0x00488430, 0x21, SCALAR_DELETING_DTOR, t_start_hero_options)

VA_COMPGEN(0x00488460, 0x2C, IMPLICIT_DTOR, t_crossover_options)
MAC_COMPGEN_ADDRESS(0x099bbc, 0x7c, IMPLICIT_DTOR, t_crossover_options)

VA_COMPGEN(0x00488490, 0x2C, IMPLICIT_DTOR, t_start_hero_options)
MAC_COMPGEN_ADDRESS(0x099b40, 0x7c, IMPLICIT_DTOR, t_start_hero_options)

VA(0x004884c0, 0x103)
MAC_ADDRESS(0x0967f8, 0x13c)  // t_campaign_header::StartScenario sole caller
void t_scenario::start(
    std::streambuf& stream, int option)
{
    // Dead in retail (never read; SoD 3.1 /Od 0x4f2c6e, unconfirmed in Complete):
    // The starting player is chosen without this campaign pointer.
    t_campaign_state* campaign = &gpGame->sCampaign;
    int position = get_starting_position(option);
    gpGame->player[position].isHuman = true;
    gpGame->player[position].isLocal = true;

    THeroID playerHeroFaces[kNumPlayers];
    int i;
    MEMSET(playerHeroFaces, eHeroNone, sizeof(playerHeroFaces), i);
    playerHeroFaces[position] = m_options->get_start_hero(option);
    gpGame->SetupFirstPlayer();

    stream.pubseekoff(m_offset, std::ios::beg, std::ios::in);
    TGzInflateBuf inflateBuf(&stream);
    TStreamBufFile file(&inflateBuf);
    gpGame->start_map(file, playerHeroFaces, this, GAME_TYPE_DEFAULT);
}

VA(0x004885d0, 0xCB)
MAC_ADDRESS(0x096934, 0xb0)  // retained body and cross-TU callers
OD_ADDRESS(0x4f2e00, 0xb9)
t_campaign_header::t_campaign_header(
    const char* filename)
{
    m_fileName = filename;
    m_data = NULL;
    m_stream = NULL;
    m_fileError = CAMPAIGN_FILE_OK;
}

// Evidence: Dreamcast kept the earlier record in campaignbrief.cpp. The Mac
// and Windows destructors share clear with open.
VA(0x004886a0, 0x132)
DC_ADDRESS(0x05ade8, 0x28)
MAC_ADDRESS(0x096a68, 0x94)  // retained body and cross-TU callers
OD_ADDRESS(0x4f2ef0, 0x80)
DC_LOC(192, 1)  // campaignbrief.cpp
t_campaign_header::~t_campaign_header()
{
    clear();
}

MAC_ADDRESS(0x096afc, 0x78)
void t_campaign_header::clear()
{
    for (unsigned int scenarioIndex = 0;
         scenarioIndex < m_scenarios.size(); ++scenarioIndex)
        delete m_scenarios[scenarioIndex];
    m_scenarios.clear();
    close();
}

VA(0x004887e0, 0x30)
MAC_ADDRESS(0x096b74, 0x6c)
OD_ADDRESS(0x4f3080, 0x7b)
void t_campaign_header::close()
{
    if (m_stream) {
        delete m_stream;
        m_stream = NULL;
    }
    if (m_data) {
        delete[] m_data;
        m_data = NULL;
    }
}

VA(0x00488810, 0x32)
MAC_ADDRESS(0x096c64, 0x74)
bool t_campaign_header::get_map_header(
    int which, NewSMapHeader& mapHeader)
{
    if (!open())
        return false;
    t_scenario* scenario = m_scenarios[which];
    scenario->get_map_header(*m_stream, mapHeader, which);
    return true;
}

// Mark the heroes still needed by unfinished scenarios.
MAC_ADDRESS(0x096cd8, 0x8c)
void t_campaign_header::get_reserved_heroes(
    bool* wanted) const
{
    memset(wanted, 0, kNumHeroes);
    for (unsigned int mapIndex = 0; mapIndex < m_scenarios.size(); ++mapIndex) {
        if (!gpGame->sCampaign.get_scenario(mapIndex).m_completed)
            m_scenarios[mapIndex]->get_reserved_heroes(wanted);
    }
}

VA(0x00488850, 0x2F)
MAC_ADDRESS(0x096d64, 0x8c)
OD_ADDRESS(0x4f3240, 0x69)
int t_campaign_header::get_valid_scenario_count() const
{
    unsigned int i;
    int numMaps = 0;
    for (i = 0; i < m_scenarios.size(); ++i) {
        if (m_scenarios[i]->valid())
            ++numMaps;
    }
    return numMaps;
}

// Look in Maps first, then in the bitmap archives. Read the campaign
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
//
// Evidence: Mac 0x96afc retains clear. SoD 0x4f32d0 uses one index for
// both passes. Windows constructs a filebuf for loose files or a
// strstreambuf over the resource data.
VA(0x00488880, 0x5D6)
MAC_ADDRESS(0x096df0, 0x5ac)  // anchor-caller(TCampaignBrief ctor), retail-only
OD_ADDRESS(0x4f32d0, 0x602)
bool t_campaign_header::open()
{
    if (m_stream)
        return true;

    clear();

    std::filebuf* fileBuf = new std::filebuf;
    // Retail bug: the game records the current directory but always
    // changes to ".." afterward, even if entering "maps" failed.
    char currentDirectory[200];
    getcwd(currentDirectory, sizeof(currentDirectory));
    chdir(DATA_COMPGEN(0x006772d0, oldMainMapsDir, "maps"));
    fileBuf->open(m_fileName.c_str(), std::ios::in | std::ios::binary);
    chdir(DATA_COMPGEN(0x006755a0, parentDirectory, ".."));
    if (fileBuf->is_open()) {
        m_stream = fileBuf;
    } else {
        delete fileBuf;
        LODFile* resource =
            ResourceManager::PointToBitmapResource(m_fileName.c_str());
        if (!resource) {
            m_fileError = CAMPAIGN_FILE_OPEN_FAILED;
            return false;
        }
        int resourceSize =
            ResourceManager::GetBitmapResourceSize(m_fileName.c_str());
        m_data = new char[resourceSize];
        ResourceManager::ReadFromResource(resource, m_data, resourceSize);
        m_stream = new std::strstreambuf(m_data, resourceSize);
    }

    int i;
    int numScenarios;
    t_scenario* scenario;
    {
        TGzInflateBuf inflateBuf(m_stream);
        TStreamBufFile streamFile(&inflateBuf);
        m_campaignVersion = read_long(&streamFile);
        if (m_campaignVersion < CAMPAIGN_FORMAT_EXPANDED_CREATURES) {
            m_fileError = CAMPAIGN_FILE_VERSION_UNSUPPORTED;
            return false;
        }
        m_regionMap = read_uchar(&streamFile);
        m_campaignName = read_string32(&streamFile);
        if (m_campaignName.length() == 0)
            m_campaignName = (*GameText)[GENERAL_TEXT_UNNAMED];
        m_campaignDesc = read_string32(&streamFile);
        m_variableDifficulty = read_char(&streamFile) != 0;
        if (m_campaignVersion < CAMPAIGN_FORMAT_AB)
            m_campaignMusic = CAMPAIGN_MUSIC_LEGACY_CUE;
        else
            m_campaignMusic = read_char(&streamFile);
        numScenarios = akCampaignMapTraits[m_regionMap].m_numRegions;
        for (i = 0; i < numScenarios; ++i) {
            scenario = new t_scenario;
            scenario->read(&streamFile, numScenarios, m_campaignVersion);
            m_scenarios.push_back(scenario);
        }
    }

    int mapOffset = m_stream->pubseekoff(0, std::ios::cur, std::ios::in);
    NewSMapHeader mapHeader;
    for (i = 0; i < numScenarios; ++i) {
        scenario = m_scenarios[i];
        scenario->set_start(mapOffset);
        if (!scenario->valid())
            continue;
        mapOffset += scenario->get_size();
        scenario->get_map_header(*m_stream, mapHeader, i);
        scenario->update(mapHeader);
    }
    return true;
}

VA_COMPGEN(0x00488eb0, 0x21, SCALAR_DELETING_DTOR, t_scenario)

VA(0x00488ee0, 0x1D)
MAC_ADDRESS(0x097548, 0x44)
void t_campaign_header::startMusic()
{
    const char* name = g_campaignMusicTraits[m_campaignMusic].m_name;
    gpSoundManager->StartMP3(name);
}

MAC_ADDRESS(0x09758c, 0x90)
bool t_scenario::available() const
{
    for (unsigned int i = 0; i < m_prerequisites.size(); ++i)
        if (m_prerequisites[i]
            && !gpGame->sCampaign.get_scenario(i).m_completed)
            return false;
    return true;
}

// A scenario without map data counts as completed and stays unavailable.
// Other scenarios become available once all their prerequisites are complete.
VA(0x00488f00, 0xAC)
MAC_ADDRESS(0x09761c, 0xa8)
OD_ADDRESS(0x4f3c20, 0xa7)
void t_campaign_header::compute_scenario_flags(bool* available)
{
    for (unsigned int i = 0; i < m_scenarios.size(); ++i) {
        t_scenario* scenario = m_scenarios[i];
        available[i] = true;
        if (!scenario->valid()) {
            available[i] = false;
            gpGame->sCampaign.get_scenario(i).m_completed = true;
        } else if (!scenario->available())
            available[i] = false;
    }
}

MAC_ADDRESS(0x0976c4, 0x3c)
void t_scenario::show_movie(bool epilogue)
{
    t_campaign_movie* text;
    if (epilogue)
        text = m_epilogue;
    else
        text = m_prologue;
    if (text == NULL)
        return;
    text->play();
}

// Wait for the movie, narration and subtitles to finish. Either mouse
// button or any key except F4 skips the rest.
//
// Evidence: SoD 0x4f3d50 supplies the screen map, dimensions and pitch explicitly
// when drawing the subtitle strip.
VA(0x00488fb0, 0x528)
MAC_ADDRESS(0x097700, 0x6bc)
void t_campaign_movie::play()
{
    if (m_video < 0)
        return;

    int videoY = 0;
    if (m_video == g_campaignVideoLowered
        || (m_video >= g_campaignVideoFirstLowered
            && m_video != g_campaignVideoRaised))
        videoY = g_campaignVideoLoweredY;

    VideoOpen(g_campaignVideoIds[m_video], 0, videoY, 0, 0,
              m_video != g_campaignVideoNoLoop, false, true);

    bool finished = false;
    bool speechStarted = false;
    bool textDone;
    int mp3Started = 0;
    int savedVolume = gConfig.musicOn;
    const int SCROLL_INTERVAL = 0x8e;
    long nextScroll = GameTime::Get() + SCROLL_INTERVAL;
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
    const int SCROLL_STEP = 1;
    const int STRIP_WIDTH = 608;
    const int STRIP_HEIGHT = 82;
    const int STRIP_X = 96;
    const int STRIP_Y = 510;
    // Dead in retail (never read; SoD 3.1 /Od 0x4f3e2d, unconfirmed in
    // Complete): no known use for this constant after the rectangle.
    const int unusedSixty = 60;
    int textHeight = bigFont->LineLength(m_subtitles.c_str(), STRIP_WIDTH)
                      * bigFont->fs.height;
    Bitmap16Bit* strip = NULL;
    int scrollY = 0;
    int scrollDelay = bigFont->fs.height;
    // Dead in retail (never read; SoD 3.1 /Od 0x4f3e7d, unconfirmed in
    // Complete): a cleared int beside the scroll state.
    int unusedZero = 0;
    bool speechDone;
    bool videoDone = false;
    long textEnd;
    long speechEnd;
    long videoEnd;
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

    gpWindowManager->screenBitmap->FillRect(0, 0, SCREEN_WIDTH,
                                            SCREEN_HEIGHT, 0);

    if (m_subtitles.length() > 0 && (gConfig.VideoSubtitles || !speechName)) {
        if (textHeight < STRIP_HEIGHT)
            textHeight = STRIP_HEIGHT;
        strip = new Bitmap16Bit(STRIP_WIDTH,
                                textHeight + bigFont->fs.height);
        if (!strip)
            MemError();
        strip->FillRect(0, 0, strip->GetWidth(), strip->GetHeight(), 0);
        bigFont->DrawBoundedString(m_subtitles.c_str(), strip, 0, 0,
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
                                gpWindowManager->screenBitmap->GetMap(),
                                STRIP_X, scrollDelay + STRIP_Y,
                                gpWindowManager->screenBitmap->GetWidth(),
                                gpWindowManager->screenBitmap->GetHeight(),
                                gpWindowManager->screenBitmap->GetPitch(),
                                false);
                } else if (scrollY < textHeight - STRIP_HEIGHT) {
                    strip->Draw(0, scrollY, STRIP_WIDTH, STRIP_HEIGHT,
                                gpWindowManager->screenBitmap->GetMap(),
                                STRIP_X, STRIP_Y,
                                gpWindowManager->screenBitmap->GetWidth(),
                                gpWindowManager->screenBitmap->GetHeight(),
                                gpWindowManager->screenBitmap->GetPitch(),
                                false);
                } else {
                    if (!textDone)
                        textEnd = GameTime::Get();
                    textDone = true;
                    strip->Draw(0, scrollY, STRIP_WIDTH, STRIP_HEIGHT,
                                gpWindowManager->screenBitmap->GetMap(),
                                STRIP_X, STRIP_Y,
                                gpWindowManager->screenBitmap->GetWidth(),
                                gpWindowManager->screenBitmap->GetHeight(),
                                gpWindowManager->screenBitmap->GetPitch(),
                                false);
                }
                if (redraw) {
                    gpWindowManager->UpdateScreen(STRIP_X, STRIP_Y,
                                                  STRIP_WIDTH, STRIP_HEIGHT);
                    redraw = false;
                }
            }

            // Evidence: Complete uses the Miles stream-status import here (Mac retains
            // MusicPlaying).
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
            } else if (music && AIL_stream_status(MP3stream)
                                    != SMP_PLAYING) {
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

MAC_ADDRESS(0x097dbc, 0x64)
void t_campaign_header::show_movie(int which, bool epilogue)
{
    gpSoundManager->StopAllSamples(STOP_MUSIC_TOO);
    t_scenario* scenario = m_scenarios[which];
    scenario->show_movie(epilogue);
}

VA(0x004894e0, 0x1D)
MAC_ADDRESS(0x097e20, 0x30)
void t_campaign_header::start_scenario(
    int which, int option)
{
    t_scenario* scenario = m_scenarios[which];
    scenario->start(*m_stream, option);
}

MAC_ADDRESS(0x097e50, 0x20)
t_scenario_state::t_scenario_state()
    : m_completed(false), m_days(0), m_score(0), m_index(-1), m_completeOrder(0)
{
}

// On disk the completion order precedes the pool index.
MAC_ADDRESS(0x097e70, 0x104)
void t_scenario_state::read(TAbstractFile* infile)
{
    m_completed = read_uchar(infile) != 0;
    m_days = read_ulong(infile);
    m_score = read_ulong(infile);
    m_completeOrder = read_char(infile);
    m_index = read_char(infile);
}

MAC_ADDRESS(0x097f74, 0xf0)
void t_scenario_state::write(TAbstractFile* outfile)
{
    write_uchar(outfile, m_completed);
    write_ulong(outfile, m_days);
    write_ulong(outfile, m_score);
    write_char(outfile, m_completeOrder);
    write_char(outfile, m_index);
}

// Evidence: Dreamcast cleared fixed arrays in a header constructor. SoD 0x4f4b1a
// and Mac 0x9811c initialize the campaign before the pool index.
VA(0x00489500, 0x88)
DC_ADDRESS(0x0bcd90, 0x70)
MAC_ADDRESS(0x098064, 0xe8)
OD_ADDRESS(0x4f4a70, 0xe6)
DC_LOC(199, 6)  // CustomCampaign.h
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

// Evidence: SoD 3.1 keeps the loop index at EBP - 0x14, ahead of the campaign
// header at -0x70. Both 0x4f4bc2 and Mac 0x983b4 reset the map first.
VA(0x00489590, 0x233)
MAC_ADDRESS(0x098380, 0xc8)
OD_ADDRESS(0x4f4b90, 0xe1)
void t_campaign_state::selectCampaign(int campaignIndex, const char* filename)
{
    int scenarioIndex;

    m_mapScores.clear();
    iCurMap = 0;
    iCurrentCampaign = campaignIndex;
    m_crossoverArrayIndex = -1;
    CampaignFilename = filename;
    carryover_pool.clear();

    t_campaign_header campaign(filename);
    campaign.open();
    int count = campaign.get_region_count();
    t_scenario_state blank;
    for (scenarioIndex = 0; scenarioIndex < count; ++scenarioIndex)
        m_mapScores.push_back(blank);
}

// Evidence: SoD and Complete retain this query across translation units. The
// fixed-array Dreamcast predecessor also writes campaignCompleted.
VA(0x004897d0, 0x43)
DC_ADDRESS(0x0e6ef8, 0x3a)
MAC_ADDRESS(0x098448, 0x3c)
OD_ADDRESS(0x4f4cb0, 0x54)
DC_LOC(212, 10)  // CustomCampaign.h
bool t_campaign_state::campaign_won() const
{
    for (unsigned int i = 0; i < m_mapScores.size(); ++i) {
        if (!m_mapScores[i].m_completed)
            return false;
    }
    return true;
}

// Record the win, remove previously placed heroes from their old pools
// and collect the human player's surviving heroes and garrisons. Some
// scenarios also carry named heroes from other sides.
//
// Evidence: SoD 0x4f4d20 indexes m_mapScores directly. Mac 0x98520..0x9857c
// constructs and destroys the two empty vectors separately. The five
// scripted heroes use GetHero just like the normal rosters.
//
// FLAGGED FOR CLEANUP (accepted for 100%): every single-statement body is
// braced (the early return, the breaks, the push_back calls and the secret
// campaign flag). The braces change two of VC6's inline decisions;
// campaign_won above and the rest of the file leave single statements
// unbraced.
VA(0x00489820, 0x600)
MAC_ADDRESS(0x098484, 0x4b0)  // anchor-caller(oldmain end-of-campaign arm), retail-only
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

    int index;
    for (index = 0; index < m_mapScores.size(); ++index) {
        if (m_mapScores[index].m_completed
            && m_mapScores[index].m_completeOrder > scenario.m_completeOrder) {
            scenario.m_completeOrder = m_mapScores[index].m_completeOrder;
        }
    }
    ++scenario.m_completeOrder;

    for (index = 0; index < assigned_carryover.size(); ++index) {
        THeroID heroId = assigned_carryover[index];
        int pool = carryover_pool.size();
        int which;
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

    int gamePos;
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

    carryover_artifact[m_crossoverArrayIndex].clear();

    if (campaign_won()) {
        bCampaignCompleted[iCurrentCampaign] = true;
        if (iCurrentCampaign >= CAMPAIGN_AB
            && iCurrentCampaign < CAMPAIGN_CRAG && !bIsCheater) {
            // Evidence: Mac set_won +0x480 calls the retained get_score
            // body, then compares its result with 350.
            if (get_score() >= 350) {
                bSecretActive = 1;
            }
        }
    }

    trim_hero_pools(header);
}

// Keep heroes named by unfinished scenarios and enough of the strongest
// remaining heroes for the largest future quota. Collect items from heroes left behind.
//
// Evidence: Mac 0x98a1c tests validity before uses_pool repeats that check.
// SoD 0x4f562e uses subscript zero to keep a hero, then 0x4f5645 uses
// begin for the erase. At 0x4f56a2 the collector receives the indexed
// artifact pool directly.
VA(0x00489e20, 0x450)
MAC_ADDRESS(0x098934, 0x248)  // anchor-caller(set_won +0x5e8), retail-only
void t_campaign_state::trim_hero_pools(const t_campaign_header& header)
{
    bool wanted[kNumHeroes];
    int pool;
    int index;
    int keepCount;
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
            // Evidence: Mac 0x98a1c tests the caller's size before 0x98a30 calls
            // uses_pool, whose own 0x96074 guard remains distinct.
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
//
// Evidence: Mac 0x98b7c and SoD 3.1 at 0x4f5820 test the signed previous index
// before comparing orders. SoD indexes m_mapScores at every use. Binding
// a score reference changes the induction variables in the Windows caller.
MAC_ADDRESS(0x098b7c, 0x74)
int t_campaign_state::get_pool_scenario(int slot) const
{
    int score;
    int source = -1;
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

VA(0x0048a270, 0x2F)
MAC_ADDRESS(0x098bf0, 0x34)
void t_campaign_state::show_prolog(t_campaign_header& header)
{
    header.show_movie(iCurMap, false);
}

VA(0x0048a2a0, 0x70)
MAC_ADDRESS(0x098c24, 0x8c)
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

// Saves before version 28 contain a single fixed-size record. Newer
// saves count the scenarios, the paired hero and artifact pools, and
// finally the assigned heroes.
//
// Evidence: SoD 0x4f59d0 uses the same outer index for both pool formats. The
// modern reader looks up each vector directly and reuses the inner
// count for heroes and artifacts. Mac 0x99510..0x99584 reads the final
// list length as a byte and each hero ID as a signed word.
VA(0x0048a310, 0xB1E)
MAC_ADDRESS(0x098ec8, 0x6d4)  // t_save_game_header::load caller + member/helper graph
void t_campaign_state::read(TAbstractFile* infile, int saveVersion)
{
    int i;
    int inner;
    m_mapScores.clear();
    carryover_pool.clear();

    if (saveVersion < SAVE_FORMAT_EXTENDED_AB) {
        t_old_campaign saved;
        infile->read(&saved, sizeof(saved));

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
        //
        // Evidence: SoD keeps the loop at 0x4f5ab0. Complete copies 4 + 2 + 1
        // bytes at 0x48a406 from the same loop over the Boolean fields.
        for (i = 0; i < CAMPAIGN_AB; ++i)
            bCampaignCompleted[i] = saved.bCampaignCompleted[i];

        m_mapScores.resize(saved.NumMapRegions);
        for (i = 0; i < saved.NumMapRegions; ++i) {
            t_scenario_state& scenario = m_mapScores[i];
            // Evidence: Retail +0x191 preserves this field assignment order.
            scenario.m_days = saved.iCurDays[iCurrentCampaign][i];
            scenario.m_index = g_legacyCampaignScenarioIndices[iCurrentCampaign][i];
            scenario.m_score = saved.score[iCurrentCampaign][i];
            scenario.m_completed = saved.bMapWon[iCurrentCampaign][i];
        }

        carryover_pool.resize(t_old_campaign::POOL_COUNT);
        carryover_artifact.resize(t_old_campaign::POOL_COUNT);

        for (i = 0; i < t_old_campaign::POOL_COUNT; ++i) {
            std::vector<hero>& heroPool = carryover_pool[i];
            heroPool.resize(saved.carryover_pool_size[i]);

            for (inner = 0;
                 inner < saved.carryover_pool_size[i]; ++inner) {
                convertLegacyCampaignHero(heroPool[inner],
                                          saved.carryover_pool[i][inner]);
            }
        }
        return;
    }

    bIsCheater = read_uchar(infile) != 0;
    if (saveVersion >= SAVE_FORMAT_SECRET_CAMPAIGN) {
        bSecretActive = read_uchar(infile) != 0;
    } else {
        // Dead in retail (never reached; SoD 3.1 /Od 0x4f5d6b, unconfirmed in Complete):
        // Saves before version 28 already returned above.
        bSecretActive = false;
    }
    iCurMap = read_uchar(infile);
    iCurrentCampaign = read_uchar(infile);
    if (saveVersion < SAVE_FORMAT_EXPANDED_CAMPAIGN_LIST
            && iCurrentCampaign == PRE36_CUSTOM_CAMPAIGN)
        iCurrentCampaign = CAMPAIGN_CUSTOM;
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

    int count = read_uchar(infile);
    int size;
    m_mapScores.resize(count);
    for (i = 0; i < count; ++i)
        m_mapScores[i].read(infile);

    count = read_uchar(infile);
    carryover_pool.resize(count);
    carryover_artifact.resize(count);

    for (i = 0; i < count; ++i) {
        std::vector<hero>& heroPool = carryover_pool[i];
        size = read_uchar(infile);
        heroPool.resize(size);
        for (inner = 0; inner < size; ++inner)
            heroPool[inner].load(infile, saveVersion);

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
}

// Evidence: before version 28 each hero occupies 0x462 bytes.
// The generated constructor initializes bases and members in declaration
// order. t_campaign_state::read passes it to the 16-element iterator.
VA_COMPGEN(0x0048AE30, 0x5D, CLASS_CTOR, t_old_hero)
MAC_COMPGEN_ADDRESS(0x09959c, 0x70, CLASS_CTOR, t_old_hero)

// The outer pool count covers both vectors. Hero counts use a byte,
// artifact counts use a word, and assigned hero IDs use signed words.
VA(0x0048ae90, 0x370)
MAC_ADDRESS(0x09960c, 0x3b4)  // link-order successor of t_old_hero's ctor, t_campaign_state::read's mirror
void t_campaign_state::write(TAbstractFile* outfile)
{
    unsigned int index;
    unsigned int inner;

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

// Evidence: t_campaign_state::read's retained Dinkumware helper cluster.
VA_COMPGEN(0x004013D0, 0x28, VECTOR_CONSTRUCTOR_ITERATOR, t_old_hero)

VA_COMPGEN(0x00404140, 0x03, VECTOR_DESTROY, type_artifact)

VA_COMPGEN(0x0048B440, 0x21, VECTOR_SIZE, t_scenario_state)

VA_COMPGEN(0x0048B470, 0x23, VECTOR_SIZE, hero)

VA_COMPGEN(0x004AF4E0, 0x13, VECTOR_SIZE, hero_vector)

VA_COMPGEN(0x0048C270, 0x285, VECTOR_INSERT, hero_vector)

VA_COMPGEN(0x0048C7A0, 0x285, VECTOR_INSERT, type_artifact_vector)

// Evidence: The single-element arms of the same two overload groups (vector<hero> and
// vector<type_artifact>).
VA_COMPGEN(0x0048c0e0, 0x183, VECTOR_INSERT, hero_vector)

VA_COMPGEN(0x0048c610, 0x183, VECTOR_INSERT, type_artifact_vector)

VA_COMPGEN(0x0048CA30, 0x6A, VECTOR_ERASE, type_artifact_vector)

VA_COMPGEN(0x0048CAE0, 0x2E4, VECTOR_INSERT, t_scenario_state)

VA_COMPGEN(0x0048CDD0, 0x44, VECTOR_ERASE, t_scenario_state)

VA_COMPGEN(0x0048D060, 0x331, VECTOR_INSERT, hero)

VA_COMPGEN(0x0048D3A0, 0x6D, VECTOR_ERASE, hero)

VA_COMPGEN(0x0054D330, 0x246, VECTOR_INSERT, type_artifact)

VA(0x0048b200, 0x80)
DC_ADDRESS(0x07d374, 0x4a)
MAC_ADDRESS(0x0999c0, 0x74)
OD_ADDRESS(0x4f6b70, 0xb0)
DC_LOC(198, 8)
int t_campaign_state::get_score() const
{
    int totalScore = 0;
    int numScores = 0;

    for (unsigned int i = 0; i < m_mapScores.size(); ++i) {
        if (m_mapScores[i].m_completed && m_mapScores[i].m_score >= 0) {
            totalScore += m_mapScores[i].m_score;
            ++numScores;
        }
    }

    if (!numScores)
        return 0;
    return ((totalScore + numScores / 2) / numScores) * 5;
}

VA(0x0048b280, 0x57)
DC_ADDRESS(0x07d3c0, 0x60)
MAC_ADDRESS(0x099a34, 0x44)
OD_ADDRESS(0x4f6c50, 0x70)
DC_LOC(209, 8)
int t_campaign_state::get_total_time() const
{
    int totalTime = 0;

    for (unsigned int i = 0; i < m_mapScores.size(); ++i) {
        if (m_mapScores[i].m_completed)
            totalTime += m_mapScores[i].m_days;
    }

    return totalTime;
}

VA(0x0048b2e0, 0x8C)
MAC_ADDRESS(0x099a78, 0xc8)
OD_ADDRESS(0x4f6ce0, 0x99)
void t_campaign_state::start_scenario(int option)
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

VA_COMPGEN(0x0048C500, 0xA3, VECTOR_ERASE, hero_vector)

// Evidence: convert_placeholders and trim_hero_pools instantiate the two sorts.
VA_COMPGEN(0x0048eec0, 0x3ED, STD_SORT_0, t_hero_placeholder_f_compare_placeholders)

VA_COMPGEN(0x0048f630, 0x1AE, STD_SORT, t_hero_placeholder_f_compare_placeholders)

VA_COMPGEN(0x0048f7e0, 0x159, STD_SORT, hero_f_compare_heroes)

VA_COMPGEN(0x0048f2b0, 0x333, STD_SORT_0, hero_f_compare_heroes)

VA_COMPGEN(0x0048fa40, 0x1D7, STD_MEDIAN, hero_f_compare_heroes)

VA_COMPGEN(0x0048f940, 0xF4, STD_UNGUARDED_INSERT, hero_f_compare_heroes)

VA_COMPGEN(0x0048fc20, 0x195, STD_UNGUARDED_PARTITION, hero_f_compare_heroes)

VA_COMPGEN(0x0048d9a0, 0xCB, BITSET_XRAN, Bitset145)

VA_COMPGEN(0x0048da70, 0xCB, BITSET_XRAN, Bitset8)

VA_COMPGEN(0x0048d440, 0x3E, VECTOR_UCOPY, hero)

VA_COMPGEN(0x0048d8d0, 0x38, VECTOR_UCOPY, type_artifact_vector)

VA_COMPGEN(0x0048e880, 0x3B, STD_COPY_BACKWARD, hero)

VA_COMPGEN(0x0048e850, 0x2A, STD_FILL, hero)

VA_COMPGEN(0x0048d970, 0x2C, VECTOR_UFILL, hero)

// Evidence: CatchableType's copyFunction selects this overload, not the string ctor.
VA_COMPGEN(0x00404700, 0x157, IMPLICIT_COPY_CTOR, out_of_range)

VA_COMPGEN(0x0048c5b0, 0x53, VECTOR_DESTROY, hero_vector)

VA_COMPGEN(0x0045ff30, 0x2C0, VECTOR_COPY_ASSIGN, hero)

VA_COMPGEN(0x00460850, 0x4B1, IMPLICIT_COPY_CTOR, hero)
MAC_COMPGEN_ADDRESS(0x06bd4c, 0x3e4, IMPLICIT_COPY_CTOR, hero)

VA_COMPGEN(0x004603a0, 0x355, STD_CONSTRUCT, hero)

VA_COMPGEN(0x0048b4e0, 0x1E1, FILEBUF_OVERFLOW, char)

VA_COMPGEN(0x0048b6d0, 0x1B0, FILEBUF_PBACKFAIL, char)

VA_COMPGEN(0x0048b880, 0x30, FILEBUF_UNDERFLOW, char)

VA_COMPGEN(0x0048b8b0, 0x1E9, FILEBUF_UFLOW, char)

VA_COMPGEN(0x0048baa0, 0x86, FILEBUF_SEEKOFF, char)

VA_COMPGEN(0x0048bb30, 0x188, FILEBUF_SEEKPOS, char)

VA_COMPGEN(0x0048bcc0, 0x32, FILEBUF_SETBUF, char)

VA_COMPGEN(0x0048bd00, 0x1B, FILEBUF_SYNC, char)

VA_COMPGEN(0x0048bd20, 0x21, SCALAR_DELETING_DTOR, basic_filebuf)

VA_COMPGEN(0x0048bea0, 0x58, STREAMBUF_INIT, char)

VA_COMPGEN(0x0048ce20, 0x23, VECTOR_CAPACITY, hero)

VA_COMPGEN(0x0048d410, 0x26, VECTOR_DESTROY, hero)

VA_COMPGEN(0x0048ce50, 0x210, VECTOR_INSERT, hero)

VA_COMPGEN(0x0048d4b0, 0xE2, FILEBUF_INIT, char)

VA_COMPGEN(0x0048dc10, 0x35, VECTOR_UCOPY, type_artifact)

VA_COMPGEN(0x00488e60, 0x4B, CLASS_CTOR, locale)

VA_COMPGEN(0x0048d800, 0x19, CLASS_CTOR, locale)

VA_COMPGEN(0x0048d860, 0x38, VECTOR_UCOPY, hero_vector)

VA_COMPGEN(0x0048d8a0, 0x29, VECTOR_UFILL, hero_vector)

VA_COMPGEN(0x0048d910, 0x29, VECTOR_UFILL, type_artifact_vector)

// Evidence: SoD 3.1 0x4fb9b0 follows the two nested vector fills and precedes
// the hero fill, as here. Other four-byte specializations share this copy.
VA_COMPGEN(0x0048d940, 0x26, VECTOR_UFILL, THeroID)

VA_COMPGEN(0x0048dcc0, 0x285, STD_FILL, hero_vector)

VA_COMPGEN(0x0048df50, 0x2C9, STD_COPY_BACKWARD, hero_vector)

VA_COMPGEN(0x0048e4f0, 0x1A0, STD_FILL, type_artifact_vector)

VA_COMPGEN(0x0048e690, 0x1B1, STD_COPY_BACKWARD, type_artifact_vector)

VA_COMPGEN(0x0048eb60, 0x67, CLASS_CTOR, codecvt)

VA_COMPGEN(0x0048ec10, 0x18, CODECVT_DO_LENGTH, char)

// Evidence: both starting option records use vector helpers.
// Hero choices and type_artifact have equal widths, and their _Ucopy
// methods fold together. The hero choice retains a separate _Ufill.
VA_COMPGEN(0x0048dba0, 0x31, VECTOR_UCOPY, t_crossover_option)

VA_COMPGEN(0x0048dbe0, 0x28, VECTOR_UFILL, t_crossover_option)

VA_COMPGEN(0x0048dc50, 0x2C, VECTOR_UFILL, t_start_hero_option)

VA_COMPGEN(0x0048e9e0, 0xB, STD_CONSTRUCT, t_crossover_option)

// Evidence: The prerequisite vector appends one bool at a time. Mac uses MSL's
// packed insert at 0x9d354. VC6 copies one byte per element.
VA_COMPGEN(0x0048bf00, 0x1AD, VECTOR_INSERT_SINGLE, bool)

VA_COMPGEN(0x0048db40, 0x24, VECTOR_UCOPY, bool)

// Evidence: rmg_terrain emits a byte-identical vector<unsigned char> _Ufill for its
// own retained 0x5b8060.
VA_COMPGEN(0x0048db70, 0x24, VECTOR_UFILL, bool)

VA_COMPGEN(0x0048e9d0, 0x09, STD_CONSTRUCT, bool)

VA_COMPGEN(0x0048bd50, 0x14F, IMPLICIT_DTOR, basic_filebuf)

VA_COMPGEN(0x0048d5a0, 0x22E, FILEBUF_INITCVT, char)

VA_COMPGEN(0x0048d820, 0x3B, STREAMBUF_GETLOC, char)

// Evidence: The string constructor is separate from the exception copy at 0x404700.
VA_COMPGEN(0x00487bd0, 0x160, CLASS_NONCOPY_CTOR, out_of_range)

// Evidence: Const and mutable sources share this copy.
VA_COMPGEN(0x0048dc80, 0x3B, STD_COPY, hero)

VA_COMPGEN(0x0048e220, 0x2C6, STD_COPY, hero_vector)

VA_COMPGEN(0x0048ece0, 0x37, BITSET_TEST, Bitset129)

VA_COMPGEN(0x0048ed20, 0x25, BITSET_TIDY, Bitset129)

// Evidence: bitset<129>::reference::operator=, called by t_scenario::read and
// game::load_map.
VA_COMPGEN(0x0048ead0, 0x6A, BITSET_REFERENCE_ASSIGN, Bitset129)

VA_COMPGEN(0x0054c6f0, 0x39, VECTOR_ERASE, type_artifact)

// Evidence: The facet's installation and teardown: _Addfac copies the locale, adds
// the codecvt and hands the locale back; _Tidyfac's _Save parks the facet
// under a `_Lockit` and registers _Tidy with atexit.
VA_COMPGEN(0x0048e8c0, 0x102, LOCALE_ADDFAC_CODECVT, char)

VA_COMPGEN(0x0048ec60, 0x7B, TIDYFAC_CODECVT_SAVE, char)

VA_COMPGEN(0x0048ed50, 0x92, TIDYFAC_CODECVT_TIDY, char)

VA_COMPGEN(0x0048ebd0, 0x3, CODECVT_BASE_DO_ALWAYS_NOCONV, char)

VA_COMPGEN(0x0048ebe0, 0x6, CODECVT_BASE_DO_ENCODING, char)

VA_COMPGEN(0x0048ebf0, 0x1C, CODECVT_DO_IN, char)

VA_COMPGEN(0x0048ec30, 0x21, SCALAR_DELETING_DTOR, codecvt)
