//! The settings the game reads, as `src/Game/hdoptions.cpp` reads them:
//! each key with its place in the files, its values and the value of a
//! fresh installation. Five keys that the game loads and then never looks
//! at are left out (Graphics.NewTrue32, Memory.Mod, Hacky.Hack, Sys.NoCD,
//! Sound.NewerLibraries), and so is what the game itself remembers there:
//! the window's place and the choices of the scenario window.

/// Where the game looks for a value, the first file that has it counting.
///
/// ```text
/// Layered     sod.ini -> #default#sod.ini -> #common.ini -> fresh
/// PlayerOnly  sod.ini ------------------------------------> fresh
/// ```
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum Source {
    PlayerOnly,
    Layered,
}

/// What a number in the file means. The game accepts any number and turns
/// one outside the list into `below` or `above`.
#[derive(Debug)]
pub enum Kind {
    Switch {
        fresh: bool,
    },
    Choice {
        fresh: i32,
        below: i32,
        above: i32,
        names: &'static [(i32, &'static str)],
    },
    /// A count with one special number at its lower end.
    Count {
        fresh: i32,
        below: i32,
        max: i32,
        special: &'static [(i32, &'static str)],
    },
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum Group {
    Adventure,
    Towns,
    Battle,
    Keys,
    Saves,
    System,
    /// Shown on the Screen page beside the graphics mode.
    Screen,
}

impl Group {
    /// The groups of the Interface page, in its order.
    pub const INTERFACE: [Self; 6] = [
        Self::Adventure,
        Self::Towns,
        Self::Battle,
        Self::Keys,
        Self::Saves,
        Self::System,
    ];

    pub fn title(self) -> &'static str {
        match self {
            Self::Adventure => "Adventure map",
            Self::Towns => "Towns and armies",
            Self::Battle => "Battles",
            Self::Keys => "Menus and keys",
            Self::Saves => "Saved games",
            Self::System => "System",
            Self::Screen => "Screen",
        }
    }
}

#[derive(Debug)]
pub struct Setting {
    pub key: &'static str,
    pub title: &'static str,
    pub help: &'static str,
    pub group: Group,
    pub source: Source,
    pub kind: Kind,
}

impl Kind {
    pub fn fresh(&self) -> i32 {
        match self {
            Self::Switch { fresh } => i32::from(*fresh),
            Self::Choice { fresh, .. } | Self::Count { fresh, .. } => *fresh,
        }
    }

    /// The value the game goes by when the file has this number.
    pub fn read(&self, number: i32) -> i32 {
        match self {
            Self::Switch { .. } => i32::from(number != 0),
            Self::Choice {
                below,
                above,
                names,
                ..
            } => {
                if names.iter().any(|(value, _)| *value == number) {
                    number
                } else if names.iter().all(|(value, _)| number < *value) {
                    *below
                } else {
                    *above
                }
            }
            Self::Count {
                below,
                max,
                special,
                ..
            } => {
                let least = special.iter().map(|(value, _)| *value).min().unwrap_or(1);
                if number < least {
                    *below
                } else {
                    number.min(*max)
                }
            }
        }
    }

    pub fn name(&self, number: i32) -> String {
        let named = |names: &[(i32, &str)]| {
            let found = names.iter().find(|(value, _)| *value == number);
            found.map(|(_, name)| (*name).to_owned())
        };
        match self {
            Self::Switch { .. } => (if number != 0 { "On" } else { "Off" }).into(),
            Self::Choice { names, .. } | Self::Count { special: names, .. } => {
                named(names).unwrap_or_else(|| number.to_string())
            }
        }
    }
}

const fn switch(
    key: &'static str,
    fresh: bool,
    group: Group,
    title: &'static str,
    help: &'static str,
) -> Setting {
    Setting {
        key,
        title,
        help,
        group,
        source: Source::Layered,
        kind: Kind::Switch { fresh },
    }
}

const OFF_ON: &[(i32, &str)] = &[(0, "Off"), (1, "On")];

