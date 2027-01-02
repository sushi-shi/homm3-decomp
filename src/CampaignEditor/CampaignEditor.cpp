// CampaignEditor.cpp - the campaign editor application: its splash window,
// the opening of campaigns, and about box. Startup opens the resource manager
// on the installed game's Data directory and loads the editor's text and trait
// tables.
#include "CampaignEditor/common.h"

#include <stdio.h>

#include <filesystem>
#include <optional>

#include "campaignmap.h"
#include "campaignmovie.h"
#include "campaignmusic.h"
#include "herodefs.h"
#include "herotraits.h"
#include "resourcemanager.h"
#include "spelldefs.h"
#include "sskilltraits.h"
#include "messages.h"
#include "Editor/GameResource.h"
#include "Editor/Player.h"
#include "Editor/SplashWnd.h"
#include "CampaignEditor/CampaignEditor.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/CampaignFile.h"
#include "CampaignEditor/Hero.h"
#include "CampaignEditor/Resources.h"
#include "CampaignEditor/Town.h"
#include "CampaignEditor/resource.h"
#include "Dialogs/Layout.h"
#include "Dialogs/WindowPainter.h"
#include "Platform/File.h"
#include "Platform/Folder.h"
#include "Platform/Notice.h"
#include "Platform/Program.h"
#include "Platform/Report.h"

bool InitializeArtifactTraitsTable();
bool InitializeCreatureTypeTraitsTable();

namespace {
// The version that the original's program has in its resources.
const char kProductVersion[] = "3.00";

const char kRecentFilesKey[] = "SOFTWARE\\New World Computing\\Heroes of Might and Magic® III Campaign Editor\\Recent File List";

// The original's window was no larger than the campaign map, 456 by 600
// pixels. Here the dialogs open inside the window, so it has room for the
// scenario properties sheet too.
enum { kWindowWidth = 900, kWindowHeight = 740 };
const char kWindowTitle[] = "Heroes of Might and Magic III Campaign Editor";

class CAboutDlg : public dialogs::Dialog {
public:
    explicit CAboutDlg(const editorresources::Icon& icon);

    enum { IDD = IDD_ABOUTBOX };

protected:
    void onInit() override;

private:
    const editorresources::Icon& _m_icon;
};

utf8::Text getFatalErrorText(const exception& e)
{
    return utf8::Text(kCampaignEditorResources.string(IDS_FATAL_ERROR)) + "\n\n" + utf8::View::parse(e.what());
}
}

TResourceManagerSession::TResourceManagerSession()
{
    ResourceManager::SetPath("Data\\");
    if (!ResourceManager::Open(false, true, NULL))
        throw TRuntimeError("The archives of the installed Heroes III Complete, such as Data/H3bitmap.lod, "
                            "are missing or damaged.");
    // The editor draws with 5 bits for each of red, green and blue.
    ResourceManager::SetPixelFormat(0x7c00, 0x03e0, 0x001f);
    SText::initialize();
}

TResourceManagerSession::~TResourceManagerSession()
{
    ResourceManager::Close();
}

void InitializeTraitsTables()
{
    if (!InitializeCampaignMapTraitsTable())
        throw TRuntimeError();
    if (!InitializeCampaignMusicTraitsTable())
        throw TRuntimeError();
    if (!InitializeCampaignMovieTraitsTable())
        throw TRuntimeError();
    InitializePlayerTraitsTable();
    InitializeArtifactTraitsTable();
    InitializeCreatureTypeTraitsTable();
    InitializeSpellTraitsTable();
    InitializePrimarySkillTraitsTable();
    InitializeSSkillTraitsTable();
    InitializeSkillMasteryTraitsTable();
    InitializeHeroClassTraitsTable();
    InitializeHeroTraitsTable();
    InitializeTownTypeTraitsTable();
    InitializeGameResourceTypeTraitsTable();
}

