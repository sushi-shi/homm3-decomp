// The heroes' dialogs with the texts of the installed game and heroes of its
// maps, shown on SDL's dummy screen: whether the captions fit, and pictures.
#include "../dialogs/Hand.h"
#include "dialogs_heroes.h"

#include <cstdio>
#include <functional>

#include "Dialogs/Layout.h"
#include "Dialogs/WindowPainter.h"
#include "Editor/ArtifactsDlg.h"
#include "Editor/EditArtifactDlg.h"
#include "Editor/EditCreatureStackDlg.h"
#include "Editor/HeroPlaceholderPropsDlg.h"
#include "Editor/HeroPropsSheet.h"
#include "Editor/HeroPrototypePropsSheet.h"
#include "Editor/MapEditorText.h"
#include "Editor/Resources.h"
#include "Editor/SelectArtifactDlg.h"
#include "Editor/SelectHeroClassDlg.h"
#include "map_test.h"

namespace {

using namespace dialogs;
using heroes_test::Place;

// How much of a hero its map changes.
i32 changesOf(const THero& hero)
{
    return hero.getBCustomName() + hero.getBCustomPortrait() + hero.getBCustomExperience() + hero.getBCustomArmy()
           + hero.getBCustomArtifacts() + hero.getBCustomSecondarySkills() + hero.getBCustomPrimarySkills()
           + hero.getBCustomSpells() + hero.getBCustomBiography();
}

// How much of a hero's definition a map changes.
i32 changesOf(const THeroPrototype& definition, const THeroPrototype& own)
{
    return (definition.getName() != own.getName()) + (definition.getBiography() != own.getBiography())
           + !(definition.getSecondarySkills() == own.getSecondarySkills())
           + (definition.getArtifacts() != own.getArtifacts()) + (definition.getSpells() != own.getSpells())
           + !(definition.getPrimarySkills() == own.getPrimarySkills()) + (definition.getSex() != own.getSex())
           + (definition.getPortrait() != own.getPortrait()) + (definition.getExperience() != own.getExperience());
}

struct Found {
    std::string map;
    Place place;
};

// The hero of a kind that its map changes the most.
template <class Hero>
Found findInMaps()
{
    Found found;
    i32 most = -1;
    for (const std::string& name : map_test::installedMaps()) {
        const std::auto_ptr<TGameMap> map = map_test::load(name);
        const TGameMap& searched = *map;
        for (const Place& place : heroes_test::objectsOf(searched)) {
            const Hero* hero = dynamic_cast<const Hero*>(searched.getPObject(place.secondLayer, place.id));
            if (hero && changesOf(*hero) > most) {
                most = changesOf(*hero);
                found = { name, place };
            }
        }
    }
    return found;
}

using Show = std::function<void(const std::string& name, Dialog& dialog)>;

// Opens a dialog beside the main window, which needs no player to close it.
void showDialog(const Show& show, const std::string& name, Dialog& dialog)
{
    dialog.open();
    show(name, dialog);
    dialog.close(IDCANCEL);
}

void showSheet(const Show& show, const std::string& name, Sheet& sheet)
{
    sheet.open();
    for (Page* page : sheet.pages()) {
        sheet.setActivePage(*page);
        show(name + "_" + page->text().bytes(), sheet);
    }
    sheet.close(IDCANCEL);
}

void showAll(const Show& show)
{
    {
        const Found found = findInMaps<TNonRandomHero>();
        const std::auto_ptr<TGameMap> map = map_test::load(found.map);
        TNonRandomHeroPropsSheet sheet(map.get(), found.place.secondLayer, found.place.id, true);
        showSheet(show, "hero", sheet);
    }
    {
        const Found found = findInMaps<TRandomHero>();
        const std::auto_ptr<TGameMap> map = map_test::load(found.map);
        TRandomHeroPropsSheet sheet(map.get(), found.place.secondLayer, found.place.id, true);
        showSheet(show, "random_hero", sheet);
    }
    {
        const Found found = findInMaps<TPrison>();
        const std::auto_ptr<TGameMap> map = map_test::load(found.map);
        TPrisonPropsSheet sheet(map.get(), found.place.secondLayer, found.place.id);
        showSheet(show, "prison", sheet);
    }
    {
        // One that stands for a hero, and one that stands for any.
        bool shown[2] = {};
        for (const map_test::CampaignMap& packed : map_test::campaignMaps()) {
            const std::auto_ptr<TGameMap> map = map_test::load(packed);
            const TGameMap& searched = *map;
            for (const Place& place : heroes_test::objectsOf(searched)) {
                const auto* placeholder =
                    dynamic_cast<const THeroPlaceholder*>(searched.getPObject(place.secondLayer, place.id));
                if (!placeholder || shown[placeholder->hasHeroID()])
                    continue;
                shown[placeholder->hasHeroID()] = true;
                THeroPlaceholderPropsDlg dialog(map.get(), place.secondLayer, place.id);
                showDialog(show, placeholder->hasHeroID() ? "placeholder_hero" : "placeholder", dialog);
            }
        }
    }
    // The definition that a map changes the most.
    std::string changedMap;
    THeroID changedHero = eHeroNone;
    i32 most = 0;
    for (const std::string& name : map_test::installedMaps()) {
        const std::auto_ptr<TGameMap> map = map_test::load(name);
        for (THeroID hero : heroes_test::customizedHeroes(*map)) {
            const i32 changes = changesOf(map->getHeroPrototype(hero), THero::s_akTraits[hero].m_prototype);
            if (changes > most) {
                most = changes;
                changedMap = name;
                changedHero = hero;
            }
        }
    }
    {
        const std::auto_ptr<TGameMap> map = map_test::load(changedMap);
        THeroPrototypePropsSheet sheet(*map, changedHero);
        showSheet(show, "definition", sheet);
    }
    {
        TSelectHeroClassDlg dialog(THeroClassMask().set(), GAME_VERSION_SOD);
        showDialog(show, "class", dialog);
    }
    {
        TSelectArtifactDlg dialog(GAME_VERSION_SOD, eArtifactAngelicAlliance);
        showDialog(show, "artifact", dialog);
    }
    {
        TEditCreatureStackDlg dialog(TCreatureStack(eCreatureGriffin, 20), GAME_VERSION_SOD,
                                     std::bitset<kNumCreatureTypes>().set());
        showDialog(show, "creatures", dialog);
    }
    {
        const TEditArtifactDlg::TSlots free = TEditArtifactDlg::TSlots().set();
        const TEditArtifactDlg::TSlotClassCounts counts(0);
        TEditArtifactDlg dialog(free, counts, false, GAME_VERSION_SOD, eArtifactAngelicAlliance, eArtifactSlotRightHand);
        showDialog(show, "worn_artifact", dialog);
    }
}

void setWords(Desktop& desktop)
{
    Desktop::Words words;
    words.ok = kOKStr;
    words.cancel = kCancelStr;
    desktop.setWords(words);
}

}

