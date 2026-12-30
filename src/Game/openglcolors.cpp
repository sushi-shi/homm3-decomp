#include "platform.h"
#include <commctrl.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <vector>

#include "openglmenu.h"

#include "inputmgr.h"
#include "kbwin.h"
#include "truecolor.h"

// Dialog 104 of heroes3.rc, Color Adjustment. The numbers of its controls:
// a slider's value stands beside it with the number before the slider's.
enum EColorControlId {
    COLORS_RESET = 3,
    COLORS_AUTO = 4,
    COLORS_DIAGRAM = 5,
    COLORS_HUE = 7,
    COLORS_SATURATION = 9,
    // One for each TOpenGlColors::EChannel.
    COLORS_CHANNEL = 10,
    COLORS_CHANNEL_LAST = COLORS_CHANNEL + TOpenGlColors::CHANNEL_COUNT - 1,
    COLORS_INPUT_LEFT = 15,
    COLORS_INPUT_RIGHT = 17,
    COLORS_GAMMA = 19,
    COLORS_OUTPUT_LEFT = 21,
    COLORS_OUTPUT_RIGHT = 23
};
static const i32 COLORS_DIALOG = 104;

namespace {
const i32 HUE_STEPS = 360;
const i32 LEVEL_STEPS = TColorCounts::VALUES - 1;
const i32 FINE_STEPS = 1000;
// The colours of the diagram, red, green and blue.
const i32 COLOR_COUNT = TColorCounts::COLOR_COUNT;
// The exponent of the diagram's heights at first, and what a notch of the
// wheel adds. It stays between 0, which makes all heights equal, and 1, which
// leaves them as they are.
const double FIRST_ZOOM = 0.7;
const double ZOOM_STEP = 0.025;

// The number of the text that shows a slider's value.
i32 ValueId(i32 slider)
{
    return slider - 1;
}

float Clamp(float value)
{
    if (value < OPENGL_LEVEL_BLACK)
        return OPENGL_LEVEL_BLACK;
    return value > OPENGL_LEVEL_FULL ? OPENGL_LEVEL_FULL : value;
}

class TColorDialog {
public:
    TColorDialog(const TColorCounts& counts, TOpenGlColorView& view, const TOpenGlColors& colors)
        : m_dialog(NULL), m_counts(counts), m_view(view), m_colors(colors),
          m_channel(TOpenGlColors::CHANNEL_ALL), m_zoom(FIRST_ZOOM)
    {
    }

    bool Run(HWND owner);
    const TOpenGlColors& Colors() const { return m_colors; }

private:
    static BOOL CALLBACK Procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    BOOL Handle(UINT message, WPARAM wParam, LPARAM lParam);
    void Open();
    // Put the sliders and their numbers where the colours are.
    void ShowSliders();
    void ShowSlider(i32 slider, i32 position);
    void ShowNumbers();
    void SliderMoved(i32 slider);
    void Changed();
    void SetAuto();
    float ThroughLevels(i32 channel, float value) const;
    void DrawDiagram(const DRAWITEMSTRUCT& item) const;

    HWND m_dialog;
    const TColorCounts& m_counts;
    TOpenGlColorView& m_view;
    TOpenGlColors m_colors;
    // The channel whose levels the sliders show.
    i32 m_channel;
    // The wheel flattens the diagram: the exponent of its heights.
    double m_zoom;
};

bool TColorDialog::Run(HWND owner)
{
    InitCommonControls();
    return DialogBoxParamA(hInstApp, MAKEINTRESOURCEA(COLORS_DIALOG), owner,
                           (DLGPROC)Procedure, reinterpret_cast<LPARAM>(this))
        == IDOK;
}

BOOL CALLBACK TColorDialog::Procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_INITDIALOG) {
        SetWindowLongA(window, GWL_USERDATA, static_cast<LONG>(lParam));
        TColorDialog* const opened = reinterpret_cast<TColorDialog*>(lParam);
        opened->m_dialog = window;
        opened->Open();
        return TRUE;
    }
    TColorDialog* const dialog
        = reinterpret_cast<TColorDialog*>(GetWindowLongA(window, GWL_USERDATA));
    return dialog ? dialog->Handle(message, wParam, lParam) : FALSE;
}

