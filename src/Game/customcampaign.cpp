#include "text.h"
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

const char* g_campaignBuildingIconNames[kNumTownTypes][MAX_BUILDING_TYPE] = {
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
// referenced from exactly one site in the whole image - that body.
const int g_campaignVideoIds[101] = { 38, 39, 40, 45, 46, 47, 41, 42, 43, 48, 49, 50, 51, 55, 62, 56, 57, 58, 52, 53, 54, 59, 60, 61, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 102, 103, 104, 105, 106, 107, 113, 114, 115, 116, 117, 97, 98, 99, 100, 101, 108, 109, 110, 111, 112, 118, 119, 120, 121, 122, 136, 137, 138, 139, 140, 123, 124, 125, 126, 127, 128, 129, 130, 131, 132, 133, 134, 135 };
char* CampaignVoice[101] = { "g1a", "g1b", "g1c", "e1a", "e1b", "e1c", "n1a", "n1b", "n1c_d", "g2a", "g2b", "g2c", "g2d", "e2a", "e2Ae", "e2b", "e2c", "e2d", "g3a", "g3b", "g3c", "s1a", "s1b", "s1c", "ABvoAB1", "ABvoAB2", "ABvoAB3", "ABvoAB4", "ABvoAB5", "ABvoAB6", "ABvoAB7", "ABvoAB8", "ABvoAB9", "ABvoDB1", "ABvoDB2", "ABvoDB3", "ABvoDB4", "ABvoDB5", "ABvoDS1", "ABvoDS2", "ABvoDS3", "ABvoDS4", "ABvoDS5", "ABvoFL1", "ABvoFL2", "ABvoFL3", "ABvoFL4", "ABvoFL5", "ABvoFW1", "ABvoFW2", "ABvoFW3", "ABvoFW4", "ABvoFW5", "ABvoPF1", "ABvoPF2", "ABvoPF3", "ABvoPF4", "H3x2BBa", "H3x2BBb", "H3x2BBc", "H3x2BBd", "H3x2BBe", "H3x2BBf", "H3x2ELa", "H3x2ELb", "H3x2ELc", "H3x2ELd", "H3x2ELe", "H3x2HSa", "H3x2HSb", "H3x2HSc", "H3x2HSd", "H3x2HSe", "H3x2NBa", "H3x2NBb", "H3x2NBc", "H3x2NBd", "H3x2NBe", "H3x2RNa", "H3x2RNb", "H3x2RNc", "H3x2RNd", "H3x2RNe", "H3x2SPa", "H3x2SPb", "H3x2SPc", "H3x2SPd", "H3x2SPe", "H3x2UAa", "H3x2UAb", "H3x2UAc", "H3x2UAd", "H3x2UAe", "H3x2UAf", "H3x2UAg", "H3x2UAh", "H3x2UAi", "H3x2UAj", "H3x2UAk", "H3x2UAl", "H3x2UAm" };
// Scenario ordinals used when the fixed legacy matrices are promoted to the
// current variable-length CampaignScenarioInfo vector.
static const int g_legacyCampaignScenarioIndices[CAMPAIGN_AB][4] = {
    {0, 0, 0, 0},
    {0, 0, 0, 0},
    {0, 1, 0, 0},
    {0, 0, 0, 0},
    {0, 1, 0, 0},
    {0, 0, 0, 0},
    {0, 0, 0, 0}
};

// StartMusic and MapTextStruct::Play read the campaign music cue table
// through g_campaignMusicTraits, the reference cell campaignmusic.cpp
// defines.

// The campaign file version at which a scenario's crossover-artifact plane
// widened from 129 bits to 144; ScenarioStruct::Read still reads and widens
// the narrow plane below it.
static const int g_campaignVersionWideArtifacts = 6;

static const int g_crossoverPrimaryArtifactSlots = 16;
static const int g_crossoverBonusAmount = 4;
static const int g_crossoverPatrolRadius = 10;

// MapTextStruct::Play's own domain. The two video ordinals that select the
// lowered origin are the compare set the entry chain tests (`== 0x11`, `>=
// 0x18 && != 0x45`), and the id the sixth VideoOpen argument is switched on
// happens to share the lowered origin's value without being the same
// quantity.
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
class TStreamBufFile : public TAbstractFile {
public:
    TStreamBufFile(std::streambuf* newBuffer) : m_buffer(newBuffer) {}
    virtual int read(void* data, int size);
    virtual int write(const void* data, int size);

    std::streambuf* m_buffer;
};

// The campaign stream adapter owns these two virtuals and its local
// constructor above.
int TStreamBufFile::read(void* data, int size)
{
    return m_buffer->sgetn(static_cast<char*>(data), size);
}

int TStreamBufFile::write(const void* data, int size)
{
    return m_buffer->sputn(static_cast<const char*>(data), size);
}

// The primary-total plus 28 secondary-skill sum moved with campaign hero
// sorting into this TU.
int hero_power(hero* this_hero)
{
    int pri_skill = this_hero->get_primary_skill_total();
    int sec_skill = 0;
    for (int skill = 0; skill < kNumSecSkills; ++skill)
        sec_skill += this_hero->SSLevel[skill];
    return pri_skill + sec_skill;
}

struct CrossoverHeroStronger {
    bool operator()(hero& lhs, hero& rhs) const;
};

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

t_start_bonus::~t_start_bonus()
{
}

void t_start_spell_bonus::read(TAbstractFile* file)
{
    m_hero = readValue<short>(file);
    m_spell = readValue<unsigned char>(file);
}

bool t_start_spell_bonus::usesBitmapIcon() const
{
    return false;
}

const char* t_start_spell_bonus::getIconResourceName() const
{
    return "SpellBon.def";
}

void t_start_spell_bonus::apply(int whichPlayer) const
{
    hero* target = getCampaignBonusHero(m_hero, whichPlayer);
    if (target != NULL)
        target->AddSpell(m_spell);
}

// The shared hero picker. numHeroes is re-read from the record on every
// pass.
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
std::string t_start_spell_bonus::getText() const
{
    return format_string(GameText->GetText(GENERAL_TEXT_CAMPAIGN_START_WITH_ITEM_FORMAT), akSpellTraits[m_spell].m_name);
}

std::string t_start_spell_scroll_bonus::getText() const
{
    return format_string(GameText->GetText(GENERAL_TEXT_CAMPAIGN_START_WITH_SCROLL_FORMAT), akSpellTraits[m_spell].m_name);
}

void t_start_spell_scroll_bonus::apply(int whichPlayer) const
{
    hero* target = getCampaignBonusHero(m_hero, whichPlayer);
    if (target != NULL) {
        type_artifact scroll(static_cast<SpellID>(m_spell));
        target->GiveArtifact(scroll, 0, false);
    }
}

void t_start_creature_bonus::apply(int whichPlayer) const
{
    playerData* player = &gpGame->player[whichPlayer];
    if ((gpGame->sCampaign.iCurrentCampaign == CAMPAIGN_GOOD2 &&
         gpGame->sCampaign.iCurMap == GAME_SCENARIO_0) ||
        (gpGame->sCampaign.iCurrentCampaign == CAMPAIGN_GOOD3 &&
         gpGame->sCampaign.iCurMap == GAME_SCENARIO_1)) {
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

void t_start_creature_bonus::read(TAbstractFile* file)
{
    m_hero = readValue<short>(file);
    m_creature = readValue<short>(file);
    m_count = readValue<unsigned short>(file);
}

bool t_start_creature_bonus::usesBitmapIcon() const
{
    return false;
}

const char* t_start_creature_bonus::getIconResourceName() const
{
    return "twcrport.def";
}

int t_start_creature_bonus::getIconIndex() const
{
    return m_creature + 2;
}

// Singular against plural on a count of exactly one, and an empty name
// for any creature outside the 0..150 table.
std::string t_start_creature_bonus::getText() const
{
    const char* name;
    if (m_creature < 0 || m_creature > g_creatureTypeLast)
        name = "";
    else if (m_count == 1)
        name = akCreatureTypeTraits[m_creature].m_name;
    else
        name = akCreatureTypeTraits[m_creature].m_plural_name;
    return format_string(GameText->GetText(GENERAL_TEXT_CAMPAIGN_START_WITH_QUANTITY_FORMAT), m_count, name);
}

void t_start_building_bonus::read(TAbstractFile* file)
{
    unsigned char building;
    file->read(&building, sizeof(unsigned char));
    m_building = building;
}

bool t_start_building_bonus::usesBitmapIcon() const
{
    return true;
}

const char* t_start_building_bonus::getIconResourceName() const
{
    return g_campaignBuildingIconNames[m_town][m_building];
}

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

std::string t_start_building_bonus::getText() const
{
    const char* format = GameText->GetText(GENERAL_TEXT_CAMPAIGN_START_WITH_ITEM_FORMAT);
    return format_string(format, GetBuildingName(m_town, m_building));
}

void t_start_building_bonus::setTown(int town)
{
    m_town = town;
    m_building = g_eventBuildingIds[town][m_building];
}

bool t_start_artifact_bonus::usesBitmapIcon() const
{
    return false;
}

const char* t_start_artifact_bonus::getIconResourceName() const
{
    return "ArtifBon.def";
}

std::string t_start_artifact_bonus::getText() const
{
    return format_string(GameText->GetText(GENERAL_TEXT_CAMPAIGN_START_WITH_ITEM_FORMAT),
                         akArtifactTraits[m_artifact].m_name);
}

void t_start_artifact_bonus::apply(int whichPlayer) const
{
    hero* target = getCampaignBonusHero(m_hero, whichPlayer);
    if (target != NULL) {
        type_artifact granted(static_cast<TArtifact>(m_artifact));
        target->GiveArtifact(granted, 0, false);
    }
}

void t_start_artifact_bonus::read(TAbstractFile* file)
{
    short value;
    file->read(&value, sizeof(short));
    m_hero = value;
    file->read(&value, sizeof(short));
    m_artifact = value;
}

bool t_start_primary_skill_bonus::usesBitmapIcon() const
{
    return false;
}

const char* t_start_primary_skill_bonus::getIconResourceName() const
{
    return "PSkilBon.def";
}

// The frame is the strongest of the four deltas, and ties keep the FIRST:
// the compare is `>` against a running best that starts at zero, so an
// all-negative row still answers 0.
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
                "+%d %s",
                m_skills[stat], gStatNames[stat]);
            --remaining;
            if (remaining == 1)
                list += GameText->GetText(GENERAL_TEXT_LIST_AND);
            else if (remaining > 0)
                list += ", ";
        }
    }
    list = format_string(GameText->GetText(GENERAL_TEXT_CAMPAIGN_START_WITH_ITEM_FORMAT), list.c_str());
    return list;
}

