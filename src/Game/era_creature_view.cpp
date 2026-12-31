#include "platform.h"
#include "includes.h"
#include "terrain.h"
#include "army.h"
#include "bitmap16.h"
#include "border.h"
#include "button.h"
#include "cmbtmgr.h"
#include "creaturetype.h"
#include "csprite.h"
#include "font.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "message.h"
#include "resourcemanager.h"
#include "screen.h"
#include "slider.h"
#include "spell_type.h"
#include "spelldefs.h"
#include "text.h"
#include "textwdgt.h"
#include "viewarmywindow.h"
#include "window.h"
#include "winmgr.h"
#include "era.h"
#include "era_battle_panel.h"
#include "era_gifts.h"
#include "era_creature_view.h"
#include "era_frame.h"
#include "era_creatures.h"
#include "era_language.h"
#include "era_pixels.h"
#include "era_rounds.h"
#include "era_settings.h"

#include <stdio.h>

namespace Era {

// "Interface_EnhancedCreatureInformation.era", CreatureDlgHandler (0x100050D0 to 0x1000B150).
//
//    0   +----------------------------------+ 350
//        |              name                |
//   47   | [portrait]  attack    [ spell ]  |  six places at 283, 42 pixels apart;
//        |             ...       [ spell ]  |  with more than six spells the last one
//  180   |             speed     [ spell ]  |  is a button for the list of all
//  185   | [] [] [] [] [] ..   ^ [       ]  |  abilities, 28 pixels apart, nine in a line
//        | what the creature   | [       ]  |  the bar only if there is no room for all
//  301   | can do              v [ (...) ]  |
//  303   | [morale] [luck] [a][b][xp]  [OK] |
//        +----------------------------------+
//  361   | hint                             |
//  387   +----------------------------------+
//
//  a, b: Dismiss and Upgrade, or the spell of a Faerie Dragon in battle; xp: experience.
enum {
    Width = 350,
    Height = 387,
    Shadow = 8,

    TextRight = 278,
    TextBottom = 301,
    BarWidth = 16,
    BarRoom = 19,

    Side = 24,
    Step = Side + 4,
    MostInLine = 9,

    ButtonTop = 307,
    CastLeft = 126,
    ButtonWidth = 46,
    ButtonHeight = 32,
    IconBottom = 341,

    SpellLeft = 283,
    SpellTop = 47,
    SpellStep = 42,

    // The numbers of the parts of the game.
    Background = 200,
    Name = 203,
    Morale = 219,
    Luck = 220,
    FirstOldSpell = 221,
    LastOldSpell = 223,
    Rollover = 224,
    OkayBox = 225,

    // And of the plugin.
    SpellPicture = 1000,
    SpellRounds = 1100,
    AllSpells = 0x115B,
    Experience = 0x115C,
    BadgePicture = 0x1194,
    AbilityPicture = 0x11F8,
    TextLines = 0x125C,
    TextBar = 0x12C0
};

// HooksInit (0x4EEAF2, 0x1000CED0) installs the recruitment hook (0x100087F0)
// at startup. The catalogue has no active scenario or script runtime yet.
bool nativeCreatureDialogs(ViewPlace place)
{
    return plugins() || (place == KindView && installed());
}

// The pictures come with WoG and its mods. Without the plate the game's own
// window stays, without a picture on it the part that it belongs to.
static bool pictured(const char* name, bool sprite = true) { return havePicture("of a creature", name, sprite); }

static const char g_plate[] = "gemCrIBg.pcx";

bool viewEnlarged(ViewPlace place)
{
    if (!nativeCreatureDialogs(place) || !pictured(g_plate, false))
        return false;
    return place == BattleView ? settings().battleDialog : place == ArmyView ? settings().armyDialog
                                                                             : settings().recruitmentDialog;
}

// wog native dialogs.era 0x100215CE changes the font and moves the label
// two pixels in each direction in all three windows. With enhancement off,
// 0x10007650 leaves its size and line breaks alone, even without OK.
textWidget* abilityText(const char* ability, ViewPlace place)
{
    // CreatureView gives the text its room.
    const int none = 0;
    if (viewEnlarged(place))
        return new textWidget(none, none, none, none, ability, "tiny.fnt", font::WHITE, NO_WIDGET_ID,
                              font::LEFT_JUSTIFIED);
    const int width = 192, height = 41;
    if (nativeCreatureDialogs(place))
        return new textWidget(22, 234, width, height, ability, "tiny.fnt", font::WHITE, NO_WIDGET_ID,
                              font::LEFT_JUSTIFIED);
    return new textWidget(20, 232, 192, 41, ability, "smalfont.fnt", font::WHITE, NO_WIDGET_ID,
                          font::LEFT_JUSTIFIED);
}

// ReadDescriptionRect (0x10004FC0). Zero restores a separate fallback value.
// Leave room for the spell column, the buttons and at least one line of text.
CreatureDescription::CreatureDescription()
{
    const Settings& s = settings();
    left = max(8, min(s.descriptionX ? s.descriptionX : 24, TextRight - 16));
    top = max(185, min(s.descriptionY ? s.descriptionY : 189, TextBottom - 14));
    width = max(16, min(s.descriptionWidth ? s.descriptionWidth : 250, TextRight - left));
    height = max(14, min(s.descriptionHeight ? s.descriptionHeight : 55, TextBottom - top));
    alignment = s.descriptionAlignment;
}

// AddCommanderSkills (0x10009D20) tries smaller icons in steps of two.
int CreatureDescription::badgeSize(int count, int& columns) const
{
    columns = 0;
    for (int size = Side; count > 0 && size >= 12; size -= 2) {
        const int step = size + 4;
        const int across = min(count, min(int(MostInLine), (width + 4) / step));
        if (across > 0 && top + (count + across - 1) / across * step + 14 <= TextBottom) {
            columns = across;
            return size;
        }
    }
    return 0;
}

// -------------------------------------------------------------- the parts

// A smaller picture of an ability in a gold or gray frame.
class CreatureView::Picture : public border {
    Bitmap16Bit* m_picture;

