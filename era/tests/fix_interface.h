// Native UI corrections. Included after the headless game fixtures.
void CheckCombatCheatCode(std::string& chatString);

static void checkFixInterfaceCodes()
{
    TestBattle combat;
    combat.battle->currControl = COMBAT_ATTACKER;
    hero* caster = gpGame->GetHero(eHeroGem);
    combat.battle->Heroes[0] = caster;
    caster->mana = 11;
    gpGame->bIsCheater = 0;
    const std::string choice = Era::presentChoice();
    check(Era::cheatsDisabled() && !Era::cheatCodes(), "option 903 blocks single-player codes");
    std::string line = "spells";
    check(!Era::chat(line, true) && line == "nwcthereisnospoon", "the script can translate a blocked code");
    CheckCombatCheatCode(line);
    check(caster->mana == 11 && !gpGame->bIsCheater && line == "nwcthereisnospoon",
          "option 903 prevents a combat code from changing the hero");
    line = "ordinary chat";
    CheckCombatCheatCode(line);
    check(line == "ordinary chat" && !gpGame->bIsCheater, "the code ban leaves ordinary chat alone");
    check(Era::beginScenario(true, "wog_options\n") && Era::cheatCodes(), "native codes are available by default");
    line = "nwcthereisnospoon";
    CheckCombatCheatCode(line);
    check(caster->mana == CHEAT_SPELL_POINTS && gpGame->bIsCheater && line != "nwcthereisnospoon",
          "a permitted combat code grants spells and marks the game");
    check(Era::beginScenario(true, choice), "restore the save's cheat code option");
    caster->mana = 17;
    line = "nwcthereisnospoon";
    CheckCombatCheatCode(line);
    check(caster->mana == 17 && !Era::cheatCodes(), "the ban also applies after loading the saved rules");
}

static void checkFixInterfaceSettings()
{
    const char* research = "gem_spellResearch";
    const char* hints = "gem_adventureMapObjectHints";
    const char* directory = Era::profileDirectory();
    const std::string file = std::string(directory ? directory : "") + "\\game_enhancement_mod.ini";
    if (!directory || GetFileAttributesA(file.c_str()) != DWORD(-1)) {
        check(false, "Start the GEM settings test in an empty temporary profile");
        return;
    }
    gpGame->townPool.resize(1);
    town& city = gpGame->townPool[0];
    city.id = 0;
    city.townType = eTownCastle;
    Era::store(Era::ResearchLocks, 0, 1 << 30);
    Era::store(Era::ResearchQueue, 0, 1);
    Era::store(Era::ResearchQueue, 1, 7);
    // A reference save after unchecking research can still own a guild queue.
    Era::store(Era::EnhancementOptions, 0, 1 + 509);
    {
        TGzFile file("gem-settings-test.gz", "wb6");
        check(Era::saveState(&file), "Save an initialized guild with stale GEM preferences");
    }
    Era::clearMapState();
    check(Era::keepEnhancementSetting(research, 0) && Era::keepEnhancementSetting(hints, 0),
          "Choose new map and display preferences outside the game");
    {
        TGzFile file("gem-settings-test.gz", "rb");
        check(Era::loadState(&file), "Restore the initialized guild");
    }
    DeleteFileA("gem-settings-test.gz");
    Era::recallEnhancements(true);
    check((Era::enhancements() & 258) == 2 && Era::researchEnabled(city) &&
          Era::read(Era::ResearchQueue, 1) == 7, "A loaded guild keeps its queue and takes the new hint setting");
    Era::clearMapState();
    Era::recallEnhancements();
    check(!(Era::enhancements() & 258), "A new game uses both updated GEM defaults");
    check(Era::keepEnhancementSetting(research, 1) && Era::keepEnhancementSetting(hints, 1),
          "Re-enable both preferences");
    Era::recallEnhancements(true);
    check((Era::enhancements() & 258) == 256 && !Era::researchEnabled(city),
          "Turning research on cannot initialize a saved guild");
    check(DeleteFileA(file.c_str()) != 0, "Remove the test profile's GEM preferences");
    gpGame->townPool.resize(0);
}

