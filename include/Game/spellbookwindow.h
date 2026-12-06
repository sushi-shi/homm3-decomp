#ifndef HOMM3_SPELLBOOKWINDOW_H
#define HOMM3_SPELLBOOKWINDOW_H

#include "advmgr_popup.h"
#include "spell_type.h"
#include "herospec.h"
#include "spellschool.h"
class armyGroup;
class bitmapBackedTextWidget;
class bitmapBorder;
class hero;
class iconWidget;
class textWidget;

class TSpellbookWindow : public CAdvPopup {
public:
    enum TSpellContext {
        eContextInvalid = -1,
        eContextCombat = 0,
        eContextAdventure = 1,
        eContextNeither = 2
    };

    enum TSpellContextMask {
        eCombatContextMask = 1,
        eAdventureContextMask = 2
    };

    enum EOtherWidgetIDs {
        BACKGROUND_ID = 200,
        SPELL_LEVEL_0_ID = 201,
        SPELL_LEVEL_1_ID = 202,
        SPELL_LEVEL_2_ID = 203,
        SPELL_LEVEL_3_ID = 204,
        SPELL_LEVEL_4_ID = 205,
        SPELL_LEVEL_5_ID = 206,
        SPELL_LEVEL_6_ID = 207,
        SPELL_LEVEL_7_ID = 208,
        SPELL_LEVEL_8_ID = 209,
        SPELL_LEVEL_9_ID = 210,
        SPELL_LEVEL_10_ID = 211,
        SPELL_LEVEL_11_ID = 212,
        SPELL_0_ID = 213,
        SPELL_1_ID = 214,
        SPELL_2_ID = 215,
        SPELL_3_ID = 216,
        SPELL_4_ID = 217,
        SPELL_5_ID = 218,
        SPELL_6_ID = 219,
        SPELL_7_ID = 220,
        SPELL_8_ID = 221,
        SPELL_9_ID = 222,
        SPELL_10_ID = 223,
        SPELL_11_ID = 224,
        SCHOOL_TABS_ID = 225,
        AIR_SCHOOL_ID = 226,
        FIRE_SCHOOL_ID = 227,
        WATER_SCHOOL_ID = 228,
        EARTH_SCHOOL_ID = 229,
        ALL_SCHOOL_ID = 230,
        COMBAT_SPELLS_ID = 231,
        ADVENTURE_SPELLS_ID = 232,
        SPELL_POINTS_ID = 233,
        PREVIOUS_PAGE_ID = 234,
        NEXT_PAGE_ID = 235,
        SCHOOL_HEADING_ID = 236,
        SPELL_0_NAME_ID = 237,
        SPELL_1_NAME_ID = 238,
        SPELL_2_NAME_ID = 239,
        SPELL_3_NAME_ID = 240,
        SPELL_4_NAME_ID = 241,
        SPELL_5_NAME_ID = 242,
        SPELL_6_NAME_ID = 243,
        SPELL_7_NAME_ID = 244,
        SPELL_8_NAME_ID = 245,
        SPELL_9_NAME_ID = 246,
        SPELL_10_NAME_ID = 247,
        SPELL_11_NAME_ID = 248,
        ROLLOVER_ID = 249
    };

    enum { SPELLS_PER_PAGE = 12 };

    class TSpellbookEntry {
    public:

        TSpellbookEntry(SpellID id_, TSpellSchool school_,
                        TSkillMastery mastery_)
            : Id(id_), School(school_), Mastery(mastery_)
        {
        }
        bool operator<(const TSpellbookEntry& y) const;
        SpellID Id;
        TSpellSchool School;
        TSkillMastery Mastery;
    };

    TSpellbookWindow(const hero& h, const armyGroup* g,
                     TSpellContext context, int magicTerrain);
    virtual ~TSpellbookWindow();
    virtual int Open(int newPriority, bool update);
    virtual void Close(bool update);

    void SetSchool(TSpellSchool school)
    {
        School = school;
        LastSchool = school;
    }

    unsigned GetSchool() const
    {
        return School;
    }

    void SetContext(TSpellContext context)
    {
        if (context == eContextAdventure)
            ContextMask = eAdventureContextMask;
        else
            ContextMask = eCombatContextMask;
        LastContext = context;
    }

    unsigned GetContextMask() const
    {
        return ContextMask;
    }
    void GotoPage(int page);
    int GetPage() const;

    void PreviousPage()
    {
        GotoPage(Page - 1);
    }

    void NextPage()
    {
        GotoPage(Page + 1);
    }
    static void Reset();
    virtual int WindowHandler(message& msg);

private:
    const TSpellContext AllowedContext;
    // The pointer's top-level const is not adopted.
    const hero& Hero;
    const armyGroup* EnemyGroup;
    // The battlefield's magic terrain kind, combatManager::m_magicTerrain,
    // handed to the mana-cost and spell-level queries.
    int m_magicTerrain;
    TSpellSchool School;
    unsigned ContextMask;
    int Page;
    int SpellMap[SPELLS_PER_PAGE];
    iconWidget** SpellLevelWidgets;
    iconWidget** SpellIconWidgets;
    textWidget** SpellNameWidgets;
    iconWidget* HeadingWidget;
    bitmapBorder* NextPageWidget;
    bitmapBorder* PreviousPageWidget;
    iconWidget* SchoolTabsWidget;
    bitmapBackedTextWidget* RolloverWidget;
    static TSpellContext LastContext;
    static TSpellSchool LastSchool;

    static int LastPage;
    // The hero of the last spellbook instance.
    static THeroID LastHero;

    // spell is int for SpellMap's reason above.
    std::string get_spell_description(int spell,
                                      const hero* current_hero,
                                      bool rollover);

    int convertID2HelpID(int id) const;
    static int GetPositionFromSchool(unsigned school_mask);
    static TSpellSchool GetSchoolFromPosition(int j);
    void DisplayNewSchool(int position);
};

#endif
