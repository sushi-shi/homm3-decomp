// Campaign files: the header, the scenario records and the scenarios' maps
// (docs/formats/campaigns.md), a map file of its own that becomes a scenario
// or is written back, and the file of a campaign's texts.
#include "CampaignEditor/common.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <sstream>

#include "gzinflatebuf.h"
#include "herospec.h"
#include "secondaryskill.h"
#include "spell_type.h"
#include "Editor/FormattedStdString.h"
#include "Editor/GameResource.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/RawStream.h"
#include "Editor/RawStreamWriteValue.h"
#include "CampaignEditor/CampaignFile.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/Town.h"
#include "Platform/File.h"

namespace {
// One gzip member of a file, or plain bytes. A damaged header or map can ask
// for more than the member holds. TGzInflateBuf then never returns if other
// bytes follow, and the original editor stopped responding. Here the member
// has an end.
class TGzMemberBuf : public TGzInflateBuf {
public:
    explicit TGzMemberBuf(streambuf* pSrcBuf) : TGzInflateBuf(pSrcBuf) {}

protected:
    virtual i32 underflow()
    {
        return m_isGzip && !m_inflating ? traits_type::eof() : TGzInflateBuf::underflow();
    }
};

class TFileContent {
public:
    explicit TFileContent(const string& data) : m_data(data) {}

    auto_ptr<streambuf> createInflateBuf() const;

    const char* getData() const { return m_data.data(); }
    i32 getSize() const { return m_data.size(); }

private:
    string m_data;
};

class TStrGzInflateBufBase {
public:
    explicit TStrGzInflateBufBase(const string& data) : m_strBuf(data, ios::in) {}

protected:
    stringbuf m_strBuf;
};

class TStrGzInflateBuf : private TStrGzInflateBufBase, public TGzMemberBuf {
public:
    explicit TStrGzInflateBuf(const string& data)
        : TStrGzInflateBufBase(data), TGzMemberBuf(&m_strBuf) {}
};

// A scenario map as a campaign file carries it: the deflated map file, and
// the header read out of it.
class TGzDeflatedScenarioMap : public TFileContent, public TCampaignScenarioMap {
public:
    TGzDeflatedScenarioMap(const string& fileName, const string& data, i32 campaignVersion, bool bAnyVersion);
};

class TScenarioStartingBonusWriter : private TScenarioStartingBonus::TVisitor {
public:
    void write(const TScenarioStartingBonus& bonus, TRawOStream& oStream, i32 version);

    virtual void visit(const TScenarioBonusSpell& bonus);
    virtual void visit(const TScenarioBonusCreature& bonus);
    virtual void visit(const TScenarioBonusBuilding& bonus);
    virtual void visit(const TScenarioBonusArtifact& bonus);
    virtual void visit(const TScenarioBonusSpellScroll& bonus);
    virtual void visit(const TScenarioBonusPrimarySkill& bonus);
    virtual void visit(const TScenarioBonusSecondarySkill& bonus);
    virtual void visit(const TScenarioBonusResource& bonus);

private:
    TRawOStream* m_pOStream;
    i32 m_version;
};

class TScenarioStartingOptionsWriter : private TScenarioStartingOptions::TVisitor {
public:
    void write(const TScenarioStartingOptions* pOptions, TRawOStream& oStream, i32 version);

    virtual void visit(const TScenarioOptionsBonus& options);
    virtual void visit(const TScenarioOptionsCrossoverScenario& options);
    virtual void visit(const TScenarioOptionsStartingHero& options);

private:
    TRawOStream* m_pOStream;
    i32 m_version;
};

// A scenario as a campaign file stores it: the map file name and the
// length of its deflated data, then what the campaign says about the
// scenario. Records are read before the maps that follow them in the file.
//
// string  map file name (empty: no map)
//     long    size of the deflated map
//     bytes   prerequisites, one bit per region
//     byte    region color
//     byte    difficulty
// string  region text
//     byte    has prologue, then the prologue
//     byte    has epilogue, then the epilogue
struct TScenarioRecord {
    explicit TScenarioRecord(i32 numScenarios)
        : m_mapSize(0), m_prerequisites(numScenarios, false), m_regionColor(0),
          m_difficulty(TScenario::eDifficultyNormal) {}
    // The vector of records copies them as it grows. Copying an auto_ptr
    // member would empty the source.
    TScenarioRecord(const TScenarioRecord& other);

    void read(TRawIStream& iStream, i32 version);
    void write(TRawOStream& oStream, i32 version) const;

