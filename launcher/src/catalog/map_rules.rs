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
const UNMARKED: i32 = 1 << 24;
const MODE_MASK: i32 = Mode::Prompt as i32 | Mode::RandomPair as i32 | UNMARKED;
pub const VALID: i32 = ALL | MODE_MASK | ANNOUNCE;

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Mode {
    Fixed = 0,
    Prompt = 1 << 21,
    RandomPair = 1 << 22,
    /// The picker opens without the checked rules.
    EmptyPrompt = (1 << 21) | (1 << 24),
    /// The checked rules do not limit the draw.
    AnyPair = (1 << 22) | (1 << 24),
}

impl Mode {
    pub const OPTIONS: [(Self, &'static str); 5] = [
        (Self::Fixed, "Fixed"),
        (Self::Prompt, "Prompt"),
        (Self::EmptyPrompt, "Empty prompt"),
        (Self::RandomPair, "Random pair"),
        (Self::AnyPair, "Any random pair"),
    ];

    pub fn from_setting(value: i32) -> Self {
        // Imported profiles may set both bits. The game draws before asking.
        let set = |bits: i32| value & bits != 0;
        match (set(1 << 22), set(1 << 21), set(UNMARKED)) {
            (true, _, false) => Self::RandomPair,
            (true, _, true) => Self::AnyPair,
            (false, true, false) => Self::Prompt,
            (false, true, true) => Self::EmptyPrompt,
            (false, false, _) => Self::Fixed,
        }
    }

    pub fn apply(self, value: i32) -> i32 {
        (value & !MODE_MASK) | self as i32
    }
}
