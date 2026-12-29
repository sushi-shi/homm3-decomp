#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "advmgr.h"
#include "spelldefs.h"
#include "townmgr.h"
#include "misc.h"
#include "era.h"
#include "era_language.h"
#include "era_wog_text.h"
#include "era_beasts.h"
#include "era_changes.h"
#include "era_ranks.h"
#include "era_mixed.h"
#include "era_dialog.h"
#include "era_repairs.h"
#include "era_frame.h"
#include "era_window.h"
#include "inputmgr.h"
#include "textwdgt.h"
#include "era_career.h"
#include "era_creatures.h"
#include "era_commanders.h"
#include "era_gear.h"
#include "era_officers.h"
#include "era_options.h"
#include "era_rules.h"
#include "era_sites.h"
#include "era_calendar.h"
#include "army.h"
#include "cmbtmgr.h"
#include "bridge.h"
#include "state.h"

#include <limits.h>
#include <stdlib.h>
#include <string>

namespace Era {

// Arrow towers (casdem.cpp, 0x70CE31). Each Monday, and with each battle for
// the town, the towers of a castle win archers. A new owner starts again.
enum { TOWER_CENTER, TOWER_SIDE, TOWER_OWNER, TOWER_FIELDS, NO_TOWER_OWNER = 0, FIRST_TOWER_OWNER = 2 };

// Training used to wrap at 32768. Ignore negative counters from older games.
static int trainedArchers(int key, int count)
{
    const int bonus = max(0, read(TowerTraining, key));
    return bonus > INT_MAX - count ? INT_MAX : count + bonus;
}

static void trainTowers(const town* city)
{
    if (!plugins() || !setting(World::SettingTowers) || !city)
        return;
    const int key = city->id * TOWER_FIELDS;
    const int owner = city->playerOwner, last = read(TowerTraining, key+TOWER_OWNER);
    if (owner < 0 || (last != NO_TOWER_OWNER && last != owner+FIRST_TOWER_OWNER) ||
        !city->HasBuilding(CASTLE_CASTLE_ID, false)) {
        store(TowerTraining, key+TOWER_CENTER, 0);
        store(TowerTraining, key+TOWER_SIDE, 0);
    } else {
        store(TowerTraining, key+TOWER_CENTER, trainedArchers(key+TOWER_CENTER, 5));
        store(TowerTraining, key+TOWER_SIDE, trainedArchers(key+TOWER_SIDE, 3));
    }
    store(TowerTraining, key+TOWER_OWNER, owner+FIRST_TOWER_OWNER);
}

// An estimated battle never enters the combat manager. Its combatTown can
// still refer to the previous siege, even if this fight was in the open.
void trainBesieged(const town* city)
{
    trainTowers(city);
}

static bool s_blocked;

// The Gold Tower Arrow of the besieger silences the towers. The player who
// commands them hears of it once in a battle, in the engine's own words.
void towersBlocked(const combatManager& battle)
{
    if (s_blocked || battle.IsQuickCombat())
        return;
    s_blocked = true;
    NormalDialog("##### blockedes Towers.", NORMAL_DIALOG_DEFAULT);
}

void veteranTowers(combatManager& battle)
{
    s_blocked = false;
    if (!plugins() || !setting(World::SettingTowers) || !battle.combatTown)
        return;
    const int key = battle.combatTown->id * TOWER_FIELDS;
    for (int i = 0; i < battle.numArmies[COMBAT_DEFENDER]; ++i) {
        army& tower = battle.Armies[COMBAT_DEFENDER][i];
        if (tower.armyType != eCreatureArrowTower || tower.numTroops <= 0)
            continue;
        const int position = tower.gridIndex == combatManager::MAIN_BUILDING_GRIDINDEX ? TOWER_CENTER : TOWER_SIDE;
        tower.numTroops = trainedArchers(key + position, tower.numTroops);
    }
}

// The start of a day, before the first player's turn.
void beastDay()
{
    if (!plugins())
        return;
    if (gpGame->day == 1 && gpGame->get_current_turn() > 1)
        for (int i = 0; i < gpGame->townPool.size(); ++i)
            trainTowers(&gpGame->townPool[i]);
}

// CalcHideArea (0x7544BF). A hero with mana to spare pays for the darkness at
// the start of the turn.
static int shroud(hero* who, bool pay)
{
    // GEM's prima.dll replaces the raw Knowledge read at 0x7544E8.
    // Bytes 250 to 255 count as one before WoG applies its minimum of two.
    const int knowledge = max(2, archRepairs() ? who->GetPrimarySkill(ePriSkillKnowledge) :
                                                who->GetStoredPrimarySkill(ePriSkillKnowledge));
    const int mana = max(0, int(who->mana));
    const bool spare = mana > knowledge*10;
    int radius = 0;
    for (int n = spare ? knowledge : mana/10; n > 1; n /= 2)
        ++radius;
    if (pay && spare)
        who->mana = short(mana - radius);
    return max(1, radius);
}

// A hero with Darkness Dragons covers the land behind and around them. Allies
// keep their sight (MakeDarkness and HeroCheck, 0x7546BC and 0x754584).
static void cover(hero* who, int x, int y, bool pay)
{
    gpGame->ResetVisibility(x, y, who->mapZ, who->playerOwner, shroud(who, pay));
    gpGame->ResetAllPlayerVisibility();
}

// Darkness Dragons or Nagash's specialty.
static bool dark(const hero* who)
{
    const THeroSpecificAbility& a = akHeroSpecificAbilities[who->id];
    return who->heroArmy.IsMember(eCreatureDarknessDragon) ||
        (a.m_type == eHeroAbilityWoG && a.m_subject == eWoGDarkness);
}

void darken(hero* who, int x, int y)
{
    if (plugins() && who && who->playerOwner >= 0 && dark(who))
        cover(who, x, y, false);
}

// CorrectDwellings (0x7058ED): the day decides which Messengers a visitor meets.
// Only an unclaimed dwelling posts its own guard on a visit. Leave a
// player's garrison and the normal weekly growth alone after capture.
void changeMessengers(const NewmapCell& cell, const type_point& point)
{
    if (cell.type != CREATURE_GENERATOR_1 || cell.objectIndex != 93 || !plugins())
        return;
    const int id = gpGame->GetGeneratorId(point.x, point.y, point.z);
    if (id < 0)
        return;
    generator& home = gpGame->generatorPool[id];
    // GetCurDate (0x7103D2) uses the full day count even past day 32767.
    const int today = (gpGame->month - 1) * DAYS_PER_MONTH + (gpGame->week - 1) * DAYS_PER_WEEK + gpGame->day;
    const TCreatureType type = TCreatureType(eCreatureFireMessenger + today % 4);
    home.type[0] = type;
    if (home.get_owner() == NO_PLAYER) {
        home.guards.armies[0] = type;
        home.guards.numTroops[0] = 10;
    }
}

// Y_WoGDlg_ChooseArt of "wog native dialogs.era": the backpack, eight in a row.
//
//   +----------------------------+
//   |           text             |
//   | [][][][][][][][]           |   47 pixels a slot, the marked one has a
//   |  ...                       |   yellow frame
//   |      [ OK ]  [Cancel]      |
//   |hint                        |
//   +----------------------------+
class LeaveArtifactWindow : public HintWindow {
    enum { Title = 1, Line = 2, Slot = 10, Mark = 80, Row = 8, Step = 47, Left = 19, Top = 70 };
    hero* m_hero;
    int m_marked;