    string m_mapFileName;
    u32 m_mapSize;
    vector<bool> m_prerequisites;
    i32 m_regionColor;
    i32 m_difficulty;
    string m_regionDesc;
    auto_ptr<TScenarioPrologue> m_pPrologue;
    auto_ptr<TScenarioPrologue> m_pEpilogue;
    TScenarioCrossover m_crossover;
    auto_ptr<TScenarioStartingOptions> m_pStartingOptions;
};

// Indexed by TCampaignVersion.
const i32 kFileVersions[] = {
    CAMPAIGN_FORMAT_ROE, CAMPAIGN_FORMAT_AB, CAMPAIGN_FORMAT_SOD
};

enum {
    kNumFileVersions = sizeof(kFileVersions) / sizeof(kFileVersions[0]),
    kCurrentFileVersion = CAMPAIGN_FORMAT_SOD
};

string readFile(const string& pathName)
{
    FILE* pFile = platform::openFile(pathName.c_str(), "rb");
    if (pFile == NULL)
        throw TFileFailure(pathName, errno);
    string data;
    char buffer[4096];
    size_t count;
    while ((count = fread(buffer, 1, sizeof(buffer), pFile)) > 0)
        data.append(buffer, count);
    bool bRead = ferror(pFile) == 0;
    i32 error = errno;
    fclose(pFile);
    if (!bRead)
        throw TFileFailure(pathName, error);
    return data;
}

void writeFile(const string& pathName, const string& data)
{
    FILE* pFile = platform::openFile(pathName.c_str(), "wb");
    if (pFile == NULL)
        throw TFileFailure(pathName, errno);
    bool bWritten = fwrite(data.data(), 1, data.size(), pFile) == data.size();
    bWritten = fclose(pFile) == 0 && bWritten;
    if (!bWritten)
        throw TFileFailure(pathName, errno);
}

void replaceAll(string& text, const char* pOld, const char* pNew)
{
    const string oldText(pOld);
    const string newText(pNew);
    for (string::size_type at = 0; (at = text.find(oldText, at)) != string::npos; at += newText.size())
        text.replace(at, oldText.size(), newText);
}

TGzDeflatedScenarioMap::TGzDeflatedScenarioMap(const string& fileName, const string& data, i32 campaignVersion,
                                               bool bAnyVersion)
    : TFileContent(data),
      TCampaignScenarioMap(fileName, createInflateBuf().get(), campaignVersion, bAnyVersion)
{
}

auto_ptr<streambuf> TFileContent::createInflateBuf() const
{
    auto_ptr<streambuf> pBuf(new TStrGzInflateBuf(m_data));
    if (pBuf.get() == NULL)
        throw TAllocationFailure();
    return pBuf;
}

void TScenarioStartingBonusWriter::write(const TScenarioStartingBonus& bonus,
                                         TRawOStream& oStream, i32 version)
{
    m_pOStream = &oStream;
    m_version = version;
    bonus.accept(*this);
}

void TScenarioStartingBonusWriter::visit(const TScenarioBonusSpell& bonus)
{
    writeValue<ubyte>(*m_pOStream, eBonusSpell);
    writeValue<i16>(*m_pOStream, bonus.getHero());
    writeValue<ubyte>(*m_pOStream, bonus.getSpell());
}

void TScenarioStartingBonusWriter::visit(const TScenarioBonusCreature& bonus)
{
    writeValue<ubyte>(*m_pOStream, eBonusCreature);
    writeValue<i16>(*m_pOStream, bonus.getHero());
    writeValue<i16>(*m_pOStream, bonus.getStack().getCreatureType());
    writeValue<i16>(*m_pOStream, bonus.getStack().getQuantity());
}

void TScenarioStartingBonusWriter::visit(const TScenarioBonusBuilding& bonus)
{
    writeValue<ubyte>(*m_pOStream, eBonusBuilding);
    writeValue<ubyte>(*m_pOStream, bonus.getBuilding());
}

void TScenarioStartingBonusWriter::visit(const TScenarioBonusArtifact& bonus)
{
    writeValue<ubyte>(*m_pOStream, eBonusArtifact);
    writeValue<i16>(*m_pOStream, bonus.getHero());
    writeValue<i16>(*m_pOStream, bonus.getArtifact());
}

void TScenarioStartingBonusWriter::visit(const TScenarioBonusSpellScroll& bonus)
{
    writeValue<ubyte>(*m_pOStream, eBonusSpellScroll);
    writeValue<i16>(*m_pOStream, bonus.getHero());
    writeValue<ubyte>(*m_pOStream, bonus.getSpell());
}

void TScenarioStartingBonusWriter::visit(const TScenarioBonusPrimarySkill& bonus)
{
    writeValue<ubyte>(*m_pOStream, eBonusPrimarySkill);
    writeValue<i16>(*m_pOStream, bonus.getHero());
    for (u32 i = 0; i < kNumPrimarySkills; i++)
        writeValue<ubyte>(*m_pOStream, bonus.getSkills()[i]);
}

void TScenarioStartingBonusWriter::visit(const TScenarioBonusSecondarySkill& bonus)
{
    writeValue<ubyte>(*m_pOStream, eBonusSecondarySkill);
    writeValue<i16>(*m_pOStream, bonus.getHero());
    writeValue<ubyte>(*m_pOStream, bonus.getSkill());
    writeValue<ubyte>(*m_pOStream, bonus.getLevel());
}

void TScenarioStartingBonusWriter::visit(const TScenarioBonusResource& bonus)
{
    writeValue<ubyte>(*m_pOStream, eBonusResource);
    writeValue<ubyte>(*m_pOStream, bonus.getResource());
    writeValue<i32>(*m_pOStream, bonus.getAmount());
}

TScenarioStartingBonusWriter bonusWriter;

// A number out of a file that has a row in one of the editor's tables. The
// original did not check it, and read beyond the table later.
i32 checkIndex(i32 index, i32 numRows)
{
    if (index < 0 || index >= numRows)
        throw TCampaignDocLoadFailure();
    return index;
}

i32 checkHero(i32 hero)
{
    return hero == kMostPowerfulHero || hero == kGeneratedHero ? hero : checkIndex(hero, kNumHeroes);
}

// Read one bonus: its type byte, then the type's fields. Files before
// version 3 store the artifact in one byte.
//
//     spell            type  short hero  byte spell
//     creature         type  short hero  short creature  short count
//     building         type  byte building
//     artifact         type  short hero  short artifact
//     spell scroll     type  short hero  byte spell
//     primary skill    type  short hero  four skill bytes
//     secondary skill  type  short hero  byte skill  byte level
//     resource         type  byte resource  long amount
auto_ptr<TScenarioStartingBonus> readStartingBonus(TRawIStream& iStream, i32 version)
{
    i32 type = readValue<i8>(iStream);
    auto_ptr<TScenarioStartingBonus> pBonus;
    switch (type) {
    case eBonusSpell: {
        i32 hero = checkHero(readValue<i16>(iStream));
        i32 spell = checkIndex(readValue<i8>(iStream), kNumSpells);
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusSpell(hero, spell));
        break;
    }
    case eBonusCreature: {
        i32 hero = checkHero(readValue<i16>(iStream));
        i32 creature = checkIndex(readValue<i16>(iStream), kNumCreatureAndSiegeWeaponTypes);
        i32 count = readValue<i16>(iStream);
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusCreature(hero, TCreatureStack(TCreatureType(creature), count)));
        break;
    }
    case eBonusBuilding: {
        i32 building = checkIndex(readValue<i8>(iStream), kNumBuildings);
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusBuilding(building));
        break;
    }
    case eBonusArtifact: {
        i32 hero = checkHero(readValue<i16>(iStream));
        i32 artifact = version >= CAMPAIGN_FORMAT_ROE
            ? static_cast<i32>(readValue<i16>(iStream))
            : static_cast<i32>(readValue<i8>(iStream));
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusArtifact(hero, checkIndex(artifact, kNumArtifacts)));
        break;
    }
    case eBonusSpellScroll: {
        i32 hero = checkHero(readValue<i16>(iStream));
        i32 spell = checkIndex(readValue<i8>(iStream), kNumSpells);
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusSpellScroll(hero, spell));
        break;
    }
    case eBonusPrimarySkill: {
        i32 hero = checkHero(readValue<i16>(iStream));
        TArray<u32, kNumPrimarySkills> skills;
        for (i32 i = 0; i < kNumPrimarySkills; i++)
            skills[i] = readValue<i8>(iStream);
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusPrimarySkill(hero, skills));
        break;
    }
    case eBonusSecondarySkill: {
        i32 hero = checkHero(readValue<i16>(iStream));
        i32 skill = checkIndex(readValue<i8>(iStream), kNumSecSkills);
        i32 level = eMasteryBasic + checkIndex(readValue<i8>(iStream) - eMasteryBasic, kNumMasteries);
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusSecondarySkill(hero, skill, level));
        break;
    }
    default: {
        i32 resource = readValue<i8>(iStream);
        if (resource != kWoodAndOre && resource != kRareResources)
            checkIndex(resource, kNumGameResourceTypes);
        i32 amount = readValue<i32>(iStream);
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusResource(resource, amount));
        break;
    }
    }
    if (pBonus.get() == NULL)
        throw TAllocationFailure();
    return pBonus;
}

