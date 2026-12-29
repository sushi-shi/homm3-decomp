use super::*;
use crate::catalog::{Preset, Selection};

// All archives and profile data are synthetic.
fn pe(dll: bool) -> Vec<u8> {
    let mut bytes = vec![0; 128];
    bytes[..2].copy_from_slice(b"MZ");
    bytes[60] = 64;
    bytes[64..70].copy_from_slice(b"PE\0\0\x4c\x01");
    bytes[87] = if dll { 0x20 } else { 0 };
    bytes[88..90].copy_from_slice(b"\x0b\x01");
    if !dll {
        bytes.extend("H3ERA_PROFILE\0".encode_utf16().flat_map(u16::to_le_bytes));
    }
    bytes.extend(b"EraOpenRulesV2\0");
    bytes.extend(b"H3ERA-SCHEMA:1\0");
    bytes
}

#[cfg(not(windows))]
fn wrapper(path: &Path, script: &str) {
    use std::os::unix::fs::PermissionsExt;
    fs::write(path, format!("#!/bin/sh\n{script}\n")).unwrap();
    fs::set_permissions(path, fs::Permissions::from_mode(0o700)).unwrap();
}

fn fixture(test: impl FnOnce(&Storage, &mut Settings)) {
    let temp = tempfile::tempdir().unwrap();
    let dir = temp.path();
    let storage = Storage::at(dir.join("User profiles")).unwrap();
    let mut s = Settings::default();
    s.game = dir.join("Games/H3ERA & tests");
    s.assets = dir.join("GOG Games/Heroes 3 Complete");
    s.wine = dir.join("wine wrapper");
    s.wine_display = crate::profiles::WineDisplay::System;
    fs::create_dir_all(&s.game).unwrap();
    fs::create_dir_all(s.assets.join("dAta")).unwrap();
    fs::create_dir_all(s.assets.join("mAPS")).unwrap();
    fs::write(s.game.join("h3era.Exe"), pe(false)).unwrap();
    fs::write(s.game.join("EraLuau.dll"), pe(true)).unwrap();
    let src = "--!strict\n--@feature {\"group\":\"Controls\",\"description\":\"Save quickly.\",\"presets\":[\"Era\"]}\nreturn {}";
    fs::write(
        s.game.join("era.pack"),
        format!(
            "ERA-LUAU-2 1\nlib _encounters 1 10\n--!strict\nmod quick_savings 1 {}\n{src}",
            src.len()
        ),
    )
    .unwrap();
    fs::write(s.game.join("era.cfg"), "manual install").unwrap();
    for (i, dll) in MEDIA.iter().enumerate() {
        let root = if i == 0 { &s.game } else { &s.assets };
        fs::write(root.join(dll.to_ascii_uppercase()), pe(true)).unwrap();
    }
    for file in DATA {
        // One entry refers to the last four bytes of the synthetic archive.
        let mut bytes = [0; 128];
        if file.ends_with(".lod") {
            bytes[..4].copy_from_slice(b"LOD\0");
            bytes[4..8].copy_from_slice(&500_u32.to_le_bytes());
            bytes[8] = 1;
            bytes[92..100].copy_from_slice(b"test.bin");
            bytes[108] = 124;
            bytes[112] = 4;
        } else {
            bytes[0] = 1;
            bytes[4..10].copy_from_slice(b"sample");
            bytes[44] = 124;
            if file.ends_with(".snd") {
                bytes[48] = 4;
            } else {
                bytes[10..14].copy_from_slice(b".smk");
            }
        }
        bytes[124..].copy_from_slice(b"test");
        fs::write(s.assets.join("dAta").join(file.to_ascii_uppercase()), bytes).unwrap();
    }
    #[cfg(not(windows))]
    wrapper(
        &s.wine,
        r#"printf '%s\n' "$#" "$1" "$PWD" "$H3ERA_PROFILE" > calls"#,
    );
    test(&storage, &mut s);
}