    static std::string nameOf(const type_artifact& item)
    {
        std::string name = akArtifactTraits[item.type].m_name;
        if (item.type == eArtifactSpellScroll)
            name += std::string(": ")+akSpellTraits[item.spell].m_name;
        return name;
    }

    void mark(int slot)
    {
        if (m_marked >= 0)
            GetWidget(Mark+m_marked)->set_visible(false);
        m_marked = slot;
        GetWidget(Mark+slot)->set_visible(true);
        GetWidget(DIALOG_RETURN_OK)->enable(true);
        DrawWindow(true);
    }

public:
    explicit LeaveArtifactWindow(hero* who) : HintWindow(412,525,Line), m_hero(who), m_marked(-1)
    {
        const unsigned middle = font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;
        frame(gpGame->GetLocalPlayerGamePos(),true);
        append(new textWidget(24,20,width-48,44,
                              "Here are all artifacts in your Hero's backpack. Choose one or none to leave.",
                              dialogFont(MediumFont),font::PRIMARY,Title,middle));
        append(new textWidget(8,height-26,width-16,18,"",dialogFont(SmallFont),font::PRIMARY,Line,middle));
        for (int i = 0; i < HERO_BACKPACK_CAPACITY; ++i) {
            const int x = Left+i%Row*Step, y = Top+i/Row*Step;
            append(new bitmapBorder(x-1,y-1,Step,Step,3,"artslot.pcx",widget::BITMAP_BORDER));
            outline(x-1,y-1,46,46,Mark+i,yellow());
            GetWidget(Mark+i)->set_visible(false);
            const type_artifact& item = who->get_backpack(i);
            if (item.type == eArtifactNone)
                continue;
            append(new iconWidget(x,y,44,44,Slot+i,"artifact.def",item.type));
            hint(Slot+i,nameOf(item));
        }
        okay(127,height-73,DIALOG_RETURN_OK,"iOkay.def",KEYCODE_ENTER);
        okay(223,height-73,DIALOG_RETURN_CANCEL,"iCancel.def",KEYCODE_ESCAPE);
        GetWidget(DIALOG_RETURN_OK)->enable(false);
        hint(DIALOG_RETURN_OK,dialogText(10, "Yes"));
        hint(DIALOG_RETURN_CANCEL,dialogText(11, "Cancel"));
    }