TEditorPictures::TEditorPictures()
{
    const auto result = editorresources::installedPictures(editorresources::campaignEditorProgram());
    if (const auto* problem = get_if<editorresources::Problem>(&result)) {
        platform::noteOnce("campaign editor's pictures", problem->text.c_str());
        return;
    }
    const auto& pictures = get<editorresources::EditorPictures>(result);
    m_toolBar = pictures.toolbars.at(IDR_MAINFRAME);
    m_splash = pictures.bitmaps.at(IDB_SPLASH);
    m_icon = pictures.icons.at(IDR_MAINFRAME);
}

TCampaignEditorApp::TCampaignEditorApp(const TEditorPictures& pictures)
    : _m_icon(pictures.m_icon), _m_recentFiles(kRecentFilesKey), _m_document(&_m_recentFiles),
      _m_mainFrame(this, &_m_document, pictures.m_toolBar)
{
    onCommand(ID_APP_ABOUT, &TCampaignEditorApp::OnAppAbout);
    onCommand(ID_FILE_NEW, &TCampaignEditorApp::OnFileNew);
    onCommand(ID_FILE_OPEN, &TCampaignEditorApp::OnFileOpen);
    onCommands(ID_FILE_MRU_FILE1, ID_FILE_MRU_FILE1 + TRecentFiles::kMaxFiles - 1, &TCampaignEditorApp::OnOpenRecentFile);
    onStates(ID_FILE_MRU_FILE1, ID_FILE_MRU_FILE1 + TRecentFiles::kMaxFiles - 1,
             &TCampaignEditorApp::OnUpdateRecentFileMenu);
    _m_mainFrame.addTarget(*this);
    _m_document.setView(&_m_mainFrame.getView());
    _m_mainFrame.getView().OnInitialUpdate();
}

void TCampaignEditorApp::_newDocument()
{
    _m_document.OnNewDocument();
    _m_mainFrame.getView().OnInitialUpdate();
}

// The campaign that is open already stays as it is, unless its file is another
// one now.
//
// Retail bug: Cancel at the question whether to save the open campaign does not
// end it, nor does a file that cannot be opened. The editor then opens a new
// campaign. It asks a second time if there are changes, and only Cancel keeps
// the campaign.
bool TCampaignEditorApp::OpenDocumentFile(const utf8::Text& pathName)
{
    const bool bReplaced = dialogs::wasReplaced(platform::systemPathOf(pathName));
    if (platform::isSameFile(pathName.c_str(), _m_document.GetPathName().c_str()) && !bReplaced)
        return true;
    if (!_m_document.SaveModified() || !_m_document.OnOpenDocument(pathName)) {
#if HOMM3_FIX_BUGS
        return false;
#else
        if (!_m_document.SaveModified())
            return false;
        _newDocument();
        return true;
#endif
    }
    _m_document.SetPathName(pathName);
    _m_document.setFolderOf(pathName);
    _m_mainFrame.getView().OnInitialUpdate();
    return true;
}

void TCampaignEditorApp::OnFileNew()
{
    _m_document.setBNewCampaign(true);
    if (_m_document.SaveModified())
        _newDocument();
}

// Retail bug: The question for the file changes the folder of the scenario maps,
// even if the campaign then does not change.
void TCampaignEditorApp::OnFileOpen()
{
    const optional<utf8::Text> pathName = _m_document.promptCampaignFileName(dialogs::FileQuestion::Purpose::Open, "");
    if (!pathName)
        return;
#if !HOMM3_FIX_BUGS
    _m_document.setFolderOf(*pathName);
#endif
    OpenDocumentFile(*pathName);
}

// Retail bug: A file that is gone stays in the list. One that the player chose
// and then decided not to open leaves it.
void TCampaignEditorApp::OnOpenRecentFile(i32 id)
{
    const utf8::Text pathName = _m_recentFiles.getFiles()[id - ID_FILE_MRU_FILE1];
    bool bRemove = !OpenDocumentFile(pathName);
#if HOMM3_FIX_BUGS
    bRemove = !platform::fileExists(pathName.c_str());
#endif
    if (bRemove)
        _m_recentFiles.remove(pathName);
}

