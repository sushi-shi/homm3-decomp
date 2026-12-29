#ifndef HOMM3_ERA_PANELS_H
#define HOMM3_ERA_PANELS_H
// Windows that change their contents while they are open, as the plugins' windows with
// pages do. Such a window describes what it shows as a list of parts and writes the list
// anew after each change. Only sliders and text fields are widgets of the game.
#include "era_frame.h"
#include "era_pixels.h"
#include "font.h"
#include "slider.h"
#include "textntry.h"

#include <map>
#include <string>
#include <vector>

class CSprite;

namespace Era {
// A colour as the screen stores it, from 0 to 255 for each channel.
int screenColor(int red, int green, int blue);
// The same from the 16 bits of the original's templates.
int screenColor(int rgb565);
// H3RGB888::Darken and Lighten: the brightest channel changes by "step", the hue stays.
void shiftLight(Bitmap16Bit& picture, int left, int top, int w, int h, int step);

enum { FrameColor = 0xeeaf, LineColor = 0xbca8, TableColor = 0x7328, DarkColor = 0x5a03 };

// One thing in the window.
//
//   Outline  +------+   Strip  .------.   the leather of the window, darker, with
//            |      |          | text |   an edge as if it lay lower
//            +------+          '------'
//   Shade    the same without the edge
//   Label    text       Press  [ text ]   a button with a frame for each of its states
//   Icon     a frame of a .def            Plate   a .pcx
//   Canvas   a picture that the window has drawn itself, with a text over it
struct Part {
    enum Kind { Outline, Strip, Shade, Label, Icon, Plate, Press, Canvas };
    Kind kind;
    int x, y, w, h;
    int color;             // of the screen for an outline, else a font::TColor
    unsigned justify;
    const char* letters;   // the font
    std::string text;
    std::string picture;
    const Bitmap16Bit* canvas;
    int group, frame;
    int down, dim;         // the frames of a button that is pressed or useless
    int light;             // selector palette in percent, or zero to shade the background in place
    bool glows;            // has a frame around it while the mouse is over it, a canvas on its edge
    bool marked;           // has it always
    bool useless;
    bool atOnce;           // acts when the button goes down
    bool keepHover;        // a left press alone leaves the previous hover target in place
    int action, value;     // what a click means to the window. Zero is nothing
    std::vector<int> keys; // press it too
    std::string hint;

    Part& does(int what, int which = 0) { action = what; value = which; return *this; }
    Part& says(const std::string& line) { hint = line; return *this; }
    Part& key(int code) { keys.push_back(code); return *this; }
    bool holds(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};

class PanelWindow;

// The slider of a list. The window names it with a number.
class PanelSlider : public slider {
    PanelWindow& m_window;

public:
    const int name;
    PanelSlider(PanelWindow& window, int name, bool keys);
    // Next to a list of which "shown" of "rows" fit. It keeps its place as far as possible.
    void place(int x, int y, int h, int rows, int shown);
    void keys(bool on) { hotKeys = on; }
    // Other pictures than the game's: a .def with its frames, and a .pcx between the arrows.
    void dress(const char* sprite, const char* track);
    // Moves it without telling the window.
    void put(int state)
    {
        SetState(state);
        oldState = currentState;
    }
    virtual void on_state_change();
    virtual void Draw() const;

private:
    std::string m_track;
};

// A line to write in. The keys that lead through the window go past it.
class PanelField : public textEntryWidget {
public:
    PanelField(int x, int y, int w, int h, int length, int color, int id);
    virtual bool IgnoreKey(message& msg);
};

//   PlainFrame   a black line, two golden ones, a black one      BoxFrame   as around the
//                |#=|   |=#|  the brighter of them is the left                boxes of the game
//                             and the upper one on every side
//   ListFrame    flat rows with one outline around the whole list
//   Bare         only what build() writes
class PanelWindow : public FrameWindow {
    friend class PanelPainter;
    friend class PanelListener;
    friend class PanelSlider;

    std::map<std::string, CSprite*> m_sprites;
    std::map<std::string, font*> m_fonts;
    int m_pressed, m_pressedKey;
    int m_mouseX, m_mouseY;
    int m_over;             // the part under the mouse
    bool m_leaving;
    int m_result;
    const int m_border;

    int listen(message& msg);
    int partAt(int px, int py) const;
    void pointAt(const message& msg);
    void press(int part);

protected:
    std::vector<Part> m_parts;

    enum Border { PlainFrame, BoxFrame, Bare, ListFrame };
    PanelWindow(int x, int y, int w, int h, bool shadow = true, Border border = PlainFrame);
    virtual ~PanelWindow();
    // Ends the constructor of a window: its widgets are complete.
    void ready();

    Part& part(Part::Kind kind, int x, int y, int w, int h);
    Part& outline(int x, int y, int w, int h, int color = FrameColor);
    Part& strip(int x, int y, int w, int h, const std::string& text, int light = 0);
    Part& shade(int x, int y, int w, int h, const std::string& text, const char* letters, int color);
    Part& label(int x, int y, int w, int h, const std::string& text, const char* letters, int color, unsigned justify = 0);
    Part& icon(int x, int y, const char* sprite, int frame, int group = 0);
    Part& plate(int x, int y, int w, int h, const char* picture);
    Part& pressable(int x, int y, int w, int h, const char* sprite, const std::string& text, const char* letters, int color);
    // The picture belongs to the window and stays as long as the part.
    Part& canvas(int x, int y, const Bitmap16Bit& picture);

    // The sprite stays with the window. NULL and a line in the log if there is none.
    CSprite* sprite(const char* name);
    font* letters(const char* name);
    int textWidth(const char* letters, const std::string& text);
    // The original counts one more point for each line than the font has.
    int textHeight(const char* letters, const std::string& text, int w);

    // Writes the parts.
    virtual void build() = 0;
    virtual void act(int action, int value) = 0;
    virtual void explain(int action, int value) {}
    virtual void scrolled(PanelSlider& slider) { refresh(); }
    // The hint of the part under the mouse. Empty for none.
    virtual void hinted(const std::string& hint) {}
    // A key goes down. "true" if the window has used it.
    virtual bool typed(int code, int modifiers) { return false; }
    // The left button goes down somewhere in the window, before any part gets it.
    virtual void clicked(int px, int py) {}
    // Steps of the mouse wheel, positive away from the player.
    virtual void turned(int steps) {}
    // Nothing happens at the moment.
    virtual void waited() {}
    // A widget of the game reports something.
    virtual void told(const message& msg) {}

    // Rebuild hit targets without forcing a complete repaint.
    void rebuild();
    void paint(const Part& part, bool pressed);
    void refresh();
    void leave(int result);
    int mouseX() const { return m_mouseX - x; }
    void clearPointer() { m_mouseX = m_mouseY = m_over = -1; }
    const Part* partUnderMouse() const { return m_over >= 0 && m_over < m_parts.size() ? &m_parts[m_over] : NULL; }

public:
    virtual int handle_message(message& msg);
    // The result that leave() got.
    int run();
    // For as long as the right button is held.
    void hold();
};

// A list that opens over the window. Only the active mod is disabled.
// A catalogue selector allows choosing the same value again.
struct RowList {
    enum Kind { Mods, Choices };
    Kind kind;
    std::vector<std::string> rows;
    int current, disabled;
    int x, y, w;           // on the screen
    int above;             // where its lower edge is if there is no room below y
    int rowHeight() const { return kind == Mods ? 25 : 24; }
    int pitch() const { return kind == Mods ? 27 : 24; }
};
int chooseRow(const RowList& list);
}
#endif