// Each delta is added to the CLAMPED current value: anything above 99
// saturates there, a positive value is taken as it stands, and a
// non-positive one falls back to the stat's own floor - zero for attack
// and defence, one for power and knowledge.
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

void t_start_primary_skill_bonus::read(TAbstractFile* file)
{
    short heroId;
    file->read(&heroId, sizeof(short));
    m_hero = heroId;
    file->read(m_skills, sizeof(m_skills));
}

bool t_start_secondary_skill_bonus::usesBitmapIcon() const
{
    return false;
}

const char* t_start_secondary_skill_bonus::getIconResourceName() const
{
    return "SSkilBon.def";
}

int t_start_secondary_skill_bonus::getIconIndex() const
{
    return m_skill * 3 + m_level - 1;
}

std::string t_start_secondary_skill_bonus::getText() const
{
    return format_string(GameText->GetText(GENERAL_TEXT_CAMPAIGN_START_WITH_SKILL_FORMAT),
                         gSecondarySkillLevels[m_level - 1],
                         akSSkillTraits[m_skill].m_name);
}

// A skill the hero does not have yet goes through GiveSS, which also
// takes the free slot; an already-known one is written in place. Either
// way a hero who is already better keeps what he has.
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

void t_start_secondary_skill_bonus::read(TAbstractFile* file)
{
    m_hero = readValue<short>(file);
    m_skill = readValue<unsigned char>(file);
    m_level = readValue<unsigned char>(file);
}

