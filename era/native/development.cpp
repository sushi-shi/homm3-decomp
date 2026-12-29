#include "book.h"
#include "../development.h"

#include <charconv>
#include <climits>
#include <string_view>
#include <system_error>

namespace Era::Native {
namespace {
using namespace Development;
using std::string;
using std::string_view;
using std::to_string;

constexpr int adventureScreen = 0, battleScreen = 1;

bool singlePlayer(const WorldReady& e)
{
    int humans = 0;
    for (const auto& seat : e.players)
        humans += seat.occupied && seat.human;
    return humans == 1;
}

void enableEditor(const Book&, const WorldReady& e, WorldReadyResult& r)
{
    r.trainer = singlePlayer(e);
}

void enableHints(const Book&, const WorldReady& e, WorldReadyResult& r)
{
    r.coordinates = singlePlayer(e);
}

void hintKey(const Book&, const ScreenCommand& e, ScreenCommandResult& r)
{
    if (!e.network && e.down && e.screen == adventureScreen && e.device == InputKeyboard &&
        e.shift && !e.alt && !e.ctrl && e.key == PressF6) {
        r.action = RequestTrainer;
        r.entry = EditTools;
        r.selection = -1;
    }
}

string point(int x, int y, int z, int object, int subtype)
{
    return "(" + to_string(x) + "," + to_string(y) + "," + to_string(z) + ")  Object " +
           to_string(object) + "/" + to_string(subtype);
}

void tile(const Book&, const AdventureLook& e, AdventureLookResult& r)
{
    if (e.phase != LookSuffix || e.popup || !e.visible || e.active != 1) return;
    string text = "  " + point(e.x, e.y, e.z, e.object, e.subtype);
    if (e.hero >= 0) text += "  Hero #" + to_string(e.hero);
    if (e.city >= 0) text += "  Town #" + to_string(e.city);
    label(r.suffix, text);
}

void openEditor(const Book&, const ScreenCommand& e, ScreenCommandResult& r)
{
    if (!e.down || e.network || e.people || e.ctrl || e.shift || e.step) return;
    if (e.device == InputKeyboard && !e.alt) {
        if (e.screen == battleScreen && e.localSide && e.key == PressF3)
            r.entry = EditBattle;
        else if (e.screen == adventureScreen && e.key == PressF2)
            r.entry = EditRoster;
        else if (e.screen == adventureScreen && e.key == PressF3)
            r.entry = EditScanner;
        else if (e.screen == adventureScreen && e.key == PressF6)
            r.entry = EditSelectHero;
        else return;
        r.action = RequestTrainer;
        r.selection = -1;
    } else if (e.screen == adventureScreen && e.device == InputLeft && e.alt) {
        switch (e.role) {
        case TargetHeroLocator: case TargetHeroPortrait: r.entry = EditHero; break;
        case TargetTownLocator: r.entry = EditTown; break;
        case TargetMap: r.entry = EditHero; break;
        default: return;
        }
        r.selection = e.role == TargetMap ? -1 : e.slot;
        r.action = RequestEdit;
    }
}

// This table is both the grammar's dispatch list and the in-game reference.
// Names with spaces are always the last operand. No partial-name matching.
enum Verb {
    Hero, Army, Tile, Town, Stock, Followers, Level, LevelUp, Experience, Primary, Skill, Reset, Luck,
    Morale, Mana, Moves, Unit, Stack, Rank, Training, Angels, Knights, Machines, Spell, Forget, Spells,
    ForgetAll, Artifact, Drop, Scroll, Unscroll, CommanderStatus, Class, CommandLevel, Power, Gear,
    Hench, HenchXP, Resource, Resources, Build, Demolish, Builder, Jump, Place, Erase, Owner, EventAccess,
    Events, Passability, Day, Show, Hide, RevealPuzzle, Win, Lose, AI, Cast
};
struct Word {
    Page page;
    Verb verb;
    const char* name;
    const char* arguments;
};
constexpr Word words[] = {
    {Inspect,Hero,"hero",""}, {Inspect,Army,"army",""}, {Inspect,Tile,"tile",""},
    {Inspect,Town,"town",""}, {Inspect,Stock,"stock",""}, {Inspect,Followers,"companions",""},
    {Heroes,Level,"level","1..75 or 88"}, {Heroes,LevelUp,"levelup",""},
    {Heroes,Experience,"xp","points"}, {Heroes,Primary,"primary","attack/defense/power/knowledge/all value"},
    {Heroes,Skill,"skill","rank skill"}, {Heroes,Reset,"reset",""},
    {Heroes,Luck,"luck","[-3..3]"}, {Heroes,Morale,"morale","[-3..3]"},
    {Heroes,Mana,"mana","[points]"}, {Heroes,Moves,"moves","[points]"},
    {Troops,Unit,"unit","count creature"}, {Troops,Stack,"stack","slot count [creature]"},
    {Troops,Rank,"rank","slot/all 0..11"}, {Troops,Training,"training","slot/all points"},
    {Troops,Angels,"angels",""}, {Troops,Knights,"knights",""}, {Troops,Machines,"machines",""},
    {SpellAndGear,Spell,"spell","spell"}, {SpellAndGear,Forget,"forget","spell"},
    {SpellAndGear,Spells,"spells",""}, {SpellAndGear,ForgetAll,"forgetall",""},
    {SpellAndGear,Artifact,"artifact","item"}, {SpellAndGear,Drop,"drop","item"},
    {SpellAndGear,Scroll,"scroll","spell"}, {SpellAndGear,Unscroll,"unscroll","spell"},
    {Companions,CommanderStatus,"commander","on/off"}, {Companions,Class,"class","0..8"},
    {Companions,CommandLevel,"commandlevel","1..74"}, {Companions,Power,"power","slot rank"},
    {Companions,Gear,"gear","slot item/none [wins]"}, {Companions,Hench,"hench","creature"},
    {Companions,HenchXP,"henchxp","points"},
    {Towns,Resource,"resource","wood/mercury/ore/sulfur/crystal/gems/gold/mithril/all amount"},
    {Towns,Resources,"resources",""}, {Towns,Build,"build","[building ID/all]"},
    {Towns,Demolish,"demolish","building ID/all"}, {Towns,Builder,"builder","on/off"},
    {Map,Jump,"jump",""}, {Map,Place,"place","object ID [subtype]"}, {Map,Erase,"erase",""},
    {Map,Owner,"owner","self/neutral"}, {Map,EventAccess,"event","on/off"},
    {Map,Events,"events","on/off"}, {Map,Passability,"passability","on/off"},
    {Map,Day,"date","month week day"}, {Map,Show,"show",""}, {Map,Hide,"hide",""},
    {Map,RevealPuzzle,"puzzle",""}, {Map,Win,"win",""}, {Map,Lose,"lose",""}, {Map,AI,"ai",""},
    {Combat,Hero,"hero",""}, {Combat,Army,"army",""}, {Combat,Cast,"cast","on/off"},
    {Combat,Spells,"spells",""}, {Combat,Win,"win",""}, {Combat,Lose,"lose",""}
};
constexpr const char* pages[] = {
    "Command line","Inspect","Hero","Army","Spells and items","Companions","Town and resources",
    "Adventure map","Battle"
};

string reference(int page)
{
    string text;
    if (page == Console)
        text = "Enter a command, or type help for the list.\nUse full names or IDs. Enter hero, army, tile, town or stock to inspect.\nTo undo an adventure edit, load Development undo.";
    else {
        for (const auto& word : words)
            if (word.page == page)
                text += string(word.name) + " " + word.arguments + "\n";
        if (page == Troops || page == Companions)
            text += "Slots start at 1. ";
        if (page == SpellAndGear || page == Heroes || page == Troops || page == Companions)
            text += "Use full names or IDs.";
    }
    return text;
}

string_view trim(string_view value)
{
    const auto at = value.find_first_not_of(" \t");
    if (at == string_view::npos) return {};
    return value.substr(at, value.find_last_not_of(" \t") - at + 1);
}

string lower(string_view value)
{
    string result(value);
    for (char& ch : result)
        if ('A' <= ch && ch <= 'Z') ch = char(ch - 'A' + 'a');
    return result;
}

string_view take(string_view& line)
{
    const auto at = line.find_first_of(" \t");
    const auto token = line.substr(0,at);
    line = at == string_view::npos ? string_view() : trim(line.substr(at));
    return token;
}

bool number(string_view token, int low, int high, int& value)
{
    if (token.empty()) return false;
    int parsed = 0;
    auto end = token.data() + token.size();
    auto result = std::from_chars(token.data(), end, parsed);
    if (result.ec != std::errc{} || result.ptr != end || parsed < low || parsed > high)
        return false;
    value = parsed;
    return true;
}

template<size_t N> int option(string_view text, const char* const (&names)[N])
{
    int index;
    if (number(text, 0, int(N)-1, index)) return index;
    const string key = lower(text);
    for (size_t i=0; i<N; ++i)
        if (key == names[i]) return int(i);
    return -1;
}

bool resolve(const Book& b, int kind, string_view text, int& id)
{
    if (text.empty()) return false;
    const int high = kind == thingUnit ? creature::dracolich : kind == thingSpell ? 69 :
                     kind == thingArtifact ? int(item::blankHorn) : int(skill::firstAid);
    if (number(text,0,high,id)) return true;
    const string name = lower(text);
    id = -1;
    for (int i=0; i<=high; ++i) {
        if (lower(b.name(kind,i)) != name && (kind != thingUnit || lower(b.name(thingUnits,i)) != name))
            continue;
        if (id >= 0) return false;
        id = i;
    }
    return id >= 0;
}

string actor(const EditDialog& e)
{
    return string(e.subject) + " #" + to_string(e.hero);
}

string unitName(const Book& b, int unit)
{
    return b.name(thingUnit,unit) + " #" + to_string(unit);
}

string stack(const Book& b, int unit, int count)
{
    return count < 1 || unit < 0 ? "empty" : to_string(count) + " x " + unitName(b,unit);
}

string diff(const string& field, int from, int to)
{
    return field + "  " + to_string(from) + " -> " + to_string(to);
}

bool information(EditDialogResult& r, const string& text)
{
    r.action = Information;
    label(r.title,text);
    return true;
}

bool proposal(EditDialogResult& r, int command, const string& text)
{
    r.action = Proposal;
    r.command = command;
    label(r.title,text);
    return true;
}

bool flag(string_view value, int& state)
{
    const auto key = lower(value);
    if (key != "on" && key != "off") return false;
    state = key == "on";
    return true;
}

constexpr const char* stats[]{"attack","defense","power","knowledge","all"};
constexpr const char* materials[]{"wood","mercury","ore","sulfur","crystal","gems","gold","mithril","all"};

bool parse(const Book& b, const EditDialog& e, const Word& word, string_view args, EditDialogResult& r)
{
    const bool battle = e.command == EditBattle;
    const string name = actor(e);
    const Verb verb = word.verb;
    if (!*word.arguments && !args.empty()) return false;
    const bool needsHero = (word.page >= Heroes && word.page <= Companions) || verb == Hero ||
                           verb == Army || verb == Followers || verb == Jump || verb == Spells;
    if (needsHero && e.hero < 0) return information(r,"Select one of your heroes first.");
    const auto heroChange = [&](int op,const string& text) {
        return proposal(r,op,name + "\n" + text);
    };
    r.index = -1;
    r.mode = 1; // absolute assignment
    switch (verb) {
    case Hero: {
        string text = name + "  Level " + to_string(e.level) + "  XP " + to_string(e.uses);
        for (int i=0; i<4; ++i)
            text += "\n" + string(stats[i]) + " " + to_string(e.primary[i]);
        text += "\nMovement " + to_string(e.movement) + "  Mana " + to_string(e.mana);
        text += "\n" + string(e.names[8]) + "  " + e.names[9];
        return information(r,text);
    }
    case Army: {
        string text = name;
        for (int i=0; i<7; ++i)
            text += "\n" + to_string(i+1) + "  " + stack(b,e.units[i],e.counts[i]) + e.names[i+1];
        return information(r,text);
    }
    case Tile:
        if (e.x < 0) return information(r,"Point to a visible map tile first.");
        return information(r,point(e.x,e.y,e.z,e.object,e.subtype) + e.names[0]);
    case Town:
        r.command = EditTown;
        return information(r,e.town < 0 ? "Select one of your towns first." :
            string(e.name) + " #" + to_string(e.town) + "  " + e.color);
    case Stock: {
        string text = e.color;
        for (int i=0; i<(e.mithril ? 8 : 7); ++i)
            text += "\n" + string(materials[i]) + "  " + to_string(e.stocks[i]);
        return information(r,text);
    }
    case Followers: {
        string text = name;
        if (e.officers)
            text += "\nCommander class " + to_string(e.commander.faction) + "  Level " +
                    to_string(e.commander.level) + "  XP " + to_string(e.commander.experience);
        if (e.helpers)
            text += "\nHenchman " + unitName(b,e.henchman.unit) + "  XP " + to_string(e.henchman.experience);
        return information(r,text);
    }
    case Level: case LevelUp:
        if (verb == LevelUp) r.level = e.level == 75 ? 88 : e.level + 1;
        else if (!number(args,1,88,r.level)) return false;
        if (r.level > 75 && r.level != 88) return false;
        return heroChange(EditLevels,diff("Level",e.level,r.level));
    case Experience:
        if (!number(args,0,1810034207,r.value)) return false;
        return heroChange(EditExperience,diff("Experience",e.uses,r.value));
    case Primary: {
        r.index = option(take(args),stats);
        if (r.index < 0 || !number(args,r.index >= 2 ? 1 : 0,249,r.value)) return false;
        string text;
        for (int i=0; i<4; ++i)
            if (r.index == i || r.index == 4) text += diff(stats[i],e.primary[i],r.value) + "\n";
        return heroChange(EditPrimary,text);
    }
    case Skill:
        if (!number(take(args),0,e.top,r.value) || !resolve(b,thingSkill,args,r.index)) return false;
        return heroChange(EditSkills,diff(b.name(thingSkill,r.index),e.skills[r.index],r.value));
    case Reset:
        return heroChange(EditClearSkills,"Reset level, experience and skills to their starting limits.");
    case Luck: case Morale:
        r.value = 3;
        if (!args.empty() && !number(args,-3,3,r.value)) return false;
        return heroChange(verb == Luck ? EditLuck : EditMorale,
                          string(e.names[verb == Luck ? 8 : 9]) + " -> " + to_string(r.value));
    case Moves: case Mana:
        r.value = verb == Moves ? 1000000 : 10000;
        if (!args.empty() && !number(args,0,verb == Moves ? 1000000 : 32767,r.value)) return false;
        return heroChange(verb == Moves ? EditMovement : EditMana,
                          verb == Moves ? diff("Movement",e.movement,r.value) : diff("Mana",e.mana,r.value));
    case Unit:
        if (!number(take(args),1,1000000,r.value) || !resolve(b,thingUnit,args,r.index)) return false;
        return heroChange(EditTroops,"Add " + stack(b,r.index,r.value));
    case Stack: {
        if (!number(take(args),1,7,r.index) || !number(take(args),0,1000000,r.value)) return false;
        const int i = --r.index;
        r.object = e.units[i];
        if (!args.empty() && (!r.value || !resolve(b,thingUnit,args,r.object))) return false;
        if (r.object < 0) return false;
        return heroChange(EditStack,"Slot " + to_string(i+1) + "  " + stack(b,e.units[i],e.counts[i]) +
                          " -> " + stack(b,r.object,r.value));
    }
    case Rank: case Training: {
        if (!e.veterans) return information(r,"Enable troop experience before editing training.");
        const auto slot = take(args);
        if (lower(slot) != "all") {
            if (!number(slot,1,7,r.index)) return false;
            if (e.units[--r.index] < 0) return false;
        }
        if (!number(args,0,verb == Rank ? 11 : INT_MAX,r.value)) return false;
        string text;
        for (int i=0; i<7; ++i)
            if ((r.index < 0 || r.index == i) && e.units[i] >= 0)
                text += "Slot " + to_string(i+1) + e.names[i+1] + "\n";
        return heroChange(verb == Rank ? EditRanks : EditTraining,
                          text + (verb == Rank ? "Rank -> " : "XP -> ") + to_string(r.value));
    }
    case Angels: case Knights:
        r.index = verb == Angels ? creature::archangel : creature::blackKnight;
        r.value = verb == Angels ? 5 : 10;
        return heroChange(FillSlots,"Each empty slot -> " + stack(b,r.index,r.value));
    case Machines:
        return heroChange(EditMaxMachines,"Add missing war machines.");
    case Spell: case Forget: case Scroll: case Unscroll:
        if (!resolve(b,thingSpell,args,r.index)) return false;
        r.mode = verb == Forget || verb == Unscroll ? 2 : 1;
        r.amount = verb == Spell && !e.book;
        r.value = -1;
        return heroChange(verb == Spell || verb == Forget ? EditSpells : EditScroll,
                          string(verb == Spell ? "Learn " : verb == Forget ? "Forget " :
                                 verb == Scroll ? "Give scroll of " : "Take scroll of ") +
                          b.name(thingSpell,r.index) + " #" + to_string(r.index));
    case Spells: case ForgetAll:
        r.value = verb == Spells;
        return heroChange(EditSpellsAll,r.value ? "Give a spellbook, learn all ordinary spells and set mana to 1000." :
                          "Remove all spells from the book.");
    case Artifact: case Drop:
        if (!resolve(b,thingArtifact,args,r.index) || r.index == item::spellScroll ||
            r.index == item::highlightedSlot || r.index == item::artifactLock) return false;
        r.mode = verb == Drop ? 2 : 1;
        r.value = 1;
        return heroChange(EditGear,string(verb == Drop ? "Take " : "Give ") + b.name(thingArtifact,r.index) +
                          " #" + to_string(r.index));
    case CommanderStatus: case Class: case CommandLevel: case Power: case Gear: {
        if (!e.officers) return information(r,"Enable commanders before editing a commander.");
        const auto& c = e.commander;
        if (verb == CommanderStatus) {
            if (!flag(args,r.value)) return false;
            r.value = r.value ? 1 : 2;
            if (r.value == 2 && c.status != 1) return false;
            return heroChange(EditCommander,r.value == 1 ? "Hire or revive the commander." : "Dismiss the commander.");
        }
        if (c.status != 1) return information(r,"Hire the commander first.");
        if (verb == Class) {
            if (!number(args,0,8,r.value)) return false;
            return heroChange(EditCommandClass,diff("Commander class",c.faction,r.value));
        }
        if (verb == CommandLevel) {
            if (!number(args,1,74,r.value)) return false;
            return heroChange(EditCommandLevel,diff("Commander level",c.level,r.value));
        }
        if (!number(take(args),1,6,r.index)) return false;
        --r.index;
        if (verb == Power) {
            if (!number(args,0,5,r.value)) return false;
            return heroChange(EditCommandPower,diff("Commander power " + to_string(r.index+1),c.skills[r.index],r.value));
        }
        const auto item = take(args);
        if (lower(item) != "none") {
            if (!number(item,146,155,r.object)) return false;
            if (!args.empty() && !number(args,0,32767,r.amount)) return false;
            for (int i=0; i<6; ++i)
                if (i != r.index && c.equipment[i] == r.object) return false;
        } else if (!args.empty()) return false;
        return heroChange(EditCommandGear,diff("Commander item",c.equipment[r.index],r.object) +
                          "\n" + diff("Victories",c.battles[r.index],r.amount));
    }
    case Hench: case HenchXP:
        if (!e.helpers) return information(r,"Enable henchmen before editing a henchman.");
        if (verb == Hench) {
            if (!resolve(b,thingUnit,args,r.value)) return false;
            return heroChange(EditHenchUnit,"Henchman -> " + unitName(b,r.value));
        }
        if (!number(args,0,2000000000,r.value)) return false;
        return heroChange(EditHenchman,diff("Henchman experience",e.henchman.experience,r.value));
    case Resource: {
        r.index = option(take(args),materials);
        if (r.index < 0 || (r.index == 7 && !e.mithril) || !number(args,0,INT_MAX,r.value)) return false;
        string text;
        for (int i=0; i<(e.mithril ? 8 : 7); ++i)
            if (i == r.index || r.index == 8) text += diff(materials[i],e.stocks[i],r.value) + "\n";
        return proposal(r,EditResources,string(e.color) + "\n" + text);
    }
    case Resources:
        return proposal(r,Supplies,string(e.color) + "\nAdd the standard resource grant.");
    case Build: case Demolish:
        if (e.town < 0) return information(r,"Select one of your towns first.");
        if (!(verb == Build && args.empty()) && lower(args) != "all" && !number(args,0,43,r.index))
            return false;
        r.value = verb == Build;
        return proposal(r,EditBuilding,string(e.name) + " #" + to_string(e.town) +
                        (r.value ? "\nBuild " : "\nRemove ") +
                        (r.index < 0 ? string("all eligible buildings") : "building #" + to_string(r.index)));
    case Builder: case Passability: case Events: case Cast: {
        if (!flag(args,r.value)) return false;
        const int index = verb == Builder ? 3 : verb == Events ? 1 : verb == Passability ? 2 : 5;
        if (e.flags[index] == r.value) return information(r,"That option already has this setting.");
        return proposal(r,verb == Builder ? EditFastBuild : verb == Events ? EditEvent :
                        verb == Passability ? EditPassability : EditMulticast,
                        string(word.name) + (r.value ? "  off -> on" : "  on -> off"));
    }
    case Day:
        if (!number(take(args),1,65535,r.month) || !number(take(args),1,4,r.week) || !number(args,1,7,r.day)) return false;
        return proposal(r,EditDay,diff("Month",e.month,r.month) + "\n" + diff("Week",e.week,r.week) +
                        "\n" + diff("Day",e.day,r.day));
    case Jump: case Owner: case Erase: case Place: case EventAccess: {
        if (e.x < 0) return information(r,"Point to a visible map tile first.");
        string text = point(e.x,e.y,e.z,e.object,e.subtype) + "\n";
        if (verb == Jump) {
            r.index = r.value = 1;
            text += "Move " + name + " here.";
        } else if (verb == Owner) {
            const string chosen = lower(args);
            if (chosen != "self" && chosen != "neutral") return false;
            r.index = 2;
            r.value = chosen == "self" ? e.owner : 8;
            text += string("Owner -> ") + (r.value == 8 ? "neutral" : e.color);
        } else if (verb == Erase) {
            r.index = 3;
            text += "Remove this map object.";
        } else if (verb == Place) {
            if (!number(take(args),1,231,r.object) || (!args.empty() && !number(args,0,65535,r.subtype))) return false;
            r.index = 4;
            text += "Place " + to_string(r.object) + "/" + to_string(r.subtype);
        } else {
            if (!flag(args,r.value)) return false;
            r.index = r.value ? 6 : 5;
            text += r.value ? "Enable event for my player." : "Disable event for my player.";
        }
        return proposal(r,EditMap,text);
    }
    case Show: case Hide:
        return proposal(r,verb == Show ? EditReveal : EditHide,verb == Show ? "Reveal the map." : "Restore local fog.");
    case RevealPuzzle:
        return proposal(r,Puzzle,"Complete the puzzle map.");
    case Win: case Lose:
        r.value = verb == Win;
        return proposal(r,battle ? int(EditDamage) : int(verb == Win ? Victory : Defeat),
                        string(verb == Win ? "Win this " : "Lose this ") + (battle ? "battle." : "scenario."));
    case AI:
        return proposal(r,Autoplay,"Let the computer take this player's turns.");
    }
    return false;
}

void command(const Book& b, const EditDialog& e, EditDialogResult& r)
{
    if (!e.trainer || !e.own) return;
    const bool battle = e.command == EditBattle;
    if (!e.asked || lower(trim(e.answer)) == "help") {
        if (!battle && (e.choice == Menu || e.asked)) {
            r.action = Categories;
            label(r.title,"Development editor");
            for (int i=0; i<Combat; ++i) label(r.labels[i],pages[i]);
        } else {
            r.action = Input;
            label(r.title,reference(battle ? Combat : e.choice));
        }
        return;
    }
    auto args = trim(e.answer);
    const string verb = lower(take(args));
    for (const auto& word : words) {
        if ((word.page == Combat) != battle || verb != word.name) continue;
        if (!parse(b,e,word,args,r))
            information(r,string("Use ") + word.name + " " + word.arguments +
                        "\nEnter a complete, unique name or a valid ID and a number within range.");
        return;
    }
    information(r,"Unknown command. Type help to see the available commands.");
}
}

void development(Book& b)
{
    if (b.tools.count("development_editor")) {
        b.add("development_editor",enableEditor);
        b.add("development_editor",openEditor);
        b.add("development_editor",command);
    }
    if (b.tools.count("development_tiles")) {
        b.add("development_tiles",enableHints);
        b.add("development_tiles",hintKey);
        b.add("development_tiles",tile);
    }
    b.priority("development_editor",onScreenCommand,500);
    b.priority("development_tiles",onScreenCommand,500);
}
}