pub static HD_PLUS: Setting = switch(
    "HD+",
    true,
    Group::System,
    "HD+",
    "The changes to the game itself: more fixes, a changed random map generator, mirrored maps, checks before big decisions, and a save before each battle. All players of a network game need the same choice.",
);

pub static MODE: Setting = Setting {
    key: "Graphics.v2.Mode",
    title: "Graphics mode",
    help: "How the picture reaches the screen.",
    group: Group::Screen,
    source: Source::Layered,
    kind: Kind::Choice {
        fresh: -1,
        below: -1,
        above: -1,
        names: &[
            (-1, "Automatic"),
            (0, "DirectDraw, 16 bits"),
            (1, "GDI, 16 bits"),
            (2, "GDI scaled, 16 bits"),
            (3, "OpenGL, 16 bits"),
            (4, "DirectDraw, 32 bits"),
            (5, "GDI scaled, 32 bits"),
            (6, "OpenGL, 32 bits"),
        ],
    },
};

pub static HD_LAYOUT: Setting = Setting {
    key: "UI.HiRezCore",
    title: "Larger screens",
    help: "Off keeps the 800 x 600 screen and every window in its original place.",
    group: Group::Screen,
    source: Source::PlayerOnly,
    kind: Kind::Switch { fresh: true },
};

/// The game's own preference. It is in this file only while
/// [`PREFERENCES`] is on; otherwise the game keeps it in the registry.
pub static FULL_SCREEN: Setting = Setting {
    key: "Main Game Full Screen",
    title: "Full screen",
    help: "F4 switches while the game runs, and the game remembers it.",
    group: Group::Screen,
    source: Source::PlayerOnly,
    kind: Kind::Switch { fresh: false },
};

pub static WINDOW_FILTER: Setting = Setting {
    key: "Graphics.DD.Scaling",
    title: "Filter",
    help: "How the picture is scaled to the window.",
    group: Group::Screen,
    source: Source::Layered,
    kind: Kind::Choice {
        fresh: 2,
        below: 0,
        above: 3,
        names: &[
            (0, "Bilinear"),
            (1, "Sharper"),
            (2, "Twice as sharp"),
            (3, "Three times as sharp"),
        ],
    },
};

pub static GDI_FILTER: Setting = Setting {
    key: "Graphics.GDI.Scaling",
    title: "Filter",
    help: "Ctrl and the number pad's + or - change it while the game runs.",
    group: Group::Screen,
    source: Source::Layered,
    kind: Kind::Choice {
        fresh: 2,
        below: 0,
        above: 6,
        names: &[
            (0, "None"),
            (1, "Linear Sharper"),
            (2, "Linear 2xSharper"),
            (3, "Linear + Sharpen"),
            (4, "BSA 2xSharper"),
            (5, "BSA + Sharpen"),
            (6, "Custom (shows none)"),
        ],
    },
};

pub static OPENGL_FILTER: Setting = Setting {
    key: "Graphics.OpenGL.Scaling",
    title: "Filter",
    help: "Ctrl and the number pad's + or - change it while the game runs. OpenGL 2 has the filters up to Lanczos, OpenGL 1 has None and Linear. The FSR and BSA filters need a build that contains them, FSR Heroic and Custom also the HD mod's HD_VGL2.dll.",
    group: Group::Screen,
    source: Source::Layered,
    kind: Kind::Choice {
        fresh: -1,
        below: -1,
        above: 3,
        names: &[
            (-1, "Automatic (Hermite)"),
            (0, "None"),
            (1, "Linear"),
            (2, "Linear + Sharpen"),
            (3, "Hermite"),
            (4, "Cubic"),
            (5, "Lanczos"),
            (6, "BSA + Sharpen"),
            (7, "BSA + RCAS"),
            (8, "FSR"),
            (9, "FSR Heroic"),
            (10, "Custom"),
        ],
    },
};

pub static MAXIMIZED: Setting = switch(
    "Graphics.MaximizedMode",
    false,
    Group::Screen,
    "Start maximised",
    "The window starts maximised, and an automatic screen size takes the shape of its inside.",
);