#[test]
fn wide_panels_follow_the_era_profile_and_leave_vanilla_unchanged() {
    fixture(|storage, s| {
        use crate::profiles::{BattleView, WineDisplay};
        s.wine_display = WineDisplay::Desktop;
        s.add("ERA", Selection::from(["quick_savings".into()]))
            .unwrap();
        for (profile, choice, wide) in [
            (1, BattleView::Classic, false),
            (1, BattleView::Wide, true),
            (0, BattleView::Wide, false),
            (1, BattleView::Wide, true),
        ] {
            s.select(profile).unwrap();
            s.battle_view = choice;
            let config = if profile == 0 {
                ""
            } else {
                "quick_savings 1\n"
            };
            let command = prepare_command(storage, s, config).unwrap();
            let (_, flag) = command
                .get_envs()
                .find(|(name, _)| *name == "H3ERA_WIDE_BATTLES")
                .unwrap();
            assert_eq!(flag.and_then(|s| s.to_str()), wide.then_some("1"));
            #[cfg(not(windows))]
            assert_eq!(
                command.get_args().nth(1).unwrap(),
                if wide {
                    "/desktop=H3ERA,1280x720"
                } else {
                    "/desktop=H3ERA,800x600"
                }
            );
            assert_eq!(storage.load().unwrap().battle_view, choice);
        }
    });
}

#[test]
fn discovery_replaces_only_a_missing_build_with_a_working_package() {
    fixture(|store, settings| {
        let missing = store.root().join("old package");
        let preview = store.root().join("preview");
        fs::create_dir(&preview).unwrap();
        fs::copy(settings.game.join("era.pack"), preview.join("era.pack")).unwrap();
        let mut found = Discovery {
            games: vec![preview.clone()],
            assets: vec![],
        };
        let mut previous = missing.clone();
        found.select_game(&mut previous);
        assert_eq!(previous, missing);
        let damaged = store.root().join("broken");
        fs::create_dir(&damaged).unwrap();
        for file in ["h3era.Exe", "EraLuau.dll"] {
            fs::copy(settings.game.join(file), damaged.join(file)).unwrap();
        }
        fs::write(damaged.join("era.pack"), "ERA-LUAU-2 1\nmod broken").unwrap();
        found.games.push(damaged);
        found.games.push(settings.game.clone());
        let mut selected = preview.clone();
        found.select_game(&mut selected);
        assert_eq!(selected, preview);
        let mut current = settings.game.clone();
        found.select_game(&mut current);
        assert_eq!(current, settings.game);
        settings.game = previous;
        let assets = settings.assets.clone();
        let profile = settings.current().clone();
        let setup = crate::setup::Setup::new(store, settings, found);
        assert_eq!(settings.game.join("era.pack"), setup.report.pack);
        assert!(
            setup.report.problems.is_empty(),
            "{:?}",
            setup.report.problems
        );
        assert_eq!(settings.assets, assets);
        assert_eq!(settings.current(), &profile);
    });
}

#[test]
fn discovery_and_preflight_handle_mixed_case_and_mod_roots() {
    fixture(|storage, s| {
        let mut discovered = Discovery::default();
        for _ in 0..2 {
            discovered.libraries(storage.root().parent().unwrap());
        }
        assert_eq!(discovered.games, std::slice::from_ref(&s.game));
        assert_eq!(discovered.assets, std::slice::from_ref(&s.assets));
        let wog = s.assets.join("MODS/wog/Data");
        let data = s.assets.join("dAta");
        fs::create_dir_all(&wog).unwrap();
        fs::copy(data.join("H3BITMAP.LOD"), wog.join("HmM35Wog.pac")).unwrap();
        fs::copy(data.join("H3SPRITE.LOD"), data.join("ERA SCRIPTS.PAC")).unwrap();
        fs::write(data.join("TarnumWS.pcx"), []).unwrap();
        let report = inspect(storage, s);
        assert!(report.problems.is_empty(), "{:?}", report.problems);
        assert!(report.warnings.is_empty());
        assert_eq!(report.pack, s.game.join("era.pack"));
        assert_eq!(report.installed, [Asset::Wog, Asset::EraScripts]);
        fs::write(data.join("TarnumWL.pcx"), []).unwrap();
        assert!(inspect(storage, s).installed.contains(&Asset::Chronicles));
    });
}

