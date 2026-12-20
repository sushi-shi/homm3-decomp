// The custom campaign chooser reads the headers of *.h3c files in Maps.
//
// Evidence: the initializer addresses 0x4823c0 and 0x483b40 place
// this unit between cursor and customcampaign. Its filename is inferred.
#include "va.h"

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
#include "inputmgr.h"
#include "kbwin.h"
#include "misc.h"
#include "slider.h"
#include "terrain.h"
#include "textscroller.h"
#include "textwdgt.h"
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
VA(0x004827b0, 0x727)
MAC_ADDRESS(0x21ed2c, 0x82c)
OD_ADDRESS(0x4e9db0, 0x66c)
t_custom_campaign_window::t_custom_campaign_window()
    : CHeroWindowEx(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0)
{
    int widgetId = 200;

    bitmapBorder* border = new bitmapBorder(
        0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, widgetId++,
        DATA_COMPGEN(0x00675594, customCampaignBackground, "CamCust.pcx"),
        widget::BITMAP_BORDER);
    Widgets.push_back(border);
    border->borderBitmap->Draw(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
                               gpWindowManager->screenBitmap, 0, 0, false);

    Widgets.push_back(new textWidget(
        25, 23, 366, 22,
        DATA_COMPGEN(0x00675580, customCampaignTitle, "\xd1\xa1\xd4\xf1\xd5\xbd\xd2\xdb"),
        "medfont.fnt", font::HEADING_HIGHLIGHT, widgetId++,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new type_func_button(
        414, 535, 166, 40, widgetId++,
        DATA_COMPGEN(0x00675574, customCampaignBeginSprite, "scnrbeg.def"),
        start_campaign, 0, 1));

    type_func_button* backButton = new type_func_button(
        584, 535, 166, 40, widgetId++,
        DATA_COMPGEN(0x00675564, customCampaignBackSprite, "scnrback.def"),
        close_window, 0, 1);
    backButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(backButton);

    m_selectedName = new textWidget(422, 46, 324, 30, "", "bigfont.fnt",
                                  font::HEADING_HIGHLIGHT, widgetId++,
                                  font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET);
    Widgets.push_back(m_selectedName);

    m_description = new type_text_scroller("", 423, 107, 323, 393,
                                         "smalfont.fnt", font::WHITE,
                                         slider::BLUE);
    Widgets.push_back(m_description);

    for (int i = 0; i < CAMPAIGN_LIST_ROWS; i++) {
        m_nameWidgets[i] = new textWidget(58, 122 + i * 25, 317, 25, "",
                                        "smalfont.fnt", font::WHITE, 100 + i,
                                        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET);
        m_nameWidgets[i]->hide();
        Widgets.push_back(m_nameWidgets[i]);
        m_countWidgets[i] = new textWidget(26, 122 + i * 25, 30, 23, "",
                                         "smalfont.fnt", font::WHITE, 118 + i,
                                         font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET);
        m_countWidgets[i]->hide();
        Widgets.push_back(m_countWidgets[i]);
    }

    m_campaignSlider = new slider(376, 92, 16, 480, widgetId++, 2,
                                slider_change, slider::BLUE,
                                CAMPAIGN_LIST_ROWS, false);
    m_campaignSlider->hide();
    Widgets.push_back(m_campaignSlider);

    m_firstVisible = 0;
    m_selectedRow = 0;
    AddWidgetsToMessageStream();
    read_headers();
    m_lastClickTime = GameTime::Get();
}

VA_COMPGEN(0x00482ee0, 0x21, SCALAR_DELETING_DTOR, t_custom_campaign_window)

VA(0x00482f10, 0xB1)
MAC_ADDRESS(0x21f5dc, 0xd4)
OD_ADDRESS(0x4ea610, 0xcb)
t_custom_campaign_window::~t_custom_campaign_window()
{
    for (unsigned i = 0; i < m_campaignHeaders.size(); i++)
        delete m_campaignHeaders[i];
    delete_widgets();
}

// Sort by the displayed campaign name.
//
// Evidence: Mac expands the predicate in the sort at 0x21fd44. VC6 emits the
// inline member after its first caller, read_headers in Complete and
// _Unguarded_insert at 0x4ebc80 in SoD. The predicate name is inferred.
class CampaignHeaderPointerLess {
public:
    VA(0x00483240, 0xEA)
    OD_ADDRESS(0x4ebcf0, 0x9d)
    bool operator()(t_campaign_header* left, t_campaign_header* right) const
    {
        return left->get_name().compare(right->get_name()) < 0;
    }
};

// Keep only readable files with at least one playable scenario.
VA(0x00482fd0, 0x264)
MAC_ADDRESS(0x21f6b0, 0x1d4)
OD_ADDRESS(0x4ea710, 0x2be)
void t_custom_campaign_window::read_headers()
{
    _finddata_t fileInfo;
    char currentDirectory[100];
    long findHandle;
    t_campaign_header* header;

    // Retail bug: If entering Maps fails, the search runs in the current
    // directory and the subsequent chdir("..") still climbs one level.
    //
    // Evidence: LIBCMT loads getcwd.obj just after findfile.obj. The
    // OLDNAMES alias would load it late, as happens with chdir.obj.
    _getcwd(currentDirectory, sizeof(currentDirectory));
    chdir(DATA_COMPGEN(0x006755ac, mapsDirectory, "Maps"));
    _getcwd(currentDirectory, sizeof(currentDirectory));
    findHandle = _findfirst(
        DATA_COMPGEN(0x006755a4, campaignFilePattern, "*.h3c"), &fileInfo);
    chdir(DATA_COMPGEN(0x006755a0, parentDirectory, ".."));
    _getcwd(currentDirectory, sizeof(currentDirectory));
    if (findHandle == -1)
        return;

    do {
        header = new t_campaign_header(fileInfo.name);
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
    update_list();
}

// The slider stops at the last full page. Only a list shorter than
// one page needs the loop that hides unused rows.
VA(0x00483330, 0x281)
MAC_ADDRESS(0x21f884, 0x21c)
OD_ADDRESS(0x4eaa80, 0x2d7)
void t_custom_campaign_window::update_list()
{
    int i;
    t_campaign_header* header;

    for (i = 0; i < CAMPAIGN_LIST_ROWS
                && i < m_firstVisible + m_campaignHeaders.size(); i++) {
        header = m_campaignHeaders[i + m_firstVisible];
        m_nameWidgets[i]->SetText(header->get_name().c_str());
        m_countWidgets[i]->SetText(
            format_string(DATA_COMPGEN(0x006755b4, campaignMapCountFormat,
                                       "%i"),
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

    int index = m_selectedRow + m_firstVisible;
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
VA(0x004835c0, 0xA4)
MAC_ADDRESS(0x21faa0, 0xe8)
OD_ADDRESS(0x4eae40, 0xcc)
int t_custom_campaign_window::OnWidgetDeselect(int id, bool& exitFlag)
{
    if (id >= 100 && id <= 135) {
        int row;
        if (id >= 118)
            row = id - 118;
        else
            row = id - 100;
        m_selectedRow = row;

        if (GameTime::ElapsedSince(m_lastClickTime) < 400) {
            if (start_campaign()) {
                exitFlag = true;
                gpWindowManager->dialogReturn = 1;
                return 1;
            }
        }
        m_lastClickTime = GameTime::Get();
        update_list();
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        return 1;
    }
    return 0;
}

// Both the list and the Begin button try to start the selected campaign.
VA(0x00483670, 0xCE)
MAC_ADDRESS(0x21fb88, 0x80)
OD_ADDRESS(0x4eaf40, 0xb8)
bool t_custom_campaign_window::start_campaign()
{
    int index = m_selectedRow + m_firstVisible;
    if (index >= m_campaignHeaders.size())
        return false;
    gpGame->sCampaign.selectCampaign(
        CAMPAIGN_CUSTOM, m_campaignHeaders[index]->get_file_name().c_str());
    return true;
}

// Evidence: The only caller immediately precedes this copy in Mac and both
// Windows builds. A header definition produces the same copy here but
// changes a register reload in the Complete briefing constructor.
VA(0x00483740, 0x134)
MAC_ADDRESS(0x21fc08, 0x24)
OD_ADDRESS(0x4eb030, 0x37)
std::string t_campaign_header::get_file_name() const
{
    return m_fileName;
}

// Begin ends the dialog with code 1. Back uses code 0.
VA(0x00483880, 0x3C)
MAC_ADDRESS(0x21fc2c, 0x7c)
OD_ADDRESS(0x4eb080, 0x6d)
int t_custom_campaign_window::start_campaign(message& msg)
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

VA(0x004838c0, 0x2E)
MAC_ADDRESS(0x21fca8, 0x40)
OD_ADDRESS(0x4eb110, 0x52)
int t_custom_campaign_window::close_window(message& msg)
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

VA(0x004838f0, 0x25)
MAC_ADDRESS(0x21fce8, 0x5c)
OD_ADDRESS(0x4eb180, 0x41)
void t_custom_campaign_window::slider_change(int state, heroWindow* window)
{
    t_custom_campaign_window* campaignWindow =
        static_cast<t_custom_campaign_window*>(window);
    campaignWindow->m_firstVisible = state;
    campaignWindow->update_list();
    campaignWindow->DrawWindow(true,
        heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

VA_COMPGEN(0x00483AA0, 0xA0, INSERTION_SORT_1,
           t_campaign_header_ptr_CampaignHeaderPointerLess)

VA_COMPGEN(0x00483940, 0x151, STD_SORT, t_campaign_header_ptr_CampaignHeaderPointerLess)
