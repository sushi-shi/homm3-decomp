//! The Difficulty Mod packs strength into bits 0–2, four options into
//! bits 3–6 and the starting bonus into bits 7–10.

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

pub fn level(value: i32) -> i32 {
    value & 7
}

pub fn bonus(value: i32) -> i32 {
    value >> 7
}

pub fn accepts(value: i32) -> bool {
    level(value) < LEVELS.len() as i32 && (0..=MAX_BONUS).contains(&bonus(value))
}

pub fn with_level(value: i32, index: i32) -> i32 {
    (value & !7) | index
}

pub fn with_bonus(value: i32, points: i32) -> i32 {
    (value & 127) | (points << 7)
}
