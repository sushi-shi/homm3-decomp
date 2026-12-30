//! The settings on the first page, each with its key, its values and the
//! value of a fresh installation, as `src/Game/hdoptions.cpp` reads them.
//! Every other setting is edited as text on the second page, as in the HD
//! mod's launcher.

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

#[derive(Debug)]
pub struct Setting {
    pub key: &'static str,
    pub source: Source,
    pub fresh: i32,
}

const fn layered(key: &'static str, fresh: i32) -> Setting {
    Setting {
        key,
        source: Source::Layered,
        fresh,
    }
}

pub static HD_PLUS: Setting = layered("HD+", 1);
pub static RENDERER: Setting = layered("Graphics.v2.Mode", -1);
pub static THREADS: Setting = layered("Graphics.Threads", 0);
pub static SYSTEM_CURSORS: Setting = layered("Graphics.SystemCursors", 1);
pub static MAXIMIZED: Setting = layered("Graphics.MaximizedMode", 0);
pub static MINIMIZE: Setting = layered("Graphics.Fullscreen.Minimize", 0);
pub static BATTLE_SAVER: Setting = layered("Misc.BattleSaver", 1);
pub static DAY_SAVER: Setting = layered("Misc.TournamentSaver", 1);
/// Only the HD mod reads this one.
pub static CHECK_UPDATES: Setting = layered("Update.CheckAtStart", 1);
/// The game's own preference. It is in this file while
/// `Sys.WriteToIniInsteadRegistry` is on, as it is in a new installation.
pub static FULL_SCREEN: Setting = Setting {
    key: "Main Game Full Screen",
    source: Source::PlayerOnly,
    fresh: 0,
};

pub const RESOLUTION: &str = "Graphics.Resolution";
/// The file in `_HD3_Data\Lang`.
pub const LANGUAGE: &str = "Language";
/// The folders in `_HD3_Data\Packs`, a later one winning.
pub const PACKS: &str = "Packs";
/// The game passes over the packs whose names begin so.
pub const SUPERSEDED_PACK: &str = "SuperFix_Common";

/// The filters of one way to scale, in the order of their numbers.
#[derive(Debug)]
pub struct Scaling {
    pub setting: Setting,
    pub names: &'static [&'static str],
}

static WINDOW: Scaling = Scaling {
    setting: layered("Graphics.DD.Scaling", 2),
    names: &[
        "Bilinear",
        "Bilinear Sharper",
        "Bilinear 2xSharper",
        "Bilinear 3xSharper",
    ],
};

static GDI: Scaling = Scaling {
    setting: layered("Graphics.GDI.Scaling", 2),
    names: &[
        "None",
        "Linear Sharper",
        "Linear 2xSharper",
        "Linear + Sharpen",
        "BSA 2xSharper",
        "BSA + Sharpen",
        "Custom (not implemented yet)",
    ],
};

/// The game reads a number below 0 as "not chosen".
pub static OPENGL: Scaling = Scaling {
    setting: layered("Graphics.OpenGL.Scaling", -1),
    names: &[
        "None",
        "Linear",
        "Linear + Sharpen",
        "Hermite",
        "Cubic",
        "Lanczos",
        "BSA + Sharpen",
        "BSA + RCAS",
        "FSR",
        "FSR Heroic",
        // Here it is one: a second change of FSR (docs/hd-graphics.md).
        "Custom",
    ],
};

/// How the picture reaches the screen, `Graphics.v2.Mode`.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum Renderer {
    DirectDraw16Original,
    DirectDraw16,
    Resizable16,
    OpenGl16,
    DirectDraw32,
    Gdi32,
    OpenGl32,
}

impl Renderer {
    /// In the order of the list and of the numbers.
    pub const ALL: [Self; 7] = [
        Self::DirectDraw16Original,
        Self::DirectDraw16,
        Self::Resizable16,
        Self::OpenGl16,
        Self::DirectDraw32,
        Self::Gdi32,
        Self::OpenGl32,
    ];