static void checkFixInterfaceBerserk()
{
    TestBattle combat;
    combatManager& battle = *combat.battle;
    battle.currControl = COMBAT_ATTACKER;
    battle.IsLocalHuman[0] = false;
    hero* caster = gpGame->GetHero(eHeroGem);
    caster->initialize(eHeroGem);
    caster->AddSpell(eSpellBerserk);
    Era::setSkill(caster, eSecSkillSchoolOfFireMagic, eMasteryExpert);
    battle.Heroes[0] = caster;
    army& target = battle.Armies[1][0];
    target.Init(eCreaturePikeman, 10, NULL, COMBAT_DEFENDER, 0, 97, 0);
    battle.cell[97].armyGroup = 1;
    battle.cell[97].armyIndex = 0;
    armyGroup* enemy = battle.ArmyGroups[1];
    const int base = caster->GetManaCost(eSpellBerserk, enemy, battle.m_magicTerrain);
    enemy->Add(eCreaturePegasus, 1, 0);
    const int price = caster->GetManaCost(eSpellBerserk, enemy, battle.m_magicTerrain);
    check(price == base + 2, "the opposing Pegasus increases the cost of Berserk");
    const int seed = lastSeed();
    SRand(2306);
    int seen = 0;
    bool correct = true;
    for (int i = 0; i < 32; ++i) {
        caster->mana = short(price - 1);
        correct = correct && Era::tacticalChoice(battle, eSpellSpontaneousCombustion, 97) ==
            eSpellSpontaneousCombustion && caster->mana == price - 1;
        caster->mana = short(price + i % 2);
        SpellID selected = SpellID(Era::tacticalChoice(battle, eSpellSpontaneousCombustion, 97));
        correct = correct && caster->mana == price + i % 2;
        if (selected == eSpellBerserk) {
            seen |= 1 << (i % 2);
            caster->UseSpell(caster->GetManaCost(selected, enemy, battle.m_magicTerrain));
            correct = correct && caster->mana == i % 2;
        } else if (selected == eSpellSpontaneousCombustion)
            seen |= 4;
    }
    SRand(seed);
    check(correct && seen == 7, "the tactical choice leaves the full mana debit to the selected spell");
}

namespace FixExploration {
static int visited;
static bool factory(const NewmapCell* tile)
{
    if (tile->type != WAR_MACHINE_FACTORY)
        return false;
    visited |= 1;
    return true;
}
static bool dwelling(NewmapCell* tile, const type_point&, hero*, int, int, int)
{
    if (tile->type != CREATURE_GENERATOR_1)
        return false;
    visited |= 2;
    return true;
}
static bool mysticism(hero*, int)
{
    visited |= 4;
    return true;
}
static bool mineStock(int)
{
    visited |= 8;
    return true;
}
static void bargain(const hero*, NewmapCell*) { visited |= 16; }
static void __fastcall sizeQuickView(const char*, int* width, int* height)
{
    *width = *height = 100;
}
}

static void checkFixInterfaceExploration()
{
    using namespace FixExploration;
    Headless::replace(Era::factoryStock, factory);
    Headless::replace(Era::dwellingHint, dwelling);
    Headless::replace(Era::inspectEnemy, mysticism);
    Headless::replace(Era::mineHint, mineStock);
    Headless::replace(Era::bargainMonster, bargain);
    Headless::replace(get_quickview_size, sizeQuickView);
    std::string rows;
    for (int line = 0; line < GENERAL_TEXT_QUICK_INFO_SHROUDED; ++line)
        rows += "-\r\n";
    rows += "Unexplored\r\n";
    TTextResource words("GENRLTXT.TXT", rows.size(), rows.c_str());
    const TTextResource* saved = GameText;
    GameText = &words;
    playerData* current = gpCurPlayer;
    const int local = giThisGamePos;
    giThisGamePos = 0;
    gpCurPlayer = gpGame->GetLocalPlayer();
    const THeroID selected = gpCurPlayer->currHero;
    gpCurPlayer->currHero = eHeroGem;
    advManager view;
    advManager* previous = gpAdvManager;
    gpAdvManager = &view;
    view.map = &gpGame->worldMap;
    view.map_origin = type_point(0, 0, 0);
    view.last_map_hover = type_point(2, 1, 0);
    NewmapCell& tile = *view.GetCell(view.last_map_hover);
    unsigned short& bits = *GetMapExtraPtr(2, 1, 0);
    tile.is_trigger = 1;
    tile.extraInfo = 0;
    type_point trigger;
    NewmapCell* eventCell = NULL;
    message right;
    memset(&right, 0, sizeof(right));
    right.qualifier = MESSAGE_MODIFIER_RIGHT;
    const TAdventureObjectType types[] = { WAR_MACHINE_FACTORY, CREATURE_GENERATOR_1, HERO, MINE, MONSTER };
    visited = 0;
    Headless::said.clear();
    int i;
    for (i = 0; i < 5; ++i) {
        tile.type = types[i];
        bits = 1 << 1; // only the other seat has explored the tile
        view.ProcessMapSelect(right, trigger, eventCell);
        check(!visited && Headless::said.size() == unsigned(i + 1) && Headless::said.back() == "Unexplored",
              "a hidden site reveals only the ordinary shroud popup to the local player");
    }
    for (i = 0; i < 4; ++i) {
        tile.type = types[i];
        bits |= 1;
        view.ProcessMapSelect(right, trigger, eventCell);
        check(visited == (2 << i) - 1, "an explored site keeps its specific right-click information");
    }
    gpCurPlayer->currHero = selected;
    giThisGamePos = local;
    gpCurPlayer = current;
    gpAdvManager = previous;
    GameText = saved;
}

#include "era_picker.h"

struct InterfaceRims : Era::FrameWindow {
    static bool colors(int shadow, int outline, int mark)
    {
        return dark() == shadow && dull() == outline && yellow() == mark;
    }
};

#include "textscroller.h"
#include "era_help_objects.h"