void TScenarioStartingOptionsWriter::write(const TScenarioStartingOptions* pOptions, TRawOStream& oStream,
                                           i32 version)
{
    if (pOptions != NULL) {
        m_pOStream = &oStream;
        m_version = version;
        pOptions->accept(*this);
    } else {
        writeValue<ubyte>(oStream, eOptionsNone);
    }
}

// An option set: its type byte, the player (bonus options only), a count
// byte and the entries. A crossover choice is the player byte and the
// scenario byte, a starting hero choice the player byte and a short hero.
void TScenarioStartingOptionsWriter::visit(const TScenarioOptionsBonus& options)
{
    writeValue<ubyte>(*m_pOStream, eOptionsBonus);
    writeValue<ubyte>(*m_pOStream, options.getPlayer());
    u32 numBonuses = options.getBonuses().size();
    writeValue<ubyte>(*m_pOStream, numBonuses);
    for (u32 i = 0; i < options.getBonuses().size(); i++)
        bonusWriter.write(*options.getBonuses()[i], *m_pOStream, m_version);
}

void TScenarioStartingOptionsWriter::visit(const TScenarioOptionsCrossoverScenario& options)
{
    writeValue<ubyte>(*m_pOStream, eOptionsCrossoverScenario);
    u32 numChoices = options.getChoices().size();
    writeValue<ubyte>(*m_pOStream, numChoices);
    for (u32 i = 0; i < options.getChoices().size(); i++) {
        const TScenarioOptionsCrossoverScenario::TChoice& choice = options.getChoices()[i];
        writeValue<ubyte>(*m_pOStream, choice.getPlayer());
        writeValue<ubyte>(*m_pOStream, choice.getScenario());
    }
}

