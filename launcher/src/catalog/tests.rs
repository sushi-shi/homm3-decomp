use super::*;
use std::fs;
use std::process::Command;

const ASSETS: [Asset; 4] = Asset::ALL;
const HEADER: &str = "ERA-LUAU-1 2147483648\n";

fn entry(id: &str, value: i32) -> (String, i32) {
    (id.into(), value)
}

fn fixture(ids: &[&str]) -> Catalog {
    let scripts = ids
        .iter()
        .map(|id| modules::script(id, 1, b"--!strict\n"))
        .collect();
    Catalog::from_scripts(42, scripts)
}

fn module(id: &str, default: i32, body: &str) -> String {
    format!("mod {id} {default} {}\n{body}", body.len())
}

#[test]
fn byte_counted_pack_hides_libraries_and_preserves_order() {
    let source = "--!strict\r\n-- Château\n--@setting -5\nmod impostor 1 9\n--!strict";
    let pack = format!(
        "{HEADER}lib support 1 9\n--!strict{}{}",
        module("third_party", -5, source),
        module("es_hero_limit", 7, "--!strict\n")
    );
    let c = pack::parse(pack.as_bytes()).unwrap();
    assert_eq!(c.schema, 2147483648);
    assert_eq!(c.scripts.len(), 2);
    assert_eq!(c.scripts[0].id, "third_party");
    assert_eq!(c.scripts[0].description, "Château");
    assert_eq!(c.scripts[1].default, 7);
    let mut profile = vec![];
    c.enable(&mut profile, "es_hero_limit").unwrap();
    c.enable(&mut profile, "third_party").unwrap();
    assert!(c.enable(&mut profile, "support").is_err());
    assert_eq!(
        c.config(&profile, &[]).unwrap(),
        "es_hero_limit 7\nthird_party -5\n"
    );
}

#[test]
fn invalid_index_and_truncations_are_rejected() {
    let valid = format!("{HEADER}{}", module("first", 1, "--!strict\nreturn {}\n"));
    for n in 0..valid.len() {
        assert!(
            pack::parse(&valid.as_bytes()[..n]).is_err(),
            "truncation at {n}"
        );
    }
    for bad in [
        "lib first 1 9\n--!strict",
        "mod x 1 0\n",
        "mod x 1 1048577\n",
        "mod x 2147483648 9\n--!strict",
        "mod x -2147483649 9\n--!strict",
        "mod x 1 9 extra\n--!strict",
        "script x 1 9\n--!strict",
        "mod ../x 1 9\n--!strict",
        "mod X 1 9\n--!strict",
        "mod x 1 10\n--!strict",
        "mod x 1 9\nreturn {}",
    ] {
        assert!(
            pack::parse(format!("{valid}{bad}").as_bytes()).is_err(),
            "{bad}"
        );
    }
    for header in [
        "",
        "ERA-LUAU-2 42\n",
        "ERA-LUAU-1 -1\n",
        "ERA-LUAU-1 042\n",
        "ERA-LUAU-1 4294967296\n",
        "ERA-LUAU-1 42\r\n",
    ] {
        let bytes = format!("{header}mod x 1 9\n--!strict");
        assert!(pack::parse(bytes.as_bytes()).is_err());
    }
    let too_long = format!("{valid}{}", module(&"a".repeat(65), 1, "--!strict"));
    assert!(pack::parse(too_long.as_bytes()).is_err());
    assert!(pack::parse(b"ERA-LUAU-1 7\nlib x 1 9\n--!strict").is_err());
}

#[test]
fn limits_include_libraries_and_allow_maximum_profile() {
    let mut largest = HEADER.to_owned();
    for i in 0..512 {
        largest.push_str(&module(&format!("item_{i:059}"), i32::MIN, "--!strict\n"));
    }
    let c = pack::parse(largest.as_bytes()).unwrap();
    let all: Selection = c.scripts.iter().map(|s| entry(&s.id, s.default)).collect();
    let text = c.config(&all, &[]).unwrap();
    assert_eq!(text.lines().count(), 512);
    assert!(text.len() <= 64 * 1024);
    largest.push_str("lib extra 1 9\n--!strict");
    assert!(pack::parse(largest.as_bytes()).is_err());
    assert!(pack::parse(&vec![0; 24 * 1024 * 1024 + 1]).is_err());
}

#[test]
fn setting_controls_enforce_bounds_choices_and_unknown_bits() {
    let c = fixture(&[
        "es_hero_limit",
        "wog_commanders",
        "wog_build_twice",
        "wog_cheat_menu",
        "trainer_tile_hint",
        "wog_espionage",
        "wog_garrisons",
        "wog_skill_text",
        "wog_week_of_monsters",
        "wog_mithril",
        "wog_rebalanced_factions",
        "es_letting_go",
        "quick_savings",
    ]);
    for (id, lo, hi) in [
        ("es_hero_limit", 1, 8),
        ("es_letting_go", -1, 1000),
        ("wog_build_twice", 0, 1),
        ("wog_cheat_menu", 0, 1),
        ("trainer_tile_hint", 0, 1),
        ("wog_espionage", 0, 1),
        ("wog_garrisons", 0, 3),
        ("wog_skill_text", 0, 1),
        ("wog_mithril", 0, 7),
        ("wog_rebalanced_factions", 0, 7),
        ("wog_week_of_monsters", 0, 31),
        ("quick_savings", 1, 1),
    ] {
        for value in (lo - 2)..=(hi + 2) {
            assert_eq!(
                c.config(&vec![entry(id, value)], &ASSETS).is_ok(),
                (lo..=hi).contains(&value),
                "{id} {value}"
            );
        }
    }
    for value in -1..=7 {
        assert_eq!(
            c.config(&vec![entry("wog_commanders", value)], &ASSETS)
                .is_ok(),
            matches!(value, 0 | 1 | 6)
        );
    }
}

