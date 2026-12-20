use super::{Asset, Script, Setting, descriptions::details};

// Members of a group replace the same rule. A profile can select at most
// one, regardless of which script is enabled first.
const EXCLUSIVE: &[&[&str]] = &[
    &["wog_henchmen", "enhanced_henchmen"],
    &["es_custom_primary", "es_third_class"],
    &[
        "wog_war_machines_1",
        "wog_war_machines_2",
        "wog_war_machines_3",
    ],
];

/// The file remains authoritative for availability and the default setting.
pub(super) fn script(id: &str, default: i32, source: &[u8]) -> Script {
    let (group, short) = family(id);
    let comments = String::from_utf8_lossy(&source[..source.len().min(2048)]);
    let (title, description) = match details(id) {
        Some((title, description)) => (title.to_owned(), description.to_owned()),
        None => {
            let mut words = if short.trim_matches('_').is_empty() {
                id.into()
            } else {
                short.replace('_', " ")
            };
            if let Some(first) = words.get_mut(..1) {
                first.make_ascii_uppercase();
            }
            let description = comments
                .lines()
                .take(6)
                .find_map(|s| s.strip_prefix("-- "))
                .unwrap_or("This script comes from the installed pack.")
                .chars()
                .take(220)
                .collect();
            (words, description)
        }
    };
    let requires = match id {
        "wog_basic_ranks" | "wog_seventh_experience" | "wog_banner_orders" => {
            vec!["es_battle_experience".into()]
        }
        "wog_commander_class"
        | "wog_commander_sanctuary"
        | "wog_commander_witch_huts"
        | "wog_enhanced_commanders" => vec!["wog_commanders".into()],
        "difficulty_henchmen" => vec!["enhanced_henchmen".into()],
        _ => vec![],
    };
    let conflicts = EXCLUSIVE
        .iter()
        .filter(|group| group.contains(&id))
        .flat_map(|group| group.iter().copied())
        .filter(|&other| other != id)
        .map(str::to_owned)
        .collect();
    let assets = match id {
        "es_buckler"
        | "wog_commanders"
        | "wog_metamorphs"
        | "wog_neutral_town"
        | "wog_rampart_dragons"
        | "wog_commander_gear"
        | "wog_banner_orders"
        | "wog_basic_ranks" => vec![Asset::Wog],
        _ => vec![],
    };
    let setting = controls(id)
        .filter(|s| s.accepts(default, default))
        .unwrap_or_else(|| {
            if default != 1
                || source
                    .split(|&b| b == b'\n')
                    .any(|line| line.starts_with(b"--@setting "))
            {
                Setting::Range {
                    label: "Setting",
                    min: i32::MIN,
                    max: i32::MAX,
                }
            } else {
                Setting::Toggle
            }
        });
    Script {
        id: id.into(),
        title,
        description,
        group: group.into(),
        default,
        setting,
        requires,
        conflicts,
        assets,
    }
}

// The Market of Time has its own placement rule. Fishing works at regular wells.
pub(super) fn landmark(id: &str) -> bool {
    matches!(
        id,
        "wog_adventure_cave"
            | "wog_alms_house"
            | "wog_arcane_tower"
            | "wog_artificer"
            | "wog_battle_academy"
            | "wog_death_chamber"
            | "wog_emerald_tower"
            | "wog_forgotten_shrine"
            | "wog_junk_merchant"
            | "wog_living_skull"
            | "wog_magic_mushrooms"
            | "wog_mirror"
            | "wog_mysterious_dwelling"
            | "wog_palace_of_dreams"
            | "wog_potion_fountains"
            | "wog_school_of_wizardry"
            | "wog_summoning_stones"
            | "wog_transformation_altar"
    )
}

fn family(id: &str) -> (&'static str, &str) {
    for (prefix, name) in [
        ("es_", "ERA Scripts"),
        ("wog_", "WoG Scripts"),
        ("advanced_", "Advanced Classes"),
        ("ac_", "Advanced Classes"),
        ("difficulty_", "Difficulty Mod"),
        ("amer_", "Human AI"),
        ("gem_", "Game Enhancement"),
        ("mixed_", "Mixed Neutrals"),
        ("trainer_", "Trainer X"),
    ] {
        if let Some(short) = id.strip_prefix(prefix) {
            return (name, short);
        }
    }
    match id {
        "wogify" => ("WoG Scripts", id),
        "enhanced_henchmen" => ("Enhanced Henchmen", id),
        "chronicles" => ("Chronicles", id),
        "quick_savings" | "secondary_skills_scrolling" | "easy_cheats" => ("Utilities", id),
        _ => ("Other", id),
    }
}