void TScenarioStartingOptionsWriter::visit(const TScenarioOptionsStartingHero& options)
{
    writeValue<ubyte>(*m_pOStream, eOptionsStartingHero);
    u32 numChoices = options.getChoices().size();
    writeValue<ubyte>(*m_pOStream, numChoices);
    for (u32 i = 0; i < options.getChoices().size(); i++) {
        const TScenarioOptionsStartingHero::TChoice& choice = options.getChoices()[i];
        writeValue<ubyte>(*m_pOStream, choice.getPlayer());
        writeValue<i16>(*m_pOStream, choice.getHero());
    }
}

TScenarioStartingOptionsWriter optionsWriter;

// One crossover choice as a campaign file stores it: the player byte, then
// the scenario byte.
inline TScenarioOptionsCrossoverScenario::TChoice readCrossoverChoice(TRawIStream& stream, i32 numScenarios)
{
    i32 player = checkIndex(readValue<i8>(stream), kNumPlayers);
    return TScenarioOptionsCrossoverScenario::TChoice(checkIndex(readValue<i8>(stream), numScenarios), player);
}

// Read a scenario's starting options, or none.
auto_ptr<TScenarioStartingOptions> readStartingOptions(TRawIStream& iStream, i32 version, i32 numScenarios)
{
    i32 type = readValue<i8>(iStream);
    auto_ptr<TScenarioStartingOptions> pOptions;
    if (type != eOptionsNone) {
        switch (type) {
        case eOptionsBonus: {
            i32 player = checkIndex(readValue<i8>(iStream), kNumPlayers);
            u32 numBonuses = readValue<i8>(iStream);
            vector<TStartingBonusPtr> bonuses;
            bonuses.reserve(numBonuses);
            for (u32 i = 0; i < numBonuses; i++)
                bonuses.push_back(readStartingBonus(iStream, version));
            pOptions = auto_ptr<TScenarioStartingOptions>(new TScenarioOptionsBonus(player, bonuses));
            break;
        }
        case eOptionsCrossoverScenario: {
            u32 numChoices = readValue<i8>(iStream);
            vector<TScenarioOptionsCrossoverScenario::TChoice> choices;
            choices.reserve(numChoices);
            for (u32 i = 0; i < numChoices; i++) {
                choices.push_back(readCrossoverChoice(iStream, numScenarios));
            }
            pOptions = auto_ptr<TScenarioStartingOptions>(new TScenarioOptionsCrossoverScenario(choices));
            break;
        }
        default: {
            u32 numChoices = readValue<i8>(iStream);
            vector<TScenarioOptionsStartingHero::TChoice> choices;
            choices.reserve(numChoices);
            for (u32 i = 0; i < numChoices; i++) {
                i32 player = checkIndex(readValue<i8>(iStream), kNumPlayers);
                i32 hero = readValue<i16>(iStream);
                if (hero != TScenarioOptionsStartingHero::kRandomHero)
                    checkIndex(hero, kNumHeroes);
                choices.push_back(TScenarioOptionsStartingHero::TChoice(hero, player));
            }
            pOptions = auto_ptr<TScenarioStartingOptions>(new TScenarioOptionsStartingHero(choices));
            break;
        }
        }
        if (pOptions.get() == NULL)
            throw TAllocationFailure();
    }
    return pOptions;
}