#[test]
fn map_rules_preserve_legacy_modes_and_reject_unknown_bits() {
    use map_rules::Mode;

    let c = fixture(&["wog_map_rules", "es_battle_experience"]);
    let config = |value| c.config(&vec![entry("wog_map_rules", value)], &[]);
    for bit in 0..32 {
        assert_eq!(config(1 << bit).is_ok(), bit < 24, "bit {bit}");
    }
    let both = (1 << 21) | (1 << 22);
    assert_eq!(Mode::from_setting(both), Mode::RandomPair);
    assert_eq!(config(both).unwrap(), format!("wog_map_rules {both}\n"));
    for flags in [0, 1, 1 << 20, (1 << 21) - 1, 1 << 23, (1 << 23) | 37] {
        for (mode, expected) in [
            (Mode::Fixed, 0),
            (Mode::Prompt, 1 << 21),
            (Mode::RandomPair, 1 << 22),
        ] {
            let value = mode.apply(flags | both);
            assert_eq!(value, expected | flags);
            assert_eq!(Mode::from_setting(value), mode);
        }
    }
    let mut profile = vec![entry("wog_map_rules", (1 << 14) | (1 << 20))];
    assert!(c.check(&profile, &[]).is_empty());
    assert_eq!(c.advice(&profile, &[]).len(), 2);
    c.enable(&mut profile, "es_battle_experience").unwrap();
    assert!(c.advice(&profile, &[Asset::Wog]).is_empty());
}

#[test]
fn map_option_flags_cover_the_pack_bits_without_aliases() {
    let c = source_catalog();
    for (id, default, width, minimum) in [
        ("wog_spell_bans", 63488, 16, 0),
        ("wog_artifact_bans", 0, 26, 0),
        ("wog_neutral_towns", 511, 9, 1),
        ("wog_hero_bars", 3, 2, 0),
        ("wog_message_settings", 0, 4, 0),
        ("wog_neutral_units", 15, 4, 0),
        ("wog_world", 127, 10, 0),
    ] {
        let script = c.get(id).unwrap();
        assert_eq!(script.default, default, "{id}");
        let Setting::Flags { groups, .. } = script.setting else {
            panic!("Missing flags for {id}");
        };
        let mut used = 0;
        for group in groups {
            for &(mask, label) in group.values {
                assert!(!label.trim().is_empty());
                assert_eq!(mask.count_ones(), 1, "{label}");
                assert_eq!(mask & used, 0, "{label}");
                used |= mask;
            }
        }
        assert_eq!(used, (1 << width) - 1);
        for n in [-1, 0, 1, default, used, used + 1] {
            let config = c.config(&vec![entry(id, n)], &[]);
            assert_eq!(config.is_ok(), (minimum..=used).contains(&n), "{id} {n}");
        }
    }
}

#[test]
fn map_option_advice_resolves_after_settings_change() {
    let c = source_catalog();
    for (id, problematic, fixed, mut selected) in [
        (
            "wog_artifact_bans",
            1 << 20,
            0,
            vec![
                entry("wog_map_rules", 1 << 20),
                entry("es_battle_experience", 1),
            ],
        ),
        (
            "wog_message_settings",
            4,
            0,
            vec![entry("wog_quick_combat", 1)],
        ),
        ("wog_spell_bans", 1, 1 | (1 << 11), vec![]),
    ] {
        selected.insert(0, entry(id, problematic));
        assert!(c.check(&selected, &[]).is_empty());
        assert_eq!(c.advice(&selected, &[]).len(), 1, "{id}");
        selected[0].1 = fixed;
        assert!(c.advice(&selected, &[]).is_empty(), "{id}");
    }
    let upgrades = vec![
        entry("es_additional_upgrades", 1),
        entry("wog_extended_upgrades", 1),
    ];
    assert!(c.check(&upgrades, &[]).is_empty());
    assert_eq!(c.advice(&upgrades, &[]).len(), 1);
    let hidden = vec![
        entry("es_secondary_skills", 12),
        entry("wog_hidden_skills", 1),
    ];
    assert!(c.advice(&hidden, &[]).is_empty());
}

#[test]
fn human_ai_addons_keep_the_chosen_hero_rules_and_reject_unused_transfer_modes() {
    let main = "human_ai";
    let addons = [
        ("ai_artifacts", 1, 1),
        ("ai_behavior", 100, 100),
        ("ai_handicaps", 2, 2),
        ("ai_hiring", 0, 8),
        ("ai_troops", 0, 6),
    ];
    let mut pack = format!("{HEADER}{}", module(main, 3, "--!strict"));
    for (id, default, _) in addons {
        pack.push_str(&module(id, default, "--!strict"));
    }
    let c = pack::parse(pack.as_bytes()).unwrap();
    assert!(matches!(
        c.get(main).unwrap().setting,
        Setting::Flags { .. }
    ));
    for flags in -1..=4 {
        assert_eq!(
            c.config(&vec![entry(main, flags)], &[]).is_ok(),
            (0..=3).contains(&flags)
        );
    }

    let mut profile = vec![entry(main, 0)];
    for (id, default, high) in addons {
        let script = c.get(id).unwrap();
        assert_eq!(script.group, "Human AI");
        let mut single = c.with_enabled(&vec![], id).unwrap();
        assert_eq!(single, [entry(main, 3), entry(id, default)]);
        assert!(c.config(&vec![entry(id, default)], &[]).is_err());
        for value in -1..=high + 1 {
            single[1].1 = value;
            let allowed = match id {
                "ai_artifacts" => value == 1,
                "ai_troops" => matches!(value, 0..=2 | 4..=6),
                _ => (0..=high).contains(&value),
            };
            assert_eq!(c.config(&single, &[]).is_ok(), allowed, "{id} {value}");
        }
        c.enable(&mut profile, id).unwrap();
    }
    assert_eq!(c.get(main).unwrap().group, "Human AI");
    assert_eq!(profile[0], entry(main, 0));
    assert!(c.config(&profile, &[]).is_ok());
    c.disable(&mut profile, main);
    assert!(profile.is_empty());
}

#[test]
fn mixed_neutrals_loads_before_its_optional_preview_and_preserves_zero() {
    let c = source_catalog();
    let mix = "mixed_neutrals";
    let view = "mix_view";
    for id in [mix, view] {
        let script = c.get(id).unwrap();
        assert_eq!(script.group, "Mixed Neutrals");
        assert!(matches!(script.setting, Setting::Choice { .. }));
    }

    let mut profile = c.with_enabled(&vec![], view).unwrap();
    assert_eq!(profile, [entry(mix, 4), entry(view, 0)]);
    for stacks in -1..=5 {
        for preview in -1..=3 {
            profile[0].1 = stacks;
            profile[1].1 = preview;
            let config = c.config(&profile, &[]);
            assert_eq!(
                config.is_ok(),
                (0..=4).contains(&stacks) && (0..=2).contains(&preview)
            );
        }
    }

    let mut classic = vec![entry(mix, 0)];
    c.enable(&mut classic, view).unwrap();
    assert_eq!(
        c.config(&classic, &[]).unwrap(),
        "mixed_neutrals 0\nmix_view 0\n"
    );
    classic.swap(0, 1);
    assert!(c.config(&classic, &[]).is_err());
    c.disable(&mut classic, view);
    assert_eq!(classic, [entry(mix, 0)]);
    for scaling in ["wog_neutral_units", "difficulty_neutrals"] {
        let mut selected = c.with_enabled(&classic, scaling).unwrap();
        c.enable(&mut selected, view).unwrap();
        assert!(c.config(&selected, &[]).is_ok());
        c.disable(&mut selected, mix);
        assert_eq!(selected, [entry(scaling, c.get(scaling).unwrap().default)]);
    }
}

