// Findings 35, 44 and 81c. Read the released assets through the game.
#include "combatwindow.h"
#include "era_sites.h"
#include "lodfile.h"

namespace ReleaseTextChecks {

// The names alone do not identify the winner. For example, the Citadel
// in gem_hota.pac also has this name, but is 15005 bytes (CRC 730382e6).
static void picture(const char* name, const char* source, int bytes, unsigned long digest)
{
    LODFile* file = ResourceManager::PointToSpriteResource(name);
    const LODEntry* entry = file ? file->getItemIndex(name) : NULL;
    const int size = entry ? entry->size : 0;
    unsigned long actual = 0;
    if (size == bytes) {
        std::vector<unsigned char> data(size);
        if (!ResourceManager::ReadFromResource(file, &data[0], size))
            actual = crc32(0, &data[0], size);
    }
    printf("find_text %s %d bytes CRC %08lx, expected %s %d bytes CRC %08lx\n",
           name, size, actual, source, bytes, digest);
    check(size == bytes && actual == digest, name);
}

static void pictures(bool wog)
{
    const bool gem = modFile("Game Enhancement Mod", "gem_hota.pac");
    const bool towns = modFile("WoG Fix Lite", "WF_Towns.pac");
    const bool buttons = modFile("Game Enhancement Mod", "gem_interface.pac");
    printf("find_text archives gem_hota.pac=%d WF_Towns.pac=%d gem_interface.pac=%d\n",
           int(gem), int(towns), int(buttons));
    const char* root = ResourceManager::ExpansionDirectory();
    if (root && GetFileAttributesA((std::string(root) + "\\h3era-resources.json").c_str()) != (DWORD)-1)
        check(gem && towns && buttons && wog, "the release includes both town archives, GEM buttons and WoG texts");
    if (gem) {
        picture("AH01f_.def", "gem_hota.pac", 67849, 0xedf25f78UL);
        picture("avcramf0.def", "gem_hota.pac", 19928, 0x3effd256UL);
    }
    if (towns)
        picture("AVCnecc0.def", "WF_Towns.pac", 16681, 0x7724f310UL);
    else if (gem)
        picture("AVCnecc0.def", "gem_hota.pac", 15005, 0x730382e6UL);
    if (buttons)
        picture("icm003q.def", "gem_interface.pac", 6347, 0xebccfac0UL);
}

static void stones()
{
    // HintTrigger uses rows 201..204 of zmess00.txt over the normal chest name.
    static const char* const names[] = {
        "Opal of Magic", "Ruby of Offense", "Sapphire of Defense", "Emerald of Speed"
    };
    NewmapCell cell;
    cell.type = TREASURE_CHEST;
    cell.object_type_index = 0;
    cell.is_trigger = true;
    for (int i = 0; i < 4; ++i) {
        cell.objectIndex = 7 + i;
        strcpy(gText, "Treasure Chest");
        Era::siteHint(&cell, 0, false);
        check(!strcmp(gText, names[i]), names[i]);
    }
}

// Silence the sound and animation. The Fear roll and text formatting
// both run before the combat window receives the line.
static std::string fear;

struct BattleView {
    void message(const char* line, bool keep, bool)
    {
        if (keep)
            fear = line;
    }
    void animation(int, army*, int, bool) {}
};

static SAMPLE2 silence(const char*) { return NULL_SAMPLE2; }

static void battleLines()
{
    TestBattle context;
    combatManager& battle = *context.battle;
    const std::string lucky = battle.ArmyGroups[0]->get_luck_description(
        eCreatureHalfling, 1, NULL, NULL, NULL, NULL, MAGIC_TERRAIN_INVALID);
    check(lucky == "\nHalflings are always lucky", "Halflings have their own line in the luck description");

    // Tables contains the unmodified Complete text for other groups. Read
    // WoG's general text from the mounted PAC, as in a full installation.
    ResourceManager::SetPath(".\\");
    TTextResource* words = ResourceManager::GetText("genrltxt.txt");
    ResourceManager::SetPath(tableFolder());
    const bool loaded = words && words->GetNumberOfStrings() > GENERAL_TEXT_COMBAT_FEAR_FORMAT;
    check(loaded && !strcmp((*words)[GENERAL_TEXT_COMBAT_FEAR_FORMAT], "%s causes the %s to freeze in panic."),
          "load the WoG Fear format from hmm35wog.pac");
    if (loaded) {
        const TTextResource* previous = GameText;
        GameText = words;
        army& target = battle.Armies[0][0];
        target.Init(eCreaturePikeman, 12, NULL, COMBAT_ATTACKER, 0, 87, 0);
        battle.Armies[1][0].Init(eCreatureAzureDragon, 1, NULL, COMBAT_DEFENDER, 0, 97, 0);
        void (combatManager::*effect)(int, army*, int, bool) = &combatManager::SpellEffect;
        replaceMember(&TCombatWindow::combat_message, &BattleView::message);
        replaceMember(effect, &BattleView::animation);
        Headless::replace(LoadPlaySample, silence);
        BattleView view;
        battle.mainWindow = reinterpret_cast<TCombatWindow*>(&view);
        gConfig.QuickCombat = 0;
        GameSrand(19); // The next ERA roll is 25530, divisible by ten.
        check(battle.check_fear(&target) && fear == "Fear causes the Pikemen to freeze in panic.",
              "Fear names the victims without naming the Azure Dragon");
        battle.mainWindow = NULL;
        GameText = previous;
    }
    ResourceManager::Dispose(words);
}

} // namespace ReleaseTextChecks

static void checkFindText()
{
    const bool installed = modFile("WoG", "hmm35wog.pac");
    ReleaseTextChecks::pictures(installed);
    printf("find_text archive hmm35wog.pac=%d\n", int(installed));
    if (installed) {
        ReleaseTextChecks::stones();
        ReleaseTextChecks::battleLines();
    }
}
