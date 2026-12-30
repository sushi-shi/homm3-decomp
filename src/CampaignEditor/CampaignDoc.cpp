// The campaign document: loading and saving campaign files, refreshing and
// exporting the scenarios' maps, and exporting and importing the campaign's
// texts.
#include "CampaignEditor/stdafx.h"
#include "CampaignEditor/common.h"

#include <iostream>
#include <strstream>

#include "gzinflatebuf.h"
#include "Editor/FormattedString.h"
#include "Editor/MFCFileBuf.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/RawStream.h"
#include "Editor/RawStreamWriteValue.h"
#include "CampaignEditor/CampaignDoc.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/NewCampaignDlg.h"

namespace {
class TFileContent {
public:
    TFileContent(i32 size, auto_ptr<char> pData);
    virtual ~TFileContent();

    auto_ptr<streambuf> createInflateBuf() const;

    const char* getData() const { return m_pData.get(); }
    i32 getSize() const { return m_size; }

private:
    i32 m_size;
    // Retail bug: the map data is allocated with new[] (loadCampaign,
    // TCampaignDoc::loadScenarioMap), and auto_ptr frees it with delete.
    auto_ptr<char> m_pData;
};

class TStrGzInflateBufBase {
public:
    TStrGzInflateBufBase(const char* pData, i32 size) : m_strBuf(pData, size) {}
    virtual ~TStrGzInflateBufBase() {}

protected:
    strstreambuf m_strBuf;
};

class TStrGzInflateBuf : private TStrGzInflateBufBase, public TGzInflateBuf {
public:
    TStrGzInflateBuf(const char* pData, i32 size)
        : TStrGzInflateBufBase(pData, size), TGzInflateBuf(&m_strBuf) {}
};

// A scenario map as a campaign file carries it: the deflated map file, and
// the header read out of it.
class TGzDeflatedScenarioMap : public TFileContent, public TCampaignScenarioMap {
public:
    TGzDeflatedScenarioMap(const string& fileName, i32 size, auto_ptr<char> pData, i32 campaignVersion,
                           bool bAnyVersion);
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
    // The vector of records fills itself with copies. Copying an auto_ptr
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

// A CString's buffer for a callee to fill, released when it goes out of scope.
class TStringBuffer {
public:
    TStringBuffer(CString& string, i32 minBufLength)
        : m_pString(&string), m_pBuffer(string.GetBuffer(minBufLength)) {}

    ~TStringBuffer() { m_pString->ReleaseBuffer(); }