#[test]
fn game_enhancements_are_independent_and_allow_all_off_or_zero_radius() {
    let ids = [
        ("gem_settings", 511),
        ("gem_orders", 1),
        ("gem_monoliths", 1),
        ("gem_darkness", 2),
    ];
    let c = source_catalog();
    let mut profile = vec![];
    for (id, default) in ids {
        let script = c.get(id).unwrap();
        assert_eq!(script.group, "Game Enhancement Mod");
        let alone = c.with_enabled(&vec![], id).unwrap();
        assert_eq!(alone, [entry(id, default)]);
        assert!(c.config(&alone, &[]).is_ok());
        c.enable(&mut profile, id).unwrap();
    }
    assert_eq!(
        c.config(&profile, &[]).unwrap(),
        "gem_settings 511\ngem_orders 1\ngem_monoliths 1\ngem_darkness 2\n"
    );
    assert_eq!(c.advice(&profile, &[]).len(), 1);
    assert!(c.advice(&profile, &[Asset::Wog]).is_empty());

    let Setting::Flags { groups, minimum: 0 } = c.get("gem_settings").unwrap().setting else {
        panic!("Expected independent enhancement options");
    };
    let flags: Vec<_> = groups
        .iter()
        .flat_map(|group| group.values)
        .map(|(mask, _)| *mask)
        .collect();
    assert_eq!(flags, [1, 2, 4, 8, 16, 32, 64, 128, 256]);
    for (id, last) in [("gem_settings", 511), ("gem_darkness", 255)] {
        for value in -1..=last + 1 {
            let config = c.config(&vec![entry(id, value)], &[]);
            assert_eq!(config.is_ok(), (0..=last).contains(&value), "{id} {value}");
        }
    }
    for id in ["gem_orders", "gem_monoliths"] {
        assert!(matches!(c.get(id).unwrap().setting, Setting::Toggle));
    }
    c.disable(&mut profile, "gem_settings");
    assert_eq!(
        profile,
        [
            entry("gem_orders", 1),
            entry("gem_monoliths", 1),
            entry("gem_darkness", 2)
        ]
    );
}

#[test]
fn enhancement_modules_have_searchable_sources_and_work_in_isolation() {
    let c = source_catalog();
    for (id, original) in [
        ("gem_fixes", "gem_fixes.erm"),
        ("gem_hints", "gem_extra_hints.erm"),
        ("gem_hota", "gem_hota.erm"),
        ("gem_scripts", "gem_scripts.erm"),
        ("gem_spell_research", "gem_spell_research.erm"),
        ("gem_town", "gem_town_menu.erm"),
    ] {
        let script = c.get(id).unwrap();
        assert_eq!(script.group, "Game Enhancement Mod");
        assert_eq!(script.setting, Setting::Toggle);
        assert!(script.sources.iter().any(|path| path.ends_with(original)));
        let selected = c.with_enabled(&vec![], id).unwrap();
        assert_eq!(selected, [entry(id, 1)]);
        assert_eq!(c.config(&selected, &[]).unwrap(), format!("{id} 1\n"));
    }
    assert!(c.get("advanced_classes").unwrap().sources.len() > 1);
    assert!(c.get("chronicles").unwrap().sources.len() > 4);
    for library in ["gem_core", "gem_functions", "gem_april"] {
        assert!(c.get(library).is_none());
    }
}

#[test]
fn enhancement_advice_respects_installed_sprites_commands_and_profile_switches() {
    let c = source_catalog();
    let sprites = vec![entry("gem_hota", 1)];
    assert!(c.advice(&sprites, &[])[0].contains("gem_hota.pac"));
    assert!(c.advice(&sprites, &[Asset::GemHota]).is_empty());

    let menu = vec![entry("gem_town", 1)];
    assert!(c.advice(&menu, &[])[0].contains("town menu"));
    for id in [
        "gem_spell_research",
        "gem_settings",
        "gem_scripts",
        "advanced_classes",
    ] {
        let with_command = c.with_enabled(&menu, id).unwrap();
        assert!(c.advice(&with_command, &[]).is_empty(), "{id}");
    }
    for (id, mask) in [("gem_spell_research", 2), ("gem_hints", 64 | 128 | 256)] {
        let mut selected = vec![entry(id, 1)];
        assert!(c.advice(&selected, &[]).is_empty());
        for flags in 0..512 {
            selected.truncate(1);
            selected.push(entry("gem_settings", flags));
            assert_eq!(
                c.advice(&selected, &[]).is_empty(),
                flags & mask != 0,
                "{id} {flags}"
            );
        }
    }
}

#[test]
fn difficulty_mod_defaults_and_neutral_scaling_are_independent() {
    let mut pack = HEADER.to_owned();
    for (id, default) in [
        ("difficulty_ai", 138),
        ("difficulty_guards", 20_979_712),
        ("difficulty_neutrals", 2),
        ("wog_neutral_units", 15),
    ] {
        pack.push_str(&module(id, default, "--!strict"));
    }
    let c = pack::parse(pack.as_bytes()).unwrap();
    let mut profile = vec![];
    for id in ["difficulty_ai", "difficulty_guards"] {
        assert_eq!(c.get(id).unwrap().group, "Difficulty Mod");
        let alone = c.with_enabled(&vec![], id).unwrap();
        assert_eq!(alone.len(), 1);
        assert!(c.config(&alone, &[]).is_ok());
        c.enable(&mut profile, id).unwrap();
    }
    assert_eq!(
        c.config(&profile, &[]).unwrap(),
        "difficulty_ai 138\ndifficulty_guards 20979712\n"
    );
    profile[0].1 = 0;
    profile[1].1 |= (1 << 9) | (1 << 26);
    for id in ["difficulty_neutrals", "wog_neutral_units"] {
        let mut with_scaling = c.with_enabled(&profile, id).unwrap();
        assert!(c.config(&with_scaling, &[]).is_ok());
        c.disable(&mut with_scaling, id);
        assert_eq!(with_scaling, profile);
    }
    c.disable(&mut profile, "difficulty_guards");
    assert_eq!(c.config(&profile, &[]).unwrap(), "difficulty_ai 0\n");
}