bool t_start_resource_bonus::usesBitmapIcon() const
{
    return false;
}

const char* t_start_resource_bonus::getIconResourceName() const
{
    return "BoRes.def";
}

int t_start_resource_bonus::getIconIndex() const
{
    if (m_resource < 0)
        return (m_resource != kWoodAndOre) + 7;
    return m_resource;
}

// The mixed rows take their own general-text lines; the seven plain ones
// take the shared resource-name table, and anything else leaves the name
// null for format_string to print as an empty %s.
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
        name = GameText->GetText(GENERAL_TEXT_CAMPAIGN_WOOD_AND_ORE);
        break;
    case kRareResources:
        name = GameText->GetText(GENERAL_TEXT_CAMPAIGN_RARE_RESOURCES);
        break;
    case const_no_resource:
        break;
    }
    return format_string(GameText->GetText(GENERAL_TEXT_CAMPAIGN_START_WITH_QUANTITY_FORMAT), m_amount, name);
}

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

void t_start_resource_bonus::read(TAbstractFile* file)
{
    m_resource = readValue<char>(file);
    m_amount = readValue<int>(file);
}

// --- the scenario's starting-options chooser (see customcampaign.h) ---

t_scenario_start_options::~t_scenario_start_options()
{
}

// Slot 5, inherited by the bonus list and the starting-hero option (the
// crossover option overrides it). The answer is the campaign's running
// crossover slot as soon as the scenario carries anything to carry over - a
// crossover artifact, a hero placeholder, or a positive status for this
// option's own player - and -1 otherwise.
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
// crossover option overrides it): every scenario this one lists as a
// prerequisite must already be completed, and then one of the option's own
// choices must answer slot 5 with the value asked about. An option with no
// choices at all is asked with -1.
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
int t_scenario_start_options::getStartingHeroId(int which) const
{
    return -1;
}

// The bonus list's own destructor: every element is deleted through
// t_start_bonus's virtual destructor, then the vector's own teardown.
t_bonus_options::~t_bonus_options()
{
    for (unsigned int i = 0; i < m_bonuses.size(); ++i)
        delete m_bonuses[i];
}

int t_bonus_options::getCount() const
{
    return m_bonuses.size();
}

int t_bonus_options::getPlayer(int which) const
{
    return m_player;
}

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

void t_bonus_options::apply(void* scenario)
{
    std::vector<t_start_bonus*>& bonuses = m_bonuses;
    unsigned int chosen = gpGame->sCampaign.briefing_choice;
    if (chosen < bonuses.size())
        bonuses[chosen]->apply(m_player);
}

// The town every building bonus is bound to is the map header's own main
// town type for this option's player.
void t_bonus_options::setTown(CMapHeaderData* header)
{
    for (unsigned int i = 0; i < m_bonuses.size(); ++i)
        m_bonuses[i]->setTown(header->PlayerSlotAttributes[m_player].m_mainTownType);
}

int t_bonus_options::getIconIndex(int which) const
{
    return m_bonuses[which]->getIconIndex();
}

bool t_bonus_options::usesBitmapIcon(int which) const
{
    return m_bonuses[which]->usesBitmapIcon();
}

const char* t_bonus_options::getIconResourceName(void* activeCampaign,
                                                     int which) const
{
    return m_bonuses[which]->getIconResourceName();
}

