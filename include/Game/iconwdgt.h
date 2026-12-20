#ifndef HOMM3_ICONWDGT_H
#define HOMM3_ICONWDGT_H

#include "csprite.h"
#include "widget.h"

// Frame size of the player flags in itgflags.def.
const short FLAG_WIDTH = 15;
const short FLAG_HEIGHT = 20;

// TwCrPort.def supplies the creature portrait and its selection frame.
// The narrower rows on the exchange and overview screens use CPrSmall.def.
#define STACK_ICON_WIDTH 58
#define STACK_ICON_HEIGHT 64
#define SMALL_STACK_ICON_SIZE 32

// The quick views put the count two pixels below the creature portrait.
#define SMALL_STACK_COUNT_OFFSET (SMALL_STACK_ICON_SIZE + 2)

// ITPT.def holds town portraits and Crest58.def holds player crests.
#define TOWN_PORTRAIT_WIDTH 58
#define TOWN_PORTRAIT_HEIGHT 64
#define PLAYER_CREST_WIDTH 58
#define PLAYER_CREST_HEIGHT 64

// The hero screen uses PSkil42.def and SecSkill.def. The exchange
// and overview screens use PSkil32.def and SecSk32.def.
#define PRIMARY_SKILL_ICON_SIZE 42
#define SECONDARY_SKILL_ICON_SIZE 44
#define SMALL_PRIMARY_ICON_SIZE 32
#define SMALL_SECONDARY_ICON_SIZE 32

// The exchange and kingdom overview show Un32.def for the specialty.
// IMrl30.def and ILck30.def are the smaller morale and luck icons.
#define SMALL_SPECIALTY_ICON_SIZE 32
#define SMALL_MORALE_LUCK_WIDTH 30
#define SMALL_MORALE_LUCK_HEIGHT 20

// SysOpChk.def marks the switches in both options windows.
#define OPTION_CHECK_WIDTH 32
#define OPTION_CHECK_HEIGHT 24

// Each volume bar uses ten SysLB.def icons with a pixel between them.
#define VOLUME_STEP_WIDTH 18
#define VOLUME_STEP_HEIGHT 36

// Artifact.def includes the equipment overlays.
#define ARTIFACT_ICON_SIZE 44

// Resource.def supplies square icons for trade and recruitment.
#define RESOURCE_ICON_SIZE 32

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