#[test]
fn difficulty_guard_advice_only_requests_assets_for_the_chosen_options() {
    let c = source_catalog();
    let mut profile = c.with_enabled(&vec![], "difficulty_guards").unwrap();
    assert!(c.advice(&profile, &[]).is_empty());
    profile[0].1 |= (1 << 7) | (3 << 18);
    assert!(c.config(&profile, &[]).is_ok());
    assert_eq!(c.advice(&profile, &[]).len(), 2);
    assert!(c.advice(&profile, &[Asset::Wog])[0].contains("Stack experience"));
    c.enable(&mut profile, "es_battle_experience").unwrap();
    assert!(c.advice(&profile, &[])[0].contains("hmm35wog.pac"));
    assert!(c.advice(&profile, &[Asset::Wog]).is_empty());
}

#[test]
fn difficulty_mod_fields_reject_reserved_values_and_preserve_neighboring_bits() {
    // Each row gives the bit offset, width, minimum, maximum and raw default.
    let ai = [(0, 3, 0, 5, 2), (11, 9, 0, 511, 0), (20, 9, 0, 511, 0)];
    let guards = [
        (13, 2, 0, 3, 1),
        (15, 3, 0, 4, 0),
        (18, 3, 0, 4, 0),
        (21, 5, 1, 20, 10),
    ];
    for (control, default, flags, width, expected) in [
        (difficulty::AI, 138, 0xff << 3, 29, ai.as_slice()),
        (
            difficulty::GUARDS,
            20_979_712,
            0x1fff | (1 << 26),
            27,
            guards.as_slice(),
        ),
    ] {
        let Setting::Difficulty { fields, groups } = control else {
            panic!("Expected Difficulty Mod controls");
        };
        let mut options = 0;
        for &(mask, label) in groups.iter().flat_map(|group| group.values) {
            assert_eq!(mask.count_ones(), 1, "{label}");
            assert_eq!(options & mask, 0, "{label}");
            options |= mask;
        }
        assert_eq!(options, flags);
        assert_eq!(fields.len(), expected.len());
        let mut base = default | flags;
        for (field, &(shift, bits, min, max, initial)) in fields.iter().zip(expected) {
            assert_eq!(field.read(default), initial, "{}", field.label);
            let mask = ((1 << bits) - 1) << shift;
            for raw in 0..(1 << bits) {
                let value = field.write(base, raw);
                assert_eq!(value, (base & !mask) | (raw << shift));
                assert_eq!(field.read(value), raw);
                assert_eq!(field.write(value, field.read(base)), base);
                assert_eq!(
                    control.accepts(value, default),
                    (min..=max).contains(&raw),
                    "{} = {raw}",
                    field.label
                );
            }
            base = field.write(base, max);
        }
        // Every checkbox combination must work alongside the maximum field values.
        let mut subset = flags;
        loop {
            let value = (base & !flags) | subset;
            assert!(control.accepts(value, default), "{value}");
            if subset == 0 {
                break;
            }
            subset = (subset - 1) & flags;
        }
        for invalid in [-1, default | (1 << width), i32::MAX] {
            assert!(!control.accepts(invalid, default));
        }
    }
}

#[test]
fn neutral_difficulty_keeps_the_level_options_and_bonus_independent() {
    let c = source_catalog();
    let id = "difficulty_neutrals";
    assert_eq!(c.get(id).unwrap().default, 2);
    for value in -1..=4096 {
        let valid = (0..=10).contains(&(value >> 7)) && value & 7 < 7;
        assert_eq!(
            c.config(&vec![entry(id, value)], &[]).is_ok(),
            valid,
            "{value}"
        );
        if valid {
            let level = neutral::level(value);
            let bonus = neutral::bonus(value);
            let modified = neutral::with_level(value, 6 - level);
            assert_eq!(modified & !7, value & !7);
            assert_eq!(neutral::level(modified), 6 - level);
            let modified = neutral::with_bonus(value, 10 - bonus);
            assert_eq!(modified & 127, value & 127);
            assert_eq!(neutral::bonus(modified), 10 - bonus);
        }
    }
    let mut both = vec![entry(id, 2), entry("wog_neutral_units", 15)];
    for _ in 0..2 {
        assert!(c.config(&both, &ASSETS).is_err());
        let mut active = vec![both[0].clone()];
        assert!(c.enable(&mut active, &both[1].0).is_err());
        assert_eq!(active, both[..1]);
        both.reverse();
    }
}

#[test]
fn world_changes_share_only_the_building_rate_and_need_assets_per_option() {
    let c = source_catalog();
    for bit in 0..10 {
        let mut selected = vec![entry("wog_world", 1 << bit)];
        assert!(c.config(&selected, &[]).is_ok());
        let expansion = matches!(bit, 0..=2 | 4..=6);
        assert_eq!(c.advice(&selected, &[]).len(), usize::from(expansion));
        assert!(c.advice(&selected, &ASSETS).is_empty());
        selected.push(entry("wogify", 0));
        assert_eq!(c.advice(&selected, &ASSETS).len(), usize::from(bit < 3));
        selected[1].1 = 1;
        assert!(c.advice(&selected, &ASSETS).is_empty());
    }
}

#[test]
fn custom_training_adds_its_prerequisites_and_preserves_a_chosen_level() {
    let c = source_catalog();
    let ranks = entry("es_battle_experience", 1);
    let mut training = vec![ranks.clone(), entry(ARMY_TRAINING, 2)];
    for level in 0..=8 {
        training[1].1 = level;
        assert_eq!(c.config(&training, &[]).is_ok(), (1..=7).contains(&level));
    }
    training[1].1 = 2;
    for (id, default) in TRAINING_RATES.into_iter().zip([100, 10, 50, 100]) {
        let mut selected = c.with_enabled(&vec![], id).unwrap();
        assert_eq!(
            selected,
            [
                ranks.clone(),
                entry(ARMY_TRAINING, CUSTOM),
                entry(id, default)
            ]
        );
        assert!(c.advice(&selected, &[]).is_empty());
        for rate in [-1, 0, default, 10000, 10001] {
            selected[2].1 = rate;
            assert_eq!(
                c.config(&selected, &[]).is_ok(),
                (0..=10000).contains(&rate),
                "{id} {rate}"
            );
        }
        c.enable(&mut training, id).unwrap();
        assert_eq!(training[1].1, 2);
        assert!(c.config(&training, &[]).is_ok());
        assert_eq!(c.advice(&training, &[]).len(), 1);
    }
    training[1].1 = CUSTOM;
    assert!(c.advice(&training, &[]).is_empty());
    c.disable(&mut training, ARMY_TRAINING);
    assert_eq!(training, [ranks]);
}