void TColorDialog::Open()
{
    struct TRange {
        i32 slider;
        i32 steps;
    };
    static const TRange ranges[] = {
        {COLORS_HUE, HUE_STEPS}, {COLORS_SATURATION, FINE_STEPS},
        {COLORS_INPUT_LEFT, LEVEL_STEPS}, {COLORS_INPUT_RIGHT, LEVEL_STEPS},
        {COLORS_GAMMA, FINE_STEPS}, {COLORS_OUTPUT_LEFT, LEVEL_STEPS},
        {COLORS_OUTPUT_RIGHT, LEVEL_STEPS}
    };
    for (i32 i = 0; i < static_cast<i32>(sizeof(ranges) / sizeof(ranges[0])); ++i)
        SendDlgItemMessageA(m_dialog, ranges[i].slider, TBM_SETRANGE, FALSE,
                            MAKELONG(0, ranges[i].steps));
    CheckRadioButton(m_dialog, COLORS_CHANNEL, COLORS_CHANNEL_LAST, COLORS_CHANNEL + m_channel);
    ShowSliders();
}

void TColorDialog::ShowSlider(i32 slider, i32 position)
{
    SendDlgItemMessageA(m_dialog, slider, TBM_SETPOS, TRUE, position);
}

i32 Steps(float value, i32 steps)
{
    return static_cast<i32>(value * steps + 0.5f);
}

void TColorDialog::ShowSliders()
{
    ShowSlider(COLORS_HUE, Steps(m_colors.hue, HUE_STEPS));
    ShowSlider(COLORS_SATURATION, Steps(m_colors.saturation, FINE_STEPS));
    ShowSlider(COLORS_INPUT_LEFT, Steps(m_colors.inputLeft[m_channel], LEVEL_STEPS));
    ShowSlider(COLORS_INPUT_RIGHT, Steps(m_colors.inputRight[m_channel], LEVEL_STEPS));
    ShowSlider(COLORS_GAMMA, Steps(m_colors.gamma[m_channel], FINE_STEPS));
    ShowSlider(COLORS_OUTPUT_LEFT, Steps(m_colors.outputLeft[m_channel], LEVEL_STEPS));
    ShowSlider(COLORS_OUTPUT_RIGHT, Steps(m_colors.outputRight[m_channel], LEVEL_STEPS));
    ShowNumbers();
}

void TColorDialog::ShowNumbers()
{
    char text[32];
    const i32 degrees = Steps(m_colors.hue, HUE_STEPS) - HUE_STEPS / 2;
    sprintf(text, degrees ? "%+d" : "%d", degrees);
    SetDlgItemTextA(m_dialog, ValueId(COLORS_HUE), text);
    sprintf(text, "%.2f", m_colors.saturation * 2.0);
    SetDlgItemTextA(m_dialog, ValueId(COLORS_SATURATION), text);
    SetDlgItemInt(m_dialog, ValueId(COLORS_INPUT_LEFT),
                  Steps(m_colors.inputLeft[m_channel], LEVEL_STEPS), FALSE);
    SetDlgItemInt(m_dialog, ValueId(COLORS_INPUT_RIGHT),
                  Steps(m_colors.inputRight[m_channel], LEVEL_STEPS), FALSE);
    sprintf(text, "%.2f", OpenGlGammaCurve(m_colors.gamma[m_channel]));
    SetDlgItemTextA(m_dialog, ValueId(COLORS_GAMMA), text);
    SetDlgItemInt(m_dialog, ValueId(COLORS_OUTPUT_LEFT),
                  Steps(m_colors.outputLeft[m_channel], LEVEL_STEPS), FALSE);
    SetDlgItemInt(m_dialog, ValueId(COLORS_OUTPUT_RIGHT),
                  Steps(m_colors.outputRight[m_channel], LEVEL_STEPS), FALSE);
}

void TColorDialog::Changed()
{
    ShowNumbers();
    InvalidateRect(GetDlgItem(m_dialog, COLORS_DIAGRAM), NULL, FALSE);
    m_view.ShowColors(m_colors);
}

void TColorDialog::SliderMoved(i32 slider)
{
    const i32 position = SendDlgItemMessageA(m_dialog, slider, TBM_GETPOS, 0, 0);
    const float level = static_cast<float>(position) / LEVEL_STEPS;
    float& left = m_colors.inputLeft[m_channel];
    float& right = m_colors.inputRight[m_channel];
    switch (slider) {
    case COLORS_HUE:
        m_colors.hue = static_cast<float>(position) / HUE_STEPS;
        break;
    case COLORS_SATURATION:
        m_colors.saturation = static_cast<float>(position) / FINE_STEPS;
        break;
    case COLORS_INPUT_LEFT:
        // The two ends stop at each other.
        left = level < right ? level : right;
        ShowSlider(slider, Steps(left, LEVEL_STEPS));
        break;
    case COLORS_INPUT_RIGHT:
        right = level > left ? level : left;
        ShowSlider(slider, Steps(right, LEVEL_STEPS));
        break;
    case COLORS_GAMMA:
        m_colors.gamma[m_channel] = static_cast<float>(position) / FINE_STEPS;
        break;
    case COLORS_OUTPUT_LEFT:
        m_colors.outputLeft[m_channel] = level;
        break;
    case COLORS_OUTPUT_RIGHT:
        m_colors.outputRight[m_channel] = level;
        break;
    default:
        return;
    }
    Changed();
}

