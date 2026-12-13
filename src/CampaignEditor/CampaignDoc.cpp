// CampaignDoc.cpp - the campaign document: loading and saving campaign files.
#include "CampaignEditor/stdafx.h"
#include "CampaignEditor/common.h"

// CRT slots 25/26 construct the two <iostream> header statics at
// 0x4c6f4d/0x4c6f4c and register their matching Init/_Winit destructors.
// The separate istream/ostream headers do not emit those proven objects.
// They are this object's: retail runs them behind Campaign.cpp's <string>
// guard (0x4107e0, the last entry of an object) and ahead of this file's
// first function (promptTextFileName, 0x410890), in the table and in the
// code alike, which is where an include at the top of a source puts a
// header's initializers.
#include <iostream>
#include <strstream>

#include "va.h"
#include "gzinflatebuf.h"
#include "Editor/FormattedString.h"
#include "Editor/MFCFileBuf.h"
#include "CampaignEditor/Campaign.h"
// Behind Campaign.h, as in Campaign.cpp: the string writer names the bulk
// write when the stream header is read, and retail has that instance
// (0x4167b0) behind ~TArray<unsigned, 4>, an instance of Campaign.h's.
#include "CampaignEditor/RawStream.h"
#include "Editor/RawStreamWriteValue.h"
#include "CampaignEditor/CampaignDoc.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/NewCampaignDlg.h"

VA_COMPGEN(0x00410820, 0xa, STATIC_CTOR, _Ios_init)
VA_COMPGEN(0x00410860, 0xa, STATIC_CTOR, _Wios_init)

// Address metadata for the objects defined in the pinned <iostream> header.
// VC6 must see only that definition: even an extern redeclaration makes it
// emit a second constructor for each object. This is analysis metadata, not
// a recovered declaration; Clang's label pass reads these DATA annotations.
#ifdef __clang__
namespace std {
DATA(0x004c6f4d) extern ios_base::Init _Ios_init;
DATA(0x004c6f4c) extern _Winit _Wios_init;
}
#endif

namespace {

class TFileContent {
public:
    TFileContent(int size, auto_ptr<char> pData);
    virtual ~TFileContent();

    auto_ptr<streambuf> createInflateBuf() const;

    const char* getData() const { return m_pData.get(); }
    int getSize() const { return m_size; }

private:
    int m_size;
    // Retail bug: the map data is allocated with new[] (loadCampaign,
    // TCampaignDoc::loadScenarioMap), and auto_ptr frees it with delete.
    auto_ptr<char> m_pData;
};

class TStrGzInflateBufBase {
public:
    TStrGzInflateBufBase(const char* pData, int size) : m_strBuf(pData, size) {}
    virtual ~TStrGzInflateBufBase() {}

protected:
    strstreambuf m_strBuf;
};

class TStrGzInflateBuf : private TStrGzInflateBufBase, public TGzInflateBuf {
public:
    TStrGzInflateBuf(const char* pData, int size)
        : TStrGzInflateBufBase(pData, size), TGzInflateBuf(&m_strBuf) {}
};

// A scenario map as a campaign file carries it: the deflated map file, and
// the header read out of it.
class TGzDeflatedScenarioMap : public TFileContent, public TCampaignScenarioMap {
public:
    TGzDeflatedScenarioMap(const string& fileName, int size, auto_ptr<char> pData, int campaignVersion,
                           bool bAnyVersion);
};

class TScenarioStartingBonusWriter : private TScenarioStartingBonus::TVisitor {
public:
    void write(const TScenarioStartingBonus& bonus, TRawOStream& oStream, int version);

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
    int m_version;
};

class TScenarioStartingOptionsWriter : private TScenarioStartingOptions::TVisitor {
public:
    void write(const TScenarioStartingOptions* pOptions, TRawOStream& oStream, int version);

    virtual void visit(const TScenarioOptionsBonus& options);
    virtual void visit(const TScenarioOptionsCrossoverScenario& options);
    virtual void visit(const TScenarioOptionsStartingHero& options);

private:
    TRawOStream* m_pOStream;
    int m_version;
};

// A scenario as a campaign file stores it: the map file name and the
// length of its deflated data, then what the campaign says about the
// scenario. Records are read before the maps that follow them in the file.
struct TScenarioRecord {
    explicit TScenarioRecord(int numScenarios)
        : m_mapSize(0), m_prerequisites(numScenarios, false), m_regionColor(0),
          m_difficulty(TScenario::eDifficultyNormal) {}