    virtual int handle_message(message& msg)
    {
        if (msg.id == MESSAGE_MOUSE_MOVE)
            hover(msg.mouseX,msg.mouseY);
        if (msg.id != MESSAGE_WIDGET)
            return MESSAGE_DISPATCH_CONSUME;
        const int slot = msg.codeY-Slot;
        if (msg.codeX == widget::WIDGET_DESELECT &&
            (msg.codeY == DIALOG_RETURN_OK || msg.codeY == DIALOG_RETURN_CANCEL))
            return finish(msg,msg.codeY);
        if (unsigned(slot) >= HERO_BACKPACK_CAPACITY)
            return MESSAGE_DISPATCH_CONSUME;
        const type_artifact& item = m_hero->get_backpack(slot);
        if (msg.codeX == widget::WIDGET_SELECT)
            mark(slot);
        else if (msg.codeX == widget::WIDGET_RIGHT_SELECT && item.type == eArtifactSpellScroll)
            showPopup(item.get_description(m_hero).c_str(),RES_SPELL,item.spell);
        else if (msg.codeX == widget::WIDGET_RIGHT_SELECT)
            showPopup(item.get_description(m_hero).c_str(),RES_ARTIFACT,item.type);
        return MESSAGE_DISPATCH_CONSUME;
    }

