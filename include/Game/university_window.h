#ifndef HOMM3_UNIVERSITY_WINDOW_H
#define HOMM3_UNIVERSITY_WINDOW_H

#include <vector>

#include "advmgr_objects.h"
#include "advmgr_popup.h"
#include "herospec.h"
#include "iconwdgt.h"
#include "textwdgt.h"
class hero;
struct type_university;
class type_university_window;

class type_university_skill_button : public iconWidget {
public:
    bool m_click;                // +0x48
    TSecondarySkill m_skill;     // +0x4c

    type_university_skill_button(long _x, long _y, long _width, long _height,
                                 long new_id, const char* _image,
                                 TSecondarySkill new_skill);
    virtual bool handle_click(bool down_click,
                                       bool right_click);
    void set_skill(TSecondarySkill new_skill, bool new_click);
};
SIZE(type_university_skill_button, 0x50);

struct type_university_skill {
    type_university_skill_button* m_button;
    iconWidget* m_topBar;
    iconWidget* m_bottomBar;
    textWidget* m_textWidget;
    TSecondarySkill m_skill;
};
SIZE(type_university_skill, 0x14);

class type_university_window : public CAdvPopup {
public:
    enum { TUITION = UNIVERSITY_TUITION };

    // Univcolr.def uses the same frame above and below each skill.
    enum ESkillBarFrame {
        SKILL_BAR_KNOWN = 0,
        SKILL_BAR_AVAILABLE = 1,
        SKILL_BAR_UNAVAILABLE = 2
    };

    // The town university uses a Conflux building image.
    type_university_window(hero* new_hero, const type_university* university,
                           bool townUniversity);
    virtual void DoModal(bool bFade);  // slot 6
    void skill_click(TSecondarySkill skill);
    virtual int ExitDialog(message& msg);  // slot 14

protected:
    virtual void handle_widget_hover(widget* current_widget);  // slot 4
    void set_selection_mode();
    void update_skill_button(type_university_skill& skill);
    virtual int WindowHandler(message& msg);

    static int cancel_click(message& msg);
    static int exit_click(message& msg);
    static int purchase_click(message& msg);

    hero* current_hero;                       // +0x60
    class type_func_button* purchase_button; // +0x64
    textWidget* purchase_title_widget;        // +0x68 (unused by Complete)
    textWidget* purchase_text_widget;         // +0x6c
    textWidget* rollover_widget;              // +0x70
    type_university_skill skills[UNIVERSITY_SKILL_COUNT];  // +0x74 .. +0xc3
    type_university_skill selected_skill;      // +0xc4 .. +0xd7
    std::vector<widget*> selection_widgets;    // +0xd8
    std::vector<widget*> purchase_widgets;     // +0xe8
};
SIZE(type_university_window, 0xf8);

#endif  /* HOMM3_UNIVERSITY_WINDOW_H */