    void read(TRawIStream& iStream, int version);
    void write(TRawOStream& oStream, int version) const;

    string m_mapFileName;
    unsigned int m_mapSize;
    vector<bool> m_prerequisites;
    int m_regionColor;
    int m_difficulty;
    string m_regionDesc;
    auto_ptr<TScenarioPrologue> m_pPrologue;
    auto_ptr<TScenarioPrologue> m_pEpilogue;
    TScenarioCrossover m_crossover;
    auto_ptr<TScenarioStartingOptions> m_pStartingOptions;
};

// The campaign file versions, by campaign version; the last is written.
DATA(0x00487ed0) const int kFileVersions[] = { 3, 5, 6 };

enum {
    kNumFileVersions = 3,
    kCurrentFileVersion = 6
};

// A CString's buffer for a callee to fill, released when it goes out of scope.
class TStringBuffer {
public:
    TStringBuffer(CString& string, int minBufLength)
        : m_pString(&string), m_pBuffer(string.GetBuffer(minBufLength)) {}

    VA(0x00410b70, 0xa)
    ~TStringBuffer() { m_pString->ReleaseBuffer(); }

    operator LPTSTR() const { return m_pBuffer; }

private:
    CString* m_pString;
    LPTSTR m_pBuffer;
};

// Asks for the text file a campaign is exported to or imported from, named
// after the document. kTextFileFilterStr is the filter's description, a line
// break and the extension (".txt").
VA(0x00410890, 0x2de)
bool promptTextFileName(LPCTSTR title, BOOL bOpenFileDialog, DWORD flags, CString& fileName)
{
    CString filter;
    CString defaultExt;
    CString filterText(kTextFileFilterStr);
    int separator = filterText.ReverseFind('\n');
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
    int dot = name.ReverseFind('.');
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

VA(0x00410bd0, 0x20)
TFileContent::TFileContent(int size, auto_ptr<char> pData)
    : m_size(size), m_pData(pData)
{
}

// Retail retains this destructor and expands it in TGzDeflatedScenarioMap.
// Keep the inline definition in retail body order; an ordinary definition
// retains the base-destructor call in the derived destructor.
VA(0x00410c10, 0x18)
inline TFileContent::~TFileContent()
{
}

VA(0x00410c30, 0xbe)
TGzDeflatedScenarioMap::TGzDeflatedScenarioMap(const string& fileName, int size, auto_ptr<char> pData,
                                               int campaignVersion, bool bAnyVersion)
    : TFileContent(size, pData),
      TCampaignScenarioMap(fileName, createInflateBuf().get(), campaignVersion, bAnyVersion)
{
}

VA(0x00410d70, 0xed)
auto_ptr<streambuf> TFileContent::createInflateBuf() const
{
    // These accessor expansions reproduce retail's size-before-data load
    // order; direct fields and reordered constructor parameters do not.
    auto_ptr<streambuf> pBuf(new TStrGzInflateBuf(getData(), getSize()));
    if (pBuf.get() == NULL)
        throw TAllocationFailure();
    return pBuf;
}

VA(0x00410f30, 0x1d)
void TScenarioStartingBonusWriter::write(const TScenarioStartingBonus& bonus,
                                         TRawOStream& oStream, int version)
{
    m_pOStream = &oStream;
    m_version = version;
    bonus.accept(*this);
}

VA(0x00410f50, 0xb3)
void TScenarioStartingBonusWriter::visit(const TScenarioBonusSpell& bonus)
{
    writeValue<ubyte>(*m_pOStream, eBonusSpell);
    writeValue<short>(*m_pOStream, bonus.getHero());
    writeValue<ubyte>(*m_pOStream, bonus.getSpell());
}

VA(0x00411010, 0xe9)
void TScenarioStartingBonusWriter::visit(const TScenarioBonusCreature& bonus)
{
    writeValue<ubyte>(*m_pOStream, eBonusCreature);
    writeValue<short>(*m_pOStream, bonus.getHero());
    writeValue<short>(*m_pOStream, bonus.getStack().getCreatureType());
    writeValue<short>(*m_pOStream, bonus.getStack().getQuantity());
}

VA(0x00411100, 0x7b)
void TScenarioStartingBonusWriter::visit(const TScenarioBonusBuilding& bonus)
{
    writeValue<ubyte>(*m_pOStream, eBonusBuilding);
    writeValue<ubyte>(*m_pOStream, bonus.getBuilding());
}

VA(0x00411180, 0xb3)
void TScenarioStartingBonusWriter::visit(const TScenarioBonusArtifact& bonus)
{
    writeValue<ubyte>(*m_pOStream, eBonusArtifact);
    writeValue<short>(*m_pOStream, bonus.getHero());
    writeValue<short>(*m_pOStream, bonus.getArtifact());
}

VA(0x00411240, 0xb3)
void TScenarioStartingBonusWriter::visit(const TScenarioBonusSpellScroll& bonus)
{
    writeValue<ubyte>(*m_pOStream, eBonusSpellScroll);
    writeValue<short>(*m_pOStream, bonus.getHero());
    writeValue<ubyte>(*m_pOStream, bonus.getSpell());
}

VA(0x00411300, 0xd0)
void TScenarioStartingBonusWriter::visit(const TScenarioBonusPrimarySkill& bonus)
{
    writeValue<ubyte>(*m_pOStream, eBonusPrimarySkill);
    writeValue<short>(*m_pOStream, bonus.getHero());
    for (unsigned int i = 0; i < kNumPrimarySkills; i++)
        writeValue<ubyte>(*m_pOStream, bonus.getSkills()[i]);
}

VA(0x004113d0, 0xe9)
void TScenarioStartingBonusWriter::visit(const TScenarioBonusSecondarySkill& bonus)
{
    writeValue<ubyte>(*m_pOStream, eBonusSecondarySkill);
    writeValue<short>(*m_pOStream, bonus.getHero());
    writeValue<ubyte>(*m_pOStream, bonus.getSkill());
    writeValue<ubyte>(*m_pOStream, bonus.getLevel());
}

VA(0x004114c0, 0xb3)
void TScenarioStartingBonusWriter::visit(const TScenarioBonusResource& bonus)
{
    writeValue<ubyte>(*m_pOStream, eBonusResource);
    writeValue<ubyte>(*m_pOStream, bonus.getResource());
    writeValue<long>(*m_pOStream, bonus.getAmount());
}

// Its dynamic initializer (the implicit constructor's vtable store) follows
// the writer's visits in retail, so the object is defined here.
VA_COMPGEN(0x00411590, 0xb, STATIC_CTOR, bonusWriter)
DATA(0x004c6f40) TScenarioStartingBonusWriter bonusWriter;

// Retail keeps per-case ownership transfers separate and retains the final
// auto_ptr cleanup. Named owning values, in the resource arm or the other
// arms, do not recover that cleanup sharing; keep the canonical temporaries.
// The retained cleanup is the inline budget running out at the resource
// arm's temporary: the artifact arm's single conditional read leaves the
// caller lean enough, where an if/else assignment pair kept it inline.
// Retail widens each branch of the artifact read to int directly (movsx
// edi from either read); with uncast branches VC6 gives the conditional a
// short result (movsx ax, then movsx edi). Casting each branch to int keeps
// the conditional, whose inline cost (cb 1025) leaves the resource arm's
// ~auto_ptr and the return copy out of line as retail does; the if/else
// assignment pair widens correctly but costs cb 1036 and expands them.
VA(0x004115a0, 0x540)
auto_ptr<TScenarioStartingBonus> readStartingBonus(TRawIStream& iStream, int version)
{
    int type = readValue<signed char>(iStream);
    auto_ptr<TScenarioStartingBonus> pBonus;
    switch (type) {
    case eBonusSpell: {
        int hero = readValue<short>(iStream);
        int spell = readValue<signed char>(iStream);
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusSpell(hero, spell));
        break;
    }
    case eBonusCreature: {
        int hero = readValue<short>(iStream);
        int creature = readValue<short>(iStream);
        int count = readValue<short>(iStream);
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusCreature(hero, TCreatureStack(TCreatureType(creature), count)));
        break;
    }
    case eBonusBuilding: {
        int building = readValue<signed char>(iStream);
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusBuilding(building));
        break;
    }
    case eBonusArtifact: {
        int hero = readValue<short>(iStream);
        int artifact = version >= 3 ? static_cast<int>(readValue<short>(iStream)) : static_cast<int>(readValue<signed char>(iStream));
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusArtifact(hero, artifact));
        break;
    }
    case eBonusSpellScroll: {
        int hero = readValue<short>(iStream);
        int spell = readValue<signed char>(iStream);
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusSpellScroll(hero, spell));
        break;
    }
    case eBonusPrimarySkill: {
        int hero = readValue<short>(iStream);
        TArray<unsigned int, kNumPrimarySkills> skills;
        for (int i = 0; i < kNumPrimarySkills; i++)
            skills[i] = readValue<signed char>(iStream);
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusPrimarySkill(hero, skills));
        break;
    }
    case eBonusSecondarySkill: {
        int hero = readValue<short>(iStream);
        int skill = readValue<signed char>(iStream);
        int level = readValue<signed char>(iStream);
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusSecondarySkill(hero, skill, level));
        break;
    }
    default: {
        int resource = readValue<signed char>(iStream);
        int amount = readValue<long>(iStream);
        pBonus = auto_ptr<TScenarioStartingBonus>(new TScenarioBonusResource(resource, amount));
        break;
    }
    }
    if (pBonus.get() == NULL)
        throw TAllocationFailure();
    return pBonus;
}

