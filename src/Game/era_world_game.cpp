#include "era_world_impl.h"
#include "era_none.h"
#include "era_roamers.h"
#include "textresource.h"
#include "kb.h"
#include "modpicture.h"
#include "text.h"
#include "cmbtmgr.h"
#include "era_career.h"
#include "era_language.h"
#include "era_window.h"
#include "expansion.h"
#include "resourcemanager.h"
#include "adventureobjecttype.h"
#include "creaturetype.h"
#include "era_calendar.h"
#include "era_sale.h"
#include "era_balance.h"
#include "era_cells.h"
#include "era_hooks.h"
#include "era_sites.h"
#include "era_trainer.h"
#include "era_skills.h"
#include "era_changes.h"
#include "era_factions.h"
#include "era_options.h"
#include "era_battle.h"
#include "era_enhancement.h"
#include "text.h"
#include "era_store.h"
#include "era_troops.h"
#include "expansion.h"
#include "resourcemanager.h"
#include "bridge.h"
#include "state.h"

#include <limits.h>
#include <map>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

extern const char* cRandomTavernText[RANDOM_TAVERN_RUMOUR_COUNT];

namespace Era {
namespace World {

// ------------------------------------------------------------------ Game

int gameDay(Call& c) { return number(c, gpGame->get_current_turn()); }
int gameWeekday(Call& c) { return number(c, gpGame->day); }
int gameWeek(Call& c) { return number(c, gpGame->week); }
int gameMonth(Call& c) { return number(c, gpGame->month); }
int gameHasPicture(Call& c)
{
    return number(c, c.text && *c.text && strlen(c.text) < 24 &&
                         (bitmapAvailable(c.text) || ResourceManager::HasModPicture(c.text)));
}
int gameSeed(Call& c) { return number(c, scriptSeed()); }
int gameDifficulty(Call& c) { return number(c, gpGame->sSetup.difficulty); }
int gameRankName(Call& c)
{
    return c.args[0] >= eMasteryBasic && c.args[0] <= CatalogMasteryGrandmaster
        ? words(c, rankName(c.args[0])) : fault(c, "a rank is 1 to 5");
}
int gameFastBuilding(Call& c) { return number(c, trainingOption(Builder)); }
int gameMagicWeek(Call& c) { return number(c, read(CurrentMagicWeek, 0)); }

int gameMagicWeekSet(Call& c)
{
    if (c.args[0] < 0 || c.args[0] > CatalogMagicWeekStrength)
        return fault(c, "a week of magic is 0 to 46");
    store(CurrentMagicWeek, 0, c.args[0]);
    return Done;
}

int gameCurrent(Call& c) { return number(c, owner(giCurPlayer)); }
int gameNetwork(Call& c) { return number(c, network()); }
int gameCampaign(Call& c) { return number(c, gbInCampaign != 0); }
int gameSize(Call& c) { return number(c, MAP_WIDTH); }
int gameLayers(Call& c) { return number(c, gpGame->GetNumMapLevels()); }
int gameSave(Call& c)
{
    if (gpCombatManager && gpCombatManager->status == baseManager::STATUS_ACTIVE)
        return refuse(c, "the game cannot be saved in a battle");
    return watching() && saveGame(c.text) ? Done : refuse(c, "the game was not saved");
}

// A name for the profile must stay one key of its file.
static bool keptName(const char* name)
{
    enum { Longest = 64 };
    const unsigned size = strlen(name);
    return size && size <= Longest &&
        strspn(name, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._") == size;
}

int gameKept(Call& c)
{
    return keptName(c.text) ? number(c, enhancementSetting(c.text, c.args[1])) : fault(c, "unknown kind of name");
}

int gameKeep(Call& c)
{
    if (!keptName(c.text))
        return fault(c, "unknown kind of name");
    return keepEnhancementSetting(c.text, c.args[1]) ? Done : refuse(c, "the profile cannot be written");
}

int gameRules(Call& c) { return number(c, 0); }
int gameCampaignNumber(Call& c) { return number(c, currentCampaignId()); }
int gameChapter(Call& c) { return number(c, gbInCampaign ? gpGame->sCampaign.get_scenario_id() + 1 : 0); }

int gameCampaignFile(Call& c)
{
    if (!gbInCampaign)
        return words(c, "");
    const char* leaf = gpGame->sCampaign.CampaignFilename.c_str();
    for (const char* p = leaf; *p; ++p)
        if (*p == '\\' || *p == '/')
            leaf = p + 1;
    return words(c, leaf);
}

int gamePlayer(Call& c) { return number(c, owner(c.args[0])); }
int gameHero(Call& c) { return number(c, findHero(c.args[0]) ? c.args[0] : eHeroNone); }
int gameTown(Call& c) { return number(c, findTown(c.args[0]) ? c.args[0] : CatalogIdNone); }

int gameObject(Call& c)
{
    const int id = squareOf(c.args[0], c.args[1], c.args[2]);
    const NewmapCell* cell = findObject(id);
    return number(c, cell && cell->type != NOTHING ? id : CatalogIdNone);
}

// -1 keeps the team of a color.
static bool teamsOf(const Call& c, int* teams)
{
    if (c.listc != kNumPlayers)
        return false;
    for (int i = 0; i < kNumPlayers; ++i) {
        if (c.list[i] < CatalogTeamNone || c.list[i] >= kNumPlayers)
            return false;
        teams[i] = c.list[i] < 0 ? gpGame->sMapHeader.teamInfo[i] : c.list[i];
    }
    return true;
}

int gameCanAlly(Call& c)
{
    int teams[kNumPlayers];
    return teamsOf(c, teams) ? number(c, playableTeams(teams)) : fault(c, "eight teams of -1 to 7");
}

int gameSetTeams(Call& c)
{
    int teams[kNumPlayers];
    if (!teamsOf(c, teams))
        return fault(c, "eight teams of -1 to 7");
    if (!playableTeams(teams))
        return refuse(c, "the map cannot be won with these teams");
    setTeams(teams);
    return Done;
}

int gameBandAhead(Call& c) { return number(c, WanderingLeader::ahead() != NULL); }

int gameLead(Call& c)
{
    const hero* who = findHero(c.args[0]);
    if (!who || c.args[1] < 1 || c.args[1] > 88 || c.args[2] < 0 || c.args[2] > 99)
        return fault(c, "expected a hero, a level of 1 to 88 and a boost of 0 to 99");
    WanderingLeader* fight = WanderingLeader::ahead();
    return fight && fight->propose(*who, c.args[1], c.args[2], c.list, c.listc) ? Done :
        refuse(c, "no band is ahead, it has a leader, or the hero is not free");
}

int gameSetSale(Call& c)
{
    if (c.args[0] < 1 || c.args[0] > 100)
        return fault(c, "a sale divides by 1 to 100");
    setSale(c.args[0]);
    return Done;
}

int gameBands(Call& c)
{
    for (int band = 0; band < Wanderers; ++band) {
        type_point at;
        if (roamerAt(band, at))
            append(c, squareOf(at.x, at.y, at.z));
    }
    return Done;
}

int gameRoamers(Call& c) { return number(c, roamers()); }

int gameResourceName(Call& c)
{
    if (unsigned(c.args[0]) > NUM_RESOURCES)
        return fault(c, "unknown resource");
    return words(c, c.args[0] == NUM_RESOURCES ? "Mithril" : gResourceNames[c.args[0]]);
}

int gameVacancy(Call& c) { return handle(c, vacantColor()); }
int gameMaxHeroes(Call& c) { return number(c, maxHeroes()); }

int gamePlayers(Call& c)
{
    for (int i = 0; i < kNumPlayers; ++i)
        if (!gpGame->playerDead[i])
            append(c, i);
    return Done;
}

int gameTowns(Call& c)
{
    for (int i = 0; i < int(gpGame->townPool.size()); ++i)
        append(c, i);
    return Done;
}

int gameHeroes(Call& c)
{
    for (int i = 0; i < kNumHeroes; ++i)
        if (gpGame->heroPool[i].id == i)
            append(c, i);
    return Done;
}

int gameObjects(Call& c)
{
    if (c.args[0] <= NOTHING || c.args[0] >= ADVENTURE_OBJECT_TRAIT_COUNT)
        return fault(c, "unknown kind of map object");
    type_point at(-1, 0, 0);
    while (nextObject(c.args[0], AnySubtype, at))
        append(c, squareOf(at.x, at.y, at.z));
    return Done;
}

int gameCreature(Call& c)
{
    return handle(c, findCreature(c.args[0]) && !warMachine(c.args[0]) ? c.args[0] : eCreatureNone);
}
int gameMachine(Call& c) { return handle(c, warMachine(c.args[0]) ? c.args[0] : eCreatureNone); }
int gameSkill(Call& c) { return handle(c, findSkill(c.args[0]) ? c.args[0] : eSecSkillNone); }
int gameSpell(Call& c) { return handle(c, heroSpell(c.args[0]) ? c.args[0] : eSpellNone); }
int gameCreatureSpell(Call& c)
{
    return handle(c, c.args[0] >= kNumSpells && c.args[0] < kNumSpellsAndCreatureEffects ? c.args[0] : eSpellNone);
}

int gameGenerated(Call& c) { return number(c, generatedMap()); }

// A shore with a second reachable water tile is enough for sailing.
// Check every map level and ignore isolated decorative ponds. Using
// terrain here keeps the answer stable as boats and heroes move.
static bool sailingRoute(int x, int y, int z)
{
    if (gpGame->worldMap.cell(x, y, z)->GroundSet != eTerrainWater)
        return false;
    bool shore = false, channel = false;
    for (int row = max(0, y - 1); row <= min(MAP_HEIGHT - 1, y + 1); ++row)
        for (int col = max(0, x - 1); col <= min(MAP_WIDTH - 1, x + 1); ++col) {
            if (row == y && col == x)
                continue;
            const TTerrainType terrain = gpGame->worldMap.cell(col, row, z)->GroundSet;
            if (terrain == eTerrainWater)
                channel = true;
            else if (terrain != eTerrainRock)
                shore = true;
        }
    return shore && channel;
}

int gameSailable(Call& c)
{
    for (int z = 0; z < gpGame->GetNumMapLevels(); ++z)
        for (int y = 0; y < MAP_HEIGHT; ++y)
            for (int x = 0; x < MAP_WIDTH; ++x)
                if (sailingRoute(x, y, z))
                    return number(c, true);
    return number(c, false);
}

int gameVictory(Call& c) { return number(c, gpGame->sMapHeader.m_victoryCondition.Type); }
int gameSquare(Call& c) { return handle(c, squareOf(c.args[0], c.args[1], c.args[2])); }
int gameArtifact(Call& c) { return handle(c, findArtifact(c.args[0]) ? c.args[0] : eArtifactNone); }

int gameDrawArtifact(Call& c)
{
    if (c.args[0] < CatalogQualityTreasure || c.args[0] > CatalogQualityRelic)
        return fault(c, "a quality is 1 treasure to 4 relic");
    const int id = randomArtifact(1 << c.args[0]);
    return id >= 0 ? number(c, id) : refuse(c, "the map bans them all");
}

int gameGossip(Call& c)
{
    return words(c, cRandomTavernText[Random(0, RANDOM_TAVERN_RUMOUR_COUNT - 1)]);
}

int gameFactionName(Call& c)
{
    if (unsigned(c.args[0]) >= kNumTownTypes)
        return fault(c, "a faction is 0 Castle to 8 Conflux");
    return words(c, gTownTypeNames[c.args[0] + 1]);
}

int gameSetBiography(Call& c)
{
    if (unsigned(c.args[0]) >= kNumHeroes || !c.text)
        return fault(c, "a hero is 0 to 155");
    if (!beingConfigured())
        return refuse(c, "the heroes are ready");
    changeBiography(c.args[0], c.text);
    return Done;
}

int gamePrimaryName(Call& c)
{
    if (unsigned(c.args[0]) >= kNumPrimarySkills)
        return fault(c, "unknown primary skill");
    return words(c, gStatNames[c.args[0]]);
}

int gameRoll(Call& c)
{
    const int low = c.args[0], high = c.args[1];
    if (c.preview)
        return fault(c, "a hint or an estimate cannot draw from the random stream");
    if (high < low || __int64(high) - low >= INT_MAX)
        return fault(c, "invalid random range");
    return number(c, high == low ? low : Random(low, high));
}

int wareOf(const TArtifact* wares, Call& c)
{
    return unsigned(c.args[0]) < MARKET_ARTIFACT_COUNT ? number(c, wares[c.args[0]])
        : fault(c, "a merchant has slots 0 to 6");
}

int setWareOf(TArtifact* wares, Call& c)
{
    if (unsigned(c.args[0]) >= MARKET_ARTIFACT_COUNT)
        return fault(c, "a merchant has slots 0 to 6");
    if (c.args[1] != eArtifactNone && !findArtifact(c.args[1]))
        return fault(c, "unknown artifact");
    wares[c.args[0]] = TArtifact(c.args[1]);
    return Done;
}

int gameWare(Call& c) { return wareOf(gpGame->marketArtifacts, c); }
int gameSetWare(Call& c) { return setWareOf(gpGame->marketArtifacts, c); }

// "%s uses %s" becomes a text with the values of the rule. A value never
// reaches a format function.
int gamePhrase(Call& c)
{
    if (unsigned(c.args[0]) >= unsigned(GameText->GetNumberOfStrings()))
        return fault(c, "unknown row of the general texts");
    std::vector<std::string> values;
    splitRows(c.text, values);
    const char* from = (*GameText)[c.args[0]];
    std::string line;
    unsigned used = 0;
    for (; *from; ++from) {
        if (*from != '%' || *++from == '%') {
            line += *from;
            continue;
        }
        from += strspn(from, "+-# 0123456789.lh");
        if (*from != 's' && *from != 'd' && *from != 'i' && *from != 'u')
            return fault(c, "this row of the general texts takes no values");
        if (used == values.size())
            return fault(c, "this row of the general texts needs more values");
        line += values[used++];
    }
    return words(c, line.c_str());
}

// The classes of a class system have tables of their own, the extension its
// archive, and every mod may bring one that lies open. A table that was read
// once stays for as long as the program runs.
static const TSpreadsheetResource* sheet(const char* name)
{
    typedef std::map<std::string, const TSpreadsheetResource*> Sheets;
    static Sheets s_sheets;
    const std::string key = (classMedia() ? "/" : "") + std::string(name);
    const Sheets::const_iterator found = s_sheets.find(key);
    if (found != s_sheets.end())
        return found->second;
    TSpreadsheetResource* rows = classMedia() ? ResourceManager::ClassTable(name) : NULL;
    if (!rows)
        rows = ResourceManager::ExpansionSheet(name);
    if (!rows && ResourceManager::HasSheet(name))
        rows = ResourceManager::GetSpreadsheet(name);
    return s_sheets[key] = rows;
}

// The tables of the mods write a percent sign both plain and doubled.
static std::string filled(const std::string& from, const std::vector<std::string>& values)
{
    std::string line;
    unsigned used = 0;
    for (unsigned i = 0; i < from.size(); ++i) {
        const char next = from[i] == '%' && i + 1 < from.size() ? from[i + 1] : 0;
        const bool value = next && strchr("sdiu", next) && used < values.size();
        if (value)
            line += values[used++];
        else
            line += from[i];
        if (value || next == '%')
            ++i;
    }
    return line;
}

int gameCell(Call& c)
{
    const int length = strlen(c.text);
    if (length < 5 || length > 15 || stricmp(c.text + length - 4, ".txt") || strpbrk(c.text, "\\/:*?\"<>|"))
        return fault(c, "a table is the name of a .txt file without a folder");
    const TSpreadsheetResource* rows = sheet(c.text);
    const int row = c.args[1], column = c.args[2];
    if (!rows || unsigned(row) >= unsigned(rows->GetNumberOfRows()) ||
        unsigned(column) >= unsigned(rows->GetNumberOfColumns(row)))
        return refuse(c, "there is no such cell");
    const char* text = rows->GetSpreadsheet(row, column);
    std::vector<std::string> values;
    if (c.more && *c.more)
        splitRows(c.more, values);
    const std::string shown = colorTags(text ? text : "");
    return words(c, values.empty() ? shown.c_str() : filled(shown, values).c_str());
}

int gameWording(Call& c)
{
    static const char dialogs[] = "dialogs.";
    if (!strncmp(c.text, dialogs, sizeof(dialogs) - 1)) {
        const char* text = dialogText(atoi(c.text + sizeof(dialogs) - 1), NULL);
        return text ? words(c, text) : refuse(c, "no file has this text");
    }
    return hasModText(c.text) ? words(c, modText(c.text)) : refuse(c, "no file has this text");
}

int gameCrowd(Call& c)
{
    return c.args[0] > 0 ? words(c, armyGroup::GetArmySizeName(c.args[0], ARMY_SIZE_MONSTER)) : fault(c, "nobody is there");
}

int gameNote(Call& c)
{
    char line[1024];
    sprintf(line, "%.200s: %.800s", c.feature, c.text);
    report(line);
    return number(c, true);
}

int gameStored(Call& c)
{
    if (c.args[1] == Store::ScopeTroop && Store::validName(c.text) && findTroop(c.args[2]))
        return number(c, Troops::keeps(c.args[2]) ? Troops::get(c.args[2], c.text) : 0);
    if (!Store::validName(c.text) || !Store::validOwner(c.args[1], c.args[2]))
        return fault(c, "unknown saved field or owner");
    return number(c, Store::get(c.text, c.args[1], c.args[2]));
}

int gameStore(Call& c)
{
    if (!Store::validName(c.text) || !Store::validOwner(c.args[1], c.args[2]))
        return fault(c, "unknown saved field or owner");
    const bool kept = c.args[1] == Store::ScopeTroop ? Troops::set(c.args[2], c.text, c.args[3])
                                                     : Store::set(c.text, c.args[1], c.args[2], c.args[3]);
    return kept ? Done : refuse(c, "the saved game is full");
}

int gameShare(Call& c)
{
    const Store::Share how = {c.args[1], c.args[2], c.args[3]};
    if (!Store::validName(c.text) || !strncmp(c.text, "troops.", 7) || unsigned(how.way) >= Store::SharingCount ||
        how.limit < 0 || unsigned(how.upgrade) > 1000)
        return fault(c, "a number of troops has a name of its own, a way to share it, a limit and a percentage");
    return Store::share(c.text, how) ? Done : refuse(c, "the field is shared in another way");
}

// ---------------------------------------------------------------- Player

int playerColor(playerData& self, Call& c) { return number(c, colorOf(self)); }
int playerName(playerData& self, Call& c) { return words(c, gpGame->GetPlayerName(colorOf(self))); }
int playerColorName(playerData& self, Call& c) { return words(c, gColors[colorOf(self)]); }

int playerEnter(playerData& self, Call& c)
{
    if (c.args[0] < CatalogDeadlineUsual || c.args[0] > 127)
        return fault(c, "a player lasts -1 to 127 days without a town");
    if (c.args[1] >= 0 && gpGame->playerDead[c.args[1]])
        return refuse(c, "the ally is out of the game");
    return enterPlayer(colorOf(self), c.args[0], c.args[1]) ? Done : refuse(c, "the color or a team is not free");
}

int playerBanner(playerData& self, Call& c) { return words(c, gOwnedByColor[colorOf(self)]); }
int playerDeadline(playerData& self, Call& c) { return number(c, self.iDeathCountDown); }

int playerDeadlineSet(playerData& self, Call& c)
{
    if (c.args[0] < CatalogDeadlineUsual || c.args[0] > SCHAR_MAX)
        return fault(c, "a player lasts -1 to 127 days without a town");
    self.iDeathCountDown = (signed char)c.args[0];
    return Done;
}

int playerVacant(playerData& self, Call& c) { return number(c, vacant(colorOf(self))); }

int playerHuman(playerData& self, Call& c) { return number(c, gpGame->IsHuman(colorOf(self))); }

bool present(const playerData& self)
{
    return !gbInNewGameSetup && gpGame->IsLocalHuman(colorOf(self));
}

int playerPresent(playerData& self, Call& c) { return number(c, present(self)); }
int playerAlive(playerData& self, Call& c) { return number(c, !gpGame->playerDead[colorOf(self)]); }
int playerTeam(playerData& self, Call& c) { return number(c, gpGame->sMapHeader.teamInfo[colorOf(self)]); }

int playerTowns(playerData& self, Call& c)
{
    const int color = colorOf(self);
    for (int i = 0; i < self.numTowns; ++i) {
        const town* site = findTown(self.towns[i]);
        if (site && site->playerOwner == color)
            append(c, site->id);
    }
    return Done;
}

int playerSelected(playerData& self, Call& c) { return handle(c, findHero(self.currHero) ? int(self.currHero) : eHeroNone); }

int playerHeroes(playerData& self, Call& c)
{
    const int color = colorOf(self);
    for (int i = 0; i < self.numHeroes; ++i) {
        const hero* who = findHero(self.heroes[i]);
        if (who && who->playerOwner == color)
            append(c, who->id);
    }
    return Done;
}

int playerAllHeroes(playerData& self, Call& c)
{
    const int color = colorOf(self);
    for (int id = 0; id < kNumHeroes; ++id)
        if (gpGame->heroPool[id].playerOwner == color)
            append(c, id);
    return Done;
}

int playerTavern(playerData& self, Call& c)
{
    for (int i = 0; i < playerData::TAVERN_RECRUIT_COUNT; ++i)
        if (findHero(self.recruits[i]))
            append(c, self.recruits[i]);
    return Done;
}

int playerWorth(playerData& self, Call& c)
{
    if (unsigned(c.args[0]) >= NUM_RESOURCES)
        return fault(c, "unknown resource");
    return number(c, inTenThousands(self.ai.resource_value[c.args[0]]));
}

int playerResource(playerData& self, Call& c)
{
    Wallet wallet;
    if (unsigned(c.args[0]) > NUM_RESOURCES)
        return fault(c, "unknown resource");
    if (!snapshotWallet(wallet, colorOf(self)))
        return number(c, 0);
    return number(c, wallet.resources[c.args[0]]);
}

int playerIncome(playerData& self, Call& c)
{
    if (unsigned(c.args[0]) > NUM_RESOURCES)
        return fault(c, "unknown resource");
    int amounts[NUM_RESOURCES + 1];
    dailyIncome(colorOf(self), amounts);
    return number(c, amounts[c.args[0]]);
}

int playerAllied(playerData& self, Call& c)
{
    return number(c, findPlayer(c.args[0]) && gpGame->OnSameTeam(colorOf(self), c.args[0]));
}

int playerSees(playerData& self, Call& c)
{
    if (!findSquare(c.args[0]))
        return fault(c, "expected a square of the map");
    const type_point at = squarePoint(c.args[0]);
    return number(c, (::GetMapExtra(at.x, at.y, at.z) & (1 << colorOf(self))) != 0);
}

// A radius that no map exceeds, from one corner to the other.
static int wholeMap(int radius) { return min(radius, MAP_WIDTH + MAP_HEIGHT); }

int playerShroud(playerData& self, Call& c)
{
    const type_point at = squarePoint(c.args[0]);
    if (!findSquare(c.args[0]) || c.args[1] < 0)
        return fault(c, "a shroud needs a square of this map and a radius");
    gpGame->ResetVisibility(at.x, at.y, at.z, colorOf(self), wholeMap(c.args[1]));
    gpGame->ResetAllPlayerVisibility();
    return Done;
}

int playerPassage(playerData& self, Call& c)
{
    if (unsigned(c.args[0]) >= KEY_COLOR_COUNT)
        return fault(c, "unknown color of a border guard");
    return number(c, gpGame->GuardFlags[c.args[0]] >> colorOf(self) & 1);
}

static int adjust(playerData& self, Call& c, int resource, int change)
{
    Wallet wallet;
    ResourceDelta delta = {{0}};
    if (unsigned(resource) > NUM_RESOURCES)
        return fault(c, "unknown resource");
    if (!snapshotWallet(wallet, colorOf(self)))
        return refuse(c, "the player has left the game");
    delta.change[resource] = change;
    if (!canAdjust(wallet, delta) || !fitsState(walletRows(wallet, delta)))
        return refuse(c, change < 0 ? "the player has less" : "the stock would pass the limit");
    applyChange(wallet, delta);
    return Done;
}

int playerGive(playerData& self, Call& c)
{
    if (c.args[1] < 0)
        return fault(c, "give a positive amount, or use take");
    return adjust(self, c, c.args[0], c.args[1]);
}

int playerTake(playerData& self, Call& c)
{
    if (c.args[1] < 0)
        return fault(c, "take a positive amount, or use give");
    return adjust(self, c, c.args[0], -c.args[1]);
}

int playerReveal(playerData& self, Call& c)
{
    if (!findSquare(c.args[0]) || c.args[1] < 0)
        return fault(c, "a view needs a square of this map and a radius");
    const type_point at = squarePoint(c.args[0]);
    gpGame->SetVisibility(at.x, at.y, at.z, colorOf(self), wholeMap(c.args[1]), false);
    return Done;
}

}
}