std::string t_bonus_options::getText(void* campaignHeader,
                                               int which) const
{
    return m_bonuses[which]->getText();
}

// --- the crossover-hero starting option
int t_crossover_options::getCount() const
{
    return m_choices.size();
}

inline int t_crossover_options::getCrossoverSlot(
    SCampaign& campaign, int which) const
{
    return campaign.m_mapScores[m_choices[which].m_scenario].m_index;
}

hero* t_crossover_options::getFirstCrossoverHero(
    SCampaign* campaign, int which) const
{
    std::vector<hero>& pool = campaign->getCrossoverHeroes(
        getCrossoverSlot(*campaign, which));
    return pool.size() != 0 ? &pool[0] : NULL;
}

const char* t_crossover_options::getIconResourceName(void* activeCampaign,
                                                          int which) const
{
    hero* first = getFirstCrossoverHero(static_cast<SCampaign*>(activeCampaign), which);
    if (first == NULL)
        return "hpl000kn.pcx";
    return akHeroTraits[first->portrait].m_large_portrait_name;
}

// The help text names the MAP the heroes come from, which is not the choice's own scenario
// but the last completed scenario sharing its crossover slot; the map name itself is only
// available after re-opening the campaign file and inflating that scenario's header.
std::string t_crossover_options::getText(void* campaignHeader,
                                                   int which) const
{
    TCampaignBrief::CampaignHeaderStruct* campaign =
        static_cast<TCampaignBrief::CampaignHeaderStruct*>(campaignHeader);
    SCampaign& currentCampaign = gpGame->sCampaign;
    int slot = getCrossoverSlot(currentCampaign, which);
    int source = currentCampaign.findLatestCrossoverScenario(slot);

    NewSMapHeader mapHeader;
    campaign->loadScenario(source, &mapHeader);
    const char* mapName = mapHeader.Name.c_str();
    return format_string(
        GameText->GetText(GENERAL_TEXT_CAMPAIGN_START_WITH_MAP_HEROES_FORMAT),
        mapName);
}

// The player position the pool is handed to. Slot 12 asks with -1 when the
// option carries no choices at all, which reads the first slot instead.
int t_crossover_options::getPlayer(int which) const
{
    if (which < 0)
        which = 0;
    return m_choices[which].m_player;
}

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

int t_crossover_options::getCrossoverPoolIndex(
    const TCampaignBrief::ScenarioStruct* scenario, int which) const
{
    return getCrossoverSlot(gpGame->sCampaign, which);
}

bool t_crossover_options::canUseCrossoverPool(
    const TCampaignBrief::ScenarioStruct* scenario, int value) const
{
    for (unsigned int choice = 0; choice < m_choices.size(); ++choice)
        if (getCrossoverPoolIndex(scenario, choice) == value)
            return true;
    return false;
}

// Slot 1 for both crossover options.
bool t_crossover_options::usesBitmapIcon(int which) const
{
    return true;
}

// --- the starting-hero option

bool t_start_hero_options::usesBitmapIcon(int which) const
{
    return true;
}

int t_start_hero_options::getCount() const
{
    return m_choices.size();
}

const char* t_start_hero_options::getIconResourceName(void* activeCampaign,
                                                     int which) const
{
    if (m_choices[which].m_hero == -1)
        return "CBONN1A3.pcx";
    return akHeroTraits[m_choices[which].m_hero].m_large_portrait_name;
}

std::string t_start_hero_options::getText(void* campaignHeader, int which) const
{
    if (m_choices[which].m_hero == -1)
        return GameText->GetText(GENERAL_TEXT_CAMPAIGN_START_WITH_RANDOM_HERO);
    return format_string(GameText->GetText(GENERAL_TEXT_CAMPAIGN_START_WITH_ITEM_FORMAT),
                         akHeroTraits[m_choices[which].m_hero].m_name);
}

int t_start_hero_options::getPlayer(int which) const
{
    return m_choices[which].m_player;
}

// The read loop is `while (count--)`; the index is never used in the body.
// The reset is the vector::clear.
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

int t_start_hero_options::getStartingHeroId(int which) const
{
    return m_choices[which].m_hero;
}

void t_start_bonus::setTown(int)
{
}

// The length word goes through the value reader, as ScenarioStruct:: read's
// map-size word does.
std::string readLengthPrefixedString(TAbstractFile* infile)
{
    unsigned int count = readLittleEndianValue<unsigned int>(infile);
    unsigned int remaining = count;
    std::string text;
    text.resize(count);
    std::string::iterator dest = text.begin();
    while (remaining > 0) {
        char chunk[512];
        if (remaining < sizeof(chunk))
            count = remaining;
        else
            count = sizeof(chunk);
        infile->read(chunk, count);
        std::copy(chunk, chunk + count, dest);
        dest += count;
        remaining -= count;
    }
    return text;
}

TCampaignBrief::ScenarioStruct::ScenarioStruct()
{
    m_prologue = NULL;
    m_epilogue = NULL;
    m_options = NULL;
    memset(m_crossoverHeroCounts, 0, sizeof(m_crossoverHeroCounts));
}

