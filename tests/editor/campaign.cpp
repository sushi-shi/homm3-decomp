// The campaign editor without its windows, on the campaigns of an installed
// game.
//
//     homm3_editor_campaigns files|edits|formats /path/to/Heroes3 work-folder
//
//   files    every *.h3c of the two archives loads and saves to the same
//            bytes, but for the exceptions named below
//   edits    in every campaign each scenario in turn is taken out and put
//            back, each map is replaced by every other, and the texts go out
//            to a file and come back; then the campaign saves as before
//   formats  campaigns put together here byte by byte in the three versions
//            of the file, and files that are no campaign or no scenario
//
// Without a game's folder the test is skipped (exit status 77).
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <filesystem>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include <zlib.h>

#include "campaignmap.h"
#include "herodefs.h"
#include "resourcemanager.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/CampaignFile.h"
#include "CampaignEditor/CampaignVersion.h"
#include "Platform/File.h"
#include "shipped_campaigns.h"

namespace {

// --- files -----------------------------------------------------------------------

void testFiles(const std::string& dataFolder, const utf8::Text& workFolder)
{
    u32 numCampaigns = 0;
    u32 numMaps = 0;
    u32 numIdentical = 0;
    u32 numPackedIdentical = 0;
    u32 numRefused = 0;
    for (const TShippedCampaign& shipped : readShippedCampaigns(dataFolder)) {
        const std::string& name = shipped.m_name;
        ++numCampaigns;
        std::vector<TMember> members;
        check(splitMembers(shipped.m_data, members), name, "not a row of gzip members");
        numMaps += members.size() - 1;
        const TRefusedCampaign* pRefused = findRefused(name);
        try {
            const TLoadedCampaign loaded = load(shipped.m_data);
            check(pRefused == NULL, name, "opens, and the original editor refuses it");
            check(countMaps(loaded.first) == members.size() - 1, name, "another number of maps");
            const std::string saved = save(loaded.first, loaded.second);
            if (checkSame(name, shipped.m_data, saved))
                ++numIdentical;
            if (saved == shipped.m_data)
                ++numPackedIdentical;

            // The same through a file on disk.
            const auto path = workFolder + "/saved.h3c";
            saveCampaignFile(loaded.first, loaded.second, path);
            const TLoadedCampaign again = loadCampaignFile(path);
            check(save(again.first, again.second) == saved, name, "a saved file loads as another campaign");
            printf("%s: \"%s\", file version %u, %zu maps\n", name.c_str(), loaded.first.getName().c_str(),
                   numberAt(members[0].m_plain, 0), members.size() - 1);
        } catch (const TCampaignDocInvalidFileVersion& failure) {
            if (!check(pRefused != NULL, name, failure.what()))
                continue;
            ++numRefused;
            check(failure.getFileVersion() == pRefused->m_fileVersion
                      && numberAt(members[0].m_plain, 0) == static_cast<u32>(pRefused->m_fileVersion),
                  name, "refused for another version");
            check(failure.getCurrentVersion() == CAMPAIGN_FORMAT_SOD, name, "another newest version");
            printf("%s: refused, file version %d: %s\n", name.c_str(), failure.getFileVersion(),
                   failure.what());
        } catch (const TCampaignDocLoadFailure& failure) {
            check(false, name, failure.getMapFailureText().bytes() + " " + failure.what());
        }
    }
    printf("%u campaigns, %u maps: %u save as they were, %u of them also packed; %u refused\n", numCampaigns, numMaps,
           numIdentical, numPackedIdentical, numRefused);
}

// --- edits -----------------------------------------------------------------------

// Give a scenario its map again, and what the original campaign says of it
// and of the scenarios that lost something with it.
void putBack(TCampaign& campaign, const TCampaign& original, i32 scenario, std::auto_ptr<TCampaignScenarioMap> pMap)
{
    const i32 numScenarios = getNumRegions(original.getMapTraits());
    const TScenario& before = original.getScenario(scenario);
    campaign.setScenarioMap(scenario, pMap);
    TScenario& restored = campaign.modifyScenario(scenario);
    restored.setDifficulty(before.getDifficulty());
    restored.setRegionDesc(before.getRegionDesc());
    if (before.getPrologue() != NULL)
        restored.setPrologue(std::auto_ptr<TScenarioPrologue>(new TScenarioPrologue(*before.getPrologue())));
    if (before.getEpilogue() != NULL)
        restored.setEpilogue(std::auto_ptr<TScenarioPrologue>(new TScenarioPrologue(*before.getEpilogue())));
    restored.setCrossover(before.getCrossover());
    for (i32 left = 0; left < numScenarios; ++left) {
        for (i32 right = 0; right < numScenarios; ++right) {
            if (original.getBPrerequisite(left, right))
                campaign.setBPrerequisite(left, right, true);
        }
    }
    for (i32 other = 0; other < numScenarios; ++other) {
        if (original.getScenario(other).getMap() != NULL)
            campaign.setScenarioStartingOptions(other, original.getScenario(other).getStartingOptions()->clone());
    }
}

// No scenario needs the one without a map, or takes heroes from it.
bool isForgotten(const TCampaign& campaign, i32 scenario)
{
    for (i32 other = 0; other < getNumRegions(campaign.getMapTraits()); ++other) {
        if (campaign.getBPrerequisite(other, scenario) || campaign.getBPrerequisite(scenario, other))
            return false;
        const TScenarioOptionsCrossoverScenario* pOptions = dynamic_cast<const TScenarioOptionsCrossoverScenario*>(
            campaign.getScenario(other).getStartingOptions());
        if (pOptions == NULL)
            continue;
        for (const TScenarioOptionsCrossoverScenario::TChoice& choice : pOptions->getChoices()) {
            if (choice.getScenario() == scenario)
                return false;
        }
    }
    return true;
}

// The starting options of a scenario fit its map: every choice is for a
// human player, and names a hero whom the map lets that player have.
bool doOptionsFit(const TScenario& scenario)
{
    const TCampaignScenarioMap& map = *scenario.getMap();
    const TScenarioStartingOptions* pOptions = scenario.getStartingOptions();
    if (const TScenarioOptionsBonus* pBonuses = dynamic_cast<const TScenarioOptionsBonus*>(pOptions)) {
        const TCampaignScenarioMap::TPlayerInfo& player = map.getPlayer(pBonuses->getPlayer());
        for (const TStartingBonusPtr& bonus : pBonuses->getBonuses()) {
            const TScenarioHeroBonus* pHeroBonus = dynamic_cast<const TScenarioHeroBonus*>(bonus.get());
#if HOMM3_FIX_BUGS
            // The original drops the bonus for the generated hero.
            if (pHeroBonus != NULL && pHeroBonus->getHero() == kGeneratedHero && player.getBGenerateHeroAtMainTown())
                continue;
#endif
            if (pHeroBonus != NULL && pHeroBonus->getHero() != kMostPowerfulHero
                && player.getHeroes().count(pHeroBonus->getHero()) == 0)
                return false;
        }
        return player.isHumanPlayable();
    }
    if (const TScenarioOptionsCrossoverScenario* pCrossover
        = dynamic_cast<const TScenarioOptionsCrossoverScenario*>(pOptions)) {
        for (const TScenarioOptionsCrossoverScenario::TChoice& choice : pCrossover->getChoices()) {
            if (!map.getPlayer(choice.getPlayer()).isHumanPlayable())
                return false;
        }
        return true;
    }
    for (const TScenarioOptionsStartingHero::TChoice& choice :
         dynamic_cast<const TScenarioOptionsStartingHero&>(*pOptions).getChoices()) {
        const TCampaignScenarioMap::TPlayerInfo& player = map.getPlayer(choice.getPlayer());
        if (!player.isHumanPlayable() || !(player.getBGenerateHeroAtMainTown() || player.getBHasRandomHero())
            || (choice.getHero() != TScenarioOptionsStartingHero::kRandomHero && !map.getHeroes()[choice.getHero()]))
            return false;
    }
    return true;
}

// Scenarios out and in again, and maps replaced.
void testScenarios(const TOpenCampaign& open, const utf8::Text& workFolder)
{
    const std::string& name = open.m_name;
    const i32 numScenarios = getNumRegions(open.m_campaign.getMapTraits());
    std::vector<utf8::Text> paths(numScenarios);
    i32 firstMap = -1;
    for (i32 scenario = 0; scenario < numScenarios; ++scenario) {
        const TCampaignScenarioMap* pMap = open.m_campaign.getScenario(scenario).getMap();
        if (pMap == NULL)
            continue;
        if (firstMap < 0)
            firstMap = scenario;
        paths[scenario] = workFolder + "/" + pMap->m_fileName;
        exportScenarioMap(pMap, paths[scenario]);
    }
    u32 numAdded = 0;
    u32 numReplaced = 0;
    for (i32 scenario = 0; scenario < numScenarios; ++scenario) {
        const std::string where = name + " scenario " + std::to_string(scenario);
        TCampaign campaign(open.m_campaign);
        if (paths[scenario].empty()) {
            campaign.setScenarioMap(scenario, loadScenarioMap(paths[firstMap], open.m_version));
            check(countMaps(campaign) == countMaps(open.m_campaign) + 1, where, "no map more in an empty region");
            campaign.removeScenarioMap(scenario);
            checkSame(where + ", added and taken out", open.m_data, save(campaign, open.m_version));
            ++numAdded;
            continue;
        }
        campaign.removeScenarioMap(scenario);
        check(isForgotten(campaign, scenario), where, "taken out, and still wanted by another");
        const std::string without = save(campaign, open.m_version);
        const TLoadedCampaign again = load(without);
        check(countMaps(again.first) == countMaps(open.m_campaign) - 1 && save(again.first, again.second) == without,
              where, "the campaign without it does not load as it was saved");
        check(paths[scenario] == workFolder + "/" + open.m_campaign.getScenario(scenario).getMap()->m_fileName, where,
              "gone from the campaign that this one was copied from");
        putBack(campaign, open.m_campaign, scenario, loadScenarioMap(paths[scenario], open.m_version));
        checkSame(where + ", taken out and put back", open.m_data, save(campaign, open.m_version));

        for (i32 other = 0; other < numScenarios; ++other) {
            if (paths[other].empty())
                continue;
            campaign.setScenarioMap(scenario, loadScenarioMap(paths[other], open.m_version));
            check(doOptionsFit(campaign.getScenario(scenario)), where,
                  "the starting options do not fit the map of scenario " + std::to_string(other));
            putBack(campaign, open.m_campaign, scenario, loadScenarioMap(paths[scenario], open.m_version));
            ++numReplaced;
        }
        checkSame(where + ", maps replaced", open.m_data, save(campaign, open.m_version));
    }
    checkSame(name + ", after its copies were edited", open.m_data, save(open.m_campaign, open.m_version));
    printf("%s: %u scenarios out and in, %u in empty regions, %u maps replaced\n", name.c_str(),
           countMaps(open.m_campaign), numAdded, numReplaced);
}

// Read every scenario's map again, as the editor's command does. The shipped
// campaigns' starting options all fit their maps, so nothing changes.
void testRefresh(const TOpenCampaign& open, const utf8::Text& workFolder)
{
    TCampaign campaign(open.m_campaign);
    for (i32 scenario = 0; scenario < getNumRegions(campaign.getMapTraits()); ++scenario) {
        const TCampaignScenarioMap* pMap = campaign.getScenario(scenario).getMap();
        if (pMap != NULL)
            campaign.setScenarioMap(scenario, loadScenarioMap(workFolder + "/" + pMap->m_fileName, open.m_version));
    }
    checkSame(open.m_name + ", maps read again", open.m_data, save(campaign, open.m_version));
}

// Every text goes out to a file, is overwritten in the campaign, and comes
// back from the file.
void testTexts(const TOpenCampaign& open, const utf8::Text& workFolder)
{
    const auto path = workFolder + "/texts.txt";
    exportTextFile(open.m_campaign, open.m_version, path);
    TCampaign campaign(open.m_campaign);
    campaign.setName("name");
    campaign.setDescription("description");
    for (i32 scenario = 0; scenario < getNumRegions(campaign.getMapTraits()); ++scenario) {
        TScenario& rScenario = campaign.modifyScenario(scenario);
        if (rScenario.getMap() == NULL)
            continue;
        rScenario.setRegionDesc("region");
        if (const TScenarioPrologue* pPrologue = rScenario.getPrologue())
            rScenario.setPrologue(std::auto_ptr<TScenarioPrologue>(
                new TScenarioPrologue(pPrologue->getMovie(), pPrologue->getMusic(), "prologue")));
        if (const TScenarioPrologue* pEpilogue = rScenario.getEpilogue())
            rScenario.setEpilogue(std::auto_ptr<TScenarioPrologue>(
                new TScenarioPrologue(pEpilogue->getMovie(), pEpilogue->getMusic(), "epilogue")));
    }
    const std::string overwritten = save(campaign, open.m_version);
    check(overwritten != open.m_data, open.m_name, "the texts are not overwritten");

    // A file that stops too early changes nothing.
    std::filesystem::copy_file(path.bytes(), workFolder.bytes() + "/short.txt", std::filesystem::copy_options::overwrite_existing);
    std::filesystem::resize_file(workFolder.bytes() + "/short.txt", std::filesystem::file_size(path.bytes()) - 6);
    bool bFailed = false;
    try {
        importTextFile(&campaign, open.m_version, workFolder + "/short.txt");
    } catch (const TCampaign::TImportTextFailure&) {
        bFailed = true;
    }
    check(bFailed, open.m_name, "texts from a file that is cut short");
    check(save(campaign, open.m_version) == overwritten, open.m_name, "changed by an import that failed");

    importTextFile(&campaign, open.m_version, path);
    checkSame(open.m_name + ", texts out and in", open.m_data, save(campaign, open.m_version));
}

// The text file has the line ends of Windows, but either kind is read, and a
// text that is too long for its field is cut.
void testTextFile(const TOpenCampaign& open, const utf8::Text& workFolder)
{
    const auto path = workFolder + "/texts.txt";
    TCampaign campaign(open.m_campaign);
    const auto fullName = utf8::Text::fromBytes(std::string(56, 'n') + "ąЖ漢🍎");
    campaign.setName(fullName + "extra");
    campaign.setDescription(utf8::Text::fromBytes(std::string(150, 'd') + "\n" + std::string(200, 'd')));
    campaign.modifyScenario(0).setRegionDesc(utf8::Text::fromBytes(std::string(1000, 'r')));
    exportTextFile(campaign, open.m_version, path);
    std::string file = readBytes(path);
    const size_t numLines = std::count(file.begin(), file.end(), '\n');
    size_t numWindowsLines = 0;
    for (size_t at = 0; (at = file.find("\r\n", at)) != std::string::npos; at += 2)
        ++numWindowsLines;
    check(numLines > 0 && numLines == numWindowsLines, open.m_name, "a line of the text file ends otherwise");
    file.erase(std::remove(file.begin(), file.end(), '\r'), file.end());
    writeBytes(path, file);
    importTextFile(&campaign, open.m_version, path);
    check(campaign.getName() == fullName
              && campaign.getDescription().bytes() == std::string(150, 'd') + "\n" + std::string(149, 'd')
              && campaign.getScenario(0).getRegionDesc().bytes() == std::string(600, 'r'),
          open.m_name, "texts cut at another place");

    // An exported text file must be UTF-8. Refuse a broken sequence
    // before applying any changes to the campaign.
    file[file.find("🍎")] = '\xff';
    writeBytes(path, file);
    try {
        importTextFile(&campaign, open.m_version, path);
        check(false, open.m_name, "a malformed text file was accepted");
    } catch (const TCampaign::TImportTextFailure&) {
        check(campaign.getName() == fullName, open.m_name, "a failed import changed the name");
    }
}

void testEdits(const std::string& dataFolder, const utf8::Text& workFolder)
{
    for (const TOpenCampaign& open : openShippedCampaigns(dataFolder)) {
        testScenarios(open, workFolder);
        testRefresh(open, workFolder);
        testTexts(open, workFolder);
        testTextFile(open, workFolder);
    }
}

// --- formats ---------------------------------------------------------------------

std::string byte(i32 value)
{
    return std::string(1, static_cast<char>(value));
}

std::string word(i32 value)
{
    return byte(value) + byte(value >> 8);
}

std::string number(i32 value)
{
    return word(value) + word(value >> 16);
}

std::string text(const std::string& value)
{
    return number(value.size()) + value;
}

// A set of bits of so many bytes, with two of the bits.
std::string bits(i32 numBytes, i32 first, i32 second)
{
    std::string set(numBytes, '\0');
    set[first / 8] |= 1 << first % 8;
    set[second / 8] |= 1 << second % 8;
    return set;
}

std::string gzip(const std::string& plain)
{
    z_stream stream;
    memset(&stream, 0, sizeof(stream));
    deflateInit2(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY);
    std::string packed(plain.size() + plain.size() / 1000 + 100, '\0');
    stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(plain.data()));
    stream.avail_in = plain.size();
    stream.next_out = reinterpret_cast<Bytef*>(&packed[0]);
    stream.avail_out = packed.size();
    deflate(&stream, Z_FINISH);
    packed.resize(stream.total_out);
    deflateEnd(&stream);
    const u32 crc = crc32(crc32(0, NULL, 0), reinterpret_cast<const Bytef*>(plain.data()), plain.size());
    return std::string("\x1f\x8b\x08\0\0\0\0\0\0\x0b", 10) + packed + number(crc) + number(plain.size());
}

