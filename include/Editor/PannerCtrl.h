// The map window's middle-button panner. A middle click shows the
// panner's picture under the pointer; while the button is held, or after a
// quick click that leaves it sticky, the distance of the pointer from the
// picture scrolls the client at a rate that grows with the square of that
// distance. The client says which ways it can scroll, does the scrolling and
// lends the panner its pointer; the map edit window is the client.
#ifndef HOMM3_EDITOR_PANNERCTRL_H
#define HOMM3_EDITOR_PANNERCTRL_H

#include "fixed_ints.h"
#include "Dialogs/Canvas.h"
#include "Editor/ScrollRate.h"
#include "Editor/T16bppBitmap.h"

class TPannerCtrlClient {
public:
    virtual bool canPanHorizontally() = 0;
    virtual bool canPanVertically() = 0;
    virtual void pan(i32 dx, i32 dy) = 0;
    // The panner has a direction, or another one: its cursor.
    virtual void onPannerCursor(const dialogs::Cursor& cursor) = 0;
    // The pan is over.
    virtual void onPanEnd() = 0;

protected:
    ~TPannerCtrlClient() {}
};

class TPannerCtrl {
public:
    explicit TPannerCtrl(TPannerCtrlClient* pClient) : _m_pClient(pClient), _m_mode(eNone) {}

    // A press of the middle button. False when the client can scroll no way.
    bool start(dialogs::Point point, u32 time);
    bool isPanning() const { return _m_mode != eNone; }
    void OnMouseMove(dialogs::Point point, u32 time);
    void OnMButtonUp(u32 time);
    // Another button, a key or the wheel: a sticky pan ends.
    void OnOtherInput();
    void OnTimer(u32 time);
    void stop() { _m_mode = eNone; }

    // Draw the panner into the client's picture.
    void draw(T16bppBitmap* pDestBmp, const TPixelExtent& clip) const;

private:
    enum EMode {
        eNone,
        eHorizontal,
        eVertical,
        eBoth
    };

    // How far a direction's cursor lies from the panner's corner.
    enum EWay {
        eBack = -1,
        eStill,
        eOn
    };

    static EWay _way(i32 pos) { return pos < 0 ? eBack : pos >= s_kSize ? eOn : eStill; }
    static i32 _distance(i32 pos) { return pos < 0 ? pos : pos >= s_kSize ? pos - s_kSize + 1 : 0; }

    void _track(dialogs::Point point, u32 time);

    // The panner's pictures are 28 pixels high and wide.
    enum { s_kSize = 28 };

    TPannerCtrlClient* _m_pClient;
    EMode _m_mode;
    bool _m_bSticky;
    // The panner's top left pixel in the client's picture, and the pointer.
    dialogs::Point _m_corner;
    dialogs::Point _m_point;
    u32 _m_clickTime;
    u32 _m_lastTime;
    TScrollRate _m_horz;
    TScrollRate _m_vert;
};

#endif
