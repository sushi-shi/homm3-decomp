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

class type_university_skill_button : public iconWidget {
public:
    bool m_click;
    TSecondarySkill m_skill;

    type_university_skill_button(long _x, long _y, long _width, long _height,
                                 long new_id, const char* _image,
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
    // The hero's secondary-skill slot cap, as BOTH university bodies test
    // it. Scoped to this window because it is the only consumer that
    // compares for EQUALITY.
    enum { TUITION = 2000, MAX_SECONDARY_SKILLS = kNumSecSkillsPerHero };

protected:
    hero* current_hero;
    class type_func_button* purchase_button;
    textWidget* purchase_title_widget;        // (unused by Complete)
    textWidget* purchase_text_widget;
    textWidget* rollover_widget;
    type_university_skill skills[4];
    type_university_skill selected_skill;
    std::vector<widget*> selection_widgets;
    std::vector<widget*> purchase_widgets;

public:
    type_university_window(hero* newHero, const type_university* university,
                           bool townUniversity);
    virtual void DoModal(bool bFade);

    void skill_click(TSecondarySkill skill);

protected:
    void set_selection_mode();
    void update_skill_button(type_university_skill& skill);

    virtual int WindowHandler(message& msg);

    virtual void handle_widget_hover(widget* current_widget);

public:
    virtual int ExitDialog(message& msg);

protected:
    static int cancel_click(message& msg);
    static int exit_click(message& msg);
    static int purchase_click(message& msg);
};

#endif
