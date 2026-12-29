// The window with all details of a stack's experience, as "wog native dialogs.era" draws it
// (0x1000B970) from what WoG's engine prepares (crexpo.cpp PrepareInfo, 0x0071EF50).
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "army.h"
#include "armygrp.h"
#include "artifact.h"
#include "creaturetype.h"
#include "cmbtmgr.h"
#include "font.h"
#include "kb.h"
#include "misc.h"
#include "spelldefs.h"
#include "text.h"
#include "textresource.h"
#include "textwdgt.h"
#include "era.h"
#include "era_language.h"
#include "era_commanders.h"
#include "era_creatures.h"
#include "era_frame.h"
#include "era_rank_window.h"
#include "era_ranks.h"
#include "era_settings.h"
#include "era_talents.h"
#include "era_window.h"
#include "bridge.h"

#include <limits.h>
#include <stdio.h>
#include <string>
#include <vector>

namespace Era {

int RankSheet::pointsNeeded() const
{
    const int next = steps[rank + 1];
    return points < unsigned(next) ? next - int(points) : 0;
}

int RankSheet::recruits(unsigned pointsEach, int rankThreshold) const
{
    if (!rankThreshold)
        return 999999;
    const __int64 size = (__int64)pointsEach * count / rankThreshold;
    return size > count ? (size > INT_MAX ? INT_MAX : int(size)) - count : 0;
}

// A cell has eight places and ends at the first space. Ignore the native
// plugin's padding and any bytes past the visible text (0x1000C25A).
std::string RankSheet::cell(const std::string& text)
{
    std::string::size_type end = 0;
    while (end < text.size() && end < 8 && (unsigned char)text[end] > ' ')
        ++end;
    return text.substr(0, end);
}

namespace {
// A line of the table is one gain of the creature, a tile one ability among them.
struct Line {
    std::string caption;
    std::string about;                      // the hint of the caption
    std::string cells[RankSheet::Ranks];
    std::string now;                        // the hint of the numbers
};
struct Ability {
    int picture;                            // of DlgCrExp.def
    int story;                              // the row with the long text, 0 without one
    std::string text;
    std::string hint;
};

enum { MostTiles = 8 };

std::string number(int value)
{
    char text[16];
    sprintf(text, "%d", value);
    return text;
}

std::string number(unsigned value)
{
    char text[16];
    sprintf(text, "%u", value);
    return text;
}

// The numbers of a line stand for a value, a share or for yes and no.
enum Meaning { Value, Percent, YesNo };

// Bon2Str: a value with the sign of its line. Lines with another sign have no numbers.
std::string value(int amount, unsigned char sign)
{
    switch (sign) {
    case '+':
        return (amount >= 0 ? rankText(99) : std::string()) + number(amount);
    case '-':
        return (amount >= 0 ? rankText(221) : std::string()) + number(amount);
    case '%':
        return (amount >= 0 ? rankText(100) : std::string()) + number(amount) + rankText(101);
    case '=':
        return rankText(102) + number(amount);
    }
    return "";
}

std::string spoken(int amount, unsigned char sign, Meaning meaning)
{
    if (meaning == YesNo)
        return rankText(amount == 2 ? 93 : amount == 1 ? 94 : 95);
    return value(amount, meaning == Percent ? '%' : sign);
}

// The kinds of gains that differ in nothing but their texts and pictures. The rows of
// zcrexp.txt: the caption, its hint, the text of the tile and the long text. The pictures
// come in pairs, the second one is for an ability that the stack does not have yet.
struct Gain {
    char kind;
    char detail;         // 0 for any
    short caption;
    short tile;          // 0 without a tile
    short story;
    short picture;
    Meaning meaning;
};
const Gain s_gains[] = {
    {'A', 0, 23}, {'D', 0, 25}, {'H', 0, 27}, {'m', 0, 29}, {'M', 0, 31}, {'S', 0, 33},
    {'O', 0, 35, 237, 365, 1}, {'P', 0, 37, 236, 366, 3}, {'F', 0, 107, 109, 367, 5, YesNo},
    {'R', 0, 110, 238, 368, 7}, {'d', 0, 112, 239, 369, 9}, {'W', 0, 114, 240, 370, 11},
    {'g', 0, 222, 241, 371, 13}, {'i', 0, 116, 118, 372, 15, YesNo}, {'o', 0, 119, 121, 373, 17, YesNo},
    {'f', 'F', 39, 41, 374, 19, YesNo}, {'f', 'S', 42, 44, 375, 21, YesNo},
    {'f', 'B', 45, 47, 376, 23, YesNo}, {'f', 'L', 48, 50, 377, 25, YesNo},
    {'f', '1', 51, 53, 378, 27, YesNo}, {'f', '2', 54, 56, 379, 29, YesNo},
    {'f', '3', 57, 59, 380, 31, YesNo}, {'f', 'P', 60, 62, 381, 33, YesNo},
    {'f', 'E', 63, 65, 382, 35, YesNo}, {'f', 'I', 66, 68, 383, 37, YesNo},
    {'f', 'D', 69, 71, 384, 39, YesNo}, {'f', 'R', 72, 74, 385, 41, YesNo},
    {'f', 'M', 75, 77, 386, 43, YesNo}, {'f', 'U', 78, 80, 387, 45, YesNo},
    {'f', 'A', 81, 83, 388, 47, YesNo}, {'f', 'G', 84, 86, 389, 49, YesNo},
    {'f', 'b', 149, 151, 390, 51, YesNo}, {'f', 'c', 218, 220, 391, 53, YesNo},
    {'f', 'm', 229, 231, 392, 55, YesNo}, {'f', 's', 232, 234, 393, 57, YesNo},
    {'f', 'f', 243, 245, 394, 59, YesNo}, {'f', 'r', 246, 248, 395, 61, YesNo},
    {'f', 'u', 249, 251, 396, 63, YesNo},
    {'B', 0, 88, 90, 397, 65}, {'C', 0, 103, 105, 398, 67}, {'e', 0, 123, 125, 399, 69},
    {'b', 0, 215, 217, 409, 83}, {'E', 0, 252, 254, 410, 85}
};

// Spells that the creature casts at some odds. The tile and the hint have the same text.
struct Cast {
    char kind;
    short caption;
    short story;
    short picture;
};
const Cast s_casts[] = {
    {'c', 130, 402, 75}, {'p', 140, 403, 77}, {'J', 326, 404, 77}, {'j', 329, 404, 77},
    {'a', 146, 405, 79}, {'K', 332, 406, 79}, {'k', 335, 406, 79}
};

// Creatures that join the battle.
struct Summon {
    char kind;
    short caption;
    short story;
    short picture;
};
const Summon s_summons[] = {{'U', 308, 415, 95}, {'u', 312, 416, 97}, {'l', 316, 417, 99}};

// Immunities to spells. "good" tells whether spells that help are among them: row 242
// says that they are, row 320 that they are not.
struct Ward {
    char detail;
    short caption;
    short good;
    short story;
    short picture;
};
const Ward s_wards[] = {
    {'6', 152, 242, 418, 101}, {'1', 152, 320, 419, 101}, {'7', 155, 242, 420, 103}, {'2', 155, 320, 421, 103},
    {'8', 158, 242, 422, 105}, {'3', 158, 320, 423, 105}, {'9', 161, 242, 424, 107}, {'4', 161, 320, 425, 107},
    {':', 164, 242, 426, 109}, {'5', 164, 320, 427, 109}, {'C', 167, 0, 428, 111}, {'R', 170, 0, 429, 113},
    {'a', 173, 242, 430, 115}, {'A', 173, 320, 431, 151}, {'f', 176, 242, 432, 117}, {'F', 176, 320, 433, 153},
    {'w', 179, 242, 434, 119}, {'W', 179, 320, 435, 155}, {'e', 182, 242, 436, 121}, {'E', 182, 320, 437, 157},
    {'L', 185, 0, 438, 123}, {'0', 188, 0, 439, 125}, {'M', 191, 0, 440, 127}, {'I', 194, 0, 441, 129},
    {'P', 197, 0, 442, 131}, {'N', 200, 0, 443, 133}, {'B', 203, 0, 444, 135}, {'K', 206, 0, 445, 137},
    {'H', 209, 0, 446, 139}, {'S', 212, 0, 447, 141}, {'O', 266, 0, 448, 143}, {'D', 269, 0, 449, 145},
    {'p', 272, 0, 450, 147}, {'m', 275, 0, 451, 149}
};

std::string creatures(int unit)
{
    return unitAvailable(unit) ? akCreatureTypeTraits[unit].m_plural_name : "";
}

std::string spellName(int spell)
{
    return unsigned(spell) < kNumSpellsAndCreatureEffects ? akSpellTraits[spell].m_name : "";
}

// The text of a mastery. From four on it is a spell of the whole army.
std::string mastery(int level) { return rankText(level > 3 ? 263 + level - 4 : 135 + level); }

// ------------------------------------------------ what the window tells

class Report {
    const RankSheet& m_sheet;