// Make a single-entry PAC from the generated archive. Mounted roots can
// point at a read-only Nix store path or a folder installed beside profiles.
fn resource_pac(settings: &Settings, root: &Path, file: &str) {
    let path = root.join(file);
    fs::create_dir_all(path.parent().unwrap()).unwrap();
    fs::copy(settings.assets.join("dAta/H3BITMAP.LOD"), path).unwrap();
}

fn child_resources(launch: &Command) -> Option<&std::ffi::OsStr> {
    launch
        .get_envs()
        .find(|(name, _)| *name == "H3ERA_RESOURCES")
        .expect("the child must never inherit an unmapped resource path")
        .1
}

#[test]
fn enhancement_sprites_use_the_same_local_and_shared_roots_as_the_game() {
    fixture(|store, s| {
        let shared = store.resources().unwrap();
        let package = "Mods/Game Enhancement Mod/data/GEM_HOTA.PAC";
        assert!(!inspect(store, s).installed.contains(&Asset::GemHota));
        resource_pac(s, &shared, package);
        assert!(inspect(store, s).installed.contains(&Asset::GemHota));
        fs::write(shared.join(package), b"invalid").unwrap();
        let report = inspect(store, s);
        assert!(!report.installed.contains(&Asset::GemHota));
        assert!(report.warnings[0].contains("GEM_HOTA.PAC"));

        resource_pac(s, &s.assets, package);
        let report = inspect(store, s);
        assert_eq!(report.installed, [Asset::GemHota]);
        assert!(report.warnings.is_empty());
        fs::write(s.assets.join(package), b"invalid").unwrap();
        resource_pac(s, &s.assets, "dAta/gem_hota.pac");
        let report = inspect(store, s);
        assert_eq!(report.installed, [Asset::GemHota]);
        assert!(report.warnings.is_empty());
    });
}

#[test]
fn native_window_archives_follow_the_installer_layout() {
    fixture(|store, s| {
        let shared = store.resources().unwrap();
        for path in [
            "Mods/Advanced Classes Mod/Data/advanced classes mod.pac",
            "Mods/Advanced Classes Mod/Data/warmachines.pac",
            "Mods/Game Enhancement Mod/data/gem_interface.pac",
            "Mods/Difficulty Mod/Data/difficulty mod.pac",
            "Mods/Mixed Neutrals/Data/mixed neutrals.pac",
        ] {
            resource_pac(s, &shared, path);
        }
        let report = inspect(store, s);
        assert_eq!(
            report.installed,
            [
                Asset::Classes,
                Asset::Workshops,
                Asset::GemInterface,
                Asset::Difficulty,
                Asset::MixedNeutrals,
            ]
        );
        assert!(report.warnings.is_empty());
    });
}

#[test]
fn trainer_panels_recognize_shared_and_local_archives_independently() {
    fixture(|store, s| {
        let shared = store.resources().unwrap();
        resource_pac(s, &shared, "Mods/TrainerX/Data/Trainer.pac");
        assert_eq!(inspect(store, s).installed, [Asset::Trainer]);
        resource_pac(s, &s.assets, "dAta/custom_bf.PAC");
        assert_eq!(
            inspect(store, s).installed,
            [Asset::Trainer, Asset::Battlefields]
        );
        fs::write(shared.join("Mods/TrainerX/Data/Trainer.pac"), b"broken").unwrap();
        let report = inspect(store, s);
        assert_eq!(report.installed, [Asset::Battlefields]);
        assert!(report.warnings.iter().any(|w| w.contains("Trainer.pac")));
    });
}

#[test]
fn turn_order_artwork_uses_the_battle_queue_mod() {
    fixture(|store, s| {
        let shared = store.resources().unwrap();
        resource_pac(s, &shared, "Mods/BattleQueue/Data/BattleQueue.pac");
        assert_eq!(inspect(store, s).installed, [Asset::BattleQueue]);
    });
}