    // The slot of the backpack, or -1.
    int choose()
    {
        show();
        return gpWindowManager->dialogReturn == DIALOG_RETURN_OK ? m_marked : -1;
    }
};

// WoG's options 2, 10 and 902, all on by default. Ctrl-right-click on free ground
// beside the hero (H) offers to leave troops or an artifact there:
//
//     . . .
//     . H .
//     . . .
//
// Each square remembers whose troops were left on it, one bit a player.
static bool pickArtifact(hero* who, type_artifact& picked, int& slot)
{
    if (!who->get_number_in_backpack(true)) {
        NormalDialog("You have no artifacts in your backpack to leave.",NORMAL_DIALOG_DEFAULT);
        return false;
    }
    // wog native dialogs.era (0x1000CCDC) closes gaps before the window
    // opens. Cancel keeps that order. OK shifts the later items down.
    who->compactBackpack();
    slot = LeaveArtifactWindow(who).choose();
    if (slot < 0)
        return false;
    picked = who->get_backpack(slot);
    return true;
}

// The troops chosen in the window, or none. Only one kind can stay.
static TCreatureType pickTroops(hero* who, int& count)
{
    armyGroup left;
    for (;;) {
        do_monster_join_dialog(who,left,true);
        TCreatureType unit = eCreatureNone;
        const char* refusal = NULL;
        count = 0;
        for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT && !refusal; ++i) {
            const TCreatureType next = left.armies[i];
            if (next == eCreatureNone)
                continue;
            if (unit == eCreatureNone && next == eCreatureGhost)
                refusal = "Ghosts do not want to stay alone.";
            else if (unit == eCreatureNone && next >= eCreatureGhost+1 && next <= eCreatureGhost+4)
                refusal = "How dare you leave the God's present! Are you searching for your death?";
            else if (unit != eCreatureNone && next != unit)
                refusal = "Only one type of Creature can be left.\nOnly God can choose which of them will "
                          "survive.\nDo not put temptation in his way!";
            // The map stores a twelve-bit count. Keep the whole selection in
            // the dialog until it fits so no split stack is silently lost.
            if (left.numTroops[i] > 4095 - count) {
                refusal = "You can leave at most 4095 creatures on one square.";
                break;
            }
            unit = next;
            count += left.numTroops[i];
        }
        if (!refusal)
            return unit;
        NormalDialog(refusal,NORMAL_DIALOG_DEFAULT);
    }
}

// Mixed Neutrals marks the stack separately from its owner's bit.
enum { TroopsAlone = 1 << kNumPlayers };
// The next eight bits: troops that were left while option 10 was off.
enum { FirstStray = kNumPlayers + 1 };

bool leftBehind(const type_point& point)
{
    return (read(LeftTroops,tile(point)) & TroopsAlone) != 0;
}

static void removeTroops(const type_point& point, const type_point* movedTo)
{
    if (!plugins())
        return;
    const int key = tile(point);
    const Field fields[] = { LeftTroops, NeutralOwner, MonsterLoot };
    for (int i = 0; i < sizeof(fields)/sizeof(fields[0]); ++i) {
        const int value = read(fields[i],key);
        if (!value)
            continue;
        if (movedTo)
            store(fields[i],tile(*movedTo),value);
        store(fields[i],key,0);
    }
    removeMix(point,movedTo);
}

void forgetTroops(const type_point& point)
{
    removeTroops(point,NULL);
}

void moveTroops(const type_point& from, const type_point& to)
{
    if (from == to)
        return;
    forgetTroops(to);
    removeTroops(from,&to);
}

