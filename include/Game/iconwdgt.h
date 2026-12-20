#ifndef HOMM3_ICONWDGT_H
#define HOMM3_ICONWDGT_H

#include "csprite.h"
#include "widget.h"

// Frame size of the player flags in itgflags.def.
const short FLAG_WIDTH = 15;
const short FLAG_HEIGHT = 20;

// Each icon holds a reference to its sprite.
class iconWidget : public widget {
public:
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
               int frame = 0, int sequence = 0, bool flipped = false,
               unsigned back_color = 0, int style = widget::ICON_WIDGET);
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