    operator LPTSTR() const { return m_pBuffer; }

private:
    CString* m_pString;
    LPTSTR m_pBuffer;
};

// Asks for the text file a campaign is exported to or imported from, named
// after the document. kTextFileFilterStr is the filter's description, a line
// break and the extension (".txt").
bool promptTextFileName(LPCTSTR title, BOOL bOpenFileDialog, DWORD flags, CString& fileName)
{
    CString filter;
    CString defaultExt;
    CString filterText(kTextFileFilterStr);
    i32 separator = filterText.ReverseFind('\n');
    defaultExt = filterText.Right(filterText.GetLength() - separator - 2);
    filter = filterText.Left(separator);
    filter += "|*";
    filter += filterText.Right(filterText.GetLength() - separator - 1);
    filter += "|";
    TFormattedString allFilter(AFX_IDS_ALLFILTER);
    filter += allFilter;
    filter += "|*.*||";
    CFileDialog dlg(bOpenFileDialog, defaultExt, NULL, flags, filter, NULL);
    CString name(title);
    i32 dot = name.ReverseFind('.');
    if (dot != -1 && name.GetLength() - dot <= 4)
        name.Delete(dot + 1, name.GetLength() - dot - 1);
    else
        name += '.';
    name += defaultExt;
    fileName = name;
    TStringBuffer buffer(fileName, _MAX_PATH);
    dlg.m_ofn.lpstrFile = buffer;
    return dlg.DoModal() == IDOK;
}

TFileContent::TFileContent(i32 size, auto_ptr<char> pData)
    : m_size(size), m_pData(pData)
{
}

inline TFileContent::~TFileContent()
{
}

TGzDeflatedScenarioMap::TGzDeflatedScenarioMap(const string& fileName, i32 size, auto_ptr<char> pData,
                                               i32 campaignVersion, bool bAnyVersion)
    : TFileContent(size, pData),
      TCampaignScenarioMap(fileName, createInflateBuf().get(), campaignVersion, bAnyVersion)
{
}

auto_ptr<streambuf> TFileContent::createInflateBuf() const
{
    auto_ptr<streambuf> pBuf(new TStrGzInflateBuf(getData(), getSize()));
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
        i32 hero = readValue<i16>(iStream);
        i32 spell = readValue<i8>(iStream);
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusSpell(hero, spell));
        break;
    }
    case eBonusCreature: {
        i32 hero = readValue<i16>(iStream);
        i32 creature = readValue<i16>(iStream);
        i32 count = readValue<i16>(iStream);
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusCreature(hero, TCreatureStack(TCreatureType(creature), count)));
        break;
    }
    case eBonusBuilding: {
        i32 building = readValue<i8>(iStream);
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusBuilding(building));
        break;
    }
    case eBonusArtifact: {
        i32 hero = readValue<i16>(iStream);
        i32 artifact = version >= CAMPAIGN_FORMAT_ROE
            ? static_cast<i32>(readValue<i16>(iStream))
            : static_cast<i32>(readValue<i8>(iStream));
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusArtifact(hero, artifact));
        break;
    }
    case eBonusSpellScroll: {
        i32 hero = readValue<i16>(iStream);
        i32 spell = readValue<i8>(iStream);
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusSpellScroll(hero, spell));
        break;
    }
    case eBonusPrimarySkill: {
        i32 hero = readValue<i16>(iStream);
        TArray<u32, kNumPrimarySkills> skills;
        for (i32 i = 0; i < kNumPrimarySkills; i++)
            skills[i] = readValue<i8>(iStream);
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusPrimarySkill(hero, skills));
        break;
    }
    case eBonusSecondarySkill: {
        i32 hero = readValue<i16>(iStream);
        i32 skill = readValue<i8>(iStream);
        i32 level = readValue<i8>(iStream);
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusSecondarySkill(hero, skill, level));
        break;
    }
    default: {
        i32 resource = readValue<i8>(iStream);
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
inline TScenarioOptionsCrossoverScenario::TChoice readCrossoverChoice(TRawIStream& stream)
{
    i32 player = readValue<i8>(stream);
    return TScenarioOptionsCrossoverScenario::TChoice(readValue<i8>(stream), player);
}

// Read a scenario's starting options, or none.
auto_ptr<TScenarioStartingOptions> readStartingOptions(TRawIStream& iStream, i32 version)
{
    i32 type = readValue<i8>(iStream);
    auto_ptr<TScenarioStartingOptions> pOptions;
    if (type != eOptionsNone) {
        switch (type) {
        case eOptionsBonus: {
            i32 player = readValue<i8>(iStream);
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
                choices.push_back(readCrossoverChoice(iStream));
            }
            pOptions = auto_ptr<TScenarioStartingOptions>(new TScenarioOptionsCrossoverScenario(choices));
            break;
        }
        default: {
            u32 numChoices = readValue<i8>(iStream);
            vector<TScenarioOptionsStartingHero::TChoice> choices;
            choices.reserve(numChoices);
            for (u32 i = 0; i < numChoices; i++) {
                i32 player = readValue<i8>(iStream);
                choices.push_back(TScenarioOptionsStartingHero::TChoice(readValue<i16>(iStream), player));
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
        m_regionColor = readValue<i8>(iStream);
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
        m_pStartingOptions = readStartingOptions(iStream, version);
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

void reportCreateFailure(const string& fileName, const TCampaignScenarioMap::TCreateFailure& failure, CWnd* pWnd)
{
    CString prompt;
    if (dynamic_cast<const TCampaignScenarioMap::TMapFileIsInvalid*>(&failure) != NULL) {
        prompt.Format(kMapBadFmtStr, fileName.c_str());
    } else if (dynamic_cast<const TCampaignScenarioMap::TMapIsUnplayable*>(&failure) != NULL) {
        prompt.Format(kScenarioNoHumanPlayerFmtStr, fileName.c_str());
    } else {
        const TCampaignScenarioMap::TMapFileIsIncorrectVersion& versionFailure =
            static_cast<const TCampaignScenarioMap::TMapFileIsIncorrectVersion&>(failure);
        i32 maxVersion = versionFailure.m_maxVersion;
        if (versionFailure.m_version <= maxVersion
            && versionFailure.m_version >= maxVersion - 1)
            prompt.Format(kOlderVersionFmtStr, fileName.c_str());
        else
            prompt.Format(kMapInvalidVersionFmtStr, fileName.c_str());
    }
    if (pWnd != NULL)
        pWnd->MessageBox(prompt);
    else
        AfxMessageBox(prompt);
}
}

// A new campaign is made for this campaign map unless the new campaign
// dialog chose another.
enum { kDefaultNewCampaignType = 1 };

IMPLEMENT_DYNAMIC(TCampaignDocLoadFailure, CException)

IMPLEMENT_DYNAMIC(TCampaignDocInvalidFileVersion, TCampaignDocLoadFailure)

namespace {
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
void saveCampaign(const TCampaign& campaign, i32 version, CFile* pFile)
{
    u32 scenario;
    {
        TMFCFileBuf fileBuf(pFile);
        TGzDeflateBuf deflateBuf(&fileBuf);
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
            pFile->Write(pDeflatedMap->getData(), pDeflatedMap->getSize());
        }
    }
}

// Read a campaign file in the layout saveCampaign writes. An unknown file
// version, a short file or a map that cannot be a scenario fails the load.
// The maps may be in any format the campaign's game reads.
pair<auto_ptr<TCampaign>, i32> loadCampaign(CFile* pFile)
{
    auto_ptr<TCampaign> pCampaign;
    i32 campaignVersion;
    vector<TScenarioRecord> records;
    u32 scenario;
    {
        TMFCFileBuf fileBuf(pFile);
        TGzInflateBuf inflateBuf(&fileBuf);
        try {
            TRawIStream iStream(&inflateBuf);
            i32 fileVersion;
            iStream.read(reinterpret_cast<char*>(&fileVersion), sizeof(fileVersion));
            for (campaignVersion = 0;;) {
                if (campaignVersion >= kNumFileVersions)
                    throw new TCampaignDocInvalidFileVersion(fileVersion, kCurrentFileVersion);
                if (fileVersion != kFileVersions[campaignVersion]) {
                    ++campaignVersion;
                    continue;
                }
                break;
            }
            i32 type = readValue<i8>(iStream);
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
            records.resize(pCampaign->getMapTraits().m_numRegions,
                           TScenarioRecord(pCampaign->getMapTraits().m_numRegions));
            for (scenario = 0; scenario < pCampaign->getMapTraits().m_numRegions; scenario++)
                records[scenario].read(iStream, fileVersion);
        } catch (const exception&) {
            throw new TCampaignDocLoadFailure;
        }
    }
    try {
        for (scenario = 0; scenario < pCampaign->getMapTraits().m_numRegions; scenario++) {
            TScenarioRecord& record = records[scenario];
            if (record.m_mapFileName.empty())
                continue;
            auto_ptr<char> pData(new char[record.m_mapSize]);
            if (pData.get() == NULL)
                throw TAllocationFailure();
            if (pFile->Read(pData.get(), record.m_mapSize) < record.m_mapSize)
                throw new TCampaignDocLoadFailure;
            try {
                auto_ptr<TCampaignScenarioMap> pMap(
                    new TGzDeflatedScenarioMap(record.m_mapFileName, record.m_mapSize, pData, campaignVersion, true));
                if (pMap.get() == NULL)
                    throw TAllocationFailure();
                pCampaign->setScenarioMap(scenario, pMap);
            } catch (const TCampaignScenarioMap::TCreateFailure& failure) {
                reportCreateFailure(record.m_mapFileName, failure, NULL);
                throw new TCampaignDocLoadFailure;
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
            if (record.m_pStartingOptions.get() != NULL)
                pCampaign->setScenarioStartingOptions(scenario, record.m_pStartingOptions);
        }
    } catch (const exception&) {
        throw new TCampaignDocLoadFailure;
    }
    return make_pair(pCampaign, campaignVersion);
}
}

IMPLEMENT_DYNCREATE(TCampaignDoc, CDocument)

BEGIN_MESSAGE_MAP(TCampaignDoc, CDocument)
    ON_COMMAND(ID_FILE_REFRESH_SCENARIO_MAPS, OnRefreshScenarioMaps)
    ON_COMMAND(ID_FILE_EXPORT_SCENARIO_MAPS, OnExportScenarioMaps)
    ON_COMMAND(ID_FILE_EXPORT_TEXT, OnExportText)
    ON_COMMAND(ID_FILE_IMPORT_TEXT, OnImportText)
END_MESSAGE_MAP()

TCampaignDoc::TCampaignDoc()
    : _m_bNewCampaign(false), _m_newOptions(eCampaignVersionShadowOfDeath, kDefaultNewCampaignType)
{
}

TCampaignDoc::~TCampaignDoc()
{
}

BOOL TCampaignDoc::OnNewDocument()
{
    if (!CDocument::OnNewDocument())
        return FALSE;
    _m_pCampaign = auto_ptr<TCampaign>(new TCampaign(_m_newOptions.m_type));
    if (_m_pCampaign.get() == NULL)
        throw TAllocationFailure();
    _m_version = _m_newOptions.m_version;
    _m_newOptions = TNewCampaignOptions(eCampaignVersionShadowOfDeath, kDefaultNewCampaignType);
    return TRUE;
}

void TCampaignDoc::Serialize(CArchive& ar)
{
    if (ar.IsStoring()) {
        saveCampaign(*_m_pCampaign, _m_version, ar.GetFile());
    } else {
        pair<auto_ptr<TCampaign>, i32> loaded = loadCampaign(ar.GetFile());
        _m_pCampaign = loaded.first;
        _m_version = loaded.second;
    }
}

// Read a map file for a scenario. A map that cannot be a scenario is
// reported and gives no map.
auto_ptr<TCampaignScenarioMap> TCampaignDoc::loadScenarioMap(const CString& pathName)
{
    CWaitCursor hourglass;
    i32 index = pathName.ReverseFind('\\');
    CString fileName = pathName.Right(pathName.GetLength() - index - 1);
    CFileException fe;
    CFile* pFile = GetFile(pathName, CFile::modeRead | CFile::shareDenyWrite, &fe);
    if (pFile == NULL) {
        ReportSaveLoadException(pathName, &fe, FALSE, AFX_IDP_FAILED_TO_OPEN_DOC);
        return auto_ptr<TCampaignScenarioMap>();
    }
    auto_ptr<char> pData;
    UINT size;
    try {
        size = pFile->GetLength();
        if (size > 0) {
            pData = auto_ptr<char>(new char[size]);
            if (pData.get() == NULL)
                throw TAllocationFailure();
            pFile->Read(pData.get(), size);
        }
    } catch (CException* e) {
        ReleaseFile(pFile, TRUE);
        ReportSaveLoadException(pathName, e, FALSE, AFX_IDP_FAILED_TO_OPEN_DOC);
        e->Delete();
        return auto_ptr<TCampaignScenarioMap>();
    } catch (...) {
        ReleaseFile(pFile, TRUE);
        throw;
    }
    ReleaseFile(pFile, FALSE);
    auto_ptr<TCampaignScenarioMap> pMap;
    try {
        pMap = auto_ptr<TCampaignScenarioMap>(
            new TGzDeflatedScenarioMap(static_cast<LPCTSTR>(fileName), size, pData, _m_version, false));
        if (pMap.get() == NULL)
            throw TAllocationFailure();
    } catch (const TCampaignScenarioMap::TCreateFailure& failure) {
        reportCreateFailure(string(fileName), failure, NULL);
        return auto_ptr<TCampaignScenarioMap>();
    }
    return pMap;
}

void TCampaignDoc::exportScenarioMap(const TCampaignScenarioMap* pMap, const CString& pathName)
{
    CWaitCursor hourglass;
    const TGzDeflatedScenarioMap* pDeflatedMap = static_cast<const TGzDeflatedScenarioMap*>(pMap);
    i32 size = pDeflatedMap->getSize();
    const char* pData = pDeflatedMap->getData();
    i32 separator = pathName.ReverseFind('\\');
    CString fileName = pathName.Right(pathName.GetLength() - separator - 1);
    CFileException fe;
    CFile* pFile = GetFile(pathName, CFile::modeCreate | CFile::modeReadWrite | CFile::shareExclusive, &fe);
    if (pFile == NULL) {
        ReportSaveLoadException(pathName, &fe, TRUE, AFX_IDP_INVALID_FILENAME);
        return;
    }
    try {
        pFile->Write(pData, size);
    } catch (CException* e) {
        ReleaseFile(pFile, TRUE);
        ReportSaveLoadException(pathName, e, TRUE, AFX_IDP_FAILED_TO_SAVE_DOC);
        e->Delete();
        return;
    } catch (...) {
        ReleaseFile(pFile, TRUE);
        throw;
    }
    ReleaseFile(pFile, FALSE);
}

void TCampaignDoc::setVersion(i32 newVersion)
{
    _m_version = newVersion;
}

void TCampaignDoc::DeleteContents()
{
    _m_pCampaign = auto_ptr<TCampaign>();
    CDocument::DeleteContents();
}

BOOL TCampaignDoc::OnOpenDocument(LPCTSTR lpszPathName)
{
    if (!CDocument::OnOpenDocument(lpszPathName))
        return FALSE;
    return TRUE;
}

// Report the campaign file's own load failures; MFC reports the rest.
void TCampaignDoc::ReportSaveLoadException(LPCTSTR lpszPathName, CException* e, BOOL bSaving, UINT nIDPDefault)
{
    CString prompt;
    if (e->IsKindOf(RUNTIME_CLASS(TCampaignDocInvalidFileVersion))) {
        TCampaignDocInvalidFileVersion* pVersionFailure = static_cast<TCampaignDocInvalidFileVersion*>(e);
        prompt.Format(kInvalidCampaignVersionFmtStr, pVersionFailure->getFileVersion(),
                      pVersionFailure->getCurrentVersion());
    } else if (e->IsKindOf(RUNTIME_CLASS(TCampaignDocLoadFailure))) {
        prompt = kInvalidCampaignFileStr;
    } else {
        CDocument::ReportSaveLoadException(lpszPathName, e, bSaving, nIDPDefault);
        return;
    }
    AfxMessageBox(prompt, MB_ICONEXCLAMATION);
}

// Read every scenario's map again from its file in the current directory.
void TCampaignDoc::OnRefreshScenarioMaps()
{
    CWaitCursor hourglass;
    CString directory;
    GetCurrentDirectory(MAX_PATH + 1, directory.GetBuffer(MAX_PATH));
    directory.ReleaseBuffer();
    i32 last = directory.GetLength() - 1;
    if (directory[last] != '\\')
        directory += '\\';
    for (u32 scenario = 0; scenario < getNumRegions(_m_pCampaign->getMapTraits()); scenario++) {
        const TCampaignScenarioMap* pMap = _m_pCampaign->getScenario(scenario).getMap();
        if (pMap == NULL)
            continue;
        try {
            auto_ptr<TCampaignScenarioMap> pNewMap = loadScenarioMap(directory + pMap->m_fileName.c_str());
            if (pNewMap.get() != NULL) {
                _m_pCampaign->setScenarioMap(scenario, pNewMap);
                SetModifiedFlag();
            }
        } catch (const TCampaignScenarioMap::TCreateFailure& failure) {
            reportCreateFailure(pMap->m_fileName, failure, NULL);
        }
    }
}

// Write every scenario's map file to the current directory, asking before
// replacing a file.
void TCampaignDoc::OnExportScenarioMaps()
{
    CWaitCursor hourglass;
    CString directory;
    GetCurrentDirectory(MAX_PATH + 1, directory.GetBuffer(MAX_PATH));
    directory.ReleaseBuffer();
    i32 last = directory.GetLength() - 1;
    if (directory[last] != '\\')
        directory += '\\';
    for (u32 scenario = 0; scenario < getNumRegions(_m_pCampaign->getMapTraits()); scenario++) {
        const TCampaignScenarioMap* pMap = _m_pCampaign->getScenario(scenario).getMap();
        if (pMap == NULL)
            continue;
        CString pathName = directory + pMap->m_fileName.c_str();
        WIN32_FIND_DATA findData;
        HANDLE hFind = FindFirstFile(pathName, &findData);
        if (hFind != INVALID_HANDLE_VALUE) {
            FindClose(hFind);
            if (!(findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                CString prompt;
                prompt.Format(kFileExistsFmtStr, (LPCTSTR)pathName);
                if (AfxMessageBox(prompt, MB_YESNO | MB_ICONEXCLAMATION) == IDNO)
                    continue;
            }
        }
        exportScenarioMap(pMap, pathName);
    }
}

BOOL TCampaignDoc::SaveModified()
{
    bool bNewCampaign = _m_bNewCampaign;
    _m_bNewCampaign = false;
    if (!CDocument::SaveModified())
        return FALSE;
    if (bNewCampaign) {
        TNewCampaignDlg dlg(AfxGetMainWnd(), eCampaignVersionShadowOfDeath, kDefaultNewCampaignType);
        if (dlg.DoModal() != IDOK)
            return FALSE;
        _m_newOptions = TNewCampaignOptions(dlg.getVersion(), dlg.getType());
    }
    return TRUE;
}

void TCampaignDoc::OnExportText()
{
    CString pathName;
    if (promptTextFileName(m_strTitle, FALSE,
                            OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST, pathName)) {
        CFileException fe;
        CStdioFile file;
        if (!file.Open(pathName, CFile::modeCreate | CFile::modeWrite | CFile::typeText, &fe)) {
            CDocument::ReportSaveLoadException(pathName, &fe, TRUE, AFX_IDP_INVALID_FILENAME);
            return;
        }
        TMFCFileBuf fileBuf(&file);
        ostream stream(&fileBuf);
        try {
            _m_pCampaign->exportText(stream, _m_version);
        } catch (CException* e) {
            CDocument::ReportSaveLoadException(pathName, e, TRUE, AFX_IDP_FAILED_TO_SAVE_DOC);
            e->Delete();
        }
    }
}

// Import the texts into a copy of the campaign and keep the copy only when
// the whole file reads.
void TCampaignDoc::OnImportText()
{
    CString pathName;
    if (promptTextFileName(m_strTitle, TRUE, OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_FILEMUSTEXIST, pathName)) {
        CFileException fe;
        CStdioFile file;
        if (!file.Open(pathName, CFile::modeRead | CFile::typeText, &fe)) {
            CDocument::ReportSaveLoadException(pathName, &fe, FALSE, AFX_IDP_FAILED_TO_OPEN_DOC);
            return;
        }
        TMFCFileBuf fileBuf(&file);
        istream stream(&fileBuf);
        TCampaign campaign(*_m_pCampaign);
        try {
            campaign.importText(stream, _m_version);
        } catch (const TCampaign::TImportTextFailure&) {
            CString prompt;
            prompt.Format(kImportFailFmtStr, (LPCTSTR)pathName);
            AfxMessageBox(prompt, MB_ICONSTOP);
            return;
        } catch (CException* e) {
            CDocument::ReportSaveLoadException(pathName, e, FALSE, AFX_IDP_FAILED_TO_OPEN_DOC);
            e->Delete();
            return;
        }
        *_m_pCampaign = campaign;
        SetModifiedFlag();
        CString prompt;
        prompt.Format(kTextImportDoneFormatStr, (LPCTSTR)pathName);
        AfxMessageBox(prompt);
    }
}
