# Application, input and windows

[How to read these entries](README.md#reading-the-index) | [All topics](README.md#by-topic)

This includes startup switches, the timing tools, text checks and UI helpers. A timer may call another helper inside the same unused group even though play never starts the timer.

## [src/Game/dialogbox.cpp](../../src/Game/dialogbox.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `CTextDialog` | Never called | SoD 3.1 | Constructs a dialog with its text and font supplied up front. Callers fill an empty dialog instead. |

## [src/Game/error.cpp](../../src/Game/error.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `TRuntimeError` | Never called | SoD 3.1 | Builds an exception from a C++ string. The callers pass a C string. |

## [src/Game/inputmgr.cpp](../../src/Game/inputmgr.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `iLastBWOnScreenCheck` | Unused | Complete | Reserves space for an on-screen check. There is no surviving use of the value. |
| `MouseMessageHandler` | Never read | SoD 3.1 | Both button-up paths release mouse capture. The saved return value does not affect either path. |

## [src/Game/kb.cpp](../../src/Game/kb.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `gbDoMemCheck` | Unused | Complete | Keeps a memory-check switch set to 1 without a reader. |
| `gbSkipIntro` | Unused | Complete | Keeps a spare skip-introduction switch at zero. |
| `gLowPage` | Unused | Complete | Keeps the low-memory page pointer and its acquisition flag clear. |
| `PollSound` | Never read | SoD 3.1 | Sets a third delay to 300 milliseconds. No sound polling decision uses it. |
| `CreditsWait` | Never read | SoD 3.1 | Initializes a spare speed, zeroes a counter and sets a flag. None controls the scroll. |
| `DoCampaignWindow` | Unreachable | Complete | Would translate the dialog result after the loop. The loop returns from inside instead. |
| `oldmain` | Never read | SoD 3.1 | Reads the current campaign and scenario indices. Only the scenario index is used. |
| `DoSinglePlayerWindow` | Debug only | SoD 3.1 | Reports an incompatible format in debug builds. The release menu omits the diagnostic. |
| `DoSinglePlayerWindow` | Never read | Complete | Both Cancel and a successful choice set done before leaving without testing it. |
| `DoMultiPlayerWindow` | Never read | SoD 3.1 | Records the same completion flag for either reply. The flag has no consumer. |
| `ReadTCPAddressArgument` | Never called | SoD 3.1 | Copies a token from the command line into the TCP host address. |
| `InterpretCommandLine` | Debug only | SoD 3.1 | Handles the /P debug level and /K hosting without DirectPlay keep-alives in the debug build. |
| `DisplayLCWinLoss` | Never read | SoD 3.1 | Each loss dialog marks bShowedEndMessage. Nothing reads the flag. |
| `CheckEndGame` | Never read | SoD 3.1 | Copies the network state to bRemoteWasOn without consulting the copy. |
| `CongratsWait` | Never read | SoD 3.1 | Initializes a null movie handle and an adjacent integer. Neither affects the wait. |
| `HandleAppSpecificMenuCommands` | Never read | SoD 3.1 | Clears handled before a switch whose cases return 0 or 1 directly. |
| `DoNormalDialog` | Never read | SoD 3.1 | Creates a message object even though the palette broadcast takes separate arguments. |

## [src/Game/kbwin.cpp](../../src/Game/kbwin.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `WinMain` | Debug only | SoD 3.1 | Enables the runtime's memory leak report at program exit. |
| `WinMain` | Never read | SoD 3.1 | Requests a timer and saves its return code without checking it. |
| `AppInit` | Debug only | SoD 3.1 | Adds the version and build time to the window title. |
| `AppWndProc` | Never read | SoD 3.1 | Extracts the activation code from WM_ACTIVATE alongside the minimized flag. Only the latter is needed here. |
| `appAbout` | Never read | SoD 3.1 | Extracts the sender and notification code from WM_COMMAND. The About dialog needs only the command ID. |
| `UpdateDfltMenu` | Never called | SoD 3.1 | Provides an empty hook for updating the default menu. |
| `insideProcessMessage` | Never read | Complete | Marks entry to and exit from the message pump. Nothing checks whether it is running. |
| `lLastCycleColorsTickCount` | Unused | Complete | Leaves a color cycling timestamp at zero. |
| `iTempX` | Unused | Complete | Reserves temporary x and y coordinates without using either one. |
| `g_musicWasPlaying` | Never read | Complete | Saves the music state when the game loses focus. Reactivation resumes the stream without testing the flag. |

## [src/Game/levelupwindow.cpp](../../src/Game/levelupwindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `TLevelUpWindow::WindowHandler` | Never read | Complete | Keeps a spare lastIMHoverID. Mouse movement updates another variable with the same name. |

## [src/Game/profile.cpp](../../src/Game/profile.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `type_profile_marker` | Never called | SoD 3.1 | Associates a label with zero hits and zero elapsed time. |
| `type_profile_marker::update` | Never called | SoD 3.1 | Registers a marker on its first completed interval, then accumulates the count and elapsed time. |
| `type_profile_timer` | Never called | SoD 3.1 | Binds a timer to a marker and optionally starts it immediately. |
| `~type_profile_timer` | Never called | SoD 3.1 | Closes an outstanding timing interval when the timer leaves scope. |
| `type_profile_timer::start` | Never called | SoD 3.1 | Stores the start tick unless the timer is already running. |
| `type_profile_timer::stop` | Never called | SoD 3.1 | Ends a running interval and credits its elapsed time to the marker. |
| `dump_profile_markers` | Debug only | SoD 3.1 | Sorts completed markers by total time and prints milliseconds, hits and labels. |

## [src/Game/text.cpp](../../src/Game/text.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `_DEBUG` | Debug only | SoD 3.1 | Includes the diagnostic headers needed to check the layout of text resources. |
| `CheckTextResource` | Debug only | SoD 3.1 | Checks a text line against the expected heading to catch shifted sections. |
| `CheckSpreadsheetResource` | Debug only | SoD 3.1 | Checks a spreadsheet cell against its expected heading. |

## [src/Game/widget.cpp](../../src/Game/widget.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `_DEBUG` | Debug only | SoD 3.1 | Includes headers for reporting controls that extend beyond the display. |
| `widget::widget` | Debug only | SoD 3.1 | Reports controls that cross an edge of the 800 by 600 screen. |
| `widget::initialize` | Debug only | SoD 3.1 | Repeats the bounds check when a control is initialized. |

## [src/Game/window.cpp](../../src/Game/window.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `heroWindow::MoveWindow` | Never called | SoD 3.1 | Applies a relative offset and keeps the window on screen. |
| `CHeroWindowEx::WindowHandler` | Never read | SoD 3.1 | Saves the return value of OnWidgetDeselect and ignores it. |
| `SetWinText` | Never read | SoD 3.1 | Counts the text updates sent without using the total. |

## [src/Game/winfile.cpp](../../src/Game/winfile.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `File::Rename` | Never called | Complete | Renames a file without overwriting an existing destination and reports errors. |
| `File::SetAttribute` | Never called | Complete | Applies file attributes to a named file. |
| `CFindFile::GetFilename` | Never called | SoD 3.1 | Returns the current search result's name or null when no search is active. |
| `CFindFile::IsDots` | Never called | SoD 3.1 | Recognizes the current and parent directory entries. |
| `CFindFile::IsDirectory` | Never called | SoD 3.1 | Tests for a directory, including both dot entries. |

## [src/Game/winmgr.cpp](../../src/Game/winmgr.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `heroWindowManager::Flash` | Never called | SoD 3.1 | Alternates two images three times, finishing on the saved source. The default interval is 100 milliseconds. |
| `heroWindowManager::FadeBlit` | Never called | SoD 3.1 | Blends an indexed bitmap into a saved destination, skipping transparent pixels when requested. |

## [include/Game/button.h](../../include/Game/button.h)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `button::remove_hotkey` | Never called | SoD 3.1 | Erases a hotkey at a checked index. Whether the original parameter represented an index or a key code is uncertain. |

## [include/Game/includes.h](../../include/Game/includes.h)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `DEBUG_TRACE` | Debug only | SoD 3.1 | Calls DebugOut in debug builds. The release macro also drops evaluation of the arguments. |