    void fill(Line& line, const Talent& t, Meaning meaning)
    {
        for (int i = 0; i < RankSheet::Ranks; ++i)
            line.cells[i] = RankSheet::cell(spoken(t.level[i], t.detail, meaning));
    }

    Line begin(int caption)
    {
        Line line;
        line.caption = rankText(caption);
        line.about = rankText(caption + 1);
        return line;
    }

    bool full() const { return tiles.size() >= MostTiles; }

    void tile(const Line& line, const std::string& text, int story, int picture, bool has)
    {
        if (full())
            return;
        Ability one;
        one.picture = has ? picture : picture + 1;
        one.story = story;
        one.text = line.caption + "\n" + text;
        one.hint = line.now;
        tiles.push_back(one);
    }

    void standing(Line& line, const Talent& t, Meaning meaning)
    {
        const int level = t.level[m_sheet.rank];
        line.now = rankText(92) + (meaning == YesNo ? rankText(level == 2 ? 96 : level == 1 ? 97 : 98)
                                                    : value(level, t.detail)) + " [ " + line.caption + " ] ";
    }

    bool plain(const Talent& t)
    {
        for (int i = 0; i < sizeof(s_gains) / sizeof(s_gains[0]); ++i) {
            const Gain& g = s_gains[i];
            if (g.kind != t.kind || (g.detail && (unsigned char)g.detail != t.detail))
                continue;
            const int level = t.level[m_sheet.rank];
            Line line = begin(g.caption);
            fill(line, t, g.meaning);
            standing(line, t, g.meaning);
            if (g.tile)
                tile(line, rankText(g.tile), g.story, g.picture, g.meaning == YesNo ? level == 1 : level != 0);
            lines.push_back(line);
            return true;
        }
        return false;
    }

