#ifndef HOMM3_UNIVERSITY_WINDOW_H
#define HOMM3_UNIVERSITY_WINDOW_H

#include <vector>

#include "fixed_ints.h"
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
    bool m_click;
    TSecondarySkill m_skill;

    type_university_skill_button(i32 _x, i32 _y, i32 _width, i32 _height,
                                 i32 new_id, const char* _image,
                                 TSecondarySkill new_skill);
    virtual bool handle_click(bool down_click,
                                       bool right_click);
    void set_skill(TSecondarySkill new_skill, bool new_click);
};

struct type_university_skill {
    type_university_skill_button* m_button;
    iconWidget* m_topBar;
    iconWidget* m_bottomBar;
    textWidget* m_textWidget;
    TSecondarySkill m_skill;
};

class type_university_window : public CAdvPopup {
public:
    enum { TUITION = UNIVERSITY_TUITION };

    // Univcolr.def uses the same frame above and below each skill.
    enum ESkillBarFrame {
        SKILL_BAR_KNOWN = 0,
        SKILL_BAR_AVAILABLE = 1,
        SKILL_BAR_UNAVAILABLE = 2
    };

    // The town university uses a Conflux building image. A University of
    // ERA can have a name of its own.
    type_university_window(hero* new_hero, const type_university* university,
                           bool townUniversity, const char* name = NULL);
    virtual void DoModal(bool bFade);
    // As long as the right button is down, at the mouse.
    void QuickView();
    static bool atSkillLimit(const hero& student);
    static bool buySkill(hero& student, TSecondarySkill skill, i32 payer);
    void skill_click(TSecondarySkill skill);
    virtual i32 ExitDialog(message& msg);

protected:
    virtual void handle_widget_hover(widget* current_widget);
    void set_selection_mode();
    void update_skill_button(type_university_skill& skill);
    virtual i32 WindowHandler(message& msg);

    static i32 cancel_click(message& msg);
    static i32 exit_click(message& msg);
    static i32 purchase_click(message& msg);

    hero* current_hero;
    class type_func_button* purchase_button;
    textWidget* purchase_title_widget;
    textWidget* purchase_text_widget;
    textWidget* rollover_widget;
    type_university_skill skills[UNIVERSITY_SKILL_COUNT];
    type_university_skill selected_skill;
    std::vector<widget*> selection_widgets;
    std::vector<widget*> purchase_widgets;
};

#endif
