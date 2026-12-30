// The custom campaign chooser reads the headers of *.h3c files in Maps.

#include <algorithm>
#include <direct.h>
#include <io.h>

#include "window.h"
#include "button.h"
#include "customcampaignwindow.h"

#include "bitmap816.h"
#include "border.h"
#include "customcampaign.h"
#include "game.h"
#include "hdtext.h"
#include "inputmgr.h"
#include "kbwin.h"
#include "misc.h"
#include "original_sort.h"
#include "resourcemanager.h"
#include "screengeometry.h"
#include "slider.h"
#include "terrain.h"
#include "textscroller.h"
#include "textwdgt.h"
#include "winfile.h"
#include "winmgr.h"

// Clicking either column selects the same visible row. The slider
// moves the first header shown and keeps the selected row in place.
//
//                 Widget IDs              Index in m_campaignHeaders
//              +------+-------+
//              | Maps | Name  |
//      row  0  | 118  | 100   | ------->  m_firstVisible
//      row  1  | 119  | 101   | ------->  m_firstVisible + 1
//              |  ..  |  ..   |
//      row 17  | 135  | 117   | ------->  m_firstVisible + 17
//              +------+-------+
// On the high-resolution interface, with HD's picture of the screen, the
// window is a popup of 773 x 587 with a shadow, 12 pixels right of and 4
// below the canvas's corner; the buttons and the list sit a little
// higher and further left to fit it.
enum ECustomCampaignLayout {
    HD_WINDOW_X = 12,
    HD_WINDOW_Y = 4,
    HD_WINDOW_WIDTH = 773,
    HD_WINDOW_HEIGHT = 587,
    BUTTONS_Y = 535,
    HD_BUTTONS_Y = 528,
    SCENARIO_BUTTON_WIDTH = 166,
    SCENARIO_BUTTON_HEIGHT = 40
};

static bool UsesHDCampaignLayout()
{
    return gScreen.highResolutionLayout
        && ResourceManager::FindOverrideFile("hd_camcu.bmp") != NULL;
}

t_custom_campaign_window::t_custom_campaign_window()
    : CHeroWindowEx(gScreen.originX, gScreen.originY, LAYOUT_WIDTH,
                    LAYOUT_HEIGHT, NORMAL)
{
    i32 widgetId = 200;
    const bool hdLayout = UsesHDCampaignLayout();
    if (hdLayout) {
        x += HD_WINDOW_X;
        y += HD_WINDOW_Y;
        width = HD_WINDOW_WIDTH;
        height = HD_WINDOW_HEIGHT;
        type = SAVEBACK | DROP_SHADOW;
    }
    const i32 buttonY = hdLayout ? HD_BUTTONS_Y : BUTTONS_Y;

    bitmapBorder* border = new bitmapBorder(
        0, 0, width, height, widgetId++,
        hdLayout ? "hd_camcu.pcx" : "CamCust.pcx",
        widget::BITMAP_BORDER);
    Widgets.push_back(border);
    if (!hdLayout)
        border->borderBitmap->Draw(0, 0, LAYOUT_WIDTH, LAYOUT_HEIGHT,
                                   gpWindowManager->screenBitmap, x, y, false);

    Widgets.push_back(new textWidget(
        25, 23, 366, 22,
        hdLayout ? HDText("SelectCampaign", "Select a Campaign") : "Select a Campaign",
        "medfont.fnt", font::HEADING_HIGHLIGHT, widgetId++, font::CENTER_JUSTIFIED));

    Widgets.push_back(new type_func_button(
        414, buttonY, SCENARIO_BUTTON_WIDTH, SCENARIO_BUTTON_HEIGHT, widgetId++,
        "scnrbeg.def", start_campaign));

    type_func_button* backButton = new type_func_button(
        584, buttonY, SCENARIO_BUTTON_WIDTH, SCENARIO_BUTTON_HEIGHT, widgetId++,
        "scnrback.def", close_window);
    backButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(backButton);

    m_selectedName = new textWidget(422, 46, 324, 30, "", "bigfont.fnt",
                                  font::HEADING_HIGHLIGHT, widgetId++, font::LEFT_JUSTIFIED);
    Widgets.push_back(m_selectedName);

    m_description = new type_text_scroller("", 423, 107, 323, 393,
                                         "smalfont.fnt", font::WHITE,
                                         slider::BLUE);
    Widgets.push_back(m_description);

    for (i32 i = 0; i < CAMPAIGN_LIST_ROWS; i++) {
        m_nameWidgets[i] = new textWidget(58, 122 + i * 25, 317, 25, "",
                                        "smalfont.fnt", font::WHITE,
                                        FIRST_NAME_ID + i, font::CENTER_JUSTIFIED);
        m_nameWidgets[i]->hide();
        Widgets.push_back(m_nameWidgets[i]);
        m_countWidgets[i] = new textWidget(hdLayout ? 17 : 26, 122 + i * 25, 30, 23, "",
                                         "smalfont.fnt", font::WHITE,
                                         FIRST_COUNT_ID + i, font::RIGHT_JUSTIFIED);
        m_countWidgets[i]->hide();
        Widgets.push_back(m_countWidgets[i]);
    }

    // The list's length is known once the campaigns are read.
    const i32 provisionalPositions = 2;
    m_campaignSlider = new slider(376, hdLayout ? 88 : 92, SLIDER_FRAME_SIZE,
                                hdLayout ? 479 : 480, widgetId++, provisionalPositions,
                                slider_change, slider::BLUE,
                                CAMPAIGN_LIST_ROWS);
    m_campaignSlider->hide();
    Widgets.push_back(m_campaignSlider);

    m_firstVisible = 0;
    m_selectedRow = 0;
    AddWidgetsToMessageStream();
    read_headers();
    m_lastClickTime = GameTime::Get();
}