static void checkArticleLayout()
{
    // Even an initially hidden slider reads its art during construction.
    if (!ResourceManager::Open(false, true, NULL) ||
        !ResourceManager::PointToSpriteResource("OvButn2.def") ||
        !ResourceManager::PointToBitmapResource("sliderV.pcx")) {
        check(false, "stage Help slider sprites and bitmaps with era/tests/traits.py");
        return;
    }
    ResourceManager::SetPixelFormat(0xf800, 0x07e0, 0x001f);
    font* medium = ResourceManager::GetFont("medfont.fnt");
    check(medium != NULL, "load Help article type");
    if (!medium)
        return;
    const char* heading = "With a single click";
    int width = 4;
    for (const char* ch = heading; *ch; ++ch)
        width += medium->GetCharacterWidth(*ch);
    const int height = 4 * medium->fs.height;
    ResourceManager::Dispose(medium);

    const std::string fits = std::string(heading) + "\n2\n3\n4";
    type_text_scroller* text = Era::articleText(fits.c_str(), 8, 8, width, height);
    check(text->m_textSlider->get_maximum() == 0 && text->m_lineWidgets.size() == 4 &&
          text->m_lineWidgets[0]->Text.find("click") != std::string::npos &&
          text->m_lineWidgets[0]->width == width,
          "all four Help lines fit at full width, including the end of click");
    text->setArticle((fits + "\n5").c_str());
    check(text->m_textSlider->get_maximum() == 2 &&
          text->m_lineWidgets[0]->width == width - SLIDER_FRAME_SIZE &&
          text->m_lineWidgets[1]->Text.find("click") != std::string::npos,
          "one extra line adds the slider and moves click below the first row");
    text->setArticle(heading);
    check(!text->m_textSlider->get_maximum() && text->m_lineWidgets[0]->width == width &&
          text->m_lineWidgets[0]->Text.find("click") != std::string::npos,
          "a shorter article clears the slider and recovers its width");
    delete text;
}

static void checkFixInterfaceDisplay()
{
    checkArticleLayout();
    unsigned short colors[PALETTE_COLOR_COUNT] = {0};
    colors[32] = 0x1841;
    colors[63] = 0xA553;
    colors[45] = 0xF623;
    TPalette16 palette(colors);
    TPalette16* saved = gGamePalette;
    gGamePalette = &palette;
    check(InterfaceRims::colors(0x1841, 0xA553, 0xF623), "window outlines take full palette colors");
    palette.Palette[32] = 0;
    palette.Palette[63] = 0x8410;
    check(InterfaceRims::colors(0, 0x8410, 0xF623), "a new palette changes the shadow and gray line independently");
    gGamePalette = saved;

    const int values[] = {9999, 10000, 99999999, 100000000, 150000000, INT_MAX};
    const char* labels[] = {"9999", "10k", "99999k", "100M", "150M", "2.14G"};
    char text[32];
    int i;
    for (i = 0; i < 6; ++i) {
        Era::overviewExperience(text, values[i]);
        check(!strcmp(text, labels[i]), "the overview abbreviates the original XP total once");
    }

    extern TSpellTraits g_spellTraitsImp[kNumSpellsAndCreatureEffects];
    const SpellID spells[] = {eSpellIceRay, eSpellMagicBolt, eSpellLightningBolt, eSpellMeteorShower};
    const int aiValues[] = {40, 100, 40, 1};
    TSpellTraits previous[4];
    hero* who = gpGame->GetHero(eHeroGem);
    who->initialize(eHeroGem);
    for (i = 0; i < 4; ++i) {
        TSpellTraits& spell = g_spellTraitsImp[spells[i]];
        previous[i] = spell;
        spell.m_level = i == 3 ? 4 : 2;
        spell.m_AI_value[eMasteryNone] = aiValues[i];
        check(who->add_to_backpack(type_artifact(spells[i])), "add an artifact picker scroll");
    }
    check(who->add_to_backpack(type_artifact(eArtifactCardsOfProphecy)), "add a plain artifact");
    std::vector<type_artifact> items;
    check(Era::pickerItems(*who, eArtifactSlotMisc1, items) == 4 && items.size() == 5 &&
          items[0].type == eArtifactCardsOfProphecy && items[1].spell == eSpellMeteorShower &&
          items[2].spell == eSpellMagicBolt && items[3].spell == eSpellIceRay &&
          items[4].spell == eSpellLightningBolt, "scrolls follow ordinary items in descending level and AI value");
    for (i = 0; i < 4; ++i)
        g_spellTraitsImp[spells[i]] = previous[i];
}

#include "combatwindow.h"
#include "mainmenu.h"

