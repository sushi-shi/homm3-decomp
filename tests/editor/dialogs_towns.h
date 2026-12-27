// The tests of the map editor's dialogs of towns, dwellings and small
// objects (docs/editors.md), on the maps of the installed game:
//
//     homm3_editor_dialogs_towns unchanged | rewritten | edits | captions
//     homm3_editor_dialogs_towns pictures FOLDER
//
// The last one is no test: it writes pictures to look at.
#ifndef HOMM3_TESTS_EDITOR_DIALOGS_TOWNS_H
#define HOMM3_TESTS_EDITOR_DIALOGS_TOWNS_H

#include "map_test.h"

#include <initializer_list>

#include "Dialogs/Script.h"
#include "Editor/GameMap.h"
#include "Editor/GUIGameObject.h"
#include "Editor/MapObjectRef.h"

namespace towns_test {

using Step = dialogs::Script::Step;

// The kinds of objects that have a dialog of this group. The others open
// nothing.
enum class Kind { None, Town, RandomDwelling, Flaggable, Garrison, AbandonedMine, Grail, Shrine, Sign, WitchHut, Scholar };

// Opens an object's properties as the map window does it (TMapView's
// onEditProperties), and notes its kind.
class EditContext : public TGUIGameObject::TEditContext {
public:
    // The step is for the dialog that opens, if one does.
    EditContext(dialogs::Script& script, const Step& step) : m_script(script), m_step(step) {}

    Kind kind() const { return m_kind; }

    bool onEditProperties(TGameObject*, TGameMap*, bool, u32) override;
    bool onEditProperties(THeroPlaceholder*, TGameMap*, bool, u32) override;
    bool onEditProperties(TNonRandomHero*, TGameMap*, bool, u32) override;
    bool onEditProperties(TRandomHero*, TGameMap*, bool, u32) override;
    bool onEditProperties(TPrison*, TGameMap*, bool, u32) override;
    bool onEditProperties(TTown*, TGameMap*, bool, u32) override;
    bool onEditProperties(TEvent*, TGameMap*, bool, u32) override;
    bool onEditProperties(TMonster*, TGameMap*, bool, u32) override;
    bool onEditProperties(TFlaggableObject*, TGameMap*, bool, u32) override;
    bool onEditProperties(TAbandonedMine*, TGameMap*, bool, u32) override;
    bool onEditProperties(TGarrison*, TGameMap*, bool, u32) override;
    bool onEditProperties(TSign*, TGameMap*, bool, u32) override;
    bool onEditProperties(TGameArtifact*, TGameMap*, bool, u32) override;
    bool onEditProperties(TSpellScroll*, TGameMap*, bool, u32) override;
    bool onEditProperties(TGameResource*, TGameMap*, bool, u32) override;
    bool onEditProperties(TBlackBox*, TGameMap*, bool, u32) override;
    bool onEditProperties(TScholar*, TGameMap*, bool, u32) override;
    bool onEditProperties(TSeersHut*, TGameMap*, bool, u32) override;
    bool onEditProperties(THolyGrail*, TGameMap*, bool, u32) override;
    bool onEditProperties(TShrine*, TGameMap*, bool, u32) override;
    bool onEditProperties(TRandomGenerator*, TGameMap*, bool, u32) override;
    bool onEditProperties(TRandomlyAlignedGenerator*, TGameMap*, bool, u32) override;
    bool onEditProperties(TRandomlyLeveledGenerator*, TGameMap*, bool, u32) override;
    bool onEditProperties(TQuestGuard*, TGameMap*, bool, u32) override;
    bool onEditProperties(TWitchHut*, TGameMap*, bool, u32) override;

private:
    template <class DialogClass>
    bool open(Kind kind, DialogClass&& dialog);

    dialogs::Script& m_script;
    const Step& m_step;
    Kind m_kind = Kind::None;
};

// Every object of a map.
std::vector<TMapObjectRef> objectsOf(const TGameMap& map);
std::string nameOf(const TGameMap& map, const TMapObjectRef& ref);

// Opens the properties of an object on a copy of the map, as
// TMapView::onEditEditObject does, plays the step and keeps the copy if the
// dialog says that it changed something. Returns whether it did. The step closes
// the dialog. What it puts into the script is for the dialogs over that one.
bool edit(TGameMap& map, const TMapObjectRef& ref, dialogs::Script& script, const Step& step,
          Kind* kind = nullptr);

// The tabs of the sheet in front, and the page behind one of them.
i32 pageCount(dialogs::Dialog& sheet);
dialogs::Page& turnTo(dialogs::Dialog& sheet, i32 index);
// A panel inside a dialog or a page.
dialogs::Dialog& panel(dialogs::Dialog& parent, i32 id);

void edits();

}

#endif