VA(0x00411b20, 0x60)
void TScenarioStartingOptionsWriter::write(const TScenarioStartingOptions* pOptions, TRawOStream& oStream,
                                           int version)
{
    if (pOptions != NULL) {
        m_pOStream = &oStream;
        m_version = version;
        pOptions->accept(*this);
    } else {
        writeValue<ubyte>(oStream, eOptionsNone);
    }
}

// All three writers hold the element count in a local before writing its
// byte: retail computes the whole size_t and stores its low byte once
// (0x411cc1..0x411cd8), where passing size() straight to writeValue narrows
// in both arms of vector::size (82.47%). The same count local is in the
// string writer (RawStream.h) and Loki's writeContainer (0x0835c728). The
// option and choice getters stay: they expand to the same loads.
VA(0x00411b80, 0xf7)
void TScenarioStartingOptionsWriter::visit(const TScenarioOptionsBonus& options)
{
    writeValue<ubyte>(*m_pOStream, eOptionsBonus);
    writeValue<ubyte>(*m_pOStream, options.getPlayer());
    unsigned int numBonuses = options.getBonuses().size();
    writeValue<ubyte>(*m_pOStream, numBonuses);
    for (unsigned int i = 0; i < options.getBonuses().size(); i++)
        bonusWriter.write(*options.getBonuses()[i], *m_pOStream, m_version);
}

