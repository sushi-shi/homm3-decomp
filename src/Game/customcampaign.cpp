// 11 functions in the Dreamcast roster; 20 compiler-generated $-thunks
// omitted. The older-revision carcass is not claimed from roster order
// alone.
#include "text.h"
#include "va.h"
#include "homm3_minmax.h"
#include "bitset_iterator.h"

#include <algorithm>
#ifdef _WIN32
#include <direct.h>
#endif
#include <fstream>
#include <string.h>
#include <strstream>

#include "customcampaign.h"

#include "abstractfile.h"
#include "artifact.h"
#include "packed_bits.h"
#include "campaignbrief.h"
#include "castle.h"
#include "customcampaign_legacy.h"
#include "gzinflatebuf.h"
#include "hero.h"
#include "bitmap16.h"
#include "campaignmap.h"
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
#include "soundmgr.h"
#include "sskilltraits.h"
#include "terrain.h"
#include "textresource.h"
#include "town.h"
#include "winmgr.h"

// Retail initial data; dimensions follow the typed table consumers.
DATA(0x006755b8) const char* g_campaignBuildingIconNames[kNumTownTypes][MAX_BUILDING_TYPE] = {
    {
    "BoCsMag1.pcx", "BoCsMag2.pcx", "BoCsMag3.pcx", "BoCsMag4.pcx", "BoCsMag5.pcx", "BoCsTav1.pcx", "BoCsDock.pcx", "BoCsCas1.pcx",
    "BoCsCas2.pcx", "BoCsCas3.pcx", "BoCsHal1.pcx", "BoCsHal2.pcx", "BoCsHal3.pcx", "BoCsHal4.pcx", "BoCsMrk1.pcx", "BoCsMrk2.pcx",
    "BoCsBlak.pcx", "BoCsLite.pcx", "BoCsGr1H.pcx", "BoCsGr2H.pcx", "", "BoCsCv2S.pcx", "BoCsTav2.pcx", "",
    "", "", "BoCsHoly.pcx", "", "", "", "BoCsPik1.pcx", "BoCsMrk1.pcx",
    "BoCsGr1.pcx", "BoCsSwd1.pcx", "BoCsMon1.pcx", "BoCsCv1.pcx", "BoCsAng1.pcx", "BoCsPik2.pcx", "BoCsMrk2.pcx", "BoCsGr2.pcx",
    "BoCsSwd1.pcx", "BoCsMon2.pcx", "BoCsCv2.pcx", "BoCsAng2.pcx"
},
    {
    "BoRMag1.pcx", "BoRMag2.pcx", "BoRMag3.pcx", "BoRMag4.pcx", "BoRMag5.pcx", "BoRTav.pcx", "", "BoRCas1.pcx",
    "BoRCas2.pcx", "BoRCas3.pcx", "BoRHal1.pcx", "BoRHal2.pcx", "BoRHal3.pcx", "BoRHal4.pcx", "BoRMrk1.pcx", "BoRMrk2.pcx",
    "BoRAid.pcx", "BoRGar1.pcx", "BoRDwf1h.pcx", "BoRDwf2h.pcx", "", "BoRGar2.pcx", "", "",
    "BoRTre1h.pcx", "BoRTre2h.pcx", "BoRHoly.pcx", "", "", "", "BoRCen1.pcx", "BoRDwf1.pcx",
    "BoRElf1.pcx", "BoRPeg1.pcx", "BoRTre1.pcx", "BoRUni1.pcx", "BoRDra1.pcx", "BoRCen2.pcx", "BoRDwf2.pcx", "BoRElf2.pcx",
    "BoRPeg2.pcx", "BoRTre2.pcx", "BoRUni2.pcx", "BoRDra2.pcx"
},
    {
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
    "BoEcast2.pcx", "BoEcast3.pcx", "BoEhall1.pcx", "BoEhall2.pcx", "BoEhall3.pcx", "BoEhall4.pcx", "BoEmark1.pcx", "BoEmarkS.pcx",
    "BoEblack.pcx", "BoEmarkA.pcx", "BoDhrd1.pcx", "BoDhrd2.pcx", "", "BoEuniv.pcx", "", "",
    "", "", "BoEgrail.pcx", "", "", "", "BoEdn_0.pcx", "BoEdn_1.pcx",
    "BoEdn_2.pcx", "BoEdn_3.pcx", "BoEdn_4.pcx", "BoEdn_5.pcx", "BoEdn_6.pcx", "BoEup_0.pcx", "BoEup_1.pcx", "BoEup_2.pcx",
    "BoEup_3.pcx", "BoEup_4.pcx", "BoEup_5.pcx", "BoEup_6.pcx"
}
};
// The two per-video tables MapTextStruct::Play indexes with `video`. Each is
// referenced from exactly one site in the whole image - that body - so
// customcampaign.obj owns both. Initial contents recovered from the pinned
// Complete image.
DATA(0x0063d734) const int g_campaignVideoIds[101] = { 38, 39, 40, 45, 46, 47, 41, 42, 43, 48, 49, 50, 51, 55, 62, 56, 57, 58, 52, 53, 54, 59, 60, 61, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 102, 103, 104, 105, 106, 107, 113, 114, 115, 116, 117, 97, 98, 99, 100, 101, 108, 109, 110, 111, 112, 118, 119, 120, 121, 122, 136, 137, 138, 139, 140, 123, 124, 125, 126, 127, 128, 129, 130, 131, 132, 133, 134, 135 };
// DC CampaignVoice contains the RoE campaign narration stems.
DATA(0x00675be8) char* CampaignVoice[101] = { "g1a", "g1b", "g1c", "e1a", "e1b", "e1c", "n1a", "n1b", "n1c_d", "g2a", "g2b", "g2c", "g2d", "e2a", "e2Ae", "e2b", "e2c", "e2d", "g3a", "g3b", "g3c", "s1a", "s1b", "s1c", "ABvoAB1", "ABvoAB2", "ABvoAB3", "ABvoAB4", "ABvoAB5", "ABvoAB6", "ABvoAB7", "ABvoAB8", "ABvoAB9", "ABvoDB1", "ABvoDB2", "ABvoDB3", "ABvoDB4", "ABvoDB5", "ABvoDS1", "ABvoDS2", "ABvoDS3", "ABvoDS4", "ABvoDS5", "ABvoFL1", "ABvoFL2", "ABvoFL3", "ABvoFL4", "ABvoFL5", "ABvoFW1", "ABvoFW2", "ABvoFW3", "ABvoFW4", "ABvoFW5", "ABvoPF1", "ABvoPF2", "ABvoPF3", "ABvoPF4", "H3x2BBa", "H3x2BBb", "H3x2BBc", "H3x2BBd", "H3x2BBe", "H3x2BBf", "H3x2ELa", "H3x2ELb", "H3x2ELc", "H3x2ELd", "H3x2ELe", "H3x2HSa", "H3x2HSb", "H3x2HSc", "H3x2HSd", "H3x2HSe", "H3x2NBa", "H3x2NBb", "H3x2NBc", "H3x2NBd", "H3x2NBe", "H3x2RNa", "H3x2RNb", "H3x2RNc", "H3x2RNd", "H3x2RNe", "H3x2SPa", "H3x2SPb", "H3x2SPc", "H3x2SPd", "H3x2SPe", "H3x2UAa", "H3x2UAb", "H3x2UAc", "H3x2UAd", "H3x2UAe", "H3x2UAf", "H3x2UAg", "H3x2UAh", "H3x2UAi", "H3x2UAj", "H3x2UAk", "H3x2UAl", "H3x2UAm" };
// Scenario ordinals used when the fixed legacy matrices are promoted to the
// current variable-length CampaignScenarioInfo vector.
// Pinned Windows 0x63d8c8 and Mac code 0x2a4698 contain the same
// seven four-entry rows; these are initialized ordinals, not BSS.
DATA(0x0063d8c8) static const int g_legacyCampaignScenarioIndices[CAMPAIGN_AB][4] = {
    {0, 0, 0, 0},
    {0, 0, 0, 0},
    {0, 1, 0, 0},
    {0, 0, 0, 0},
    {0, 1, 0, 0},
    {0, 0, 0, 0},
    {0, 0, 0, 0}
};

// StartMusic and MapTextStruct::Play read the campaign music cue table
// through g_campaignMusicTraits, the reference cell campaignmusic.cpp defines
// at .data 0x66c218.

// The campaign file version at which a scenario's crossover-artifact plane
// widened from 129 bits to 144; ScenarioStruct::Read still reads and widens
// the narrow plane below it.
static const int g_campaignVersionWideArtifacts = 6;

static const int g_crossoverPrimaryArtifactSlots = 16;
static const int g_crossoverBonusAmount = 4;
static const int g_crossoverPatrolRadius = 10;

// MapTextStruct::Play's own domain. Every value is retail's; the names are
// ROLE inventions - no Dreamcast row survives for this Complete-only body.
// The two video ordinals that select the lowered origin are the compare set
// the entry chain tests (`== 0x11`, `>= 0x18 && != 0x45`), and the id the
// sixth VideoOpen argument is switched on happens to share the lowered
// origin's value without being the same quantity.
static const int g_campaignVideoLowered = 0x11;
static const int g_campaignVideoFirstLowered = 0x18;
static const int g_campaignVideoRaised = 0x45;
static const int g_campaignVideoLoweredY = 100;
static const int g_campaignVideoNoFade = 100;
// The subtitle strip: 608 wide at the screen's (96, 510), 82 tall, scrolled
// one line at a time. The strip bitmap is one font line taller than the text
// so the first line can slide in.
static const int g_campaignSubtitleWidth = 0x260;
static const int g_campaignSubtitleHeight = 0x52;
static const int g_campaignSubtitleX = 0x60;
static const int g_campaignSubtitleY = 0x1fe;
static const int g_campaignSubtitleScrollMargin = 0x4d;
static const int g_campaignSubtitleColor = 0x11f;
static const int g_campaignScrollInterval = 0x8e;
static const int g_campaignLingerMs = 3000;
static const int g_campaignVideoLingerMs = 5000;

// The TAbstractFile view of a streambuf: Read is sgetn, Write is sputn.
// Size 8 is byte-proven by every stack instance (vftable, streambuf*).
class TStreamBufFile : public TAbstractFile {
public:
    TStreamBufFile(std::streambuf* newBuffer) : m_buffer(newBuffer) {}
    virtual int read(void* data, int size);         // 0x483f10
    virtual int write(const void* data, int size);  // 0x483f30

    std::streambuf* m_buffer;  // +4
};

// The campaign stream adapter owns these two virtuals and its local
// constructor above.
VA(0x00483f10, 0x17)
MAC_ADDRESS(0x091bfc, 0x30)
int TStreamBufFile::read(void* data, int size)
{
    return m_buffer->sgetn(static_cast<char*>(data), size);
}

VA(0x00483f30, 0x17)
MAC_ADDRESS(0x091c2c, 0x30)
int TStreamBufFile::write(const void* data, int size)
{
    return m_buffer->sputn(static_cast<const char*>(data), size);
}

// The primary-total plus 28 secondary-skill sum moved with campaign hero
// sorting into this TU.
VA(0x00483f50, 0x26)
DC_ADDRESS(0x0a8ba0, 0xcc)
MAC_ADDRESS(0x091c5c, 0xdc)
DC_LOC(3275, 11)  // game.cpp
int hero_power(hero* this_hero)
{
    int pri_skill = this_hero->get_primary_skill_total();
    int sec_skill = 0;
    // DC game.cpp:3281 reads the array in place.
    for (int skill = 0; skill < kNumSecSkills; ++skill)
        sec_skill += this_hero->SSLevel[skill];
    // DC line 3284 adds sec_skill to pri_skill.
    return pri_skill + sec_skill;
}

struct CrossoverHeroStronger {
    bool operator()(hero& lhs, hero& rhs) const;
};

// DC compare_heroes (game.cpp:3288, dc 0xa8c6c) returns a signed qsort
// difference after score and experience. Complete uses this bool predicate
// on hero references and adds hero ID as the final tie-break for std::sort.
VA(0x00483f80, 0x9B)
MAC_ADDRESS(0x091d38, 0xbc)  // retained written predicate; score/experience/hero-id ordering
bool CrossoverHeroStronger::operator()(hero& lhs, hero& rhs) const
{
    int leftValue = hero_power(&lhs);
    int rightValue = hero_power(&rhs);
    if (leftValue != rightValue)
        return leftValue > rightValue;
    leftValue += lhs.experience;
    rightValue += rhs.experience;
    if (leftValue != rightValue)
        return leftValue > rightValue;
    return lhs.id > rhs.id;
}

// --- the eight campaign start bonuses ---
// Mac emits this destructor after CrossoverHeroStronger. On Windows the
// base deleting destructor precedes SpellBonus::read at 0x484020.
VA(0x00485370, 0x7)
MAC_ADDRESS(0x091df4, 0x48)
t_start_bonus::~t_start_bonus()
{
}

VA_COMPGEN(0x00484020, 0x23, SCALAR_DELETING_DTOR, t_start_bonus)

VA(0x00484050, 0x3D)
MAC_ADDRESS(0x091f98, 0x84)
void t_start_spell_bonus::read(TAbstractFile* file)
{
    m_hero = readValue<short>(file);
    m_spell = readValue<unsigned char>(file);
}

// The concrete false predicates share one folded body; the abstract base's
// slot is __purecall.
MAC_ADDRESS(0x09201c, 0x8)
bool t_start_spell_bonus::usesBitmapIcon() const
{
    return false;
}

VA(0x00484090, 0x6)
MAC_ADDRESS(0x092024, 0x8)
const char* t_start_spell_bonus::getIconResourceName() const
{
    return DATA_COMPGEN(0x00677248, spellBonusDefName, "SpellBon.def");
}

VA(0x004840a0, 0x25)
MAC_ADDRESS(0x092034, 0x40)
void t_start_spell_bonus::apply(int whichPlayer) const
{
    hero* target = getCampaignBonusHero(m_hero, whichPlayer);
    if (target != NULL)
        target->AddSpell(m_spell);
}

// The shared hero picker. numHeroes is re-read from the record on every
// pass, and hero_power is inlined at both sites of the natural best-first
// expression.
VA(0x004840d0, 0x155)
MAC_ADDRESS(0x091e3c, 0x158)
hero* getCampaignBonusHero(int heroSelector, int whichPlayer)
{
    hero* best = NULL;
    playerData* player = &gpGame->player[whichPlayer];
    switch (heroSelector) {
    case kMostPowerfulHero: {
        for (int heroIndex = 0; heroIndex < player->numHeroes; ++heroIndex) {
            int heroId = player->heroes[heroIndex];
            hero* candidate = gpGame->GetHero(heroId);
            if (!best || hero_power(best) < hero_power(candidate))
                best = candidate;
        }
        return best;
    }
    case kGeneratedHero:
        if (player->numHeroes == 0)
            return NULL;
        if (player->heroes[0] == eHeroNone)
            return NULL;
        return gpGame->GetHero(player->heroes[0]);
    case eHeroNone:
        return NULL;
    }
    hero* chosen = gpGame->GetHero(heroSelector);
    return chosen->playerOwner == whichPlayer ? chosen : NULL;
}

// The two spell rows share the general-text pair 708/709: the campaign
// brief shows one for a learned spell and one for the scroll that
// carries it.
VA(0x00484230, 0x46)
MAC_ADDRESS(0x092074, 0x70)
std::string t_start_spell_bonus::getText() const
{
    return format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_ITEM_FORMAT], akSpellTraits[m_spell].m_name);
}

VA(0x00484280, 0x46)
MAC_ADDRESS(0x0920e4, 0x70)
std::string t_start_spell_scroll_bonus::getText() const
{
    return format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_SCROLL_FORMAT], akSpellTraits[m_spell].m_name);
}

VA(0x004842d0, 0x3B)
MAC_ADDRESS(0x092154, 0x58)
void t_start_spell_scroll_bonus::apply(int whichPlayer) const
{
    hero* target = getCampaignBonusHero(m_hero, whichPlayer);
    if (target != NULL) {
        // Complete stores this spell as an unsigned byte; the canonical scroll constructor takes DC SpellID.
        type_artifact scroll(static_cast<SpellID>(m_spell) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */);
        target->GiveArtifact(scroll, 0, false);
    }
}

// SCampaign::isCurrentScenario for the two campaign tests measures 85.88
// (t_start_building_bonus::apply keeps its call); retail branches on the
// fields here.
VA(0x00484310, 0x1D5)
MAC_ADDRESS(0x0921ac, 0x218)
void t_start_creature_bonus::apply(int whichPlayer) const
{
    playerData* player = &gpGame->player[whichPlayer];
    if ((gpGame->sCampaign.getCurrentCampaign() == CAMPAIGN_GOOD2 &&
         gpGame->sCampaign.getCurrentMap() == GAME_SCENARIO_0) ||
        (gpGame->sCampaign.getCurrentCampaign() == CAMPAIGN_GOOD3 &&
         gpGame->sCampaign.getCurrentMap() == GAME_SCENARIO_1)) {
        int creature = m_creature;
        int faction = gpGame->getAlignment(creature);
        for (int townIndex = 0; townIndex < player->numTowns; ++townIndex) {
            town* garrison = gpGame->GetTown(player->towns[townIndex]);
            if (garrison->townType == faction) {
                garrison->get_army().Add(creature, m_count, -1);
                return;
            }
        }
    }
    hero* target = getCampaignBonusHero(m_hero, whichPlayer);
    if (target == NULL)
        return;
    if (target->heroArmy.Add(m_creature, m_count, -1) != 0)
        return;
    int i;
    for (i = 0; i < player->numHeroes; ++i) {
        hero* other = gpGame->GetHero(player->heroes[i]);
        if (other->heroArmy.Add(m_creature, m_count, -1) != 0)
            return;
    }
    for (i = 0; i < player->numTowns; ++i) {
        town* garrison = gpGame->GetTown(player->towns[i]);
        if (garrison->get_army().Add(m_creature, m_count, -1) != 0)
            return;
    }
}

VA(0x004844f0, 0x51)
MAC_ADDRESS(0x0923c4, 0xb8)
void t_start_creature_bonus::read(TAbstractFile* file)
{
    m_hero = readValue<short>(file);
    m_creature = readValue<short>(file);
    m_count = readValue<unsigned short>(file);
}