#[test]
fn chronicles_accepts_the_wog_campaign_archive_or_a_loose_portrait_pair() {
    fixture(|store, s| {
        let shared = store.resources().unwrap();
        let package = "Mods/WoG/Data/campaigns_data.pac";
        resource_pac(s, &shared, package);
        assert_eq!(inspect(store, s).installed, [Asset::Chronicles]);
        fs::write(shared.join(package), b"broken").unwrap();
        let partial = inspect(store, s);
        assert!(!partial.installed.contains(&Asset::Chronicles));
        assert!(partial.warnings[0].contains("campaigns_data.pac"));
        let data = s.assets.join("dAta");
        fs::write(data.join("TarnumES.pcx"), []).unwrap();
        fs::write(data.join("TarnumEL.pcx"), []).unwrap();
        assert_eq!(inspect(store, s).installed, [Asset::Chronicles]);
        resource_pac(s, &s.assets, package);
        let all = inspect(store, s);
        assert_eq!(all.installed, [Asset::Chronicles]);
        assert!(all.warnings.is_empty());
    });
}

#[test]
fn picture_archives_need_a_directory_and_their_mod_folder() {
    fixture(|store, s| {
        // One entry, one central directory row and a ZIP end record.
        let mut zip = [0_u8; 30 + 46 + 22];
        zip[..4].copy_from_slice(b"PK\x03\x04");
        zip[30..34].copy_from_slice(b"PK\x01\x02");
        zip[76..80].copy_from_slice(b"PK\x05\x06");
        zip[84] = 1;
        zip[86] = 1;
        zip[88] = 46;
        zip[92] = 30;
        fs::write(s.assets.join("dAta/RWM_PNG.ZIP"), zip).unwrap();
        fs::write(s.assets.join("dAta/10SSkills.zip"), zip).unwrap();
        assert!(inspect(store, s).installed.is_empty());

        let wallpaper = s.assets.join("Mods/Random wallpaper/Data/rwm_png.zip");
        let ten = store
            .resources()
            .unwrap()
            .join("Mods/10SSkills/Data/10SSkills.zip");
        fs::create_dir_all(wallpaper.parent().unwrap()).unwrap();
        fs::create_dir_all(ten.parent().unwrap()).unwrap();
        fs::write(&wallpaper, &zip[..76]).unwrap();
        fs::write(&ten, zip).unwrap();
        let partial = inspect(store, s);
        assert_eq!(partial.installed, [Asset::TenSkills]);
        assert!(partial.warnings[0].contains("rwm_png.zip"));

        fs::write(wallpaper, zip).unwrap();
        resource_pac(s, &s.assets, "dAta/10SSkills.pac");
        let ready = inspect(store, s);
        assert_eq!(ready.installed, [Asset::TenSkills, Asset::Wallpapers]);
        assert!(ready.warnings.is_empty());
    });
}

#[test]
fn existing_install_takes_priority_over_shared_resources() {
    fixture(|storage, s| {
        let root = storage.resources().unwrap();
        assert_eq!(root, storage.root().join("resources"));
        assert!(!root.exists());
        resource_pac(s, &root, "Mods/WoG/Data/hmm35wog.pac");
        resource_pac(s, &root, "Mods/Era scripts/dAtA/ERA Scripts.pac");
        let report = inspect(storage, s);
        assert!(report.problems.is_empty(), "{:?}", report.problems);
        assert_eq!(report.installed, [Asset::Wog, Asset::EraScripts]);
        assert!(!s.assets.join("Mods").exists());

        let local = s.assets.join("Mods/WoG/Data");
        fs::create_dir_all(&local).unwrap();
        fs::write(local.join("hmm35wog.pac"), b"broken").unwrap();
        let report = inspect(storage, s);
        assert_eq!(report.installed, [Asset::Wog, Asset::EraScripts]);
        assert!(report.warnings[0].contains("hmm35wog.pac"));
        resource_pac(s, &s.assets, "dAta/HMM35WOG.PAC");
        let primary = inspect(storage, s);
        assert!(primary.warnings.is_empty());
        assert_eq!(primary.installed, [Asset::Wog, Asset::EraScripts]);
        s.assets.clear();
        let preview = inspect(storage, s);
        assert!(!preview.problems.is_empty());
        assert_eq!(preview.installed, [Asset::Wog, Asset::EraScripts]);
        fs::write(root.join("Mods/WoG/Data/hmm35wog.pac"), b"broken").unwrap();
        assert_eq!(inspect(storage, s).installed, [Asset::EraScripts]);
    });
}