#[test]
fn trainer_uses_tile_hints_without_requiring_optional_companions() {
    let c = fixture(&[
        "trainer",
        "trainer_tile_hint",
        "trainer_battlefield",
        "wog_cheat_menu",
        "wog_henchmen",
        "wog_commanders",
    ]);
    for id in ["trainer", "trainer_tile_hint", "trainer_battlefield"] {
        assert_eq!(c.get(id).unwrap().group, "TrainerX");
        assert!(
            Preset::ALL
                .into_iter()
                .all(|preset| !preset.modules().contains(&id))
        );
    }
    let fresh = c.with_enabled(&vec![], "trainer").unwrap();
    assert_eq!(
        c.config(&fresh, &[]).unwrap(),
        "trainer_tile_hint 1\ntrainer 1\n"
    );
    let mut hints_off = vec![entry("trainer_tile_hint", 0)];
    c.enable(&mut hints_off, "trainer").unwrap();
    c.enable(&mut hints_off, "trainer_battlefield").unwrap();
    c.enable(&mut hints_off, "wog_cheat_menu").unwrap();
    assert_eq!(
        c.config(&hints_off, &[]).unwrap(),
        "trainer_tile_hint 0\ntrainer 1\ntrainer_battlefield 1\nwog_cheat_menu 1\n"
    );
    c.disable(&mut hints_off, "trainer_tile_hint");
    assert_eq!(
        hints_off,
        [entry("trainer_battlefield", 1), entry("wog_cheat_menu", 1)]
    );
    assert!(c.config(&hints_off, &[]).is_ok());

    let mut with_companions = fresh;
    c.enable(&mut with_companions, "wog_henchmen").unwrap();
    assert!(c.config(&with_companions, &[]).is_ok());
    c.enable(&mut with_companions, "wog_commanders").unwrap();
    assert!(c.config(&with_companions, &[]).is_err());
    assert!(c.config(&with_companions, &[Asset::Wog]).is_ok());
}

#[test]
fn dependencies_load_first_and_disable_transitively() {
    let mut c = fixture(&[
        "wog_commanders",
        "wog_commander_class",
        "new_script",
        "quick_savings",
    ]);
    c.scripts[2].requires.push("wog_commander_class".into());
    let mut active = vec![entry("quick_savings", 1), entry("new_script", 1)];
    assert!(c.config(&active, &ASSETS).is_err());
    c.enable(&mut active, "wog_commander_class").unwrap();
    assert_eq!(
        c.config(&active, &ASSETS).unwrap(),
        "quick_savings 1\nwog_commanders 1\nwog_commander_class 1\nnew_script 1\n"
    );
    active[1].1 = 6;
    let expected = active.clone();
    c.enable(&mut active, "new_script").unwrap();
    assert_eq!(active, expected);
    active.swap(1, 2);
    assert!(c.config(&active, &ASSETS).is_err());
    c.disable(&mut active, "wog_commanders");
    assert_eq!(active, vec![entry("quick_savings", 1)]);
}

#[test]
fn cycles_missing_scripts_and_conflicts_are_atomic() {
    let mut c = fixture(&[
        "a",
        "b",
        "wog_henchmen",
        "enhanced_henchmen",
        "difficulty_henchmen",
    ]);
    c.scripts[0].requires.push("b".into());
    c.scripts[1].requires.push("a".into());
    let mut selected = vec![entry("wog_henchmen", 1)];
    for id in ["a", "missing", "difficulty_henchmen"] {
        assert!(c.enable(&mut selected, id).is_err());
        assert_eq!(selected, vec![entry("wog_henchmen", 1)]);
    }
    c.scripts[1].requires = vec!["absent".into()];
    assert!(c.enable(&mut selected, "a").is_err());
    assert_eq!(selected, vec![entry("wog_henchmen", 1)]);
}

#[test]
fn war_machine_modes_are_exclusive_in_either_order() {
    let modes = [
        "wog_war_machines_1",
        "wog_war_machines_2",
        "wog_war_machines_3",
    ];
    let c = fixture(&[modes[0], modes[1], modes[2], "wog_field_hospital"]);
    for active in modes {
        let mut selected = vec![entry("wog_field_hospital", 1)];
        c.enable(&mut selected, active).unwrap();
        assert!(c.config(&selected, &[]).is_ok());
        let before = selected.clone();
        for other in modes {
            if active == other {
                continue;
            }
            assert!(c.enable(&mut selected, other).is_err());
            assert_eq!(selected, before);
            let mut imported = before.clone();
            imported.push(entry(other, 1));
            let errors = c.config(&imported, &[]).unwrap_err();
            assert_eq!(errors.len(), 1);
            for id in [active, other] {
                assert!(errors[0].contains(&c.get(id).unwrap().title));
            }
        }
    }
}

#[test]
fn shared_skill_effects_are_advisory_in_either_order() {
    for pair in [
        ["wog_eagle_eye_i", "es_elemental_suppression"],
        ["wog_eagle_eye_ii", "es_elemental_suppression"],
        ["wog_resistance_ii", "es_enhanced_resistance"],
    ] {
        let c = fixture(&pair);
        for [first, second] in [pair, [pair[1], pair[0]]] {
            let mut active = Vec::new();
            c.enable(&mut active, first).unwrap();
            assert!(c.advice(&active, &[]).is_empty());
            c.enable(&mut active, second).unwrap();
            assert!(c.config(&active, &[]).is_ok());
            let tips = c.advice(&active, &[]);
            assert_eq!(tips.len(), 1);
            for id in pair {
                assert!(tips[0].contains(&c.get(id).unwrap().title));
            }
        }
    }
}

#[test]
fn counterspells_prevent_eagle_eye_from_retiring_the_shared_skill() {
    let c = fixture(&[
        "wog_eagle_eye_i",
        "wog_eagle_eye_ii",
        "es_elemental_suppression",
    ]);
    let mut profile = vec![
        entry("es_elemental_suppression", 1),
        entry("wog_eagle_eye_ii", 1),
    ];
    let counters = c.advice(&profile, &[]);
    c.enable(&mut profile, "wog_eagle_eye_i").unwrap();
    assert_eq!(c.advice(&profile, &[]), counters);
    c.disable(&mut profile, "wog_eagle_eye_ii");
    assert_ne!(c.advice(&profile, &[]), counters);
}

