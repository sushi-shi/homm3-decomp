# The editors' dialogs

The map editor and the campaign editor were MFC programs. Their dialogs,
with the original positions and the original logic, get a small library of
their own instead, which runs wherever the game does. This page says what
the library has, how a dialog is written against it, and where the tables,
the font and Dear ImGui come from.

```text
 src/Editor/Resources           the dialogs, menus, shortcuts and toolbars
 src/CampaignEditor/Resources   of the two editors as C++ tables
              |
 include/Dialogs, src/Dialogs   dialogs, controls, sheets, menus: state and
              |                 logic, no window and no SDL
              |
      class Painter
         |          |
      Script      src/Dialogs/ImGui       a window over SDL3; only this
      a player    Dear ImGui + SDL3       folder knows Dear ImGui
      in a test
```

| Header | Contents |
| --- | --- |
| [Control.h](../include/Dialogs/Control.h) | The controls: what a dialog asks of them and what a player does to them |
| [Dialog.h](../include/Dialogs/Dialog.h) | `Dialog`, `Page`, `Sheet` and `messageBox` |
| [MainWindow.h](../include/Dialogs/MainWindow.h) | `MainWindow`, `Menu`, `Toolbar`, `StatusBar`, `CommandTarget` and `runContextMenu` |
| [Desktop.h](../include/Dialogs/Desktop.h) | `Desktop`, what is on the screen, and `Painter`, who shows it |
| [FileDialog.h](../include/Dialogs/FileDialog.h) | `askForFile`, for the path of a file to open or to save |
| [Unicode.h](../include/Dialogs/Unicode.h) | Texts of a code page as UTF-8, and back |
| [Resources.h](../include/Dialogs/Resources.h) | The rows of the tables |
| [Layout.h](../include/Dialogs/Layout.h) | Line breaks, captions, sorting, and `misfits`, the captions that do not fit |
| [Script.h](../include/Dialogs/Script.h) | The scripted player of the tests |
| [Canvas.h](../include/Dialogs/Canvas.h) | `Canvas`, an area that the program draws itself |
| [WindowPainter.h](../include/Dialogs/WindowPainter.h) | `openWindow` |

## Controls

| Class | Kinds in the tables | What it is |
| --- | --- | --- |
| `Button` | `PushButton`, `CheckBox`, `RadioButton` | also a check box with a third state, which its dialog sets |
| `Text` | `Text` | a text of one or more lines, with a frame, or one that can be clicked |
| `Picture` | `Picture` | 32-bit pixels; `imageFrom15Bit` converts the editors' own |
| `Edit` | `Edit` | one or several lines, digits only, read only, a limit |
| `Spin` | `Spin` | arrows for the edit before it, or for the dialog to follow |
| `Combo` | `Combo` | a closed list, or an edit with a list; a number for each item |
| `List` | `List` | one item selected; columns, tab stops, a number for each item |
| `CheckList` | `CheckList` | a list with a check box for each item, which can be disabled |
| `Tree` | `Tree` | items with a number, bold or not |
| `TabStrip` | `TabStrip` | tabs in as many rows as they need |
| `Table` | `Table` | rows of columns under headings that can be clicked |
| `Gauge` | `Slider`, `Progress` | a number within a range |
| `Control` | `Group`, `Line` | a frame with a caption, a separator |
| `Toolbar` | in tables of their own | the buttons of commands |
| `Canvas` | in no table | what the program draws, with scroll bars, a cursor, a tip and the pointer to itself |

These are the kinds the editors use, with what they use of them. Their
lists select one item at a time and hold all their items, so there is no list
with several selected items and none that asks for its items.

## A dialog

A class derives from `Dialog` and names its table. All controls of the table
are there from the start, so a member can refer to its control. The
constructor says which function hears of what, `onInit` fills the controls and
`onOK` reads them. [EditCreatureStackDlg.cpp](../src/Editor/EditCreatureStackDlg.cpp)
is a dialog of the map editor in this form.