t_custom_campaign_window::~t_custom_campaign_window()
{
    for (u32 i = 0; i < m_campaignHeaders.size(); i++)
        delete m_campaignHeaders[i];
    delete_widgets();
}

// Sort by the displayed campaign name.
class CampaignHeaderPointerLess {
public:
    bool operator()(t_campaign_header* left, t_campaign_header* right) const
    {
        return left->get_name().compare(right->get_name()) < 0;
    }
};

// Keep only readable files with at least one playable scenario.
// A campaign whose long file name the code page cannot spell is read
// under its short name, so the names are collected inside Maps where that
// name is tested. The original kept the search open after leaving Maps
// and could not open such a campaign.
void t_custom_campaign_window::read_headers()
{
    CFindFile search;
    std::vector<std::string> names;
    char currentDirectory[100];
    bool found;
    t_campaign_header* header;

    // Retail bug: If entering Maps fails, the search runs in the current
    // directory and the subsequent chdir("..") still climbs one level.
    _getcwd(currentDirectory, sizeof(currentDirectory));
    chdir("Maps");
    _getcwd(currentDirectory, sizeof(currentDirectory));
    found = search.FindFile(
        "*.h3c");
    if (found) {
        do {
            names.push_back(search.GetFilename());
        } while (search.FindNext());
    }
    search.Close();
    chdir("..");
    _getcwd(currentDirectory, sizeof(currentDirectory));
    if (!found)
        return;

    for (size_t name = 0; name < names.size(); ++name) {
        header = new t_campaign_header(names[name].c_str());
        _getcwd(currentDirectory, sizeof(currentDirectory));
        if (!header->open()) {
            delete header;
        } else if (header->get_valid_scenario_count() == 0) {
            header->close();
            delete header;
        } else {
            header->close();
            m_campaignHeaders.push_back(header);
        }
        _getcwd(currentDirectory, sizeof(currentDirectory));
    }
    _getcwd(currentDirectory, sizeof(currentDirectory));

    originalSort(m_campaignHeaders.begin(), m_campaignHeaders.end(),
                 CampaignHeaderPointerLess());
    if (m_campaignHeaders.size() > CAMPAIGN_LIST_ROWS) {
        m_campaignSlider->show();
        m_campaignSlider->SetResolution(
            m_campaignHeaders.size() - (CAMPAIGN_LIST_ROWS - 1));
    }
    update_list();
}