TScenarioRecord::TScenarioRecord(const TScenarioRecord& other)
    : m_mapFileName(other.m_mapFileName), m_mapSize(other.m_mapSize),
      m_prerequisites(other.m_prerequisites), m_regionColor(other.m_regionColor),
      m_difficulty(other.m_difficulty), m_regionDesc(other.m_regionDesc),
      m_crossover(other.m_crossover)
{
    if (other.m_pPrologue.get() != NULL)
        m_pPrologue = auto_ptr<TScenarioPrologue>(new TScenarioPrologue(*other.m_pPrologue));
    if (other.m_pEpilogue.get() != NULL)
        m_pEpilogue = auto_ptr<TScenarioPrologue>(new TScenarioPrologue(*other.m_pEpilogue));
    if (other.m_pStartingOptions.get() != NULL)
        m_pStartingOptions = other.m_pStartingOptions->clone();
}

// Files before version 2 hold only the map and the prerequisites, and a
// record without a map keeps no prerequisites.
void TScenarioRecord::read(TRawIStream& iStream, i32 version)
{
    iStream >> m_mapFileName;
    m_mapSize = readValue<i32>(iStream);
    vector<u8> prerequisiteBytes((m_prerequisites.size() + 7) / 8, 0);
    readToIter(iStream, prerequisiteBytes.begin(), prerequisiteBytes.end());
    if (m_mapFileName.length() != 0) {
        for (u32 i = 0; i < m_prerequisites.size(); i++)
            m_prerequisites[i] = (prerequisiteBytes[i / 8] & (1 << (i % 8))) != 0;
    } else {
        fill(m_prerequisites.begin(), m_prerequisites.end(), false);
    }
    if (version >= CAMPAIGN_FORMAT_SCENARIO_OPTIONS) {
        m_regionColor = checkIndex(readValue<i8>(iStream), kNumPlayers);
        m_difficulty = readValue<i8>(iStream);
        iStream >> m_regionDesc;
        bool hasPrologue = readValue<i8>(iStream) != 0;
        if (hasPrologue) {
            m_pPrologue = auto_ptr<TScenarioPrologue>(new TScenarioPrologue);
            if (m_pPrologue.get() == NULL)
                throw TAllocationFailure();
            iStream >> *m_pPrologue;
        }
        bool hasEpilogue = readValue<i8>(iStream) != 0;
        if (hasEpilogue) {
            m_pEpilogue = auto_ptr<TScenarioPrologue>(new TScenarioPrologue);
            if (m_pEpilogue.get() == NULL)
                throw TAllocationFailure();
            iStream >> *m_pEpilogue;
        }
        m_crossover.read(iStream, version);
        m_pStartingOptions = readStartingOptions(iStream, version, m_prerequisites.size());
    } else {
        m_regionColor = 0;
        m_difficulty = TScenario::eDifficultyNormal;
        m_regionDesc = string();
        m_pPrologue = auto_ptr<TScenarioPrologue>();
        m_pEpilogue = auto_ptr<TScenarioPrologue>();
        m_crossover = TScenarioCrossover();
        m_pStartingOptions = auto_ptr<TScenarioStartingOptions>();
    }
}

