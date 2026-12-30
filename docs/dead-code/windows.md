# Application, input and windows

[How to read these entries](README.md#reading-the-index) | [All topics](README.md#by-topic)

This includes startup switches, the timing tools, text checks and UI helpers. A timer may call another helper inside the same unused group even though play never starts the timer.

## [src/Game/dialogbox.cpp](../../src/Game/dialogbox.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`CTextDialog`](../../src/Game/dialogbox.cpp#L139) | Never called | SoD 3.1 | Constructs a dialog with its text and font supplied up front. Callers fill an empty dialog instead. |

## [src/Game/error.cpp](../../src/Game/error.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`TRuntimeError`](../../src/Game/error.cpp#L17) | Never called | SoD 3.1 | Builds an exception from a C++ string. The callers pass a C string. |

## [src/Game/inputmgr.cpp](../../src/Game/inputmgr.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`iLastBWOnScreenCheck`](../../src/Game/inputmgr.cpp#L19) | Unused | Complete | Reserves space for an on-screen check. There is no surviving use of the value. |

## [src/Game/kb.cpp](../../src/Game/kb.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`gbDoMemCheck`](../../src/Game/kb.cpp#L97) | Unused | Complete | Keeps a memory-check switch set to 1 without a reader. |
| [`gbSkipIntro`](../../src/Game/kb.cpp#L158) | Unused | Complete | Keeps a spare skip-introduction switch at zero. |
| [`gLowPage`](../../src/Game/kb.cpp#L179) | Unused | Complete | Keeps the low-memory page pointer and its acquisition flag clear. |
| [`DoCampaignWindow`](../../src/Game/kb.cpp#L757) | Unreachable | Complete | Would translate the dialog result after the loop. The loop returns from inside instead. |
| [`DoSinglePlayerWindow`](../../src/Game/kb.cpp#L1440) | Debug only | SoD 3.1 | Reports an incompatible format in debug builds. The release menu omits the diagnostic. |
| [`ReadTCPAddressArgument`](../../src/Game/kb.cpp#L1573) | Never called | SoD 3.1 | Copies a token from the command line into the TCP host address. |
| [`InterpretCommandLine`](../../src/Game/kb.cpp#L1627) | Debug only | SoD 3.1 | Handles the /P debug level and /K hosting without DirectPlay keep-alives in the debug build. |
| [`DoNormalDialog`](../../src/Game/kb.cpp#L4110) | Never read | SoD 3.1 | Creates a message object even though the palette broadcast takes separate arguments. |

## [src/Game/kbwin.cpp](../../src/Game/kbwin.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`WinMain`](../../src/Game/kbwin.cpp#L40) | Debug only | SoD 3.1 | Enables the runtime's memory leak report at program exit. |
| [`AppInit`](../../src/Game/kbwin.cpp#L102) | Debug only | SoD 3.1 | Adds the version and build time to the window title. |
| [`UpdateDfltMenu`](../../src/Game/kbwin.cpp#L347) | Never called | SoD 3.1 | Provides an empty hook for updating the default menu. |
| [`insideProcessMessage`](../../src/Game/kbwin.cpp#L448) | Never read | Complete | Marks entry to and exit from the message pump. Nothing checks whether it is running. |
| [`lLastCycleColorsTickCount`](../../src/Game/kbwin.cpp#L470) | Unused | Complete | Leaves a color cycling timestamp at zero. |
| [`iTempX`](../../src/Game/kbwin.cpp#L480) | Unused | Complete | Reserves temporary x and y coordinates without using either one. |
| [`g_musicWasPlaying`](../../src/Game/kbwin.cpp#L486) | Never read | Complete | Saves the music state when the game loses focus. Reactivation resumes the stream without testing the flag. |

## [src/Game/profile.cpp](../../src/Game/profile.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`type_profile_marker`](../../src/Game/profile.cpp#L11) | Never called | SoD 3.1 | Associates a label with zero hits and zero elapsed time. |
| [`type_profile_marker::update`](../../src/Game/profile.cpp#L19) | Never called | SoD 3.1 | Registers a marker on its first completed interval, then accumulates the count and elapsed time. |
| [`type_profile_timer`](../../src/Game/profile.cpp#L29) | Never called | SoD 3.1 | Binds a timer to a marker and optionally starts it immediately. |
| [`~type_profile_timer`](../../src/Game/profile.cpp#L37) | Never called | SoD 3.1 | Closes an outstanding timing interval when the timer leaves scope. |
| [`type_profile_timer::start`](../../src/Game/profile.cpp#L43) | Never called | SoD 3.1 | Stores the start tick unless the timer is already running. |
| [`type_profile_timer::stop`](../../src/Game/profile.cpp#L52) | Never called | SoD 3.1 | Ends a running interval and credits its elapsed time to the marker. |
| [`dump_profile_markers`](../../src/Game/profile.cpp#L70) | Debug only | SoD 3.1 | Sorts completed markers by total time and prints milliseconds, hits and labels. |

## [src/Game/text.cpp](../../src/Game/text.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`_DEBUG`](../../src/Game/text.cpp#L268) | Debug only | SoD 3.1 | Includes the diagnostic headers needed to check the layout of text resources. |
| [`CheckTextResource`](../../src/Game/text.cpp#L275) | Debug only | SoD 3.1 | Checks a text line against the expected heading to catch shifted sections. |
| [`CheckSpreadsheetResource`](../../src/Game/text.cpp#L297) | Debug only | SoD 3.1 | Checks a spreadsheet cell against its expected heading. |

## [src/Game/widget.cpp](../../src/Game/widget.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`_DEBUG`](../../src/Game/widget.cpp#L11) | Debug only | SoD 3.1 | Includes headers for reporting controls that extend beyond the display. |
| [`widget::widget`](../../src/Game/widget.cpp#L18) | Debug only | SoD 3.1 | Reports controls that cross an edge of the 800 by 600 screen. |
| [`widget::initialize`](../../src/Game/widget.cpp#L84) | Debug only | SoD 3.1 | Repeats the bounds check when a control is initialized. |

## [src/Game/window.cpp](../../src/Game/window.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`heroWindow::MoveWindow`](../../src/Game/window.cpp#L336) | Never called | SoD 3.1 | Applies a relative offset and keeps the window on screen. |

## [src/Game/winfile.cpp](../../src/Game/winfile.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`File::Rename`](../../src/Game/winfile.cpp#L60) | Never called | Complete | Renames a file without overwriting an existing destination and reports errors. |
| [`File::SetAttribute`](../../src/Game/winfile.cpp#L81) | Never called | Complete | Applies file attributes to a named file. |
| [`CFindFile::GetFilename`](../../src/Game/winfile.cpp#L329) | Never called | SoD 3.1 | Returns the current search result's name or null when no search is active. |
| [`CFindFile::IsDots`](../../src/Game/winfile.cpp#L358) | Never called | SoD 3.1 | Recognizes the current and parent directory entries. |
| [`CFindFile::IsDirectory`](../../src/Game/winfile.cpp#L367) | Never called | SoD 3.1 | Tests for a directory, including both dot entries. |

## [src/Game/winmgr.cpp](../../src/Game/winmgr.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`heroWindowManager::Flash`](../../src/Game/winmgr.cpp#L665) | Never called | SoD 3.1 | Alternates two images three times, finishing on the saved source. The default interval is 100 milliseconds. |
| [`heroWindowManager::FadeBlit`](../../src/Game/winmgr.cpp#L708) | Never called | SoD 3.1 | Blends an indexed bitmap into a saved destination, skipping transparent pixels when requested. |

## [include/Game/button.h](../../include/Game/button.h)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`button::remove_hotkey`](../../include/Game/button.h#L111) | Never called | SoD 3.1 | Erases a hotkey at a checked index. Whether the original parameter represented an index or a key code is uncertain. |

## [include/Game/includes.h](../../include/Game/includes.h)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`DEBUG_TRACE`](../../include/Game/includes.h#L24) | Debug only | SoD 3.1 | Calls DebugOut in debug builds. The release macro also drops evaluation of the arguments. |
