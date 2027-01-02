// The campaign editor's files, by path or in memory: campaigns (*.h3c), the
// map file of one scenario, and the texts of a campaign for a translator.
// A path is a game path (Platform/File.h), and a failure with the file itself
// is a TFileFailure. A version is a TCampaignVersion.
#ifndef HOMM3_CAMPAIGN_EDITOR_CAMPAIGNFILE_H
#define HOMM3_CAMPAIGN_EDITOR_CAMPAIGNFILE_H

#include <memory>
#include <streambuf>
#include "Platform/Utf8.h"
#include <utility>

#include "fixed_ints.h"
#include "exceptions.h"
#include "CampaignEditor/Campaign.h"
#include "Editor/WholeFile.h"

// A file that is not a campaign file. what() is the editor's own message.
class TCampaignDocLoadFailure : public TRuntimeError {
public:
    TCampaignDocLoadFailure();
    // One of its maps cannot be a scenario. The editor first shows why
    // (getCreateFailureText).
    explicit TCampaignDocLoadFailure(const utf8::Text& mapFailureText);

    const utf8::Text& getMapFailureText() const { return _m_mapFailureText; }

protected:
    TCampaignDocLoadFailure(const utf8::Text& message, const utf8::Text& mapFailureText)
        : TRuntimeError(message), _m_mapFailureText(mapFailureText) {}

private:
    utf8::Text _m_mapFailureText;
};

// A campaign file of a version the editor does not read.
class TCampaignDocInvalidFileVersion : public TCampaignDocLoadFailure {
public:
    TCampaignDocInvalidFileVersion(i32 fileVersion, i32 currentVersion);

    i32 getFileVersion() const { return _m_fileVersion; }
    i32 getCurrentVersion() const { return _m_currentVersion; }

private:
    i32 _m_fileVersion;
    i32 _m_currentVersion;
};

// The campaign and its version. Throws TCampaignDocLoadFailure. For a member
// of an archive or other bytes, give a std::stringbuf over them.
std::pair<TCampaign, i32> loadCampaign(std::streambuf* pStreamBuf, const textimport::Map& text);
void saveCampaign(const TCampaign& campaign, i32 version, std::streambuf* pStreamBuf);

// The same with a file on disk. These also throw TFileFailure.
std::pair<TCampaign, i32> loadCampaignFile(const utf8::Text& pathName);
void saveCampaignFile(const TCampaign& campaign, i32 version, const utf8::Text& pathName);

// A map file to become a scenario of a campaign of the version. Throws
// TFileFailure, or TCampaignScenarioMap::TCreateFailure if the map cannot be
// a scenario.
std::auto_ptr<TCampaignScenarioMap> loadScenarioMap(const utf8::Text& pathName, i32 campaignVersion);
// Write the map as the campaign holds it: the file it was imported from.
void exportScenarioMap(const TCampaignScenarioMap* pMap, const utf8::Text& pathName);

// The campaign's texts (docs/formats/editor-text.md). A text file has the
// line ends of Windows on every system; either kind is read. importTextFile
// throws TCampaign::TImportTextFailure and then leaves the campaign as it was.
void exportTextFile(const TCampaign& campaign, i32 version, const utf8::Text& pathName);
void importTextFile(TCampaign* pCampaign, i32 version, const utf8::Text& pathName);

// What the editor says of a map file that cannot be a scenario.
utf8::Text getCreateFailureText(const utf8::Text& fileName, const TCampaignScenarioMap::TCreateFailure& failure);

#endif