pub static MINIMIZE: Setting = switch(
    "Graphics.Fullscreen.Minimize",
    false,
    Group::Screen,
    "Minimise when another window is used",
    "On: a full-screen game minimises when it loses the focus. Off: Shift+Esc minimises it.",
);

pub static CLIP_POINTER: Setting = Setting {
    key: "UI.ClipCursor",
    title: "Keep the pointer in the window",
    help: "In a window. A full screen keeps the pointer unless dragging the map also stops the scrolling at the edges.",
    group: Group::Screen,
    source: Source::Layered,
    kind: Kind::Choice {
        fresh: 1,
        below: 0,
        above: 0,
        names: &[
            (0, "Never"),
            (1, "While Ctrl is held"),
            (2, "Ctrl+Enter switches it"),
        ],
    },
};

pub static SYSTEM_POINTERS: Setting = switch(
    "Graphics.SystemCursors",
    true,
    Group::Screen,
    "Windows pointers",
    "The game's pointers as Windows pointers: they move at once whatever the game is doing. Off draws the pointer into the picture.",
);

pub static SCALING_THREADS: Setting = Setting {
    key: "Graphics.Threads",
    title: "Processors that scale",
    help: "Never more than the computer has.",
    group: Group::Screen,
    source: Source::Layered,
    kind: Kind::Count {
        fresh: 0,
        below: 1,
        max: 16,
        special: &[(0, "All")],
    },
};

/// The settings of the OpenGL window. The game reads them from the player's
/// file alone.
pub static OPENGL: [Setting; 7] = [
    Setting {
        key: "Graphics.OpenGL.Renderer",
        title: "Renderer",
        help: "The newest OpenGL there is, or no more than the version chosen.",
        group: Group::Screen,
        source: Source::PlayerOnly,
        kind: Kind::Choice {
            fresh: 0,
            below: 0,
            above: 0,
            names: &[
                (0, "Newest"),
                (1, "OpenGL 1"),
                (2, "OpenGL 2"),
                (3, "OpenGL 3"),
            ],
        },
    },
    Setting {
        key: "Graphics.OpenGL.Aspect",
        title: "Keep the proportions",
        help: "Off stretches the picture to the whole window.",
        group: Group::Screen,
        source: Source::PlayerOnly,
        kind: Kind::Switch { fresh: true },
    },
    Setting {
        key: "Graphics.OpenGL.VSync",
        title: "Wait for the monitor",
        help: "VSync: no picture is shown half drawn.",
        group: Group::Screen,
        source: Source::PlayerOnly,
        kind: Kind::Switch { fresh: true },
    },
    Setting {
        key: "Graphics.OpenGL.UseSingleWindow",
        title: "Draw into",
        help: "The picture can have a window of its own over the game's. Under Wine the game uses the game window except on a Mac, unless you choose one of the last two.",
        group: Group::Screen,
        source: Source::PlayerOnly,
        kind: Kind::Choice {
            fresh: 0,
            below: 1,
            above: 1,
            names: &[
                (0, "Its own window"),
                (1, "The game window"),
                (-10, "Always its own"),
                (-11, "Always the game's"),
            ],
        },
    },
    Setting {
        key: "Graphics.OpenGL.ChildResizeMode",
        title: "Size of its own window",
        help: "Automatic is the monitor's from Windows Vista on.",
        group: Group::Screen,
        source: Source::PlayerOnly,
        kind: Kind::Choice {
            fresh: -1,
            below: 0,
            above: 1,
            names: &[
                (-1, "Automatic"),
                (0, "The game window's"),
                (1, "The monitor's"),
            ],
        },
    },
    Setting {
        key: "Graphics.OpenGL.ShowFPS",
        title: "Show pictures per second",
        help: "At the top left. The game shows a picture only when something moves.",
        group: Group::Screen,
        source: Source::PlayerOnly,
        kind: Kind::Switch { fresh: false },
    },
    Setting {
        key: "Graphics.OpenGL.Benchmark",
        title: "Benchmark",
        help: "Shows the same picture again as fast as possible.",
        group: Group::Screen,
        source: Source::PlayerOnly,
        kind: Kind::Switch { fresh: false },
    },
];

