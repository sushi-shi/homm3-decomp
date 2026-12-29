use super::*;
use std::fs;
use std::process::Command;

const ASSETS: [Asset; Asset::ALL.len()] = Asset::ALL;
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
    let service = "--!strict\n--@builtin\nreturn {}";
    let pack = format!(
        "{HEADER}lib support 1 10\n--!strict\nlib service 1 {}\n{service}{}{}",
        service.len(),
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
    assert!(c.enable(&mut profile, "service").is_err());
    let forged = format!("{HEADER}{}", module("service", 1, service));
    assert!(pack::parse(forged.as_bytes()).is_err());
    assert_eq!(
        c.config(&profile, &[]).unwrap(),
        "es_hero_limit 7\nthird_party -5\n"
    );
}

#[test]
fn strict_directive_and_builtin_metadata_match_the_vm() {
    let base = format!("{HEADER}{}", module("first", 1, "--!strict\n"));
    for body in [
        "--!strict",
        "--!strictly\n",
        "--!strict\r",
        "--!strict\nreturn {}\0",
        "--!strict\n--@builtin extra\n",
        "--!strict\n-- a comment\n--@builtin\n",
        "--!strict\r\n--@builtin\r\n",
    ] {
        let bytes = format!("{base}{}", module("second", 1, body));
        assert!(pack::parse(bytes.as_bytes()).is_err(), "{body:?}");
    }
    let api = format!("{base}{}", module("api", 1, "--!strict\n"));
    assert!(pack::parse(api.as_bytes()).is_err());
    for (setting, body) in [
        (2, "--!strict\n--@builtin\n"),
        (1, "--!strict\n--@builtin\n--@setting 1\n"),
        (1, "--!strict\n--@builtin\n--@builtin\n"),
        (1, "--!strict\n--@library\n--@builtin\n"),
    ] {
        let bytes = format!("{base}lib service {setting} {}\n{body}", body.len());
        assert!(pack::parse(bytes.as_bytes()).is_err(), "{body:?}");
    }
    let service = "--!strict\r\n--@builtin\r\nreturn {}";
    let valid = format!("{base}lib service 1 {}\n{service}", service.len());
    assert_eq!(pack::parse(valid.as_bytes()).unwrap().scripts.len(), 1);
}

#[test]
fn custom_ranges_validate_defaults_and_reject_unusable_profiles() {
    let source = "--!strict\r\n--@setting 3\r\n--@range -5 5\r\n--@option -\r\n";
    let pack = format!("{HEADER}{}", module("custom", 3, source));
    let c = pack::parse(pack.as_bytes()).unwrap();
    for value in [-6, -5, 0, 5, 6] {
        let result = c.config(&vec![entry("custom", value)], &[]);
        assert_eq!(result.is_ok(), (-5..=5).contains(&value));
    }
    let mut stale = vec![entry("custom", 6)];
    let error = c.config(&stale, &[]).unwrap_err();
    assert!(error[0].contains("-5 through 5"));
    let replacement = module("replacement", 1, "--!strict\n--@disables custom\n");
    let replaced = pack::parse(format!("{pack}{replacement}").as_bytes()).unwrap();
    stale.push(entry("replacement", 1));
    assert_eq!(
        replaced.config(&stale, &[]).unwrap(),
        "custom 6\nreplacement 1\n"
    );
    for bounds in [
        "-5 5\n--@range 1 3",
        "0 +10",
        "0 1 2",
        "1 1",
        "4 6",
        "-2147483649 5",
        "0 2147483648",
    ] {
        let bad = format!("--!strict\n--@range {bounds}\n");
        let bytes = format!("{HEADER}{}", module("invalid", 3, &bad));
        assert!(pack::parse(bytes.as_bytes()).is_err(), "{bad:?}");
    }
    let lib = format!("{pack}lib service 3 {}\n{source}", source.len());
    assert!(pack::parse(lib.as_bytes()).is_err());

    let source = "--!strict\n--@range 0 2147483647\n";
    let bytes = format!("{HEADER}{}", module("muster", 75, source));
    let c = pack::parse(bytes.as_bytes()).unwrap();
    let setting = c.get("muster").unwrap().setting;
    assert!(!setting.accepts(-1, 75));
    assert!(setting.accepts(i32::MAX, 75));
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
        "lib first 1 10\n--!strict\n",
        "mod x 1 0\n",
        "mod x 1 1048577\n",
        "mod x 2147483648 10\n--!strict\n",
        "mod x -2147483649 10\n--!strict\n",
        "mod x 1 10 extra\n--!strict\n",
        "script x 1 10\n--!strict\n",
        "mod ../x 1 10\n--!strict\n",
        "mod X 1 10\n--!strict\n",
        "mod 2x 1 10\n--!strict\n",
        "mod contracts 1 10\n--!strict\n",
        "mod x 1 11\n--!strict\n",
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
        let bytes = format!("{header}mod x 1 10\n--!strict\n");
        assert!(pack::parse(bytes.as_bytes()).is_err());
    }
    let too_long = format!("{valid}{}", module(&"a".repeat(65), 1, "--!strict\n"));
    assert!(pack::parse(too_long.as_bytes()).is_err());
    assert!(pack::parse(b"ERA-LUAU-1 7\nlib x 1 10\n--!strict\n").is_err());
}

