#include <algorithm>
#include <direct.h>
#include <io.h>

#include "customcampaignwindow.h"

#include "bitmap816.h"
#include "border.h"
#include "button.h"
#include "campaignbrief.h"
#include "customcampaign.h"
#include "game.h"
#include "kbwin.h"
#include "misc.h"
#include "slider.h"
#include "terrain.h"
#include "textscroller.h"
#include "textwdgt.h"
#include "winmgr.h"

static int customCampaignBeginHandler(message& msg);
static int customCampaignBackHandler(message& msg);
static void customCampaignSliderHandler(int state, heroWindow* window);

// The window's widget ids run from 200 for the frame, title, two
// buttons and selected-name text (the slider takes the next one), while
// the eighteen list rows use the fixed 100.. / 118.. ranges
// OnWidgetDeselect decodes.
t_custom_campaign_window::t_custom_campaign_window()
    : CHeroWindowEx(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0)
{
    int widgetId = 200;

    bitmapBorder* border = new bitmapBorder(
        0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, widgetId++,
        "CamCust.pcx",
        0x800);
    Widgets.push_back(border);
    border->borderBitmap->Draw(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT,
                          gpWindowManager->screenBitmap, 0, 0, false);

    textWidget* title = new textWidget(
        25, 23, 366, 22,
        "Select a Campaign",
        "medfont.fnt", font::HEADING_HIGHLIGHT, widgetId++,
        font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(title);

    type_func_button* beginButton = new type_func_button(
        414, 535, 166, 40, widgetId++,
        "scnrbeg.def",
        customCampaignBeginHandler, 0, 1);
    Widgets.push_back(beginButton);

    type_func_button* backButton = new type_func_button(
        584, 535, 166, 40, widgetId++,
        "scnrback.def",
        customCampaignBackHandler, 0, 1);
    backButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(backButton);

    m_selectedName = new textWidget(422, 46, 324, 30, "", "bigfont.fnt",
                                  font::HEADING_HIGHLIGHT, widgetId++,
                                  font::LEFT_JUSTIFIED, 0, 8);
    Widgets.push_back(m_selectedName);

    m_description = new type_text_scroller("", 423, 107, 323, 393,
                                         "smalfont.fnt", font::WHITE,
                                         slider::BLUE);
    Widgets.push_back(m_description);

    for (int i = 0; i < CAMPAIGN_LIST_ROWS; i++) {
        m_nameWidgets[i] = new textWidget(58, 122 + i * 25, 317, 25, "",
                                        "smalfont.fnt", font::WHITE, 100 + i,
                                        font::CENTER_JUSTIFIED, 0, 8);
        m_nameWidgets[i]->hide();
        Widgets.push_back(m_nameWidgets[i]);
        m_countWidgets[i] = new textWidget(26, 122 + i * 25, 30, 23, "",
                                         "smalfont.fnt", font::WHITE, 118 + i,
                                         font::RIGHT_JUSTIFIED, 0, 8);
        m_countWidgets[i]->hide();
        Widgets.push_back(m_countWidgets[i]);
    }

    m_campaignSlider = new slider(376, 92, 16, 480, widgetId, 2,
                                customCampaignSliderHandler, slider::BLUE,
                                CAMPAIGN_LIST_ROWS, false);
    m_campaignSlider->hide();
    Widgets.push_back(m_campaignSlider);

    m_firstVisible = 0;
    m_selected = 0;
    AddWidgetsToMessageStream();
    loadCampaignList();
    m_lastClickTime = GameTime::Get();
}

t_custom_campaign_window::~t_custom_campaign_window()
{
    for (unsigned i = 0; i < m_campaignHeaders.size(); i++) {
        if (m_campaignHeaders[i])
            delete m_campaignHeaders[i];
    }
    delete_widgets();
}

void t_custom_campaign_window::loadCampaignList()
{
    char currentDirectory[100];
    _finddata_t fileInfo;
    TCampaignBrief::CampaignHeaderStruct* header;

    _getcwd(currentDirectory, sizeof(currentDirectory));
    chdir("Maps");
    _getcwd(currentDirectory, sizeof(currentDirectory));
    long findHandle = _findfirst(
        "*.h3c", &fileInfo);
    chdir("..");
    _getcwd(currentDirectory, sizeof(currentDirectory));
    if (findHandle == -1)
        return;

    do {
        header = new TCampaignBrief::CampaignHeaderStruct(fileInfo.name);
        _getcwd(currentDirectory, sizeof(currentDirectory));
        if (!header->load()) {
            delete header;
        } else if (header->getNumMaps() == 0) {
            header->freeData();
            delete header;
        } else {
            header->freeData();
            m_campaignHeaders.push_back(header);
        }
        _getcwd(currentDirectory, sizeof(currentDirectory));
    } while (_findnext(findHandle, &fileInfo) == 0);
    _findclose(findHandle);
    _getcwd(currentDirectory, sizeof(currentDirectory));

    std::sort(m_campaignHeaders.begin(), m_campaignHeaders.end(),
              CampaignHeaderPointerLess());
    if (m_campaignHeaders.size() > CAMPAIGN_LIST_ROWS) {
        m_campaignSlider->show();
        m_campaignSlider->SetResolution(
            m_campaignHeaders.size() - (CAMPAIGN_LIST_ROWS - 1));
    }
    updateList();
}

bool CampaignHeaderPointerLess::operator()(
    TCampaignBrief::CampaignHeaderStruct* left,
    TCampaignBrief::CampaignHeaderStruct* right) const
{
    return left->getCampaignName() < right->getCampaignName();
}

// Refreshes the eighteen visible rows from the scroll origin,
// highlights the selected one, hides the rows past the end of the list,
// and mirrors the selection into the name text and the description
// scroller.
void t_custom_campaign_window::updateList()
{
    int i;

    for (i = 0; i < CAMPAIGN_LIST_ROWS
                && i < m_campaignHeaders.size() + m_firstVisible; i++) {
        TCampaignBrief::CampaignHeaderStruct* const header =
            m_campaignHeaders[m_firstVisible + i];
        m_nameWidgets[i]->SetText(header->getCampaignName().c_str());
        m_countWidgets[i]->SetText(
            format_string("%i",
                          header->getNumMaps()).c_str());
        if (i == m_selected) {
            m_nameWidgets[i]->SetColor(font::WHITE_HIGHLIGHT);
            m_countWidgets[i]->SetColor(font::WHITE_HIGHLIGHT);
        } else {
            // Both arms give the map count the highlight colour.
            m_nameWidgets[i]->SetColor(font::WHITE);
            m_countWidgets[i]->SetColor(font::WHITE_HIGHLIGHT);
        }
        m_nameWidgets[i]->show();
        m_countWidgets[i]->show();
    }
    for (; i < CAMPAIGN_LIST_ROWS; i++) {
        m_nameWidgets[i]->hide();
        m_countWidgets[i]->hide();
    }

    int index = m_selected + m_firstVisible;
    if (index >= m_campaignHeaders.size()) {
        m_description->setText("");
    } else {
        TCampaignBrief::CampaignHeaderStruct* header = m_campaignHeaders[index];
        m_selectedName->SetText(header->getCampaignName().c_str());
        m_description->setText(header->getCampaignDescription().c_str());
    }
}

int t_custom_campaign_window::OnWidgetDeselect(int id, bool& exitFlag)
{
    if (id < 100 || id > 135)
        return 0;

    int row;
    if (id >= 118)
        row = id - 118;
    else
        row = id - 100;
    m_selected = row;

    if (GameTime::ElapsedSince(m_lastClickTime) < 400) {
        if (acceptSelection()) {
            exitFlag = true;
            gpWindowManager->dialogReturn = 1;
            return 1;
        }
    }
    m_lastClickTime = GameTime::Get();
    updateList();
    DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    return 1;
}

// The campaign ordinal 20 is the custom-campaign slot select_campaign
// reserves for a file chosen here.
bool t_custom_campaign_window::acceptSelection()
{
    int index = m_selected + m_firstVisible;
    if (index >= m_campaignHeaders.size())
        return false;
    gpGame->sCampaign.selectCampaign(
        20, m_campaignHeaders[index]->getFileName().c_str());
    return true;
}

std::string TCampaignBrief::CampaignHeaderStruct::getFileName() const
{
    return m_fileName;
}

// The Begin button accepts the selection and closes the modal loop with
// codeY 1; the Back button closes it with codeY 0.
static int customCampaignBeginHandler(message& msg)
{
    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        if (static_cast<t_custom_campaign_window*>(msg.window)
                ->acceptSelection()) {
            msg.id = MESSAGE_WIDGET;
            msg.codeY = 1;
            msg.codeX = widget::WIDGET_END_DIALOG;
            return MESSAGE_DISPATCH_FORWARD;
        }
    }
    return 0;
}

static int customCampaignBackHandler(message& msg)
{
    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        msg.id = MESSAGE_WIDGET;
        msg.codeY = 0;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

static void customCampaignSliderHandler(int state, heroWindow* window)
{
    t_custom_campaign_window* campaignWindow =
        static_cast<t_custom_campaign_window*>(window);
    campaignWindow->m_firstVisible = state;
    campaignWindow->updateList();
    campaignWindow->DrawWindow(true,
        heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}