static void checkFixInterfaceBattleControls()
{
    TestBattle combat;
    combatManager& battle = *combat.battle;
    battle.mainWindow = NULL;
    std::string rows;
    for (int line = 0; line <= GENERAL_TEXT_LOAD_GAME_PROMPT; ++line)
        rows += line == GENERAL_TEXT_COMBAT_SURRENDER_OFFER_FORMAT ? "Offer %s %d\r\n" :
                line == GENERAL_TEXT_RESTART_GAME_PROMPT ? "Restart?\r\n" :
                line == GENERAL_TEXT_LOAD_GAME_PROMPT ? "Load?\r\n" : "-\r\n";
    TTextResource text("GENRLTXT.TXT", rows.size(), rows.c_str());
    const TTextResource* saved = GameText;
    GameText = &text;
    battle.currArmyIndex = 0;
    message right;
    memset(&right, 0, sizeof(right));
    right.id = MESSAGE_WIDGET;
    right.codeX = widget::WIDGET_RIGHT_SELECT;
    right.codeY = TCombatWindow::COMBAT_SURRENDER_ID;
    battle.iPlayer[0] = 0;
    battle.iPlayer[1] = 1;
    gpGame->player[0].resources[GOLD] = 1234;
    gpGame->player[1].resources[GOLD] = 9876;
    int side;
    for (side = 0; side < 2; ++side) {
        battle.IsLocalHuman[side] = battle.IsHuman[side] = true;
        const THeroID id = side ? eHeroGier : eHeroGem;
        hero* lead = gpGame->GetHero(id);
        lead->initialize(id);
        lead->playerOwner = side;
        battle.Heroes[side] = lead;
        battle.Armies[side][0].Init(eCreaturePikeman, 3 + side, lead, ECombatSide(side), 0, 87 + side * 10, 0);
    }
    const eNetGameType protocol = iMPNetProtocol;
    iMPNetProtocol = MP_HOTSEAT;
    for (side = 0; side < 2; ++side) {
        battle.currArmyGroup = battle.currControl = ECombatSide(side);
        Headless::silence();
        Headless::answers.push_back(DIALOG_RETURN_CANCEL);
        check(!battle.DoSurrender(), "a declined surrender does not concede");
        char amount[32];
        sprintf(amount, "%d", g_surrenderCost);
        Headless::silence();
        check(Era::screenInput(Era::BattleScreen, right) && Headless::said.size() == 1 &&
              Headless::heard(side ? "9876" : "1234") && !Headless::heard(side ? "1234" : "9876") &&
              Headless::heard(amount) && !Headless::heard("Wait for your turn"),
              "both seats see the acting treasury and the real surrender price");
    }
    Headless::silence();
    town defended;
    battle.combatTown = &defended;
    check(!Era::screenInput(Era::BattleScreen, right) && Headless::said.empty(),
          "a town defender keeps the disabled surrender help");
    battle.combatTown = NULL;
    battle.iPlayer[1] = -1;
    check(!Era::screenInput(Era::BattleScreen, right) && Headless::said.empty() &&
          gpGame->player[0].resources[GOLD] == 1234 && gpGame->player[1].resources[GOLD] == 9876,
          "an absent payer has no price and looking up an offer costs nothing");
    message key;
    memset(&key, 0, sizeof(key));
    key.id = MESSAGE_KEY_DOWN;
    key.codeX = KEYCODE_L;
    check(!Era::battleKey(battle, key), "the battle load shortcut stays inactive with two human sides");
    iMPNetProtocol = protocol;
    battle.IsHuman[1] = false;
    const int previous = gGameCommand;
    Headless::answers.push_back(DIALOG_RETURN_CANCEL);
    check(Era::battleKey(battle, key) && Headless::said.size() == 1 && Headless::heard("Load?") &&
          gGameCommand == previous, "L offers to load a save and cancellation keeps the battle");
    for (int ctrl = 0; ctrl <= 1; ++ctrl) {
        key.qualifier = ctrl ? MESSAGE_MODIFIER_CONTROL : 0;
        Headless::silence();
        Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
        bool left = false;
        try {
            Era::battleKey(battle, key);
        } catch (const Era::LeaveGame&) {
            left = true;
        }
        check(left && gGameCommand == TMainMenu::LOAD_GAME_ID &&
              Headless::said.size() == unsigned(1 - ctrl), "Ctrl-L skips the same load confirmation");
        gGameCommand = previous;
    }
    GameText = saved;
    Headless::silence();
}

#include "adventuremapwindow.h"
#include "button.h"
#include "era_buttons.h"
#include "era_hero_view.h"