// What differs between the versions of the header.
struct TLayout {
    i32 m_fileVersion;
    bool m_bMusic;
    i32 m_numCreatureBytes;
    i32 m_numArtifactBytes;
};

const i32 kMusic = 7;
const i32 kLastRoECreature = 137;
const i32 kLastRoEArtifact = 126;

// A campaign on the map of Long Live the King (region map 5, four regions):
//
//     region 0   a map; every kind of bonus; a prologue
//     region 1   empty, blue
//     region 2   a map; needs 0; heroes from it; an epilogue
//     region 3   a map; needs 2, so 0 too; one of two heroes to start with
std::string makeCampaign(const TLayout& layout, const std::string& mapFileName, const std::string& mapData)
{
    const std::string mapRecord = text(mapFileName) + number(mapData.size());
    const std::string retained = byte(0x15)
        + bits(layout.m_numCreatureBytes, 0, kLastRoECreature) + bits(layout.m_numArtifactBytes, 7, kLastRoEArtifact);
    std::string header = number(layout.m_fileVersion) + byte(5) + text("Three maps") + text("Line one\nline two")
        + byte(1) + (layout.m_bMusic ? byte(kMusic) : "");
    header += mapRecord + byte(0) + byte(3) + byte(4) + text("Region") + byte(1) + byte(100) + byte(48) + text("Before\nit")
        + byte(0) + retained + byte(eOptionsBonus) + byte(0) + byte(8)
        + byte(eBonusSpell) + word(kMostPowerfulHero) + byte(69)
        + byte(eBonusCreature) + word(12) + word(144) + word(9999)
        + byte(eBonusBuilding) + byte(40)
        + byte(eBonusArtifact) + word(155) + word(140)
        + byte(eBonusSpellScroll) + word(kGeneratedHero) + byte(0)
        + byte(eBonusPrimarySkill) + word(kMostPowerfulHero) + byte(1) + byte(0) + byte(99) + byte(4)
        + byte(eBonusSecondarySkill) + word(kMostPowerfulHero) + byte(27) + byte(3)
        + byte(eBonusResource) + byte(kWoodAndOre) + number(999999);
    header += text("") + number(0) + byte(0) + byte(1) + byte(TScenario::eDifficultyNormal) + text("") + byte(0) + byte(0)
        + byte(0x0f) + std::string(layout.m_numCreatureBytes + layout.m_numArtifactBytes, '\0') + byte(eOptionsNone);
    header += mapRecord + byte(1) + byte(7) + byte(0) + text("") + byte(0) + byte(1) + byte(0) + byte(0) + text("")
        + retained + byte(eOptionsCrossoverScenario) + byte(1) + byte(0) + byte(0);
    header += mapRecord + byte(4) + byte(0) + byte(2) + text("Last") + byte(0) + byte(0) + retained
        + byte(eOptionsStartingHero) + byte(2) + byte(0) + word(TScenarioOptionsStartingHero::kRandomHero)
        + byte(0) + word(155);
    return gzip(header) + mapData + mapData + mapData;
}