/// The game keeps its own preferences in the settings file.
pub static PREFERENCES: Setting = switch(
    "Sys.WriteToIniInsteadRegistry",
    true,
    Group::System,
    "Preferences in the settings file",
    "Volumes, speeds, combat options and full screen are kept in sod.ini. Off keeps them in the registry, shared with the original game.",
);

pub static INTERFACE: [&Setting; 30] = [
    // Adventure map
    &Setting {
        key: "UI.AdvMgr.HigherFPS",
        title: "Smooth movement",
        help: "Heroes glide and the map scrolls at 60 pictures a second. The third choice goes back to the old steps on a computer that is too slow; in the OpenGL modes it is always on.",
        group: Group::Adventure,
        source: Source::PlayerOnly,
        kind: Kind::Choice {
            fresh: 2,
            below: 0,
            above: 2,
            names: &[(0, "Off"), (1, "Always"), (2, "When fast enough")],
        },
    },
    &Setting {
        key: "UI.AdvMgr.DragMap",
        title: "Drag the map",
        help: "Hold the right or the middle button and drag. A middle click opens the quick menu. The third choice also stops the scrolling at the screen's edges.",
        group: Group::Adventure,
        source: Source::Layered,
        kind: Kind::Choice {
            fresh: 1,
            below: 1,
            above: 1,
            names: &[(0, "Off"), (1, "On"), (2, "On, no scrolling at the edges")],
        },
    },
    &switch(
        "UI.AdvMgr.SkipMapMsgs",
        true,
        Group::Adventure,
        "Object messages on the status panel",
        "What a visited place says appears on the status panel instead of in a window. Off is \"Show object messages\" in System Options.",
    ),
    &Setting {
        key: "Graphics.AdvMap.Threads",
        title: "Processors that draw the map",
        help: "The picture is the same with any number. Off keeps the original drawing.",
        group: Group::Adventure,
        source: Source::Layered,
        kind: Kind::Count {
            fresh: -1,
            below: -1,
            max: 16,
            special: &[(-1, "All"), (0, "Off")],
        },
    },
    &switch(
        "UI.DarkTransitions",
        true,
        Group::Adventure,
        "Fade between windows",
        "On a screen smaller than 808 x 608 the picture fades when a window opens or closes. Larger screens fade only when the map is loaded.",
    ),
    // Towns and armies
    &switch(
        "UI.Ext.TownMgr.AvailableInsteadGrowth",
        true,
        Group::Towns,
        "Creatures for hire in the town",
        "The town screen shows how many creatures can be hired. Off shows the weekly growth, as the original does.",
    ),
    &Setting {
        key: "UI.QuickArmyManagementMode",
        title: "Quick army keys",
        help: "Where a stack goes that the keys move to the other army: to a stack of its kind, or to the slot it had. With the second choice Shift also splits a stack in half into the first empty slot.",
        group: Group::Towns,
        source: Source::Layered,
        kind: Kind::Choice {
            fresh: 0,
            below: 0,
            above: 0,
            names: &[(0, "Same creature first"), (1, "Same slot first")],
        },
    },
    &switch(
        "UI.RecruitDlg.AutoSet",
        true,
        Group::Towns,
        "A number ready in the recruit window",
        "The window opens with one creature chosen, so that Enter buys at once.",
    ),
    &switch(
        "UI.RecruitDlg.AutoSet.Max",
        false,
        Group::Towns,
        "Ready with the most you can buy",
        "The number chosen is the most the player can afford. It needs the setting above.",
    ),
    &switch(
        "UI.Tavern.InviteHero",
        false,
        Group::Towns,
        "Invite a hero in the tavern",
        "Choose the hero who comes after the next hire. Single player only.",
    ),
    &switch(
        "UI.Town.SpaceAsEnter",
        false,
        Group::Towns,
        "Space as Enter in the town",
        "Off: Space moves the visiting hero into the garrison and back.",
    ),
    // Battles
    &switch(
        "UI.Battle.Queue",
        true,
        Group::Battle,
        "Queue of the stacks",
        "The order in which the stacks move, under the battlefield. Z shows or hides it.",
    ),
    &switch(
        "UI.Battle.ShowAlwaysHeroInfo",
        true,
        Group::Battle,
        "Hero panels stay open",
        "On a screen at least 956 pixels wide both heroes' panels stand beside the battlefield. I shows or hides them.",
    ),
    &switch(
        "UI.Battle.HighlightOnHover",
        false,
        Group::Battle,
        "Movement range under the pointer",
        "Point at a stack to see how far it can move. Off: hold Shift or Ctrl for it.",
    ),
    &switch(
        "UI.Battle.Highlight.Lava.White",
        true,
        Group::Battle,
        "White outlines on lava",
        "The movement range is outlined in white on a lava field and in the siege of an Inferno.",
    ),
    &switch(
        "HD.QuickCombat",
        true,
        Group::Battle,
        "Quick combat",
        "The computer fights the battles and shows the result. System Options changes it too. It needs HD+; without it the game's own setting counts.",
    ),
    // Menus and keys
    &switch(
        "UI.Ext.ScenarioMgr.Folders",
        true,
        Group::Keys,
        "Folders in the lists",
        "The scenario list and the lists of saved games show the folders in Maps and Games.",
    ),
    &switch(
        "UI.SpaceAsEnter",
        true,
        Group::Keys,
        "Space as Enter",
        "Space presses the buttons Enter presses.",
    ),
    &switch(
        "UI.CapsAsEnter",
        false,
        Group::Keys,
        "Caps Lock as Enter",
        "Caps Lock presses Enter and does not lock while the game is in front.",
    ),
    // Saved games
    &switch(
        "Misc.TournamentSaver",
        true,
        Group::Saves,
        "A save for every day",
        "The autosave at the end of a turn is also kept under its date, in a folder of Games named after the map. It needs the game's own Autosave.",
    ),
    &switch(
        "Misc.BattleSaver",
        true,
        Group::Saves,
        "A save before each battle",
        "The game is saved as BATTLE before each battle that a hero of yours starts. It needs HD+.",
    ),
    // System
    &HD_PLUS,
    &PREFERENCES,
    &Setting {
        key: "Sys.CPU.SmartReduceUsage",
        title: "Rest while waiting",
        help: "Gives the processor away while the game waits. The second choice stays awake for a moment after a key or a movement of the mouse.",
        group: Group::System,
        source: Source::Layered,
        kind: Kind::Choice {
            fresh: 1,
            below: 0,
            above: 0,
            names: &[(0, "Never"), (1, "When nothing moves"), (2, "Always")],
        },
    },
    &switch(
        "Sys.UseSingleCpuCore",
        false,
        Group::System,
        "Run on one processor",
        "The game uses the last processor only, and draws and scales with one.",
    ),
    &switch(
        "Sys.UnlockGogOverlay",
        false,
        Group::System,
        "GOG Galaxy overlay",
        "A copy of the game from GOG is shown with OpenGL, over which the overlay can draw. It counts only when the game lies beside GOG's goggame-1207658787.info.",
    ),
    &switch(
        "Sys.FullDump",
        false,
        Group::System,
        "Large crash dumps",
        "hd_crash.dmp holds the game's whole memory.",
    ),
    &switch(
        "Graphics.AdvMap.ShowFPS",
        false,
        Group::System,
        "Count the map's pictures",
        "For testing: the pictures a second of the adventure map, in the chat line.",
    ),
    &Setting {
        key: "Debug.Multi.Count",
        title: "Test copies in the corners",
        help: "For testing: the first four copies of the game run in windows in the corners of the screen.",
        group: Group::System,
        source: Source::PlayerOnly,
        kind: Kind::Choice {
            fresh: 0,
            below: 0,
            above: 1,
            names: OFF_ON,
        },
    },
    &Setting {
        key: "Sys.AutoLobbyIn",
        title: "Test copies skip the intro",
        help: "For testing: with the copies in the corners, the game starts at the main menu.",
        group: Group::System,
        source: Source::PlayerOnly,
        kind: Kind::Switch { fresh: false },
    },
];