void TScenarioRecord::write(TRawOStream& oStream, i32 version) const
{
    oStream << m_mapFileName;
    writeValue<i32>(oStream, m_mapSize);
    vector<u8> prerequisiteBytes((m_prerequisites.size() + 7) / 8, 0);
    if (m_mapFileName.length() != 0) {
        for (u32 i = 0; i < m_prerequisites.size(); i++) {
            if (m_prerequisites[i])
                prerequisiteBytes[i / 8] |= 1 << (i % 8);
        }
    }
    writeFromIter(oStream, prerequisiteBytes.begin(), prerequisiteBytes.end());
    writeValue<ubyte>(oStream, m_regionColor);
    writeValue<ubyte>(oStream, m_difficulty);
    oStream << m_regionDesc;
    if (m_pPrologue.get() != NULL) {
        oStream << true;
        oStream << *m_pPrologue;
    } else {
        oStream << false;
    }
    if (m_pEpilogue.get() != NULL) {
        oStream << true;
        oStream << *m_pEpilogue;
    } else {
        oStream << false;
    }
    m_crossover.write(oStream, version);
    optionsWriter.write(m_pStartingOptions.get(), oStream, version);
}
}

TFileFailure::TFileFailure(const string& pathName, i32 error) : TRuntimeError(pathName + ": " + strerror(error))
{
}

TCampaignDocLoadFailure::TCampaignDocLoadFailure() : TRuntimeError(kInvalidCampaignFileStr)
{
}

TCampaignDocLoadFailure::TCampaignDocLoadFailure(const string& mapFailureText)
    : TRuntimeError(kInvalidCampaignFileStr), _m_mapFailureText(mapFailureText)
{
}

TCampaignDocInvalidFileVersion::TCampaignDocInvalidFileVersion(i32 fileVersion, i32 currentVersion)
    : TCampaignDocLoadFailure(TFormattedStdString(kInvalidCampaignVersionFmtStr, fileVersion, currentVersion), ""),
      _m_fileVersion(fileVersion), _m_currentVersion(currentVersion)
{
}

// Write a campaign file: a deflated header and the scenario records, then
// each scenario's map file as it was read, already deflated.
//
//     +-- deflated --------------------------------+
//     | int     file version (3, 5 or 6)           |
//     | byte    campaign map                       |
//     | string  name                               |
//     | string  description                        |
//     | byte    difficulty choice                  |
//     | byte    music                (version 5 on)|
//     | scenario record, one per region            |
//     +--------------------------------------------+
//     map file of the first scenario with a map
//     map file of the next one, and so on
//
// Retail bug: the music byte is written for every version, but loadCampaign
// reads it only from version 5 on. Opening a Restoration of Erathia
// campaign (file version 3) and saving it therefore writes a file whose
// first scenario record the editor reads one byte early, so the campaign
// does not load back as it was saved (TScenarioCrossover::write adds a
// byte per record).
void saveCampaign(const TCampaign& campaign, i32 version, streambuf* pStreamBuf)
{
    u32 scenario;
    {
        TGzDeflateBuf deflateBuf(pStreamBuf);
        TRawOStream oStream(&deflateBuf);
        writeValue<i32>(oStream, kFileVersions[version]);
        writeValue<ubyte>(oStream, campaign.getType());
        oStream << campaign.getName() << campaign.getDescription();
        writeValue<ubyte>(oStream, campaign.getBDifficultyChoice());
        writeValue<ubyte>(oStream, campaign.getMusic());
        for (scenario = 0; scenario < getNumRegions(campaign.getMapTraits()); scenario++) {
            TScenarioRecord record(getNumRegions(campaign.getMapTraits()));
            const TScenario& rScenario = campaign.getScenario(scenario);
            const TCampaignScenarioMap* pMap = rScenario.getMap();
            record.m_regionColor = rScenario.getRegionColor();
            if (pMap != NULL) {
                record.m_mapFileName = pMap->m_fileName;
                record.m_mapSize = static_cast<const TGzDeflatedScenarioMap*>(pMap)->getSize();
                for (u32 other = 0; other < getNumRegions(campaign.getMapTraits()); other++) {
                    if (other != scenario && campaign.getScenario(other).getMap() != NULL
                        && campaign.getBDirectPrerequisite(scenario, other))
                        record.m_prerequisites[other] = true;
                }
                record.m_difficulty = rScenario.getDifficulty();
                record.m_regionDesc = rScenario.getRegionDesc();
                if (rScenario.getPrologue() != NULL) {
                    record.m_pPrologue = auto_ptr<TScenarioPrologue>(new TScenarioPrologue(*rScenario.getPrologue()));
                    if (record.m_pPrologue.get() == NULL)
                        throw TAllocationFailure();
                }
                if (rScenario.getEpilogue() != NULL) {
                    record.m_pEpilogue = auto_ptr<TScenarioPrologue>(new TScenarioPrologue(*rScenario.getEpilogue()));
                    if (record.m_pEpilogue.get() == NULL)
                        throw TAllocationFailure();
                }
                record.m_crossover = rScenario.getCrossover();
                record.m_pStartingOptions = rScenario.getStartingOptions()->clone();
                if (record.m_pStartingOptions.get() == NULL)
                    throw TAllocationFailure();
            }
            record.write(oStream, version);
        }
    }
    for (scenario = 0; scenario < getNumRegions(campaign.getMapTraits()); scenario++) {
        const TCampaignScenarioMap* pMap = campaign.getScenario(scenario).getMap();
        if (pMap != NULL) {
            const TGzDeflatedScenarioMap* pDeflatedMap = static_cast<const TGzDeflatedScenarioMap*>(pMap);
            pStreamBuf->sputn(pDeflatedMap->getData(), pDeflatedMap->getSize());
        }
    }
}