// What the editor says when it loads the bytes as a campaign, "" if nothing.
utf8::Text getLoadError(const std::string& data)
{
    try {
        load(data);
        return "";
    } catch (const TCampaignDocLoadFailure& failure) {
        return failure.getMapFailureText() + utf8::View::parse(failure.what());
    }
}

// What the editor says of a map file that is to become a scenario.
utf8::Text getMapError(const utf8::Text& path, i32 version)
{
    try {
        loadScenarioMap(path, version);
        return "";
    } catch (const TCampaignScenarioMap::TCreateFailure& failure) {
        return getCreateFailureText("Name.h3m", failure);
    }
}

utf8::Text fill(utf8::View format, utf8::View value)
{
    char buffer[1024];
    snprintf(buffer, sizeof(buffer), format.c_str(), value.c_str());
    return utf8::Text::fromBytes(buffer);
}

// The three versions, from bytes written down here.
void testVersions(const std::string& mapFileName, const std::string& mapData, const utf8::Text& workFolder)
{
    const TLayout armageddonsBlade = { CAMPAIGN_FORMAT_AB, true, 19, 17 };
    const TLayout shadowOfDeath = { CAMPAIGN_FORMAT_SOD, true, 19, 18 };
    const TLayout restorationOfErathia = { CAMPAIGN_FORMAT_ROE, false, 18, 17 };
    for (const TLayout& layout : { armageddonsBlade, shadowOfDeath }) {
        const std::string name = "campaign of version " + std::to_string(layout.m_fileVersion);
        const std::string data = makeCampaign(layout, mapFileName, mapData);
        const TLoadedCampaign loaded = load(data);
        check(loaded.second == (layout.m_fileVersion == CAMPAIGN_FORMAT_AB ? eCampaignVersionArmageddonsBlade
                                                                          : eCampaignVersionShadowOfDeath),
              name, "for another game");
        checkSame(name, data, save(loaded.first, loaded.second));
        testScenarios({ name, data, loaded.first, loaded.second }, workFolder);
        testTexts({ name, data, loaded.first, loaded.second }, workFolder);
    }

    const std::string name = "campaign of version 3";
    const std::string data = makeCampaign(restorationOfErathia, mapFileName, mapData);
    const TLoadedCampaign loaded = load(data);
    const TCampaign& campaign = loaded.first;
    check(loaded.second == eCampaignVersionRestorationOfErathia, name, "for another game");
    check(campaign.getName() == "Three maps" && campaign.getDescription() == "Line one\nline two"
              && campaign.getBDifficultyChoice() && countMaps(campaign) == 3,
          name, "another header");
    check(campaign.getMusic() == CAMPAIGN_MUSIC_DEFAULT_CUE, name, "not the music of a new campaign");
    check(campaign.getBPrerequisite(3, 0) && !campaign.getBDirectPrerequisite(3, 0)
              && campaign.getBDirectPrerequisite(3, 2) && campaign.getBDirectPrerequisite(2, 0),
          name, "other prerequisites");
    const TScenario& first = campaign.getScenario(0);
    check(first.getRegionColor() == 3 && first.getDifficulty() == TScenario::eDifficultyImpossible
              && first.getRegionDesc() == "Region" && *first.getPrologue() == TScenarioPrologue(100, 48, "Before\nit")
              && first.getEpilogue() == NULL,
          name, "another first scenario");
    const TScenarioCrossover& crossover = first.getCrossover();
    check(crossover.getCreatures().count() == 2 && crossover.getCreatures()[kLastRoECreature]
              && crossover.getArtifacts().count() == 2 && crossover.getArtifacts()[kLastRoEArtifact]
              && !crossover.getBRetained(TScenarioCrossover::eRetainPrimarySkills)
              && crossover.getBRetained(TScenarioCrossover::eRetainArtifacts),
          name, "other things cross over");

    // The original editor's own exception: it saves a version 3 file with the
    // music byte and the longer set of creatures of version 5, and does not
    // open what it wrote (docs/bugs.md).
    const TLayout asWritten = { CAMPAIGN_FORMAT_ROE, true, 19, 17 };
    std::string expected = makeCampaign(asWritten, mapFileName, mapData);
    const std::string saved = save(campaign, loaded.second);
    std::vector<TMember> members;
    splitMembers(expected, members);
    std::string header = members[0].m_plain;
    header[header.find("line two") + 9] = CAMPAIGN_MUSIC_DEFAULT_CUE;
    expected.replace(0, members[0].m_packed.size(), gzip(header));
    checkSame(name + " as the editor writes it", expected, saved);
    check(getLoadError(saved) == kInvalidCampaignFileStr, name, "opens after the original editor's faulty save");
}