#[test]
fn resource_override_is_rechecked_before_play_and_cleared_for_vanilla() {
    fixture(|storage, s| {
        let custom = storage.root().join("Mount with spaces");
        let store =
            Storage::with_resources(storage.root().join("other"), Some(custom.clone())).unwrap();
        resource_pac(
            s,
            &store.root().join("resources"),
            "Mods/WoG/Data/hmm35wog.pac",
        );
        assert!(inspect(&store, s).resource_error.is_some());
        assert!(inspect(&store, s).installed.is_empty());
        resource_pac(s, &custom, "Mods/ERA Scripts/Data/ERA Scripts.pac");
        assert_eq!(inspect(&store, s).installed, [Asset::EraScripts]);
        let vanilla = prepare_command(&store, s, "").unwrap();
        assert_eq!(child_resources(&vanilla), None);
        s.add("Quick", Selection::from(["quick_savings".into()]))
            .unwrap();
        let cfg = "quick_savings 1\n";
        let launch = prepare_command(&store, s, cfg).unwrap();
        let path = windows_folder(&custom, 187).unwrap();
        assert_eq!(child_resources(&launch), Some(std::ffi::OsStr::new(&path)));
        fs::rename(&custom, storage.root().join("offline")).unwrap();
        assert!(
            prepare_command(&store, s, cfg)
                .unwrap_err()
                .contains("H3ERA_RESOURCES")
        );
        s.select(0).unwrap();
        assert_eq!(
            child_resources(&prepare_command(&store, s, "").unwrap()),
            None
        );
    });
}

#[test]
fn invalid_resource_paths_cannot_write_a_mod_profile() {
    fixture(|storage, s| {
        s.add("Quick", Selection::from(["quick_savings".into()]))
            .unwrap();
        let long = storage.root().join("x".repeat(178));
        fs::create_dir_all(&long).unwrap();
        for path in [PathBuf::from("relative"), long] {
            let store = Storage::with_resources(storage.root().join("other"), Some(path)).unwrap();
            let issue = inspect(&store, s).resource_error.unwrap();
            assert_eq!(
                prepare_command(&store, s, "quick_savings 1\n").unwrap_err(),
                issue
            );
            assert!(!store.profile_dir(s.current()).exists());
        }
    });
}

#[test]
fn the_launcher_rejects_binaries_missing_the_rules_entry_point_or_schema() {
    fixture(|storage, s| {
        let runtime = s.game.join("EraLuau.dll");
        for marker in ["EraOpenRulesV2", "H3ERA-SCHEMA:"] {
            let mut image = pe(true);
            let start = image
                .windows(marker.len())
                .position(|w| w == marker.as_bytes())
                .unwrap();
            image[start] = 0;
            fs::write(&runtime, image).unwrap();
            assert!(
                prepare_command(storage, s, "")
                    .unwrap_err()
                    .contains("EraLuau.dll")
            );
        }
    });
}

#[test]
fn mixed_builds_produce_one_diagnostic_before_play() {
    fixture(|storage, s| {
        let mut runtime = pe(true);
        let last = runtime.len() - 2;
        runtime[last] = b'2';
        fs::write(s.game.join("EraLuau.dll"), runtime).unwrap();
        let issues = inspect(storage, s).problems;
        assert_eq!(issues.len(), 1);
        assert!(issues[0].contains("Script API versions differ"));
        assert!(prepare_command(storage, s, "").is_err());
        assert!(!storage.profile_dir(s.current()).exists());
    });
}