namespace ScreenChecks {

// A real native label shares a vector with the controls to be installed.
// Its visibility is the observable commit point for a replacement.
struct Panel {
    heroWindow window;
    button label;
    std::vector<widget*> parts;
    int id;
    Panel(int width) : window(0, 0, width, 600, heroWindow::BACKDROP), id(-1)
    {
        label.id = THeroScreenWindow::QUEST_LABEL_ID;
        parts.push_back(&label);
        Era::addButtons(Era::HeroScreen, parts, width, 600);
        if (parts.size() > 1) {
            window.AddWidget(parts[1], APPEND_PRIORITY);
            id = parts[1]->id;
        }
    }
    ~Panel()
    {
        if (parts.size() > 1)
            window.RemoveWidget(parts[1]);
        for (unsigned i = 1; i < parts.size(); ++i)
            delete parts[i];
    }
    bool covered() const { return !(label.status & widget::WIDGET_DRAWN); }
};

static bool press(Era::Screen screen, int id, const char* text, int x = 0, int y = 0, int code = widget::WIDGET_SELECT)
{
    Headless::silence();
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeY = id;
    msg.codeX = code;
    msg.qualifier = 0;
    msg.mouseX = x;
    msg.mouseY = y;
    const bool handled = Era::screenInput(screen, msg);
    if (!text)
        return !handled && Headless::said.empty();
    return handled && Headless::said.size() == 1 && Headless::said[0] == text;
}

static void rejected(int width, const char* reason)
{
    Headless::expectedReport = std::string("screen_guest onScreenControls: ") + reason;
    Panel panel(width);
    check(Headless::expectedReport.empty() && !panel.covered() && panel.parts.size() == (width == 700 ? 1 : 2),
          "a bad second row preserves the native label and every earlier valid control");
}

static void townButtons(heroWindowManager& windows)
{
    using namespace Era;
    heroWindow window(0, 0, 800, 600, heroWindow::BACKDROP);
    std::vector<widget*> parts;
    addButtons(TownScreen, parts, 800, 600);
    windows.lastActive = &window;
    for (unsigned i = 0; i < parts.size(); ++i)
        window.AddWidget(parts[i], APPEND_PRIORITY);
    check(parts.size() == 2, "the menu control and a separate town action are both installed");
    if (parts.size() == 2) {
        town city;
        city.id = 0;
        city.townType = eTownCastle;
        city.playerOwner = 0;
        city.garrisonHero = city.occupyingHero = eHeroNone;
        const int menu = parts[0]->id;
        const int other = parts[1]->id;
        ButtonOwner owner;
        showTownButtons(city, &window);
        check(!buttonOwner(TownScreen, menu, owner) && buttonOwner(TownScreen, other, owner) &&
              owner.name == "free", "only controls depending on menu rows disappear from an empty town");
        city.occupyingHero = THeroID(13);
        showTownButtons(city, &window);
        check(buttonOwner(TownScreen, menu, owner) && owner.name == "logMenu" &&
              press(TownScreen, menu, "Owner logMenu", 0, 0, widget::WIDGET_DESELECT),
              "a visitor enables the declaring module's menu control without requiring GEM");
        city.playerOwner = 1;
        showTownButtons(city, &window);
        check(!buttonOwner(TownScreen, menu, owner) && buttonOwner(TownScreen, other, owner),
              "a menu control is withdrawn when the city changes hands");
    }
    windows.lastActive = NULL;
    while (!parts.empty()) {
        window.RemoveWidget(parts.back());
        delete parts.back();
        parts.pop_back();
    }
}

static void nested(heroWindowManager& windows)
{
    using namespace Era;
    rejected(640, "shortcut already bound on this screen");
    rejected(690, "only a town button can depend on the town menu");
    rejected(700, "control needs an installed button sprite");
    rejected(680, "control outside the window");
    {
        Panel optional(701);
        check(!optional.covered() && optional.parts.size() == 2,
              "an absent optional sprite leaves both the label and the other listener's control available");
    }
    Panel parent(800);
    windows.lastActive = &parent.window;
    ButtonOwner owner;
    check(parent.covered() && parent.parts.size() == 2 && buttonOwner(HeroScreen, parent.id, owner) &&
          owner.module == "screen_owner" && owner.name == "journal" &&
          addedHint(parent.id) == "Notebook [guest] [owner]",
          "one valid control replaces the label and composes ordered hints");
    if (parent.parts.size() != 2) {
        windows.lastActive = NULL;
        return;
    }
    int childId;
    {
        Panel child(800);
        childId = child.id;
        windows.lastActive = &child.window;
        check(childId != parent.id && press(HeroScreen, parent.id, NULL, 0, 0, widget::WIDGET_DESELECT) &&
              press(HeroScreen, childId, "Owner journal", 0, 0, widget::WIDGET_DESELECT),
              "a child uses its own control ID and the higher priority guest cannot steal it");
        windows.lastActive = &parent.window;
    }
    check(!addedButton(childId) && buttonOwner(HeroScreen, parent.id, owner) &&
          !buttonOwner(TownScreen, parent.id, owner),
          "closing a child removes only its own binding");
    widget* control = parent.parts[1];
    control->status |= widget::WIDGET_DIMMED;
    check(press(HeroScreen, parent.id, NULL, 0, 0, widget::WIDGET_DESELECT), "a dimmed button does nothing");
    control->status &= ~widget::WIDGET_DIMMED;
    check(press(HeroScreen, parent.id, "Owner journal", 0, 0, widget::WIDGET_DESELECT),
          "the original control works again after the child closes");
    hero* who = gpGame->GetHero(eHeroGier);
    who->playerOwner = 0;
    Headless::silence();
    check(heroButton(who, owner, false, false, 0) && Headless::heard("Hero owner"),
          "only the declaring listener receives this button through HeroCommand");
    ++owner.generation;
    check(!heroButton(who, owner, false, false, 0), "an earlier script generation cannot issue hero commands");
    windows.lastActive = NULL;
}

static bool shortcut(Era::Screen screen, const char* text)
{
    message key;
    key.id = MESSAGE_KEY_DOWN;
    key.codeX = KEYCODE_F5;
    key.qualifier = 0;
    Headless::silence();
    if (Era::screenInput(screen, key) || !Headless::said.empty())
        return false;
    key.qualifier = MESSAGE_MODIFIER_SHIFT;
    if (!Era::screenInput(screen, key))
        return false;
    key.id = MESSAGE_KEY_UP;
    return !Era::screenInput(screen, key) && Headless::said.size() == 1 && Headless::said[0] == text;
}

static void gestures()
{
    using namespace Era;
    check(shortcut(HallScreen, "Shortcut in hall") &&
          shortcut(RecruitScreen, "Shortcut in recruit") &&
          shortcut(KingdomScreen, "Shortcut in kingdom"),
          "only the requested key press in the hall, recruitment and kingdom views is consumed");
    message click;
    click.id = MESSAGE_WIDGET;
    click.codeX = widget::WIDGET_SELECT;
    click.codeY = TAdventureMapWindow::KINGDOM_OVERVIEW_ID;
    click.qualifier = 0;
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    check(screenInput(AdventureScreen, click) && Headless::said.size() == 2 &&
          Headless::said[0] == "Report?" && Headless::said[1] == "Owner reply",
          "a modal answer resumes its claiming listener without restarting dispatch");
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_CANCEL);
    check(screenInput(AdventureScreen, click) && Headless::said.size() == 1 && Headless::said[0] == "Report?",
          "declining a script prompt prevents a second action");
    check(press(AdventureScreen, TAdventureMapWindow::NEXT_HERO_ID, "Higher priority"),
          "first accepted subscriber wins over profile order");
    Headless::expectedReport = "screen_guest onScreenCommand: inconsistent screen command";
    check(press(AdventureScreen, TAdventureMapWindow::SYSTEM_OPTIONS_ID, "systemOptions -1") &&
          Headless::expectedReport.empty(), "a malformed pair of actions leaves the next listener a clean result");
    Headless::expectedReport = "screen_guest onScreenCommand: inconsistent screen command";
    check(press(AdventureScreen, TAdventureMapWindow::ADVENTURE_OPTIONS_ID, "adventureOptions -1") &&
          Headless::expectedReport.empty(), "a town panel cannot claim a click on the adventure map");
    Headless::expectedReport = "screen_guest onScreenCommand: inconsistent screen command";
    check(press(AdventureScreen, TAdventureMapWindow::HERO_LOCATOR_0_ID + 2, "heroLocator 2") &&
          Headless::expectedReport.empty(), "an unavailable editor cannot preempt the real locator command");
    ScreenHint hint = {HintStatus};
    strcpy(hint.original, "long");
    strcpy(hint.button, "journal");
    Headless::expectedReport = "screen_guest onScreenHint: screen hint too long for the control";
    check(screenHint(hint) == "Journal [owner]" && Headless::expectedReport.empty(),
          "a rejected replacement contributes neither its text nor its suffix");
    check(press(AdventureScreen, TAdventureMapWindow::RADAR_ID, "Own clicks 0") &&
          press(AdventureScreen, TAdventureMapWindow::RADAR_ID, "Own clicks 1"),
          "two listeners on the same radar maintain separate click sequences");
    giCurPlayer = 1;
    check(press(AdventureScreen, TAdventureMapWindow::RADAR_ID, "Own clicks 0"),
          "the next player cannot reuse a radar sequence");
    giCurPlayer = 0;
    check(press(HeroScreen, 46, "primary 0") && press(HeroScreen, 53, "primary 3") &&
          press(HeroScreen, 105, "primary 2") && press(HeroScreen, 19, "spellbook -1") &&
          press(HeroScreen, 74, "army 6"), "hero icons, labels, spellbook and last army slot resolve to game roles");
    check(press(HeroScreen, 80, "none -1 skills", 77, 470) && press(HeroScreen, 80, "none -1", 76, 470),
          "the left and bottom edges of the skills area are inclusive");
    check(press(AdventureScreen, 15, "heroPortrait 0") && press(AdventureScreen, 43, "heroLocator 4") &&
          press(AdventureScreen, 36, "townLocator 4") && press(AdventureScreen, 37, "mapBack -1"),
          "both ends of list controls stay separate from the map background");
    ScreenCommand e = {0};
    screenKey(e, '3');
    check(e.key == PressDigit && e.digit == 3, "a number has a logical digit");
    screenKey(e, VK_NUMPAD3);
    check(e.key == PressDigit && e.digit == 3, "the numeric keypad issues the same digit");
    screenKey(e, VK_F5);
    check(e.key == PressF5 && e.digit == -1, "F5 carries no stale digit");
    e.screen = GuildScreen;
    e.role = TargetGuildSpell;
    e.slot = 29;
    e.device = InputLeft;
    e.down = true;
    ScreenCommandResult r;
    Listener who;
    check(screenCommand(e, r, who) && r.action == RequestResearch && !strcmp(who.module, "screen_owner"),
          "the guild can resolve the last shelf and keep the accepting listener for its quote");
    e.screen = TownScreen;
    check(!screenCommand(e, r, who), "a shelf of a closed guild cannot be activated in the town");
}

