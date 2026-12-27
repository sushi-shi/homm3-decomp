// The tests of the map editor's dialogs of events, Pandora's boxes, monsters,
// artifacts, spell scrolls and resources (docs/editors.md), on the maps of the
// installed game:
//
//     homm3_editor_dialogs_events unchanged | rewritten | edits | captions
//     homm3_editor_dialogs_events pictures FOLDER
//
// The last one is no test: it writes pictures to look at.
#ifndef HOMM3_TESTS_EDITOR_DIALOGS_EVENTS_H
#define HOMM3_TESTS_EDITOR_DIALOGS_EVENTS_H

#include "map_test.h"

#include "Dialogs/Script.h"
#include "Editor/GameMap.h"
#include "Editor/GUIGameObject.h"
#include "Editor/MapObjectRef.h"

namespace events_test {

using Step = dialogs::Script::Step;

// The kinds of objects that have a dialog of this group. The others open
// nothing here.
enum class Kind { None, Event, Box, Monster, Artifact, Scroll, Resource };

// Opens an object's properties as the map window does it (TMapView's
// onEditProperties), and notes its kind.
class EditContext : public TGUIGameObject::TEditContext {
public:
    // The step is for the dialog that opens, if one does.
    EditContext(dialogs::Script& script, const Step& step) : m_script(script), m_step(step) {}

    Kind kind() const { return m_kind; }

    bool onEditProperties(TEvent*, TGameMap*, bool, u32) override;
    bool onEditProperties(TBlackBox*, TGameMap*, bool, u32) override;
    bool onEditProperties(TMonster*, TGameMap*, bool, u32) override;
    bool onEditProperties(TGameArtifact*, TGameMap*, bool, u32) override;
    bool onEditProperties(TSpellScroll*, TGameMap*, bool, u32) override;
    bool onEditProperties(TGameResource*, TGameMap*, bool, u32) override;

    bool onEditProperties(TGameObject*, TGameMap*, bool, u32) override { return false; }
    bool onEditProperties(THeroPlaceholder*, TGameMap*, bool, u32) override { return false; }
    bool onEditProperties(TNonRandomHero*, TGameMap*, bool, u32) override { return false; }
    bool onEditProperties(TRandomHero*, TGameMap*, bool, u32) override { return false; }
    bool onEditProperties(TPrison*, TGameMap*, bool, u32) override { return false; }
    bool onEditProperties(TTown*, TGameMap*, bool, u32) override { return false; }
    bool onEditProperties(TFlaggableObject*, TGameMap*, bool, u32) override { return false; }
    bool onEditProperties(TAbandonedMine*, TGameMap*, bool, u32) override { return false; }
    bool onEditProperties(TGarrison*, TGameMap*, bool, u32) override { return false; }
    bool onEditProperties(TSign*, TGameMap*, bool, u32) override { return false; }
    bool onEditProperties(TScholar*, TGameMap*, bool, u32) override { return false; }
    bool onEditProperties(TSeersHut*, TGameMap*, bool, u32) override { return false; }
    bool onEditProperties(THolyGrail*, TGameMap*, bool, u32) override { return false; }
    bool onEditProperties(TShrine*, TGameMap*, bool, u32) override { return false; }
    bool onEditProperties(TRandomGenerator*, TGameMap*, bool, u32) override { return false; }
    bool onEditProperties(TRandomlyAlignedGenerator*, TGameMap*, bool, u32) override { return false; }
    bool onEditProperties(TRandomlyLeveledGenerator*, TGameMap*, bool, u32) override { return false; }
    bool onEditProperties(TQuestGuard*, TGameMap*, bool, u32) override { return false; }
    bool onEditProperties(TWitchHut*, TGameMap*, bool, u32) override { return false; }

private:
    template <class SheetClass>
    bool open(Kind kind, SheetClass&& sheet);

    dialogs::Script& m_script;
    const Step& m_step;
    Kind m_kind = Kind::None;
};

// The objects of a map that have a dialog of this group.
std::vector<TMapObjectRef> objectsOf(const TGameMap& map);
std::string nameOf(const TGameMap& map, const TMapObjectRef& ref);

// Opens the properties of an object on a copy of the map, as
// TMapView::onEditEditObject does, plays the step and keeps the copy if the
// sheet says that it changed something. Returns whether it did. The step closes
// the sheet. What it puts into the script is for the dialogs over that one.
bool edit(TGameMap& map, const TMapObjectRef& ref, dialogs::Script& script, const Step& step,
          Kind* kind = nullptr);

// The pages of the sheet in front, and the page behind one of its tabs.
i32 pageCount(dialogs::Dialog& sheet);
dialogs::Page& turnTo(dialogs::Dialog& sheet, i32 index);
// The panel of a category on the contents page, chosen by its place in the
// combo.
dialogs::Dialog& turnToCategory(dialogs::Page& contents, i32 category);

void edits();

}

#endif