#[test]
fn damaged_or_incomplete_install_reports_actionable_names() {
    fixture(|storage, s| {
        fs::write(s.game.join("h3era.Exe"), &pe(false)[..128]).unwrap();
        fs::write(s.game.join("EraLuau.dll"), pe(false)).unwrap();
        fs::remove_file(s.assets.join("MSS32.DLL")).unwrap();
        fs::remove_file(s.assets.join("dAta/VIDEO.VID")).unwrap();
        fs::write(s.assets.join("dAta/H3AB_BMP.LOD"), b"broken").unwrap();
        let issues = inspect(storage, s).problems.join("\n");
        for issue in [
            "update H3ERA.EXE",
            "EraLuau.dll",
            "mss32.dll",
            "Video.vid",
            "H3ab_bmp.lod",
        ] {
            assert!(issues.contains(issue), "{issues}");
        }
    });
}

#[cfg(not(windows))]
#[test]
fn launch_passes_arguments_and_preserves_a_manual_install() {
    fixture(|storage, s| {
        s.add("Quick", Selection::from(["quick_savings".into()]))
            .unwrap();
        let cfg = "quick_savings 1\n";
        let dir = storage.profile_dir(s.current());
        assert!(play(storage, s, "quick_savings 0\n").is_err());
        assert!(!dir.exists());
        let status = play(storage, s, cfg).unwrap().wait().unwrap();
        assert!(status.success());
        let calls = fs::read_to_string(s.assets.join("calls")).unwrap();
        let exe = s.game.join("h3era.Exe");
        let name = windows_folder(&dir, 187).unwrap();
        assert_eq!(
            calls,
            format!("1\n{}\n{}\n{name}\n", exe.display(), s.assets.display())
        );
        assert!(
            fs::read_to_string(dir.join("era.cfg"))
                .unwrap()
                .ends_with(cfg)
        );
        assert_eq!(storage.load().unwrap(), *s);
        assert_eq!(
            fs::read_to_string(s.game.join("era.cfg")).unwrap(),
            "manual install"
        );
        assert!(!s.assets.join("era.cfg").exists());
    });
}

#[cfg(not(windows))]
#[test]
fn desktop_uses_a_mapped_executable_and_tracks_the_wine_process() {
    use std::io::Write;
    use std::process::Stdio;
    fixture(|storage, s| {
        s.wine_display = crate::profiles::WineDisplay::Desktop;
        wrapper(
            &s.wine,
            r#"
            printf '%s\n' "$#" "$@" "$PWD" "$H3ERA_PROFILE" > calls
            read -r code
            exit "$code"
        "#,
        );
        let mut child = prepare_command(storage, s, "")
            .unwrap()
            .stdin(Stdio::piped())
            .spawn()
            .unwrap();
        assert!(child.try_wait().unwrap().is_none());
        child.stdin.take().unwrap().write_all(b"17\n").unwrap();
        assert_eq!(child.wait().unwrap().code(), Some(17));
        let exe = platform::windows_path(&s.game.join("h3era.Exe")).unwrap().0;
        let profile = windows_folder(&storage.profile_dir(s.current()), 187).unwrap();
        let calls = fs::read_to_string(s.assets.join("calls")).unwrap();
        assert_eq!(
            calls,
            format!(
                "3\nexplorer\n/desktop=H3ERA,800x600\n{exe}\n{}\n{profile}\n",
                s.assets.display()
            )
        );
        assert_eq!(storage.load().unwrap(), *s);

        fs::remove_file(&s.wine).unwrap();
        assert!(play(storage, s, "").unwrap_err().contains("Cannot run"));
    });
}