// The slider stops at the last full page. Only a list shorter than
// one page needs the loop that hides unused rows.
void t_custom_campaign_window::update_list()
{
    i32 i;
    t_campaign_header* header;

    for (i = 0; i < CAMPAIGN_LIST_ROWS
                && i < m_firstVisible + m_campaignHeaders.size(); i++) {
        header = m_campaignHeaders[i + m_firstVisible];
        m_nameWidgets[i]->SetText(header->get_name().c_str());
        m_countWidgets[i]->SetText(
            format_string("%i",
                          header->get_valid_scenario_count()).c_str());
        if (i == m_selectedRow) {
            m_nameWidgets[i]->SetColor(font::WHITE_HIGHLIGHT);
            m_countWidgets[i]->SetColor(font::WHITE_HIGHLIGHT);
        } else {
            // The map count stays highlighted even on unselected rows.
            m_nameWidgets[i]->SetColor(font::WHITE);
            m_countWidgets[i]->SetColor(font::WHITE_HIGHLIGHT);
        }
        m_nameWidgets[i]->show();
        m_countWidgets[i]->show();
    }
    while (i < CAMPAIGN_LIST_ROWS) {
        m_nameWidgets[i]->hide();
        m_countWidgets[i]->hide();
        i++;
    }

    i32 index = m_selectedRow + m_firstVisible;
    if (index >= m_campaignHeaders.size()) {
        m_description->set_text("");
    } else {
        header = m_campaignHeaders[index];
        m_selectedName->SetText(header->get_name().c_str());
        m_description->set_text(header->get_description().c_str());
    }
}

// Retail bug: Only the time interval counts. Two different rows can
// trigger a double click, as can a single click within 400 ms of opening.
i32 t_custom_campaign_window::OnWidgetDeselect(i32 id, bool& exitFlag)
{
    if (id >= FIRST_NAME_ID && id <= LAST_COUNT_ID) {
        i32 row;
        if (id >= FIRST_COUNT_ID)
            row = id - FIRST_COUNT_ID;
        else
            row = id - FIRST_NAME_ID;
        m_selectedRow = row;

        if (GameTime::ElapsedSince(m_lastClickTime) < LIST_DOUBLE_CLICK_MS) {
            if (start_campaign()) {
                exitFlag = true;
                gpWindowManager->dialogReturn = 1;
                return 1;
            }
        }
        m_lastClickTime = GameTime::Get();
        update_list();
        DrawWindow(true);
        return 1;
    }
    return 0;
}

// Both the list and the Begin button try to start the selected campaign.
bool t_custom_campaign_window::start_campaign()
{
    i32 index = m_selectedRow + m_firstVisible;
    if (index >= m_campaignHeaders.size())
        return false;
    gpGame->sCampaign.selectCampaign(
        CAMPAIGN_CUSTOM, m_campaignHeaders[index]->get_file_name().c_str());
    return true;
}

std::string t_campaign_header::get_file_name() const
{
    return m_fileName;
}

// Begin ends the dialog with code 1. Back uses code 0.
i32 t_custom_campaign_window::start_campaign(message& msg)
{
    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        t_custom_campaign_window* campaignWindow =
            static_cast<t_custom_campaign_window*>(msg.window);
        if (!campaignWindow->start_campaign())
            return 0;
        msg.id = MESSAGE_WIDGET;
        msg.codeY = 1;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return 0;
}

i32 t_custom_campaign_window::close_window(message& msg)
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

void t_custom_campaign_window::slider_change(i32 state, heroWindow* window)
{
    t_custom_campaign_window* campaignWindow =
        static_cast<t_custom_campaign_window*>(window);
    campaignWindow->m_firstVisible = state;
    campaignWindow->update_list();
    campaignWindow->DrawWindow(true);
}
