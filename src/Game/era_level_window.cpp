// ERA Scripts 733, third class.erm, lines 401 to 532: opt733.txt.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herotraits.h"
#include "misc.h"
#include "soundmgr.h"
#include "sskilltraits.h"
#include "text.h"
#include "era.h"
#include "era_career.h"
#include "era_classes.h"
#include "era_input.h"
#include "era_level_window.h"
#include "era_options.h"
#include "era_repairs.h"
#include "era_window.h"
#include "bridge.h"

#include <string.h>
#include <string>

namespace Era {

// +---------------------------------+
// |     Name gains a new level      |
// | [primary]  [portrait] [primary] |
// |  Level: 4    Class     Skill +1 |
// |       Skills for learning:      |
// |   Basic     Advanced    Basic   |
// | [skill 1]  [skill 2]  [skill 3] |
// |  Wisdom    Logistics    Luck    |
// |     hint of the item below      |
// +---------------------------------+
class LevelWindow : public WindowDriver {
    enum { Heading = 3, Frame1 = 5, Frame4 = 8, Level = 11, Wins = 13, Portrait = 22, Primary = 23, Class = 32,
           Offers = 40, Ranks = 41, Skills = 51, Names = 61, Places = 3 };
    hero* m_who;
    int m_wins;
    const int* m_offers;
    const HeroSheetResult& m_words;
    const SkillCard* m_cards;

public:
    int choice;

    LevelWindow(hero* who, int wins, const int* offers, const HeroSheetResult& words, const SkillCard* cards)
        : m_who(who), m_wins(wins), m_offers(offers), m_words(words), m_cards(cards), choice(-1) {}

    virtual void answer(const Window& e, WindowResult& r)
    {
        int i;
        const int place = e.item - Skills;
        const bool skill = unsigned(place) < Places && m_offers[place] >= 0;
        if (e.action == WindowActionOpen) {
            change(r, WindowChangePicture, Portrait, 0, akHeroTraits[m_who->portrait].m_large_portrait_name);
            setText(r, Heading, m_words.news);
            setText(r, Level, m_words.level);
            setText(r, Class, m_words.profession);
            setText(r, Wins, m_words.primary);
            setText(r, Offers, m_words.offers);
            setHint(r, Portrait, m_words.heroHint);
            setFrame(r, Primary, m_wins);
            const char* skillArt = skillSheet("secsk82.def");
            for (i = 0; i < Places; ++i) {
                const int offer = m_cards[i].picture();
                setHint(r, Skills + i, m_words.skillHint);
                setSprite(r, Skills + i, skillArt, offer < 0 ? 0 : offeredFrame(offer));
                setText(r, Ranks + i, m_cards[i].rankText());
                setText(r, Names + i, m_cards[i].name());
            }
        } else if (e.action == WindowActionPress && (skill || m_offers[0] < 0)) {
            // Offers are dense. A click outside is valid only with no offers.
            choice = skill ? place : -1;
            strcpy(r.sound, "Button.wav");
            r.close = WindowCloseAccept;
        } else if (e.action == WindowActionRight) {
            if (e.item == Portrait || (e.item >= Frame1 && e.item <= Frame4)) {
                quickHeroScreen(m_who);
            } else if (skill) {
                r.box.kind = BoxPopup;
                strncpy(r.box.text, offerText(m_offers[place]), sizeof(r.box.text) - 1);
            }
        }
    }
};

int askThreeSkills(hero* who, int wins, const int* offers)
{
    HeroSheetResult r;
    SkillCard cards[3];
    levelSkills(who, wins, offers, 3, cards, r);
    if (!r.news[0])
        return -1;
    if (!haveWindow(WindowKindLevel)) {
        const char* choices[3];
        std::string labels[3];
        int n=0;
        while (n<3 && offers[n]>=0) {
            labels[n]=std::string(cards[n].rankText())+" "+cards[n].name();
            choices[n]=labels[n].c_str();
            ++n;
        }
        std::string title=std::string(r.news)+"\n"+r.primary;
        return n ? askRadio(title.c_str(),choices,n,0) : -1;
    }
    launch_sample("nwherolv.82m");
    LevelWindow driver(who, wins, offers, r, cards);
    WindowState state;
    showWindow(WindowKindLevel, state, &driver);
    return driver.choice;
}

} // namespace Era