#[cfg(not(windows))]
#[test]
fn wine_resolves_the_longest_drive_mapping_without_running_anything() {
    use std::os::unix::fs::symlink;
    fixture(|storage, s| {
        let root = storage.root();
        let drives = root.join("dosdevices");
        assert_eq!(
            platform::drive_path(&drives, Path::new("/a b")).unwrap(),
            r"Z:\a b"
        );
        assert!(!drives.exists());
        fs::create_dir(&drives).unwrap();
        symlink(&s.assets, drives.join("c:")).unwrap();
        assert!(platform::drive_path(&drives, &s.game).is_err());
        symlink("/", drives.join("z:")).unwrap();
        assert_eq!(
            platform::drive_path(&drives, &s.assets.join("dAta")).unwrap(),
            r"C:\dAta"
        );
        assert!(platform::drive_path(&drives, &root.join("foo:bar")).is_err());
        s.wine = "../wine".into();
        assert!(platform::command(s, &s.game).is_err());

        // A missing optional installation is fine. A dangling resource
        // link means an installed payload has gone offline.
        assert!(inspect(storage, s).resource_error.is_none());
        symlink(root.join("offline"), root.join("resources")).unwrap();
        assert!(inspect(storage, s).resource_error.is_some());
    });
}

// The game opens the creature sheets as well as the media indexes.
// Portraits reserve two leading frames. Attack icons come in pairs.
// Keep Complete smaller so a stock sheet masking a WoG override fails.
fn roster_archive(path: &Path, units: u32) {
    let sheets = [
        ("avwattak.def", units * 2),
        ("cprsmall.def", units + 2),
        ("monprt44.def", units + 2),
        ("twcrport.def", units + 2),
    ];
    let mut lod = vec![0; 92 + 32 * sheets.len()];
    lod[..4].copy_from_slice(b"LOD\0");
    lod[4..8].copy_from_slice(&500_u32.to_le_bytes());
    lod[8..12].copy_from_slice(&(sheets.len() as u32).to_le_bytes());
    for (i, (name, count)) in sheets.into_iter().enumerate() {
        let start = lod.len();
        // One 1x1 DEF sequence. All entries use the same one-pixel frame.
        // [header][palette][group][13-byte names][offsets][frame]
        lod.extend([71_u32, 1, 1, 1].into_iter().flat_map(u32::to_le_bytes));
        lod.extend([0; 768]);
        lod.extend([0, count, 0, 0].into_iter().flat_map(u32::to_le_bytes));
        for n in 0..count {
            lod.extend(format!("s{i}{n:03}.pcx\0\0\0\0").bytes());
        }
        let offset = (lod.len() - start) as u32 + 4 * count;
        for _ in 0..count {
            lod.extend(offset.to_le_bytes());
        }
        lod.extend(
            [1_u32, 0, 1, 1, 1, 1, 0, 0]
                .into_iter()
                .flat_map(u32::to_le_bytes),
        );
        lod.push(8);
        let size = lod.len() - start;
        let entry = &mut lod[92 + 32 * i..];
        entry[..name.len()].copy_from_slice(name.as_bytes());
        entry[16..20].copy_from_slice(&(start as u32).to_le_bytes());
        entry[20..24].copy_from_slice(&(size as u32).to_le_bytes());
    }
    fs::create_dir_all(path.parent().unwrap()).unwrap();
    fs::write(path, lod).unwrap();
}