// Read a campaign file in the layout saveCampaign writes. An unknown file
// version, a short file or a map that cannot be a scenario fails the load.
// The maps may be in any format the campaign's game reads.
//
// The original editor ended with an error message, or crashed, if the first
// ten bytes were damaged or the campaign map was none of its own. Here these
// files fail to load like the others.
pair<TCampaign, i32> loadCampaign(streambuf* pStreamBuf)
{
    auto_ptr<TCampaign> pCampaign;
    i32 campaignVersion;
    vector<TScenarioRecord> records;
    u32 scenario;
    try {
        TGzMemberBuf inflateBuf(pStreamBuf);
        TRawIStream iStream(&inflateBuf);
        i32 fileVersion;
        iStream.read(reinterpret_cast<char*>(&fileVersion), sizeof(fileVersion));
        for (campaignVersion = 0;;) {
            if (campaignVersion >= kNumFileVersions)
                throw TCampaignDocInvalidFileVersion(fileVersion, kCurrentFileVersion);
            if (fileVersion != kFileVersions[campaignVersion]) {
                ++campaignVersion;
                continue;
            }
            break;
        }
        i32 type = readValue<i8>(iStream);
        if (type < 0 || type >= kNumShadowOfDeathCampaigns)
            throw TCampaignDocLoadFailure();
        pCampaign = auto_ptr<TCampaign>(new TCampaign(type));
        if (pCampaign.get() == NULL)
            throw TAllocationFailure();
        string name;
        string description;
        iStream >> name >> description;
        bool bDifficultyChoice = readValue<i8>(iStream) != 0;
        pCampaign->setName(name);
        pCampaign->setDescription(description);
        pCampaign->setBDifficultyChoice(bDifficultyChoice);
        if (fileVersion >= CAMPAIGN_FORMAT_AB) {
            i32 music = readValue<i8>(iStream);
            pCampaign->setMusic(music);
        }
        records.reserve(pCampaign->getMapTraits().m_numRegions);
        for (scenario = 0; scenario < pCampaign->getMapTraits().m_numRegions; scenario++) {
            records.push_back(TScenarioRecord(pCampaign->getMapTraits().m_numRegions));
            records[scenario].read(iStream, fileVersion);
        }
    } catch (const TCampaignDocLoadFailure&) {
        throw;
    } catch (const exception&) {
        throw TCampaignDocLoadFailure();
    }
    try {
        for (scenario = 0; scenario < pCampaign->getMapTraits().m_numRegions; scenario++) {
            TScenarioRecord& record = records[scenario];
            if (record.m_mapFileName.empty())
                continue;
            string data(record.m_mapSize, '\0');
            if (pStreamBuf->sgetn(&data[0], record.m_mapSize) < record.m_mapSize)
                throw TCampaignDocLoadFailure();
            try {
                auto_ptr<TCampaignScenarioMap> pMap(
                    new TGzDeflatedScenarioMap(record.m_mapFileName, data, campaignVersion, true));
                if (pMap.get() == NULL)
                    throw TAllocationFailure();
                pCampaign->setScenarioMap(scenario, pMap);
            } catch (const TCampaignScenarioMap::TCreateFailure& failure) {
                throw TCampaignDocLoadFailure(getCreateFailureText(record.m_mapFileName, failure));
            }
        }
        for (scenario = 0; scenario < pCampaign->getMapTraits().m_numRegions; scenario++) {
            TScenarioRecord& record = records[scenario];
            pCampaign->modifyScenario(scenario).setRegionColor(record.m_regionColor);
            if (record.m_mapFileName.empty())
                continue;
            for (u32 other = 0; other < pCampaign->getMapTraits().m_numRegions; other++) {
                if (other != scenario && !records[other].m_mapFileName.empty() && record.m_prerequisites[other])
                    pCampaign->setBPrerequisite(scenario, other, true);
            }
            TScenario& rScenario = pCampaign->modifyScenario(scenario);
            rScenario.setDifficulty(record.m_difficulty);
            rScenario.setRegionDesc(record.m_regionDesc);
            if (record.m_pPrologue.get() != NULL)
                rScenario.setPrologue(record.m_pPrologue);
            if (record.m_pEpilogue.get() != NULL)
                rScenario.setEpilogue(record.m_pEpilogue);
            rScenario.setCrossover(record.m_crossover);
            const TScenarioOptionsCrossoverScenario* pCrossover =
                dynamic_cast<const TScenarioOptionsCrossoverScenario*>(record.m_pStartingOptions.get());
            if (pCrossover != NULL) {
                for (const TScenarioOptionsCrossoverScenario::TChoice& choice : pCrossover->getChoices()) {
                    if (records[choice.getScenario()].m_mapFileName.empty())
                        throw TCampaignDocLoadFailure();
                }
            }
            if (record.m_pStartingOptions.get() != NULL)
                pCampaign->setScenarioStartingOptions(scenario, record.m_pStartingOptions);
        }
    } catch (const TCampaignDocLoadFailure&) {
        throw;
    } catch (const exception&) {
        throw TCampaignDocLoadFailure();
    }
    return make_pair(*pCampaign, campaignVersion);
}

