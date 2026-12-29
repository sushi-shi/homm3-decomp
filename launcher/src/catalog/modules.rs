use std::{collections::BTreeMap, sync::LazyLock};

use super::{
    ARMY_TRAINING, Asset, CUSTOM, FlagGroup, Script, Setting, TRAINING_RATES,
    descriptions::details, difficulty,
};

// The inventory tracks upstream sources. Several source files can share one
// implementation, and a module supplied by another pack can have no entry.
fn source_files(id: &str) -> &'static [&'static str] {
    static FILES: LazyLock<BTreeMap<&str, Vec<&str>>> = LazyLock::new(|| {
        let inventory = include_str!(concat!(env!("CARGO_MANIFEST_DIR"), "/../era/ports.tsv"));
        let mut files = BTreeMap::<_, Vec<_>>::new();
        for row in inventory.lines().skip(1) {
            let mut columns = row.split('\t');
            if let (Some(path), Some(module)) = (columns.next(), columns.nth(2)) {
                files.entry(module).or_default().push(path);
            }
        }
        files
    });
    FILES.get(id).map_or(&[], Vec::as_slice)
}

/// The file remains authoritative for availability and the default setting.
pub(super) fn script(id: &str, default: i32, source: &[u8]) -> Script {
    let (group, short) = family(id);
    let header = &source[..source.len().min(2048)];
    let comments = String::from_utf8_lossy(header);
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
        "ai_artifacts" | "ai_behavior" | "ai_handicaps" | "ai_hiring" | "ai_troops" => {
            vec!["human_ai".into()]
        }
        "mix_view" => vec!["mixed_neutrals".into()],
        "trainer" => vec!["trainer_tile_hint".into()],
        _ => vec![],
    };
    // They run alone as well, as the options of the original do.
    let needs = match id {
        id if TRAINING_RATES.contains(&id) => vec![ARMY_TRAINING.into()],
        ARMY_TRAINING | "wog_basic_ranks" | "wog_seventh_experience" | "wog_banner_orders" => {
            vec!["es_battle_experience".into()]
        }
        "wog_commander_class"
        | "wog_commander_sanctuary"
        | "wog_commander_witch_huts"
        | "wog_enhanced_commanders" => vec!["wog_commanders".into()],
        "difficulty_henchmen" => vec!["enhanced_henchmen".into()],
        _ => vec![],
    };
    let mut disables: Vec<String> = Vec::new();
    let mut number = None;
    for line in comments.split_inclusive('\n') {
        // Never mistake an ID cut short by the header limit for another ID.
        if source.len() > header.len() && !line.ends_with('\n') {
            break;
        }
        if let Some(ids) = line.strip_prefix("--@disables ") {
            disables.extend(ids.split_ascii_whitespace().map(str::to_owned));
        } else if number.is_none()
            && let Some(field) = line.strip_prefix("--@number ")
        {
            // The VM reads one signed decimal number at the start of the field.
            let field = field.trim_start();
            let end = field
                .char_indices()
                .find(|&(i, ch)| !ch.is_ascii_digit() && !(i == 0 && matches!(ch, '+' | '-')))
                .map_or(field.len(), |(i, _)| i);
            number = Some(field[..end].parse().unwrap_or_default());
        }
    }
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
        sources: source_files(id),
        title,
        description,
        group: group.into(),
        default,
        number: number.unwrap_or_default(),
        setting,
        requires,
        needs,
        disables,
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
        ("ai_", "Human AI"),
        ("amer_", "Human AI"),
        ("gem_", "Game Enhancement Mod"),
        ("mix_", "Mixed Neutrals"),
        ("mixed_", "Mixed Neutrals"),
        ("trainer_", "TrainerX"),
    ] {
        if let Some(short) = id.strip_prefix(prefix) {
            return (name, short);
        }
    }
    match id {
        "human_ai" => ("Human AI", id),
        "trainer" => ("TrainerX", id),
        "wogify" => ("WoG Scripts", id),
        "enhanced_henchmen" => ("Enhanced Henchmen", id),
        "chronicles" => ("Chronicles", id),
        "quick_savings"
        | "secondary_skills_scrolling"
        | "ten_skills"
        | "random_wallpaper"
        | "easy_cheats" => ("Utilities", id),
        _ => ("Other", id),
    }
}

pub(super) const BAN_BANNERS: i32 = 1 << 20;
pub(super) const GEM_RESEARCH: i32 = 2;
pub(super) const GEM_ARTIFACT_HINTS: i32 = 64 | 128;
pub(super) const MUTE_COMBAT: i32 = 1 << 2;
pub(super) const NO_CHEATS: i32 = 1 << 12;
pub(super) const WORLD_BUILDINGS: i32 = 1 | 2 | 4 | 1024;
pub(super) const WORLD_EXPANSION: i32 = WORLD_BUILDINGS | 16 | 32 | 64;