static void markedSpells()
{
    using namespace Era;
    Listener owner;
    bool found=firstListener(onScreenControls,owner);
    while (found && strcmp(owner.module,"screen_owner"))
        found=nextListener(owner);
    if (!found) {
        check(false,"marked spell controls need a live owner");
        return;
    }
    ScreenCommand e={0};
    e.screen=BattleMarginScreen;
    e.role=TargetMarkedSpell;
    e.slot=9;
    e.spell=15;
    e.localSide=true;
    e.device=InputKeyboard;
    e.down=true;
    screenKey(e,'0');
    ScreenCommandResult r;
    Listener who;
    check(screenCommand(e,r,who,&owner) && r.action==RequestCast && !strcmp(who.module,owner.module),
          "zero casts from the tenth marked slot through the declaring listener");
    screenKey(e,'1');
    Headless::expectedReport="screen_owner onScreenCommand: inconsistent screen command";
    check(!screenCommand(e,r,who,&owner) && Headless::expectedReport.empty(),
          "a different digit cannot cast the same spell");
    e.slot=0;
    check(screenCommand(e,r,who,&owner) && r.action==RequestCast,
          "one casts from the first marked slot");
    e.device=InputRight;
    e.key=PressNone;
    e.digit=-1;
    check(screenCommand(e,r,who,&owner) && r.action==RequestInspect,
          "right press inspects a marked spell");
    e.device=InputLeft;
    Headless::expectedReport="screen_owner onScreenCommand: inconsistent screen command";
    check(!screenCommand(e,r,who,&owner) && Headless::expectedReport.empty(),
          "left press cannot edit a mark before release");
    e.down=false;
    check(screenCommand(e,r,who,&owner) && r.action==RequestClear,
          "left release can clear a mark");
    e.spell=-1;
    check(screenCommand(e,r,who,&owner) && r.action==RequestAssign,
          "left release can fill a free slot");
    e.localSide=false;
    Headless::expectedReport="screen_owner onScreenCommand: inconsistent screen command";
    check(!screenCommand(e,r,who,&owner) && Headless::expectedReport.empty(),
          "a nonlocal participant cannot edit a mark");
}