    pub fn name(self) -> &'static str {
        match self {
            Self::DirectDraw16Original => "16-bit DirectDraw (original)",
            Self::DirectDraw16 => "16-bit DirectDraw",
            Self::Resizable16 => "16-bit DirectDraw (resizable)",
            Self::OpenGl16 => "16-bit OpenGL (resizable)",
            Self::DirectDraw32 => "32-bit DirectDraw",
            Self::Gdi32 => "32-bit GDI (resizable)",
            Self::OpenGl32 => "32-bit OpenGL (resizable)",
        }
    }

    pub fn number(self) -> i32 {
        self as i32
    }

    /// Any other number leaves the choice to the game, which takes this one.
    pub fn from_number(number: i32) -> Self {
        let place = usize::try_from(number).ok();
        let found = place.and_then(|place| Self::ALL.get(place));
        found.copied().unwrap_or(Self::Gdi32)
    }

    /// A resizable window scales the picture and covers the monitor in full
    /// screen. The others change the display mode.
    pub fn scaling(self) -> Option<&'static Scaling> {
        match self {
            Self::Resizable16 => Some(&WINDOW),
            Self::Gdi32 => Some(&GDI),
            Self::OpenGl16 | Self::OpenGl32 => Some(&OPENGL),
            Self::DirectDraw16Original | Self::DirectDraw16 | Self::DirectDraw32 => None,
        }
    }

    pub fn resizable(self) -> bool {
        self.scaling().is_some()
    }

    /// Only this one scales with the processors.
    pub fn threads(self) -> bool {
        self == Self::Gdi32
    }
}

/// The size of the game's screen, within what the game accepts.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct Size {
    width: i32,
    height: i32,
}

/// The rows of a screen whose size the game chooses.
const AUTOMATIC_ROWS: i32 = 664;

impl Size {
    pub const ORIGINAL: Self = Self {
        width: 800,
        height: 600,
    };
    const LARGEST: i32 = 4000;

    pub fn new(width: i32, height: i32) -> Option<Self> {
        let size = Self { width, height };
        (size == Self::nearest(width, height)).then_some(size)
    }

    pub fn nearest(width: i32, height: i32) -> Self {
        Self {
            width: width.clamp(Self::ORIGINAL.width, Self::LARGEST),
            height: height.clamp(Self::ORIGINAL.height, Self::LARGEST),
        }
    }

    /// What was typed: the first two numbers, whatever stands around them.
    pub fn parse(text: &str) -> Self {
        let mut numbers = text
            .split(|c: char| !c.is_ascii_digit())
            .filter(|part| !part.is_empty())
            .map(|part| part.parse().unwrap_or(Self::LARGEST));
        let mut next = || numbers.next().unwrap_or(0);
        Self::nearest(next(), next())
    }

    /// As many columns as the shape of the monitor gives for these rows.
    fn shaped(rows: i32, monitor: Monitor) -> Self {
        Self::nearest(monitor.width * rows / monitor.height, rows)
    }

    /// The size the game takes for itself (`InitScreenGeometry`).
    pub fn automatic(monitor: Monitor) -> Self {
        Self::shaped(AUTOMATIC_ROWS, monitor)
    }

    /// A screen that covers the monitor takes its shape.
    pub fn covering(self, monitor: Monitor) -> Self {
        if self.width > Self::ORIGINAL.width {
            Self::shaped(self.height, monitor)
        } else {
            self
        }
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
        write!(f, "{}x{}", self.width, self.height)
    }
}

/// The size of a monitor in pixels. Neither side is 0.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct Monitor {
    width: i32,
    height: i32,
}

impl Monitor {
    pub fn new(width: i32, height: i32) -> Option<Self> {
        (width > 0 && height > 0).then_some(Self { width, height })
    }