/// A text of the player's file: the file in `_HD3_Data\Lang`.
pub const LANGUAGE: &str = "Language";
pub const ENGLISH: &str = "#en.ini";
/// A list of texts of the player's file: folders in `_HD3_Data\Packs`.
pub const PACKS: &str = "Packs";
/// The game leaves out the packs whose names begin so.
pub const SUPERSEDED_PACK: &str = "SuperFix_Common";

pub const RESOLUTION: &str = "Graphics.Resolution";

/// The size of the game's screen, within what the game accepts.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct Size {
    width: i32,
    height: i32,
}

impl Size {
    pub const WIDTH: std::ops::RangeInclusive<i32> = 800..=4000;
    pub const HEIGHT: std::ops::RangeInclusive<i32> = 600..=4000;
    pub const ORIGINAL: Self = Self {
        width: 800,
        height: 600,
    };
    /// The sizes offered in the list. Any other can be typed.
    pub const COMMON: [Self; 11] = [
        Self::ORIGINAL,
        Self::known(1024, 768),
        Self::known(1180, 664),
        Self::known(1280, 720),
        Self::known(1280, 800),
        Self::known(1366, 768),
        Self::known(1440, 900),
        Self::known(1600, 900),
        Self::known(1920, 1080),
        Self::known(2560, 1440),
        Self::known(3840, 2160),
    ];

