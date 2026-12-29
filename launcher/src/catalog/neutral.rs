//! The Difficulty Mod packs the common level into bits 0–2, four options into
//! bits 3–6 and the starting bonus into bits 7–10. Three presets may leave the
//! common level. Each of them stores its own level plus one, zero follows.

pub const LEVELS: [&str; 7] = [
    "Base", "Easy", "Normal", "Hard", "Extreme", "Insane", "Insane I",
];
pub const OPTIONS: [(i32, &str); 4] = [
    (1 << 3, "Make neutral troops more aggressive"),
    (1 << 4, "Vary starting stack sizes"),
    (1 << 5, "Grant speed bonuses later in the game"),
    (1 << 6, "Apply combat scaling to AI armies"),
];
pub const MAX_BONUS: i32 = 10;

/// A preset that can have a level of its own.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Preset {
    pub label: &'static str,
    /// From level zero upwards.
    pub levels: &'static [&'static str],
    shift: u32,
    width: u32,
}

pub const PRESETS: [Preset; 3] = [
    Preset {
        label: "Combat scaling over time",
        levels: &[
            "Off", "42 days", "28 days", "21 days", "14 days", "7 days", "3 days", "1 day",
        ],
        shift: 11,
        width: 4,
    },
    Preset {
        label: "Stack experience over time",
        levels: &[
            "Off", "7 days", "5 days", "4 days", "3 days", "1 day", "Rank 10",
        ],
        shift: 15,
        width: 3,
    },
    Preset {
        label: "Guards of banks, mines and towns",
        levels: &["+10%", "+13%", "+15%", "+20%", "+25%", "+30%"],
        shift: 18,
        width: 3,
    },
];

impl Preset {
    fn mask(self) -> i32 {
        ((1 << self.width) - 1) << self.shift
    }

    /// Zero follows the common level, any other number is a level plus one.
    pub fn read(self, value: i32) -> i32 {
        (value & self.mask()) >> self.shift
    }

    pub fn write(self, value: i32, choice: i32) -> i32 {
        (value & !self.mask()) | (choice << self.shift)
    }

    fn accepts(self, value: i32) -> bool {
        self.read(value) <= self.levels.len() as i32
    }
}

pub fn level(value: i32) -> i32 {
    value & 7
}

pub fn bonus(value: i32) -> i32 {
    (value >> 7) & 15
}

pub fn accepts(value: i32) -> bool {
    (0..1 << 21).contains(&value)
        && level(value) < LEVELS.len() as i32
        && bonus(value) <= MAX_BONUS
        && PRESETS.iter().all(|preset| preset.accepts(value))
}

pub fn with_level(value: i32, index: i32) -> i32 {
    (value & !7) | index
}

pub fn with_bonus(value: i32, points: i32) -> i32 {
    (value & !(15 << 7)) | (points << 7)
}