// PlaceCreature (Monsters.cpp 575). True: the hint is not shown any more.
bool leaveBehind(hero* who, const type_point& point, const char* hint)
{
    // Options 2 and 902. With one of them there is no question what to leave.
    const bool troops = setting(World::SettingLeaveTroops) != 0, relics = setting(World::SettingLeaveArtifacts) != 0;
    // wog native dialogs.era checks Ctrl at 0x7570EB before either option.
    if (!plugins() || !(GetKeyState(VK_CONTROL) & 0x8000) || (!troops && !relics) ||
        !who || unsigned(giCurPlayer) >= kNumPlayers || who->playerOwner != giCurPlayer ||
        !gpGame->IsLocalHuman(giCurPlayer) || who->mapZ != point.z ||
        abs(who->mapX-point.x) > 1 || abs(who->mapY-point.y) > 1)
        return false;
    const NewmapCell& cell = *gpGame->get_cell(point);
    // EmptyPlace (0x711431) also allows passable land over the Grail.
    if (cell.GroundSet == eTerrainWater || cell.GroundSet == eTerrainRock ||
        !cell.Passable || cell.is_trigger || cell.type == EVENT)
        return false;
    std::string text = hint;
    text += "\n\nYou can leave a part of your Army to protect this land against invasion.\n"
            "Or you can leave an Artifact from your backpack.\n\nDo what you think is best.";
    int answer = troops ? DIALOG_RETURN_CHOICE_1 : DIALOG_RETURN_CHOICE_2;
    if (troops && relics) {
        // The labels belong to this dialog alone. GEM uses the Archangel
        // and Sword pictures for the two choices.
        PictureWords captions;
        captions.add(RES_MONSTER, eCreatureArchangel, "Troops");
        captions.add(RES_ARTIFACT, eArtifactSwordOfJudgement, "Artifact");
        NormalDialog(text.c_str(),NORMAL_DIALOG_CHOOSE_OPTIONAL,-1,-1,
                     RES_MONSTER,eCreatureArchangel,RES_ARTIFACT,eArtifactSwordOfJudgement);
        answer = gpWindowManager->dialogReturn;
    }
    if (answer == DIALOG_RETURN_CHOICE_2) {
        type_artifact item;
        int slot;
        if (!pickArtifact(who,item,slot))
            return true;
        const bool scroll = item.type == eArtifactSpellScroll;
        ExtraInfoUnion data;
        data.extraInfo = 0;
        if (scroll)
            data.custom_spell_scroll_info.spell = item.spell;
        if (!setUpPlaced(scroll ? SPELL_SCROLL : ARTIFACT,data))
            return true;
        const unsigned before = gpGame->worldMap.Objects.size();
        gpGame->InsertObject(point.x,point.y,point.z,scroll ? SPELL_SCROLL : ARTIFACT,scroll ? 0 : int(item.type),
                             data.extraInfo);
        if (gpGame->worldMap.Objects.size() > before)
            who->remove_backpack_artifact(short(slot));
    } else if (answer == DIALOG_RETURN_CHOICE_1) {
        int count;
        const TCreatureType unit = pickTroops(who,count);
        if (unit == eCreatureNone)
            return true;
        ExtraInfoUnion data;
        data.extraInfo = 0;
        data.monster_info.qty = count;
        data.monster_info.disposition = 10;
        const unsigned before = gpGame->worldMap.Objects.size();
        gpGame->InsertObject(point.x,point.y,point.z,MONSTER,unit,data.extraInfo);
        if (gpGame->worldMap.Objects.size() == before) {
            who->heroArmy.Add(unit,count);
            return true;
        }
        gpGame->SetupAdjacentMons();
        forgetTroops(point);
        int marks = TroopsAlone;
        if (!setting(World::SettingRejoin))
            marks |= 1 << (FirstStray+giCurPlayer);
        store(LeftTroops,tile(point),marks | 1<<giCurPlayer);
        ownNeutrals(point,giCurPlayer);
    } else
        return true;
    gpAdvManager->CompleteDraw(true);
    gpAdvManager->UpdateScreen(0,1);
    // CompleteDraw leaves the hero panel showing its old troop counts.
    if (answer == DIALOG_RETURN_CHOICE_1 && archRepairs())
        refreshMapLocators();
    // Native dialogs at 0x757426 and 0x75758E discard the old search
    // before showing the route past the new obstacle.
    gpAdvManager->Reseed();
    gpAdvManager->fullySeeded = 0;
    refreshRoute();
    return true;
}

static bool ownTroops(const hero* who, const type_point& point)
{
    return plugins() && unsigned(who->playerOwner) < kNumPlayers &&
        (read(LeftTroops,tile(point)) & 1<<who->playerOwner);
}

// E2MCheck2Kill: troops join their owner again without a price.
// Without option 10 they run away, and the visit ends (true).
bool recallTroops(const hero* who, NewmapCell& cell, const type_point& point)
{
    if (!ownTroops(who,point))
        return false;
    if (read(LeftTroops,tile(point)) & 1 << (FirstStray+who->playerOwner)) {
        scatterTroops(who,cell,point);
        gpAdvManager->EraseObj(&cell,point,true);
        return true;
    }
    cell.monster_info.disposition = -4;
    return false;
}

