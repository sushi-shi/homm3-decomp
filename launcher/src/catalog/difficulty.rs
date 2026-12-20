//! Difficulty Mod options share one integer per module. Keep each field’s
//! bit range alongside its controls so a change preserves neighboring fields.

use super::{FlagGroup, Setting};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Input {
    Choices(&'static [&'static str]),
    Count(i32),
    BattleExperience,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Field {
    pub label: &'static str,
    pub input: Input,
    mask: i32,
}

impl Field {
    pub fn read(self, value: i32) -> i32 {
        (value & self.mask) >> self.mask.trailing_zeros()
    }

    pub fn write(self, value: i32, choice: i32) -> i32 {
        (value & !self.mask) | ((choice << self.mask.trailing_zeros()) & self.mask)
    }

    fn accepts(self, value: i32) -> bool {
        let n = self.read(value);
        match self.input {
            Input::Choices(labels) => n < labels.len() as i32,
            Input::Count(max) => n <= max,
            Input::BattleExperience => (1..=20).contains(&n),
        }
    }
}

pub(super) fn accepts(value: i32, fields: &[Field], groups: &[FlagGroup]) -> bool {
    let mut supported = groups.iter().fold(0, |mask, group| mask | group.mask());
    for field in fields {
        if !field.accepts(value) {
            return false;
        }
        supported |= field.mask;
    }
    value & !supported == 0
}

pub(super) const AI: Setting = Setting::Difficulty {
    fields: &[
        Field {
            label: "AI level",
            input: Input::Choices(&["Off", "Easy", "Normal", "Hard", "Extreme", "Insane"]),
            mask: 7,
        },
        Field {
            label: "First payday (0 means day one)",
            input: Input::Count(511),
            mask: 511 << 11,
        },
        Field {
            label: "Day to raise AI by one level (0 turns this off)",
            input: Input::Count(511),
            mask: 511 << 20,
        },
    ],
    groups: &[
        FlagGroup {
            label: "AI heroes",
            values: &[
                (1 << 3, "Recover battle losses"),
                (1 << 5, "Give heroes a spellbook and spells"),
                (1 << 6, "Replace Dimension Door with Fly"),
                (1 << 7, "Equip artifacts"),
                (1 << 8, "Hell mode from day 20"),
            ],
        },
        FlagGroup {
            label: "Armies and Commanders",
            values: &[
                (1 << 4, "Increase starting armies and town recruits"),
                (
                    1 << 9,
                    "Scale neutral Commanders to the attacking Commander",
                ),
                (1 << 10, "Give AI forces the neutral starting stat bonus"),
            ],
        },
    ],
};

pub(super) const GUARD_COMMANDERS: i32 = 1 << 7;
pub(super) const GUARD_ABILITIES: i32 = 7 << 18;

pub(super) const GUARDS: Setting = Setting::Difficulty {
    fields: &[
        Field {
            label: "Growth cap above 4,000",
            input: Input::Choices(&["Stage 1", "Stage 2", "Stage 3", "Stage 4"]),
            mask: 3 << 13,
        },
        Field {
            label: "Random buffs per neutral stack",
            input: Input::Count(4),
            mask: 7 << 15,
        },
        Field {
            label: "Random abilities per neutral stack",
            input: Input::Count(4),
            mask: GUARD_ABILITIES,
        },
        Field {
            label: "Final battle experience",
            input: Input::BattleExperience,
            mask: 31 << 21,
        },
    ],
    groups: &[
        FlagGroup {
            label: "Neutral growth",
            values: &[
                (1, "Double weekly growth"),
                (1 << 1, "Grow low-tier stacks faster"),
                (1 << 2, "Allow growth beyond 4,000 creatures"),
                (1 << 6, "Upgrade neutral troops each week"),
            ],
        },
        FlagGroup {
            label: "At map start",
            values: &[
                (1 << 3, "Double starting stack sizes"),
                (1 << 8, "Promote a random selection of neutral stacks"),
                (1 << 9, "Add troops to creature banks"),
            ],
        },
        FlagGroup {
            label: "Neutral encounters",
            values: &[
                (1 << 4, "Make Karmic battles tougher"),
                (1 << 5, "Give neutral armies a random leader"),
                (GUARD_COMMANDERS, "Allow neutral Commanders"),
                (1 << 11, "Prevent neutrals from casting buffs"),
                (1 << 12, "Grant extra battle rewards"),
            ],
        },
        FlagGroup {
            label: "AI experience",
            values: &[
                (1 << 10, "Scale AI stack experience"),
                (
                    1 << 26,
                    "Apply the battle experience percentage to AI heroes",
                ),
            ],
        },
    ],
};