    /// The sizes in the list of a resizable window: eight steps from the
    /// automatic size to the monitor's, the monitor's, and 600 rows.
    pub fn sizes(self) -> Vec<Size> {
        let step = (self.height - AUTOMATIC_ROWS) / 9;
        let mut sizes: Vec<_> = (0..8)
            .map(|n| Size::shaped(AUTOMATIC_ROWS + n * step, self))
            .collect();
        sizes.push(Size::nearest(self.width, self.height));
        sizes.push(Size::shaped(Size::ORIGINAL.height, self));
        sizes.dedup();
        sizes
    }
}

/// The sizes in the list of a renderer that changes the display mode.
pub fn mode_sizes(modes: &[(u32, u32)]) -> Vec<Size> {
    let mut sizes = Vec::new();
    for &(width, height) in modes {
        let side = |n: u32| i32::try_from(n).unwrap_or(0);
        if let Some(size) = Size::new(side(width), side(height))
            && !sizes.contains(&size)
        {
            sizes.push(size);
        }
    }
    sizes
}

/// How many threads the list offers and a new installation takes.
pub fn processors() -> usize {
    std::thread::available_parallelism().map_or(1, |n| n.get().min(16))
}

#[cfg(test)]
mod tests {
    use super::*;

    fn monitor() -> Monitor {
        Monitor::new(1920, 1080).unwrap()
    }

    fn shown(sizes: &[Size]) -> Vec<String> {
        sizes.iter().map(Size::to_string).collect()
    }

    #[test]
    fn the_sizes_are_those_of_the_original_list() {
        // Read off HD's launcher on monitors of these two sizes.
        assert_eq!(
            shown(&monitor().sizes()),
            [
                "1180x664",
                "1262x710",
                "1344x756",
                "1425x802",
                "1507x848",
                "1589x894",
                "1671x940",
                "1752x986",
                "1920x1080",
                "1066x600"
            ]
        );
        assert_eq!(
            shown(&Monitor::new(1280, 1024).unwrap().sizes()),
            [
                "830x664",
                "880x704",
                "930x744",
                "980x784",
                "1030x824",
                "1080x864",
                "1130x904",
                "1180x944",
                "1280x1024",
                "800x600"
            ]
        );
    }

    #[test]
    fn a_typed_size_is_brought_into_range() {
        let typed = |text: &str| Size::parse(text).to_string();
        assert_eq!(typed("1024x768"), "1024x768");
        assert_eq!(typed(" 1024 * 768 px"), "1024x768");
        assert_eq!(typed("1x1"), "800x600");
        assert_eq!(typed("9999x"), "4000x600");
        assert_eq!(typed("99999999999x700"), "4000x700");
        assert_eq!(typed("words"), "800x600");
        assert_eq!(Size::new(1, 1), None);
        assert_eq!(Size::new(800, 4001), None);
    }

    #[test]
    fn a_covering_screen_takes_the_monitors_shape() {
        let size = |w, h| Size::new(w, h).unwrap();
        assert_eq!(size(1024, 768).covering(monitor()), size(1365, 768));
        assert_eq!(Size::ORIGINAL.covering(monitor()), Size::ORIGINAL);
        let tall = Monitor::new(1080, 1920).unwrap();
        assert_eq!(Size::automatic(tall), size(800, 664));
        assert_eq!(Size::automatic(monitor()), size(1180, 664));
    }

    #[test]
    fn display_modes_are_listed_once() {
        let modes = [(640, 480), (1920, 1080), (1024, 768), (1920, 1080)];
        assert_eq!(shown(&mode_sizes(&modes)), ["1920x1080", "1024x768"]);
    }

    #[test]
    fn renderers_have_the_games_numbers() {
        for (place, renderer) in Renderer::ALL.into_iter().enumerate() {
            assert_eq!(renderer.number(), place as i32);
            assert_eq!(Renderer::from_number(place as i32), renderer);
        }
        assert_eq!(Renderer::from_number(-1), Renderer::Gdi32);
        assert_eq!(Renderer::from_number(7), Renderer::Gdi32);
        assert_eq!(Monitor::new(0, 5), None);
    }
}