static void mapHints()
{
    using namespace Era;
    char text[32] = "Mine";
    AdventureLook e = {0};
    e.phase = LookPrefix;
    decorateMapHint(e, text, sizeof(text));
    e.phase = LookSuffix;
    decorateMapHint(e, text, sizeof(text));
    check(!strcmp(text, "Guest Enhanced Mine A B"), "map decorations compose in priority order on both sides");
    strcpy(text, "Mine");
    e.x = 1;
    e.phase = LookPrefix;
    Headless::expectedReport = "screen_guest onAdventureLook: inconsistent map hint";
    decorateMapHint(e, text, sizeof(text));
    check(Headless::expectedReport.empty() && !strcmp(text, "Enhanced Mine"),
          "an invalid prefix response publishes no text and leaves the next listener available");
    e.x = 2;
    e.phase = LookSuffix;
    Headless::expectedReport = "screen_guest onAdventureLook: map hint too long for the status line";
    decorateMapHint(e, text, sizeof(text));
    check(Headless::expectedReport.empty() && !strcmp(text, "Enhanced Mine B"),
          "a suffix that would overrun the status line cannot erase an earlier contribution");
}
} // namespace ScreenChecks

static void checkScreenOrder()
{
    if (!ResourceManager::Open(false, true, NULL) || !ResourceManager::PointToSpriteResource("iOkay.def")) {
        check(false, "stage the button sprites with era/tests/traits.py");
        return;
    }
    ResourceManager::SetPixelFormat(0xf800, 0x07e0, 0x001f);
    giCurPlayer = giThisGamePos = 0;
    gpCurPlayer = &gpGame->player[0];
    heroWindowManager windows;
    heroWindowManager* previous = gpWindowManager;
    gpWindowManager = &windows;
    ScreenChecks::gestures();
    ScreenChecks::markedSpells();
    ScreenChecks::nested(windows);
    ScreenChecks::townButtons(windows);
    ScreenChecks::mapHints();
    Era::TownContext city = {0};
    city.visiting = 12;
    city.garrison = -1;
    Headless::expectedReport = "screen_guest onScreenControls: duplicate control name on this screen";
    Era::TownOptions rows = Era::townOptions(city);
    check(Headless::expectedReport.empty() && rows.size() == 1 && rows[0].name == "journal" &&
          rows[0].module == "screen_owner" && rows[0].caption == "Town log",
          "the first owner keeps a town row when a second module repeats its name");
    city.garrison = 11;
    Headless::expectedReport = "screen_guest onScreenControls: town menu row needs a command handler";
    rows = Era::townOptions(city);
    check(Headless::expectedReport.empty() && rows.size() == 1 && rows[0].module == "screen_owner",
          "a town row must be actionable by its own module");
    city.visiting = -1;
    check(Era::townOptions(city).empty(), "a visitor's row disappears on the next empty view");
    Headless::expectedReport = "screen_inert onScreenControls: control needs a command handler";
    const std::vector<Era::OptionButton> entries = Era::optionButtons();
    check(Headless::expectedReport.empty(), "a row without a handler cannot reserve a later listener's control");
    Headless::silence();
    check(entries.size() == 1 && entries[0].help == "Options help [owner]" &&
          Era::activateOption(entries[0]) && Headless::heard("Owner entry"),
          "the options row uses the same ownership checks and dynamic help");
    gpWindowManager = previous;
}