// A new map keeps the starting options that fit it.
void testLostOptions(const std::string& mapFileName, const std::string& mapData, const utf8::Text& mapPath)
{
    const TLayout layout = { CAMPAIGN_FORMAT_SOD, true, 19, 18 };
    const TLoadedCampaign loaded = load(makeCampaign(layout, mapFileName, mapData));
    TCampaign campaign(loaded.first);
    const std::string name = "a map read again";
    check(campaign.getScenario(0).getMap()->getPlayer(0).getBGenerateHeroAtMainTown(), name,
          "the first player has no hero at the main town");
    campaign.setScenarioMap(0, loadScenarioMap(mapPath, loaded.second));
    const TScenarioOptionsBonus& options
        = dynamic_cast<const TScenarioOptionsBonus&>(*campaign.getScenario(0).getStartingOptions());
    // Hero 12 and hero 155 are not in the map, so their bonuses go. The
    // generated hero is, and the original editor drops this bonus all the
    // same (docs/bugs.md), unless the build fixes that.
    std::string kinds;
    for (const TStartingBonusPtr& bonus : options.getBonuses()) {
        const TScenarioHeroBonus* pHeroBonus = dynamic_cast<const TScenarioHeroBonus*>(bonus.get());
        kinds += pHeroBonus == NULL ? "-" : pHeroBonus->getHero() == kMostPowerfulHero ? "strongest" : "other";
        kinds += " ";
    }
    const std::string expected
        = HOMM3_FIX_BUGS ? "strongest - other strongest strongest - " : "strongest - strongest strongest - ";
    check(kinds == expected, name, "keeps other bonuses: " + kinds);
}