```cpp
class THolyGrailPropsDlg : public dialogs::Dialog {
public:
    enum { IDD = IDD_HOLY_GRAIL_PROPS };

    THolyGrailPropsDlg() : Dialog(IDD)
    {
        onFocusLost(IDC_RADIUS_EDIT, &THolyGrailPropsDlg::OnKillFocusRadiusEdit);
    }

protected:
    void onInit() override
    {
        control(IDOK).setText(kOKStr);
        control(IDC_RADIUS_STATIC).setText(kPlacementRadiusStaticStr);
        Dialog::onInit();
        _m_radiusSpin.setRange(0, 127);
    }
    void onOK() override
    {
        Dialog::onOK();
        ...
    }

private:
    void OnKillFocusRadiusEdit();

    dialogs::Edit& _m_radiusEdit = get<dialogs::Edit>(IDC_RADIUS_EDIT);
    dialogs::Spin& _m_radiusSpin = get<dialogs::Spin>(IDC_RADIUS_SPIN);
};

if (THolyGrailPropsDlg().run() == IDOK)
    ...
```

A **panel** is a dialog inside another: `panel.create(*this)`, then
`panel.placeAt(control(IDC_FRAME))` and `control(IDC_FRAME).remove()`. It
shows if its table says so, or else with `show()`. The Tab key goes through
it where the frame was. `enable()` calls the panel's `onEnable`, where it
enables or disables its controls.

A **sheet** has pages: `addPage(page)`, a page's `setText` being its tab. A
page runs `onInit` when it first comes to the front, and `onShow` and `onHide`
each time it comes and goes. OK calls `onOK` only on the pages that were
made. Before that it calls their `onApply`, where a page can ask the player and
keep the sheet open with `false`.

A **handler** runs between two pictures. It can run another dialog or a
`messageBox` and wait for the answer: `run()` shows pictures until there is
one. The browser build does the same, as the game's own loops do there
([porting](porting.md)). A long piece of work shows its progress in a dialog
that `open()` shows, with `Desktop::refresh()` for each picture.

**The main window's middle** is a panel, `MainWindow::setContents`, which
gets the room that the bars leave and hears of it in `onSize`. `onIdle` runs
after each picture, for animations and the autosave, and says when it wants to
run again.

**A canvas** is an area that the program draws itself: the map, a ruler, the
object palette. It derives from `Canvas` and draws in `onPaint` with
rectangles, texts, also turned upwards, and the editors' own 16-bit pictures.
It hears the pointer, its buttons and the wheel, and after `capture()` it hears
them wherever the pointer goes, and the keys too. A scroll bar moves nothing
by itself: `onScroll` decides. The campaign editor's
[CampaignMapWnd.cpp](../src/CampaignEditor/CampaignMapWnd.cpp) is a short one,
and the map editor's [MapEditWnd.cpp](../src/Editor/MapEditWnd.cpp) uses all of it.

**A file** is asked for with `askForFile`, which also waits. On Windows and the
Mac, and on a Linux desktop that has one, the system's own dialog opens
(`Painter::showFileDialog`). Where there is none the library shows a dialog of
its own, with a list of the folder and a name to type. The scripted player gets
this one too. Paths are the system's, in UTF-8; `textOfPath` makes a text of
one, and [platform::gamePathOf](../include/Platform/File.h) a path for the
game's code.

In a page of a browser (`Painter::isInPage`) the program has a folder of its own,
and this dialog has one more button. "From this computer..." copies a file of
the computer into the folder and opens the copy. "Save and download" saves there
and gives the computer a copy once the program calls `fileWritten`. `ownFile` does
the first for a file that is dropped on the window. `FileQuestion::places` are
folders that the dialog lists by name, such as "[Installed maps]".
[Browser.h](../src/Dialogs/ImGui/Browser.h) is what the painter needs of the
browser: downloads, the choice of a file, the clipboard and the question before a
changed document is left.

**The focus** is the library's. An edit's dialog hears that the edit lost the
focus before it hears of the click that took it. The Enter key presses the
OK button and leaves the focus where it is, as in the MFC programs. So `onOK`
reads an edit that nobody has corrected yet, and has to do that itself. A
click on a tab is heard first, as it was there: the page hands
over its values, and then the edit on it loses the focus. A tab leaves the
focus where it is if that control can still be used.

