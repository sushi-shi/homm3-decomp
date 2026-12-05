#ifndef HOMM3_UNIVERSITY_WINDOW_H
#define HOMM3_UNIVERSITY_WINDOW_H

#include <vector>

#include "advmgr_popup.h"
#include "herospec.h"
#include "iconwdgt.h"
#include "textwdgt.h"
class hero;
struct type_university;
class type_university_window;

// The university purchase callback reads the Basic entry of
// gSecondarySkillLevels (text.h), the three-entry Basic/Advanced/Expert
// display-name row, when composing its skill dialog.

// Retail's two inlined constructor sites prove the iconWidget base followed
// by the byte click latch and dword skill at +0x48/+0x4c. Dreamcast preserves
// both the class identity and the source-level constructor/handle_click
// boundaries even though Complete inlines the constructor into this TU.
class type_university_skill_button : public iconWidget {
public:
    unsigned char m_click;       // +0x48
    TSecondarySkill m_skill;     // +0x4c

    type_university_skill_button(long _x, long _y, long _width, long _height,
                                 long new_id, const char* _image,
                                 TSecondarySkill new_skill);
    virtual bool handle_click(bool down_click,
                                       bool right_click);
    void set_skill(TSecondarySkill new_skill, bool new_click);
};
SIZE(type_university_skill_button, 0x50);

// The retail constructor and update path prove this complete 0x14-byte
// record: the button, two coloured bars and label occupy the first four
// dwords, followed by the TSecondarySkill. Dreamcast proves the record's
// identity and the containing window's four-plus-one arrangement.
struct type_university_skill {
    type_university_skill_button* m_button;
    iconWidget* m_topBar;
    iconWidget* m_bottomBar;
    textWidget* m_textWidget;
    TSecondarySkill m_skill;
};
SIZE(type_university_skill, 0x14);

// Retail's +0x70 rollover pointer and +0x74 skill-array accesses translate
// DC's +0x68/+0x6c fields by exactly the eight-byte CAdvPopup widening already
// proven in advmgr_popup.h. The constructor and callbacks below complete the
// translated tail through the two VC6 vectors at +0xd8 and +0xe8.
class type_university_window : public CAdvPopup {
public:
    // The hero's secondary-skill slot cap, as BOTH university bodies test
    // it (`cmp dword [hero+0x101], 8`). Scoped to this window because it is
    // the only consumer that compares for EQUALITY; events.obj's own
    // readers spell the same cap as `< 8` / `>= 8`.
    enum { TUITION = 2000, MAX_SECONDARY_SKILLS = kNumSecSkillsPerHero };

    // Dreamcast names this member sequence at +0x58..+0xdc. Retail shifts it
    // by the byte-proven eight-byte CAdvPopup widening; the constructor and
    // modal/callback bodies independently corroborate every used offset.

protected:
    hero* current_hero;                       // +0x60
    class type_func_button* purchase_button; // +0x64
    textWidget* purchase_title_widget;        // +0x68 (unused by Complete)
    textWidget* purchase_text_widget;         // +0x6c
    textWidget* rollover_widget;              // +0x70
    type_university_skill skills[4];           // +0x74 .. +0xc3
    type_university_skill selected_skill;      // +0xc4 .. +0xd7
    std::vector<widget*> selection_widgets;    // +0xd8
    std::vector<widget*> purchase_widgets;     // +0xe8

public:
    // Retail 0x5ef500. `bTownUniversity` is the retail-added third
    // parameter the Dreamcast pair does not have, and both image-wide
    // call sites name it: the map object's visit (0x4aa526) passes 0,
    // the town building's page (0x5d2f26) passes 1, and the constructor
    // gates one extra 0x48-byte widget on it.
    type_university_window(hero* newHero, const type_university* university,
                           unsigned char townUniversity);
    virtual void DoModal(bool bFade);  // slot 6

    // DC message-reference override; retail slot 9 folds at 0x5666f0.

protected:
    virtual int WindowHandler(message& msg);

public:
    void skill_click(TSecondarySkill skill);

protected:
    virtual void handle_widget_hover(widget* current_widget);  // slot 4

public:
    virtual int ExitDialog(message& msg);  // slot 14

protected:
    void set_selection_mode();
    void update_skill_button(type_university_skill& skill);
    static int cancel_click(message& msg);
    static int exit_click(message& msg);
    static int purchase_click(message& msg);
};
SIZE(type_university_window, 0xf8);

#endif  /* HOMM3_UNIVERSITY_WINDOW_H */