// Files that are not campaigns, or not scenarios.
void testDamage(const std::string& mapFileName, const std::string& mapData, const utf8::Text& mapPath,
                const utf8::Text& workFolder)
{
    const TLayout layout = { CAMPAIGN_FORMAT_SOD, true, 19, 18 };
    const std::string campaign = makeCampaign(layout, mapFileName, mapData);
    for (size_t size = 0; size < campaign.size(); size += size < 2000 ? 1 : 101)
        check(getLoadError(campaign.substr(0, size)) == kInvalidCampaignFileStr, "a campaign cut short",
              "opens with " + std::to_string(size) + " bytes");

    std::vector<TMember> members;
    splitMembers(campaign, members);
    const std::string& header = members[0].m_plain;
    const std::string maps = campaign.substr(members[0].m_packed.size());
    for (i32 version : { 0, 1, 2, 4, 7, 10 }) {
        char expected[1024];
        snprintf(expected, sizeof(expected), kInvalidCampaignVersionFmtStr.c_str(), version, CAMPAIGN_FORMAT_SOD);
        check(getLoadError(number(version) + header.substr(4)) == utf8::View::parse(expected), "file version " + std::to_string(version),
              "another message");
    }
    check(getLoadError(header + maps) == "", "a header that is not packed", "does not open");
    for (i32 regionMap : { static_cast<i32>(kNumShadowOfDeathCampaigns), 127, 0, -1 })
        check(getLoadError(header.substr(0, 4) + byte(regionMap) + header.substr(5) + maps) == kInvalidCampaignFileStr,
              "region map " + std::to_string(regionMap), "opens");

    // Numbers that have no row in the editor's tables, and a choice of the
    // heroes of a scenario without a map.
    const struct {
        const char* m_name;
        std::string m_good;
        std::string m_bad;
    } wrongNumbers[] = {
        { "secondary skill", byte(27) + byte(3) + byte(eBonusResource), byte(28) + byte(3) + byte(eBonusResource) },
        { "mastery", byte(27) + byte(3) + byte(eBonusResource), byte(27) + byte(4) + byte(eBonusResource) },
        { "resource", byte(kWoodAndOre) + number(999999), byte(7) + number(999999) },
        { "creature", word(144) + word(9999), word(kNumCreatureAndSiegeWeaponTypes) + word(9999) },
        { "scenario", byte(eOptionsCrossoverScenario) + byte(1) + byte(0) + byte(0),
          byte(eOptionsCrossoverScenario) + byte(1) + byte(0) + byte(1) },
        { "player", byte(eOptionsCrossoverScenario) + byte(1) + byte(0) + byte(0),
          byte(eOptionsCrossoverScenario) + byte(1) + byte(8) + byte(0) },
        { "hero", byte(0) + word(155), byte(0) + word(156) },
        { "region color", byte(1) + byte(7) + byte(0) + text(""), byte(1) + byte(8) + byte(0) + text("") },
    };
    for (const auto& wrong : wrongNumbers) {
        const size_t place = header.find(wrong.m_good);
        const std::string data = header.substr(0, place) + wrong.m_bad + header.substr(place + wrong.m_good.size()) + maps;
        check(place != std::string::npos && getLoadError(data) == kInvalidCampaignFileStr,
              std::string("a ") + wrong.m_name + " that is none", "opens");
    }

    // The map: its version is in bytes 0 to 3, and byte 4 says that somebody
    // can play it.
    std::vector<TMember> mapMembers;
    splitMembers(mapData, mapMembers);
    const std::string& plain = mapMembers[0].m_plain;
    const auto path = workFolder + "/map.h3m";
    check(getMapError(mapPath, eCampaignVersionShadowOfDeath) == "", mapFileName, "is no scenario");
    writeBytes(path, plain);
    check(getMapError(path, eCampaignVersionShadowOfDeath) == "", mapFileName, "is no scenario when it is not packed");
    const auto invalid = fill(kMapBadFmtStr, "Name.h3m");
    for (const std::string& data : { std::string(), plain.substr(0, 40), mapData.substr(0, 6), mapData.substr(0, 40),
                                     mapData.substr(0, 10) + std::string(100, '\xff') }) {
        writeBytes(path, data);
        check(getMapError(path, eCampaignVersionShadowOfDeath) == invalid, "a damaged map of "
              + std::to_string(data.size()) + " bytes", "another message");
    }
    writeBytes(path, plain.substr(0, 4) + byte(0) + plain.substr(5));
    check(getMapError(path, eCampaignVersionShadowOfDeath) == fill(kScenarioNoHumanPlayerFmtStr, "Name.h3m"),
          "a map nobody can play", "another message");
    const auto newer = fill(kMapInvalidVersionFmtStr, "Name.h3m");
    const auto older = fill(kOlderVersionFmtStr, "Name.h3m");
    writeBytes(path, number(29) + plain.substr(4));
    check(getMapError(path, eCampaignVersionShadowOfDeath) == newer, "a map of version 29", "another message");
    writeBytes(path, number(27) + plain.substr(4));
    check(getMapError(path, eCampaignVersionShadowOfDeath) == older, "a map of version 27", "another message");
    check(getMapError(path, eCampaignVersionArmageddonsBlade) == newer, "a map of version 27 for Armageddon's Blade",
          "another message");
    bool bMissing = false;
    try {
        loadScenarioMap(workFolder + "/none.h3m", eCampaignVersionShadowOfDeath);
    } catch (const TFileFailure&) {
        bMissing = true;
    }
    check(bMissing, "a map that is not there", "does not fail");

    // The game's translations of a map's texts, one more member at the end,
    // are not the editor's. It opens the campaign and saves it without them.
    const TLoadedCampaign translated = load(campaign + gzip("texts"));
    checkSame("a campaign with translations", campaign, save(translated.first, translated.second));

    // The editor names the map that keeps a campaign from opening.
    const std::string unplayable = gzip(plain.substr(0, 4) + byte(0) + plain.substr(5));
    check(getLoadError(makeCampaign(layout, "Name.h3m", unplayable))
              == fill(kScenarioNoHumanPlayerFmtStr, "Name.h3m") + kInvalidCampaignFileStr,
          "a campaign with a map nobody can play", "another message");
}