VA(0x00411c80, 0x11e)
void TScenarioStartingOptionsWriter::visit(const TScenarioOptionsCrossoverScenario& options)
{
    writeValue<ubyte>(*m_pOStream, eOptionsCrossoverScenario);
    unsigned int numChoices = options.getChoices().size();
    writeValue<ubyte>(*m_pOStream, numChoices);
    for (unsigned int i = 0; i < options.getChoices().size(); i++) {
        const TScenarioOptionsCrossoverScenario::TChoice& choice = options.getChoices()[i];
        writeValue<ubyte>(*m_pOStream, choice.getPlayer());
        writeValue<ubyte>(*m_pOStream, choice.getScenario());
    }
}

VA(0x00411da0, 0x11e)
void TScenarioStartingOptionsWriter::visit(const TScenarioOptionsStartingHero& options)
{
    writeValue<ubyte>(*m_pOStream, eOptionsStartingHero);
    unsigned int numChoices = options.getChoices().size();
    writeValue<ubyte>(*m_pOStream, numChoices);
    for (unsigned int i = 0; i < options.getChoices().size(); i++) {
        const TScenarioOptionsStartingHero::TChoice& choice = options.getChoices()[i];
        writeValue<ubyte>(*m_pOStream, choice.getPlayer());
        writeValue<short>(*m_pOStream, choice.getHero());
    }
}