#[test]
#[ignore = "requires game integration build, DLL, script pack and Wine on Linux"]
fn wine_game_preflight() {
    fixture(|storage, s| {
        let build = Path::new(env!("CARGO_MANIFEST_DIR")).join("../build");
        let integration = build.join("integration");
        let game_id = image(&build.join("src/Game/H3ERA.EXE"), Image::Game).unwrap();
        fs::copy(
            integration.join("EraIntegration.exe"),
            s.game.join("h3era.Exe"),
        )
        .unwrap();
        for file in ["era.pack", "EraLuau.dll"] {
            fs::copy(integration.join(file), s.game.join(file)).unwrap();
        }
        // Open all four LOD and four media indexes through the actual game
        // reader, with full script preflight but no graphics or codecs.
        s.wine.clear();
        let data = s.assets.join("dAta");
        let resources = storage.resources().unwrap();
        roster_archive(&data.join("H3SPRITE.LOD"), 145);
        let wog = resources.join("Mods/WoG/Data/hmm35wog.pac");
        roster_archive(&wog, 197);
        resource_pac(s, &resources, "Mods/ERA Scripts/Data/ERA Scripts.pac");
        let pack = s.game.join("era.pack");
        let catalog = Catalog::read(&pack).unwrap();
        assert_eq!(game_id, Some(catalog.schema));
        let installed = inspect(storage, s).installed;
        // Closing the child handle is sufficient. Wine's background
        // services can retain inherited pipes long after the child exits.
        let run = |mut command: Command| {
            let path = storage.root().join("probe.txt");
            let status = command
                .args(["--check-profile", "--check-media"])
                .stdout(File::create(&path).unwrap())
                .stderr(std::process::Stdio::null())
                .status()
                .unwrap();
            let output = fs::read_to_string(path).unwrap().replace("\r\n", "\n");
            (status, output)
        };
        for preset in Preset::ALL {
            let entries = catalog.preset(preset).unwrap();
            let cfg = catalog.config(&entries, &installed).unwrap();
            let mode = if preset == Preset::Vanilla {
                "vanilla"
            } else {
                s.add(preset.title(), entries).unwrap();
                "modded"
            };
            let (status, output) = run(prepare_command(storage, s, &cfg).unwrap());
            assert!(status.success(), "{preset:?}: {status}, {output}");
            let dir = storage.profile_dir(s.current());
            let name = windows_folder(&dir, 187).unwrap();
            let assets = windows_folder(&s.assets, 236).unwrap();
            let mut expected =
                format!("profile={name}\nsaves={name}\\Games\nassets={assets}\nmode={mode}\n");
            if mode == "modded" {
                let windows = windows_folder(&resources, 187).unwrap();
                expected.push_str(&format!("resources={windows}\n"));
            }
            assert_eq!(output, expected);
            assert!(dir.join("Games").is_dir());
            assert!(dir.join("random_maps").is_dir());
            assert!(!dir.join("playing.lock").exists());
            if mode == "modded" {
                let log = fs::read_to_string(dir.join("era.log")).unwrap();
                assert!(
                    log.lines()
                        .eq(s.current().entries.iter().map(String::as_str)),
                    "{preset:?}: {log}"
                );
            } else {
                assert!(!dir.join("era.cfg").exists());
            }
        }

        // Simulate a damaged sound index after the launcher check. The
        // game rejects an entry whose sample extends beyond the archive.
        let cfg = catalog.config(&s.current().entries, &installed).unwrap();
        let checked = prepare_command(storage, s, &cfg).unwrap();
        let sound = data.join("HEROES3.SND");
        let mut sample = fs::read(&sound).unwrap();
        sample[48] = 5;
        fs::write(&sound, &sample).unwrap();
        let (status, output) = run(checked);
        assert_eq!(status.code(), Some(4), "{output}");
        sample[48] = 4;
        fs::write(sound, sample).unwrap();

        // If a valid pack from another build replaces the original, the
        // Windows preflight must refuse to start with silent rule changes.
        let checked = prepare_command(storage, s, &cfg).unwrap();
        let mut bytes = fs::read(&pack).unwrap();
        let digit = b"ERA-LUAU-2 ".len();
        bytes[digit] = if bytes[digit] == b'1' { b'2' } else { b'1' };
        fs::write(pack, bytes).unwrap();
        assert!(prepare_command(storage, s, &cfg).is_err());
        let (status, output) = run(checked);
        assert_eq!(status.code(), Some(3), "{output}");
        let dir = storage.profile_dir(s.current());
        assert!(!dir.join("playing.lock").exists());
        let log = dir.join("era.log");
        assert!(
            fs::read_to_string(log)
                .unwrap()
                .contains("expected an ERA-LUAU-2 pack")
        );
        assert_eq!(
            fs::read_to_string(s.game.join("era.cfg")).unwrap(),
            "manual install"
        );
    });
}