MAC_ADDRESS(0x09247c, 0x8)
bool t_start_creature_bonus::usesBitmapIcon() const
{
    return false;
}

VA(0x00484550, 0x6)
MAC_ADDRESS(0x092484, 0x8)
const char* t_start_creature_bonus::getIconResourceName() const
{
    return "twcrport.def";
}

VA(0x00484560, 0x7)
MAC_ADDRESS(0x09248c, 0xc)
int t_start_creature_bonus::getIconIndex() const
{
    return m_creature + 2;
}

// Singular against plural on a count of exactly one, and an empty name
// for any creature outside the 0..150 table.
VA(0x00484570, 0x7A)
MAC_ADDRESS(0x092498, 0xac)
std::string t_start_creature_bonus::getText() const
{
    const char* name;
    if (m_creature < 0 || m_creature > g_creatureTypeLast)
        name = "";
    else if (m_count == 1)
        name = akCreatureTypeTraits[m_creature].m_name;
    else
        name = akCreatureTypeTraits[m_creature].m_plural_name;
    return format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_QUANTITY_FORMAT], m_count, name);
}

VA(0x004845f0, 0x24)
MAC_ADDRESS(0x092544, 0x4c)
void t_start_building_bonus::read(TAbstractFile* file)
{
    unsigned char building;
    file->read(&building, sizeof(unsigned char));
    m_building = building;
}

VA(0x00484620, 0x3)
MAC_ADDRESS(0x092590, 0x8)
bool t_start_building_bonus::usesBitmapIcon() const
{
    return true;
}

VA(0x00484630, 0x17)
MAC_ADDRESS(0x092598, 0x20)
const char* t_start_building_bonus::getIconResourceName() const
{
    return g_campaignBuildingIconNames[m_town][m_building];
}

VA(0x00484650, 0x146)
MAC_ADDRESS(0x0925b8, 0x1d0)
void t_start_building_bonus::apply(int whichPlayer) const
{
    playerData* player = &gpGame->player[whichPlayer];
    CMapHeaderData::TPlayerSlotAttributes* slot =
        &gpGame->sMapHeader.PlayerSlotAttributes[whichPlayer];
    if (player->numTowns == 0)
        return;
    if (gpGame->sCampaign.isCurrentScenario(CAMPAIGN_GOOD2,
                                             GAME_SCENARIO_3)
        && m_building == 0) {
        for (int townIndex = 0; townIndex < player->numTowns; ++townIndex) {
            town* each = gpGame->GetTown(player->towns[townIndex]);
            each->BuildBuilding(m_building, false, false);
        }
        return;
    }
    town* target = NULL;
    if (slot->m_hasMainTown) {
        int townId = gpGame->GetTownId(slot->CastleLoc.x, slot->CastleLoc.y,
                                       slot->CastleLoc.z);
        if (townId >= 0)
            target = gpGame->GetTown(townId);
    }
    if (target == NULL)
        target = gpGame->GetTown(player->towns[0]);
    if (m_building >= DWELLING_0_UPG_ID)
        target->BuildBuilding(m_building - TOWN_DWELLING_COUNT, false, false);
    target->BuildBuilding(m_building, false, false);
}

VA(0x004847a0, 0x3C)
MAC_ADDRESS(0x092790, 0x70)
std::string t_start_building_bonus::getText() const
{
    const char* format = (*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_ITEM_FORMAT];
    return format_string(format, GetBuildingName(m_town, m_building));
}

VA(0x004847e0, 0x22)
MAC_ADDRESS(0x092800, 0x28)
void t_start_building_bonus::setTown(int town)
{
    m_town = town;
    m_building = g_eventBuildingIds[town][m_building];
}

MAC_ADDRESS(0x092828, 0x8)
bool t_start_artifact_bonus::usesBitmapIcon() const
{
    return false;
}

VA(0x00484810, 0x6)
MAC_ADDRESS(0x092830, 0x8)
const char* t_start_artifact_bonus::getIconResourceName() const
{
    return DATA_COMPGEN(0x00677258, artifactBonusDefName, "ArtifBon.def");
}

VA(0x00484820, 0x40)
MAC_ADDRESS(0x092840, 0x6c)
std::string t_start_artifact_bonus::getText() const
{
    return format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_ITEM_FORMAT],
                         akArtifactTraits[m_artifact].m_name);
}

VA(0x00484860, 0x3B)
MAC_ADDRESS(0x0928ac, 0x58)
void t_start_artifact_bonus::apply(int whichPlayer) const
{
    hero* target = getCampaignBonusHero(m_hero, whichPlayer);
    if (target != NULL) {
        // Complete stores this bonus as a signed word; the canonical artifact constructor takes DC TArtifact.
        type_artifact granted(static_cast<TArtifact>(m_artifact) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */);
        target->GiveArtifact(granted, 0, false);
    }
}

VA(0x004848a0, 0x38)
MAC_ADDRESS(0x092904, 0x8c)
void t_start_artifact_bonus::read(TAbstractFile* file)
{
    short value;
    file->read(&value, sizeof(short));
    m_hero = value;
    file->read(&value, sizeof(short));
    m_artifact = value;
}

MAC_ADDRESS(0x092990, 0x8)
bool t_start_primary_skill_bonus::usesBitmapIcon() const
{
    return false;
}

VA(0x004848e0, 0x6)
MAC_ADDRESS(0x092998, 0x8)
const char* t_start_primary_skill_bonus::getIconResourceName() const
{
    return DATA_COMPGEN(0x00677268, primarySkillBonusDefName, "PSkilBon.def");
}

// The frame is the strongest of the four deltas, and ties keep the FIRST:
// the compare is `>` against a running best that starts at zero, so an
// all-negative row still answers 0.
VA(0x004848f0, 0x1E)
MAC_ADDRESS(0x0929a0, 0x6c)
int t_start_primary_skill_bonus::getIconIndex() const
{
    int best = 0;
    int bestValue = 0;
    for (int skill = 0; skill < kNumPrimarySkills; ++skill) {
        if (m_skills[skill] > bestValue) {
            bestValue = m_skills[skill];
            best = skill;
        }
    }
    return best;
}

VA(0x00484910, 0x275)
MAC_ADDRESS(0x092a0c, 0x19c)
std::string t_start_primary_skill_bonus::getText() const
{
    std::string list;
    int remaining = 0;
    int stat;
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

// Each delta is added to the CLAMPED current value: anything above 99
// saturates there, a positive value is taken as it stands, and a
// non-positive one falls back to the stat's own floor - zero for attack
// and defence, one for power and knowledge.
VA(0x00484b90, 0x5D)
MAC_ADDRESS(0x092ba8, 0xf0)  // anchor-vtable (0x63da00+0x14), retail-only
void t_start_primary_skill_bonus::apply(int whichPlayer) const
{
    hero* target = getCampaignBonusHero(m_hero, whichPlayer);
    if (target != NULL) {
        for (int stat = 0; stat < kNumPrimarySkills; ++stat) {
            int current = target->GetPrimarySkill(stat);
            target->SetPrimarySkill(stat, current + m_skills[stat]);
        }
    }
}

VA(0x00484bf0, 0x31)
MAC_ADDRESS(0x092c98, 0x7c)
void t_start_primary_skill_bonus::read(TAbstractFile* file)
{
    short heroId;
    file->read(&heroId, sizeof(short));
    m_hero = heroId;
    file->read(m_skills, sizeof(m_skills));
}

MAC_ADDRESS(0x092d14, 0x8)
bool t_start_secondary_skill_bonus::usesBitmapIcon() const
{
    return false;
}

VA(0x00484c30, 0x6)
MAC_ADDRESS(0x092d1c, 0x8)
const char* t_start_secondary_skill_bonus::getIconResourceName() const
{
    return DATA_COMPGEN(0x00677280, secondarySkillBonusDefName, "SSkilBon.def");
}

VA(0x00484c40, 0xE)
MAC_ADDRESS(0x092d24, 0x18)
int t_start_secondary_skill_bonus::getIconIndex() const
{
    return m_skill * 3 + m_level - 1;
}

VA(0x00484c50, 0x4B)
MAC_ADDRESS(0x092d3c, 0x80)
std::string t_start_secondary_skill_bonus::getText() const
{
    return format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_SKILL_FORMAT],
                         gSecondarySkillLevels[m_level - 1],
                         akSSkillTraits[m_skill].m_name);
}

// A skill the hero does not have yet goes through GiveSS, which also
// takes the free slot; an already-known one is written in place. Either
// way a hero who is already better keeps what he has.
VA(0x00484ca0, 0x4F)
MAC_ADDRESS(0x092dbc, 0x6c)
void t_start_secondary_skill_bonus::apply(int whichPlayer) const
{
    hero* target = getCampaignBonusHero(m_hero, whichPlayer);
    if (target != NULL
        && target->get_secondary_skill(TSecondarySkill(m_skill)) <= m_level) {
        if (target->get_secondary_skill(TSecondarySkill(m_skill)) == eMasteryNone)
            target->GiveSS(m_skill, m_level);
        else
            target->SSLevel[m_skill] = m_level;
    }
}

VA(0x00484cf0, 0x56)
MAC_ADDRESS(0x092e28, 0xa8)
void t_start_secondary_skill_bonus::read(TAbstractFile* file)
{
    m_hero = readValue<short>(file);
    m_skill = readValue<unsigned char>(file);
    m_level = readValue<unsigned char>(file);
}

VA(0x00484d50, 0x3)
MAC_ADDRESS(0x092ed0, 0x8)
bool t_start_resource_bonus::usesBitmapIcon() const
{
    return false;
}

VA(0x00484d60, 0x6)
MAC_ADDRESS(0x092ed8, 0x8)
const char* t_start_resource_bonus::getIconResourceName() const
{
    return DATA_COMPGEN(0x00677290, resourceBonusDefName, "BoRes.def");
}

VA(0x00484d70, 0x15)
MAC_ADDRESS(0x092ee0, 0x24)
int t_start_resource_bonus::getIconIndex() const
{
    if (m_resource < 0)
        return (m_resource != kWoodAndOre) + 7;
    return m_resource;
}

// The mixed rows take their own general-text lines; the seven plain ones
// take the shared resource-name table, and anything else leaves the name
// null for format_string to print as an empty %s.
VA(0x00484d90, 0x8E)
MAC_ADDRESS(0x092f04, 0xd4)
std::string t_start_resource_bonus::getText() const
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
void t_start_resource_bonus::apply(int whichPlayer) const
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
void t_start_resource_bonus::read(TAbstractFile* file)
{
    m_resource = readValue<char>(file);
    m_amount = readValue<int>(file);
}

// --- the scenario's starting-options chooser (see customcampaign.h) ---

// The root's destructor, out of line; nothing calls it (the `??_G` below
// and both sibling destructors expand the vptr store).
VA(0x00484f40, 0x7)
MAC_ADDRESS(0x093120, 0x48)
t_scenario_start_options::~t_scenario_start_options()
{
}

// The root's scalar deleting destructor: the base teardown is one vptr
// store, so nothing is called.
VA_COMPGEN(0x00484f50, 0x23, SCALAR_DELETING_DTOR, t_scenario_start_options)

// Slot 5, inherited by the bonus list and the starting-hero option (the
// crossover option overrides it at 0x4859b0). The answer is the campaign's
// running crossover slot as soon as the scenario carries anything to carry
// over - a crossover artifact, a hero placeholder, or a positive status for
// this option's own player - and -1 otherwise.
VA(0x00484f80, 0x7F)
MAC_ADDRESS(0x093168, 0xc4)
int t_scenario_start_options::getCrossoverPoolIndex(
    const TCampaignBrief::ScenarioStruct* scenario, int which) const
{
    int player = getPlayer(which);
    int result = -1;
    if (scenario->m_crossoverArtifacts.count() > 0
        || scenario->m_heroPlaceholders.size() > 0
        || scenario->getCrossoverHeroCount(player) > 0)
        result = gpGame->sCampaign.m_crossoverArrayIndex;
    return result;
}

// Slot 12, inherited by the bonus list and the starting-hero option (the
// crossover option overrides it at 0x4859e0): every scenario this one lists
// as a prerequisite must already be completed, and then one of the option's
// own choices must answer slot 5 with the value asked about. An option with
// no choices at all is asked with -1.
VA(0x00485000, 0x8B)
MAC_ADDRESS(0x09322c, 0xd4)
bool t_scenario_start_options::canUseCrossoverPool(
    const TCampaignBrief::ScenarioStruct* scenario, int value) const
{
    if (!scenario->prerequisitesMet())
        return false;

    int count = getCount();
    if (count == 0) {
        if (getCrossoverPoolIndex(scenario, -1) == value)
            return true;
    } else {
        for (int choice = 0; choice < count; ++choice)
            if (getCrossoverPoolIndex(scenario, choice) == value)
                return true;
    }
    return false;
}

// Slot 7, inherited unchanged by all three concrete options.
VA(0x00485090, 0x6)
MAC_ADDRESS(0x093300, 0x8)
int t_scenario_start_options::getStartingHeroId(int which) const
{
    return -1;
}

// The bonus list's own destructor: every element is deleted through
// t_start_bonus's virtual destructor, then the vector's own teardown.
VA(0x004850a0, 0x8E)
MAC_ADDRESS(0x093308, 0xd0)
t_bonus_options::~t_bonus_options()
{
    for (unsigned int i = 0; i < m_bonuses.size(); ++i)
        delete m_bonuses[i];
}

VA_COMPGEN(0x00485130, 0x21, SCALAR_DELETING_DTOR, t_bonus_options)

VA(0x00485160, 0x13)
MAC_ADDRESS(0x0933d8, 0x8)
int t_bonus_options::getCount() const
{
    return m_bonuses.size();
}

VA(0x00485180, 0x6)
MAC_ADDRESS(0x0933e0, 0x8)
int t_bonus_options::getPlayer(int which) const
{
    return m_player;
}