pub(super) fn controls(id: &str) -> Option<Setting> {
    use Setting::{Choice, Flags, Range};
    Some(match id {
        "advanced_classes" => Flags {
            minimum: 0,
            groups: &[FlagGroup {
                label: "Class options",
                values: &[
                    (
                        1,
                        "Spell Trainer · train spells in battle at −25% magic strength",
                    ),
                    (
                        2,
                        "Easier classes · +1 class point at levels 20, 22, 25, 27 and 30",
                    ),
                    (4, "Alternative Necromancy · choose which undead to raise"),
                    (
                        8,
                        "Alternative spell duration · shorter spells at high Spell Power",
                    ),
                    (16, "Choose class manually once you have enough points"),
                    (
                        32,
                        "Berserker mode · lift class restrictions on skill upgrades",
                    ),
                    (64, "Restore normal Tactics deployment before combat"),
                    (128, "Weaker Commanders · inherit 25% of hero stats"),
                    (256, "Classic Diplomacy · let neutral troops offer to join"),
                    (512, "Classic pictures of the class skills"),
                ],
            }],
        },
        "ac_switching_actions"
        | "ac_santa_guards"
        | "ac_ballista_blind"
        | "ac_necromancy_limit" => Setting::Toggle,
        "ai_behavior" => Range {
            label: "Share of usual casualty recovery (%)",
            min: 0,
            max: 100,
        },
        "ai_handicaps" => Choice {
            label: "Refill mana",
            values: &[
                (0, "Never"),
                (1, "After neutral battles and at turn end"),
                (2, "After neutral battles only"),
            ],
        },
        "ai_hiring" => Range {
            label: "Roaming hero limit",
            min: 0,
            max: 8,
        },
        "ai_troops" => Choice {
            label: "Transfers and upgrades",
            values: &[
                (0, "Hidden only · match incoming troops"),
                (1, "Hidden only · free upgrades"),
                (2, "Hidden only · paid upgrades"),
                (4, "Visible too · match incoming troops"),
                (5, "Visible too · free upgrades"),
                (6, "Visible too · paid upgrades"),
            ],
        },
        "difficulty_ai" => difficulty::AI,
        "difficulty_guards" => difficulty::GUARDS,
        "difficulty_neutrals" => Setting::NeutralDifficulty,
        "es_battle_experience" => Choice {
            label: "Troops learn",
            values: &[
                (0, "After a battle, with their hero"),
                (1, "During a battle, by what they defeat"),
            ],
        },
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
        "gem_darkness" => Range {
            label: "Shroud radius (tiles)",
            min: 0,
            max: 255,
        },
        "gem_settings" => Flags {
            minimum: 0,
            groups: &[
                FlagGroup {
                    label: "Towns",
                    values: &[
                        (1, "Town upgrades · press A and click to upgrade troops"),
                        (GEM_RESEARCH, "Spell research · replace a Mage Guild spell"),
                    ],
                },
                FlagGroup {
                    label: "Battle",
                    values: &[
                        (4, "Stop Wait and Defend orders when the opponent acts"),
                        (8, "Ignore siege weapons during group orders"),
                        (16, "Open the allied hero screen on right-click"),
                        (32, "Open the enemy hero screen on right-click"),
                    ],
                },
                FlagGroup {
                    label: "Hints",
                    values: &[
                        (64, "Show primary skill bonuses on artifacts"),
                        (128, "List the parts of combination artifacts"),
                        (256, "Map object hints · stored but ignored by GEM"),
                    ],
                },
            ],
        },
        "human_ai" => Flags {
            minimum: 0,
            groups: &[FlagGroup {
                label: "Hero management",
                values: &[
                    (1, "Use lite mode on custom maps"),
                    (2, "Replace weak starting heroes"),
                ],
            }],
        },
        "mix_view" => Choice {
            label: "Right-click preview",
            values: &[
                (0, "Estimated original count"),
                (1, "Exact original count"),
                (2, "Exact mixed roster"),
            ],
        },
        "mixed_neutrals" => Choice {
            label: "Neutral army formation",
            values: &[
                (0, "Classic"),
                (1, "Few stacks"),
                (2, "Balanced"),
                (3, "Many stacks"),
                (4, "Custom"),
            ],
        },
        "trainer_tile_hint" => Choice {
            label: "Map tile hints at start",
            values: &[(1, "Start on"), (0, "Start off")],
        },
        ARMY_TRAINING => Choice {
            label: "Training level",
            values: &[
                (1, "None"),
                (2, "Easy"),
                (3, "Normal"),
                (4, "Hard"),
                (5, "Expert"),
                (6, "Impossible"),
                (CUSTOM, "Custom"),
            ],
        },
        id if TRAINING_RATES.contains(&id) => Range {
            label: if id == "wog_ai_base" {
                "Experience per turn"
            } else {
                "Experience share (%)"
            },
            min: 0,
            max: 10_000,
        },
        "wog_artifact_bans" => Flags {
            minimum: 0,
            groups: &[FlagGroup {
                label: "Artifact bans",
                values: &[
                    (1, "Boots of Levitation"),
                    (2, "Angel Wings"),
                    (4, "Tome of Air Magic"),
                    (1 << 3, "Tome of Earth Magic"),
                    (1 << 4, "Tome of Fire Magic"),
                    (1 << 5, "Tome of Water Magic"),
                    (1 << 6, "Spellbinder’s Hat"),
                    (1 << 7, "Sea Captain’s Hat"),
                    (1 << 8, "Recanter’s Cloak"),
                    (1 << 9, "Orb of Inhibition"),
                    (1 << 10, "Orb of Vulnerability"),
                    (1 << 11, "Necklace of Ocean Guidance"),
                    (1 << 12, "Shackles of War"),
                    (1 << 13, "Magic Wand (141)"),
                    (1 << 14, "Gold Tower Arrow (142)"),
                    (1 << 15, "Monster’s Power (143)"),
                    (1 << 16, "All commander artifacts"),
                    (1 << 17, "Slava’s Ring of Power"),
                    (1 << 18, "Vial of Dragon Blood"),
                    (1 << 19, "Armageddon’s Blade"),
                    (BAN_BANNERS, "Warlord’s Banner"),
                    (1 << 21, "Crimson Shield of Retribution"),
                    (
                        1 << 22,
                        "Components of the Barbarian Lord’s Axe of Ferocity",
                    ),
                    (1 << 23, "Dragonheart"),
                    (1 << 24, "Gate Key"),
                    (1 << 25, "Disable combination artifact assembly"),
                ],
            }],
        },
        "wog_bank" => Choice {
            label: "Services",
            values: &[(0, "Transfers"), (1, "Transfers and loans")],
        },
        "wog_battlefields" => Choice {
            label: "Backdrop",
            values: &[(0, "By map tile"), (1, "Random")],
        },
        "wog_build_twice" => Choice {
            label: "AI refund on the second building",
            values: &[(0, "None"), (1, "By difficulty")],
        },
        "wog_cheat_menu" => Choice {
            label: "Starting state",
            values: &[(1, "Active"), (0, "Dormant")],
        },
        "wog_commanders" => Choice {
            label: "Recruitment",
            values: &[
                (0, "Hire for 1,000 gold"),
                (1, "Start with a commander"),
                (6, "Start with six skill slots"),
                (7, "Hire for 1,000 gold, six skill slots"),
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
            label: "Garrison density at the first prompt",
            values: &[
                (0, "No garrisons"),
                (1, "A few garrisons"),
                (2, "Some garrisons"),
                (3, "Tons of garrisons"),
            ],
        },
        "wog_hero_bars" => Flags {
            minimum: 0,
            groups: &[FlagGroup {
                label: "Show exact values",
                values: &[(1, "Movement points"), (2, "Spell points")],
            }],
        },
        "wog_karmic_battles" => Choice {
            label: "Guard strength",
            values: &[(1, "Normal"), (2, "Double")],
        },
        "wog_map_rules" => Setting::MapRules,
        "wog_message_settings" => Flags {
            minimum: 0,
            groups: &[FlagGroup {
                label: "Mute notices",
                values: &[
                    (1, "Sorcery"),
                    (2, "Cards of Prophecy"),
                    (MUTE_COMBAT, "Quick Combat"),
                    (1 << 3, "Loan Bank"),
                ],
            }],
        },
        "wog_mithril" => Flags {
            minimum: 0,
            groups: &[FlagGroup {
                label: "Mithril options",
                values: &[
                    (1, "Site upgrades"),
                    (2, "Piles and campfires"),
                    (4, "Mills and gardens"),
                ],
            }],
        },
        "wog_neutral_towns" => Flags {
            minimum: 1,
            groups: &[FlagGroup {
                label: "Eligible factions",
                values: &[
                    (1, "Castle"),
                    (2, "Rampart"),
                    (4, "Tower"),
                    (1 << 3, "Inferno"),
                    (1 << 4, "Necropolis"),
                    (1 << 5, "Dungeon"),
                    (1 << 6, "Stronghold"),
                    (1 << 7, "Fortress"),
                    (1 << 8, "Conflux"),
                ],
            }],
        },
        "wog_neutral_units" => Flags {
            minimum: 0,
            groups: &[FlagGroup {
                label: "Neutral encounters",
                values: &[
                    (1, "Combat bonuses and spells for guards"),
                    (2, "Experience ranks for neutral defenders"),
                    (4, "Larger wandering armies"),
                    (8, "Reinforcements and replenished rewards"),
                ],
            }],
        },
        "wog_no_forts" => Choice {
            label: "Affected towns",
            values: &[(0, "All towns"), (1, "Except AI towns")],
        },
        // Commanders (options 3 and 6) have a separate script. ERA keeps the
        // original specialties of Nagash and Jeddite, but option 5 still
        // controls the cups in the hero window (era_curses.cpp).
        "wog_options" => Flags {
            minimum: 0,
            groups: &[
                FlagGroup {
                    label: "Towns and dwellings",
                    values: &[
                        (1, "Level 8 dwellings work like all others"),
                        (1 << 7, "Dwellings keep unsold creatures each week"),
                        (1 << 8, "Dwellings keep their guards each week"),
                        (1 << 4, "Heroes can demolish buildings of their towns"),
                        (1 << 1, "Arrow towers gain experience"),
                    ],
                },
                FlagGroup {
                    label: "Heroes",
                    values: &[
                        (1 << 5, "Show blessing and curse cups in the hero window"),
                        (1 << 2, "Leave troops on the map with Ctrl + right-click"),
                        (1 << 10, "Troops left on the map rejoin their owner"),
                        (
                            1 << 11,
                            "Leave artifacts on the map with Ctrl + right-click",
                        ),
                        (1 << 9, "Unite Grand Elves and Centaur Captains"),
                    ],
                },
                FlagGroup {
                    label: "Cheats",
                    values: &[(
                        NO_CHEATS,
                        "Disable cheat codes, cheat menus and the trainer",
                    )],
                },
            ],
        },
        "wog_random_hero" => Range {
            label: "Leader chance (%)",
            min: 0,
            max: 100,
        },
        "wog_rebalanced_factions" => Flags {
            minimum: 0,
            groups: &[FlagGroup {
                label: "Faction changes",
                values: &[
                    (1, "Creatures and upgrades"),
                    (2, "Hero specialties, blessings and skills"),
                    (4, "Starting armies and tavern recruits"),
                ],
            }],
        },
        "wog_skill_text" => Choice {
            label: "Descriptions",
            values: &[(0, "Normal"), (1, "Compact")],
        },
        "wog_spell_bans" => Flags {
            minimum: 0,
            groups: &[
                FlagGroup {
                    label: "Banned spells",
                    values: &[
                        (1, "Summon Boat"),
                        (2, "Water Walk"),
                        (4, "Town Portal"),
                        (1 << 3, "Dimension Door"),
                        (1 << 4, "Fly"),
                        (1 << 5, "Scuttle Boat"),
                        (1 << 6, "Visions"),
                        (1 << 7, "Armageddon"),
                        (1 << 8, "View Air"),
                        (1 << 9, "View Earth"),
                        (1 << 10, "Disguise"),
                    ],
                },
                FlagGroup {
                    label: "Restricted sources",
                    values: &[
                        (1 << 11, "Mage Guilds and Pyramids"),
                        (1 << 12, "Shrines"),
                        (1 << 13, "Scholars"),
                        (1 << 14, "Scrolls and Pandora’s Boxes"),
                        (1 << 15, "Heroes’ starting spells"),
                    ],
                },
            ],
        },
        "wog_transfer_owner" => Choice {
            label: "Dwellings",
            values: &[(0, "Exclude"), (1, "Include")],
        },
        "wog_week_of_monsters" => Flags {
            minimum: 0,
            groups: &[FlagGroup {
                label: "Weekly effects",
                values: &[
                    (1, "Resource piles"),
                    (2, "Stationary guards"),
                    (4, "Refugee camps"),
                    (1 << 3, "Wandering guards"),
                    (1 << 4, "Disable Warlord’s Banners"),
                ],
            }],
        },
        "wog_world" => Flags {
            minimum: 0,
            groups: &[
                FlagGroup {
                    label: "Map changes",
                    values: &[
                        (1, "WoG creature dwellings"),
                        (2, "Level eight dwellings"),
                        (4, "WoG creature banks"),
                        (8, "Replace Dragon Fly Hives"),
                        (16, "WoG wandering creatures"),
                        (32, "Wandering Ghosts"),
                        (64, "WoG artifacts and banner rewards"),
                        (128, "Special terrain on the surface"),
                        (256, "Trade spell scrolls for chests or gold"),
                        (512, "Announce map changes"),
                        (1 << 10, "Sphinxes"),
                    ],
                },
                FlagGroup {
                    label: "Left out",
                    values: &[(1 << 11, "Power Stones for commanders")],
                },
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
