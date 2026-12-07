#ifndef HOMM3_SPELLBOOKWINDOW_H
#define HOMM3_SPELLBOOKWINDOW_H

#include "va.h"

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


// DC lays this class out over its 0x58-byte CAdvPopup and has six spell
// entries per page. Retail's constructor and GotoPage prove both divergences:
// its base is 0x60 bytes, and the loop at 0x59cf54 walks twelve SpellMap
// entries. The widget-range pointers then occupy +0xac through +0xb4, and
// the five individual widget pointers occupy +0xb8 through +0xc8.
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

    // Dreamcast CodeView's class-local widget domain. Complete doubles the
    // spell rows per page but retains this complete 200..249 ID layout.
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

        DC_ADDRESS(0x14d320, 0xa)
        DC_LOC(209, 1)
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

    DC_ADDRESS(0x14d32c, 0x10)
    DC_LOC(222, 4)
    void SetSchool(TSpellSchool school)
    {
        School = school;
        LastSchool = school;
    }

    DC_ADDRESS(0x14d33c, 0x6)
    DC_LOC(230, 2)
    unsigned GetSchool() const
    {
        return School;
    }

    DC_ADDRESS(0x14d344, 0x20)
    DC_LOC(236, 9)
    void SetContext(TSpellContext context)
    {
        if (context == eContextAdventure)
            ContextMask = eAdventureContextMask;
        else
            ContextMask = eCombatContextMask;
        LastContext = context;
    }

    DC_ADDRESS(0x14d364, 0x6)
    DC_LOC(248, 2)
    unsigned GetContextMask() const
    {
        return ContextMask;
    }
    void GotoPage(int page);
    int GetPage() const;

    DC_ADDRESS(0x14d36c, 0x1c)
    DC_LOC(258, 3)
    void PreviousPage()
    {
        GotoPage(Page - 1);
    }

    DC_ADDRESS(0x14d388, 0x1c)
    DC_LOC(264, 3)
    void NextPage()
    {
        GotoPage(Page + 1);
    }
    static void Reset();
    virtual int WindowHandler(message& msg);

private:
    const TSpellContext AllowedContext;       // +0x60
    // Dreamcast CodeView: `const hero &Hero`, `const armyGroup * const
    // EnemyGroup`. The pointer's top-level const is not adopted: with it VC6
    // stops expanding a std::string copy that retail windowHandler 0x59d040
    // inlines (100 -> 98.91).
    const hero& Hero;                         // +0x64
    const armyGroup* EnemyGroup;              // +0x68
    // The battlefield's magic terrain kind, combatManager::m_magicTerrain,
    // handed to the mana-cost and spell-level queries. Dreamcast's byte here
    // was the OnMagicPlains flag; Complete widened it to the terrain kind.
    int m_magicTerrain;                         // +0x6c
    TSpellSchool School;                      // +0x70
    unsigned ContextMask;                     // +0x74
    int Page;                                 // +0x78
    // int, not Dreamcast's SpellID: under the enum (with
    // get_spell_description's spell) VC6 merges WindowHandler's rollover
    // string-copy tails differently and the exact function drops to 98.9%.
    int SpellMap[SPELLS_PER_PAGE];        // +0x7c
    iconWidget** SpellLevelWidgets;           // +0xac
    iconWidget** SpellIconWidgets;            // +0xb0
    textWidget** SpellNameWidgets;            // +0xb4
    iconWidget* HeadingWidget;                // +0xb8
    bitmapBorder* NextPageWidget;              // +0xbc
    bitmapBorder* PreviousPageWidget;          // +0xc0
    iconWidget* SchoolTabsWidget;              // +0xc4
    bitmapBackedTextWidget* RolloverWidget;    // +0xc8
    static TSpellContext LastContext;
    static TSpellSchool LastSchool;

    static int LastPage;
    // The hero of the last spellbook instance.
    static THeroID LastHero;

    // spell is int for SpellMap's reason above (Dreamcast and HD Android type
    // it SpellID). Retested 2026-12-07 with SpellMap kept int and the three
    // callers casting: WindowHandler again drops from 100% to 98.91%.
    std::string get_spell_description(int spell,
                                      const hero* current_hero,
                                      bool rollover);

    int convertID2HelpID(int id) const;
    static int GetPositionFromSchool(unsigned school_mask);
    static TSpellSchool GetSchoolFromPosition(int j);
    void DisplayNewSchool(int position);
};
SIZE(TSpellbookWindow, 0xcc);
SIZE(TSpellbookWindow::TSpellbookEntry, 0x0c);

#endif  /* HOMM3_SPELLBOOKWINDOW_H */