VA(0x00485190, 0x1B0)
MAC_ADDRESS(0x0933e8, 0x260)
void t_bonus_options::read(TAbstractFile* file)
{
    int count;
    m_player = readValue<unsigned char>(file);
    count = readValue<unsigned char>(file);
    while (count--) {
        unsigned char type;
        file->read(&type, sizeof(unsigned char));
        t_start_bonus* bonus;
        switch (type) {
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
        // Quirk: there is no default arm, so an unknown bonus type reads
        // and stores an uninitialised pointer.
        bonus->read(file);
        m_bonuses.push_back(bonus);
    }
}

// The scalar deleting destructor the seven derived bonus classes share;
// every derived vftable's slot 0 points here.
VA_COMPGEN(0x00485340, 0x21, SCALAR_DELETING_DTOR, t_start_spell_bonus)
MAC_COMPGEN_ADDRESS(0x093648, 0x60, SCALAR_DELETING_DTOR, t_start_spell_bonus)

// Mac emits a destructor (with the delete flag) for each bonus class's
// vtable slot 0. Its RTTI spells the classes t_start_<kind>_bonus, for
// example t_start_spell_bonus. Windows shares the deleting wrapper above.
MAC_COMPGEN_ADDRESS(0x099c38, 0x60, IMPLICIT_DTOR, t_start_resource_bonus)
MAC_COMPGEN_ADDRESS(0x099c98, 0x60, IMPLICIT_DTOR, t_start_secondary_skill_bonus)
MAC_COMPGEN_ADDRESS(0x099cf8, 0x60, IMPLICIT_DTOR, t_start_primary_skill_bonus)
MAC_COMPGEN_ADDRESS(0x099d58, 0x60, IMPLICIT_DTOR, t_start_artifact_bonus)
MAC_COMPGEN_ADDRESS(0x099db8, 0x60, IMPLICIT_DTOR, t_start_building_bonus)
MAC_COMPGEN_ADDRESS(0x099e18, 0x60, IMPLICIT_DTOR, t_start_creature_bonus)
MAC_COMPGEN_ADDRESS(0x099e78, 0x6c, IMPLICIT_DTOR, t_start_spell_scroll_bonus)

VA(0x00485380, 0x32)
MAC_ADDRESS(0x0936a8, 0x58)
void t_bonus_options::apply(void* scenario)
{
    std::vector<t_start_bonus*>& bonuses = m_bonuses;
    unsigned int chosen = gpGame->sCampaign.briefing_choice;
    if (chosen < bonuses.size())
        bonuses[chosen]->apply(m_player);
}

// The town every building bonus is bound to is the map header's own main
// town type for this option's player.
VA(0x004853c0, 0x46)
MAC_ADDRESS(0x093700, 0x8c)
void t_bonus_options::setTown(CMapHeaderData* header)
{
    for (unsigned int i = 0; i < m_bonuses.size(); ++i)
        m_bonuses[i]->setTown(header->PlayerSlotAttributes[m_player].m_mainTownType);
}

VA(0x00485410, 0x15)
MAC_ADDRESS(0x09378c, 0x38)
int t_bonus_options::getIconIndex(int which) const
{
    return m_bonuses[which]->getIconIndex();
}

VA(0x00485430, 0x15)
MAC_ADDRESS(0x0937c4, 0x38)
bool t_bonus_options::usesBitmapIcon(int which) const
{
    return m_bonuses[which]->usesBitmapIcon();
}

VA(0x00485450, 0x15)
MAC_ADDRESS(0x0937fc, 0x38)
const char* t_bonus_options::getIconResourceName(void* activeCampaign,
                                                     int which) const
{
    return m_bonuses[which]->getIconResourceName();
}

VA(0x00485470, 0x27)
MAC_ADDRESS(0x093834, 0x44)
std::string t_bonus_options::getText(void* campaignHeader,
                                               int which) const
{
    return m_bonuses[which]->getText();
}

// --- the crossover-hero starting option (vftable 0x63dad8) ---
VA(0x004854a0, 0x12)
MAC_ADDRESS(0x0938cc, 0x8)
int t_crossover_options::getCount() const
{
    return m_choices.size();
}

// Mac 0x93878, 0x9394c and 0x93bd8 expand the same choice-to-score lookup:
// sign-extend the scenario byte, then read that score's crossover-pool index.
// This option-owned accessor's name and private boundary are inferred.
// All three callers are in this TU, supporting an ordinary source body;
// keep the existing virtual getCrossoverPoolIndex as the public option interface.
inline int t_crossover_options::getCrossoverSlot(
    SCampaign& campaign, int which) const
{
    return campaign.m_mapScores[m_choices[which].m_scenario].m_index;
}

// Mac keeps this pool lookup as a function; Windows inlines it.
MAC_ADDRESS(0x093878, 0x4c)
hero* t_crossover_options::getFirstCrossoverHero(
    SCampaign* campaign, int which) const
{
    std::vector<hero>& pool = campaign->getCrossoverHeroes(
        getCrossoverSlot(*campaign, which));
    return pool.size() != 0 ? &pool[0] : NULL;
}

VA(0x004854c0, 0x6E)
MAC_ADDRESS(0x0938d4, 0x48)
const char* t_crossover_options::getIconResourceName(void* activeCampaign,
                                                          int which) const
{
    hero* first = getFirstCrossoverHero(static_cast<SCampaign*>(activeCampaign), which);
    if (first == NULL)
        return "hpl000kn.pcx";
    return akHeroTraits[first->portrait].m_large_portrait_name;
}

// The help text names the MAP the heroes come from, which is not the choice's
// own scenario but the last completed scenario sharing its crossover slot;
// the map name itself is only available after re-opening the campaign file
// and inflating that scenario's header.
// Mac +0x93974 calls the retained campaign score scan at +0x98b7c, and
// +0x93a58 calls CampaignHeaderStruct::loadScenario (+0x96c64), ignoring
// its result. Complete expands both; the retained Windows loadScenario
// body (0x488810) is exact and its expansion calls loadMapHeader.
// Sharing the choice-to-score lookup with the icon and getCrossoverPoolIndex callers restores
// the retained loadMapHeader call and all 19 retail blocks: 75.24 -> 92.51%.
// Remaining named differences are map/_Tree destruction and a retained
// vector<THeroID>::_Destroy; preserve the complete canonical helper path.
// Native +0x93a64..+0x93a8c obtains the map-name pointer before the text
// lookup and constructs the formatted string directly in the return slot.
// A named string result adds two CodeWarrior copies absent from that body.
// The old flattened source gave 86.04%, but omitted both Mac helpers.
// 2026-11-28: retail expands ~CMapHeaderData's vector<THeroID>::_Destroy
// here, which the replay admits with findLatestCrossoverScenario at cost
// 106..124 (141 before) or the root at cb 509..510; a free getCrossoverSlot
// overshoots and moves eleven decisions. Mac's scan addresses each score
// element once (0x98b9c), so findLatest binds it to a reference; the scan
// and the slot lookup take the mutable campaign every caller passes. Cost
// 125 + getCrossoverSlot 50 reproduces retail's call set: 92.53 -> 95.31%.
// Heavier: a for-scoped index (+3), nested ifs (+7..+10), a continue
// guard (+7); const findLatest (+3). The residual is scheduling: the
// source -1 store, the gpGame reload, loadScenario's scenario pointer
// through EAX and the GameText register. CampaignHeaderStruct::load
// expands the same _Destroy (since readScenarios, 2026-12-06).
// 2026-12-06 (95.31 -> 98.71): loadScenario reaches its scenario through
// getScenario(which). Retail forms the pointer in EAX and moves it to ECX
// (0x4856d5..0x4856e6), an inlined getter's result, and the GameText
// register follows; the retained 0x488810 body stays exact. Left: the
// scan's -1 store stands after the offset counter's zero store, and the
// latch reloads gpGame before the campaign copy. One object for every
// declaration and initialization order of score and source in findLatest
// (for-head, comma, score first); a pointer to the campaign or a nested
// slot argument are flat, gpGame->sCampaign written at either call 84.83.
// 2026-12-10 (98.71 -> 99.35): as the /Od SoD 3.1 body (0x4eefd0) has it,
// the header cast and the map name's c_str() stand at their uses (no
// locals) and the campaign is held through a pointer (flat). Left: the
// scan's -1 store before the offset counter's (state oracle: no compiler
// state reaches it). The SoD score accessor in getCrossoverSlot 98.71,
// reusing one index variable flat, the compare's operands swapped 97.82,
// the scan indexing m_mapScores at every use 94.91.
// 2026-12-11: the residual is the order of the two strength-reduced
// induction variables' preheader stores (score*20 into [ebp+0x10], source*20
// = -20); the state oracle (handles, phase, inline, rotate, color,
// priority, bins, addr) finds no state for it. Flat: `!(order < ...)`, a
// const info reference, a static_cast source store, an info pointer
// local, getMapScore(source) in the compare, the score zero hoisted out
// of the for head. The SoD continue form and nested ifs (95.55, inline
// budget) keep the same store order.
// 2026-12-11 (lane FA): 99.35 -> 100. The two induction stores follow the
// scan's /Od shape, which had only been tried without the cost it needs:
// the scenario named and reused for the result, the slot read through
// getMapScore (no getCrossoverSlot here; Mac expands that lookup too) and
// findLatestCrossoverScenario as SoD 3.1 wrote it, at cost 163 (its note).
// The body is byte-equal to od 0x4eefd0 at /ZI.
VA(0x00485530, 0x260)
MAC_ADDRESS(0x093924, 0x1cc)  // anchor-callee(CampaignHeaderStruct::Load 0x488880), retail-only
std::string t_crossover_options::getText(void* campaignHeader,
                                                   int which) const
{
    SCampaign* currentCampaign = &gpGame->sCampaign;
    int scenario = m_choices[which].m_scenario;
    int slot = currentCampaign->getMapScore(scenario).m_index;
    scenario = currentCampaign->findLatestCrossoverScenario(slot);

    NewSMapHeader mapHeader;
    static_cast<TCampaignBrief::CampaignHeaderStruct*>(campaignHeader)
        ->loadScenario(scenario, &mapHeader);
    return format_string(
        (*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_MAP_HEROES_FORMAT],
        mapHeader.Name.c_str());
}

// The player position the pool is handed to. Slot 12 asks with -1 when the
// option carries no choices at all, which reads the first slot instead.
VA(0x00485790, 0x17)
MAC_ADDRESS(0x093af0, 0x20)
int t_crossover_options::getPlayer(int which) const
{
    if (which < 0)
        which = 0;
    return m_choices[which].m_player;
}

VA(0x004857b0, 0x1F4)
MAC_ADDRESS(0x093b10, 0xc0)
void t_crossover_options::read(TAbstractFile* file)
{
    int count;
    count = readValue<unsigned char>(file);
    while (count--) {
        TCampaignCrossoverChoice choice;
        signed char player;
        file->read(&player, sizeof(signed char));
        choice.m_player = player;
        signed char scenario;
        file->read(&scenario, sizeof(signed char));
        choice.m_scenario = scenario;
        m_choices.push_back(choice);
    }
}

VA(0x004859b0, 0x24)
MAC_ADDRESS(0x093bd8, 0x34)
int t_crossover_options::getCrossoverPoolIndex(
    const TCampaignBrief::ScenarioStruct* scenario, int which) const
{
    return getCrossoverSlot(gpGame->sCampaign, which);
}

VA(0x004859e0, 0x44)
MAC_ADDRESS(0x093c0c, 0x90)
bool t_crossover_options::canUseCrossoverPool(
    const TCampaignBrief::ScenarioStruct* scenario, int value) const
{
    for (unsigned int choice = 0; choice < m_choices.size(); ++choice)
        if (getCrossoverPoolIndex(scenario, choice) == value)
            return true;
    return false;
}

// Slot 1 for both crossover options; the two identical bodies fold, so only
// this copy carries the claim (the starting-hero twin below is defined and
// left unclaimed).
VA(0x00485a30, 0x5)
MAC_ADDRESS(0x0938c4, 0x8)
bool t_crossover_options::usesBitmapIcon(int which) const
{
    return true;
}

// --- the starting-hero option (vftable 0x63db0c) ---

MAC_ADDRESS(0x093c9c, 0x8)
bool t_start_hero_options::usesBitmapIcon(int which) const
{
    return true;
}

VA(0x00485a40, 0x13)
MAC_ADDRESS(0x093ca4, 0x8)
int t_start_hero_options::getCount() const
{
    return m_choices.size();
}

VA(0x00485a60, 0x30)
MAC_ADDRESS(0x093cac, 0x3c)
const char* t_start_hero_options::getIconResourceName(void* activeCampaign,
                                                     int which) const
{
    if (m_choices[which].m_hero == -1)
        return "CBONN1A3.pcx";
    return akHeroTraits[m_choices[which].m_hero].m_large_portrait_name;
}

VA(0x00485a90, 0xBA)
MAC_ADDRESS(0x093cf0, 0xa4)
std::string t_start_hero_options::getText(void* campaignHeader, int which) const
{
    if (m_choices[which].m_hero == -1)
        return (*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_RANDOM_HERO];
    return format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_START_WITH_ITEM_FORMAT],
                         akHeroTraits[m_choices[which].m_hero].m_name);
}

VA(0x00485b50, 0x10)
MAC_ADDRESS(0x093d94, 0x10)
int t_start_hero_options::getPlayer(int which) const
{
    return m_choices[which].m_player;
}

// The read loop is `while (count--)`; the index is never used in the body.
// The reset is the canonical vector::clear.
VA(0x00485b60, 0x1FB)
MAC_ADDRESS(0x093da4, 0xe0)  // anchor-vtable (0x63db0c+0x24), retail-only
void t_start_hero_options::read(TAbstractFile* file)
{
    int count;
    count = readValue<signed char>(file);
    m_choices.clear();
    while (count--) {
        TCampaignHeroChoice choice;
        signed char player;
        file->read(&player, sizeof(signed char));
        choice.m_player = player;
        short heroId;
        file->read(&heroId, sizeof(short));
        choice.m_hero = heroId;
        m_choices.push_back(choice);
    }
}

VA(0x00485d60, 0x11)
MAC_ADDRESS(0x093e84, 0x14)
int t_start_hero_options::getStartingHeroId(int which) const
{
    return m_choices[which].m_hero;
}

VA(0x00485d80, 0x3)
MAC_ADDRESS(0x091f94, 0x4)
void t_start_bonus::setTown(int)
{
}

// Retail-only length-prefixed string reader, declared in hero.h and owned
// by this TU. /Gr passes the hidden return object in ECX and infile in EDX.
// Retail freezes the resized string buffer, then reads/copies 512-byte chunks.

// The length word goes through the canonical value reader, as ScenarioStruct::
// read's map-size word does. The body is the unoptimized SoD 3.1 game's
// (0x4ef6b0, byte for byte at /ZI): the length is the one running count,
// and each chunk's size is a conditional expression into a loop-scope local
// beside the chunk. Retail's /O2 bytes are the same as for the earlier
// two-count form (count copied to remaining, an if/else chunk size), and so
// are its callers'. Mac 0x93f80 decodes the word with lwbrx straight after
// the read. No Dreamcast counterpart.
VA(0x00485d90, 0x1BB)
MAC_ADDRESS(0x093f48, 0xe8)  // anchor-caller(ScenarioStruct::Read +0x2b), retail-only
std::string readLengthPrefixedString(TAbstractFile* infile)
{
    unsigned int remaining = readLittleEndianValue<unsigned int>(infile);
    std::string text;
    text.resize(remaining);
    std::string::iterator dest = text.begin();
    while (remaining > 0) {
        char chunk[512];
        unsigned int count = remaining < sizeof(chunk) ? remaining : sizeof(chunk);
        infile->read(chunk, count);
        std::copy(chunk, chunk + count, dest);
        dest += count;
        remaining -= count;
    }
    return text;
}

VA(0x00485f50, 0x8B)
MAC_ADDRESS(0x094030, 0xa8)
TCampaignBrief::ScenarioStruct::ScenarioStruct()
{
    m_prologue = NULL;
    m_epilogue = NULL;
    m_options = NULL;
    memset(m_crossoverHeroCounts, 0, sizeof(m_crossoverHeroCounts));
}

VA(0x00485fe0, 0x12C)
MAC_ADDRESS(0x09413c, 0x10c)
TCampaignBrief::ScenarioStruct::~ScenarioStruct()
{
    delete m_prologue;
    delete m_epilogue;
    delete m_options;
}

// Complete-only. DoPreLoadCustomization's per-hero half: the map's own
// setup record for a carry-over hero is copied onto a freshly allocated
// hero of the same class (the whole HeroExtra assignment is compiler-
// generated and expanded here), the original slot is retired by driving its
// placement x to -1, and the availability table follows - the new id takes
// the record's owner, the old one goes back to the tavern pool. Name
// provisional.
// setup.m_owner is read directly in the GetNewHeroId call after the named
// heroClass. The new slot is bound first and receives a copy of the indexed
// original slot; Mac 0x942cc..0x94484 likewise forms the new slot's address
// once and uses it for the copy and every later store.
// The major recovery still depends on game.h's HeroExtra pads not being
// members: retail's generated assignment skips every one of them.
VA(0x00486110, 0x32F)
MAC_ADDRESS(0x094248, 0x290)  // anchor-caller(DoPreLoadCustomization +0x117), retail-only
void game::rehomeCampaignHeroSetup(int heroId)
{
    HeroExtra& setup = heroExtraPool[heroId];
    if (setup.location.x < 0)
        return;

    THeroClass heroClass = akHeroTraits[heroId].m_class;
    int newHeroId = GetNewHeroId(setup.Owner, kNumHeroClasses, true, heroClass);
    if (newHeroId == -1) {
        setup.location.x = -1;
        return;
    }

    HeroExtra& newSetup = heroExtraPool[newHeroId];
    newSetup = heroExtraPool[heroId];
    newSetup.id = newHeroId;
    setup.location.x = -1;
    heroAllocInfo[newHeroId] = setup.Owner;
    heroAllocInfo[heroId] = hero::HERO_AVAILABILITY_TAVERN_POOL;
    if (newSetup.PortraitNumber == heroId)
        newSetup.PortraitNumber = newHeroId;
}

VA(0x00486440, 0x145)
DC_ADDRESS(0x07d22c, 0x148)
MAC_ADDRESS(0x0944d8, 0x170)  // ; MAC_ABSTRACTION_FROM(tokens1:fb3d7c91633f,15.4891): canonical getCrossoverHeroes owns both indexed pool queries; private pool storage, availability writes and rehome helper calls are preserved.
DC_LOC(147, 49)
void SCampaign::DoPreLoadCustomization()
{
    unsigned int poolIndex;
    for (poolIndex = carryover_pool.size(); poolIndex--;) {
        std::vector<hero>& pool = getCrossoverHeroes(poolIndex);
        for (unsigned int heroIndex = pool.size(); heroIndex--;)
            gpGame->heroAllocInfo[pool[heroIndex].id] =
                hero::HERO_AVAILABILITY_TAVERN_POOL;
    }

    for (poolIndex = carryover_pool.size(); poolIndex--;) {
        std::vector<hero>& pool = getCrossoverHeroes(poolIndex);
        for (unsigned int heroIndex = pool.size(); heroIndex--;)
            gpGame->rehomeCampaignHeroSetup(pool[heroIndex].id);
    }
}