void TCampaignEditorApp::OnUpdateRecentFileMenu(i32 id, dialogs::CommandState& state)
{
    _m_recentFiles.showItem(id - ID_FILE_MRU_FILE1, _m_document.getFolderToSave(), state);
}

CAboutDlg::CAboutDlg(const editorresources::Icon& icon) : Dialog(CAboutDlg::IDD), _m_icon(icon)
{
}

void CAboutDlg::onInit()
{
    setText(kAboutBoxCaptionStr);
    control(IDOK).setText(kOKStr);
    control(IDC_ABOUT_TITLE_STATIC).setText(kAppTitleStr);
    control(IDC_ABOUT_VERSION_STATIC).setText(language::FormatText(kVersionFmtStr, kProductVersion));
    control(IDC_ABOUT_BUILD_STATIC).setText(kReleaseBuildStr);
    control(IDC_ABOUT_COPYRIGHT_STATIC).setText(kCopyrightStr);
    showIcon(get<dialogs::Picture>(IDC_STATIC), _m_icon);
    Dialog::onInit();
}

void TCampaignEditorApp::OnAppAbout()
{
    CAboutDlg(_m_icon).run();
}

// The editor from its start to its end, on a window that is open. picture is
// the file for a picture of the window, which then closes at once.
static void run(dialogs::WindowPainter& painter, const utf8::Text& campaign, const utf8::Text& picture)
{
    const TResourceManagerSession resourceManager;
    dialogs::Desktop& desktop = dialogs::Desktop::current();
    dialogs::Desktop::Words words;
    words.ok = kOKStr;
    words.cancel = kCancelStr;
    words.replace = kFileExistsFmtStr;
    desktop.setWords(words);
    const TEditorPictures pictures;
    painter.setIcon(pictures.m_icon);
    TSplashWnd splash(pictures.m_splash);
    InitializeTraitsTables();
    TCampaignEditorApp app(pictures);
    splash.close(IDOK);
    // Nobody may be there to answer the message of a file that does not open:
    // the program ends with it instead.
    if (!campaign.empty() && !picture.empty())
        loadCampaignFile(campaign);
    if (!campaign.empty())
        app.OpenDocumentFile(campaign);
    if (picture.empty()) {
        app.Run();
        return;
    }
    // Dear ImGui is done with a new window after a few pictures, and the map
    // gets its room after the first.
    for (i32 count = 0; count < 4; ++count)
        desktop.frame();
    if (!painter.savePicture(picture))
        throw TRuntimeError("cannot write " + picture);
}

// heroes3-campaign-editor [campaign.h3c] [--save-picture FILE.png]
// Of several campaigns the first is opened.
i32 PLATFORM_CALL EditorMain(const vector<utf8::Text>& arguments)
{
    utf8::Text campaign;
    utf8::Text picture;
    for (size_t i = 0; i < arguments.size(); ++i) {
        if (arguments[i] == "--save-picture" && i + 1 < arguments.size())
            picture = arguments[++i];
        else if (campaign.empty())
            campaign = platform::gamePathOf(
                utf8::Text::fromBytes(filesystem::absolute(filesystem::u8path(arguments[i].bytes())).lexically_normal().u8string()));
    }
    try {
        const unique_ptr<dialogs::WindowPainter> pPainter =
            dialogs::openWindow(kWindowTitle, { kWindowWidth, kWindowHeight },
                                dialogs::roomForDialogs(kCampaignEditorResources));
        const dialogs::Desktop desktop(*pPainter, kCampaignEditorResources);
        try {
            run(*pPainter, campaign, picture);
            return 0;
        } catch (const exception& e) {
            if (!picture.empty())
                throw;
            dialogs::messageBox(getFatalErrorText(e), kWindowTitle, dialogs::Buttons::OK, dialogs::Sign::Error);
        }
    } catch (const exception& e) {
        if (picture.empty())
            platform::showNotice(NULL, getFatalErrorText(e).c_str(), kWindowTitle, platform::noticeError);
        else
            fprintf(stderr, "%s\n", getFatalErrorText(e).c_str());
    }
    return 1;
}