#[test]
fn seeded_edits_keep_valid_order_and_roll_back_failures() {
    let c = fixture(&[
        "wog_henchmen",
        "enhanced_henchmen",
        "difficulty_henchmen",
        "es_custom_primary",
        "es_third_class",
        "wog_commanders",
        "wog_commander_witch_huts",
        "wog_commander_class",
        "es_battle_experience",
        "wog_basic_ranks",
        "wog_banner_orders",
        "wog_war_machines_1",
        "wog_war_machines_2",
        "wog_war_machines_3",
    ]);
    let mut seed = 2306_u32;
    let mut active = Vec::new();
    for _ in 0..2048 {
        seed = seed.wrapping_mul(1664525).wrapping_add(1013904223);
        let id = &c.scripts[(seed >> 8) as usize % c.scripts.len()].id;
        let before = active.clone();
        if seed & 3 == 0 {
            c.disable(&mut active, id);
            assert!(!active.iter().any(|(s, _)| s == id));
        } else if c.enable(&mut active, id).is_err() {
            assert_eq!(active, before);
        } else {
            assert!(active.iter().any(|(s, _)| s == id));
        }
        assert!(c.check(&active, &ASSETS).is_empty());
    }
}

#[test]
fn imported_profiles_cannot_inject_commands_or_bypass_conflicts() {
    let c = fixture(&["es_third_class", "es_custom_primary", "easy_cheats"]);
    for entries in [
        vec![entry("es_third_class", 20), entry("es_custom_primary", 1)],
        vec![entry("es_custom_primary", 1), entry("es_third_class", 20)],
        vec![entry("easy_cheats", 1), entry("easy_cheats", 1)],
        vec![entry("easy_cheats\nunknown", 1)],
        vec![entry("old_name", 1)],
    ] {
        assert!(c.config(&entries, &[]).is_err());
    }
}

#[test]
fn missing_required_assets_block_optional_assets_only_advise() {
    let c = fixture(&["wog_commanders", "es_remagic", "chronicles"]);
    let mut selected = vec![entry("chronicles", 1), entry("es_remagic", 1)];
    assert!(c.config(&selected, &[]).is_ok());
    assert_eq!(c.advice(&selected, &[]).len(), 2);
    assert!(c.advice(&selected, &ASSETS).is_empty());
    c.enable(&mut selected, "wog_commanders").unwrap();
    let errors = c.config(&selected, &[Asset::EraScripts]).unwrap_err();
    assert!(errors.iter().any(|e| e.contains("hmm35wog.pac")));
    assert!(c.config(&selected, &[Asset::Wog]).is_ok());
}

#[test]
fn pack_conflicts_apply_to_both_load_orders_and_imported_profiles() {
    let source = "--!strict\r\n--@setting 1\r\n--@disables a b  a missing active\r\n\
                  -- More rules\n\n\n\n\n\n--@disables b c";
    let mut pack = HEADER.to_owned();
    for (id, body) in [
        ("a", "--!strict"),
        ("active", source),
        ("b", "--!strict\n--@disables active\n"),
        ("c", "--!strict"),
    ] {
        pack.push_str(&module(id, 1, body));
    }
    let c = pack::parse(pack.as_bytes()).unwrap();
    assert_eq!(c.get("active").unwrap().conflicts, ["a", "b", "c"]);
    for other in ["a", "b", "c"] {
        assert_eq!(c.get(other).unwrap().conflicts, ["active"]);
        for [first, second] in [["active", other], [other, "active"]] {
            let mut selected = vec![entry(first, 1)];
            assert!(c.enable(&mut selected, second).is_err());
            assert_eq!(selected, [entry(first, 1)]);
            selected.push(entry(second, 1));
            assert_eq!(c.config(&selected, &[]).unwrap_err().len(), 1);
        }
    }
}

#[test]
fn only_complete_header_directives_can_add_conflicts() {
    let mut source = "--!strict\n--@disables early\n--@disablesx late\n--".to_owned();
    let partial = "\n--@disables cut";
    source.push_str(&"x".repeat(2048 - source.len() - partial.len()));
    source.push_str(partial);
    source.push_str("_off\n--@disables late\n");
    let mut pack = format!("{HEADER}{}", module("primary", 1, &source));
    for id in ["early", "cut", "cut_off", "late"] {
        pack.push_str(&module(id, 1, "--!strict"));
    }
    let c = pack::parse(pack.as_bytes()).unwrap();
    assert_eq!(c.get("primary").unwrap().conflicts, ["early"]);
}

fn advanced_pack(source: &str) -> Catalog {
    let mut pack = format!("{HEADER}{}", module("advanced_classes", 0, source));
    for (id, default) in [
        ("ac_ballista_blind", 1),
        ("ac_necromancy_limit", 1),
        ("ac_santa_guards", 1),
        ("ac_switching_actions", 1),
        ("es_battle_experience", 1),
        ("es_secondary_skills", 12),
        ("wog_commanders", 0),
        ("wog_commander_class", 1),
        ("wog_banner_orders", 1),
        (ARMY_TRAINING, 2),
    ] {
        pack.push_str(&module(id, default, "--!strict"));
    }
    pack::parse(pack.as_bytes()).unwrap()
}

#[test]
fn advanced_options_keep_the_core_enabled_and_leave_skill_slots_separate() {
    let c = advanced_pack("--!strict\n--@setting 0\n");
    let id = "advanced_classes";
    let script = c.get(id).unwrap();
    assert_eq!(script.group, "Advanced Classes");
    let Setting::Flags { minimum: 0, groups } = script.setting else {
        panic!("Expected independent class options");
    };
    let options = groups
        .iter()
        .flat_map(|group| group.values)
        .collect::<Vec<_>>();
    assert_eq!(options.len(), 9);
    for (bit, (mask, label)) in options.iter().enumerate() {
        assert_eq!(*mask, 1 << bit, "{label}");
    }
    let mut profile = c.with_enabled(&vec![], id).unwrap();
    assert_eq!(c.config(&profile, &[]).unwrap(), "advanced_classes 0\n");
    c.enable(&mut profile, "es_secondary_skills").unwrap();
    for flags in 0..512 {
        profile[0].1 = flags;
        assert_eq!(
            c.config(&profile, &[]).unwrap(),
            format!("advanced_classes {flags}\nes_secondary_skills 12\n")
        );
    }
    for flags in [-1, 512, i32::MAX] {
        assert!(c.config(&vec![entry(id, flags)], &[]).is_err());
    }
}