// Complete-only campaign carry-over expansion. Dreamcast's campaign path has
// no counterpart, but its debug types still corroborate hero, army and
// artifact source boundaries. The campaign base is bound before the hero
// stores, and the final append converts the THeroID member to
// m_assignedCarryover's int element type.
MAC_COMPGEN_ADDRESS(0x09513c, 0x10, CLASS_CTOR, type_artifact)
// Mac retail tests the bonus scenario's campaign and map directly
// (0x949e0..0x949f4 branches on each field), where SCampaign::
// isCurrentScenario materializes a bool in the Mac candidate; it stores
// GetMobility's result to both mobility fields from one register
// (0x94f30). With those two forms the root reaches cb 2038, inside the
// replay's 2037..2080 window for the final push_back's _Construct, and the
// function is exact again (lost at 894b545ab when hero::GetPrimarySkill
// took its if/return floor). Measured before: a short/int local in
// GetPrimarySkill (97.54/99.26 here, but drops apply() and both bottom-view
// callers), an else-if chain (97.31), the Mac's vector<THeroID> element
// type for assigned_carryover (91.76), a type_artifact fill value (93.92
// with the two forms above).
VA(0x00486590, 0xA84)
MAC_ADDRESS(0x094648, 0xaf4)  // two calls from ScenarioStruct's 0x487290 map setup
void TCampaignBrief::ScenarioStruct::initializeCrossoverHero(
    HeroPlaceholderData* placeholder, hero* sourceHero)
{
    CObject* object = placeholder->m_object;
    hero* currentHero = gpGame->GetHero(sourceHero->id);
    SCampaign* currentCampaign = &gpGame->sCampaign;
    currentHero->m_order = 0;
    currentHero->id = sourceHero->id;
    int slot;

    if (currentCampaign->getCurrentCampaign() == CAMPAIGN_SLAYER
        && (currentCampaign->getCurrentMap() == GAME_SCENARIO_0
            || currentCampaign->getCurrentMap() == GAME_SCENARIO_1)
        && (currentCampaign->m_mapScores[0].m_completed
            || currentCampaign->m_mapScores[1].m_completed)) {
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

        for (slot = 0; slot < g_crossoverPrimaryArtifactSlots; ++slot) {
            type_artifact artifact = currentHero->get_artifact(TArtifactSlot(slot));
            if (artifact.type != eArtifactNone) {
                savedArtifacts[slot] = artifact;
                currentHero->remove_artifact(TArtifactSlot(slot));
            }
        }

        for (slot = 0; slot < g_crossoverPrimaryArtifactSlots; ++slot) {
            type_artifact artifact = sourceHero->get_artifact(TArtifactSlot(slot));
            if (artifact.type != eArtifactNone)
                currentHero->equip_artifact(artifact, slot);
        }

        for (int skill = 0; skill < kNumPrimarySkills; ++skill) {
            currentHero->SetPrimarySkill(
                skill, sourceHero->GetPrimarySkill(skill));
        }

        for (slot = 0; slot < g_crossoverPrimaryArtifactSlots; ++slot) {
            type_artifact artifact = currentHero->get_artifact(TArtifactSlot(slot));
            if (artifact.type != eArtifactNone)
                currentHero->remove_artifact(TArtifactSlot(slot));
        }

        for (slot = 0; slot < g_crossoverPrimaryArtifactSlots; ++slot) {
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
    currentHero->playerOwner = static_cast<signed char>(placeholder->m_owner);
    currentHero->hero_class = sourceHero->hero_class;
    currentHero->patrolRadius = -1;
    currentHero->patrolX = hero::kPatrolNone;
    strcpy(currentHero->name, sourceHero->name);
    currentHero->portrait = sourceHero->portrait;

    if (gbInCampaign) {
        if (currentCampaign->getCurrentCampaign() == CAMPAIGN_BLOOD
            && currentCampaign->getCurrentMap() == GAME_SCENARIO_3
            && sourceHero->id == eHeroMutare) {
            currentHero->portrait = eHeroMutareDrake;
            currentHero->SetPrimarySkill(
                0, currentHero->GetPrimarySkill(0)
                    + g_crossoverBonusAmount);
            currentHero->SetPrimarySkill(
                1, currentHero->GetPrimarySkill(1)
                    + g_crossoverBonusAmount);
        }
        if (currentCampaign->getCurrentCampaign() == CAMPAIGN_AB
            && (currentCampaign->getCurrentMap() == GAME_SCENARIO_6
                || currentCampaign->getCurrentMap() == GAME_SCENARIO_7)
            && sourceHero->id == eHeroXeron) {
            currentHero->patrolRadius = g_crossoverPatrolRadius;
            currentHero->patrolX = static_cast<unsigned char>(triggerX);
            currentHero->patrolY = static_cast<unsigned char>(triggerY);
        }
    }

    currentHero->heroArmy.Initialize();
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        if (sourceHero->heroArmy.armies[slot] != eCreatureNone
            && m_crossoverCreatures[sourceHero->heroArmy.armies[slot]]) {
            currentHero->heroArmy.Add(sourceHero->heroArmy.armies[slot],
                                  sourceHero->heroArmy.numTroops[slot], -1);
        }
    }
    if (currentHero->heroArmy.get_creature_total() == 0)
        gpGame->SetRandomHeroArmies(currentHero->id, 0, false);

    if (m_retainSpellbook) {
        currentHero->clearSpells();
        for (int spell = 0; spell < kNumSpells; ++spell) {
            if (sourceHero->is_in_spellbook(SpellID(spell)))
                currentHero->AddSpell(spell);
        }
        if (!m_retainArtifacts
            && sourceHero->get_artifact(eArtifactSlotSpellbook).type
                == eArtifactSpellbook
            && currentHero->get_artifact(eArtifactSlotSpellbook).type
                == eArtifactNone) {
            type_artifact spellbook(eArtifactSpellbook);
            currentHero->equip_artifact(spellbook, -1);
        }
    }

    if (m_retainArtifacts) {
        for (slot = 0; slot < kNumArtifactSlots + 1; ++slot) {
            type_artifact artifact = currentHero->get_artifact(TArtifactSlot(slot));
            if (artifact.type != eArtifactNone)
                currentHero->remove_artifact(TArtifactSlot(slot));
        }
        for (slot = 0; slot < kNumArtifactSlots + 1; ++slot) {
            type_artifact artifact = sourceHero->get_artifact(TArtifactSlot(slot));
            if (artifact.type != eArtifactNone)
                currentHero->equip_artifact(artifact, slot);
        }
        while (currentHero->get_number_in_backpack(true) > 0) {
            currentHero->remove_backpack_artifact(
                static_cast<short>(currentHero->get_last_backpack_index()));
        }
        for (slot = 0; slot < HERO_BACKPACK_CAPACITY; ++slot) {
            if (sourceHero->get_backpack(slot).type != eArtifactNone)
                currentHero->add_to_backpack(sourceHero->get_backpack(slot), -1);
        }
    } else {
        for (slot = 0; slot < kNumArtifactSlots + 1; ++slot) {
            type_artifact artifact = sourceHero->get_artifact(TArtifactSlot(slot));
            if (artifact.type != eArtifactNone
                && m_crossoverArtifacts[artifact.type]) {
                type_artifact displaced = currentHero->get_artifact(TArtifactSlot(slot));
                if (displaced.type != eArtifactNone)
                    currentHero->remove_artifact(TArtifactSlot(slot));
                currentHero->equip_artifact(artifact, slot);
            }
        }
        for (slot = 0; slot < HERO_BACKPACK_CAPACITY; ++slot) {
            type_artifact artifact = sourceHero->get_backpack(slot);
            if (artifact.type != eArtifactNone
                && m_crossoverArtifacts[artifact.type]) {
                currentHero->add_to_backpack(artifact, -1);
            }
        }
    }

    currentHero->m_sex = sourceHero->m_sex;
    if (sourceHero->m_hasCustomBiography) {
        const char* customName = sourceHero->getBiography();
        currentHero->m_hasCustomBiography = 1;
        currentHero->m_biography = customName;
    }

    currentHero->mana = static_cast<short>(currentHero->GetMaxMana());
    int mobility = currentHero->GetMobility();
    currentHero->currMobility = mobility;
    currentHero->maxMobility = mobility;

    type_point heroLocation = currentHero->get_location();
    --heroLocation.x;
    if (heroLocation.x >= 0) {
        NewmapCell* cell = gpGame->get_cell(heroLocation);
        if (cell->type == TOWN && cell->is_trigger)
            --currentHero->mapX;
    }

    gpGame->player[currentHero->playerOwner].heroes[
        gpGame->player[currentHero->playerOwner].numHeroes] = currentHero->id;
    ++gpGame->player[currentHero->playerOwner].numHeroes;
    currentHero->obscure_cell();
    gpGame->heroAllocInfo[currentHero->id] = currentHero->playerOwner;
    gpGame->m_heroPoolMap[currentHero->id][currentHero->playerOwner] = true;
    gpGame->SetVisibility(currentHero->mapX, currentHero->mapY, currentHero->mapZ,
                          currentHero->playerOwner, currentHero->GetVisibility(), true);
    gpGame->sCampaign.assigned_carryover.push_back(currentHero->id);
}

// Mac retains this artifact offer; its only caller passes one collected
// artifact and the selected player. Inlined in Windows; the original helper
// spelling and linkage are unproved.
MAC_ADDRESS(0x0951b0, 0xa4)
static void offerArtifactToPlayerHeroes(const type_artifact& artifact,
                                       int player)
{
    playerData& recipient = gpGame->player[player];
    for (int playerHero = 0; playerHero < recipient.numHeroes; ++playerHero) {
        hero* target = gpGame->GetHero(recipient.heroes[playerHero]);
        if (target->GiveArtifact(artifact, 0, false))
            break;
    }
}

// Complete-only, and the sibling of InitializeCrossoverHero above: the map
// hero placeholders that carry no crossover hero. The record's own hero id
// picks the path - -1 asks the game for a starting hero of the player's
// alignment, anything else re-homes the carried setup record first - and
// the rest is the shared tail: the hero lands on the object's trigger cell,
// steps one west off a town entrance, and is registered with its player,
// the availability table, the hero pool map and the fog. That tail is
// written out in both: as one static helper VC6 calls it from each (81.75
// there, 39.73 here).
VA(0x00487020, 0x263)
MAC_ADDRESS(0x095254, 0x300)  // anchor-caller(0x487290's two placeholder loops), retail-only
void TCampaignBrief::ScenarioStruct::placeStartingHero(
    HeroPlaceholderData* placeholder)
{
    int heroId = placeholder->m_heroId;
    int owner = static_cast<signed char>(placeholder->m_owner);
    if (heroId == -1) {
        heroId = gpGame->GetStartingHeroId(
            gpGame->sSetup.alignment[owner], owner, 0);
    } else {
        gpGame->rehomeCampaignHeroSetup(heroId);
    }

    if (gpGame->sSetup.startingHero[owner] == -1)
        gpGame->sSetup.startingHero[owner] = heroId;

    CObject* object = placeholder->m_object;
    hero* currentHero = gpGame->GetHero(heroId);
    currentHero->initialize(static_cast<short>(heroId));
    currentHero->m_order = 0;

    int triggerX;
    int triggerY;
    object->FindTrigger(triggerX, triggerY);
    currentHero->mapX = static_cast<short>(triggerX);
    currentHero->mapY = static_cast<short>(triggerY);
    currentHero->mapZ = object->z;
    currentHero->playerOwner = static_cast<signed char>(placeholder->m_owner);
    gpGame->SetRandomHeroArmies(currentHero->id, 0, false);
    int mobility = currentHero->GetMobility();
    currentHero->currMobility = mobility;
    currentHero->maxMobility = mobility;

    type_point heroLocation = currentHero->get_location();
    --heroLocation.x;
    if (heroLocation.x >= 0) {
        NewmapCell* cell = gpGame->get_cell(heroLocation);
        if (cell->type == TOWN && cell->is_trigger)
            --currentHero->mapX;
    }

    gpGame->player[currentHero->playerOwner].heroes[
        gpGame->player[currentHero->playerOwner].numHeroes] = currentHero->id;
    ++gpGame->player[currentHero->playerOwner].numHeroes;
    currentHero->obscure_cell();
    gpGame->heroAllocInfo[currentHero->id] = currentHero->playerOwner;
    gpGame->m_heroPoolMap[currentHero->id][currentHero->playerOwner] = true;
    gpGame->SetVisibility(currentHero->mapX, currentHero->mapY, currentHero->mapZ,
                          currentHero->playerOwner, currentHero->GetVisibility(), true);
}

// The map placeholders are handed the campaign's carried heroes strongest
// first, so retail sorts them by their power rating before the pass below.
// Retail-only, name provisional (the whole std::sort instantiation this
// predicate pulls into customcampaign.obj is at 0x48eec0 and its helpers).
// Keep the comparator declaration in this module with its sole consumer.
struct HeroPlaceholderStronger {
    bool operator()(const HeroPlaceholderData& left,
                    const HeroPlaceholderData& right) const;
};

bool HeroPlaceholderStronger::operator()(const HeroPlaceholderData& left,
                                         const HeroPlaceholderData& right)
    const
{
    return static_cast<signed char>(left.m_powerRating)
        > static_cast<signed char>(right.m_powerRating);
}

MAC_ADDRESS(0x09514c, 0x64)
hero* SCampaign::findCrossoverHero(int heroId)
{
    for (int poolIndex = carryover_pool.size(); poolIndex--;) {
        std::vector<hero>& pool = getCrossoverHeroes(poolIndex);
        for (int heroIndex = pool.size(); heroIndex--;) {
            if (pool[heroIndex].id == heroId)
                return &pool[heroIndex];
        }
    }
    return NULL;
}

// Complete-only, and game::NewMap's second campaign callee (the first is
// SCampaign::DoPreLoadCustomization). The scenario's chosen start option
// names the crossover slot, that slot's hero pool is copied out of the
// campaign, and the map's placeholders take from it in power-rating order:
// a placeholder that names a specific hero id takes that hero (and drops it
// from the local pool so it cannot be handed out twice), and the remaining
// unnamed placeholders belonging to the option's own player take whatever is
// left. Anything the loss condition pins to a specific cell, and the
// player's first hero if it still has none, falls back to the placeholder
// path in PlaceStartingHero above.

// Reverse searches use `for (i = size(); i--;)`. FindCrossoverHero keeps the
// lookup boundary, and cell(lossHero) the existing DC-proven packed-point
// wrapper; the packed loss point is declared with the function's container
// locals.
VA(0x00487290, 0x664)
MAC_ADDRESS(0x095554, 0x450)  // anchor-caller(game::NewMap +0x7ce), retail-only
void TCampaignBrief::ScenarioStruct::placeCrossoverHeroes()
{
    SCampaign* campaign = &gpGame->sCampaign;
    int choice = campaign->briefing_choice;
    int player = getStartOptions()->getPlayer(choice);
    int slot = getStartOptions()->getCrossoverPoolIndex(this, choice);
    campaign->getCurrentScenario()->m_index = slot;

    std::vector<hero> heroes;
    std::vector<HeroPlaceholderData> placeholders =
        gpGame->worldMap.m_heroPlaceholders;
    int triggerX;
    int triggerY;
    if (placeholders.size() == 0)
        return;

    std::sort(placeholders.begin(), placeholders.end(),
              HeroPlaceholderStronger());

    if (slot >= 0)
        heroes = campaign->getCrossoverHeroes(slot);

    HeroPlaceholderData* placeholder;
    unsigned int placeholderIndex;
    for (placeholderIndex = 0; placeholderIndex < placeholders.size();
         ++placeholderIndex) {
        placeholder = &placeholders[placeholderIndex];
        if (placeholder->m_heroId == -1)
            continue;

        int carried;
        for (carried = heroes.size(); carried--;) {
            if (heroes[carried].id == placeholder->m_heroId)
                break;
        }
        if (carried >= 0)
            heroes.erase(heroes.begin() + carried);

        hero* carriedHero = campaign->findCrossoverHero(placeholder->m_heroId);
        if (carriedHero)
            initializeCrossoverHero(placeholder, carriedHero);
    }

    if (heroes.size() != 0) {
        for (placeholderIndex = 0; placeholderIndex < placeholders.size();
             ++placeholderIndex) {
            placeholder = &placeholders[placeholderIndex];
            if (placeholder->m_heroId == -1
                && static_cast<signed char>(placeholder->m_owner) == player) {
                initializeCrossoverHero(placeholder, heroes.begin());
                heroes.erase(heroes.begin());
                if (heroes.size() == 0)
                    break;
            }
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
                CObject* object = placeholder->m_object;
                object->FindTrigger(triggerX, triggerY);
                if (triggerX == lossHero.x && triggerY == lossHero.y
                    && object->z == lossHero.z) {
                    placeStartingHero(placeholder);
                    return;
                }
            }
        }
    }

    // Quirk: `placeholder` is whichever placeholder the last loop above
    // visited, not necessarily one of this player's.
    if (gpGame->player[player].numHeroes == 0)
        placeStartingHero(placeholder);
}

// Complete-only helper shared by the scenario handoff and campaign pool
// pruning. One receiver and one artifact temporary span both artifact loops.
MAC_ADDRESS(0x095a78, 0xd8)
static void collectCrossoverArtifacts(std::vector<type_artifact>& artifacts,
                                      const hero& sourceHero)
{
    type_artifact artifact;
    int slot;
    for (slot = 0; slot < kNumArtifactSlots + 1; ++slot) {
        artifact = sourceHero.get_artifact(TArtifactSlot(slot));
        if (artifact.type != eArtifactNone)
            artifacts.push_back(artifact);
    }
    for (slot = 0; slot < HERO_BACKPACK_CAPACITY; ++slot) {
        artifact = sourceHero.get_backpack(slot);
        if (artifact.type != eArtifactNone)
            artifacts.push_back(artifact);
    }
}

// Complete-only, and game::NewMap's third campaign callee. The crossover
// slot's own artifact pool is copied out of the campaign and every artifact
// still equipped or carried by a pool hero that has NOT been placed on this
// map (its availability byte is still the tavern-pool sentinel) is added to
// it; then every artifact the scenario's crossover plane enables is offered
// to the option player's heroes in turn until one accepts it. The chosen
// start option's own Apply runs last, on every path.

// The selected hero pool is snapshotted before allocating the artifact
// vector, and the recipient player across GiveArtifact calls. The two outer
// loops reuse one index. The local artifact is built with the TArtifact
// constructor.
VA(0x00487900, 0x2CD)
MAC_ADDRESS(0x095b50, 0x1d0)  // anchor-caller(game::NewMap +0x5cb), retail-only
void TCampaignBrief::ScenarioStruct::giveCrossoverArtifacts()
{
    SCampaign* campaign = &gpGame->sCampaign;
    int choice = campaign->briefing_choice;
    int player = getStartOptions()->getPlayer(choice);
    int slot = getStartOptions()->getCrossoverPoolIndex(this, choice);
    if (slot >= 0) {
        std::vector<hero>& heroes = campaign->getCrossoverHeroes(slot);
        type_artifact artifact(eArtifactNone);
        std::vector<type_artifact> artifacts = campaign->getCrossoverArtifacts(slot);

        unsigned int itemIndex;
        for (itemIndex = 0; itemIndex < heroes.size(); ++itemIndex) {
            hero& carried = heroes[itemIndex];
            if (gpGame->heroAllocInfo[carried.id]
                != hero::HERO_AVAILABILITY_TAVERN_POOL)
                continue;
            collectCrossoverArtifacts(artifacts, carried);
        }

        for (itemIndex = 0; itemIndex < artifacts.size(); ++itemIndex) {
            artifact = artifacts[itemIndex];
            if (artifact.type == eArtifactNone)
                continue;
            if (!m_crossoverArtifacts[artifact.type])
                continue;
            offerArtifactToPlayerHeroes(artifact, player);
        }
    }

    getStartOptions()->apply(this);
}

// Complete-only. Seeks the campaign stream to this scenario's map data
// and reads the map header out of a gzip-inflating view of it.
VA(0x00487d30, 0x96)
MAC_ADDRESS(0x095d28, 0x9c)
void TCampaignBrief::ScenarioStruct::loadMapHeader(
    std::streambuf* stream, NewSMapHeader* mapHeader, int which)
{
    stream->pubseekoff(m_offset, std::ios::beg, std::ios::in);
    TGzInflateBuf inflateBuf(stream);
    TStreamBufFile file(&inflateBuf);
    mapHeader->Read(&file, which);
}

VA_COMPGEN(0x00487dd0, 0x23, SCALAR_DELETING_DTOR, TAbstractFile)

VA_COMPGEN(0x00487e00, 0x07, IMPLICIT_DTOR, TStreamBufFile)
MAC_COMPGEN_ADDRESS(0x095dc4, 0x54, IMPLICIT_DTOR, TStreamBufFile)

VA(0x00487e10, 0x2D)
MAC_ADDRESS(0x095e74, 0x34)
void TCampaignBrief::ScenarioStruct::markCrossoverHeroes(bool* wanted)
{
    for (unsigned int placeholderIndex = 0;
         placeholderIndex < m_heroPlaceholders.size(); ++placeholderIndex)
        wanted[m_heroPlaceholders[placeholderIndex]] = true;
}

