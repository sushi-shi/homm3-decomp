use super::*;
use crate::catalog::Preset;

// Only the headers inspected by the launcher are needed. Neither a real
// install nor the user's profile directory is touched by these tests.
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
    fs::create_dir_all(&s.game).unwrap();
    fs::create_dir_all(s.assets.join("dAta")).unwrap();
    fs::create_dir_all(s.assets.join("mAPS")).unwrap();
    fs::write(s.game.join("h3era.Exe"), pe(false)).unwrap();
    fs::write(s.game.join("EraLuau.dll"), pe(true)).unwrap();
    fs::write(
        s.game.join("era.pack"),
        "ERA-LUAU-1 1\nmod quick_savings 1 9\n--!strict",
    )
    .unwrap();
    fs::write(s.game.join("era.cfg"), "manual install").unwrap();
    for (i, dll) in MEDIA.iter().enumerate() {
        let root = if i == 0 { &s.game } else { &s.assets };
        fs::write(root.join(dll.to_ascii_uppercase()), pe(true)).unwrap();
    }
    for file in DATA {
        let mut bytes = vec![0; 124];
        if file.ends_with(".lod") {
            bytes[..4].copy_from_slice(b"LOD\0");
            bytes[8] = 1;
        } else {
            bytes[0] = 1;
        }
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
        let report = inspect(s);
        assert!(report.problems.is_empty(), "{:?}", report.problems);
        assert!(report.warnings.is_empty());
        assert_eq!(report.pack, s.game.join("era.pack"));
        assert_eq!(report.installed, [Asset::Wog, Asset::EraScripts]);
        fs::write(data.join("TarnumWL.pcx"), []).unwrap();
        assert!(inspect(s).installed.contains(&Asset::Chronicles));
    });
}

#[test]
fn damaged_or_incomplete_install_reports_actionable_names() {
    fixture(|_, s| {
        fs::write(s.game.join("h3era.Exe"), &pe(false)[..128]).unwrap();
        fs::write(s.game.join("EraLuau.dll"), pe(false)).unwrap();
        fs::remove_file(s.assets.join("MSS32.DLL")).unwrap();
        fs::remove_file(s.assets.join("dAta/VIDEO.VID")).unwrap();
        fs::write(s.assets.join("dAta/H3AB_BMP.LOD"), b"broken").unwrap();
        let issues = inspect(s).problems.join("\n");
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
        s.add("Quick", vec![("quick_savings".into(), 1)]).unwrap();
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
        assert!(platform::command(Path::new("../wine"), &s.game).is_err());
    });
}

#[test]
#[ignore = "requires game integration build, DLL, script pack and Wine on Linux"]
fn wine_game_preflight() {
    fixture(|storage, s| {
        let build = Path::new(env!("CARGO_MANIFEST_DIR")).join("../build");
        let integration = build.join("integration");
        image(&build.join("src/Game/H3ERA.EXE"), Image::Game).unwrap();
        fs::copy(
            integration.join("EraIntegration.exe"),
            s.game.join("h3era.Exe"),
        )
        .unwrap();
        for file in ["era.pack", "EraLuau.dll"] {
            fs::copy(integration.join(file), s.game.join(file)).unwrap();
        }
        // The probe runs the actual DLL and profile code. Loading game media
        // belongs to the interactive game, so header-only fixtures suffice.
        s.wine.clear();
        let data = s.assets.join("dAta");
        for file in ["hmm35wog.pac", "ERA Scripts.pac"] {
            fs::copy(data.join("H3BITMAP.LOD"), data.join(file)).unwrap();
        }
        let pack = s.game.join("era.pack");
        let catalog = Catalog::read(&pack).unwrap();
        let installed = inspect(s).installed;
        // Closing the child handle is sufficient. Wine's background
        // services can retain inherited pipes long after the child exits.
        let run = |settings: &Settings, cfg: &str| {
            let path = storage.root().join("probe.txt");
            let status = prepare_command(storage, settings, cfg)
                .unwrap()
                .arg("--check-profile")
                .stdout(File::create(&path).unwrap())
                .stderr(std::process::Stdio::null())
                .status()
                .unwrap();
            let output = fs::read_to_string(path).unwrap().replace("\r\n", "\n");
            (status, output)
        };
        for preset in Preset::ALL {
            if preset == Preset::AdvancedClasses && catalog.get("advanced_classes").is_none() {
                continue;
            }
            let entries = catalog.preset(preset).unwrap();
            let cfg = catalog.config(&entries, &installed).unwrap();
            let mode = if preset == Preset::Vanilla {
                "vanilla"
            } else {
                s.add(preset.title(), entries).unwrap();
                "modded"
            };
            let (status, output) = run(s, &cfg);
            assert!(status.success(), "{preset:?}: {status}, {output}");
            let dir = storage.profile_dir(s.current());
            let name = windows_folder(&dir, 187).unwrap();
            let assets = windows_folder(&s.assets, 236).unwrap();
            assert_eq!(
                output,
                format!("profile={name}\nsaves={name}\\Games\nassets={assets}\nmode={mode}\n")
            );
            assert!(dir.join("Games").is_dir());
            assert!(dir.join("random_maps").is_dir());
            assert!(!dir.join("playing.lock").exists());
            if mode == "modded" {
                let log = fs::read_to_string(dir.join("era.log")).unwrap();
                assert!(
                    log.lines()
                        .eq(s.current().entries.iter().map(|(id, _)| id.as_str())),
                    "{preset:?}: {log}"
                );
            } else {
                assert!(!dir.join("era.cfg").exists());
            }
        }

        // If a valid pack from another build replaces the original, the
        // Windows preflight must refuse to start with silent rule changes.
        let mut bytes = fs::read(&pack).unwrap();
        let digit = b"ERA-LUAU-1 ".len();
        bytes[digit] = if bytes[digit] == b'1' { b'2' } else { b'1' };
        fs::write(pack, bytes).unwrap();
        let cfg = catalog.config(&s.current().entries, &installed).unwrap();
        let (status, output) = run(s, &cfg);
        assert_eq!(status.code(), Some(3), "{output}");
        let dir = storage.profile_dir(s.current());
        assert!(!dir.join("playing.lock").exists());
        let log = dir.join("era.log");
        assert!(
            fs::read_to_string(log)
                .unwrap()
                .contains("package and runtime schema differ")
        );
        assert_eq!(
            fs::read_to_string(s.game.join("era.cfg")).unwrap(),
            "manual install"
        );
    });
}