void heroes_test::captions()
{
    const std::unique_ptr<WindowPainter> painter = openHiddenWindow("Dialogs", { 1100, 820 });
    Desktop desktop(*painter, kMapEditorResources);
    setWords(desktop);
    i32 count = 0;
    showAll([&count](const std::string& name, Dialog& dialog) {
        ++count;
        for (const Misfit& misfit : misfits(dialog))
            map_test::fail("%s: \"%s\" of control %d needs %d and has %d", name.c_str(), misfit.text.c_str(),
                           misfit.control->id(), misfit.needed, misfit.room);
    });
    std::printf("%d dialogs and pages\n", count);
}

void heroes_test::pictures(const std::string& folder)
{
    const std::unique_ptr<WindowPainter> painter = openHiddenWindow("Dialogs", { 1100, 820 });
    Desktop desktop(*painter, kMapEditorResources);
    setWords(desktop);
    showAll([&](const std::string& name, Dialog& dialog) {
        // Dear ImGui is done with a new window after a few pictures.
        for (i32 picture = 0; picture < 4; ++picture)
            desktop.refresh();
        std::string file = name;
        for (char& letter : file)
            if (letter == ' ')
                letter = '_';
        map_test::check(painter->savePicture(utf8::Text::fromBytes(folder + "/" + file + ".png"), &dialog), "a picture of " + name);
    });
}
