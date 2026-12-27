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
#include "Editor/FormattedStdString.h"
#include "Editor/GameResource.h"
#include "Editor/Player.h"
#include "CampaignEditor/CampaignEditor.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/CampaignFile.h"
#include "CampaignEditor/Hero.h"
#include "CampaignEditor/Resources.h"
#include "CampaignEditor/Town.h"
#include "CampaignEditor/resource.h"
#include "Dialogs/WindowPainter.h"
#include "Platform/File.h"
#include "Platform/Notice.h"
#include "Platform/Program.h"
#include "Platform/Report.h"

bool InitializeArtifactTraitsTable();
bool InitializeCreatureTypeTraitsTable();

namespace {
// The version that the original's program has in its resources.
const char kProductVersion[] = "3.00";

const char kRecentFilesKey[] = "SOFTWARE\\New World Computing\\Heroes of Might and Magic\xae III Campaign Editor\\Recent File List";

// The original's window was no larger than the campaign map, 456 by 600
// pixels. Here the dialogs open inside the window, so it has room for the
// scenario properties sheet too.
enum { kWindowWidth = 900, kWindowHeight = 740 };
const char kWindowTitle[] = "Heroes of Might and Magic III Campaign Editor";

const dialogs::DialogTemplate kSplash = { 0, "TSplashWnd", 0, 0, dialogs::kNoTitle, "", {} };

// The splash picture alone, while the editor starts.
class TSplashWnd : public dialogs::Dialog {
public:
    explicit TSplashWnd(const dialogs::Image& picture) : Dialog(kSplash)
    {
        const dialogs::Rect rect = { 0, 0, picture.width, picture.height };
        dialogs::Control& control = adopt(dialogs::makeControl({ dialogs::Kind::Picture, IDC_STATIC, {}, 0, "" }));
        control.setRect(rect);
        static_cast<dialogs::Picture&>(control).setImage(picture);
        setRect(rect);
    }
};

class CAboutDlg : public dialogs::Dialog {
public:
    explicit CAboutDlg(const dialogs::Image& icon);

    enum { IDD = IDD_ABOUTBOX };

protected:
    void onInit() override;

private:
    const dialogs::Image& _m_icon;
};

dialogs::Image imageOf(const editorresources::Picture& picture)
{
    return { picture.width, picture.height, picture.pixels };
}

string getFatalErrorText(const exception& e)
{
    return string(kCampaignEditorResources.string(IDS_FATAL_ERROR)) + "\n\n" + e.what();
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
    m_toolBar = imageOf(pictures.toolbars.at(IDR_MAINFRAME));
    m_splash = imageOf(pictures.bitmaps.at(IDB_SPLASH));
    // Its sizes are 16, 32, 48 and 64 pixels.
    m_icon = imageOf(pictures.icons.at(IDR_MAINFRAME).at(2));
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

bool TCampaignEditorApp::OpenDocumentFile(const string& pathName)
{
    // The campaign that is open already stays as it is.
    if (pathName == _m_document.GetPathName())
        return true;
    if (!_m_document.SaveModified()) {
        // Retail bug: Cancel does not end it. The editor asks a second time
        // whether to save the campaign, and opens a new one unless the player
        // cancels that too.
        if (!_m_document.SaveModified())
            return false;
        _newDocument();
        return true;
    }
    if (!_m_document.OnOpenDocument(pathName)) {
        _newDocument();
        return true;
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

void TCampaignEditorApp::OnFileOpen()
{
    const optional<string> pathName = _m_document.promptCampaignFileName(dialogs::FileQuestion::Purpose::Open, "");
    if (!pathName)
        return;
    _m_document.setFolderOf(*pathName);
    OpenDocumentFile(*pathName);
}

// Retail bug: a file that cannot be opened stays in the list. One that the
// player chose and then decided not to open leaves it.
void TCampaignEditorApp::OnOpenRecentFile(i32 id)
{
    const i32 index = id - ID_FILE_MRU_FILE1;
    const string pathName = _m_recentFiles.getFiles()[index];
    if (!OpenDocumentFile(pathName))
        _m_recentFiles.remove(index);
}

// The files are "1 Gem.h3c" and so on. Without any, the item of the first one
// has its own words and cannot be chosen.
void TCampaignEditorApp::OnUpdateRecentFileMenu(i32 id, dialogs::CommandState& state)
{
    const u32 index = id - ID_FILE_MRU_FILE1;
    const vector<string>& files = _m_recentFiles.getFiles();
    state.enabled = index < files.size();
    if (state.enabled)
        state.text = "&" + to_string(index + 1) + " " + _m_recentFiles.getDisplayName(index, _m_document.getFolder());
    else
        state.hidden = index > 0;
}

CAboutDlg::CAboutDlg(const dialogs::Image& icon) : Dialog(CAboutDlg::IDD), _m_icon(icon)
{
}

void CAboutDlg::onInit()
{
    setText(kAboutBoxCaptionStr);
    control(IDOK).setText(kOKStr);
    control(IDC_ABOUT_TITLE_STATIC).setText(kAppTitleStr);
    control(IDC_ABOUT_VERSION_STATIC).setText(TFormattedStdString(kVersionFmtStr, kProductVersion));
    control(IDC_ABOUT_BUILD_STATIC).setText(kReleaseBuildStr);
    control(IDC_ABOUT_COPYRIGHT_STATIC).setText(kCopyrightStr);
    dialogs::Picture& icon = get<dialogs::Picture>(IDC_STATIC);
    icon.setRect({ icon.rect().x, icon.rect().y, _m_icon.width, _m_icon.height });
    icon.setImage(_m_icon);
    Dialog::onInit();
}

void TCampaignEditorApp::OnAppAbout()
{
    CAboutDlg(_m_icon).run();
}

// The editor from its start to its end, on a window that is open. picture is
// the file for a picture of the window, which then closes at once.
static void run(dialogs::WindowPainter& painter, const string& campaign, const string& picture)
{
    const TResourceManagerSession resourceManager;
    dialogs::Desktop& desktop = dialogs::Desktop::current();
    dialogs::Desktop::Words words;
    words.ok = kOKStr;
    words.cancel = kCancelStr;
    words.replace = kFileExistsFmtStr;
    desktop.setWords(words);
    const TEditorPictures pictures;
    TSplashWnd splash(pictures.m_splash);
    if (!pictures.m_splash.pixels.empty()) {
        painter.setIcon(pictures.m_icon);
        splash.open();
        desktop.refresh();
    }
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
    // Dear ImGui is done with a new window after a few pictures.
    for (i32 count = 0; count < 4; ++count)
        desktop.refresh();
    if (!painter.savePicture(picture))
        throw TRuntimeError("cannot write " + picture);
}

// h3ccmped [campaign.h3c] [--save-picture FILE.png]
i32 PLATFORM_CALL EditorMain(const vector<string>& arguments)
{
    string campaign;
    string picture;
    for (size_t i = 0; i < arguments.size(); ++i) {
        if (arguments[i] == "--save-picture" && i + 1 < arguments.size())
            picture = arguments[++i];
        else
            campaign = platform::gamePathOf(filesystem::absolute(filesystem::u8path(arguments[i])).u8string());
    }
    try {
        const unique_ptr<dialogs::WindowPainter> pPainter =
            dialogs::openWindow(kWindowTitle, kWindowWidth, kWindowHeight);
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