// Neutral colours, but in each channel the darkest and the brightest 0.7 %
// of the picture's pixels become black and full.
void TColorDialog::SetAuto()
{
    m_colors.Reset();
    const double cutShare = 0.007;
    const double cut = cutShare * m_counts.pixels;
    for (i32 color = 0; color < COLOR_COUNT; ++color) {
        const u32* const count = m_counts.count[color];
        const i32 channel = TOpenGlColors::CHANNEL_RED + color;
        double sum = 0.0;
        i32 level;
        for (level = 0; level < LEVEL_STEPS; ++level) {
            sum += count[level];
            if (sum > cut)
                break;
        }
        m_colors.inputLeft[channel] = static_cast<float>(level) / LEVEL_STEPS;
        sum = 0.0;
        for (level = LEVEL_STEPS; level > 0; --level) {
            sum += count[level];
            if (sum > cut)
                break;
        }
        m_colors.inputRight[channel] = static_cast<float>(level) / LEVEL_STEPS;
    }
}

BOOL TColorDialog::Handle(UINT message, WPARAM wParam, LPARAM lParam)
{
    const i32 command = LOWORD(wParam);
    switch (message) {
    case WM_COMMAND:
        if (command == IDOK || command == IDCANCEL) {
            EndDialog(m_dialog, command);
            return TRUE;
        }
        if (command >= COLORS_CHANNEL && command <= COLORS_CHANNEL_LAST) {
            m_channel = command - COLORS_CHANNEL;
            ShowSliders();
            InvalidateRect(GetDlgItem(m_dialog, COLORS_DIAGRAM), NULL, FALSE);
            return TRUE;
        }
        if (command == COLORS_RESET || command == COLORS_AUTO) {
            if (command == COLORS_AUTO)
                SetAuto();
            else
                m_colors.Reset();
            m_channel = TOpenGlColors::CHANNEL_ALL;
            CheckRadioButton(m_dialog, COLORS_CHANNEL, COLORS_CHANNEL_LAST, COLORS_CHANNEL);
            ShowSliders();
            Changed();
            return TRUE;
        }
        return FALSE;
    case WM_HSCROLL:
        SliderMoved(GetDlgCtrlID(reinterpret_cast<HWND>(lParam)));
        return TRUE;
    case WM_MOUSEWHEEL: {
        RECT diagram;
        GetWindowRect(GetDlgItem(m_dialog, COLORS_DIAGRAM), &diagram);
        POINT pointer;
        pointer.x = static_cast<i16>(LOWORD(lParam));
        pointer.y = static_cast<i16>(HIWORD(lParam));
        const double zoom = m_zoom + static_cast<i16>(HIWORD(wParam)) * ZOOM_STEP / WHEEL_DELTA;
        if (!PtInRect(&diagram, pointer) || zoom <= 0.0 || zoom >= 1.0)
            return FALSE;
        m_zoom = zoom;
        InvalidateRect(GetDlgItem(m_dialog, COLORS_DIAGRAM), NULL, FALSE);
        return TRUE;
    }
    case WM_DRAWITEM:
        if (command != COLORS_DIAGRAM)
            return FALSE;
        DrawDiagram(*reinterpret_cast<const DRAWITEMSTRUCT*>(lParam));
        return TRUE;
    }
    return FALSE;
}

float TColorDialog::ThroughLevels(i32 channel, float value) const
{
    const float left = m_colors.inputLeft[channel];
    const float right = m_colors.inputRight[channel];
    if (right > left)
        value = Clamp((value - left) / (right - left));
    else
        value = value < right ? OPENGL_LEVEL_BLACK : OPENGL_LEVEL_FULL;
    const double curve = OpenGlGammaCurve(m_colors.gamma[channel]);
    const double bent
        = curve > 0.0 ? pow(static_cast<double>(value), 1.0 / curve) : OPENGL_LEVEL_BLACK;
    return Clamp(m_colors.outputLeft[channel]
                 + static_cast<float>(bent)
                     * (m_colors.outputRight[channel] - m_colors.outputLeft[channel]));
}