**Texts** are bytes in one code page, which the program names with
`Desktop::setCodePage` ([how the editors choose it](editors.md#other-languages)).
Only the window painter turns them into Unicode, with the tables of
[CodePages.h](../include/Platform/CodePages.h). It lets no character be typed
that the code page lacks. The double-byte pages of Chinese are not there. A
sorted list has the letters with accents after Z.

### From MFC

| MFC | Here |
| --- | --- |
| `class TDlg : public CDialog`, `CPropertyPage`, `CPropertySheet` | `dialogs::Dialog`, `Page`, `Sheet` |
| `CDialog(TDlg::IDD, pParent)` | `Dialog(TDlg::IDD)` |
| `CEdit _m_x;` and `DDX_Control(pDX, IDC_X, _m_x);` | `dialogs::Edit& _m_x = get<dialogs::Edit>(IDC_X);` |
| `CButton`, `CComboBox`, `CListBox`, `CCheckListBox`, `CSpinButtonCtrl` | `Button`, `Combo`, `List`, `CheckList`, `Spin` |
| `CTreeCtrl`, `CTabCtrl`, `CListCtrl`, `CSliderCtrl`, `CProgressCtrl`, `CStatic` | `Tree`, `TabStrip`, `Table`, `Gauge`, `Gauge`, `Text` or `Picture` |
| `DDX_Text(pDX, IDC_X, _m_x)`, `DDX_Check`, `DDX_Radio` | `bindText(IDC_X, _m_x)`, `bindCheck`, `bindRadio` in the constructor |
| `UpdateData(FALSE)`, `UpdateData(TRUE)` | `showValues()`, `takeValues()` |
| `GetDlgItem(IDC_X)->SetWindowText(s)` | `control(IDC_X).setText(s)` |
| `GetDlgItem(IDC_X)` that may be `NULL` | `find(IDC_X)` |
| `x.GetWindowText(s)` | `s = x.text()` |
| `EnableWindow(b)`, `IsWindowEnabled()`, `ShowWindow(SW_SHOW)` | `enable(b)`, `isEnabled()`, `show()` |
| `x.DestroyWindow()` of a control | `x.remove()` |
| `GetWindowRect` with `ScreenToClient`, `MoveWindow` | `rect()`, `setRect(rect)` |
| `ON_BN_CLICKED(IDC_X, OnX)`, `STN_CLICKED` | `onClick(IDC_X, &TDlg::OnX);` in the constructor |
| `ON_LBN_DBLCLK`, `NM_DBLCLK` | `onDoubleClick` |
| `ON_EN_CHANGE` | `onChange` |
| `ON_CBN_SELCHANGE`, `ON_LBN_SELCHANGE`, `TCN_SELCHANGE`, `TVN_SELCHANGED`, `LVN_ITEMCHANGED` | `onSelect` |
| `ON_CLBN_CHKCHANGE` | `onCheck` |
| `ON_EN_KILLFOCUS`, `ON_BN_KILLFOCUS`, `ON_BN_SETFOCUS` | `onFocusLost`, `onFocusLost`, `onFocus` |
| `while (x.GetItemData(i) != value) i++;` and `x.SetCurSel(i)` | `x.select(x.itemWith(value))`; nothing is selected for a value that the list does not offer, where MFC's program never stopped |
| `value = x.GetItemData(x.GetCurSel())` after that | `value = x.selectedData(value)`, which keeps a value that the list does not offer |
| `UDN_DELTAPOS`, with `*pResult = 1` to refuse | `onStep`, `false` to refuse |
| `OnVKeyToItem`, `-2` for a key it took; `LVN_KEYDOWN` | `onKey`, `true` for it |
| `LVN_COLUMNCLICK` | `onColumnClick` |
| `ON_WM_CREATE` | the beginning of `onInit` |
| `ON_WM_ENABLE` | `onEnable(bool)` |
| `OnInitDialog()`, `OnOK()`, `OnCancel()` | `onInit()`, `onOK()`, `onCancel()` |
| `OnSetActive()`, `OnKillActive()`, `SetActivePage` | `onShow()`, `onHide()`, `setActivePage` |
| `OnApply()` that can return `FALSE` | `onApply()`, for the question only; the rest is in `onOK()` |
| `DoModal()`, `EndDialog(n)` | `run()`, `close(n)` |
| `dlg.Create(TDlg::IDD, this)` of a panel | `dlg.create(*this)` |
| `SetWindowPos(pFrame, x, y, 0, 0, SWP_NOSIZE)` of a panel | `placeAt(frame)` |
| `GetNextWindow()`, `GetWindow(GW_CHILD)` | `next()`, `children()` |
| `GotoDlgCtrl(&x)`, `x.SetFocus()`; followed by `NextDlgCtrl()` | `x.focus()`; `focusAfter(x)` |
| `AddString`, `InsertString`, `DeleteString`, `ResetContent`, `GetCount` | `add`, `insert`, `removeItem`, `clear`, `count` |
| `GetCurSel`, `SetCurSel`, `GetItemData`, `SetItemData`, `SetTopIndex` | `selected`, `select`, `itemData`, `setItemData`, `setTop` |
| `GetCheck`, `SetCheck` | `check`, `setCheck`; with the item first in a check list |
| `LimitText`, `SetRange`, `SetPos`, `GetPos` | `setLimit`, `setRange`, `setPosition`, `position` |
| `SetAccel` with one step of 1, so that a held arrow leaves nothing out | `setLongestStep(1)` |
| `ModifyStyle(0, ES_NUMBER)` of a combo's edit | `setDigitsOnly(true)` |
| `InsertString(-1, text)` | `insert(count(), text)` |
| `CFileDialog` | `askForFile(question)` |
| `ON_COMMAND_RANGE`, `ON_UPDATE_COMMAND_UI_RANGE` | `onCommands`, `onStates`; `state.hidden = true` leaves an item out |
| `AfxMessageBox(text, MB_YESNO \| MB_ICONQUESTION)` | `messageBox(text, title, Buttons::YesNo, Sign::Question)` |
| `ON_COMMAND`, `ON_UPDATE_COMMAND_UI` | `onCommand`, `onState` of a `CommandTarget` |
| `pCmdUI->Enable(b)`, `SetCheck(b)`, `SetRadio(b)`, `SetText(s)` | `state.enabled = b`, `checked`, `isChoice`, `text` |
| `CMenu::TrackPopupMenu` | `runContextMenu(menu)` |
| `CWnd` with `OnPaint`, `OnLButtonDown`, `OnHScroll` | `Canvas` with `onPaint`, `onButtonDown`, `onScroll` |
| `SetCapture()`, `ReleaseCapture()`, `WM_CAPTURECHANGED` | `capture()`, `releaseCapture()`, `onCaptureLost()` |
| `OnSetCursor`, `EnableToolTips` | `setCursor`, `setTip` |
| `CWinApp::OnIdle`, `SetTimer` | `MainWindow::onIdle` |

The [campaign editor](../src/CampaignEditor) is written this way. Its
[starting options page](../src/CampaignEditor/ScenarioPropsStartingOptionsPage.cpp)
and [bonus dialog](../src/CampaignEditor/EditStartingBonusDlg.cpp) have panels that
take each other's place. There the panels are created and placed in `onInit`,
from the last to the first, because `placeAt` puts each right behind the frame.
MFC created them before the dialog had its controls. A handler registered in the
constructor hears nothing before `onInit`, so a flag such as `_m_bInitialized` goes
unless another object asks for it.

An event is told as MFC told it. An edit of one line tells of a change that the
program makes, but not of one that `showValues` makes; one of several lines tells
of neither. `select` of a tree and of a table is told, `select` of a combo, a
list and a tab strip is not. Three things differ. `LBN_SELCANCEL` has no counterpart: a list here does not drop
its selection by itself. `itemData` of an index past the end throws, where
Windows returned -1; the index -1, for "nothing is selected", still returns
-1. An object runs once.

## The tables

The tables were made from the resource scripts of the two editors,
`MapEditor.rc` and `CampaignEditor.rc`, which the
[engine branch](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0)
still has: 152 dialogs, 67 of them panels, with 1,250 controls, 4 menus, 2
tables of shortcuts, 9 toolbars and 4 strings. From now on they are edited by
hand. The Help buttons and items have gone since. The ids keep the names of
`resource.h`; [StandardIds.h](../include/Dialogs/StandardIds.h) has those that
MFC defined.

A table has no icons, cursors and bitmaps, which are the player's
([editors](editors.md#pictures)), and no styles that describe what the controls
here do anyway: scroll bars where they are needed, edits that scroll, rows that
are cut at the lower edge.

Positions are in dialog units, a quarter of the font's mean width and an eighth
of its height. All dialogs were made for MS Sans Serif in 8 points, whose cell
is 6 by 13 pixels. Here the cell is always 8 by 16 pixels, so a unit is 2
by 2 pixels. The widest dialog, that of a garrison, has 778 by 340 pixels, and
the one for a new map 622 by 542. On a display of a higher density the painter
draws everything larger by the display's scale.

The dialogs open inside the program's window. `roomForDialogs` finds the width
and the height that all of a program's dialogs need in its tables, and the player
cannot make the window smaller than that. Only on a screen that is too small for
it, a dialog can be cut at the right and the lower edge.

The controls have the original places but for two things that Windows did, too:
a closed combo is 26 pixels high, the height in its row being that of the
open list, and a spin takes its width from the edit it stands in.

## The font and Dear ImGui

The text is set in **Source Sans 3** Regular 3.052 by Adobe, which has the
letters of the code pages 1250, 1251 and 1252. It is under the SIL Open Font
License 1.1 ([OFL.txt](../src/Dialogs/Fonts/OFL.txt)), which allows it to be a
part of a program. The build turns
[the file](../src/Dialogs/Fonts/SourceSans3-Regular.ttf) into an array.
Other than for a new version the file stays as Adobe made it: a changed font
could not keep its name.

The window painter uses **Dear ImGui** 1.93.1 with its backends for SDL3 and
SDL's renderer, under the MIT License. It is compiled from its source folder,
which `HOMM3_IMGUI` names: the flake fetches it for Linux, Windows and the browser, and
[tools/mac/build.sh](../tools/mac/build.sh) and
[tools/windows/build.sh](../tools/windows/build.sh) for their builds, all the
same release. The nixpkgs of the flake has 1.91.4, which cannot break the
long lines in an edit; the painter also needs the order of arguments that
1.92.8 brought.

**Their licences** ask for their text with every copy of a program. The build
puts both texts in `licences` of its folder:

| Copy | The texts |
| --- | --- |
| `nix build .#map-editor` and `.#campaign-editor` | `share/licenses` of the package |
| `nix build .#map-editor-windows` and `.#campaign-editor-windows` | `licences` beside the program |
| `nix run .` | `build/windows/licences` |
| [tools/windows/build.sh](../tools/windows/build.sh) | `build/windows/licences` |
| an application of the Mac | inside, `Contents/Resources/licences` |

Give them along with a program that you copy by hand.

## The gallery

`dialog_gallery` shows any dialog as its table has it, with made-up items in
the lists and the captions of the installed game, if `HOMM3_DATA` names one:

```sh
cmake --build --preset linux --target dialog_gallery
gallery=build/linux/Dialogs/tests/dialog_gallery
$gallery map IDD_MAP_SPECS_GENERAL      # or its number, 161
$gallery campaign                       # one after the other, Escape for the next
$gallery map main                       # the main window with menus and toolbars
SDL_VIDEODRIVER=dummy $gallery map --save /tmp/pictures     # PNG files, no display
SDL_VIDEODRIVER=dummy $gallery map --misfits    # captions that do not fit
```

## Tests

| Test | Checks |
| --- | --- |
| `dialogs` | every dialog of both editors laid out: all controls inside it, none over another that it left free in the table; dialogs, sheets, panels, questions, files and the main window run by a script, without a window |
| `dialog_window` | the window painter on SDL's dummy screen: SDL's events of the mouse and the keys arrive in the dialogs and in a canvas |
| `dialog_captions_map`, `dialog_captions_campaign` | with `HOMM3_DATA`: the captions of the installed game fit their controls |