#[test]
fn advanced_preset_adds_compatible_rules_without_forcing_them_on_individual_scripts() {
    let c = advanced_pack("--!strict\n--@setting 0\n");
    let profile = c.preset(Preset::AdvancedClasses).unwrap();
    assert_eq!(
        profile,
        [
            entry("advanced_classes", 0),
            entry("ac_switching_actions", 1),
            entry("wog_commanders", 0),
            entry("es_battle_experience", 1),
            entry("wog_commander_class", 1),
            entry("wog_banner_orders", 1),
            entry(ARMY_TRAINING, 2),
        ]
    );
    assert!(c.config(&profile, &[Asset::Wog]).is_ok());
    assert!(c.config(&profile, &[]).is_err());
    for id in [
        "ac_switching_actions",
        "ac_ballista_blind",
        "ac_necromancy_limit",
        "ac_santa_guards",
    ] {
        let script = c.get(id).unwrap();
        assert_eq!(script.group, "Advanced Classes");
        assert_eq!(script.setting, Setting::Toggle);
        let single = c.with_enabled(&vec![], id).unwrap();
        assert_eq!(single, [entry(id, 1)]);
        assert!(c.config(&single, &[]).is_ok());
        assert_eq!(
            c.advice(&single, &[]).len(),
            usize::from(id == "ac_santa_guards")
        );
        assert!(c.advice(&single, &ASSETS).is_empty());
    }
}

#[test]
fn advanced_preset_skips_an_entire_branch_if_its_prerequisite_conflicts() {
    let c = advanced_pack("--!strict\n--@disables es_battle_experience wog_commander_class\n");
    let profile = c.preset(Preset::AdvancedClasses).unwrap();
    assert_eq!(
        profile,
        [
            entry("advanced_classes", 0),
            entry("ac_switching_actions", 1),
            entry("wog_commanders", 0),
        ]
    );
    assert!(c.config(&profile, &[Asset::Wog]).is_ok());
}

#[test]
fn presets_never_silently_drop_missing_scripts() {
    let c = fixture(&["advanced_classes"]);
    assert_eq!(
        c.config(&c.preset(Preset::Vanilla).unwrap(), &[]).unwrap(),
        ""
    );
    assert!(c.preset(Preset::WoG).is_err());
    assert!(c.preset(Preset::Era).is_err());
    assert_eq!(
        c.preset(Preset::AdvancedClasses).unwrap(),
        vec![entry("advanced_classes", 1)]
    );
    assert!(Catalog::default().preset(Preset::AdvancedClasses).is_err());
}

fn source_catalog() -> Catalog {
    let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("../era/scripts");
    let mut scripts = Vec::new();
    for file in fs::read_dir(root).unwrap() {
        let path = file.unwrap().path();
        if path.extension().is_none_or(|ext| ext != "luau") {
            continue;
        }
        let id = path.file_stem().unwrap().to_str().unwrap();
        let body = fs::read_to_string(&path).unwrap();
        if id == "api" || body.lines().take(3).any(|line| line == "--@library") {
            continue;
        }
        let default = body
            .lines()
            .find_map(|line| line.strip_prefix("--@setting "))
            .map_or(1, |n| n.trim().parse::<i32>().unwrap());
        scripts.push(modules::script(id, default, body.as_bytes()));
    }
    Catalog::from_scripts(0, scripts)
}

#[test]
fn era_preset_adds_game_enhancements_only_when_present_and_compatible() {
    let c = source_catalog();
    let mut older = c.clone();
    older
        .scripts
        .retain(|script| !script.id.starts_with("gem_"));
    let base = older.preset(Preset::Era).unwrap();
    let mut expected = base.clone();
    expected.extend([
        entry("gem_settings", 511),
        entry("gem_town", 1),
        entry("gem_scripts", 1),
        entry("gem_fixes", 1),
        entry("gem_hints", 1),
        entry("gem_spell_research", 1),
        entry("gem_monoliths", 1),
        entry("gem_orders", 1),
        entry("gem_hota", 1),
        entry("gem_darkness", 2),
    ]);
    assert_eq!(c.preset(Preset::Era).unwrap(), expected);
    // Hero sprites and Darkness Dragons have optional artwork.
    assert!(c.config(&expected, &[]).is_ok());
    assert!(c.config(&base, &[]).is_ok());
    for preset in [Preset::Vanilla, Preset::WoG, Preset::AdvancedClasses] {
        assert_eq!(c.preset(preset).unwrap(), older.preset(preset).unwrap());
    }

    older.scripts.extend([
        modules::script("gem_settings", 0, b"--!strict\n"),
        modules::script("gem_town", 1, b"--!strict\n--@disables es_medicine\n"),
        modules::script("gem_darkness", 4, b"--!strict\n"),
    ]);
    let partial = Catalog::from_scripts(0, older.scripts);
    let mut compatible = base;
    compatible.extend([entry("gem_settings", 0), entry("gem_darkness", 4)]);
    assert_eq!(partial.preset(Preset::Era).unwrap(), compatible);
    assert!(partial.config(&compatible, &[]).is_ok());
}

#[test]
fn wog_preset_uses_pack_defaults_and_keeps_zero_valued_options_enabled() {
    let c = source_catalog();
    let mut profile = c.preset(Preset::WoG).unwrap();
    assert!(profile.contains(&entry("wog_garrisons", 2)));
    assert!(profile.contains(&entry("wog_espionage", 0)));
    assert!(profile.contains(&entry("wog_skill_text", 0)));
    assert!(profile.contains(&entry("wog_world", 127)));
    assert!(profile.contains(&entry("wog_neutral_units", 15)));
    assert!(profile.contains(&entry(ARMY_TRAINING, 2)));
    for preset in Preset::ALL {
        assert!(!preset.modules().contains(&"wog_cheat_menu"));
        assert!(
            !TRAINING_RATES
                .iter()
                .any(|id| preset.modules().contains(id))
        );
    }
    assert!(!profile.iter().any(|(id, _)| id == "wog_map_rules"));
    assert_eq!(c.get("wog_map_rules").unwrap().default, 1 << 22);
    for id in [
        "wog_castle_upgrading",
        "wog_scouting_i",
        "wog_scouting_ii",
        "wog_eagle_eye_i",
        "wog_eagle_eye_ii",
    ] {
        assert!(profile.contains(&entry(id, 1)), "{id}");
    }
    let defaults = c.config(&profile, &[Asset::Wog]).unwrap();
    assert!(defaults.lines().any(|line| line == "wog_espionage 0"));
    for (id, value) in &mut profile {
        match id.as_str() {
            "wog_garrisons" => *value = 0,
            "wog_espionage" => *value = 1,
            _ => {}
        }
    }
    let custom = c.config(&profile, &[Asset::Wog]).unwrap();
    assert!(custom.lines().any(|line| line == "wog_garrisons 0"));
    assert!(custom.lines().any(|line| line == "wog_espionage 1"));
}