// How often each level occurs in the picture with the colours as they are
// set, red, green and blue over each other. The levels move as the pixels
// would; the hue and the saturation only mix how often the channels have a
// level, which is close enough for a picture this small.
void TColorDialog::DrawDiagram(const DRAWITEMSTRUCT& item) const
{
    enum { LEVELS = TColorCounts::VALUES };
    float share[LEVELS][COLOR_COUNT];
    memset(share, 0, sizeof(share));

    // The channels turn round by whole places and part of the next, up to
    // one place to either side of the neutral hue.
    float way = m_colors.hue * 2.0f - 1.0f;
    i32 turned = 0;
    // Back by a part of a place is on by two places and the rest.
    if (way < 0.0f) {
        way += 1.0f;
        turned = COLOR_COUNT - 1;
    }
    // The square of twice the saturation, so that the neutral one changes
    // nothing.
    const float strength = m_colors.saturation * m_colors.saturation * 4.0f;
    for (i32 level = 0; level < LEVELS; ++level) {
        float mixed[COLOR_COUNT];
        for (i32 color = 0; color < COLOR_COUNT; ++color) {
            const float here = static_cast<float>(
                m_counts.count[(color + turned) % COLOR_COUNT][level]);
            const float next = static_cast<float>(
                m_counts.count[(color + turned + 1) % COLOR_COUNT][level]);
            mixed[color] = here + way * (next - here);
        }
        const float grey
            = (mixed[TColorCounts::RED] + mixed[TColorCounts::GREEN] + mixed[TColorCounts::BLUE])
            / COLOR_COUNT;
        for (i32 target = 0; target < COLOR_COUNT; ++target) {
            float value = static_cast<float>(level) / LEVEL_STEPS;
            value = ThroughLevels(TOpenGlColors::CHANNEL_RED + target, value);
            value = ThroughLevels(TOpenGlColors::CHANNEL_ALL, value);
            share[Steps(value, LEVEL_STEPS)][target] += grey + (mixed[target] - grey) * strength;
        }
    }

    // A few levels that nothing falls on would make a comb of it. Each level
    // becomes the mean of itself, counted twice, and its two neighbours.
    const i32 smoothingPasses = 4;
    for (i32 pass = 0; pass < smoothingPasses; ++pass) {
        float before[COLOR_COUNT] = {
            share[0][TColorCounts::RED], share[0][TColorCounts::GREEN], share[0][TColorCounts::BLUE]
        };
        for (i32 at = 0; at < LEVELS; ++at) {
            const float* const after = share[at + 1 < LEVELS ? at + 1 : at];
            for (i32 channel = 0; channel < COLOR_COUNT; ++channel) {
                const float here = share[at][channel];
                share[at][channel] = (before[channel] + 2.0f * here + after[channel]) / 4.0f;
                before[channel] = here;
            }
        }
    }

    // On average the three bars of a level fill a quarter of the height.
    double sum = 0.0;
    for (i32 bar = 0; bar < LEVELS; ++bar) {
        for (i32 part = 0; part < COLOR_COUNT; ++part) {
            const double value = share[bar][part] / m_counts.pixels;
            share[bar][part] = static_cast<float>(value > 0.0 ? pow(value, m_zoom) : 0.0);
            sum += share[bar][part];
        }
    }
    const i32 width = item.rcItem.right - item.rcItem.left;
    const i32 height = item.rcItem.bottom - item.rcItem.top;
    if (width <= 0 || height <= 0)
        return;
    const double unit = sum > 0.0 ? LEVELS * COLOR_COUNT / 4.0 / sum : 0.0;

    // The brightness of the bars and of the ground. The chosen channel stands
    // out.
    const u32 allBright = 0xd0;
    const u32 chosenBright = 0xff;
    const u32 otherBright = 0x60;
    const u32 groundBright = 0x20;
    std::vector<u32> pixels(width * height);
    for (i32 x = 0; x < width; ++x) {
        const float* const column = share[x * LEVELS / width];
        for (i32 color = 0; color < COLOR_COUNT; ++color) {
            const i32 top = height - static_cast<i32>(column[color] * unit * height);
            const bool chosen = m_channel == TOpenGlColors::CHANNEL_RED + color;
            const u32 bright = m_channel == TOpenGlColors::CHANNEL_ALL
                ? allBright : (chosen ? chosenBright : otherBright);
            // Blue is the lowest channel of a pixel.
            const i32 shift = kPixel32ChannelBits * (TColorCounts::BLUE - color);
            for (i32 y = 0; y < height; ++y)
                pixels[y * width + x] |= (y < top ? groundBright : bright) << shift;
        }
    }

    BITMAPINFO info;
    memset(&info, 0, sizeof(info));
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = kPixel32Bits;
    info.bmiHeader.biCompression = BI_RGB;
    SetDIBitsToDevice(item.hDC, item.rcItem.left, item.rcItem.top, width, height, 0, 0, 0,
                      height, &pixels[0], &info, DIB_RGB_COLORS);
}
}

bool AdjustOpenGlColors(HWND owner, const TColorCounts& counts, TOpenGlColorView& view,
                        TOpenGlColors& colors)
{
    TColorDialog dialog(counts, view, colors);
    if (!dialog.Run(owner))
        return false;
    colors = dialog.Colors();
    return true;
}