void saveCampaignFile(const TCampaign& campaign, i32 version, const string& pathName)
{
    stringbuf fileBuf;
    saveCampaign(campaign, version, &fileBuf);
    writeFile(pathName, fileBuf.str());
}

pair<TCampaign, i32> loadCampaignFile(const string& pathName)
{
    stringbuf fileBuf(readFile(pathName), ios::in);
    return loadCampaign(&fileBuf);
}

// The original editor ended with an error message if the deflated data was
// damaged. Here such a map is invalid like one that is too short.
auto_ptr<TCampaignScenarioMap> loadScenarioMap(const string& pathName, i32 campaignVersion)
{
    string fileName = pathName.substr(pathName.find_last_of("\\/") + 1);
    string data = readFile(pathName);
    try {
        return auto_ptr<TCampaignScenarioMap>(new TGzDeflatedScenarioMap(fileName, data, campaignVersion, false));
    } catch (const TCampaignScenarioMap::TCreateFailure&) {
        throw;
    } catch (const exception&) {
        throw TCampaignScenarioMap::TMapFileIsInvalid();
    }
}

void exportScenarioMap(const TCampaignScenarioMap* pMap, const string& pathName)
{
    const TGzDeflatedScenarioMap* pDeflatedMap = static_cast<const TGzDeflatedScenarioMap*>(pMap);
    writeFile(pathName, string(pDeflatedMap->getData(), pDeflatedMap->getSize()));
}

void exportTextFile(const TCampaign& campaign, i32 version, const string& pathName)
{
    ostringstream stream;
    campaign.exportText(stream, version);
    string text = stream.str();
    replaceAll(text, "\n", "\r\n");
    writeFile(pathName, text);
}

// Import the texts into a copy of the campaign and keep the copy only when
// the whole file reads.
void importTextFile(TCampaign* pCampaign, i32 version, const string& pathName)
{
    string text = readFile(pathName);
    replaceAll(text, "\r\n", "\n");
    istringstream stream(text);
    TCampaign campaign(*pCampaign);
    campaign.importText(stream, version);
    *pCampaign = campaign;
}

string getCreateFailureText(const string& fileName, const TCampaignScenarioMap::TCreateFailure& failure)
{
    if (dynamic_cast<const TCampaignScenarioMap::TMapFileIsInvalid*>(&failure) != NULL)
        return TFormattedStdString(kMapBadFmtStr, fileName.c_str());
    if (dynamic_cast<const TCampaignScenarioMap::TMapIsUnplayable*>(&failure) != NULL)
        return TFormattedStdString(kScenarioNoHumanPlayerFmtStr, fileName.c_str());
    const TCampaignScenarioMap::TMapFileIsIncorrectVersion& versionFailure =
        static_cast<const TCampaignScenarioMap::TMapFileIsIncorrectVersion&>(failure);
    i32 maxVersion = versionFailure.m_maxVersion;
    if (versionFailure.m_version <= maxVersion && versionFailure.m_version >= maxVersion - 1)
        return TFormattedStdString(kOlderVersionFmtStr, fileName.c_str());
    return TFormattedStdString(kMapInvalidVersionFmtStr, fileName.c_str());
}