    const fn known(width: i32, height: i32) -> Self {
        Self { width, height }
    }

    pub fn new(width: i32, height: i32) -> Option<Self> {
        (Self::WIDTH.contains(&width) && Self::HEIGHT.contains(&height))
            .then_some(Self { width, height })
    }

    pub fn nearest(width: i32, height: i32) -> Self {
        Self {
            width: width.clamp(*Self::WIDTH.start(), *Self::WIDTH.end()),
            height: height.clamp(*Self::HEIGHT.start(), *Self::HEIGHT.end()),
        }
    }

    /// The size the game takes for itself: 664 rows, and as many columns as
    /// the shape of the monitor gives (`InitScreenGeometry`).
    pub fn automatic(monitor: (i32, i32)) -> Self {
        const ROWS: i32 = 664;
        let (width, height) = monitor;
        let columns = if height > 0 { width * ROWS / height } else { 0 };
        Self::nearest(columns, ROWS)
    }

    pub fn width(self) -> i32 {
        self.width
    }

    pub fn height(self) -> i32 {
        self.height
    }
}

impl std::fmt::Display for Size {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "{} × {}", self.width, self.height)
    }
}

/// `Graphics.Resolution` and `UI.HiRezCore` together.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum Screen {
    /// The original screen and the original places of its windows.
    Original,
    /// The game chooses the size from the monitor.
    Automatic,
    Fixed(Size),
}

/// How the picture reaches the screen, `Graphics.v2.Mode`.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum Mode {
    Automatic,
    DirectDraw16,
    Gdi16,
    GdiScaled16,
    OpenGl16,
    DirectDraw32,
    GdiScaled32,
    OpenGl32,
}

impl Mode {
    pub const ALL: [Self; 8] = [
        Self::Automatic,
        Self::DirectDraw16,
        Self::Gdi16,
        Self::GdiScaled16,
        Self::OpenGl16,
        Self::DirectDraw32,
        Self::GdiScaled32,
        Self::OpenGl32,
    ];

    pub fn number(self) -> i32 {
        match self {
            Self::Automatic => -1,
            Self::DirectDraw16 => 0,
            Self::Gdi16 => 1,
            Self::GdiScaled16 => 2,
            Self::OpenGl16 => 3,
            Self::DirectDraw32 => 4,
            Self::GdiScaled32 => 5,
            Self::OpenGl32 => 6,
        }
    }

    pub fn from_number(number: i32) -> Self {
        let found = Self::ALL.into_iter().find(|mode| mode.number() == number);
        found.unwrap_or(Self::Automatic)
    }

    /// The mode the game takes when the player has not chosen one.
    pub fn shown(self) -> Self {
        match self {
            Self::Automatic => Self::GdiScaled32,
            chosen => chosen,
        }
    }