    bool cast(const Talent& t)
    {
        for (int i = 0; i < sizeof(s_casts) / sizeof(s_casts[0]); ++i) {
            const Cast& c = s_casts[i];
            if (c.kind != t.kind)
                continue;
            const std::string what = rankText(c.caption + 2) + spellName(t.detail);
            Line line = begin(c.caption);
            if (unsigned(t.detail) < kNumSpellsAndCreatureEffects)
                line.now = what + rankText(321) + number(t.level[m_sheet.rank]) + rankText(101);
            // Behind the last tile the engine leaves this line without numbers.
            if (!full())
                fill(line, t, Percent);
            tile(line, what, c.story, c.picture, t.level[m_sheet.rank] != 0);
            lines.push_back(line);
            return true;
        }
        return false;
    }

    bool summon(const Talent& t)
    {
        for (int i = 0; i < sizeof(s_summons) / sizeof(s_summons[0]); ++i) {
            const Summon& s = s_summons[i];
            if (s.kind != t.kind)
                continue;
            Line line = begin(s.caption);
            fill(line, t, Percent);
            line.now = rankText(s.caption + 2);
            tile(line, rankText(s.caption + 3) + creatures(t.detail), s.story, s.picture,
                 t.level[m_sheet.rank] != 0);
            lines.push_back(line);
            return true;
        }
        return false;
    }

    // A kind of immunity that the engine does not know has no line.
    void ward(const Talent& t)
    {
        for (int i = 0; i < sizeof(s_wards) / sizeof(s_wards[0]); ++i) {
            const Ward& w = s_wards[i];
            if ((unsigned char)w.detail != t.detail)
                continue;
            Line line = begin(w.caption);
            fill(line, t, YesNo);
            standing(line, t, YesNo);
            tile(line, rankText(w.caption + 2) + (w.good ? rankText(w.good) : std::string()), w.story, w.picture,
                 t.level[m_sheet.rank] != 0);
            lines.push_back(line);
            return;
        }
    }

    // Above 200 the number stands for less damage, in steps of ten percent.
    void hatred(const Talent& t)
    {
        const int level = t.level[m_sheet.rank];
        const bool less = level > 200;
        Line line = begin(126);
        if (less)
            line.about = rankText(144);
        for (int i = 0; i < RankSheet::Ranks; ++i)
            line.cells[i] = RankSheet::cell(value((t.level[i] > 200 ? 200 - t.level[i] : t.level[i]) * 10, '%'));
        line.now = rankText(129) + creatures(t.detail) + rankText(324) +
            value((less ? 200 - level : level) * 10, '%') + rankText(less ? 323 : 322);
        tile(line, rankText(less ? 145 : 128) + creatures(t.detail), 400, 71, level != 0);
        lines.push_back(line);
    }