static void checkMarchReserve()
{
    using namespace Era;
    giCurPlayer = giThisGamePos = 0;
    gpCurPlayer = &gpGame->player[0];
    heroWindowManager windows;
    heroWindowManager* previous = gpWindowManager;
    gpWindowManager = &windows;
    const std::vector<OptionButton> entries = optionButtons();
    check(entries.size() == 1 && entries[0].caption == "March reserve" &&
          entries[0].help.find("player is 200.") != std::string::npos,
          "the added options row describes the selected profile's default");
    if (entries.empty()) {
        gpWindowManager = previous;
        return;
    }
    const OptionButton& row = entries[0];
    ScreenHint hint = {HintRoute};
    strcpy(hint.name, "Gem");
    hint.available = 800;
    hint.cost = 600;
    check(screenHint(hint) == "Gem needs 600 of 800 movement points.",
          "an exact reserve needs no warning");
    hint.cost = 601;
    check(screenHint(hint) == "Gem needs 601 of 800 movement points.\nBelow reserve by 1.",
          "a single point below the reserve appends a warning");
    Headless::silence();
    Headless::lines.push_back(Headless::TypedLine("100"));
    check(activateOption(row) && Headless::lines.empty() && Headless::heard("Current reserve is 200.") &&
          screenHint(hint) == "Gem needs 601 of 800 movement points.",
          "the options row accepts a smaller reserve through an amount prompt");
    hint.player = 1;
    check(screenHint(hint).find("Below reserve by 1.") != std::string::npos,
          "a second seat keeps its own default");
    hint.player = 0;
    hint.cost = 701;
    Headless::silence();
    Headless::lines.push_back(Headless::TypedLine("3001"));
    Headless::lines.push_back(Headless::TypedLine("", false));
    check(activateOption(row) && activateOption(row) && Headless::lines.empty() &&
          Headless::heard("Current reserve is 100.") && screenHint(hint).find("Below reserve by 1.") != std::string::npos,
          "out of range and canceled edits preserve the previous setting");

    // Give the real route operation a known destination. The hidden one
    // has a cached cost too, so checking the path search alone is not enough.
    advManager view;
    searchArray paths;
    advManager* previousMap = gpAdvManager;
    searchArray* previousPaths = gpSearchArray;
    gpAdvManager = &view;
    gpSearchArray = &paths;
    view.map = &gpGame->worldMap;
    const THeroID selected = gpCurPlayer->currHero;
    gpCurPlayer->currHero = eHeroGem;
    hero* who = gpGame->GetHero(eHeroGem);
    const hero saved = *who;
    who->initialize(eHeroGem);
    who->playerOwner = 0;
    who->mapX = who->mapY = 2;
    who->mapZ = 0;
    who->currMobility = 800;
    strcpy(who->name, "Gem");
    paths.SeedPosition(who, who->get_location(), who->get_location(), 0, false, const_normal_search, 800, false);
    view.seedingValid = view.fullySeeded = 1;
    const type_point target(2, 3, 0);
    pathCell* dest = paths.get_cell(target, false);
    dest->visited = 1;
    dest->cost = 701;
    unsigned short& bits = *GetMapExtraPtr(2, 3, 0);
    const unsigned short oldBits = bits;
    message right;
    right.id = MESSAGE_WIDGET;
    right.codeX = widget::WIDGET_RIGHT_SELECT;
    right.codeY = TAdventureMapWindow::MAP_ID;
    right.qualifier = MESSAGE_MODIFIER_RIGHT | MESSAGE_MODIFIER_ALT;
    right.mouseX = right.mouseY = 0;
    Headless::silence();
    bits = 2;
    check(!screenInput(AdventureScreen, right, who, &target) && Headless::said.empty(),
          "a cached path cannot expose a square known only to another player");
    bits |= 1;
    check(screenInput(AdventureScreen, right, who, &target) && Headless::heard("Below reserve by 1."),
          "the same Alt right-click on an explored square uses the adjusted reserve");
    bits = oldBits;
    *who = saved;
    gpCurPlayer->currHero = selected;
    gpAdvManager = previousMap;
    gpSearchArray = previousPaths;
    gpWindowManager = previous;

    WorldReady ready = {0};
    WorldReadyResult cleared = {{0}};
    ready.loading = true;
    ready.levels = 1;
    check(emit(ready, cleared) && screenHint(hint).find("Below reserve by 101.") != std::string::npos,
          "loading a map resets the temporary reserve without adding save state");
}