VA_COMPGEN(0x00411ed0, 0xb, STATIC_CTOR, optionsWriter)
DATA(0x004c6f30) TScenarioStartingOptionsWriter optionsWriter;

// One crossover choice as a campaign file stores it: the player byte, then
// the scenario byte. The name is role-derived (no native record).
inline TScenarioOptionsCrossoverScenario::TChoice readCrossoverChoice(TRawIStream& stream)
{
    int player = readValue<signed char>(stream);
    return TScenarioOptionsCrossoverScenario::TChoice(readValue<signed char>(stream), player);
}

// Retail's starting-hero (default) arm calls auto_ptr::operator= and
// ~vector out of line, as do the TAllocationFailure constructor and the
// return copy; the hero temporary's ~auto_ptr expands. VC6 decides that only
// when the caller is lean (root cb 714) and the crossover arm spends its
// choice reader (above): the hero arm then reaches its operator= at budget
// 75 (retail's decisions need 56..101). Each choice is read as its player
// local and the second value passed straight to the TChoice constructor
// (retail widens the player first). With the fields stored into a default
// TChoice (cb 770, operator= at 238) or both arms through a reader (the hero
// reader is refused at 39) the arm expands or calls the wrong set. A
// starting-hero reader with the crossover arm written out is equally exact.
// The TChoice temporaries keep retail's 0x58 frame, each in a slot of its own
// (a named TChoice shares one slot: 0x40). A shared loop index and `if (type)`
// with both arms written out reach root cost 721 (99.45%: the
// TAllocationFailure constructor still expands). Per-type inline readers
// returning the options (`pOptions = readBonusOptions(iStream, version)`)
// score 29.25%.
VA(0x00411ee0, 0x518)
auto_ptr<TScenarioStartingOptions> readStartingOptions(TRawIStream& iStream, int version)
{
    int type = readValue<signed char>(iStream);
    auto_ptr<TScenarioStartingOptions> pOptions;
    if (type != eOptionsNone) {
        switch (type) {
        case eOptionsBonus: {
            int player = readValue<signed char>(iStream);
            unsigned int numBonuses = readValue<signed char>(iStream);
            vector<auto_ptr<TScenarioStartingBonus> > bonuses;
            bonuses.reserve(numBonuses);
            for (unsigned int i = 0; i < numBonuses; i++)
                bonuses.push_back(readStartingBonus(iStream, version));
            pOptions = auto_ptr<TScenarioStartingOptions>(new TScenarioOptionsBonus(player, bonuses));
            break;
        }
        case eOptionsCrossoverScenario: {
            unsigned int numChoices = readValue<signed char>(iStream);
            vector<TScenarioOptionsCrossoverScenario::TChoice> choices;
            choices.reserve(numChoices);
            for (unsigned int i = 0; i < numChoices; i++) {
                choices.push_back(readCrossoverChoice(iStream));
            }
            pOptions = auto_ptr<TScenarioStartingOptions>(new TScenarioOptionsCrossoverScenario(choices));
            break;
        }
        default: {
            unsigned int numChoices = readValue<signed char>(iStream);
            vector<TScenarioOptionsStartingHero::TChoice> choices;
            choices.reserve(numChoices);
            for (unsigned int i = 0; i < numChoices; i++) {
                int player = readValue<signed char>(iStream);
                choices.push_back(TScenarioOptionsStartingHero::TChoice(readValue<short>(iStream), player));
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

// Both choice vectors' push_back insert: the two eight-byte TChoice bodies
// are identical and ICF keeps one, which both loops call (0x41201d,
// 0x412179).
VA_COMPGEN(0x00415ff0, 0x1b0, VECTOR_INSERT_SINGLE, TChoice)

// Retail normalizes each decoded presence byte before its branch. The scalar
// string-length reader and iterator-pair helper preserve its value lifetimes.
VA(0x00412400, 0x5e3)
void TScenarioRecord::read(TRawIStream& iStream, int version)
{
    iStream >> m_mapFileName;
    m_mapSize = readValue<long>(iStream);
    vector<unsigned char> prerequisiteBytes((m_prerequisites.size() + 7) / 8, 0);
    readToIter(iStream, prerequisiteBytes.begin(), prerequisiteBytes.end());
    if (m_mapFileName.length() != 0) {
        for (unsigned int i = 0; i < m_prerequisites.size(); i++)
            m_prerequisites[i] = (prerequisiteBytes[i / 8] & (1 << (i % 8))) != 0;
    } else {
        fill(m_prerequisites.begin(), m_prerequisites.end(), false);
    }
    if (version >= 2) {
        m_regionColor = readValue<signed char>(iStream);
        m_difficulty = readValue<signed char>(iStream);
        iStream >> m_regionDesc;
        bool hasPrologue = readValue<signed char>(iStream) != 0;
        if (hasPrologue) {
            m_pPrologue = auto_ptr<TScenarioPrologue>(new TScenarioPrologue);
            if (m_pPrologue.get() == NULL)
                throw TAllocationFailure();
            iStream >> *m_pPrologue;
        }
        bool hasEpilogue = readValue<signed char>(iStream) != 0;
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

VA(0x004129f0, 0x2b0)
void TScenarioRecord::write(TRawOStream& oStream, int version) const
{
    oStream << m_mapFileName;
    writeValue<long>(oStream, m_mapSize);
    vector<unsigned char> prerequisiteBytes((m_prerequisites.size() + 7) / 8, 0);
    if (m_mapFileName.length() != 0) {
        for (unsigned int i = 0; i < m_prerequisites.size(); i++) {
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

VA(0x00412ca0, 0x138)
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
        int maxVersion = versionFailure.m_maxVersion;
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

DATA(0x00487ee0)
IMPLEMENT_DYNAMIC(TCampaignDocLoadFailure, CException)
VA_COMPGEN(0x00412de0, 0x6, RUNTIME_CLASS_GETTER, TCampaignDocLoadFailure)

DATA(0x00487ef8)
IMPLEMENT_DYNAMIC(TCampaignDocInvalidFileVersion, TCampaignDocLoadFailure)
VA_COMPGEN(0x00412df0, 0x6, RUNTIME_CLASS_GETTER, TCampaignDocInvalidFileVersion)

namespace {

// The name and description go out in one chained expression: written as two
// statements, the description length shared the name length's stack home and
// moved the prologue/epilogue auto_ptr temporaries.
VA(0x00412e00, 0x6f0)
void saveCampaign(const TCampaign& campaign, int version, CFile* pFile)
{
    unsigned int scenario;
    {
        TMFCFileBuf fileBuf(pFile);
        TGzDeflateBuf deflateBuf(&fileBuf);
        TRawOStream oStream(&deflateBuf);
        writeValue<int>(oStream, kFileVersions[version]);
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
                for (unsigned int other = 0; other < getNumRegions(campaign.getMapTraits()); other++) {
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

// Retail FuncInfo 0x49a978 has three try ranges (inclusive states):
// 5..21: header reads, const exception&, after both buffers are constructed;
// 27..29: map construction, const TCreateFailure&, after allocating/reading pData;
// 24..31: map-loading and metadata-application loops, const exception&.
// Chained name/description reads retain the two retail 512-byte buffers.
// The first field expands the raw four-byte read; operator>> adds a typed
// wrapper whose nested inline allowance retains _read<int> instead.
// Retail saves the decoded difficulty bool before setName/setDescription,
// then reuses the input-byte slot for music. Keep that value lifetime.
// Advance and continue on a version mismatch; retail keeps that increment
// beside the comparison. The three map-name empty() calls also preserve the
// second string reader's retained end() call. Together these recover all bytes.
VA(0x00413600, 0x9e0)
pair<auto_ptr<TCampaign>, int> loadCampaign(CFile* pFile)
{
    auto_ptr<TCampaign> pCampaign;
    int campaignVersion;
    vector<TScenarioRecord> records;
    unsigned int scenario;
    {
        TMFCFileBuf fileBuf(pFile);
        TGzInflateBuf inflateBuf(&fileBuf);
        try {
            TRawIStream iStream(&inflateBuf);
            int fileVersion;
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
            int type = readValue<signed char>(iStream);
            pCampaign = auto_ptr<TCampaign>(new TCampaign(type));
            if (pCampaign.get() == NULL)
                throw TAllocationFailure();
            string name;
            string description;
            iStream >> name >> description;
            bool bDifficultyChoice = readValue<signed char>(iStream) != 0;
            pCampaign->setName(name);
            pCampaign->setDescription(description);
            pCampaign->setBDifficultyChoice(bDifficultyChoice);
            if (fileVersion >= 5) {
                int music = readValue<signed char>(iStream);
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
            for (unsigned int other = 0; other < pCampaign->getMapTraits().m_numRegions; other++) {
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

VA(0x00414020, 0x57)
IMPLEMENT_DYNCREATE(TCampaignDoc, CDocument)
VA_COMPGEN(0x00414080, 0x6, RUNTIME_CLASS_GETTER, TCampaignDoc)

VA(0x00414090, 0x6)
BEGIN_MESSAGE_MAP(TCampaignDoc, CDocument)
    ON_COMMAND(ID_FILE_REFRESH_SCENARIO_MAPS, OnRefreshScenarioMaps)
    ON_COMMAND(ID_FILE_EXPORT_SCENARIO_MAPS, OnExportScenarioMaps)
    ON_COMMAND(ID_FILE_EXPORT_TEXT, OnExportText)
    ON_COMMAND(ID_FILE_IMPORT_TEXT, OnImportText)
END_MESSAGE_MAP()

VA(0x004140a0, 0x2b)
TCampaignDoc::TCampaignDoc()
    : _m_bNewCampaign(false), _m_newOptions(eCampaignVersionShadowOfDeath, kDefaultNewCampaignType)
{
}

VA(0x004140f0, 0x6a)
TCampaignDoc::~TCampaignDoc()
{
}

VA(0x00414160, 0x12f)
BOOL TCampaignDoc::OnNewDocument()
{
    if (!CDocument::OnNewDocument())
        return FALSE;
    _m_pCampaign = auto_ptr<TCampaign>(new TCampaign(_m_newOptions.m_type));
    if (_m_pCampaign.get() == NULL)
        throw TAllocationFailure();
    // Retail builds the reset options in registers before storing them (the
    // version store sinks below): a temporary options value assigned whole, not
    // two member stores (95.9%) or a snapshot local before them (98.2%).
    _m_version = _m_newOptions.m_version;
    _m_newOptions = TNewCampaignOptions(eCampaignVersionShadowOfDeath, kDefaultNewCampaignType);
    return TRUE;
}

VA(0x00414290, 0xfc)
void TCampaignDoc::Serialize(CArchive& ar)
{
    if (ar.IsStoring()) {
        saveCampaign(*_m_pCampaign, _m_version, ar.GetFile());
    } else {
        pair<auto_ptr<TCampaign>, int> loaded = loadCampaign(ar.GetFile());
        _m_pCampaign = loaded.first;
        _m_version = loaded.second;
    }
}

// The file-name split is repeated in exportScenarioMap; a file-static
// getFileName(pathName) for the two drops them 100 -> 96.55 and 90.79.
// FLAGGED FOR CLEANUP (accepted for 100%), 2026-12-07: the cursor's name
// `hourglass` and the split's `index` are fitted, not recovered. The body is
// the same under any names; the unwind funclet of the cursor, which the body
// never stores, names the frame offset of the function's first locals walked
// by name (docs/vc6/eh-cleanup.md, "A funclet's frame offset for an object
// the body never stores"), and only names that put 44 bytes of them ahead of
// the cursor give retail's [ebp-0x30] (MFC's `wait` gives [ebp-0x10]).
VA(0x00414390, 0x4a0)
auto_ptr<TCampaignScenarioMap> TCampaignDoc::loadScenarioMap(const CString& pathName)
{
    CWaitCursor hourglass;
    int index = pathName.ReverseFind('\\');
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

// The vtable slot at 0x488160 names this separate body after loadScenarioMap's
// final rethrow and alignment padding.
VA_COMPGEN(0x00414830, 0x1e, SCALAR_DELETING_DTOR, CFileException)

// FLAGGED FOR CLEANUP (accepted for 100%), 2026-12-07: the cursor's name
// `hourglass` is fitted, as in loadScenarioMap: it puts 36 bytes of locals
// ahead of the cursor in the name walk, and the cursor's unwind funclet at
// retail's [ebp-0x28] (MFC's `wait` gives [ebp-0x10]).
VA(0x00414890, 0x1c0)
void TCampaignDoc::exportScenarioMap(const TCampaignScenarioMap* pMap, const CString& pathName)
{
    CWaitCursor hourglass;
    const TGzDeflatedScenarioMap* pDeflatedMap = static_cast<const TGzDeflatedScenarioMap*>(pMap);
    int size = pDeflatedMap->getSize();
    const char* pData = pDeflatedMap->getData();
    int separator = pathName.ReverseFind('\\');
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

VA(0x00414a50, 0xa)
void TCampaignDoc::setVersion(int newVersion)
{
    _m_version = newVersion;
}

VA(0x00414a60, 0x7d)
void TCampaignDoc::DeleteContents()
{
    _m_pCampaign = auto_ptr<TCampaign>();
    CDocument::DeleteContents();
}

VA(0x00414ae0, 0x13)
BOOL TCampaignDoc::OnOpenDocument(LPCTSTR lpszPathName)
{
    if (!CDocument::OnOpenDocument(lpszPathName))
        return FALSE;
    return TRUE;
}

// TMapDoc::ReportSaveLoadException's shape: the failure's inline version
// getters and one message box after both prompts (VC6 duplicates it into
// each arm). Direct field reads load the format second (97.7%); getters
// with a message box per arm move the later registers (96.1%).
VA(0x00414b00, 0xda)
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

// The current-directory prefix is repeated in OnExportScenarioMaps; a
// file-static helper returning the string drops them 100 -> 87.74 and 85.20.
// FLAGGED FOR CLEANUP (accepted for 100%), 2026-12-07: the cursor's name
// `hourglass` and the locals `length` and `last` (here and in
// OnExportScenarioMaps) are fitted, not recovered; the returned length kept
// in a DWORD is the map editor's getAutosavePathName idiom. They leave the
// body as it is; walked by name ahead of the cursor, which the body never
// stores, they put its unwind funclet at retail's [ebp-0xc], not [ebp-0x4]
// (docs/vc6/eh-cleanup.md). A buffer pointer local instead of `length`
// moves OnExportScenarioMaps' registers (99.46%).
VA(0x00414be0, 0x1b0)
void TCampaignDoc::OnRefreshScenarioMaps()
{
    CWaitCursor hourglass;
    CString directory;
    DWORD length = GetCurrentDirectory(MAX_PATH + 1, directory.GetBuffer(MAX_PATH));
    directory.ReleaseBuffer();
    int last = directory.GetLength() - 1;
    if (directory[last] != '\\')
        directory += '\\';
    for (unsigned int scenario = 0; scenario < getNumRegions(_m_pCampaign->getMapTraits()); scenario++) {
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

VA(0x00414d90, 0x1d9)
void TCampaignDoc::OnExportScenarioMaps()
{
    CWaitCursor hourglass;
    CString directory;
    DWORD length = GetCurrentDirectory(MAX_PATH + 1, directory.GetBuffer(MAX_PATH));
    directory.ReleaseBuffer();
    int last = directory.GetLength() - 1;
    if (directory[last] != '\\')
        directory += '\\';
    for (unsigned int scenario = 0; scenario < getNumRegions(_m_pCampaign->getMapTraits()); scenario++) {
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

VA(0x00414f70, 0x122)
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

VA(0x004150f0, 0x1eb)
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

VA(0x00415330, 0x36a)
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

// OnImportText calls this retained default constructor. Retail clears the
// ios_base::_Stdstr at +0x24, then installs basic_ios<char>'s vtable.
VA_COMPGEN(0x00415870, 0x10, CLASS_CTOR, basic_ios)

// Retail retains this unreferenced owning-pointer destructor beside the
// operator-> that the document's scenario-map refresh calls.
VA_COMPGEN(0x00415bf0, 0x20, IMPLICIT_DTOR, TCampaign_auto_ptr)