#[test]
fn limits_include_libraries_and_allow_maximum_profile() {
    let mut largest = HEADER.to_owned();
    for i in 0..512 {
        largest.push_str(&module(&format!("item_{i:059}"), i32::MIN, "--!strict\n"));
    }
    let overflow = format!("{largest}{}", module("extra", 1, "--!strict\n"));
    assert!(pack::parse(overflow.as_bytes()).is_err());
    for i in 0..512 {
        largest.push_str(&format!("lib support_{i} 1 10\n--!strict\n"));
    }
    let c = pack::parse(largest.as_bytes()).unwrap();
    let all: Selection = c.scripts.iter().map(|s| entry(&s.id, s.default)).collect();
    let text = c.config(&all, &[]).unwrap();
    assert_eq!(text.lines().count(), 512);
    assert!(text.len() <= 64 * 1024);
    largest.push_str("lib extra 1 10\n--!strict\n");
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
        "es_battle_experience",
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
        ("es_battle_experience", 0, 1),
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
    for value in -1..=8 {
        assert_eq!(
            c.config(&vec![entry("wog_commanders", value)], &ASSETS)
                .is_ok(),
            matches!(value, 0 | 1 | 6 | 7)
        );
    }
}

#[test]
fn map_rules_preserve_legacy_modes_and_reject_unknown_bits() {
    use map_rules::Mode;

    let c = fixture(&["wog_map_rules", "es_battle_experience"]);
    let config = |value| c.config(&vec![entry("wog_map_rules", value)], &[]);
    for bit in 0..32 {
        assert_eq!(config(1 << bit).is_ok(), bit < 25, "bit {bit}");
    }
    let both = (1 << 21) | (1 << 22);
    assert_eq!(Mode::from_setting(both), Mode::RandomPair);
    assert_eq!(config(both).unwrap(), format!("wog_map_rules {both}\n"));
    for flags in [0, 1, 1 << 20, (1 << 21) - 1, 1 << 23, (1 << 23) | 37] {
        for (mode, expected) in [
            (Mode::Fixed, 0),
            (Mode::Prompt, 1 << 21),
            (Mode::RandomPair, 1 << 22),
            (Mode::EmptyPrompt, (1 << 21) | (1 << 24)),
            (Mode::AnyPair, (1 << 22) | (1 << 24)),
        ] {
            let value = mode.apply(flags | both);
            assert_eq!(value, expected | flags);
            assert_eq!(Mode::from_setting(value), mode);
        }
    }
    let mut profile = vec![entry("wog_map_rules", (1 << 14) | (1 << 20))];
    assert!(c.check(&profile, &[]).is_empty());
    assert_eq!(c.advice(&profile, &[]).len(), 2);
    for mode in [Mode::AnyPair, Mode::EmptyPrompt] {
        let unmarked = vec![entry("wog_map_rules", mode.apply(profile[0].1))];
        assert!(c.advice(&unmarked, &[]).is_empty());
    }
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
        ("wog_world", 1151, 12, 0),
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
    let ten = vec![entry("ten_skills", 1), entry("es_secondary_skills", 10)];
    assert!(c.advice(&ten, &[Asset::TenSkills]).is_empty());
    assert!(c.advice(&ten, &[])[0].contains("10SSkills.pac"));
    let paper = vec![entry("random_wallpaper", 1)];
    assert!(c.advice(&paper, &[Asset::Wallpapers]).is_empty());
    assert!(c.advice(&paper, &[])[0].contains("rwm_png.zip"));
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
    let mut pack = format!("{HEADER}{}", module(main, 3, "--!strict\n"));
    for (id, default, _) in addons {
        pack.push_str(&module(id, default, "--!strict\n"));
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
    assert_eq!(c.advice(&profile, &[]).len(), 2);
    assert!(
        c.advice(&profile, &[Asset::Wog, Asset::GemInterface])
            .is_empty()
    );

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
    for id in ["gem_spell_research", "gem_settings", "gem_scripts"] {
        let independent = c.with_enabled(&menu, id).unwrap();
        assert!(
            c.advice(&independent, &ASSETS)[0].contains("town menu"),
            "{id}"
        );
    }
    let workshops = c.with_enabled(&menu, "advanced_classes").unwrap();
    assert!(c.advice(&workshops, &ASSETS).is_empty());
    for (id, mask) in [("gem_spell_research", 2), ("gem_hints", 64 | 128)] {
        let mut selected = vec![entry(id, 1)];
        assert!(c.advice(&selected, &[Asset::GemInterface]).is_empty());
        for flags in 0..512 {
            selected.truncate(1);
            selected.push(entry("gem_settings", flags));
            assert_eq!(
                c.advice(&selected, &[Asset::GemInterface]).is_empty(),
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
        ("difficulty_ai", 136),
        ("difficulty_guards", 20_979_712),
        ("difficulty_neutrals", 0),
        ("wog_neutral_units", 15),
    ] {
        pack.push_str(&module(id, default, "--!strict\n"));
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
        "difficulty_ai 136\ndifficulty_guards 20979712\n"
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
    assert!(c.advice(&profile, &[Asset::Difficulty]).is_empty());
    profile[0].1 |= (1 << 7) | (3 << 18);
    assert!(c.config(&profile, &[]).is_ok());
    assert!(c.advice(&profile, &[Asset::Difficulty])[0].contains("hmm35wog.pac"));
    assert!(
        c.advice(&profile, &[Asset::Wog, Asset::Difficulty])
            .is_empty()
    );
}

#[test]
fn difficulty_mod_fields_reject_reserved_values_and_preserve_neighboring_bits() {
    // Each row gives the bit offset, width, minimum, maximum and raw default.
    let ai = [(0, 3, 0, 5, 0), (11, 9, 0, 511, 0), (20, 9, 0, 511, 0)];
    let guards = [
        (13, 2, 0, 3, 1),
        (15, 3, 0, 4, 0),
        (18, 3, 0, 4, 0),
        (21, 5, 1, 20, 10),
    ];
    for (control, default, flags, width, expected) in [
        (difficulty::AI, 136, 0xff << 3, 29, ai.as_slice()),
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
    assert_eq!(c.get(id).unwrap().default, 0);
    for value in -1..=1 << 21 {
        let valid = (0..1 << 21).contains(&value)
            && value & 7 < 7
            && (value >> 7) & 15 <= 10
            && (value >> 11) & 15 <= 8
            && (value >> 18) & 7 <= 6;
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
            assert_eq!(modified & !(15 << 7), value & !(15 << 7));
            assert_eq!(neutral::bonus(modified), 10 - bonus);
        }
    }
    for preset in neutral::PRESETS {
        for choice in 0..=preset.levels.len() as i32 {
            let value = preset.write(10 << 7 | 3, choice);
            assert!(neutral::accepts(value), "{} {choice}", preset.label);
            assert_eq!(preset.read(value), choice);
            assert_eq!(value & 2047, 10 << 7 | 3);
        }
    }
    // The mod switches two options of WoG's own script on, so both stay usable.
    let both = vec![entry(id, 2), entry("wog_neutral_units", 15)];
    assert!(c.config(&both, &ASSETS).is_ok());
}

#[test]
fn world_changes_share_only_the_building_rate_and_need_assets_per_option() {
    let c = source_catalog();
    for bit in 0..11 {
        let mut selected = vec![entry("wog_world", 1 << bit)];
        assert!(c.config(&selected, &[]).is_ok());
        let expansion = matches!(bit, 0..=2 | 4..=6 | 10);
        assert_eq!(c.advice(&selected, &[]).len(), usize::from(expansion));
        assert!(c.advice(&selected, &ASSETS).is_empty());
        selected.push(entry("wogify", 0));
        assert_eq!(
            c.advice(&selected, &ASSETS).len(),
            usize::from(matches!(bit, 0..=2 | 10))
        );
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
fn wog_engine_flags_include_the_default_cups_and_guard_cheat_shortcuts() {
    let c = source_catalog();
    let script = c.get("wog_options").unwrap();
    assert_eq!(script.default, 3638);
    assert!(matches!(script.setting, Setting::Flags { .. }));
    let cups = 1 << 5;
    for bits in [
        0,
        cups,
        script.default,
        script.default & !cups,
        modules::NO_CHEATS,
    ] {
        assert!(c.config(&vec![entry("wog_options", bits)], &[]).is_ok());
    }
    for bit in [3, 6, 13] {
        assert!(
            c.config(&vec![entry("wog_options", 1 << bit)], &[])
                .is_err()
        );
    }
    for id in ["trainer", "trainer_battlefield", "wog_cheat_menu"] {
        let mut profile = vec![entry("wog_options", script.default)];
        c.enable(&mut profile, id).unwrap();
        assert!(c.advice(&profile, &ASSETS).is_empty());
        profile[0].1 |= modules::NO_CHEATS;
        assert!(c.config(&profile, &[]).is_ok());
        let advice = c.advice(&profile, &[]);
        assert_eq!(advice.len(), 1);
        assert!(advice[0].contains("cheat restriction"));
    }
}

#[test]
fn native_windows_share_one_tip_per_missing_archive() {
    let c = source_catalog();
    for (asset, ids) in [
        (
            Asset::EraScripts,
            &[
                "es_achievements",
                "es_third_class",
                "es_leprechaun_bank",
                "es_bounty_hunting",
                "es_nightly_scouting",
            ][..],
        ),
        (
            Asset::GemInterface,
            &["gem_spell_research", "gem_hints", "gem_settings"],
        ),
        (
            Asset::Difficulty,
            &["difficulty_guards", "difficulty_ai", "difficulty_neutrals"],
        ),
        (Asset::MixedNeutrals, &["mixed_neutrals"]),
        (Asset::Classes, &["advanced_classes"]),
        (Asset::Workshops, &["advanced_classes"]),
    ] {
        let installed: Vec<_> = ASSETS.into_iter().filter(|&a| a != asset).collect();
        let mut selected = vec![];
        for id in ids {
            let one = c.with_enabled(&vec![], id).unwrap();
            assert!(c.config(&one, &installed).is_ok(), "{id}");
            let tips = c.advice(&one, &installed);
            assert_eq!(tips.len(), 1, "{id}: {tips:?}");
            assert!(tips[0].contains(asset.title()), "{id}");
            c.enable(&mut selected, id).unwrap();
        }
        let tips = c.advice(&selected, &installed);
        assert_eq!(tips.len(), 1, "{asset:?}: {tips:?}");
        assert!(c.advice(&selected, &ASSETS).is_empty());
    }
}

#[test]
fn trainer_window_archives_are_separate_advisories() {
    let c = source_catalog();
    let mut profile = vec![entry("trainer_tile_hint", 0)];
    assert!(c.advice(&profile, &[]).is_empty());
    c.enable(&mut profile, "trainer").unwrap();
    c.enable(&mut profile, "trainer_battlefield").unwrap();
    assert!(c.config(&profile, &[]).is_ok());
    assert_eq!(c.advice(&profile, &[]).len(), 2);
    for (present, missing) in [
        (Asset::Trainer, "Custom_BF.pac"),
        (Asset::Battlefields, "Trainer.pac"),
    ] {
        let tips = c.advice(&profile, &[present]);
        assert_eq!(tips.len(), 1);
        assert!(tips[0].contains(missing));
    }
    assert!(
        c.advice(&profile, &[Asset::Trainer, Asset::Battlefields])
            .is_empty()
    );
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
                .filter(|&preset| preset != Preset::Released)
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
    assert!(c.config(&active, &ASSETS).is_ok());
    active.swap(1, 3);
    assert!(c.config(&active, &ASSETS).is_err());
    c.disable(&mut active, "wog_commanders");
    assert_eq!(active, vec![entry("quick_savings", 1)]);
}

#[test]
fn cycles_and_missing_scripts_are_atomic() {
    let mut c = fixture(&["a", "b", "c", "wog_henchmen"]);
    c.scripts[0].requires.push("b".into());
    c.scripts[1].requires.push("a".into());
    c.scripts[2].needs.push("absent".into());
    let mut selected = vec![entry("wog_henchmen", 1)];
    for id in ["a", "missing", "c"] {
        assert!(c.enable(&mut selected, id).is_err());
        assert_eq!(selected, vec![entry("wog_henchmen", 1)]);
    }
    c.scripts[1].requires = vec!["absent".into()];
    assert!(c.enable(&mut selected, "a").is_err());
    assert_eq!(selected, vec![entry("wog_henchmen", 1)]);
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
fn imported_profiles_cannot_inject_commands() {
    let c = fixture(&["easy_cheats"]);
    for entries in [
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
fn excluded_scripts_neither_require_assets_nor_provide_dependencies() {
    let c = source_catalog();
    let mut profile = vec![];
    for id in [
        "es_buckler",
        "es_remagic",
        "wog_magic_mushrooms",
        "advanced_classes",
    ] {
        c.enable(&mut profile, id).unwrap();
    }
    for _ in 0..2 {
        assert!(c.config(&profile, &[]).is_ok());
        let advice = c.advice(&profile, &[Asset::Classes, Asset::Workshops]);
        assert_eq!(advice.len(), 1);
        assert!(advice[0].starts_with("Advanced Classes turns off"));
        profile.reverse();
    }
    c.disable(&mut profile, "advanced_classes");
    assert!(c.config(&profile, &[]).is_err());
    assert!(
        c.advice(&profile, &[])
            .iter()
            .any(|tip| tip.contains("ERA Scripts.pac"))
    );

    let mut c = fixture(&[
        "human_ai",
        "ai_behavior",
        "trainer",
        "wog_basic_ranks",
        "es_battle_experience",
        "other",
    ]);
    c.scripts.last_mut().unwrap().disables = ["human_ai", "trainer", "es_battle_experience"]
        .map(String::from)
        .into();
    let selected: Selection = c.scripts.iter().map(|s| entry(&s.id, s.default)).collect();
    let errors = c.check(&selected, &ASSETS);
    assert_eq!(errors.len(), 1);
    assert!(errors[0].contains(&c.get("human_ai").unwrap().title));
    let advice = c.advice(&selected, &ASSETS);
    assert_eq!(advice.len(), 2);
    assert!(
        advice
            .iter()
            .any(|tip| tip.contains("has no effect without"))
    );
}

#[test]
fn combining_war_machine_rules_warns_about_additive_healing_and_shared_counters() {
    let c = source_catalog();
    for flags in 0_u32..8 {
        let mut profile = vec![];
        for bit in 0..3 {
            if flags & (1 << bit) != 0 {
                c.enable(&mut profile, &format!("wog_war_machines_{}", bit + 1))
                    .unwrap();
            }
        }
        assert!(c.config(&profile, &[]).is_ok());
        let tips = c.advice(&profile, &[]);
        let count = flags.count_ones();
        assert_eq!(
            tips.iter()
                .any(|s| s.contains(&format!("up to {count} times"))),
            count > 1
        );
        assert_eq!(
            tips.iter().any(|s| s.contains("share counters")),
            flags & 5 == 5
        );
        c.enable(&mut profile, "advanced_classes").unwrap();
        let tips = c.advice(&profile, &[Asset::Classes, Asset::Workshops]);
        assert_eq!(tips.len(), usize::from(flags != 0));
        assert!(tips.iter().all(|tip| tip.contains("turns off")));
    }
}

#[test]
fn scripts_that_do_not_run_and_scripts_without_effect_are_advisory() {
    let mut pack = HEADER.to_owned();
    for (id, body) in [
        ("a", "--!strict\n"),
        ("active", "--!strict\n--@disables a missing active a\n"),
        ("wog_basic_ranks", "--!strict\n"),
        ("es_battle_experience", "--!strict\n"),
    ] {
        pack.push_str(&module(id, 1, body));
    }
    let c = pack::parse(pack.as_bytes()).unwrap();
    assert_eq!(c.get("active").unwrap().disables, ["a"]);
    assert!(c.get("a").unwrap().disables.is_empty());
    for [first, second] in [["active", "a"], ["a", "active"]] {
        let mut selected = Vec::new();
        c.enable(&mut selected, first).unwrap();
        assert!(c.advice(&selected, &ASSETS).is_empty());
        c.enable(&mut selected, second).unwrap();
        assert!(c.config(&selected, &ASSETS).is_ok());
        assert_eq!(c.advice(&selected, &ASSETS), ["Active turns off A."]);
    }
    let mut ranks = vec![entry("wog_basic_ranks", 1)];
    assert!(c.config(&ranks, &ASSETS).is_ok());
    assert_eq!(c.advice(&ranks, &ASSETS).len(), 1);
    ranks.push(entry("es_battle_experience", 1));
    assert!(c.config(&ranks, &ASSETS).is_ok());
    assert!(c.advice(&ranks, &ASSETS).is_empty());
}

#[test]
fn script_numbers_are_stable_after_exclusions_and_keep_profile_order_intact() {
    let mut pack = HEADER.to_owned();
    let mut selected = Selection::new();
    for (id, directives) in [
        ("cut", ""),
        ("last", "--@number -1"),
        (
            "first",
            "--@number 5\n--@number 1\n--@disables first hidden",
        ),
        ("hidden", "--@number 99"),
        ("second", "--@number 5"),
        ("third", "--@number 3"),
    ] {
        pack.push_str(&module(id, 1, &format!("--!strict\n{directives}\n")));
        selected.push(entry(id, 1));
    }
    let c = pack::parse(pack.as_bytes()).unwrap();
    let order: Vec<_> = c
        .load_order(&selected)
        .iter()
        .map(|s| s.id.as_str())
        .collect();
    assert_eq!(order, ["first", "second", "third", "cut", "last"]);
    assert_eq!(
        c.config(&selected, &[]).unwrap(),
        "cut 1\nlast 1\nfirst 1\nhidden 1\nsecond 1\nthird 1\n"
    );
}

#[test]
fn only_complete_header_directives_can_turn_scripts_off() {
    let mut source = "--!strict\n--@disables early\n--@disablesx late\n--".to_owned();
    let partial = "\n--@disables cut";
    source.push_str(&"x".repeat(2048 - source.len() - partial.len()));
    source.push_str(partial);
    source.push_str("_off\n--@disables late\n");
    let mut pack = format!("{HEADER}{}", module("primary", 1, &source));
    for id in ["early", "cut", "cut_off", "late"] {
        pack.push_str(&module(id, 1, "--!strict\n"));
    }
    let c = pack::parse(pack.as_bytes()).unwrap();
    assert_eq!(c.get("primary").unwrap().disables, ["early"]);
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
        pack.push_str(&module(id, default, "--!strict\n"));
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
    // ac_class_windows.luau item 43 controls classic class pictures (bit 9).
    assert_eq!(options.len(), 10);
    for (bit, (mask, label)) in options.iter().enumerate() {
        assert_eq!(*mask, 1 << bit, "{label}");
    }
    let mut profile = c.with_enabled(&vec![], id).unwrap();
    assert_eq!(c.config(&profile, &[]).unwrap(), "advanced_classes 0\n");
    c.enable(&mut profile, "es_secondary_skills").unwrap();
    for flags in 0..1024 {
        profile[0].1 = flags;
        assert_eq!(
            c.config(&profile, &[]).unwrap(),
            format!("advanced_classes {flags}\nes_secondary_skills 12\n")
        );
    }
    for flags in [-1, 1024, i32::MAX] {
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
            entry("es_battle_experience", 0),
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
    assert!(c.preset(Preset::Released).is_err());
    assert_eq!(
        c.preset(Preset::AdvancedClasses).unwrap(),
        vec![entry("advanced_classes", 1)]
    );
    assert!(Catalog::default().preset(Preset::AdvancedClasses).is_err());
}

pub(crate) fn source_catalog() -> Catalog {
    let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("../era/scripts");
    let mut scripts = Vec::new();
    for file in fs::read_dir(root).unwrap() {
        let path = file.unwrap().path();
        if path.extension().is_none_or(|ext| ext != "luau") {
            continue;
        }
        let id = path.file_stem().unwrap().to_str().unwrap();
        let body = fs::read_to_string(&path).unwrap();
        if id == "api"
            || body.lines().nth(1) == Some("--@builtin")
            || body.lines().take(3).any(|line| line == "--@library")
        {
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
fn replay_definitions_expand_to_the_same_profiles_as_the_current_pack() {
    let c = source_catalog();
    assert_eq!(PRESETS.len(), Preset::ALL.len());
    for preset in Preset::ALL {
        // Replays use the full pack and include every optional companion.
        // Keep prerequisites explicit and in place so the same order works
        // without the launcher's dependency planner.
        let expected: Selection = preset
            .modules()
            .iter()
            .chain(preset.companions())
            .map(|&id| {
                let script = c.get(id).unwrap();
                entry(
                    id,
                    preset.settings().get(id).copied().unwrap_or(script.default),
                )
            })
            .collect();
        assert_eq!(c.preset(preset).unwrap(), expected, "{preset:?}");
        for id in preset.settings().keys() {
            assert!(
                preset.modules().contains(id) || preset.companions().contains(id),
                "{preset:?} has a setting without {id}"
            );
        }
    }
}

#[test]
fn chronicles_is_optional_on_older_packs_and_included_once_in_every_era_preset() {
    let c = source_catalog();
    let mut older = c.clone();
    older.scripts.retain(|s| s.id != "chronicles");
    for preset in Preset::ALL {
        let mut current = c.preset(preset).unwrap();
        let count = current.iter().filter(|(id, _)| id == "chronicles").count();
        assert_eq!(count, usize::from(preset != Preset::Vanilla), "{preset:?}");
        let advice = c.advice(&current, &[Asset::Wog]);
        assert_eq!(
            advice
                .iter()
                .filter(|tip| tip.contains("campaigns_data.pac"))
                .count(),
            count
        );
        assert!(c.config(&current, &[Asset::Wog]).is_ok());
        current.retain(|(id, _)| id != "chronicles");
        assert_eq!(older.preset(preset).unwrap(), current, "{preset:?}");
    }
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
fn released_preset_has_its_own_settings_and_keeps_the_order_of_the_files() {
    let c = source_catalog();
    let profile = c.preset(Preset::Released).unwrap();
    let names: Vec<_> = profile.iter().map(|(id, _)| id.as_str()).collect();
    let mut order = Preset::Released.modules().to_vec();
    order.extend_from_slice(Preset::Released.companions());
    assert_eq!(names, order);
    for (&id, &value) in Preset::Released.settings() {
        assert!(profile.contains(&entry(id, value)), "{id}");
        assert_ne!(c.get(id).unwrap().default, value, "{id}");
    }
    assert!(c.config(&profile, &[]).is_err());
    assert!(c.config(&profile, &[Asset::Wog]).is_ok());
}

#[test]
fn wog_preset_uses_pack_defaults_and_keeps_zero_valued_options_enabled() {
    let c = source_catalog();
    let mut profile = c.preset(Preset::WoG).unwrap();
    assert!(profile.contains(&entry("wog_garrisons", 0)));
    assert!(profile.contains(&entry("es_battle_experience", 0)));
    assert!(profile.contains(&entry("wog_espionage", 0)));
    assert!(profile.contains(&entry("wog_skill_text", 0)));
    assert!(profile.contains(&entry("wog_artifact_bans", 0)));
    assert!(profile.contains(&entry("wog_world", 1151)));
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
    assert!(defaults.lines().any(|line| line == "wog_garrisons 0"));
    for (id, value) in &mut profile {
        match id.as_str() {
            "wog_garrisons" => *value = 2,
            "wog_espionage" => *value = 1,
            _ => {}
        }
    }
    let custom = c.config(&profile, &[Asset::Wog]).unwrap();
    assert!(custom.lines().any(|line| line == "wog_garrisons 2"));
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
            Preset::WoG => &[Asset::Wog, Asset::Chronicles],
            Preset::AdvancedClasses => &[
                Asset::Wog,
                Asset::Chronicles,
                Asset::Classes,
                Asset::Workshops,
            ],
            Preset::Era => &[
                Asset::Wog,
                Asset::GemHota,
                Asset::Chronicles,
                Asset::GemInterface,
                Asset::EraScripts,
            ],
            Preset::Released => &[
                Asset::Wog,
                Asset::GemHota,
                Asset::TenSkills,
                Asset::Wallpapers,
                Asset::Chronicles,
                Asset::Trainer,
                Asset::Battlefields,
                Asset::GemInterface,
            ],
        };
        assert!(c.check(&selected, installed).is_empty());
        let advice = c.advice(&selected, installed);
        if matches!(preset, Preset::Era | Preset::Released) {
            assert_eq!(advice.len(), 1, "{preset:?}: {advice:?}");
            assert!(advice[0].contains("town menu"), "{preset:?}: {advice:?}");
        } else {
            assert!(advice.is_empty(), "{preset:?}: {advice:?}");
        }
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
    if installed.is_rules() {
        let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("../era/rules");
        let mut contents = BTreeMap::new();
        for entry in fs::read_dir(root.join("content")).unwrap() {
            let path = entry.unwrap().path();
            if path.extension().is_some_and(|ext| ext == "json") {
                let rows: BTreeMap<String, serde_json::Value> =
                    serde_json::from_slice(&fs::read(path).unwrap()).unwrap();
                contents.extend(rows);
            }
        }
        assert_eq!(contents.len(), installed.scripts.len());
        for script in &installed.scripts {
            assert_eq!(script.description, contents[&script.id]["description"]);
            let selected = installed.with_enabled(&vec![], &script.id).unwrap();
            assert!(installed.check(&selected, &ASSETS).is_empty());
        }
        let selections: BTreeMap<Preset, Vec<String>> =
            serde_json::from_slice(&fs::read(root.join("profiles.json")).unwrap()).unwrap();
        for (preset, mut ids) in selections {
            let from_pack = installed.preset(preset).unwrap();
            ids.sort();
            assert_eq!(
                from_pack,
                ids.into_iter().map(|id| (id, 1)).collect::<Vec<_>>()
            );
        }
        return;
    }
    let sources = source_catalog();
    assert_eq!(installed.scripts.len(), sources.scripts.len());
    for script in &installed.scripts {
        let source = sources.get(&script.id).unwrap();
        assert_eq!(script.default, source.default, "{}", script.id);
        assert_eq!(script.setting, source.setting, "{}", script.id);
        assert_eq!(script.number, source.number, "{}", script.id);
        assert_eq!(script.disables, source.disables, "{}", script.id);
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
#[ignore = "Requires a pack and the matching EraLink or archive EraSpec build"]
fn runtime_accepts_profiles_from_the_installed_pack() {
    let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("../build");
    let pack = root.join("src/Game/era.pack");
    let spec = root
        .join("runtime")
        .join(format!("EraSpec{}", std::env::consts::EXE_SUFFIX));
    let c = Catalog::read(&pack).unwrap();
    if c.is_rules() {
        let linker = root
            .join("runtime")
            .join(format!("EraLink{}", std::env::consts::EXE_SUFFIX));
        let presets = c.presets().iter().map(|&p| c.preset(p).unwrap());
        let singles = c.scripts.iter().map(|s| vec![(s.id.clone(), 1)]);
        for entries in presets.chain(singles) {
            let config = c.config(&entries, &ASSETS).unwrap();
            let status = Command::new(&linker)
                .arg(&pack)
                .arg(&config)
                .status()
                .unwrap();
            assert!(status.success(), "Rejected profile {config}");
        }
        return;
    }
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
        for &id in &remaining {
            let draft = c.with_enabled(&selected, id).unwrap();
            if !c.excluded(&draft).contains(next) {
                selected = draft;
            }
        }
        for script in c.load_order(&selected) {
            remaining.remove(script.id.as_str());
        }
        assert!(!remaining.contains(next), "{next} never runs");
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

#[test]
#[ignore = "Requires python3, luau-analyze, native EraExports and EraSpec"]
fn independent_rule_runs_from_a_duplicate_launcher_profile() {
    use crate::profiles::{Settings, Storage};

    let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("..");
    let runtime = root.join("build/runtime");
    let spec = runtime.join(format!("EraSpec{}", std::env::consts::EXE_SUFFIX));
    let exports = runtime.join(format!("EraExports{}", std::env::consts::EXE_SUFFIX));
    let analyzer = root.join(format!(
        "build/checker/luau-analyze{}",
        std::env::consts::EXE_SUFFIX
    ));
    let scratch = tempfile::tempdir().unwrap();
    let source = scratch.path().join("source");
    let rules = scratch.path().join("my rules");
    let pack = scratch.path().join("game/era.pack");
    fs::create_dir(&source).unwrap();
    fs::create_dir(&rules).unwrap();
    for file in ["api.luau", "ids.luau", "es_advanced_stones.luau"] {
        fs::copy(root.join("era/scripts").join(file), source.join(file)).unwrap();
    }
    let script = rules.join("field_study.luau");
    let body = fs::read_to_string(root.join("era/examples/stones/field_study.luau")).unwrap();
    fs::write(&script, &body).unwrap();
    let package = |add: bool| {
        let mut command = Command::new("python3");
        command
            .arg("-B")
            .arg(root.join("era/archive_pack.py"))
            .arg("--exports")
            .arg(&exports)
            .arg("--source")
            .arg(&source)
            .arg("--output")
            .arg(&pack);
        if analyzer.is_file() {
            command.arg("--analyzer").arg(&analyzer);
        }
        if add {
            command.arg("--add").arg(&rules);
        }
        let result = command.output().unwrap();
        assert!(
            result.status.success(),
            "{}{}",
            String::from_utf8_lossy(&result.stdout),
            String::from_utf8_lossy(&result.stderr)
        );
        Catalog::read(&pack).unwrap()
    };

    let catalog = package(true);
    let rule = catalog.get("field_study").unwrap();
    assert_eq!(rule.title, "Field study");
    assert_eq!(rule.group, "Other");
    assert_eq!(rule.default, 50);
    assert!(matches!(
        rule.setting,
        Setting::Range {
            min: 0,
            max: 1000,
            ..
        }
    ));
    assert!(rule.description.contains("Learning Stone XP"));
    assert!(catalog.get("api").is_none());
    assert!(catalog.get("ids").is_none());

    let storage = Storage::at(scratch.path().join("home")).unwrap();
    let mut settings = Settings::default();
    settings
        .add("Campaign", vec![entry("es_advanced_stones", 1)])
        .unwrap();
    let original = settings.current().clone();
    settings.duplicate("Learning Stone test").unwrap();
    let config = storage.profile_dir(settings.current()).join("era.cfg");
    assert_ne!(config, storage.profile_dir(&original).join("era.cfg"));
    let run = |mode: &str| {
        let result = Command::new(&spec)
            .arg(&pack)
            .arg(&config)
            .arg(mode)
            .output()
            .unwrap();
        assert!(
            result.status.success(),
            "{mode} {}{}",
            String::from_utf8_lossy(&result.stdout),
            String::from_utf8_lossy(&result.stderr)
        );
    };
    let prepare = |settings: &Settings| {
        let profile = settings.current();
        let text = catalog.config(&profile.entries, &ASSETS).unwrap();
        storage.prepare(profile, &text).unwrap();
        assert!(fs::read_to_string(&config).unwrap().ends_with(&text));
    };
    let selection = &mut settings.current_mut().entries;
    catalog.disable(selection, "es_advanced_stones");
    catalog.enable(selection, "field_study").unwrap();
    assert_eq!(selection.as_slice(), &[entry("field_study", 50)]);
    prepare(&settings);
    run("study-default");
    for (value, mode) in [(0, "study-zero"), (25, "study-25")] {
        settings.current_mut().entries[0].1 = value;
        prepare(&settings);
        run(mode);
    }
    storage.save(&settings).unwrap();
    fs::write(&script, body.replace("local bonus =", "local bonus = 2 *")).unwrap();
    let edited = package(true);
    let mut restored = storage.load().unwrap();
    assert_eq!(restored.profiles()[1], original);
    assert_eq!(restored.current().entries, vec![entry("field_study", 25)]);
    assert_eq!(edited.get("field_study").unwrap().default, 50);
    run("study-rebuilt");
    let clean = package(false);
    let selection = &mut restored.current_mut().entries;
    let errors = clean.config(selection, &ASSETS).unwrap_err();
    assert!(errors.iter().any(|e| e.contains("field_study")));
    run("reject");
    clean.disable(selection, "field_study");
    let text = clean.config(selection, &ASSETS).unwrap();
    storage.prepare(restored.current(), &text).unwrap();
    assert!(!config.exists());
    assert_eq!(restored.profiles()[1], original);
}
#[test]
fn rule_metadata_comes_only_from_the_counted_rows() {
    let feature = |id, preset, media: &str| {
        let header = format!(
            "--!strict\n--@feature {{\"group\":\"Treasury\",\"description\":\"Prêt\",\"presets\":[\"{preset}\"],\"exclusive\":\"lender\"{media}}}\n"
        );
        module(id, 1, &(header + "return { /* never evaluated here */ }"))
    };
    let head = "ERA-LUAU-2 245\nlib _encounters 1 10\n--!strict\n";
    let market = feature("market_loans", "Era", "");
    let project = feature("project_credit", "WoG", ",\"media\":\"wog\"");
    let pack = format!("{head}{project}{market}");
    let c = pack::parse(pack.as_bytes()).unwrap();
    assert!(c.is_rules());
    assert_eq!(c.scripts.len(), 2);
    assert_eq!(c.scripts[0].title, "Market Loans");
    assert_eq!(c.scripts[0].description, "Prêt");
    let mut profile = c.preset(Preset::Era).unwrap();
    assert_eq!(c.config(&profile, &[]).unwrap(), "market_loans 1\n");
    let before = profile.clone();
    assert!(
        c.enable(&mut profile, "project_credit")
            .unwrap_err()
            .contains("lender")
    );
    assert_eq!(profile, before);
    let alternative = c.preset(Preset::WoG).unwrap();
    assert!(c.config(&alternative, &[]).is_err());
    assert_eq!(
        c.config(&alternative, &ASSETS).unwrap(),
        "project_credit 1\n"
    );
    assert!(c.config(&[before, alternative].concat(), &ASSETS).is_err());
    assert!(c.preset(Preset::Released).is_err());
    assert!(
        pack::parse(
            pack.replace("mod market_loans 1", "mod market_loans 0")
                .as_bytes()
        )
        .is_err()
    );
    assert!(pack::parse(pack.replace("_encounters", "other").as_bytes()).is_err());
    assert!(pack::parse(pack.replace("--@feature", "--@unknown").as_bytes()).is_err());
    assert!(pack::parse(&pack.as_bytes()[..pack.len() - 1]).is_err());
}