    /// The modes with a window of any size, which cover the monitor in full
    /// screen. The others change the display mode.
    pub fn resizable(self) -> bool {
        self.filter().is_some()
    }

    pub fn open_gl(self) -> bool {
        matches!(self.shown(), Self::OpenGl16 | Self::OpenGl32)
    }

    pub fn filter(self) -> Option<&'static Setting> {
        match self.shown() {
            Self::GdiScaled16 => Some(&WINDOW_FILTER),
            Self::GdiScaled32 => Some(&GDI_FILTER),
            Self::OpenGl16 | Self::OpenGl32 => Some(&OPENGL_FILTER),
            _ => None,
        }
    }

    pub fn description(self) -> &'static str {
        match self {
            Self::Automatic => "The game's choice: GDI scaled, 32 bits. OpenGL for a Steam copy.",
            Self::DirectDraw16 => "As the original. Full screen changes the display mode.",
            Self::Gdi16 => "Pixel for pixel. Full screen changes the display mode.",
            Self::GdiScaled16 => "A window of any size. Full screen covers the monitor.",
            Self::OpenGl16 => "Scaled by the graphics card, with colour settings.",
            Self::DirectDraw32 => "All colours. Full screen changes the display mode.",
            Self::GdiScaled32 => "All colours, a window of any size.",
            Self::OpenGl32 => "All colours, scaled by the graphics card, with colour settings.",
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::BTreeSet;

    fn every() -> impl Iterator<Item = &'static Setting> {
        let screen = [
            &MODE,
            &HD_LAYOUT,
            &FULL_SCREEN,
            &WINDOW_FILTER,
            &GDI_FILTER,
            &OPENGL_FILTER,
            &MAXIMIZED,
            &MINIMIZE,
            &SCALING_THREADS,
        ];
        INTERFACE.into_iter().chain(screen).chain(&OPENGL)
    }

    #[test]
    fn each_key_is_listed_once_and_its_fresh_value_is_a_choice() {
        let mut keys = BTreeSet::new();
        for setting in every() {
            assert!(keys.insert(setting.key), "{} twice", setting.key);
            let fresh = setting.kind.fresh();
            assert_eq!(setting.kind.read(fresh), fresh, "{}", setting.key);
        }
    }

    #[test]
    fn stray_numbers_mean_what_they_mean_to_the_game() {
        assert_eq!(MODE.kind.read(7), -1);
        assert_eq!(MODE.kind.read(-9), -1);
        assert_eq!(WINDOW_FILTER.kind.read(9), 3);
        assert_eq!(GDI_FILTER.kind.read(-1), 0);
        assert_eq!(OPENGL_FILTER.kind.read(-4), -1);
        assert_eq!(OPENGL_FILTER.kind.read(11), 3);
        assert_eq!(SCALING_THREADS.kind.read(-1), 1);
        assert_eq!(SCALING_THREADS.kind.read(99), 16);
        assert_eq!(HD_PLUS.kind.read(-3), 1);
    }

    #[test]
    fn sizes_stay_within_what_the_game_accepts() {
        assert_eq!(Size::new(799, 600), None);
        assert_eq!(Size::new(800, 4001), None);
        assert_eq!(Size::new(1, 1), None);
        for size in Size::COMMON {
            assert_eq!(Size::new(size.width(), size.height()), Some(size));
        }
        // As InitScreenGeometry computes them.
        assert_eq!(Size::automatic((1920, 1080)), Size::known(1180, 664));
        assert_eq!(Size::automatic((1024, 768)), Size::known(885, 664));
        assert_eq!(Size::automatic((1080, 1920)), Size::known(800, 664));
        assert_eq!(Size::automatic((0, 0)), Size::known(800, 664));
    }

    #[test]
    fn every_mode_has_its_number_and_its_name() {
        for mode in Mode::ALL {
            assert_eq!(Mode::from_number(mode.number()), mode);
            assert_eq!(MODE.kind.read(mode.number()), mode.number());
        }
        assert_eq!(Mode::from_number(42), Mode::Automatic);
        assert!(!Mode::DirectDraw32.resizable() && Mode::Automatic.resizable());
    }
}