// Mac places this scenario-owned query after markCrossoverHeroes; member
// ownership and constness follow this read-only query. The accumulated
// result is initialized before the empty-scenario guard, and the two
// getCount calls own distinct values.
MAC_ADDRESS(0x095ea8, 0x108)
int TCampaignBrief::ScenarioStruct::getMaxCrossoverHeroes() const
{
    int best = 0;
    if (!hasMap())
        return 0;
    if (getStartOptionCount() == 0)
        best = getCrossoverHeroCount(getStartOptions()->getPlayer(-1));
    else
        for (int option = getStartOptionCount(); option--;)
            best = max(best, getCrossoverHeroCount(getStartOptions()->getPlayer(option)));
    return best;
}

// Mac places this map-header transfer between getMaxCrossoverHeroes and
// usesCrossoverPool, among the scenario's own members, and calls it with
// the scenario in r3 and the caller's header in r4; Windows inlines it in
// CampaignHeaderStruct::load. The original name is unknown.
MAC_ADDRESS(0x095fb0, 0xb0)
void TCampaignBrief::ScenarioStruct::applyMapHeader(NewSMapHeader* mapHeader)
{
    getStartOptions()->setTown(mapHeader);
    m_heroPlaceholders = mapHeader->m_placeholders;
    for (int slotIndex = 0; slotIndex < kNumPlayers; ++slotIndex)
        setCrossoverHeroCount(slotIndex,
            mapHeader->PlayerSlotAttributes[slotIndex].m_defaultPlaceholders);
}

// The original name is unknown; it returns the virtual pool query directly,
// or false from the absent-map arm.
MAC_ADDRESS(0x096060, 0x50)
bool TCampaignBrief::ScenarioStruct::usesCrossoverPool(int pool) const
{
    if (hasMap())
        return getStartOptions()->canUseCrossoverPool(this, pool);
    return false;
}

// Complete-only, reached only from CampaignHeaderStruct::Load's creation
// loop, which hands it the region's scenario count and the campaign file
// version alongside the inflating stream. Every read goes through the same
// TAbstractFile vtable slot 1.

// The prerequisite bitmap is (numScenarios + 7) / 8 bytes read into ONE
// dword and unpacked a bit at a time into the byte vector at +0x18, and the
// two crossover planes are Dinkumware bitsets built the same way that
// game::LoadMap builds the map's own artifact plane. Campaign files older
// than version 6 carry a 129-bit artifact plane, which is copied bit by bit
// into the 144-bit member.

// The tail is the whole reason this row waited: a type byte selects one of
// THREE starting-options records, all of them Complete-only classes that
// customcampaign.h now models (0x63d98c, 0x63dad8, 0x63db0c behind the
// abstract 0x63d958), and the function ends by handing the stream to
// whichever one it built through its own slot 9.

// Both the reader and campaign-brief window use the implemented
// t_scenario_start_options hierarchy. Its retained bodies prove the const query
// signatures and all thirteen vtable slots; no second interface is needed.

// The retained destination dereference at 0x48eb40 is annotated on the
// canonical generic body in bitset_iterator.h, with its 144-bit instance.

// The prerequisite-insert and packed-bit inline boundaries remain unfinished.
// Retail puts each absent-text arm first and retains the allocated MapTextStruct
// in EDI across all three reads. Null-first branches raise 70.55 -> 73.36%; the
// local text pointers then reach 80.95%. Member reloads after each virtual Read
// are the negative control. Explicitly widening the one-byte read buffers to
// masked ints was byte-flat and is not retained.
// Both present arms publish the new record before reading its fields. One
// ordinary MapTextStruct reader preserves that ordering and the EDI receiver;
// VC6 expands both calls and raises this reader from 84.9232% to 86.4073%.
// A pointer-returning factory reaches 87.7846% but publishes only after the
// virtual reads, contradicting retail, and is not retained.
// Keeping the stored-size temporary in the function scope gives it retail's
// local home instead of reusing the infile parameter slot (86.4073 -> 87.4222).
// A named proxy in the shared readPackedBits changes the nested code generation
// in all three expansions (87.4222 -> 89.4456); the proxy-call boundary itself
// remains unfinished.
// Mac 0x93ec8/0x93ee0 gives each byte its own slot (SP+0x3d/0x3c).
// The value readers end those lifetimes before the subtitle temporary at
// SP+0x40. Direct stream or reference reads put that string at SP+0x38.
MAC_ADDRESS(0x093ea0, 0xa8)
void TCampaignBrief::MapTextStruct::read(TAbstractFile* infile)
{
    m_video = readValue<unsigned char>(infile);
    m_audio = readValue<unsigned char>(infile);
    m_subtitles = readLengthPrefixedString(infile);
}

