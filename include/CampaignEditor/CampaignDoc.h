// The campaign document: the campaign being edited, the campaign version
// that decides the file version it is written with, and what File New
// asked for.
#ifndef HOMM3_CAMPAIGN_EDITOR_CAMPAIGNDOC_H
#define HOMM3_CAMPAIGN_EDITOR_CAMPAIGNDOC_H

#include <memory>

#include "fixed_ints.h"
#include "CampaignEditor/Campaign.h"

// A file that is not a campaign file.
class TCampaignDocLoadFailure : public CException {
    DECLARE_DYNAMIC(TCampaignDocLoadFailure)

public:
    explicit TCampaignDocLoadFailure(BOOL bAutoDelete = TRUE) : CException(bAutoDelete) {}
};

// A campaign file of a version the editor does not read.
class TCampaignDocInvalidFileVersion : public TCampaignDocLoadFailure {
    DECLARE_DYNAMIC(TCampaignDocInvalidFileVersion)

public:
    TCampaignDocInvalidFileVersion(i32 fileVersion, i32 currentVersion)
        : _m_fileVersion(fileVersion), _m_currentVersion(currentVersion) {}

    i32 getFileVersion() const { return _m_fileVersion; }
    i32 getCurrentVersion() const { return _m_currentVersion; }

private:
    i32 _m_fileVersion;
    i32 _m_currentVersion;
};

class TCampaignDoc : public CDocument {
protected:
    TCampaignDoc();
    DECLARE_DYNCREATE(TCampaignDoc)

public:
    virtual ~TCampaignDoc();

    TCampaign* getCampaign() const { return _m_pCampaign.get(); }
    i32 getVersion() const { return _m_version; }
    void setVersion(i32 newVersion);
    // File New on an open document: SaveModified asks for the new
    // campaign's map (the document template sets it).
    void setBNewCampaign(bool bNewCampaign) { _m_bNewCampaign = bNewCampaign; }

    virtual BOOL OnNewDocument();
    virtual void Serialize(CArchive& ar);
    virtual void DeleteContents();
    virtual BOOL OnOpenDocument(LPCTSTR lpszPathName);
    virtual void ReportSaveLoadException(LPCTSTR lpszPathName, CException* e, BOOL bSaving, UINT nIDPDefault);
    virtual BOOL SaveModified();

    std::auto_ptr<TCampaignScenarioMap> loadScenarioMap(const CString& pathName);
    void exportScenarioMap(const TCampaignScenarioMap* pMap, const CString& pathName);

protected:
    afx_msg void OnRefreshScenarioMaps();
    afx_msg void OnExportScenarioMaps();
    afx_msg void OnExportText();
    afx_msg void OnImportText();
    DECLARE_MESSAGE_MAP()

private:
    std::auto_ptr<TCampaign> _m_pCampaign;
    i32 _m_version;
    bool _m_bNewCampaign;
    // What File New asked for: the campaign version and type the next new
    // document gets. OnNewDocument resets it by assigning a temporary.
    struct TNewCampaignOptions {
        TNewCampaignOptions(i32 version, i32 type) : m_version(version), m_type(type) {}

        i32 m_version;
        i32 m_type;
    };
    TNewCampaignOptions _m_newOptions;
};

#endif