    Picture(const Picture&);
    void operator=(const Picture&);

public:
    Picture(int x, int y, int id, int size = Side)
        : border(x, y, size, size, id, widget::BITMAP_BORDER), m_picture(NULL) {}
    virtual ~Picture() { delete m_picture; }
    // False if there is no such frame.
    bool set(const char* def, int frame, const std::string& text, const std::string& hint)
    {
        if (!pictured(def))
            return false;
        CSprite* sprite = ResourceManager::GetSprite(def);
        const bool there = frame >= 0 && frame < sprite->GetNumFrames();
        if (there) {
            const Rgb gold = { 0xE8, 0xD4, 0x78 };
            const Rgb gray = { 0x68, 0x68, 0x60 };
            delete m_picture;
            m_picture = smallFrame(*sprite, frame, width, height, 1);
            // The odd frames of the abilities are for those that work.
            m_picture->FrameRect(0, 0, width, height,
                                 joinColor(frame % 2 || !strcmp(def, "Artifact.def") ? gold : gray));
            set_help_text(hint.c_str(), (font::PictureText(def, 0, frame, "block") + "\n\n" + text).c_str(), true);
        }
        ResourceManager::Dispose(sprite);
        return there;
    }
    virtual void Draw() const
    {
        if (m_picture)
            m_picture->Draw(0, 0, width, height, gpWindowManager->screenBitmap, parentWindow->x + x,
                            parentWindow->y + y, false);
    }
};

class CreatureView::Scroller : public slider {
    CreatureView& m_view;

public:
    Scroller(CreatureView& view, const CreatureDescription& area, int h, int states)
        : slider(area.left + area.width - BarWidth, area.top, BarWidth, h, TextBar, states, NULL, BROWN, 1, true),
          m_view(view) {}
    virtual void on_state_change()
    {
        m_view.scrollTo(currentState);
        m_view.m_window.DrawWindow(true);
    }
};

// -------------------------------------------------------------- the window

CreatureView::CreatureView(ViewPlace place, heroWindow& window, const CreatureSubject& subject, int creature,
                           hero* owner)
    : m_window(window), m_subject(subject), m_owner(owner), m_creature(creature), m_description(NULL),
      m_scroller(NULL), m_said(false), m_closes(false), m_ready(false)
{
    if (place == BattleView) {
        const int farther = 30;
        window.x = max(0, min(window.x - farther, gScreen.width - Width - Shadow));
        window.y = max(0, min(window.y - farther, gScreen.height - Height - Shadow));
    } else if (place == ArmyView) {
        const int room = 532;
        window.y = min(window.y, gScreen.height - room);
    }
    window.width = Width;
    window.height = Height;
    arrange(owner && owner->playerOwner >= 0 ? owner->playerOwner : gpGame->GetLocalPlayerGamePos());
    addBadges();
    describe();
    addDetails();
    if (place == BattleView)
        addSpells();
    m_ready = true;
}

bool CreatureView::figure() const { return Catalog::creatureCommander(m_creature); }

void CreatureView::add(widget* item)
{
    m_window.Widgets.push_back(item);
    if (m_ready)
        m_window.AddWidget(item, APPEND_PRIORITY);
}

static void put(widget& item, int x, int y, int width, int height)
{
    item.x = x;
    item.y = y;
    item.width = width;
    item.height = height;
}

static void setPicture(widget& item, const char* name)
{
    if (pictured(name))
        item.send_message(widget::WIDGET_SET_ICON_NAME, reinterpret_cast<intptr_t>(name));
}

void CreatureView::arrange(int player)
{
    std::vector<widget*>& all = m_window.Widgets;
    for (int i = 0; i < all.size(); ++i) {
        widget& one = *all[i];
        switch (one.id) {
        case Background: {
            bitmapBorder& plate = static_cast<bitmapBorder&>(one);
            plate.SetImage(g_plate);
            if (unsigned(player) < kNumPlayers)
                plate.SetPlayerPaletteColors(player);
            put(plate, 0, 0, Width, Height);
            break;
        }
        case Name:
            one.x = (Width - one.width) / 2;
            break;
        case Morale:
        case Luck:
            one.x = one.id == Morale ? 24 : 78;
            one.y = IconBottom - one.height;
            break;
        case FirstOldSpell:
        case FirstOldSpell + 1:
        case LastOldSpell:
            one.hide();
            break;
        case Rollover:
            if (pictured("gemCrVar.pcx", false))
                static_cast<bitmapBackedTextWidget&>(one).SetBackground("gemCrVar.pcx");
            put(one, 7, 380 - one.height, 336, one.height);
            break;
        case OkayBox:
            static_cast<bitmapBorder&>(one).SetImage("Box46x32.pcx");
            put(one, 285, ButtonTop - 1, ButtonWidth + 2, ButtonHeight + 2);
            break;
        case DIALOG_RETURN_OK:
            // The game's own button is wider, and both end at the same edge.
            setPicture(one, "iOkay2.def");
            put(one, 286 + ButtonWidth - one.GetRealWidth(), ButtonTop, one.GetRealWidth(), ButtonHeight);
            m_closes = true;
            break;
        case TViewArmyWindow::UPGRADE_ID:
            put(one, 233, ButtonTop, ButtonWidth, ButtonHeight);
            break;
        case TViewArmyWindow::DISMISS_ID:
            put(one, 127, ButtonTop, ButtonWidth, ButtonHeight);
            break;
        case TViewArmyWindow::CAST_BORDER_ID:
            put(one, CastLeft - 1, ButtonTop - 1, ButtonWidth + 2, ButtonHeight + 2);
            break;
        case TViewArmyWindow::CAST_SPELL_ID:
            setPicture(one, "iMagic.def");
            put(one, CastLeft, ButtonTop, ButtonWidth, ButtonHeight);
            break;
        case NO_WIDGET_ID:
            if (one.style == widget::TEXT_WIDGET) {
                m_description = static_cast<textWidget*>(&one);
                m_said = true;
            } else if (one.y == 236) {
                // The boxes of the buttons.
                put(one, one.x == 74 ? 232 : 126, ButtonTop - 1, ButtonWidth + 2, ButtonHeight + 2);
            }
            break;
        }
    }
    if (!m_description) {
        const char* text = figure() && m_subject.fighter ? m_subject.fighter->sMonInfo.special_ability
                                                            : akCreatureTypeTraits[m_creature].special_ability;
        m_description = new textWidget(0, 0, 0, 0, text, "tiny.fnt", font::WHITE, NO_WIDGET_ID, m_area.alignment);
        add(m_description);
    }
}

// The badges that a rule gave to a single stack stand above its text.
void CreatureView::addBadges()
{
    const std::vector<Badge>* badges = settings().commanderSkills ? badgesOf(m_subject.fighter) : NULL;
    if (!badges || badges->empty())
        return;
    int across;
    const int size = m_area.badgeSize(badges->size(), across);
    if (!size)
        return;
    const int step = size + 4;
    std::string letters;
    unsigned shown = 0;
    for (; shown < badges->size(); ++shown) {
        const Badge& badge = (*badges)[shown];
        Picture* picture = new Picture(m_area.left + int(shown) % across * step, m_area.top + int(shown) / across * step,
                                       BadgePicture + shown, size);
        if (!picture->set(badge.sprite.c_str(), badge.frame, badge.text, badge.hint)) {
            delete picture;
            break;
        }
        add(picture);
        letters += badge.letter;
    }
    if (!shown)
        return;
    const int used = (int(shown) - 1 + across) / across * step;
    m_area.top += used;
    m_area.height = max(14, m_area.height - used);
    // The pictures take the place of the letters in brackets. Keep them when a
    // picture is missing or the brackets contain prose.
    if (shown != badges->size() || letters.empty())
        return;
    const std::string tag = "[" + letters + "]";
    std::string& text = m_description->Text;
    const std::string::size_type begin = text.find(tag);
    if (begin != std::string::npos)
        text.erase(begin, tag.size());
}

// The abilities that a creature gains with its experience, and what it can do without.
void CreatureView::describe()
{
    std::vector<ViewPicture> abilities;
    if (!figure())
        creatureShown(m_subject, abilities);
    int count = 0;
    int i;
    for (i = 0; i < abilities.size(); ++i) {
        if (count == m_pictures.size()) {
            m_pictures.push_back(new Picture(m_area.left, m_area.top, AbilityPicture + count));
            add(m_pictures.back());
        }
        const ViewPicture& one = abilities[i];
        if (m_pictures[count]->set(one.file.c_str(), one.frame, one.text, one.hint))
            ++count;
    }
    // BuildDescriptionArea (0x100059E0) reuses the game's text when there are no
    // ability pictures. Otherwise each line scrolls with the pictures (0x1000A890).
    for (i = 0; i < m_scrolled.size(); ++i)
        m_scrolled[i].item->hide();
    m_scrolled.clear();
    m_stops.clear();
    const int height = max(m_area.height, TextBottom - m_area.top);
    put(*m_description, m_area.left, m_area.top, m_area.width, height);
    int positions = 1;
    if (!count) {
        m_description->show();
    } else {
        m_description->hide();
        font* type = m_description->Font;
        const int line = max(10, type->fs.height + 2);
        int room = m_area.width;
        int across, first, all;
        std::vector<std::string> lines;
        for (int pass = 0; ; ++pass) {
            across = min(count, (max(room, int(Side)) + Step - Side) / Step);
            first = (count - 1 + across) / across * Step;
            lines.clear();
            type->wrap_text(m_description->GetText(), room, lines);
            if (!lines.empty())
                first += 2;
            all = first + int(lines.size()) * line;
            if (all <= height || pass)
                break;
            room = max(32, room - BarRoom);
        }
        for (i = 0; i < count; ++i) {
            m_pictures[i]->x = m_area.left + i % across * Step;
            const int offset = i / across * Step;
            m_scrolled.push_back(ScrolledItem(m_pictures[i], offset));
            if (i % across == 0)
                m_stops.push_back(offset);
        }
        for (i = 0; i < lines.size(); ++i) {
            if (i == m_lines.size()) {
                textWidget* label = new textWidget(m_area.left, m_area.top, room, line, "", "tiny.fnt",
                                                   m_said ? m_description->Color : font::PRIMARY, TextLines + i,
                                                   m_description->Justify);
                m_lines.push_back(label);
                add(label);
            }
            textWidget* label = m_lines[i];
            label->SetText(lines[i].c_str());
            label->width = room;
            const int offset = first + i * line;
            m_scrolled.push_back(ScrolledItem(label, offset));
            m_stops.push_back(offset);
        }
        // The last position is the first one that shows the end.
        if (all > height)
            while (positions < m_stops.size() && m_stops[positions - 1] < all - height)
                ++positions;
    }
    const int before = m_scroller ? m_scroller->currentState : 0;
    if (positions > 1 && !m_scroller) {
        m_scroller = new Scroller(*this, m_area, height, positions);
        add(m_scroller);
    }
    if (m_scroller) {
        m_scroller->SetResolution(positions);
        m_scroller->SetState(before);
        if (positions > 1)
            m_scroller->status |= widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
        else
            m_scroller->status &= ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    }
    scrollTo(min(before, positions - 1));
}

// ScrollTo (0x100055A0) hides partially visible lines and icons at either edge.
void CreatureView::scrollTo(int position)
{
    const int shift = unsigned(position) < m_stops.size() ? m_stops[position] : 0;
    for (int i = 0; i < m_scrolled.size(); ++i) {
        widget& item = *m_scrolled[i].item;
        const int line = m_scrolled[i].offset - shift;
        item.y = m_area.top + line;
        if (line >= 0 && line + item.height <= m_description->height)
            item.show();
        else
            item.hide();
    }
}

void CreatureView::addDetails()
{
    const char* const image = "CrExpBut.def";
    std::vector<ViewPicture> shown;
    if (!m_closes || (figure() && !m_subject.fighter) || !creatureShown(m_subject, shown) || !pictured(image))
        return;
    add(new bitmapBorder(179, ButtonTop - 1, ButtonWidth + 2, ButtonHeight + 2, NO_WIDGET_ID, "Box46x32.pcx",
                         widget::BITMAP_BORDER));
    button* open = new button(180, ButtonTop, ButtonWidth, ButtonHeight, Experience, image,
                              button::eButtonNormal, button::eButtonSelected, false,
                              KEYCODE_E);
    open->set_help_text(modText(figure() ? "eci.combat_dialog.creature_info.npc_hint"
                                            : "eci.combat_dialog.creature_info.stack_exp_hint"), "", true);
    add(open);
}

void CreatureView::addSpells()
{
    const army& stack = *m_subject.fighter;
    const StackSpells active(stack, StackSpells::Window);
    const int shown = active.inColumn();
    for (int i = 0; i < shown; ++i) {
        const SpellID spell = active.spells[i];
        const int top = SpellTop + i * SpellStep;
        widget* picture = new iconWidget(SpellLeft, top, ACTIVE_SPELL_ICON_WIDTH, ACTIVE_SPELL_ICON_HEIGHT,
                                         SpellPicture + i, "spellint.def", spell + ACTIVE_SPELL_FIRST_FRAME);
        const std::string rounds = describeSpell(*picture, stack, spell);
        add(picture);
        if (rounds.empty())
            continue;
        textWidget* number = new textWidget(SpellLeft + ACTIVE_SPELL_ICON_WIDTH - 24,
                                            top + ACTIVE_SPELL_ICON_HEIGHT - 12, 24, 12, "", "tiny.fnt",
                                            font::WHITE, SpellRounds + i, font::RIGHT_JUSTIFIED | font::BOTTOM_JUSTIFIED);
        setSpellRounds(*number, *picture, rounds);
        add(number);
    }
    if (shown < active.count && pictured("iBaff.def")) {
        button* list = new button(SpellLeft, SpellTop + shown * SpellStep, ACTIVE_SPELL_ICON_WIDTH,
                                  ACTIVE_SPELL_ICON_HEIGHT, AllSpells, "iBaff.def",
                                  button::eButtonNormal, button::eButtonSelected, false, KEYCODE_S);
        list->set_help_text(modText("eci.combat_dialog.creature_info.spell_list_hint"), "", true);
        add(list);
    }
}

const army* CreatureView::effectTarget(int id) const
{
    if (!m_subject.fighter ||
        !((id >= SpellPicture && id < SpellPicture + StackSpells::ColumnSlots) ||
          (id >= SpellRounds && id < SpellRounds + StackSpells::ColumnSlots)))
        return NULL;
    const widget* part = m_window.GetWidget(id);
    return part && (part->status & widget::WIDGET_DRAWN) ? m_subject.fighter : NULL;
}

bool CreatureView::answer(message& msg)
{
    if (msg.id != MESSAGE_WIDGET)
        return false;
    const bool right = msg.codeX == widget::WIDGET_RIGHT_SELECT;
    if (msg.codeY != AllSpells && msg.codeY != Experience)
        return false;
    if (!right && msg.codeX != widget::WIDGET_DESELECT)
        return false;
    widget* source = m_window.GetWidget(msg.codeY);
    if (!source)
        return false;
    if (msg.codeY == AllSpells) {
        activeSpells(*m_subject.fighter, right ? NULL : source);
        return true;
    }
    inspecting(m_subject, right);
    // The answer may have changed what the pictures show.
    if (!figure()) {
        describe();
        if (widget* hint = m_window.GetWidget(Rollover))
            static_cast<textWidget*>(hint)->SetText("");
    }
    m_window.DrawWindow(true);
    return true;
}

}