    void regeneration(const Talent& t)
    {
        const int level = t.level[m_sheet.rank];
        Line line = begin(224);
        for (int i = 0; i < RankSheet::Ranks; ++i)
            line.cells[i] = RankSheet::cell(value(t.level[i], '='));
        line.now = rankText(226) + number(t.detail) + rankText(227) + number(level) + rankText(228);
        tile(line, line.now, 401, 73, level != 0);
        lines.push_back(line);
    }

    void enchantment(const Talent& t)
    {
        const int level = t.level[m_sheet.rank];
        Line line = begin(133);
        for (int i = 0; i < RankSheet::Ranks; ++i)
            line.cells[i] = RankSheet::cell(mastery(t.level[i]));
        if (level >= 4 && level <= 6)
            line.now = rankText(level == 4 ? 143 : level == 5 ? 235 : 255);
        else {
            char text[512];
            _snprintf(text, sizeof(text) - 1, rankText(139).c_str(), rankText(135 + level).c_str());
            text[sizeof(text) - 1] = 0;
            line.now = text;
        }
        line.now += spellName(t.detail);
        tile(line, line.now, 407, 81, level != 0);
        lines.push_back(line);
    }

    // From 100 on the detail gives the odds, below the part that is held off.
    void shield(const Talent& t)
    {
        const bool odds = t.detail >= 100;
        Line line = begin(257);
        fill(line, t, Percent);
        line.now = odds ? rankText(259) + number(t.detail - 100) + rankText(260)
                        : rankText(261) + number(t.detail + 1) + rankText(262);
        tile(line, line.now, odds ? 411 : 412, odds ? 87 : 89, t.level[m_sheet.rank] != 0);
        lines.push_back(line);
    }

    void gating(const Talent& t)
    {
        const bool kind = t.detail == '=';
        Line line = begin(302);
        fill(line, t, kind ? YesNo : Percent);
        line.now = rankText(kind ? 304 : 305);
        tile(line, rankText(kind ? 306 : 307), kind ? 413 : 414, kind ? 91 : 93, t.level[m_sheet.rank] != 0);
        lines.push_back(line);
    }

    void unknown(const Talent& t)
    {
        const bool flag = t.kind == 'f';
        Line line;
        line.caption = rankText(flag ? 87 : 91);
        fill(line, t, flag ? YesNo : Value);
        standing(line, t, flag ? YesNo : Value);
        lines.push_back(line);
    }

    void ranks()
    {
        Line share = begin(19), points = begin(21);
        for (int i = 0; i < RankSheet::Ranks; ++i) {
            share.cells[i] = RankSheet::cell(number(int(__int64(m_sheet.steps[i]) * 100 / max(m_sheet.tenth, 1))) + "%");
            points.cells[i] = RankSheet::cell(number(m_sheet.steps[i]));
        }
        lines.push_back(share);
        lines.push_back(points);
    }

public:
    std::vector<Line> lines;
    std::vector<Ability> tiles;
    std::string about;
    std::string banner;    // the hint of the banner

    // "gives" when the hero can take the banner back.
    Report(const RankSheet& sheet, const army* fighter, bool gives) : m_sheet(sheet)
    {
        ranks();
        // CrExpBon::ShowInfo (crexpo.cpp 4055) reads the battle slot's
        // lines, including any abilities the Difficulty Mod gave a guard.
        const Talent* all = plugins() ? talents(sheet.rankUnit, fighter) : NULL;
        for (int i = 0; all && i < TALENTS; ++i) {
            const Talent& t = all[i];
            if (!t.kind || plain(t) || cast(t) || summon(t))
                continue;
            switch (t.kind) {
            case 'h': hatred(t); break;
            case 'r': regeneration(t); break;
            case 's': enchantment(t); break;
            case 'w': ward(t); break;
            case 'L': shield(t); break;
            case 'G': gating(t); break;
            default: unknown(t); break;
            }
        }
        if (sheet.banner < 0)
            banner = rankText(362);
        else {
            const std::string bonus = rankText(340 + sheet.banner);
            char text[512];
            _snprintf(text, sizeof(text) - 1, rankText(364).c_str(), bonus.c_str());
            text[sizeof(text) - 1] = 0;
            banner = text;
            if (!full()) {
                Ability one;
                one.picture = one.story = 0;
                one.text = rankText(gives ? 452 : 453) + "\n" + bonus;
                one.hint = rankText(454);
                tiles.push_back(one);
            }
        }
        const bool many = sheet.count > 1;
        about = (many ? number(sheet.count) + " " : std::string()) + rankText(sheet.rank + 1) + " " +
            GetArmyName(TCreatureType(sheet.unit), many ? 2 : 1) + rankText(14) + number(sheet.rank) +
            rankText(many ? 16 : 15) + number(sheet.points) + rankText(17) + number(sheet.tenth + sheet.reserve) +
            rankText(18);
    }
};

// ------------------------------------------------ the numbers behind it

// _New_Dlg_ExpaMon_Case8, 0x1000A720.
//
//   +------------------------------+
//   |           [picture]          |
//   |   STACK EXPERIENCE DETAILS   |
//   | Creature Type:      Pikeman  |  eleven lines of 20 pixels
//   | ...                          |
//   |            [ OK ]            |  not in the popup, which is lower
//   +------------------------------+
class DetailsWindow : public FrameWindow {
    enum { Rows = 11, Name = 10, Number = 22, Large = 430, Small = 390 };

