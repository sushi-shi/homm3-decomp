#ifndef HOMM3_ERA_MERIT_WINDOWS_H
#define HOMM3_ERA_MERIT_WINDOWS_H
#include <string>

class hero;
class heroWindow;
class type_bottom_view_window;

namespace Era {
struct AchievementResult;

// ERA Scripts 760: all achievements of a hero in fifteen pictures, and the one
// that has just reached a rank.
void showMerits(const hero* who, const AchievementResult* cards);
void showAward(const hero* who, int kind, const AchievementResult& card);

// A message in the panel below the list of heroes, with two pictures and a line
// under each: message type 11 of ERA's dialog plugin. "name" is the portrait of
// a hero or a sprite.
struct NoticePicture {
    std::string name;
    int frame;
    std::string caption;
    NoticePicture() : frame(0) {}
    NoticePicture(const char* file, int number, const char* below) : name(file), frame(number), caption(below) {}
};
void showNotice(const char* text, const NoticePicture& left, const NoticePicture& right, int time);
// The panel for a message, or NULL if it is an ordinary one.
type_bottom_view_window* noticePanel(heroWindow* parent, const std::string& text);
}
#endif