// The tag selects the new record owned by this scenario. Mac 0x966cc..0x9676c
// and retail store m_options in each switch arm. Its virtual read follows
// the common null check. Keeping construction here recovers the three
// allocation cleanups and the retained hero-option constructor. Retail
// also expands the bonus and crossover constructors through their base.
inline void TCampaignBrief::ScenarioStruct::readStartOption(TAbstractFile* infile)
{
    unsigned char optionType = readValue<unsigned char>(infile);
    switch (optionType) {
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
}

// Byte versus promoted result locals for color, difficulty and retention flags,
// coupled with the size result lifetime: 36 states / 24 objects reproduce no
// improvement over 84.5181%. Preserve the actual serialized widths and helpers.
// Budget lead (2026-09-29 trace): retail calls vector<unsigned char>::insert
// (the h3cg vector_insert_single COMDAT, 0% until emitted) from push_back and
// keeps the t_start_hero_options constructor and both option vector
// constructors out of line. This body's cb 807 gives budget 1614: push_back's
// child 1614/23 = 70 admits insert (62), and the hero-option site still has
// 291. All three retail decisions fit a caller cb of at most about 615, so
// this reader's IL is heavier than retail's by roughly 190 units; no
// source-backed trim has been found yet.
// Budget replay (2026-09-29) over the traced tree: with readPackedBits
// delegating to decodePackedBits (cost 81), no caller cb reproduces retail's
// set. Retail expands bitset::operator[] inside each decode loop, which needs
// a decode child budget of 41..83 and so a depth-1 budget near 1400 at the
// first plane, yet the hero-option constructor stays called, which needs
// under 235 at the option switch. A free (<= 40) decode body or a loop kept
// in readPackedBits reproduces every other decision near cb 650..710; the
// copy loop's legacy dereference still differs. DC and Mac show no extra
// accessor calls in this Complete-only reader.
// The optional texts and the retention flags are plain statements of this
// body (2026-11-28). Mac keeps every one-byte read's local in one descending
// run - color 0x1cf, difficulty 0x1ce, prologue flag 0x1cd, epilogue flag
// 0x1c5, retention flags 0x1bc - and CodeWarrior reproduces exactly that run
// from this source. Moving the flags into an inline reader or an in-class
// setter that takes the byte sends that local below the option-type byte, and
// an inline optional-text reader sends both presence bytes there. On Windows a
// text reader pushes MapTextStruct::read and its string constructor to inline
// depth 2, where VC6 calls them; retail expands both (91.78 -> 79.71%).
// Inline-budget lead: either flags helper lowers this root's cb from 767 to
// 704 and keeps the bonus and crossover option vectors' constructors out of
// line as retail does (91.78 -> 94.64%), but the hero option's constructor
// still expands and no root cb reproduces all three decisions, so the lighter
// part of retail's body is not the flags.
// 2026-11-29: retail's three option decisions need the depth-1 budget at
// the bonus constructor in [164, 302) (ours 549). An inline option factory
// (cost 160) calls all three constructors (93.51%), and its single return
// store contradicts retail's per-arm `mov [esi+0xa4]` stores; not kept.
// Retail has two t_scenario_start_options base cleanups and calls the hero
// option constructor. Wrapping the per-arm m_options stores in a setter
// preserved the current score. None of the 20 dispatch and setter variants
// reproduced both the cleanup count and the retained constructor call.
// 2026-12-06: the solver reports no fit here because the two expanded
// option constructors call their vector member's constructor under an
// ICF twin's label (retail names it vector<TRmgTemplateZone*>), which the
// replay books as two extra string-constructor calls. With that set aside
// the option switch needs a shared budget of 164..245 at its three
// constructor sites (now 19); raising the root's cb reaches it only past
// 818, where four bitset reference helpers expand that retail calls.
// 2026-12-07 state oracle: real C2 over root costs 482..642 is best at
// this body's own 574..630 (95.83); no root cost gives retail's string
// constructor calls with both option constructors kept out of line.
// 2026-12-10: the /Od SoD 3.1 body (0x4f2250) writes the option switch in
// place (all three constructors are inline COMDATs after it, 0x4f2920..)
// and tests and calls m_options directly. That form scores 87.56 (the
// replay finds no root cost for it either: best real C2 93.86 at cb
// 635..647); the direct guard alone on readStartOption 55.02. Its
// begin/end iterator factories for the legacy copy (0x4fd040..0x4fd0c0,
// byte-equal to bitsetBegin/bitsetEnd over the ctor) are flat here.
// Per-site inline table (2026-12-10, predict-inline --tu trace; retail =
// call list; SoD = the /Od form above, cb 749; ours = this body, cb 597):
//   site                      retail  SoD (budget)      ours (budget)
//   push_back -> insert(P,x)  call    expands (65>=62)  call (54)
//   readPackedBits<145> op=   call    expands (47>=43)  call (32)
//     ... then set<145>       -       call              -
//   readPackedBits<144/129>   call    call (36, 28)     call (23, 12)
//   copy: op*<129>            expand  expand            expand
//   copy: op*<144>            call    expands (50>=48)  call (25)
//   bonus ctor / its vector   exp/call exp/exp (396,104) call (16, in helper)
//   crossover ctor / vector   exp/call exp/exp (263,90)  call (16)
//   hero ctor                 call    expands (130>=82) call (16)
// The SoD form's first divergence is the prerequisite push_back (budget
// 1498/23 sites must fall below 62*23 = 1426). Replayed at root cb
// 572..590 (budget 1144..1180) the SoD body gives exactly retail's call
// set (565: one more bitset<129>::operator[] call; 600: the bonus vector
// expands); no single or paired site/cost edit fits at cb 749. So the
// retail body is about 160..177 tuples lighter than this /Od form, or
// spends that much more before the option switch; the Mac (0x960b0) and
// /Od call lists show no statement Complete added. Per-line cost of the
// SoD body: each `new` 42..45 tuples (operator new, delete-on-throw
// cleanup, null test, ctor; fixed under /GX for any class with a ctor),
// each string assignment 35 (temporary, operator=, destructor; retail's
// calls require that temporary), the flags block 74. Moving the flags into
// an inline reader (cb 92, charged) gives root cb 692 and every retail
// decision but the bonus and crossover vector constructors; that form
// needs root cb 620..635 (600 adds a bitset<129>::operator[] call), so
// it is still about 60 tuples heavy, and /Od has the flags in place.
// 2026-12-11 declaration types: no native symbol covers this reader or its
// helpers. Type-only tuples here are few: readValue<signed char> for the
// two signed-char members saves 2 (597 -> 595, unbacked, not kept); the
// flags byte's five promotions are pinned by Mac's byte local and /Od; the
// option `new`s' derived-to-base converts and every `new`'s delete-on-throw
// cleanup (retail sets EH state 2 around each constructor) are fixed. Real
// C2 is 95.83 over 585..600, so types cannot supply the ~165.
VA(0x00487e40, 0x586)
MAC_ADDRESS(0x0960b0, 0x6f4)  // anchor-caller(CampaignHeaderStruct::Load +0x379), retail-only
void TCampaignBrief::ScenarioStruct::read(TAbstractFile* infile,
                                          int numScenarios,
                                          int campaignVersion)
{
    m_name = readLengthPrefixedString(infile);

    // Native 0x9611c/0x96154 decode the size and zero-filled bit word.
    m_mapDataSize = readLittleEndianValue<int>(infile);

    int prerequisiteBits = 0;
    infile->read(&prerequisiteBits, (numScenarios + 7) / 8);
    DECODE_LITTLE_ENDIAN_LONG(prerequisiteBits);
    for (int prereq = 0; prereq < numScenarios; ++prereq) {
        m_prerequisites.push_back((prerequisiteBits & (1 << prereq)) != 0);
    }

    m_regionColor = readValue<char>(infile);
    m_difficulty = readValue<char>(infile);

    m_regionDesc = readLengthPrefixedString(infile);

    if (!readValue<unsigned char>(infile)) {
        m_prologue = NULL;
    } else {
        m_prologue = new MapTextStruct;
        m_prologue->read(infile);
    }

    if (!readValue<unsigned char>(infile)) {
        m_epilogue = NULL;
    } else {
        m_epilogue = new MapTextStruct;
        m_epilogue->read(infile);
    }

    // Mac 0x96308..0x96370 masks each bit in its original position and
    // normalizes the result before the five bool stores. VC6 folds these
    // truth tests to retail's shifts/masks.
    unsigned char flags = readValue<unsigned char>(infile);
    m_retainXp = (flags & 1) != 0;
    m_retainPskills = (flags & 2) != 0;
    m_retainSskills = (flags & 4) != 0;
    m_retainSpellbook = (flags & 8) != 0;
    m_retainArtifacts = (flags & 16) != 0;

    m_crossoverCreatures = readPackedBits<kNumCreatureTypes>(infile);

    if (campaignVersion >= g_campaignVersionWideArtifacts) {
        m_crossoverArtifacts = readPackedBits<kNumArtifacts>(infile);
    } else {
        std::bitset<kNumABArtifacts> legacyArtifacts = readPackedBits<kNumABArtifacts>(infile);
        std::copy(
            bitset_iterator<kNumABArtifacts>(legacyArtifacts, 0),
            bitset_iterator<kNumABArtifacts>(legacyArtifacts, kNumABArtifacts),
            bitset_iterator<kNumArtifacts>(m_crossoverArtifacts, 0));
    }

    readStartOption(infile);
    // The guard reads the option through its accessor too, as the native
    // callers do before each virtual operation; that one more inline site
    // keeps the prerequisite push_back's insert out of line, as retail does.
    if (getStartOptions())
        getStartOptions()->read(infile);
}

VA_COMPGEN(0x004883d0, 0x21, CLASS_CTOR, t_start_hero_options)

VA_COMPGEN(0x00488400, 0x21, SCALAR_DELETING_DTOR, t_crossover_options)

VA_COMPGEN(0x00488430, 0x21, SCALAR_DELETING_DTOR, t_start_hero_options)

VA_COMPGEN(0x00488460, 0x2C, IMPLICIT_DTOR, t_crossover_options)
MAC_COMPGEN_ADDRESS(0x099bbc, 0x7c, IMPLICIT_DTOR, t_crossover_options)

VA_COMPGEN(0x00488490, 0x2C, IMPLICIT_DTOR, t_start_hero_options)
MAC_COMPGEN_ADDRESS(0x099b40, 0x7c, IMPLICIT_DTOR, t_start_hero_options)

VA(0x004884c0, 0x103)
MAC_ADDRESS(0x0967f8, 0x13c)  // CampaignHeaderStruct::StartScenario sole caller
void TCampaignBrief::ScenarioStruct::startScenario(
    std::streambuf* stream, int option)
{
    int position = getStartOptions()->getPlayer(option);
    gpGame->player[position].isHuman = true;
    gpGame->player[position].isLocal = true;

    THeroID playerHeroFaces[kNumPlayers];
    int i;
    MEMSET(playerHeroFaces, eHeroNone, sizeof(playerHeroFaces), i);
    playerHeroFaces[position] = THeroID(getStartOptions()->getStartingHeroId(option));
    gpGame->SetupFirstPlayer();

    stream->pubseekoff(m_offset, std::ios::beg, std::ios::in);
    TGzInflateBuf inflateBuf(stream);
    TStreamBufFile file(&inflateBuf);
    gpGame->NewMap(&file, playerHeroFaces, this, -1);
}

// Complete's constructor and destructor live before their callers in this
// TU; inlined in selectCampaign.
VA(0x004885d0, 0xCB)
MAC_ADDRESS(0x096934, 0xb0)  // retained body and cross-TU callers
TCampaignBrief::CampaignHeaderStruct::CampaignHeaderStruct(
    const char* filename)
{
    m_fileName = filename;
    m_data = NULL;
    m_stream = NULL;
    m_fileError = CAMPAIGN_FILE_OK;
}

// Owned here rather than in campaignbrief.cpp, so campaignbrief's callers
// keep the call.
VA(0x004886a0, 0x132)
DC_ADDRESS(0x05ade8, 0x28)
MAC_ADDRESS(0x096a68, 0x94)  // retained body and cross-TU callers
DC_LOC(192, 1)  // campaignbrief.cpp
TCampaignBrief::CampaignHeaderStruct::~CampaignHeaderStruct()
{
    clearScenarios();
}

// Mac retains this body between the destructor and freeData and load calls
// it (0x96afc); Windows expands it in both callers.
MAC_ADDRESS(0x096afc, 0x78)
void TCampaignBrief::CampaignHeaderStruct::clearScenarios()
{
    for (unsigned int scenarioIndex = 0;
         scenarioIndex < m_scenarios.size(); ++scenarioIndex)
        delete m_scenarios[scenarioIndex];
    m_scenarios.clear();
    freeData();
}

// Complete-only; also reached from the custom-campaign list scanner. Name
// provisional.
VA(0x004887e0, 0x30)
MAC_ADDRESS(0x096b74, 0x6c)
void TCampaignBrief::CampaignHeaderStruct::freeData()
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
bool TCampaignBrief::CampaignHeaderStruct::loadScenario(
    int which, NewSMapHeader* mapHeader)
{
    if (!load())
        return false;
    getScenario(which)->loadMapHeader(m_stream, mapHeader, which);
    return true;
}

// It clears the caller's wanted array, then visits this header's scenarios.
// Header ownership, constness and the descriptive name are inferred;
// inlined in pruneCrossoverHeroes (Mac retains the call).
MAC_ADDRESS(0x096cd8, 0x8c)
void TCampaignBrief::CampaignHeaderStruct::markRequiredCampaignHeroes(
    bool* wanted) const
{
    memset(wanted, 0, kNumHeroes);
    for (unsigned int mapIndex = 0; mapIndex < m_scenarios.size(); ++mapIndex) {
        if (!gpGame->sCampaign.m_mapScores[mapIndex].m_completed)
            m_scenarios[mapIndex]->markCrossoverHeroes(wanted);
    }
}

// Complete-only; the custom-campaign list sizes itself with it. Name
// provisional.
VA(0x00488850, 0x2F)
MAC_ADDRESS(0x096d64, 0x8c)
int TCampaignBrief::CampaignHeaderStruct::getNumMaps() const
{
    int numMaps = 0;
    for (unsigned int i = 0; i < m_scenarios.size(); ++i) {
        if (m_scenarios[i]->hasMap())
            ++numMaps;
    }
    return numMaps;
}

// Complete-only campaign-file loader. Six callees identify it end to end:
//   * 0x488eb0, ScenarioStruct's scalar deleting destructor, reached by the
//     `delete scenarios[i]` sweep the destructor above already writes;
//   * 0x48b4a0, the out-of-line vector<T*>::clear COMDAT (mapcell.cpp's
//     ~NewfullMap reaches the same one);
//   * 0x485d90, hero.h's ReadLengthPrefixedString - the /Gr free reader that
//     returns by value, so the hidden return pointer takes ECX and the
//     stream is pushed out to EDX;
//   * 0x485f50 / 0x487e40, ScenarioStruct's constructor and record reader,
//     both claimed above;
//   * std::filebuf and std::strstreambuf, proven by `_Fiopen(name, 0x21)`
//     into `_Init(_F, _Openfl)` + `_Initcvt()` on a 0x54-byte object, and by
//     `_Init(size, data, 0, 0)` on a 0x50-byte one.
// The file is looked for in the maps directory first and falls back to the
// LOD bitmap resources; either way the raw campaign stream is wrapped in a
// TGzInflateBuf for the header block, and again per scenario for the map
// header the start-options record then folds into the scenario.

// Region count of the campaign's map traits row. Name inferred.
static inline int getCampaignRegionCount(int regionMap)
{
    return akCampaignMapTraits[regionMap].m_numRegions;
}

// Reads the region map's scenario records and returns how many there are;
// the map pass that follows walks the same count. Mac expands the whole
// body in load (0x9710c..0x971cc: the region count, then per record new,
// constructor, read and the push_back expansion), so it is `inline`; the
// name and boundary are inferred. The caller's scenario pointer is the
// record cursor: Mac stores each new record to 0x44c(r1) before read and
// appends from that home, and the map loop stores and reloads its scenario
// in the same slot; retail likewise keeps one memory home for both loops
// (0x488bd3, 0x488ca4..). Mac also expands the append's push_back (three
// compressed_pair::second calls and reserve) that CodeWarrior calls from
// the candidate one inline level deeper. Keep reads through
// TAbstractFile*: retail uses the virtual slot at +4.
inline int TCampaignBrief::CampaignHeaderStruct::readScenarios(
    TAbstractFile* file, TCampaignBrief::ScenarioStruct*& scenario)
{
    int numScenarios = getCampaignRegionCount(m_regionMap);
    for (int newValue = 0; newValue < numScenarios; ++newValue) {
        scenario = new TCampaignBrief::ScenarioStruct;
        scenario->read(file, numScenarios, m_campaignVersion);
        m_scenarios.push_back(scenario);
    }
    return numScenarios;
}

// Complete shares clearScenarios with the exact destructor; Mac calls it
// (0x96afc), VC6 expands it here and there. The header and record passes
// read the version straight into its member (Mac stores it at 8(r31) and
// reloads it for both tests). Calling streamFile.read directly instead of
// the TAbstractFile* readers devirtualizes and expands the reads.
// 2026-12-06 (93.87 -> 100): readScenarios owns the whole record pass and
// returns the region count. With the per-record reader the loop sat here
// and the region count was read here; every instruction already matched,
// but VC6 then expanded the map header's second string constructor and
// its destructor's second _Tidy and kept ~CMapHeaderData's
// vector<THeroID>::_Destroy out of line, the reverse of retail's three
// inline decisions. The map-header transfer is ScenarioStruct's own member
// (applyMapHeader, Mac order), byte-neutral here.
// Failed probes on the per-record reader (93.87): the record read pasted
// into the loop 82.63; a reader returning the record 93.96; a block-scoped
// map-loop pointer 88.80; an inline stream opener 82.27; an inline
// LOD-fallback opener 91.59; the header declared before the offset query
// 72.93; staging the header scalars through named buffers 82.01; the
// region count read directly 87.65; the whole map loop behind a helper
// 68.88; reads through &streamFile instead of the TAbstractFile* alias
// cost more tuples. On the whole-pass reader: its own local record pointer
// with a separate map-loop pointer 94.38 (the map loop then keeps the
// scenario in ESI and the offset in memory); the loop in the helper with
// the region count left here 98.99 (the second string constructor still
// expands); with both the version local and a zero-initialized count
// (root cb 805; the replay keeps retail's decisions for cb 776..802, this
// source 797) 99.00. Older negative controls: direct insert(end(), 1,
// scenario) 44.46; currentDirectory limited to the file-open scope 53.97.
VA(0x00488880, 0x5D6)
MAC_ADDRESS(0x096df0, 0x5ac)  // anchor-caller(TCampaignBrief ctor), retail-only
bool TCampaignBrief::CampaignHeaderStruct::load()
{
    if (m_stream)
        return true;

    clearScenarios();

    int numScenarios;
    ScenarioStruct* scenario;
    std::filebuf* fileBuf = new std::filebuf;
    char currentDirectory[200];
    getcwd(currentDirectory, sizeof(currentDirectory));
    chdir(DATA_COMPGEN(0x006772d0, oldMainMapsDir, "maps"));
    fileBuf->open(m_fileName.c_str(), std::ios::in | std::ios::binary);
    chdir(DATA_COMPGEN(0x006755a0, parentDirectory, ".."));
    if (!fileBuf->is_open()) {
        delete fileBuf;
        LODFile* resource =
            ResourceManager::PointToBitmapResource(m_fileName.c_str());
        if (!resource) {
            m_fileError = CAMPAIGN_FILE_OPEN_FAILED;
            return false;
        }
        int resourceSize =
            ResourceManager::GetBitmapResourceSize(m_fileName.c_str());
        m_data = new unsigned char[resourceSize];
        ResourceManager::ReadFromBitmapResource(resource, m_data, resourceSize);
        m_stream = new std::strstreambuf(m_data, resourceSize);
    } else {
        m_stream = fileBuf;
    }

    {
        TGzInflateBuf inflateBuf(m_stream);
        TStreamBufFile streamFile(&inflateBuf);
        TAbstractFile* file = &streamFile;
        m_campaignVersion = readLittleEndianValue<int>(file);
        if (m_campaignVersion < 4) {
            m_fileError = CAMPAIGN_FILE_VERSION_UNSUPPORTED;
            return false;
        }
        m_regionMap = readValue<unsigned char>(file);
        m_campaignName = readLengthPrefixedString(file);
        if (m_campaignName.length() == 0)
            m_campaignName = (*GameText)[GENERAL_TEXT_UNNAMED];
        m_campaignDesc = readLengthPrefixedString(file);
        m_variableDifficulty = readValue<signed char>(file) != 0;
        if (m_campaignVersion < 5)
            m_campaignMusic = 0x25;
        else
            m_campaignMusic = readValue<signed char>(file);
        numScenarios = readScenarios(file, scenario);
    }

    int mapOffset = m_stream->pubseekoff(0, std::ios::cur, std::ios::in);
    NewSMapHeader mapHeader;
    for (int scenario2 = 0; scenario2 < numScenarios; ++scenario2) {
        scenario = m_scenarios[scenario2];
        scenario->setOffset(mapOffset);
        if (scenario->hasMap()) {
            mapOffset += scenario->getMapDataSize();
            scenario->loadMapHeader(m_stream, &mapHeader, scenario2);
            scenario->applyMapHeader(&mapHeader);
        }
    }
    return true;
}

// clearScenarios' delete loop retains ScenarioStruct's compiler-generated
// deleting wrapper; its callers here and in selectCampaign share this copy.
VA_COMPGEN(0x00488eb0, 0x21, SCALAR_DELETING_DTOR, ScenarioStruct)

VA(0x00488ee0, 0x1D)
MAC_ADDRESS(0x097548, 0x44)
void TCampaignBrief::CampaignHeaderStruct::startMusic()
{
    gpSoundManager->StartMP3(g_campaignMusicTraits[m_campaignMusic].m_name, 0, true);
}

// Mac retains this shared prerequisite check; both the start-option
// predicate and getAvailableScenarios inline it. Original method spelling is
// unproved.
MAC_ADDRESS(0x09758c, 0x90)
bool TCampaignBrief::ScenarioStruct::prerequisitesMet() const
{
    for (unsigned int i = 0; i < m_prerequisites.size(); ++i)
        if (m_prerequisites[i]
            && !gpGame->sCampaign.m_mapScores[i].m_completed)
            return false;
    return true;
}

// Complete-only. A scenario without map data is marked unavailable and
// already completed; otherwise every prerequisite scenario must be
// completed in the running campaign's score table.
VA(0x00488f00, 0xAC)
MAC_ADDRESS(0x09761c, 0xa8)
void TCampaignBrief::CampaignHeaderStruct::getAvailableScenarios(
    unsigned char* available) const
{
    for (unsigned int i = 0; i < m_scenarios.size(); ++i) {
        ScenarioStruct* scenario = m_scenarios[i];
        available[i] = 1;
        if (!scenario->hasMap()) {
            available[i] = 0;
            gpGame->sCampaign.m_mapScores[i].m_completed = true;
        } else if (!scenario->prerequisitesMet())
            available[i] = 0;
    }
}

// Mac retains this selection as a call from the campaign-header playback
// helper; Complete inlines it.
MAC_ADDRESS(0x0976c4, 0x3c)
void TCampaignBrief::ScenarioStruct::playText(bool epilogue)
{
    MapTextStruct* text = epilogue ? m_epilogue : m_prologue;
    if (text)
        text->play();
}

VA(0x00488fb0, 0x528)
MAC_ADDRESS(0x097700, 0x6bc)  // PlayScenarioPrologue callee + music-cell reader, retail-only
void TCampaignBrief::MapTextStruct::play()
{
    // speech->dispose() is called directly. The subtitle completion flag can
    // also end playback after input; each playback endpoint is assigned only
    // on the path that consumes it.
    if (m_video < 0)
        return;

    int videoY = 0;
    if (m_video == g_campaignVideoLowered
        || (m_video >= g_campaignVideoFirstLowered
            && m_video != g_campaignVideoRaised))
        videoY = g_campaignVideoLoweredY;

    VideoOpen(g_campaignVideoIds[m_video], 0, videoY, 0, 0,
              m_video != g_campaignVideoNoFade, false, true);

    bool finished = false;
    bool speechStarted = false;
    int mp3Started = 0;
    int savedVolume = gConfig.musicOn;
    long nextScroll = GameTime::Get() + g_campaignScrollInterval;
    int textHeight = bigFont->LineLength(m_subtitles.c_str(),
                                            g_campaignSubtitleWidth)
                      * bigFont->fs.height;

    Bitmap16Bit* strip = NULL;
    int scrollY = 0;
    int scrollDelay = bigFont->fs.height;
    bool videoDone = false;
    bool redraw = true;
    const char* music = NULL;
    const char* speechName = NULL;

    if (gpGame->sCampaign.getCurrentCampaign()
        != CAMPAIGN_CUSTOM) {
        speechName = CampaignVoice[m_video];
        if (!*speechName)
            speechName = NULL;
    }
    if (m_audio != -1)
        music = g_campaignMusicTraits[m_audio].m_name;

    gpWindowManager->screenBitmap->FillRect(0, 0, 800, 600, 0);

    if (m_subtitles.length() > 0 && (gConfig.VideoSubtitles || !speechName)) {
        if (textHeight < g_campaignSubtitleHeight)
            textHeight = g_campaignSubtitleHeight;
        strip = new Bitmap16Bit(g_campaignSubtitleWidth,
                                textHeight + bigFont->fs.height);
        if (!strip)
            MemError();
        strip->FillRect(0, 0, strip->GetWidth(), strip->GetHeight(), 0);
        bigFont->DrawBoundedString(m_subtitles.c_str(), strip, 0, 0,
                                     strip->GetWidth(), strip->GetHeight(),
                                     font::TColor(g_campaignSubtitleColor),
                                     font::CENTER_JUSTIFIED, -1);
    }

    sample* speech;
    if (!speechName)
        speech = NULL;
    else
        speech = ResourceManager::GetSample(speechName);

    gpInputManager->Flush();
    gpWindowManager->UpdateScreen();

    bool textDone;
    long textEnd;
    if (strip) {
        textDone = false;
    } else {
        textDone = true;
        textEnd = GameTime::Get();
    }

    bool speechDone;
    long speechEnd;
    if (!speech) {
        speechDone = true;
    } else {
        speechDone = false;
        speechEnd = GameTime::Get();
    }

    long videoEnd;
    if (!SmackManager::g_playingSmackState.m_smack2) {
        videoDone = true;
        videoEnd = GameTime::Get();
    }

    do {
        PollSound();
        Process1WindowsMessage();
        if (VideoNeedsUpdate())
            VideoDrawRects();

        if (GameTime::IsPast(nextScroll)) {
            if (strip) {
                if (redraw) {
                    if (scrollDelay)
                        --scrollDelay;
                    else if (scrollY < textHeight
                                            - g_campaignSubtitleScrollMargin)
                        ++scrollY;
                }
                strip->FillRect(g_campaignSubtitleX, g_campaignSubtitleY,
                                g_campaignSubtitleWidth,
                                g_campaignSubtitleHeight, 0);
                if (scrollDelay) {
                    strip->Draw(0, 0, g_campaignSubtitleWidth,
                                g_campaignSubtitleHeight - scrollDelay,
                                gpWindowManager->screenBitmap,
                                g_campaignSubtitleX,
                                g_campaignSubtitleY + scrollDelay, false);
                } else {
                    if (scrollY < textHeight - g_campaignSubtitleHeight) {
                        strip->Draw(0, scrollY, g_campaignSubtitleWidth,
                                    g_campaignSubtitleHeight,
                                    gpWindowManager->screenBitmap,
                                    g_campaignSubtitleX, g_campaignSubtitleY,
                                    false);
                    } else {
                        if (!textDone)
                            textEnd = GameTime::Get();
                        textDone = true;
                        strip->Draw(0, scrollY, g_campaignSubtitleWidth,
                                    g_campaignSubtitleHeight,
                                    gpWindowManager->screenBitmap,
                                    g_campaignSubtitleX, g_campaignSubtitleY,
                                    false);
                    }
                }
                if (redraw) {
                    gpWindowManager->UpdateScreen(g_campaignSubtitleX,
                                                  g_campaignSubtitleY,
                                                  g_campaignSubtitleWidth,
                                                  g_campaignSubtitleHeight);
                    redraw = false;
                }
            }

            // Complete uses the Miles stream-status import here (Mac retains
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
                gConfig.musicOn /= 2;
                gpSoundManager->StartMP3(music, 0, true);
                mp3Started = 1;
            }

            if (gConfig.VideoSubtitles)
                redraw = true;
            if (!videoDone && !SmackManager::g_playingSmackState.m_smack) {
                videoDone = true;
                videoEnd = GameTime::Get();
            }
            nextScroll = GameTime::Get() + g_campaignScrollInterval;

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

        message msg = gpInputManager->GetEvent();
        switch (msg.id) {
        case MESSAGE_KEY_DOWN:
            if (msg.codeX != KEYCODE_F4)
                finished = true;
            break;
        case MESSAGE_LEFT_BUTTON_DOWN:
        case MESSAGE_RIGHT_BUTTON_DOWN:
            finished = true;
            break;
        }
    } while (!finished);

    if (speech) {
        gpSoundManager->StopSample(speech->memSample.memHSample);
        speech->dispose();
    }
    delete strip;
    gConfig.musicOn = savedVolume;
    VideoClose();
}

// Mac retains this helper, which calls playText.
MAC_ADDRESS(0x097dbc, 0x64)
void TCampaignBrief::CampaignHeaderStruct::playScenarioText(int which, bool epilogue)
{
    gpSoundManager->StopAllSamples(1);
    m_scenarios[which]->playText(epilogue);
}

VA(0x004894e0, 0x1D)
MAC_ADDRESS(0x097e20, 0x30)
void TCampaignBrief::CampaignHeaderStruct::startScenario(
    int which, int option)
{
    m_scenarios[which]->startScenario(m_stream, option);
}

// Inlined in SCampaign's load loop (five ordered reads); Mac retains it.
MAC_ADDRESS(0x097e70, 0x104)
void CampaignScenarioInfo::read(TAbstractFile* infile)
{
    m_completed = readValue<unsigned char>(infile) != 0;
    m_days = readValue<int>(infile);
    m_score = readValue<int>(infile);
    m_completeOrder =
        static_cast<signed char>(readValue<unsigned char>(infile));
    m_index =
        static_cast<signed char>(readValue<unsigned char>(infile));
}

// Inlined in SCampaign's save loop (five ordered writes); Mac retains it.
MAC_ADDRESS(0x097f74, 0xf0)
void CampaignScenarioInfo::write(TAbstractFile* outfile) const
{
    writeValue<char>(outfile, m_completed);
    writeValue<int>(outfile, m_days);
    writeValue<int>(outfile, m_score);
    writeValue<char>(outfile, m_completeOrder);
    writeValue<char>(outfile, m_index);
}

// Complete retains this constructor in all three cross-TU callers:
// TCampaignWindow, SavedGameHeader and game. The older DC class used a
// header constructor.
VA(0x00489500, 0x88)
DC_ADDRESS(0x0bcd90, 0x70)
MAC_ADDRESS(0x098064, 0xe8)
DC_LOC(199, 6)  // CustomCampaign.h
SCampaign::SCampaign()
{
    bIsCheater = 0;
    bSecretActive = 0;
    iCurMap = -1;
    NumMapRegions = -1;
    briefing_choice = -1;
    m_crossoverArrayIndex = -1;
    iCurrentCampaign = CAMPAIGN_NONE;
    memset(bCampaignCompleted, 0, sizeof(bCampaignCompleted));
}

VA(0x00489590, 0x233)
MAC_ADDRESS(0x098380, 0xc8)
void SCampaign::selectCampaign(int campaignIndex, const char* filename)
{
    m_mapScores.clear();
    iCurrentCampaign = campaignIndex;
    iCurMap = 0;
    m_crossoverArrayIndex = -1;
    CampaignFilename = filename;
    carryover_pool.clear();

    TCampaignBrief::CampaignHeaderStruct campaign(filename);
    campaign.load();
    int count = campaign.getScenarioCount();
    CampaignScenarioInfo blank;
    for (int scenarioIndex = 0; scenarioIndex < count; ++scenarioIndex)
        m_mapScores.push_back(blank);
}

// Complete retains this vector scan and oldmain calls it across translation
// units. The older Dreamcast inline header body scans fixed arrays instead.
VA(0x004897d0, 0x43)
DC_ADDRESS(0x0e6ef8, 0x3a)
MAC_ADDRESS(0x098448, 0x3c)
DC_LOC(212, 10)  // CustomCampaign.h
bool SCampaign::CampaignComplete()
{
    for (unsigned int i = 0; i < m_mapScores.size(); ++i) {
        if (!m_mapScores[i].m_completed)
            return false;
    }
    return true;
}

// Mac 0x986e8..0x98798 expands getHero for the player and garrison lists;
// 0x987c8..0x988a4 performs the same hero lookup with five constant IDs.
// Keep those canonical accessor calls too; VC6 folds their constant guards.
// The score counter starts at its loop, as native 0x98584 does.
// Both empty pool vectors have separate full-expression lifetimes at native
// 0x98520..0x9857c; retain their push_back calls and temporary destruction.
// The entry's current-map score lookup at 0x984a0..0x984b0 is the canonical
// getCurrentScenario operation; keep that accessor as well.
// One signed index serves the score, excluded-hero, player-hero and town
// loops. Retain the native heroId/pool acquisition order.
// Every guarded statement is braced; the unbraced spelling leaves the
// garrison push_back's insert wrapper and get_score's later size() out of
// line, unlike retail.
VA(0x00489820, 0x600)
MAC_ADDRESS(0x098484, 0x4b0)  // anchor-caller(oldmain end-of-campaign arm), retail-only
void SCampaign::completeCurrentMap(
    const TCampaignBrief::CampaignHeaderStruct* header)
{
    CampaignScenarioInfo& scenario = *getCurrentScenario();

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
        int heroId = assigned_carryover[index];
        int pool = carryover_pool.size();
        while (pool--) {
            std::vector<hero>& pooled = getCrossoverHeroes(pool);
            int which = pooled.size();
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

    std::vector<hero>& crossover = getCrossoverHeroes(m_crossoverArrayIndex);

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

    getCrossoverArtifacts(m_crossoverArrayIndex).clear();

    if (CampaignComplete()) {
        bCampaignCompleted[iCurrentCampaign] = 1;
        if (iCurrentCampaign >= CAMPAIGN_AB
            && iCurrentCampaign < CAMPAIGN_CRAG && !bIsCheater) {
            // Mac completeCurrentMap +0x480 calls the retained get_score
            // body, then compares its result with 350.
            if (get_score() >= 350) {
                bSecretActive = 1;
            }
        }
    }

    pruneCrossoverHeroes(header);
}

// CompleteCurrentMap's tail call flags heroes requested by unfinished
// scenarios, keeps those heroes plus each pool's strongest permitted ones,
// gathers the leftovers' artifacts, then replaces the pool with its keep list.
// Role-based provisional name; no Dreamcast counterpart survives.
// The header is queried throughout this path; constness follows that use.
// Mac's 0x5eec storage accessor is shared by const/nonconst library aliases,
// so its displayed const-begin label does not independently prove cv.

// Retail's reverse loops test the count before decrementing. Pool and
// option counters are signed; hero selection and artifact counters are
// unsigned. Unsigned `i--` gives the JE entry / JA backedge also proved by
// exact DoPreLoadCustomization. `size()-1; i>=0; --i` adds wrong signed
// exits; `i-- > 0` instead leaves JBE entries. The forward scenario loop
// ends in signed JL at +0x264, requiring a signed index and comparison.
// The pool helper's direct return (native 0x96090..0x960a0) restores the
// three virtual-call register choices at Windows +0x1d0/+0x1df/+0x1ec.
// Remaining instruction differences: the two artifact-address LEAs at
// +0x346/+0x37f exchange SIB base/index fields (same scale and registers).
// Canonical campaign pool accessors leave those encodings unchanged; keep
// the evidenced hero artifact getters and collector rather than rewriting
// their indexed access as pointer arithmetic.
// With that helper model, naming the discarded-hero reference or sharing
// one unsigned index between both pool scans leaves all 1104 bytes unchanged.
// A single const option getter returning the stored mutable pointer is also
// byte-flat; preserve the existing const/nonconst option-query interface.
// A separate scenario-element wrapper adds an EAX-to-ECX move at the first
// membership call. Pointer/reference results, signed/unsigned indices and
// marker constness do not remove it. Mac 0x98a0c/0x98a14 identifies the vector
// lookup, but supplies no independent game helper beyond that operation.
// 2026-12-06: exact once getStartOptionCount reads m_options itself
// (customcampaign.h); the SIB orders above followed that getter level.
// 2026-12-05 flat: a named pooled[rest] reference or the accessor passed
// directly in the artifact loop, and the collector's slot declared first or
// initialized at its declaration; hoisting pooledArtifacts out of the loop
// 95.16.
VA(0x00489e20, 0x450)
MAC_ADDRESS(0x098934, 0x248)  // anchor-caller(CompleteCurrentMap +0x5e8), retail-only
void SCampaign::pruneCrossoverHeroes(const TCampaignBrief::CampaignHeaderStruct* header)
{
    bool wanted[kNumHeroes];
    header->markRequiredCampaignHeroes(wanted);

    for (int pool = carryover_pool.size(); pool--;) {
        std::vector<hero>& pooled = getCrossoverHeroes(pool);
        std::vector<hero> kept;

        for (unsigned int which = pooled.size(); which--;) {
            if (wanted[pooled[which].id]) {
                kept.push_back(pooled[which]);
                pooled.erase(pooled.begin() + which);
            }
        }

        int keepCount = 0;
        for (int scenarioIndex = 0;
             scenarioIndex < header->getScenarioCount();
             ++scenarioIndex) {
            const TCampaignBrief::ScenarioStruct* scenario =
                header->m_scenarios[scenarioIndex];
            // Mac 0x98a1c tests the caller's size before 0x98a30 calls
            // usesCrossoverPool, whose own 0x96074 guard remains distinct.
            if (!m_mapScores[scenarioIndex].m_completed
                && scenario->hasMap()
                && scenario->usesCrossoverPool(pool))
                keepCount = max(keepCount, scenario->getMaxCrossoverHeroes());
        }

        std::sort(pooled.begin(), pooled.end(), CrossoverHeroStronger());

        for (int taken = 0; taken < keepCount; ++taken) {
            if (pooled.size() == 0)
                break;
            kept.push_back(pooled.front());
            pooled.erase(pooled.begin());
        }

        for (unsigned int rest = pooled.size(); rest--;) {
            std::vector<type_artifact>& pooledArtifacts = getCrossoverArtifacts(pool);
            collectCrossoverArtifacts(pooledArtifacts, pooled[rest]);
        }

        std::sort(kept.begin(), kept.end(), CrossoverHeroStronger());
        pooled = kept;
    }
}

// Mac +0x98b7c retains this scan between pruneCrossoverHeroes and the
// epilogue wrapper. Its sole direct caller is getText at +0x93974; the
// Windows caller expands the same loop. The provisional name describes
// the returned score-table index.
// The body is the /Od SoD 3.1 one (od 0x4f5820, byte-equal at /ZI): a const
// member that indexes m_mapScores at every use, a completed test around an
// index `continue` and an order `continue`, the index signed. Its caller
// t_crossover_options::getText (od 0x4eefd0) reads the choice's score
// through getMapScore in place. Written so, getText is 100% once this body
// costs 161..174 tuples (`vc6 states --knob inline`: at 157..160 retail's
// loadMapHeader call is expanded and ~CMapHeaderData's _Destroy is not,
// 76.55%; that is the 75.91 once read as "Complete reworked this code").
// FLAGGED FOR CLEANUP (accepted for 100%): `long source` (2026-12-11). With
// an int result the body costs 160; the long's two conversions bring it to
// 163 and leave the /Od bytes as they are. Cleanup target: Complete's real
// declaration types here (an unsigned index is 157, an unsigned char
// completed flag one less).
MAC_ADDRESS(0x098b7c, 0x74)
int SCampaign::findLatestCrossoverScenario(int slot) const
{
    int score;
    long source = -1;
    for (score = 0; score < m_mapScores.size(); ++score) {
        if (m_mapScores[score].m_completed) {
            if (m_mapScores[score].m_index != slot)
                continue;
            if (source >= 0
                && m_mapScores[score].m_completeOrder
                       < m_mapScores[source].m_completeOrder)
                continue;
            source = score;
        }
    }
    return source;
}

VA(0x0048a270, 0x2F)
MAC_ADDRESS(0x098bf0, 0x34)
void SCampaign::playScenarioPrologue(TCampaignBrief::CampaignHeaderStruct* header)
{
    int map = iCurMap;
    header->playScenarioText(map, false);
}

VA(0x0048a2a0, 0x70)
MAC_ADDRESS(0x098c24, 0x8c)
void SCampaign::playScenarioEpilogue(TCampaignBrief::CampaignHeaderStruct* header)
{
    int map = iCurMap;
    header->playScenarioText(map, true);
    if (iCurrentCampaign == CAMPAIGN_NEUTRAL1 && m_mapScores[0].m_completed
        && m_mapScores[1].m_completed && !m_mapScores[2].m_completed) {
        header->playScenarioText(2, false);
    }
}

// Complete campaign deserialization; no Dreamcast SCampaign counterpart.
// Retail proves the 0x66a9-byte legacy record, sixteen 0x462-byte heroes,
// and field-by-field promotion (not a whole-record copy). The modern arm
// mirrors save(): one pool count resizes both carry-over vectors.
// Pool references preserve addresses evaluated before reads and constructor
// calls; the legacy hero-count bound is re-read each turn. The score vector
// is accessed through its campaign owner, without a cached outer reference.
// Both leading clear() wrappers must remain: their nested erase calls agree
// with retail, while spelling erase(begin(), end()) expands those workers.

// Retail's count loads mask to 8/16 bits and keep signed int loop bounds.
// Artifact fields sign-extend two-byte reads into the shared TArtifact type.
// The legacy secret flag is reset after assigning the campaign filename.

// Mac retains this pre-v28 per-hero conversion at code 0:0x98cb0 and calls it
// from SCampaign::load. VC6 expands the helper at that same source call and
// changes the surrounding vector inlining. Its original spelling is unproved.
MAC_ADDRESS(0x098cb0, 0x218)
static void convertLegacyCampaignHero(hero& newHero,
                                      const LegacyCampaignHero& oldHero)
{
    newHero.id = oldHero.m_id;
    newHero.playerOwner = oldHero.m_owner;
    strcpy(newHero.name, oldHero.m_name);
    newHero.hero_class = oldHero.m_heroClass;
    newHero.portrait = oldHero.m_portrait;
    newHero.last_magic_school_level = oldHero.m_lastMagicSchoolLevel;
    newHero.experience = oldHero.m_experience;
    newHero.Level = oldHero.m_level;
    newHero.iLevelSeed = oldHero.m_levelSeed;
    newHero.lastWisdom = oldHero.m_lastWisdom;
    newHero.heroArmy = oldHero.m_army;
    memcpy(newHero.SSLevel, oldHero.m_skillLevel,
           sizeof(newHero.SSLevel));
    memcpy(newHero.SSOrder, oldHero.m_skillOrder,
           sizeof(newHero.SSOrder));
    newHero.numSSs = oldHero.m_skillCount;

    for (int equippedSlot = 0; equippedSlot < kNumArtifactSlots + 1; ++equippedSlot) {
        type_artifact artifact = oldHero.m_equipped[equippedSlot];
        if (artifact.type != eArtifactNone)
            newHero.equip_artifact(artifact, equippedSlot);
    }
    for (int backpackSlot = 0; backpackSlot < HERO_BACKPACK_CAPACITY; ++backpackSlot) {
        type_artifact artifact = oldHero.m_backpack[backpackSlot];
        if (artifact.type != eArtifactNone)
            newHero.add_to_backpack(artifact, backpackSlot);
    }
    for (int spell = 0; spell < kNumSpells; ++spell) {
        if (oldHero.m_inSpellbook[spell])
            newHero.AddSpell(spell);
    }
    for (int stat = 0; stat < kNumPrimarySkills; ++stat)
        newHero.SetPrimarySkill(stat, oldHero.m_stats[stat]);
}

// Inferred serialized-record operations: the assigned-hero signed ID stream
// belongs to the campaign, while a scenario score reader fills one
// already selected record. The assigned-list reader is an ordinary private
// campaign member; only load calls it, and its list belongs to that receiver.
// They preserve the scalar read order and widths; no DC declaration or
// retained retail procedure proves these names or interfaces. Mac load
// expands the reader (0x99510..0x99584) where the Mac candidate calls an
// out-of-line body, so it is an inline definition (Windows-flat).
inline void SCampaign::readAssignedHeroes(TAbstractFile* infile, int count)
{
    assigned_carryover.resize(count);
    for (int assignedIndex = 0; assignedIndex < count; ++assignedIndex) {
        assigned_carryover[assignedIndex] = readValue<short>(infile);
    }
}

// Before pool-query recovery, 99.0228%: record readers, score ownership and shared
// inner counter recover every retail call decision, stack home and the
// legacy arm. Of 89 blocks, 88 have exact sizes; the modern hero-load loop
// still forms its receiver differently, followed by artifact-read register
// differences. Named hero pointer/reference receiver probes are byte-flat.
// Further indexed-iterator, shared-count and free/member reader models do
// not improve this. DC has no corresponding load: its campaign pools are
// fixed arrays and its hero loader predates the versioned stream interface.
// Mac 0x99510..0x99538 reads the final byte count before resizing the ID list;
// the same count bounds the short-ID reads at 0x9954c..0x99584. Passing this
// count from load into the private fixed-count reader restores its retail
// expansion (96.18% -> 99.00%) while retaining the canonical pool accessors.
// The record boundary and name are inferred; neither build retains a separate
// reader body. Reading the count inside that helper leaves a Windows call.
// 2026-12-06: at the hero load retail reloads the bound pool reference,
// takes its first element in EAX and adds it to a copy of the scaled index
// (0x48acc3..0x48acd7): mov ecx, edi / mov eax, [edx+4] / add ecx, eax,
// where this compile loads the first element into ECX and adds the index.
// One object (99.02): begin() + inner, begin()[inner], inner + begin(), a
// named hero pointer, reference or iterator, &front(). The accessor written
// again at the load, getCrossoverHeroes(pool)[inner], scores 99.55 because
// its extra scratch register lines up the artifact loop behind it, but it
// re-indexes the outer vector where retail reads the saved reference; not
// kept. at() 95.82, an iterator loop 96.70, the accessor at any artifact
// use 96.65..99.12.
// 2026-12-10 (99.02 -> 100): the /Od SoD 3.1 body (0x4f59d0) has no pool
// counter: both pool loops reuse i, as here. With it, the legacy arm's
// first stores in its order, the unsigned short artifact count and the
// score read without a reference local (all flat). Not kept from it: the
// assigned-hero loop written in place 96.62, the legacy conversion
// without its two references 96.79.
VA(0x0048a310, 0xB1E)
MAC_ADDRESS(0x098ec8, 0x6d4)  // SavedGameHeader::Load caller + member/helper graph
void SCampaign::load(TAbstractFile* infile, int saveVersion)
{
    int i;
    int inner;
    m_mapScores.clear();
    carryover_pool.clear();

    if (saveVersion < 28) {
        LegacyCampaignSave saved;
        infile->read(&saved, sizeof(saved));

        bIsCheater = saved.m_isCheater;
        NumMapRegions = -1;
        iCurMap = saved.m_currentMap;
        iCurrentCampaign = saved.m_currentCampaign;
        m_crossoverArrayIndex = 0;
        briefing_choice = saved.m_briefingChoice;
        CampaignFilename = saved.m_campaignFilename;
        bSecretActive = false;

        memset(bCampaignCompleted, 0, sizeof(bCampaignCompleted));
        // Retail 0x48a406..0x48a41f copies 4+2+1 bytes: only the seven
        // built-in campaigns are promoted from the legacy eight-slot array.
        memcpy(bCampaignCompleted, saved.m_campaignCompleted, CAMPAIGN_AB);

        m_mapScores.resize(saved.m_numScenarios);
        for (i = 0; i < saved.m_numScenarios; ++i) {
            CampaignScenarioInfo& scenario = m_mapScores[i];
            // Retail +0x191 preserves this field assignment order.
            scenario.m_days = saved.m_scenarioDays[iCurrentCampaign][i];
            scenario.m_index = g_legacyCampaignScenarioIndices[iCurrentCampaign][i];
            scenario.m_score = saved.m_scenarioScores[iCurrentCampaign][i];
            scenario.m_completed =
                saved.m_scenarioCompleted[iCurrentCampaign][i];
        }

        carryover_pool.resize(2);
        carryover_artifact.resize(2);

        for (i = 0; i < 2; ++i) {
            std::vector<hero>& heroPool = getCrossoverHeroes(i);
            heroPool.resize(saved.m_carryOverHeroCounts[i]);

            for (inner = 0;
                 inner < saved.m_carryOverHeroCounts[i]; ++inner) {
                const LegacyCampaignHero& oldHero =
                    saved.m_carryOverHeroes[i][inner];
                hero& newHero = heroPool[inner];

                convertLegacyCampaignHero(newHero, oldHero);
            }
        }
        return;
    }

    bIsCheater = readValue<unsigned char>(infile) != 0;
    if (saveVersion >= 26) {
        bSecretActive = readValue<unsigned char>(infile) != 0;
    } else {
        bSecretActive = false;
    }
    iCurMap = readValue<unsigned char>(infile);
    iCurrentCampaign = readValue<unsigned char>(infile);
    if (saveVersion < 36
            && iCurrentCampaign == PRE36_CAMPAIGN_REMAP_SOURCE)
        iCurrentCampaign = CAMPAIGN_CUSTOM;
    NumMapRegions = static_cast<signed char>(readValue<unsigned char>(infile));
    m_crossoverArrayIndex = readValue<unsigned char>(infile);
    briefing_choice = static_cast<signed char>(readValue<unsigned char>(infile));

    CampaignFilename = readLengthPrefixedString(infile);
    if (saveVersion >= 36) {
        infile->read(bCampaignCompleted, sizeof(bCampaignCompleted));
    } else {
        infile->read(bCampaignCompleted, 14);
        std::fill(bCampaignCompleted + 14,
                  bCampaignCompleted + sizeof(bCampaignCompleted), 0);
    }

    int count = readValue<unsigned char>(infile);
    m_mapScores.resize(count);
    for (i = 0; i < count; ++i)
        m_mapScores[i].read(infile);

    count = readValue<unsigned char>(infile);
    carryover_pool.resize(count);
    carryover_artifact.resize(count);

    for (i = 0; i < count; ++i) {
        std::vector<hero>& heroPool = getCrossoverHeroes(i);
        int heroCount = readValue<unsigned char>(infile);
        heroPool.resize(heroCount);
        for (inner = 0; inner < heroCount; ++inner)
            heroPool[inner].load(infile, saveVersion);

        std::vector<type_artifact>& artifactPool = getCrossoverArtifacts(i);
        int artifactCount = readValue<unsigned short>(infile);
        artifactPool.resize(artifactCount);
        for (inner = 0; inner < artifactCount;
             ++inner) {
            artifactPool[inner].type =
                TArtifact(readValue<short>(infile));
            artifactPool[inner].spell = SpellID(readValue<short>(infile));
        }
    }

    int assignedCount = readValue<unsigned char>(infile);
    readAssignedHeroes(infile, assignedCount);
}

// The fixed pre-v28 record uses the old 0x462 hero layout; declaration-order
// base/member construction, no custom body. SCampaign::Load passes its
// address to the 16-element constructor iterator.
VA_COMPGEN(0x0048AE30, 0x5D, CLASS_CTOR, LegacyCampaignHero)
MAC_COMPGEN_ADDRESS(0x09959c, 0x70, CLASS_CTOR, LegacyCampaignHero)

// Complete campaign serialization; no SCampaign::Save counterpart appears
// in the Dreamcast roster. Retail writes seven leading bytes, the campaign
// filename length/data, 21 completion flags, then counted score, carry-over,
// and assigned-carryover runs. Counts are re-read across their back edges.
// Hero counts are bytes; artifact counts/fields and assigned values use
// two bytes. The outer hero/artifact vectors share a 16-byte element stride.

VA(0x0048ae90, 0x370)
MAC_ADDRESS(0x09960c, 0x3b4)  // link-order successor of LegacyCampaignHero's ctor; SCampaign::Load's mirror
void SCampaign::save(TAbstractFile* outfile)
{
    unsigned int index;

    writeValue<char>(outfile, bIsCheater);
    writeValue<char>(outfile, bSecretActive);
    writeValue<char>(outfile, iCurMap);
    writeValue<char>(outfile, iCurrentCampaign);
    writeValue<char>(outfile, NumMapRegions);
    writeValue<char>(outfile, m_crossoverArrayIndex);
    writeValue<char>(outfile, briefing_choice);

    writeLittleEndianCopy<int>(outfile, CampaignFilename.length());
    outfile->write(CampaignFilename.c_str(), CampaignFilename.length());
    outfile->write(bCampaignCompleted, sizeof(bCampaignCompleted));

    writeValue<char>(outfile, m_mapScores.size());
    for (index = 0; index < m_mapScores.size();
         ++index) {
        m_mapScores[index].write(outfile);
    }

    writeValue<char>(outfile, carryover_pool.size());
    for (index = 0; index < carryover_pool.size(); ++index) {
        std::vector<hero>& heroPool = getCrossoverHeroes(index);
        writeValue<char>(outfile, heroPool.size());

        for (unsigned int whichHero = 0;
             whichHero < heroPool.size(); ++whichHero)
            heroPool[whichHero].save(outfile);

        std::vector<type_artifact>& artifactPool = getCrossoverArtifacts(index);
        writeLittleEndianCopy<unsigned short>(outfile, artifactPool.size());
        for (unsigned int whichArtifact = 0;
             whichArtifact < artifactPool.size(); ++whichArtifact) {
            writeLittleEndianCopy<short>(
                outfile, artifactPool[whichArtifact].type);
            writeLittleEndianCopy<short>(outfile, artifactPool[whichArtifact].spell);
        }
    }

    writeValue<char>(outfile, assigned_carryover.size());
    for (index = 0; index < assigned_carryover.size();
         ++index) {
        writeLittleEndianCopy<short>(
            outfile, static_cast<short>(assigned_carryover[index]));
    }
}

// SCampaign::Load's retained Dinkumware helper cluster.
VA_COMPGEN(0x004013D0, 0x28, VECTOR_CONSTRUCTOR_ITERATOR, LegacyCampaignHero)

VA_COMPGEN(0x00404140, 0x03, VECTOR_DESTROY, type_artifact)

VA_COMPGEN(0x0048B440, 0x21, VECTOR_SIZE, CampaignScenarioInfo)

VA_COMPGEN(0x0048B470, 0x23, VECTOR_SIZE, hero)

VA_COMPGEN(0x004AF4E0, 0x13, VECTOR_SIZE, hero_vector)

VA_COMPGEN(0x0048C270, 0x285, VECTOR_INSERT, hero_vector)

VA_COMPGEN(0x0048C7A0, 0x285, VECTOR_INSERT, type_artifact_vector)

// The single-element arms of the same two overload groups (vector<hero> and
// vector<type_artifact>).
VA_COMPGEN(0x0048c0e0, 0x183, VECTOR_INSERT, hero_vector)

VA_COMPGEN(0x0048c610, 0x183, VECTOR_INSERT, type_artifact_vector)

VA_COMPGEN(0x0048CA30, 0x6A, VECTOR_ERASE, type_artifact_vector)

VA_COMPGEN(0x0048CAE0, 0x2E4, VECTOR_INSERT, CampaignScenarioInfo)

VA_COMPGEN(0x0048CDD0, 0x44, VECTOR_ERASE, CampaignScenarioInfo)

VA_COMPGEN(0x0048D060, 0x331, VECTOR_INSERT, hero)

VA_COMPGEN(0x0048D3A0, 0x6D, VECTOR_ERASE, hero)

VA_COMPGEN(0x0054D330, 0x246, VECTOR_INSERT, type_artifact)

VA(0x0048b200, 0x80)
DC_ADDRESS(0x07d374, 0x4a)
MAC_ADDRESS(0x0999c0, 0x74)
DC_LOC(198, 8)
int SCampaign::get_score() const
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
DC_LOC(209, 8)
int SCampaign::get_total_time() const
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
void SCampaign::applyBriefingChoice(int option)
{
    briefing_choice = option;
    assigned_carryover.clear();
    if (iCurrentCampaign == ALIGNMENT_CHOICE_CAMPAIGN_A
        && iCurMap == ALIGNMENT_CHOICE_MAP)
        gpGame->sSetup.alignment[2] = TOWN_INFERNO;
    if (iCurrentCampaign == ALIGNMENT_CHOICE_CAMPAIGN_B
        && iCurMap == ALIGNMENT_CHOICE_MAP) {
        switch (option) {
        case BRIEFING_CHOICE_FIRST:
            gpGame->sSetup.alignment[2] = TOWN_INFERNO;
            break;
        case BRIEFING_CHOICE_SECOND:
            gpGame->sSetup.alignment[2] = TOWN_DUNGEON;
            break;
        }
    }
}

VA_COMPGEN(0x0048C500, 0xA3, VECTOR_ERASE, hero_vector)

// COMDAT pairing: std::_Sort<hero, CrossoverHeroStronger>. The map hero
// placeholders' own sort, instantiated by ScenarioStruct::PlaceCrossoverHeroes.
VA_COMPGEN(0x0048eec0, 0x3ED, STD_SORT_0, HeroPlaceholderData_HeroPlaceholderStronger)

VA_COMPGEN(0x0048f630, 0x1AE, STD_SORT, HeroPlaceholderData_HeroPlaceholderStronger)

VA_COMPGEN(0x0048f7e0, 0x159, STD_SORT, hero_crossoverherostronger)

// COMDAT pairing: std::_Sort_0<hero, CrossoverHeroStronger>.
VA_COMPGEN(0x0048f2b0, 0x333, STD_SORT_0, hero_crossoverherostronger)

VA_COMPGEN(0x0048fa40, 0x1D7, STD_MEDIAN, hero_crossoverherostronger)

VA_COMPGEN(0x0048f940, 0xF4, STD_UNGUARDED_INSERT, hero_crossoverherostronger)

VA_COMPGEN(0x0048fc20, 0x195, STD_UNGUARDED_PARTITION, hero_crossoverherostronger)

// COMDAT pairing: bitset<145>::_Xran and bitset<8>::_Xran.
VA_COMPGEN(0x0048d9a0, 0xCB, BITSET_XRAN, Bitset145)

VA_COMPGEN(0x0048da70, 0xCB, BITSET_XRAN, Bitset8)

VA_COMPGEN(0x0048d440, 0x3E, VECTOR_UCOPY, hero)

VA_COMPGEN(0x0048d8d0, 0x38, VECTOR_UCOPY, type_artifact_vector)

// COMDAT pairing: hero::copy_backward.
VA_COMPGEN(0x0048e880, 0x3B, STD_COPY_BACKWARD, hero)

// The adjacent hero fill: hero::operator= once per element.
VA_COMPGEN(0x0048e850, 0x2A, STD_FILL, hero)

// COMDAT pairing: hero::_Ufill.
VA_COMPGEN(0x0048d970, 0x2C, VECTOR_UFILL, hero)

// CatchableType's copyFunction selects this overload, not the string ctor.
VA_COMPGEN(0x00404700, 0x157, IMPLICIT_COPY_CTOR, out_of_range)

// COMDAT pairing: vector<vector<hero>>::_Destroy.
VA_COMPGEN(0x0048c5b0, 0x53, VECTOR_DESTROY, hero_vector)

// COMDAT pairing: vector<hero>::operator=.
VA_COMPGEN(0x0045ff30, 0x2C0, VECTOR_COPY_ASSIGN, hero)

VA_COMPGEN(0x00460850, 0x4B1, IMPLICIT_COPY_CTOR, hero)
MAC_COMPGEN_ADDRESS(0x06bd4c, 0x3e4, IMPLICIT_COPY_CTOR, hero)

VA_COMPGEN(0x004603a0, 0x355, STD_CONSTRUCT, hero)

// --- basic_filebuf<char> and the <fstream> COMDAT block --------------------
VA_COMPGEN(0x0048b4e0, 0x1E1, FILEBUF_OVERFLOW, char)

VA_COMPGEN(0x0048b6d0, 0x1B0, FILEBUF_PBACKFAIL, char)

VA_COMPGEN(0x0048b880, 0x30, FILEBUF_UNDERFLOW, char)

VA_COMPGEN(0x0048b8b0, 0x1E9, FILEBUF_UFLOW, char)

VA_COMPGEN(0x0048baa0, 0x86, FILEBUF_SEEKOFF, char)

VA_COMPGEN(0x0048bb30, 0x188, FILEBUF_SEEKPOS, char)

VA_COMPGEN(0x0048bcc0, 0x32, FILEBUF_SETBUF, char)

VA_COMPGEN(0x0048bd00, 0x1B, FILEBUF_SYNC, char)

// Slot 0 of the same vtable.
VA_COMPGEN(0x0048bd20, 0x21, SCALAR_DELETING_DTOR, basic_filebuf)

// COMDAT pairing: basic_streambuf<char>::_Init(), the nullary base
// initializer.
VA_COMPGEN(0x0048bea0, 0x58, STREAMBUF_INIT, char)

// COMDAT pairing: vector<hero>::capacity and vector<hero>::_Destroy, both
// reached from the campaign's carry-over hero vector.
VA_COMPGEN(0x0048ce20, 0x23, VECTOR_CAPACITY, hero)

VA_COMPGEN(0x0048d410, 0x26, VECTOR_DESTROY, hero)

VA_COMPGEN(0x0048ce50, 0x210, VECTOR_INSERT, hero)

// COMDAT pairing: basic_filebuf<char>::_Init(FILE*, _Initfl).
VA_COMPGEN(0x0048d4b0, 0xE2, FILEBUF_INIT, char)

VA_COMPGEN(0x0048dc10, 0x35, VECTOR_UCOPY, type_artifact)

// COMDAT pairing: locale::locale(const locale&) and locale's default
// constructor.
VA_COMPGEN(0x00488e60, 0x4B, CLASS_CTOR, locale)

// ScenarioStruct's deleting wrapper is inlined here; its ordinary destructor
// is owned by this file.
VA_COMPGEN(0x0048d800, 0x19, CLASS_CTOR, locale)

VA_COMPGEN(0x0048d860, 0x38, VECTOR_UCOPY, hero_vector)

VA_COMPGEN(0x0048d8a0, 0x29, VECTOR_UFILL, hero_vector)

VA_COMPGEN(0x0048d910, 0x29, VECTOR_UFILL, type_artifact_vector)

VA_COMPGEN(0x0048dcc0, 0x285, STD_FILL, hero_vector)

VA_COMPGEN(0x0048df50, 0x2C9, STD_COPY_BACKWARD, hero_vector)

VA_COMPGEN(0x0048e4f0, 0x1A0, STD_FILL, type_artifact_vector)

VA_COMPGEN(0x0048e690, 0x1B1, STD_COPY_BACKWARD, type_artifact_vector)

VA_COMPGEN(0x0048eb60, 0x67, CLASS_CTOR, codecvt)

VA_COMPGEN(0x0048ec10, 0x18, CODECVT_DO_LENGTH, char)

// The two starting-options records' own vector helpers; the hero choice's
// _Ucopy folds onto vector<type_artifact>'s (same element width), so only
// its _Ufill has its own address.
VA_COMPGEN(0x0048dba0, 0x31, VECTOR_UCOPY, TCampaignCrossoverChoice)

VA_COMPGEN(0x0048dbe0, 0x28, VECTOR_UFILL, TCampaignCrossoverChoice)

VA_COMPGEN(0x0048dc50, 0x2C, VECTOR_UFILL, TCampaignHeroChoice)

VA_COMPGEN(0x0048e9e0, 0xB, STD_CONSTRUCT, TCampaignCrossoverChoice)

// ScenarioStruct::read's prerequisite append retains single-element insert
// in retail: ret 8, returned iterator and byte-sized copies distinguish it
// from count insert (ret 12). Its element is bool: Mac appends through
// MSL's packed vector<bool> insert (0x9d354), and VC6's std::vector<bool>
// is the primary byte template. With that element and the option guard
// read through getStartOptions(), push_back keeps this insert out of line
// (nested budget 61 against cost 62) and emits its three children.
VA_COMPGEN(0x0048bf00, 0x1AD, VECTOR_INSERT_SINGLE, bool)

VA_COMPGEN(0x0048db40, 0x24, VECTOR_UCOPY, bool)

// rmg_terrain emits a byte-identical vector<unsigned char> _Ufill for its
// own retained 0x5b8060.
VA_COMPGEN(0x0048db70, 0x24, VECTOR_UFILL, bool)

VA_COMPGEN(0x0048e9d0, 0x09, STD_CONSTRUCT, bool)

// --- the <fstream> facet block ---------------------------------------------

// The destructor and the conversion setup, matched against the object's own
// free COMDATs:
VA_COMPGEN(0x0048bd50, 0x14F, IMPLICIT_DTOR, basic_filebuf)

VA_COMPGEN(0x0048d5a0, 0x22E, FILEBUF_INITCVT, char)

VA_COMPGEN(0x0048d820, 0x3B, STREAMBUF_GETLOC, char)

// std::copy over hero*, the forward twin of copy_backward; the const and
// non-const source overloads fold, so one claim names the row.
// out_of_range's string constructor, not the CatchableType copy constructor.
VA_COMPGEN(0x00487bd0, 0x160, CLASS_NONCOPY_CTOR, out_of_range)

VA_COMPGEN(0x0048dc80, 0x3B, STD_COPY, hero)

// std::copy over vector<hero> values (SCampaign::selectCampaign and
// SCampaign::operator=).
VA_COMPGEN(0x0048e220, 0x2C6, STD_COPY, hero_vector)

VA_COMPGEN(0x0048ece0, 0x37, BITSET_TEST, Bitset129)

VA_COMPGEN(0x0048ed20, 0x25, BITSET_TIDY, Bitset129)

// bitset<129>::reference::operator=, called by ScenarioStruct::read and
// game::LoadMap.
VA_COMPGEN(0x0048ead0, 0x6A, BITSET_REFERENCE_ASSIGN, Bitset129)

VA_COMPGEN(0x0054c6f0, 0x39, VECTOR_ERASE, type_artifact)

// The facet's installation and teardown: _Addfac copies the locale, adds
// the codecvt and hands the locale back; _Tidyfac's _Save parks the facet
// under a `_Lockit` and registers _Tidy with atexit.
VA_COMPGEN(0x0048e8c0, 0x102, LOCALE_ADDFAC_CODECVT, char)

VA_COMPGEN(0x0048ec60, 0x7B, TIDYFAC_CODECVT_SAVE, char)

VA_COMPGEN(0x0048ed50, 0x92, TIDYFAC_CODECVT_TIDY, char)

VA_COMPGEN(0x0048ebd0, 0x3, CODECVT_BASE_DO_ALWAYS_NOCONV, char)

VA_COMPGEN(0x0048ebe0, 0x6, CODECVT_BASE_DO_ENCODING, char)

VA_COMPGEN(0x0048ebf0, 0x1C, CODECVT_DO_IN, char)

// ...and the facet's scalar deleting destructor, slot 0 of its vftable.
VA_COMPGEN(0x0048ec30, 0x21, SCALAR_DELETING_DTOR, codecvt)
