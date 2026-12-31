use super::*;
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::{Mutex, MutexGuard, PoisonError};

/// A folder for one test, removed when the test ends. Its name has what a
/// player's folders have. The tests with folders run one at a time: a program
/// that one of them starts has the lock files of all for a moment, until it
/// replaces the copy of this process.
struct Folder(PathBuf, #[allow(dead_code)] MutexGuard<'static, ()>);

impl Folder {
    fn new(name: &str) -> Self {
        static COUNT: AtomicUsize = AtomicUsize::new(0);
        static TURN: Mutex<()> = Mutex::new(());
        let turn = TURN.lock().unwrap_or_else(PoisonError::into_inner);
        let id = COUNT.fetch_add(1, Ordering::Relaxed);
        let folder = format!("era-launcher-{}-{id} Zoë's {name}", std::process::id());
        let path = std::env::temp_dir().join(folder);
        fs::create_dir_all(&path).unwrap();
        Self(folders::real(&path).unwrap(), turn)
    }

    fn path(&self, name: &str) -> PathBuf {
        self.0.join(name)
    }

    fn write(&self, name: &str, text: impl AsRef<[u8]>) {
        let path = self.path(name);
        fs::create_dir_all(path.parent().unwrap()).unwrap();
        fs::write(path, text).unwrap();
    }

    fn storage(&self) -> Storage {
        Storage::at(self.path("own/h3era"), None).unwrap()
    }

    fn settings(&self) -> Settings {
        let mut settings = Settings::default();
        settings.game = self.path("build");
        settings.assets = self.path("game");
        settings
    }

    /// An installed game with these names in other capitals than asked for.
    fn install_complete(&self) {
        for name in DATA {
            self.write(&format!("game/data/{}", name.to_uppercase()), archive(name));
        }
        fs::create_dir_all(self.path("game/MAPS")).unwrap();
    }

    fn install_build(&self, program: impl AsRef<[u8]>, pack: u32) {
        let name = format!("build/{PROGRAM}");
        self.write(&name, program);
        allow_to_run(&self.path(&name));
        self.write("build/era.pack", pack_text(pack));
    }
}

impl Drop for Folder {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.0);
    }
}

#[cfg(unix)]
fn allow_to_run(program: &Path) {
    use std::os::unix::fs::PermissionsExt;
    fs::set_permissions(program, fs::Permissions::from_mode(0o755)).unwrap();
}

#[cfg(not(unix))]
fn allow_to_run(_: &Path) {}

const OURS: &str = "\0H3ERA-SCHEMA:7\0";

/// The shortest archive with one entry.
fn archive(name: &str) -> Vec<u8> {
    let mut archive = vec![0; 200];
    if name.ends_with(".snd") || name.ends_with(".vid") {
        archive[0] = 1;
    } else {
        archive[..4].copy_from_slice(b"LOD\0");
        archive[8] = 1;
    }
    archive
}

/// A pack with the one rule "market".
fn pack_text(schema: u32) -> String {
    let rule = concat!(
        "--!strict\n",
        r#"--@feature {"group":"Towns","description":"A rule.","presets":[]}"#,
        "\n"
    );
    format!("ERA-LUAU-2 {schema}\nmod market 1 {}\n{rule}", rule.len())
}

fn problems(folder: &Folder) -> Vec<String> {
    inspect(&folder.storage(), &folder.settings()).problems
}

#[test]
fn only_this_branchs_build_is_the_game() {
    let folder = Folder::new("build");
    folder.install_build("Heroes III", 7);
    let find = || GameBuild::find(&folder.path("build"));
    assert!(find().unwrap_err().contains("not an ERA Rules build"));
    // A number that no build has.
    folder.install_build("H3ERA-SCHEMA:77777777777\0H3ERA-SCHEMA:x\0", 7);
    assert!(find().is_err());
    folder.install_build(OURS, 7);
    assert_eq!(find().unwrap().schema, 7);
    let nothing = GameBuild::find(&folder.path("nothing"));
    assert!(nothing.unwrap_err().contains("There is no"));
}

#[test]
fn a_build_for_another_system_is_named() {
    let folder = Folder::new("system");
    let mut accepted = Vec::new();
    for (head, system) in [
        (b"MZ\x90\0", "Windows"),
        (b"\x7fELF", "Linux"),
        (b"\xcf\xfa\xed\xfe", "a Mac"),
    ] {
        folder.install_build([head.as_slice(), OURS.as_bytes()].concat(), 7);
        match GameBuild::find(&folder.path("build")) {
            Ok(_) => accepted.push(system),
            Err(reason) => assert!(reason.contains(&format!("the game for {system}."))),
        }
    }
    assert_eq!(accepted, [SYSTEM]);
}