TCampaignBrief::ScenarioStruct::~ScenarioStruct()
{
    delete m_prologue;
    delete m_epilogue;
    delete m_options;
}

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

void TCampaignBrief::ScenarioStruct::initializeCrossoverHero(
    HeroPlaceholderData* placeholder, hero* sourceHero)
{
    CObject* object = placeholder->m_object;
    hero* currentHero = gpGame->GetHero(sourceHero->id);
    SCampaign* currentCampaign = &gpGame->sCampaign;
    currentHero->m_order = 0;
    currentHero->id = sourceHero->id;
    int slot;

    if (currentCampaign->iCurrentCampaign == CAMPAIGN_SLAYER
        && (currentCampaign->iCurMap == GAME_SCENARIO_0
            || currentCampaign->iCurMap == GAME_SCENARIO_1)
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
                currentHero->remove_artifact(slot);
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
                currentHero->remove_artifact(slot);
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
        if (currentCampaign->iCurrentCampaign == CAMPAIGN_BLOOD
            && currentCampaign->iCurMap == GAME_SCENARIO_3
            && sourceHero->id == eHeroMutare) {
            currentHero->portrait = eHeroMutareDrake;
            currentHero->SetPrimarySkill(
                0, currentHero->GetPrimarySkill(0)
                    + g_crossoverBonusAmount);
            currentHero->SetPrimarySkill(
                1, currentHero->GetPrimarySkill(1)
                    + g_crossoverBonusAmount);
        }
        if (currentCampaign->iCurrentCampaign == CAMPAIGN_AB
            && (currentCampaign->iCurMap == GAME_SCENARIO_6
                || currentCampaign->iCurMap == GAME_SCENARIO_7)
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
                currentHero->remove_artifact(slot);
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
                    currentHero->remove_artifact(slot);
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

// The record's own hero id picks the path - -1 asks the game for a starting
// hero of the player's alignment, anything else re-homes the carried setup
// record first - and the rest is the shared tail: the hero lands on the
// object's trigger cell, steps one west off a town entrance, and is
// registered with its player, the availability table, the hero pool map and
// the fog. That tail is written out in both.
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
// first.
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

// The scenario's chosen start option names the crossover slot, that slot's
// hero pool is copied out of the campaign, and the map's placeholders take
// from it in power-rating order: a placeholder that names a specific hero id
// takes that hero (and drops it from the local pool so it cannot be handed
// out twice), and the remaining unnamed placeholders belonging to the
// option's own player take whatever is left. Anything the loss condition
// pins to a specific cell, and the player's first hero if it still has none,
// falls back to the placeholder path in PlaceStartingHero above.

// Reverse searches use `for (i = size(); i--;)`. FindCrossoverHero keeps the
// lookup boundary; the packed loss point is declared with the function's
// container locals.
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

// One receiver and one artifact temporary span both artifact loops.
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

// The crossover slot's own artifact pool is copied out of the campaign and
// every artifact still equipped or carried by a pool hero that has NOT been
// placed on this map (its availability byte is still the tavern-pool
// sentinel) is added to it; then every artifact the scenario's crossover
// plane enables is offered to the option player's heroes in turn until one
// accepts it. The chosen start option's own Apply runs last, on every path.

// The selected hero pool is snapshotted before allocating the artifact
// vector, and the recipient player across GiveArtifact calls. The two outer
// loops reuse one index. The local artifact is built with the TArtifact
// constructor.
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

// Seeks the campaign stream to this scenario's map data and reads the
// map header out of a gzip-inflating view of it.
void TCampaignBrief::ScenarioStruct::loadMapHeader(
    std::streambuf* stream, NewSMapHeader* mapHeader, int which)
{
    stream->pubseekoff(m_offset, std::ios::beg, std::ios::in);
    TGzInflateBuf inflateBuf(stream);
    TStreamBufFile file(&inflateBuf);
    mapHeader->Read(&file, which);
}

void TCampaignBrief::ScenarioStruct::markCrossoverHeroes(bool* wanted)
{
    for (unsigned int placeholderIndex = 0;
         placeholderIndex < m_heroPlaceholders.size(); ++placeholderIndex)
        wanted[m_heroPlaceholders[placeholderIndex]] = true;
}

// The accumulated result is initialized before the empty-scenario guard,
// and the two getCount calls own distinct values.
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

bool TCampaignBrief::ScenarioStruct::usesCrossoverPool(int pool) const
{
    if (hasMap())
        return getStartOptions()->canUseCrossoverPool(this, pool);
    return false;
}

// Campaign files older than version 6 carry a 129-bit artifact plane, which
// is copied bit by bit into the 144-bit member.

// The tail is the whole reason this row waited.

// Both the reader and campaign-brief window use the implemented
// t_scenario_start_options hierarchy.

// The destination dereference is annotated on the generic body in
// bitset_iterator.h, with its 144-bit instance.

void TCampaignBrief::MapTextStruct::read(TAbstractFile* infile)
{
    m_video = readValue<unsigned char>(infile);
    m_audio = readValue<unsigned char>(infile);
    m_subtitles = readLengthPrefixedString(infile);
}

// The tag selects the new record owned by this scenario.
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
// coupled with the size result lifetime.
// 291. All three decisions fit a caller cb of at most about 615, so
void TCampaignBrief::ScenarioStruct::read(TAbstractFile* infile,
                                          int numScenarios,
                                          int campaignVersion)
{
    m_name = readLengthPrefixedString(infile);

    int size = readLittleEndianValue<int>(infile);
    m_mapDataSize = size;

    int prerequisiteBits = 0;
    infile->read(&prerequisiteBits, (numScenarios + 7) / 8);
    DECODE_LITTLE_ENDIAN_LONG(prerequisiteBits);
    for (int prereq = 0; prereq < numScenarios; ++prereq) {
        m_prerequisites.push_back((prerequisiteBits & (1 << prereq)) != 0);
    }

    m_regionColor = readValue<unsigned char>(infile);
    m_difficulty = readValue<unsigned char>(infile);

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
    // The guard reads the option through its accessor too.
    if (getStartOptions())
        getStartOptions()->read(infile);
}

void TCampaignBrief::ScenarioStruct::startScenario(
    std::streambuf* stream, int option)
{
    int position = getStartOptions()->getPlayer(option);
    gpGame->player[position].isHuman = true;
    gpGame->player[position].isLocal = true;

    THeroID playerHeroFaces[kNumPlayers];
    int i;
    for (i = 0; i < static_cast<int>(sizeof(playerHeroFaces) / sizeof(playerHeroFaces[0])); ++i)
        playerHeroFaces[i] = eHeroNone;
    playerHeroFaces[position] = THeroID(getStartOptions()->getStartingHeroId(option));
    gpGame->SetupFirstPlayer();

    stream->pubseekoff(m_offset, std::ios::beg, std::ios::in);
    TGzInflateBuf inflateBuf(stream);
    TStreamBufFile file(&inflateBuf);
    gpGame->NewMap(&file, playerHeroFaces, this, -1);
}

// Complete's constructor and destructor live before their callers in this
// TU.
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
TCampaignBrief::CampaignHeaderStruct::~CampaignHeaderStruct()
{
    clearScenarios();
}

void TCampaignBrief::CampaignHeaderStruct::clearScenarios()
{
    for (unsigned int scenarioIndex = 0;
         scenarioIndex < m_scenarios.size(); ++scenarioIndex)
        delete m_scenarios[scenarioIndex];
    m_scenarios.clear();
    freeData();
}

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

bool TCampaignBrief::CampaignHeaderStruct::loadScenario(
    int which, NewSMapHeader* mapHeader)
{
    if (!load())
        return false;
    getScenario(which)->loadMapHeader(m_stream, mapHeader, which);
    return true;
}

// It clears the caller's wanted array, then visits this header's scenarios.
void TCampaignBrief::CampaignHeaderStruct::markRequiredCampaignHeroes(
    bool* wanted) const
{
    memset(wanted, 0, kNumHeroes);
    for (unsigned int mapIndex = 0; mapIndex < m_scenarios.size(); ++mapIndex) {
        if (!gpGame->sCampaign.m_mapScores[mapIndex].m_completed)
            m_scenarios[mapIndex]->markCrossoverHeroes(wanted);
    }
}

int TCampaignBrief::CampaignHeaderStruct::getNumMaps() const
{
    int numMaps = 0;
    for (unsigned int i = 0; i < m_scenarios.size(); ++i) {
        if (m_scenarios[i]->hasMap())
            ++numMaps;
    }
    return numMaps;
}

// Complete shares clearScenarios with the exact destructor. Keeping the
// scenario-count loop here and moving one allocate/read/append operation to
// readScenario preserves the natural record boundary. The post-map helper
// leaves the exact loadMapHeader call and NewSMapHeader lifetime in this
// caller. Static and class-member ownership forms produce identical loader
// bytes.

inline void TCampaignBrief::CampaignHeaderStruct::readScenario(
    TAbstractFile* file, int numScenarios, TCampaignBrief::ScenarioStruct*& scenario)
{
    scenario = new TCampaignBrief::ScenarioStruct;
    scenario->read(file, numScenarios, m_campaignVersion);
    m_scenarios.push_back(scenario);
}

static void applyCampaignMapHeader(
    TCampaignBrief::ScenarioStruct& scenario, NewSMapHeader& mapHeader)
{
    scenario.getStartOptions()->setTown(&mapHeader);
    scenario.m_heroPlaceholders = mapHeader.m_placeholders;
    for (int slotIndex = 0; slotIndex < kNumPlayers; ++slotIndex)
        scenario.setCrossoverHeroCount(slotIndex,
            mapHeader.PlayerSlotAttributes[slotIndex].m_defaultPlaceholders);
}

// Region count of the campaign's map traits row.
static inline int getCampaignRegionCount(int regionMap)
{
    return akCampaignMapTraits[regionMap].m_numRegions;
}

// The region count and record offset go through getCampaignRegionCount and
// setOffset. An earlier shape carried four bare m_scenarios.size()
// statements with no native support.
bool TCampaignBrief::CampaignHeaderStruct::load()
{
    if (m_stream)
        return true;

    clearScenarios();

    int numScenarios = 0;
    ScenarioStruct* scenario;
    std::filebuf* fileBuf = new std::filebuf;
    char currentDirectory[200];
    getcwd(currentDirectory, sizeof(currentDirectory));
    chdir("maps");
    fileBuf->open(m_fileName.c_str(), std::ios::in | std::ios::binary);
    chdir("..");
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
        int version = readLittleEndianValue<int>(file);
        m_campaignVersion = version;
        if (m_campaignVersion < 4) {
            m_fileError = CAMPAIGN_FILE_VERSION_UNSUPPORTED;
            return false;
        }
        m_regionMap = readValue<unsigned char>(file);
        m_campaignName = readLengthPrefixedString(file);
        if (m_campaignName.length() == 0)
            m_campaignName = GameText->GetText(GENERAL_TEXT_UNNAMED);
        m_campaignDesc = readLengthPrefixedString(file);
        m_variableDifficulty = readValue<signed char>(file) != 0;
        if (m_campaignVersion < 5)
            m_campaignMusic = 0x25;
        else
            m_campaignMusic = readValue<signed char>(file);
        numScenarios = getCampaignRegionCount(m_regionMap);
        for (int newValue = 0; newValue < numScenarios; ++newValue)
            readScenario(file, numScenarios, scenario);
    }

    int mapOffset = m_stream->pubseekoff(0, std::ios::cur, std::ios::in);
    NewSMapHeader mapHeader;
    for (int scenario2 = 0; scenario2 < numScenarios; ++scenario2) {
        scenario = m_scenarios[scenario2];
        scenario->setOffset(mapOffset);
        if (scenario->hasMap()) {
            mapOffset += scenario->getMapDataSize();
            scenario->loadMapHeader(m_stream, &mapHeader, scenario2);
            applyCampaignMapHeader(*scenario, mapHeader);
        }
    }
    return true;
}

void TCampaignBrief::CampaignHeaderStruct::startMusic()
{
    gpSoundManager->StartMP3(g_campaignMusicTraits[m_campaignMusic].m_name, 0, true);
}

bool TCampaignBrief::ScenarioStruct::prerequisitesMet() const
{
    for (unsigned int i = 0; i < m_prerequisites.size(); ++i)
        if (m_prerequisites[i]
            && !gpGame->sCampaign.m_mapScores[i].m_completed)
            return false;
    return true;
}

// A scenario without map data is marked unavailable and already
// completed; otherwise every prerequisite scenario must be completed in
// the running campaign's score table.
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

void TCampaignBrief::ScenarioStruct::playText(bool epilogue)
{
    MapTextStruct* text = epilogue ? m_epilogue : m_prologue;
    if (text)
        text->play();
}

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

    if (gpGame->sCampaign.iCurrentCampaign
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
    if (!SmackManager::g_playingSmack.m_smack2) {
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

            if (!speechStarted && (mp3Started || m_audio == -1)
                && speech) {
                gpSoundManager->MemorySample(speech);
                speechStarted = true;
            } else if (mp3Started) {
                if (speech && !speechDone) {
                    speechDone = gpSoundManager->getSampleInfo(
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
            if (!videoDone && !SmackManager::g_playingSmack.m_smack) {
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

void TCampaignBrief::CampaignHeaderStruct::playScenarioText(int which, bool epilogue)
{
    gpSoundManager->StopAllSamples(1);
    m_scenarios[which]->playText(epilogue);
}

void TCampaignBrief::CampaignHeaderStruct::startScenario(
    int which, int option)
{
    m_scenarios[which]->startScenario(m_stream, option);
}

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

void CampaignScenarioInfo::write(TAbstractFile* outfile) const
{
    writeValue<char>(outfile, m_completed);
    writeValue<int>(outfile, m_days);
    writeValue<int>(outfile, m_score);
    writeValue<char>(outfile, m_completeOrder);
    writeValue<char>(outfile, m_index);
}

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

bool SCampaign::CampaignComplete()
{
    for (unsigned int i = 0; i < m_mapScores.size(); ++i) {
        if (!m_mapScores[i].m_completed)
            return false;
    }
    return true;
}

// The score counter starts at its loop. The entry's current-map score
// lookup is the getCurrentScenario operation. One signed index serves the
// score, excluded-hero, player-hero and town loops. Every guarded statement
// is braced.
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
// The header is queried throughout this path; constness follows that use.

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

int SCampaign::findLatestCrossoverScenario(int slot)
{
    unsigned int score;
    int source = -1;
    for (score = 0; score < m_mapScores.size(); ++score) {
        MapScore& info = m_mapScores[score];
        if (info.m_completed && info.m_index == slot
            && (source < 0
                || info.m_completeOrder >= m_mapScores[source].m_completeOrder))
            source = score;
    }
    return source;
}

void SCampaign::playScenarioPrologue(TCampaignBrief::CampaignHeaderStruct* header)
{
    int map = iCurMap;
    header->playScenarioText(map, false);
}

void SCampaign::playScenarioEpilogue(TCampaignBrief::CampaignHeaderStruct* header)
{
    int map = iCurMap;
    header->playScenarioText(map, true);
    if (iCurrentCampaign == CAMPAIGN_NEUTRAL1 && m_mapScores[0].m_completed
        && m_mapScores[1].m_completed && !m_mapScores[2].m_completed) {
        header->playScenarioText(2, false);
    }
}

// Complete campaign deserialization. The modern arm mirrors save(): one
// pool count resizes both carry-over vectors. Pool references preserve
// addresses evaluated before reads and constructor calls; the legacy
// hero-count bound is re-read each turn. The score vector is accessed
// through its campaign owner, without a cached outer reference. Both
// leading clear() wrappers must remain.

// Artifact fields sign-extend two-byte reads into the shared TArtifact type.
// The legacy secret flag is reset after assigning the campaign filename.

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

// The assigned-list reader is an ordinary private campaign member; only load
// calls it, and its list belongs to that receiver. They preserve the scalar
// read order and widths.
inline void SCampaign::readAssignedHeroes(TAbstractFile* infile, int count)
{
    assigned_carryover.resize(count);
    for (int assignedIndex = 0; assignedIndex < count; ++assignedIndex) {
        assigned_carryover[assignedIndex] = readValue<short>(infile);
    }
}

void SCampaign::load(TAbstractFile* infile, int saveVersion)
{
    int i;
    int pool;
    int inner;
    m_mapScores.clear();
    carryover_pool.clear();

    if (saveVersion < 28) {
        LegacyCampaignSave saved;
        infile->read(&saved, sizeof(saved));

        iCurMap = saved.m_currentMap;
        bIsCheater = saved.m_isCheater;
        iCurrentCampaign = saved.m_currentCampaign;
        NumMapRegions = -1;
        briefing_choice = saved.m_briefingChoice;
        m_crossoverArrayIndex = 0;
        CampaignFilename = saved.m_campaignFilename;
        bSecretActive = false;

        memset(bCampaignCompleted, 0, sizeof(bCampaignCompleted));
        memcpy(bCampaignCompleted, saved.m_campaignCompleted, CAMPAIGN_AB);

        m_mapScores.resize(saved.m_numScenarios);
        for (i = 0; i < saved.m_numScenarios; ++i) {
            CampaignScenarioInfo& scenario = m_mapScores[i];
            scenario.m_days = saved.m_scenarioDays[iCurrentCampaign][i];
            scenario.m_index = g_legacyCampaignScenarioIndices[iCurrentCampaign][i];
            scenario.m_score = saved.m_scenarioScores[iCurrentCampaign][i];
            scenario.m_completed =
                saved.m_scenarioCompleted[iCurrentCampaign][i];
        }

        carryover_pool.resize(2);
        carryover_artifact.resize(2);

        for (pool = 0; pool < 2; ++pool) {
            std::vector<hero>& heroPool = getCrossoverHeroes(pool);
            heroPool.resize(saved.m_carryOverHeroCounts[pool]);

            for (inner = 0;
                 inner < saved.m_carryOverHeroCounts[pool]; ++inner) {
                const LegacyCampaignHero& oldHero =
                    saved.m_carryOverHeroes[pool][inner];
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
    for (i = 0; i < count; ++i) {
        CampaignScenarioInfo& scenario = m_mapScores[i];
        scenario.read(infile);
    }

    count = readValue<unsigned char>(infile);
    carryover_pool.resize(count);
    carryover_artifact.resize(count);

    for (pool = 0; pool < count; ++pool) {
        std::vector<hero>& heroPool = getCrossoverHeroes(pool);
        int heroCount = readValue<unsigned char>(infile);
        heroPool.resize(heroCount);
        for (inner = 0; inner < heroCount; ++inner)
            heroPool[inner].load(infile, saveVersion);

        std::vector<type_artifact>& artifactPool = getCrossoverArtifacts(pool);
        int artifactCount =
            static_cast<unsigned short>(readValue<short>(infile));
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

// Complete campaign serialization. Counts are re-read across their back
// edges. Hero counts are bytes; artifact counts/fields and assigned values
// use two bytes. The outer hero/artifact vectors share a 16-byte element
// stride.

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

// SCampaign::Load's Dinkumware helper cluster.

// The single-element arms of the same two overload groups (vector<hero> and
// vector<type_artifact>).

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

int SCampaign::get_total_time() const
{
    int totalTime = 0;

    for (unsigned int i = 0; i < m_mapScores.size(); ++i) {
        if (m_mapScores[i].m_completed)
            totalTime += m_mapScores[i].m_days;
    }

    return totalTime;
}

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

// The map hero placeholders' own sort, instantiated by
// ScenarioStruct::PlaceCrossoverHeroes.

// The adjacent hero fill: hero::operator= once per element.

// CatchableType's copyFunction selects this overload, not the string ctor.

// The two starting-options records' own vector helpers.

// --- the <fstream> facet block ---------------------------------------------

// The destructor and the conversion setup, matched against the object's own
// free COMDATs:

// std::copy over hero*, the forward twin of copy_backward.

// std::copy over vector<hero> values (SCampaign::selectCampaign and
// SCampaign::operator=).

// bitset<129>::reference::operator=, called by ScenarioStruct::read and
// game::LoadMap.

// The facet's installation and teardown: _Addfac copies the locale, adds
// the codecvt and hands the locale back; _Tidyfac's _Save parks the facet
// under a `_Lockit` and registers _Tidy with atexit.
