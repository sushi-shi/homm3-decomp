#ifndef HOMM3_ICONWDGT_H
#define HOMM3_ICONWDGT_H

#include "csprite.h"
#include "widget.h"

// Each icon holds a reference to its sprite.
class iconWidget : public widget {
public:
    // Plain icons start at the widget origin. Centered icons sit two
    // pixels above the bottom edge. Creature portraits use the crop
    // rectangle of the waiting pose.
    enum EIconStyle {
        ICON_STYLE_PLAIN = 0x10,
        ICON_STYLE_CENTERED = 0x11,
        ICON_STYLE_CREATURE = 0x12
    };

    iconWidget();
    void initialize(int x, int y, int w, int h, int id, const char* image,
                    int frame, int sequence, bool flipped,
                    unsigned int back_color, int style);

    CSprite* Sprite;
    int Frame;
    int seqId;
    bool IsFlipped;
    int PostPostWalkSequence;
    unsigned short BackColor;
    iconWidget(int x, int y, int w, int h, int id, const char* image,
               int frame, int sequence, bool flipped,
               unsigned back_color, int style);
    virtual ~iconWidget();  // retail 0x4ea7b0
    virtual int Main(message& msg);
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;
    virtual int GetRealHeight() const;
    virtual int GetRealWidth() const;
    virtual bool handle_click(bool down_click,
                                       bool right_click);

    void SetIconFrame(int newFrame);
    void SetIconSequence(int new_sequence);
    void SetPalette(const char* palette_name);
    void SetPlayerPaletteColors(int whichPlayer);
    void SetSprite(const char* new_sprite);
    void NextRandomFrame();
    void NextRandomSiegeEngineFrame();
};

#endif  /* HOMM3_ICONWDGT_H */