#[cfg(unix)]
#[test]
fn a_program_without_the_right_to_run_is_named() {
    use std::os::unix::fs::PermissionsExt;
    let folder = Folder::new("rights");
    folder.install_build(OURS, 7);
    let program = folder.path(&format!("build/{PROGRAM}"));
    fs::set_permissions(&program, fs::Permissions::from_mode(0o644)).unwrap();
    let reason = GameBuild::read(&program).unwrap_err();
    assert!(reason.contains("chmod +x"), "{reason}");
}

#[test]
fn the_game_and_its_pack_are_of_one_version() {
    let folder = Folder::new("versions");
    folder.install_complete();
    folder.install_build(OURS, 7);
    assert_eq!(problems(&folder), Vec::<String>::new());
    folder.install_build(OURS, 8);
    assert!(problems(&folder)[0].contains("versions differ"));

    // Another pack comes before the one beside the game.
    folder.write("mine/my rules.pack", pack_text(7));
    let mut settings = folder.settings();
    settings.pack = folder.path("mine/my rules.pack");
    let report = inspect(&folder.storage(), &settings);
    assert_eq!(report.problems, Vec::<String>::new());
    assert_eq!(report.pack, Some(settings.pack.clone()));
    settings.pack = folder.path("mine/gone.pack");
    let report = inspect(&folder.storage(), &settings);
    assert!(report.problems[0].contains("There is no script pack"));
}

#[test]
fn a_damaged_or_missing_archive_is_named() {
    let folder = Folder::new("complete");
    folder.install_complete();
    folder.install_build(OURS, 7);
    // Its folder Data stands for the installed game.
    let named = complete_folder(&folder.path("game/data"));
    assert_eq!(named.unwrap(), folder.path("game"));
    folder.write("game/data/H3SPRITE.LOD", "LOD");
    fs::remove_file(folder.path("game/data/VIDEO.VID")).unwrap();
    let found = problems(&folder).join("\n");
    assert!(found.contains("in Data. Video.vid"), "{found}");
    assert!(found.contains("Cannot read Data/H3sprite.lod"), "{found}");
}

#[test]
fn the_mods_are_found_in_both_folders() {
    let folder = Folder::new("mods");
    folder.install_complete();
    folder.install_build(OURS, 7);
    let install = |place: &str| folder.write(place, archive("a.pac"));
    install("game/data/BATTLEQUEUE.PAC");
    install("game/mods/wog/DATA/hmm35wog.pac");
    install("own/h3era/resources/Mods/TrainerX/Data/trainer.pac");
    folder.write("game/Mods.txt", "not a folder");
    let report = inspect(&folder.storage(), &folder.settings());
    assert_eq!(
        report.installed,
        [Asset::Wog, Asset::BattleQueue, Asset::Trainer]
    );
    assert_eq!(report.problems, Vec::<String>::new());
}

#[test]
fn the_hd_mod_is_found_where_the_game_looks() {
    let folder = Folder::new("hd");
    folder.install_complete();
    let storage = folder.storage();
    let mut settings = folder.settings();
    let profile = storage.profile_dir(settings.current());
    assert!(!hd_mod(&storage, &settings));
    // Settings alone are what is left of a mod that was taken away.
    fs::create_dir_all(profile.join("_HD3_Data/Settings")).unwrap();
    assert!(!hd_mod(&storage, &settings));
    fs::create_dir_all(profile.join("_HD3_Data/Common")).unwrap();
    assert!(hd_mod(&storage, &settings));
    // It belongs to this profile alone.
    settings.duplicate("Another").unwrap();
    assert!(!hd_mod(&storage, &settings));
    // One in the installed game serves every profile.
    folder.write("game/_hd3_data/COMMON/Common.lod", "");
    assert!(hd_mod(&storage, &settings));
}

#[test]
fn hd_has_a_turn_order_of_its_own() {
    use crate::catalog::Selection;
    use crate::setup::Setup;
    let folder = Folder::new("advice");
    folder.install_complete();
    folder.install_build(OURS, 7);
    let storage = folder.storage();
    let mut settings = folder.settings();
    settings
        .add("Mine", Selection::from(["market".into()]))
        .unwrap();
    let mut setup = Setup::new(&storage, &mut settings, Discovery::default());
    let queue = |setup: &Setup, settings: &Settings| {
        let tips = setup.advice(settings.current());
        tips.iter().any(|tip| tip.contains("BattleQueue.pac"))
    };
    assert!(queue(&setup, &settings));
    folder.write("game/_HD3_Data/Common/Common.lod", "");
    setup.refresh(&storage, &settings);
    assert!(!queue(&setup, &settings));
}

/// Linux alone has two files whose names differ in capitals only.
#[cfg(target_os = "linux")]
#[test]
fn a_name_in_other_capitals_must_be_the_only_one() {
    let folder = Folder::new("capitals");
    folder.write("game/DATA/one.txt", "");
    let find = |name: &str| folders::find(&folder.path("game"), name);
    let first = folder.path("game/DATA/one.txt");
    assert_eq!(find("data/ONE.TXT"), Some(first));
    folder.write("game/Data/one.txt", "");
    assert_eq!(find("data/one.txt"), None);
    let second = folder.path("game/Data/one.txt");
    assert_eq!(find("Data/one.txt"), Some(second));
}

