//! Profile bits consumed by wog_map_rules. The game stores the resulting
//! selection in the save separately from the picker and announcement bits.

pub const RULES: [&str; 21] = [
    "Ground flyers and prevent retaliation",
    "Reverse creature speeds",
    "Halve troop prices on Sundays",
    "Heroes leave Magic Plains behind",
    "All creatures strike twice",
    "Hero armies grow by 4% daily",
    "Extra troops in dwellings",
    "Start with at least 5,000 experience",
    "Double original map artifacts",
    "Perpetual darkness",
    "Double hero movement",
    "Mines change every week",
    "Revisit training sites each month",
    "One Capitol per town",
    "Upgrade elite troops to level eight",
    "An artifact per level",
    "Rogue ambushes",
    "All creatures have breath attacks",
    "Shooters trade shooting for 50% more health",
    "Grail in every town on maps without Conflux",
    "Warlord’s Banners at town gates",
];

pub const ALL: i32 = (1 << RULES.len()) - 1;
pub const ELITE_UPGRADE: i32 = 1 << 14;
pub const TOWN_BANNERS: i32 = 1 << 20;
pub const ANNOUNCE: i32 = 1 << 23;
pub const ANNOUNCE_LABEL: &str = "Announce rules at map start";
const MODE_MASK: i32 = Mode::Prompt as i32 | Mode::RandomPair as i32;
pub const VALID: i32 = ALL | MODE_MASK | ANNOUNCE;

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Mode {
    Fixed = 0,
    Prompt = 1 << 21,
    RandomPair = 1 << 22,
}

impl Mode {
    pub const OPTIONS: [(Self, &'static str); 3] = [
        (Self::Fixed, "Fixed"),
        (Self::Prompt, "Prompt"),
        (Self::RandomPair, "Random pair"),
    ];

    pub fn from_setting(value: i32) -> Self {
        // Imported profiles may set both bits. The game draws before asking.
        if value & Self::RandomPair as i32 != 0 {
            Self::RandomPair
        } else if value & Self::Prompt as i32 != 0 {
            Self::Prompt
        } else {
            Self::Fixed
        }
    }

    pub fn apply(self, value: i32) -> i32 {
        (value & !MODE_MASK) | self as i32
    }
}