void testFormats(const std::string& dataFolder, const utf8::Text& workFolder)
{
    // A small map of Restoration of Erathia, which all three may hold.
    const std::string mapFileName = "Judgement Day.h3m";
    const auto mapPath = utf8::Text::fromBytes(dataFolder + "../Maps/" + mapFileName);
    if (!check(std::filesystem::exists(mapPath.bytes()), mapPath.bytes(), "is not there"))
        return;
    const std::string mapData = readBytes(mapPath);
    testVersions(mapFileName, mapData, workFolder);
    testLostOptions(mapFileName, mapData, mapPath);
    testDamage(mapFileName, mapData, mapPath, workFolder);
}

}

i32 main(i32 argc, char** argv)
{
    if (argc != 4) {
        fprintf(stderr, "usage: homm3_editor_campaigns files|edits|formats /path/to/Heroes3 work-folder\n");
        return 2;
    }
    if (!argv[2][0]) {
        printf("skipped: name an installed game (HOMM3_DATA) to read its campaigns\n");
        return 77;
    }

    // The installation folder holds Data; accept that folder itself too.
    std::string dataFolder = argv[2];
    char resolved[4096];
    if (platform::resolvePath((dataFolder + "/Data").c_str(), resolved, sizeof(resolved)))
        dataFolder = resolved;
    dataFolder += '/';
    const auto workFolder = utf8::Text::fromBytes(argv[3]);
    std::filesystem::remove_all(workFolder.bytes());
    std::filesystem::create_directories(workFolder.bytes());

    ResourceManager::SetPath(utf8::Text::fromBytes(dataFolder));
    ResourceManager::SetPixelFormat(0xf800, 0x07e0, 0x001f);
    if (!ResourceManager::Open(false, true, NULL)) {
        fprintf(stderr, "%s: the archives do not open\n", dataFolder.c_str());
        return 1;
    }
    SText::initialize();
    InitializeCampaignMapTraitsTable();
    InitializeHeroTraitsTable();

    const std::string kind = argv[1];
    if (kind == "files")
        testFiles(dataFolder, workFolder);
    else if (kind == "edits")
        testEdits(dataFolder, workFolder);
    else if (kind == "formats")
        testFormats(dataFolder, workFolder);
    else
        check(false, kind, "no such test");

    ResourceManager::Close();
    printf("%d checks, %d failed\n", g_checked, g_failed);
    return g_failed != 0 ? 1 : 0;
}