// E2MWoMoNoBattle: troops that were turned down run away without a fight.
bool scatterTroops(const hero* who, const NewmapCell& cell, const type_point& point)
{
    if (!ownTroops(who,point))
        return false;
    NormalDialog("These monsters that you have left all alone no longer trust you and scatter.",
                 NORMAL_DIALOG_DEFAULT,-1,-1,RES_MONSTER,cell.objectIndex);
    return true;
}

// The start of a player's turn (0x705457).
void beastMorning(int player)
{
    int i, j;
    if (!plugins() || player < 0 || player >= kNumPlayers)
        return;
    // WoG's option 9, on by default. Heroes without an owner count as well.
    for (i = 0; i < kNumHeroes && setting(World::SettingCentaurs); ++i) {
        hero* who = gpGame->GetHero(THeroID(i));
        if (who->playerOwner >= 0 && who->playerOwner < kNumPlayers && gpGame->IsHuman(who->playerOwner))
            continue;
        for (j = 0; j < armyGroup::ARMY_GROUP_SLOT_COUNT; ++j)
            if (who->heroArmy.armies[j] == eCreatureGrandElf)
                who->heroArmy.armies[j] = eCreatureSylvanCentaur;
    }
    for (i = 0; i < kNumHeroes; ++i) {
        hero* who = gpGame->GetHero(THeroID(i));
        if (who->playerOwner == player && dark(who))
            cover(who, who->mapX, who->mapY, true);
    }
}

// A click with Ctrl on Grand Elves or Centaur Captains in the hero window
// (0x74F7DE, WoG's option 9). As many of each become Sylvan Centaurs as there
// are pairs; the rest stays.
bool uniteElves(hero* who, int slot)
{
    if (!plugins() || !setting(World::SettingCentaurs) || !who || unsigned(who->playerOwner) >= kNumPlayers ||
            !gpGame->player[who->playerOwner].isLocal)
        return false;
    if (unsigned(slot)>=armyGroup::ARMY_GROUP_SLOT_COUNT)
        return false;
    armyGroup& group = who->heroArmy;
    TCreatureType partner = eCreatureNone;
    if (group.armies[slot] == eCreatureEliteCentaur)
        partner = eCreatureGrandElf;
    if (group.armies[slot] == eCreatureGrandElf)
        partner = eCreatureEliteCentaur;
    if (partner == eCreatureNone)
        return false;
    int i, pairs = 0;
    for (i=0; i<armyGroup::ARMY_GROUP_SLOT_COUNT && pairs<group.numTroops[slot]; ++i)
        if (group.armies[i] == partner)
            pairs += min(group.numTroops[i], group.numTroops[slot]-pairs);
    TroopSlot before[7];
    if (pairs<=0 || !snapshotArmy(before, group))
        return false;
    NormalDialog(wogText(Wog::CombineSylvanCentaurs), NORMAL_DIALOG_YESNO, -1, -1,
                 RES_MONSTER, eCreatureEliteCentaur, RES_MONSTER, eCreatureGrandElf, -1, 0,
                 RES_MONSTER, eCreatureSylvanCentaur);
    if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT || !matchesArmy(before,group))
        return false;
    armyGroup after = group;
    if (pairs != group.numTroops[slot]) {
        after.numTroops[slot] -= pairs;
        for (i=0; i<armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
            if (group.armies[i] == partner)
                after.armies[i] = eCreatureSylvanCentaur;
    } else {
        after.armies[slot] = eCreatureSylvanCentaur;
        for (i=0; i<armyGroup::ARMY_GROUP_SLOT_COUNT && pairs; ++i) {
            if (group.armies[i] != partner)
                continue;
            const int used = min(pairs, group.numTroops[i]);
            after.numTroops[i] -= used;
            pairs -= used;
            if (!after.numTroops[i])
                after.armies[i] = eCreatureNone;
        }
    }
    return Troops::reform(group, after);
}
}