    void row(int i, const std::string& text)
    {
        append(new textWidget(24, 150 + i * 20, width - 48, 20, text.c_str(), dialogFont(MediumFont), font::PRIMARY,
                              Number + i, font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    }

public:
    // The lines wnd.dlg_crexpo of WoG/lang/wnd.json.
    DetailsWindow(const RankSheet& s, bool popup) : FrameWindow(-1, -1, 440, popup ? Small : Large)
    {
        frame(gpGame->GetLocalPlayerGamePos(), false);
        append(new iconWidget(width / 2 - 41, 26, 82, 93, 2, "PSKILL.def", 4));
        append(new textWidget(20, 126, width - 40, 20, modText("wnd.dlg_crexpo.line0"), dialogFont(BigFont),
                              font::WHITE_PLAYER, 5, font::CENTER_JUSTIFIED));
        for (int i = 0; i < Rows; ++i)
            append(new textWidget(24, 150 + i * 20, width - 48, 20,
                                  modText("wnd.dlg_crexpo.line" + number(i + 1)), dialogFont(MediumFont), font::HEADING,
                                  Name + i, font::VERT_CENTER_JUSTIFIED));
        char text[64];
        row(0, GetArmyName(TCreatureType(s.unit), 1));
        row(1, rankText(s.rank + 1) + " (" + number(s.rank) + ")");
        row(2, number(s.points));
        row(3, number(s.pointsNeeded()));
        sprintf(text, "%d%% (%d)", int(__int64(s.single) * 100 / max(s.tenth, 1)), s.single);
        row(4, text);
        row(5, number(s.count));
        row(6, number(s.recruits(s.points, s.steps[s.rank])));
        sprintf(text, "%f", s.share / 100.0);
        row(7, text);
        row(8, "0.750000");
        row(9, number(s.reserve));
        row(10, number(s.recruits(s.reserve + s.tenth, s.tenth)));
        if (!popup) {
            okay(width / 2 - 32, height - 52, DIALOG_RETURN_OK, "iOkay.def", KEYCODE_ENTER);
            static_cast<button*>(GetWidget(DIALOG_RETURN_OK))->set_hotkey(KEYCODE_ESCAPE);
        }
    }

    virtual int handle_message(message& msg)
    {
        if (msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_DESELECT && msg.codeY == DIALOG_RETURN_OK)
            return finish(msg, msg.codeY);
        return MESSAGE_DISPATCH_CONSUME;
    }

    static void open(const RankSheet& sheet, bool popup)
    {
        if (!havePicture("with the details of the experience", "PSKILL.def", true))
            return;
        DetailsWindow window(sheet, popup);
        if (popup)
            gpWindowManager->DoQuickView(&window);
        else
            window.show();
    }
};

// ------------------------------------------------ the bonus of the banner

// _New_Dlg_ExpaMon_BannerDlg, 0x1000B120.
//
//   +--------------------------------+
//   |   Activate an Artifact option  |
//   | |(o) +2 Health plus ...      | |  nine rows of 27 pixels
//   | |( ) +2 Attack plus ...      | |
//   |             [ OK ]             |
//   +--------------------------------+
class BonusWindow : public FrameWindow {
    enum { Rows = 9, RowHeight = 27, Top = 66, Outline = 10, Words = 20, Mark = 30 };
    int& m_kind;

    void draw(int row, bool marked)
    {
        append(new button(22, Top + row * RowHeight, 420, 18, Mark + row, "radiobttn.def", marked ? 2 : 0,
                          marked ? 3 : 1));
    }

public:
    explicit BonusWindow(int& kind) : FrameWindow(-1, -1, 460, 360), m_kind(kind)
    {
        frame(gpGame->GetLocalPlayerGamePos(), false);
        append(new textWidget(18, 30, 424, 30, rankText(339).c_str(), dialogFont(BigFont), font::HEADING, 3,
                              font::CENTER_JUSTIFIED));
        for (int i = 0; i < Rows; ++i) {
            const int top = Top + i * RowHeight;
            outline(18, top - 4, 424, 24, Outline + i, dull());
            append(new textWidget(44, top, 394, 16, rankText(340 + i).c_str(), dialogFont(SmallFont), font::PRIMARY,
                                  Words + i, font::VERT_CENTER_JUSTIFIED));
            draw(i, i == kind);
        }
        okay(width / 2 - 32, height - 50, DIALOG_RETURN_OK, "iOkay.def", KEYCODE_ENTER);
    }

    virtual int handle_message(message& msg)
    {
        if (msg.id != MESSAGE_WIDGET || msg.codeX != widget::WIDGET_DESELECT)
            return MESSAGE_DISPATCH_CONSUME;
        if (msg.codeY == DIALOG_RETURN_OK)
            return finish(msg, msg.codeY);
        const int row = msg.codeY - Mark;
        if (unsigned(row) < Rows) {
            m_kind = row;
            for (int i = 0; i < Rows; ++i) {
                button* mark = static_cast<button*>(GetWidget(Mark + i));
                mark->SetFrames(i == row ? 2 : 0, i == row ? 3 : 1);
            }
            DrawWindow(true);
        }
        return MESSAGE_DISPATCH_CONSUME;
    }

    void run() { show(); }
};

// ------------------------------------------------ the window itself

//   +-----------------------------------------------------------+
//   |  [creature]         Stack Experience                      |
//   |  Artifact |          Basic  Novice  Trained ...           |
//   |  [banner] | % Exp. Ranks 0%    5%     11%                 |  a line for each gain,
//   |           | Attack       +0   |+1|    +1                  |  the present rank framed
//   |  [tile] text                    [tile] text               |  up to four rows of tiles
//   |  100 Novice Pikemen [Rank 1] have ...   [upgrade]  [ OK ] |
//   |  hint                                                     |
//   +-----------------------------------------------------------+
class RankWindow : public HintWindow {
    enum Item {
        Upgrade = 1, Hint, Title, About, Portrait, Edging, Word, Box, Banner, Heads,
        Captions, Numbers = 30, Tiles = 50, Column = 100
    };
    enum { Least = 7, LineHeight = 16, TileHeight = 52, TileRight = 400, Step = 56, TablePlace = 50 };

    const RankSheet& m_sheet;
    const Report& m_report;
    const RankSubject m_subject;
    const StackSelection m_selection;
    const bool m_upgraded;

    static int tableHeight(const Report& r) { return max(int(r.lines.size()), int(Least)) * LineHeight; }
    static int heightFor(const Report& r)
    {
        return tableHeight(r) + 132 + (int(r.tiles.size()) + 1) / 2 * TileHeight;
    }

    bool current() const { return !m_subject.group || m_selection.current(m_subject.group, m_subject.slot); }
    bool changes() const { return m_subject.group && !m_upgraded && current(); }

    bool chooseBonus()
    {
        if (!changes() || m_sheet.banner < 0) {
            // 0x1000B4E7 dismisses the right-click hint on release.
            NormalDialog(rankText(454).c_str(), NORMAL_DIALOG_POPUP);
            return false;
        }
        if (!havePicture("with the bonus of a banner", "radiobttn.def", true))
            return false;
        int kind = m_sheet.banner;
        {
            BonusWindow window(kind);
            window.run();
        }
        if (kind == m_sheet.banner || !changes())
            return false;
        changeBanner(m_subject, kind);
        return true;
    }

    static bool ofTable(int item)
    {
        return item == Portrait || item == Edging || (item >= Heads && item < Numbers + 16);
    }

public:
    // The button for the upgrade ends the window with its own number.
    enum { Other = Upgrade, Again };

    RankWindow(const RankSheet& sheet, const Report& report, const RankSubject& subject, int other, bool upgraded,
               bool popup)
        : HintWindow(800, heightFor(report), Hint), m_sheet(sheet), m_report(report), m_subject(subject),
          m_selection(subject.group, subject.slot), m_upgraded(upgraded)
    {
        int i;
        const int table = tableHeight(report);
        frame(gpGame->GetLocalPlayerGamePos(), true);
        if (!popup) {
            okay(718, height - 70, DIALOG_RETURN_OK, "iOkay.def", KEYCODE_ENTER);
            static_cast<button*>(GetWidget(DIALOG_RETURN_OK))->set_hotkey(KEYCODE_ESCAPE);
            hint(DIALOG_RETURN_OK, "OK");
        }
        if (!popup && unitAvailable(other)) {
            okay(648, height - 70, Upgrade, "DlgExpUp.def", KEYCODE_U);
            hint(Upgrade, rankText(106));
        }
        append(new textWidget(8, height - 26, 766, 18, "", dialogFont(SmallFont), font::PRIMARY, Hint,
                              font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
        append(new textWidget(150, 14, 500, 30, rankText(13).c_str(), dialogFont(BigFont), font::HEADING, Title,
                              font::CENTER_JUSTIFIED));
        append(new textWidget(18, height - 76, 600, 44, report.about.c_str(), dialogFont(MediumFont), font::TColor(27),
                              About, font::VERT_CENTER_JUSTIFIED));
        append(new iconWidget(18, 35, 58, 64, Portrait, "TwCrPort.def", sheet.unit + 2));
        append(new iconWidget(18, 35, 58, 64, Edging, "TwCrPort.def", 1));
        hint(Edging, rankText(455));
        append(new textWidget(18, 100, 60, 15, (*GameText)[615], dialogFont(MediumFont), font::PRIMARY, Word,
                              font::CENTER_JUSTIFIED));
        append(new iconWidget(22, 116, 51, 51, Box, "DlgCrExp.def", 159));
        hint(Box, report.banner);
        if (sheet.banner >= 0) {
            append(new iconWidget(25, 119, 44, 44, Banner, "Artifact.def", eArtifactWarlordsBanner));
            append(new textWidget(47, 142, 20, 20, number(sheet.banners).c_str(), "tiny.fnt", font::PRIMARY, Banner,
                                  font::RIGHT_JUSTIFIED | font::BOTTOM_JUSTIFIED));
            hint(Banner, report.banner);
        }
        outline(164 + sheet.rank * Step, TablePlace, Step, table, Column, yellow());
        for (i = 0; i < RankSheet::Ranks; ++i)
            append(new textWidget(168 + i * Step, 34, 58, 16, rankText(i + 1).c_str(), dialogFont(SmallFont),
                                  font::HEADING, Heads, font::LEFT_JUSTIFIED));
        hint(Heads, rankText(122));
        for (i = 0; i < report.lines.size(); ++i) {
            const Line& line = report.lines[i];
            const int top = TablePlace + i * LineHeight;
            append(new textWidget(80, top, 80, 16, line.caption.c_str(), dialogFont(SmallFont), font::HEADING,
                                  Captions + i, font::LEFT_JUSTIFIED));
            hint(Captions + i, line.about);
            for (int j = 0; j < RankSheet::Ranks; ++j)
                append(new textWidget(168 + j * Step, top, 54, 16, line.cells[j].c_str(), dialogFont(SmallFont),
                                      font::PRIMARY, Numbers + i, font::LEFT_JUSTIFIED));
            hint(Numbers + i, line.now);
        }
        for (i = 0; i < report.tiles.size(); ++i) {
            const Ability& one = report.tiles[i];
            const int left = i & 1 ? int(TileRight) : 18;
            const int top = table + 60 + i / 2 * TileHeight;
            append(new iconWidget(left, top, 51, 51, Tiles + 2 * i, "DlgCrExp.def", one.picture));
            append(new textWidget(left + 54, top, 330, 50, one.text.c_str(), dialogFont(SmallFont), font::HEADING,
                                  Tiles + 2 * i + 1, font::VERT_CENTER_JUSTIFIED));
            hint(Tiles + 2 * i, one.hint);
            hint(Tiles + 2 * i + 1, one.hint);
        }
    }

    virtual int handle_message(message& msg)
    {
        if (msg.id == MESSAGE_MOUSE_MOVE)
            hover(msg.mouseX, msg.mouseY);
        if (msg.id != MESSAGE_WIDGET)
            return MESSAGE_DISPATCH_CONSUME;
        const int item = msg.codeY;
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            if (item == DIALOG_RETURN_OK)
                return finish(msg, item);
            if (item == Upgrade)
                return finish(msg, current() ? Other : DIALOG_RETURN_OK);
            break;
        case widget::WIDGET_SELECT:
            if (ofTable(item))
                DetailsWindow::open(m_sheet, false);
            else if (item == Banner && current() && returnBanner(m_subject, m_upgraded))
                return finish(msg, Again);
            break;
        case widget::WIDGET_RIGHT_SELECT:
            if (item == Banner) {
                if (chooseBonus())
                    return finish(msg, Again);
            } else if (ofTable(item))
                DetailsWindow::open(m_sheet, true);
            else if (item >= Tiles && item < Tiles + 2 * int(m_report.tiles.size())) {
                const Ability& one = m_report.tiles[(item - Tiles) / 2];
                showFrame("DlgCrExp.def", one.picture,
                          one.story ? one.text + "\n\n " + rankText(one.story) + "\n" : one.text + "\n");
            }
            break;
        }
        return MESSAGE_DISPATCH_CONSUME;
    }

    int run()
    {
        show();
        return gpWindowManager->dialogReturn;
    }
};

bool isCommander(int unit) { return unit >= 174 && unit <= 191; }
}

bool rankAbilities(const RankSubject& subject, std::vector<RankAbility>& abilities, std::string& banner)
{
    RankSheet sheet;
    if (!settings().creatureSkills || !rankSheet(subject, sheet))
        return false;
    // CreateCreatureSkillsList (0x1000A120). Recruitment shows the even
    // frames too, including skills that only veteran stacks have.
    const bool inactive = settings().inactiveCreatureSkills || (!subject.group && !subject.fighter);
    const Report report(sheet, subject.fighter, false);
    for (int i = 0; i < report.tiles.size(); ++i) {
        // The tile of the banner has no picture of its own.
        if (!report.tiles[i].picture || (!inactive && !(report.tiles[i].picture & 1)))
            continue;
        RankAbility one;
        one.picture = report.tiles[i].picture;
        one.text = report.tiles[i].text;
        one.hint = report.tiles[i].hint;
        abilities.push_back(one);
    }
    if (sheet.banner >= 0)
        banner = report.banner;
    return true;
}

// CrExpBon::ShowInfo (0x00724746 and 0x00724AD4). The window opens again after a change.
bool rankWindow(const RankSubject& requested, bool popup)
{
    // A nested creature window has its own subject.
    const RankSubject subject = requested;
    if (subject.group && unsigned(subject.slot) >= 7)
        return false;
    RankSheet sheet = {0};
    const int unit = subject.fighter ? subject.fighter->armyType
        : subject.group ? subject.group->armies[subject.slot] : subject.unit;
    // CrExpBon::ShowInfo falls through at 0x724B49 for a Commander
    // creature that has neither the hero's nor the bank's record.
    if (isCommander(unit) && (!subject.fighter || commanderSheet(*subject.fighter)))
        return true;
    // The F1 catalogue also takes the one-creature path (0x764644)
    // before the first map loads the experience and ability tables.
    const bool catalogue = !plugins() && !subject.fighter && !subject.group && unitAvailable(unit) && installed();
    if (catalogue) {
        sheet.unit = sheet.rankUnit = unit;
        sheet.count = 1;
        sheet.banner = sheet.bearer = -1;
    } else if (!rankSheet(subject, sheet))
        return false;
    if (!havePicture("with the experience of a stack", "DlgCrExp.def", true) ||
        !havePicture("with the experience of a stack", "DlgExpUp.def", true))
        return false;
    // In battle the window has no button for the upgrade.
    const int other = subject.fighter ? eCreatureNone
        : upgradeOf(sheet.unit, UpgradedCreatureType(TCreatureType(sheet.unit)));
    bool upgraded = false;
    int reply;
    do {
        RankSheet shown = sheet;
        if (upgraded) {
            if (catalogue)
                shown.unit = shown.rankUnit = other;
            else if (!upgradedSheet(sheet, other, shown))
                return true;
        }
        const Report report(shown, subject.fighter, !upgraded && sheet.bearer >= 0 &&
            gpGame->GetHero(THeroID(sheet.bearer))->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY);
        RankWindow window(shown, report, subject, other, upgraded, popup);
        if (popup) {
            gpWindowManager->DoQuickView(&window);
            return true;
        }
        reply = window.run();
        if (reply == RankWindow::Other)
            upgraded = !upgraded;
    } while (reply == RankWindow::Other || (reply == RankWindow::Again && rankSheet(subject, sheet)));
    return true;
}
}