#[test]
fn builds_and_games_are_found_and_told_apart() {
    let folder = Folder::new("search");
    folder.install_complete();
    folder.install_build(OURS, 7);
    folder.write("scripts/era.pack", pack_text(7));
    let mut found = Discovery::default();
    for name in ["scripts", "game", "build", "nowhere", "build", "game/data"] {
        found.candidate(&folder.path(name));
    }
    let builds = [folder.path("scripts"), folder.path("build")];
    assert_eq!(found.games, builds);
    assert_eq!(found.assets, [folder.path("game")]);

    // A folder that is there stays, and only a whole build replaces a lost one.
    let mut chosen = folder.path("scripts");
    found.select_game(&mut chosen);
    assert_eq!(chosen, folder.path("scripts"));
    chosen = folder.path("cleaned away");
    found.select_game(&mut chosen);
    assert_eq!(chosen, folder.path("build"));
}

#[test]
fn a_profile_is_in_use_only_while_its_game_holds_it() {
    let folder = Folder::new("lock");
    let storage = folder.storage();
    let settings = folder.settings();
    let profile = settings.current();
    storage.require_editable(profile).unwrap();
    let dir = storage.profile_dir(profile);
    fs::create_dir_all(&dir).unwrap();
    let held = File::create(dir.join("playing.lock")).unwrap();
    held.lock().unwrap();
    let reason = storage.require_editable(profile).unwrap_err();
    assert!(reason.contains("is being played"), "{reason}");
    // The game ended or crashed, and its file is still there.
    drop(held);
    storage.require_editable(profile).unwrap();
}

#[test]
fn settings_with_choices_that_are_gone_still_load() {
    let folder = Folder::new("settings");
    let text = r#"{"profiles":[{"id":5,"name":"Mine","entries":[["market",1]]}],"active":0,
        "game":"","assets":"","wine":"/usr/bin/wine","wine_display":"desktop","battle_view":"wide"}"#;
    folder.write("own/h3era/launcher.json", text);
    let settings = folder.storage().load().unwrap();
    assert_eq!(settings.current().name, "Mine");
    assert!(settings.wide_battles());
    assert_eq!(settings.pack, PathBuf::new());
}

/// A stand-in for the game that notes what it was given.
#[cfg(unix)]
#[test]
fn play_names_the_folders_of_the_profile() {
    use crate::catalog::Selection;
    const GIVEN: [&str; 6] = [
        "HOMM3_DATA",
        "HOMM3_USER_DATA",
        "H3ERA_PROFILE",
        "H3ERA_PACK",
        "H3ERA_RESOURCES",
        "H3ERA_WIDE_BATTLES",
    ];
    let folder = Folder::new("play");
    folder.install_complete();
    let notes = GIVEN.map(|name| format!("printf '%s\\n' \"${name}\"\n"));
    let script = format!(
        "#!/bin/sh\n{{\n{}}} > \"$HOMM3_USER_DATA/given\"\nexit 0\n{OURS}",
        notes.concat()
    );
    folder.install_build(script, 7);
    fs::create_dir_all(folder.path("own/h3era/resources")).unwrap();
    let storage = folder.storage();
    let mut settings = folder.settings();
    let given = |settings: &Settings, config: &str| {
        let mut child = play(&storage, settings, config).unwrap();
        assert!(child.wait().unwrap().success());
        let dir = storage.profile_dir(settings.current());
        assert!(dir.join("Games").is_dir());
        let given = fs::read_to_string(dir.join("given")).unwrap();
        (dir, given.lines().map(PathBuf::from).collect::<Vec<_>>())
    };

    let (dir, vanilla) = given(&settings, "");
    let (game, pack) = (folder.path("game"), folder.path("build/era.pack"));
    let none = PathBuf::new();
    assert_eq!(
        vanilla,
        [&game, &dir, &dir, &pack, &none, &none].map(PathBuf::clone)
    );
    assert!(!dir.join("era.cfg").exists());

    let rules = Selection::from(["market".into()]);
    settings.add("Märkte", rules).unwrap();
    let (dir, era) = given(&settings, "market 1\n");
    let (resources, wide) = (folder.path("own/h3era/resources"), PathBuf::from("1"));
    assert_eq!(
        era,
        [&game, &dir, &dir, &pack, &resources, &wide].map(PathBuf::clone)
    );
    let config = fs::read_to_string(dir.join("era.cfg")).unwrap();
    assert!(config.ends_with("\nmarket 1\n"), "{config}");
    // The rules in the launcher and in the pack must agree.
    assert!(play(&storage, &settings, "other 1\n").is_err());
}