#[test]
fn checked_in_modules_have_consistent_metadata_and_resolvable_dependencies() {
    let c = source_catalog();
    for s in &c.scripts {
        assert!(
            descriptions::details(&s.id).is_some(),
            "No catalog description for {}",
            s.id
        );
        assert!(
            !matches!(
                s.setting,
                Setting::Range {
                    label: "Setting",
                    ..
                }
            ),
            "No setting controls for {}",
            s.id
        );
        assert!(
            !s.title.trim().is_empty() && !s.description.trim().is_empty(),
            "{}",
            s.id
        );
        if let Some(control) = modules::controls(&s.id) {
            assert_eq!(
                s.setting, control,
                "Default outside the launcher's control for {}",
                s.id
            );
        }
        for id in &s.conflicts {
            assert!(c.get(id).unwrap().conflicts.contains(&s.id), "{}", s.id);
        }
        let mut selected = vec![];
        c.enable(&mut selected, &s.id)
            .unwrap_or_else(|e| panic!("{} {e}", s.id));
        c.config(&selected, &ASSETS)
            .unwrap_or_else(|e| panic!("{} {e:?}", s.id));
    }
    for preset in Preset::ALL {
        if preset == Preset::AdvancedClasses && c.get("advanced_classes").is_none() {
            continue;
        }
        let selected = c.preset(preset).unwrap();
        let installed: &[Asset] = match preset {
            Preset::Vanilla => &[],
            Preset::WoG | Preset::AdvancedClasses => &[Asset::Wog],
            Preset::Era => &[Asset::Wog, Asset::GemHota],
        };
        assert!(c.check(&selected, installed).is_empty());
        assert!(c.advice(&selected, installed).is_empty());
        if preset == Preset::WoG {
            assert_eq!(
                c.config(&selected, installed).unwrap(),
                include_str!("../../../era/tests/wog.cfg"),
                "Keep the native and randomized tests on the launcher preset"
            );
        }
    }
}

#[test]
#[ignore = "Requires era.pack generated from the current Luau sources"]
fn installed_pack_matches_checked_in_catalog() {
    let pack = Path::new(env!("CARGO_MANIFEST_DIR")).join("../build/src/Game/era.pack");
    let installed = Catalog::read(&pack).unwrap();
    let sources = source_catalog();
    assert_eq!(installed.scripts.len(), sources.scripts.len());
    for script in &installed.scripts {
        let source = sources.get(&script.id).unwrap();
        assert_eq!(script.default, source.default, "{}", script.id);
        assert_eq!(script.setting, source.setting, "{}", script.id);
        assert!(descriptions::details(&script.id).is_some(), "{}", script.id);
        let selected = installed.with_enabled(&vec![], &script.id).unwrap();
        assert!(
            installed.check(&selected, &ASSETS).is_empty(),
            "{}",
            script.id
        );
    }
    eprintln!(
        "Verified {} playable scripts in era.pack",
        installed.scripts.len()
    );
}

#[test]
#[ignore = "Requires a matching era.pack and the native EraSpec build"]
fn runtime_accepts_profiles_from_the_installed_pack() {
    let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("../build");
    let pack = root.join("src/Game/era.pack");
    let spec = root
        .join("runtime")
        .join(format!("EraSpec{}", std::env::consts::EXE_SUFFIX));
    let c = Catalog::read(&pack).unwrap();
    let mut profiles = vec![];
    for preset in Preset::ALL {
        if preset == Preset::AdvancedClasses && c.get("advanced_classes").is_none() {
            continue;
        }
        profiles.push(c.preset(preset).unwrap());
    }
    // Exercise independent editors and Difficulty Mod settings without companions.
    for id in [
        "trainer",
        "trainer_battlefield",
        "wog_cheat_menu",
        "difficulty_ai",
        "difficulty_guards",
    ] {
        if c.get(id).is_some() {
            let selected = c.with_enabled(&vec![], id).unwrap();
            assert!(c.check(&selected, &[]).is_empty());
            profiles.push(selected);
        }
    }
    // Prioritize uncovered scripts on each pass through the pack. An
    // incompatible script must load successfully in its own later profile.
    let mut remaining: BTreeSet<_> = c.scripts.iter().map(|s| s.id.as_str()).collect();
    while let Some(&next) = remaining.first() {
        let mut selected = vec![];
        c.enable(&mut selected, next).unwrap();
        for id in remaining
            .iter()
            .copied()
            .chain(c.scripts.iter().map(|s| s.id.as_str()))
        {
            let _ = c.enable(&mut selected, id);
        }
        for (id, _) in &selected {
            remaining.remove(id.as_str());
        }
        profiles.push(selected);
    }
    let binary = std::env::current_exe().unwrap();
    let mut failures = vec![];
    for selected in profiles {
        let text = c.config(&selected, &ASSETS).unwrap();
        let scratch = tempfile::Builder::new()
            .prefix("eraspec-")
            .suffix(".cfg")
            .tempfile_in(binary.parent().unwrap())
            .unwrap()
            .into_temp_path();
        fs::write(&scratch, &text).unwrap();
        let result = Command::new(&spec)
            .arg(&pack)
            .arg(&scratch)
            .arg(if text.is_empty() { "disabled" } else { "load" })
            .output()
            .unwrap();
        if !result.status.success() {
            // Keep the exact failing load order next to the test executable
            // so that a runtime developer can replay it directly in EraSpec.
            let profile = scratch.keep().unwrap();
            failures.push(format!(
                "{} enabled scripts in {}\n{}{}",
                selected.len(),
                profile.display(),
                String::from_utf8_lossy(&result.stdout),
                String::from_utf8_lossy(&result.stderr),
            ));
        }
    }
    assert!(failures.is_empty(), "{}", failures.join("\n"));
}
