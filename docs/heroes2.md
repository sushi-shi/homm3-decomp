# What came from Heroes II

[Source guide](README.md) | [Shadow of Death and Complete](versions.md) | [Dead code](dead-code/README.md)

Heroes III grew out of the Heroes II source. New World Computing kept the
managers, windows, input queue, adventure map, combat and town code, and
rewrote or extended the parts the new game needed. Some functions are the
same statement for statement, mistakes included. A few are older still:
the code that adds a widget to a window is already in Heroes I.

This explains much that looks odd here: `gp` and `gi` prefixes beside
newer class names, variables nothing reads, and widget messages for list
boxes in a game that has no list box.

```text
   Heroes I  ---->  Heroes II  ---->  Heroes III
   1995             1996              1999

   managers, windows, input           kept
   adventure map, combat, towns       kept and extended
   strategic computer player          written anew
   sprites, archives, network play    written anew
   map editor                         written anew
```

## What came over

| Area | Files | Still recognisable from Heroes II |
| --- | --- | --- |
| Main loop and managers | [exec.cpp](../src/Game/exec.cpp), [kb.cpp](../src/Game/kb.cpp) | `executive::MainLoop`, `AddManager`, `PollSound` |
| Windows and widgets | [window.cpp](../src/Game/window.cpp), [winmgr.cpp](../src/Game/winmgr.cpp), [textntry.cpp](../src/Game/textntry.cpp) | `AddWidget`, `RemoveWidget`, `AddWindow`, `SetupDisplayString` |
| Input and sound | [inputmgr.cpp](../src/Game/inputmgr.cpp), [soundmgr.cpp](../src/Game/soundmgr.cpp) | `GetEvent`, `PeekEvent`, `MemorySample` |
| Adventure map | [advmgr.cpp](../src/Game/advmgr.cpp), [events.cpp](../src/Game/events.cpp) | `GetCloudLookup`, `InsertSound`, `SetHeroContext`, `DoEventStables` |
| Combat | [spells.cpp](../src/Game/spells.cpp), [ai.cpp](../src/Game/ai.cpp), [command.cpp](../src/Game/command.cpp) | `DoBolt`, `DrawBolt`, `AICheckRetreat`, `GetControl` |
| Game turns | [game.cpp](../src/Game/game.cpp) | `PerWeek`, `PerMonth`, `SetSpecialRumour`, `SetupPuzzlePieces` |
| Heroes and towns | [hero.cpp](../src/Game/hero.cpp), [castle.cpp](../src/Game/castle.cpp), [swapmgr.cpp](../src/Game/swapmgr.cpp) | `GetMobility`, `CheckLevel`, the hall window, `SwapMons` |
| Trading | [tradpost.cpp](../src/Game/tradpost.cpp) | The variables of the open deal, such as `leftResource` and `qtyToTrade` |

Data came over too. The first 14 secondary skills keep their numbers, and
the table that picks the edge of the unexplored area, `giCloudType`, is the
one Heroes I used.

The strategic computer player in [philai.cpp](../src/Game/philai.cpp) kept
its class name `philAI`, but none of the old scoring was found there.

## One function in both games

`heroWindow::AddWidget` puts a widget into a window's list. This is the case
where it goes to the head of the list, with the Heroes II field names
changed to the ones used here:

```cpp
// Heroes II                              // Heroes III
if (current == NULL) {                    if (!current) {
    newWidget->nextWidget = headWidget;       newWidget->nextWidget = headWidget;
    newWidget->prevWidget = NULL;             newWidget->prevWidget = NULL;
    headWidget = newWidget;                   headWidget = newWidget;
    if (tailWidget == NULL)                   if (!tailWidget)
        tailWidget = newWidget;                   tailWidget = newWidget;
}                                         }
```

Both forget to point the old head back at the new widget. A walk from the
tail then never reaches it.

## Mistakes both games make

| Where | What goes wrong |
| --- | --- |
| [`game::SetSpecialRumour`](../src/Game/game.cpp) | The rumour about the Grail tests the column twice and never the row. It can only answer north-west, centre or south-east. Heroes II did the same for its ultimate artifact. |
| [`heroWindow::AddWidget`](../src/Game/window.cpp), [`heroWindowManager::AddWindow`](../src/Game/winmgr.cpp) | The old head of the list keeps an empty back link. |
| [`heroWindow::RemoveWidget`](../src/Game/window.cpp) | Removing the widget at one end can empty the whole list. |
| [`font::LineWidth`](../src/ResourceManager/font.cpp) | Measuring a text that contains a newline never ends. |
| [`font::DrawBoundedString`](../src/ResourceManager/font.cpp) | A word cut because it is wider than its box is aligned by the width that did not fit. |
| [`soundManager::MemorySample`](../src/Game/soundmgr.cpp) | When every channel of a group is busy, the last one is never reused. |
| [`ReceiveHeroTownData`](../src/Game/events.cpp) | In a network battle the first player's gold is not updated. |
| [`ComputeAdvNetControl`](../src/Game/advmgr.cpp) | The search for the last human skips the next player. |
| [`combatManager::AICheckRetreat`](../src/Game/ai.cpp) | Experience is divided as a whole number, so it changes nothing below 200,000. |
| [`combatManager::ResetBoltAngle`](../src/Game/spells.cpp) | The average angle of a lightning bolt is divided the same way and is always 0. |
| [`game::ProcessIconSelect`](../src/Game/overview.cpp) | The first empty row of the kingdom overview passes the check. |

One old limit became a mistake only here. `hero::GetMobility` in
[hero.cpp](../src/Game/hero.cpp) gives computer heroes extra movement for
players 0 to 5. Heroes II had six players, and Heroes III has eight.

## How sure this is

Both games shipped once with some of their original names. More than six
hundred functions share a name, and nearly all of those that share a file
stand in the same order there. The descent itself is certain.

How much of a given function is old is a judgement. The names in this
source are not all original either. Where Heroes III left no name, some
come from Heroes II, and the rest are ours.