pub(super) fn controls(id: &str) -> Option<Setting> {
    use Setting::{Choice, Flags, Range};
    Some(match id {
        "es_divest_dwellings" => Choice {
            label: "Level eight dwellings",
            values: &[(0, "Keep"), (1, "Allow release")],
        },
        "es_hero_limit" => Range {
            label: "Heroes per player",
            min: 1,
            max: 8,
        },
        "es_leadership" => Range {
            label: "Weekly growth per rank (%)",
            min: 0,
            max: 100,
        },
        "es_letting_go" => Range {
            label: "XP (%) or −1 for difficulty",
            min: -1,
            max: 1000,
        },
        "es_randomizer" => Choice {
            label: "Starting skills",
            values: &[
                (0, "Unchanged"),
                (1, "By specialty"),
                (2, "Include support skills"),
                (3, "Random group"),
            ],
        },
        "es_secondary_skills" => Range {
            label: "Skill slots",
            min: 8,
            max: 28,
        },
        "es_third_class" => Range {
            label: "Class skill chance (%)",
            min: 0,
            max: 100,
        },
        "wog_bank" => Choice {
            label: "Services",
            values: &[(0, "Transfers"), (1, "Transfers and loans")],
        },
        "wog_battlefields" => Choice {
            label: "Backdrop",
            values: &[(0, "By map tile"), (1, "Random")],
        },
        "wog_commanders" => Choice {
            label: "Recruitment",
            values: &[
                (0, "Hire for 1,000 gold"),
                (1, "Start with a commander"),
                (6, "Start with six skill slots"),
            ],
        },
        "wog_enhanced_commanders" => Choice {
            label: "Commander skills",
            values: &[(4, "Standard limit"), (6, "Six skills")],
        },
        "wog_espionage" => Choice {
            label: "Spy orders",
            values: &[
                (0, "Theft at Advanced, no sabotage"),
                (1, "Basic theft, Advanced sabotage"),
            ],
        },
        "wog_estates_ii" => Range {
            label: "Experience bonus rate (%)",
            min: 0,
            max: 100000,
        },
        "wog_garrisons" => Choice {
            label: "Garrison density",
            values: &[
                (0, "No new garrisons"),
                (1, "Sparse"),
                (2, "Standard"),
                (3, "Dense"),
            ],
        },
        "wog_karmic_battles" => Choice {
            label: "Guard strength",
            values: &[(1, "Normal"), (2, "Double")],
        },
        "wog_map_rules" => Setting::MapRules,
        "wog_mithril" => Flags {
            label: "Mithril options",
            values: &[
                (1, "Site upgrades"),
                (2, "Piles and campfires"),
                (4, "Mills and gardens"),
            ],
        },
        "wog_no_forts" => Choice {
            label: "Affected towns",
            values: &[(0, "All towns"), (1, "Except AI towns")],
        },
        "wog_random_hero" => Range {
            label: "Leader chance (%)",
            min: 0,
            max: 100,
        },
        "wog_rebalanced_factions" => Flags {
            label: "Faction changes",
            values: &[
                (1, "Creatures and upgrades"),
                (2, "Hero specialties, blessings and skills"),
                (4, "Starting armies and tavern recruits"),
            ],
        },
        "wog_skill_text" => Choice {
            label: "Descriptions",
            values: &[(0, "Normal"), (1, "Compact")],
        },
        "wog_transfer_owner" => Choice {
            label: "Dwellings",
            values: &[(0, "Exclude"), (1, "Include")],
        },
        "wog_week_of_monsters" => Flags {
            label: "Weekly effects",
            values: &[
                (1, "Resource piles"),
                (2, "Stationary guards"),
                (4, "Refugee camps"),
                (8, "Wandering guards"),
                (16, "Disable Warlord’s Banners"),
            ],
        },
        "wogify" => Range {
            label: "Replacement rate (%)",
            min: 0,
            max: 1000,
        },
        _ => return None,
    })
}
