use super::*;
use std::sync::atomic::{AtomicUsize, Ordering};

/// A folder for one test, removed when the test ends.
pub struct Folder(PathBuf);

impl Folder {
    pub fn new(name: &str) -> Self {
        static COUNT: AtomicUsize = AtomicUsize::new(0);
        let id = COUNT.fetch_add(1, Ordering::Relaxed);
        let folder = format!("hd-launcher-{}-{id}-{name}", std::process::id());
        let path = std::env::temp_dir().join(folder);
        fs::create_dir_all(&path).unwrap();
        Self(fs::canonicalize(path).unwrap())
    }

    pub fn path(&self, name: &str) -> PathBuf {
        self.0.join(name)
    }

    pub fn write(&self, name: &str, text: impl AsRef<[u8]>) {
        let path = self.path(name);
        fs::create_dir_all(path.parent().unwrap()).unwrap();
        fs::write(path, text).unwrap();
    }

    pub fn read(&self, name: &str) -> String {
        fs::read_to_string(self.path(name)).unwrap()
    }
}

impl Drop for Folder {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.0);
    }
}

/// The HD mod in the installed game `game`, with what the test has written
/// there already. The player's folder is `own`.
pub fn hd_mod(folder: &Folder) -> HdData {
    folder.write("game/_HD3_Data/Common/picture.pcx", "a picture");
    if !folder.path("game/_HD3_Data/Lang/#en.ini").exists() {
        folder.write("game/_HD3_Data/Lang/#en.ini", "<Version> = 5008201");
    }
    fs::create_dir_all(folder.path("game/_HD3_Data/Settings")).unwrap();
    match HdData::look(&folders(folder)) {
        Found::Ready(hd) => hd,
        Found::Missing => panic!("no HD mod"),
        Found::Unusable(reason) => panic!("{reason}"),
    }
}

fn folders(folder: &Folder) -> GameFolders {
    GameFolders {
        player: folder.path("own"),
        installed: folder.path("game"),
    }
}

const OURS: &str = "HOMM3_DATA\0Graphics.v2.Mode\0";

fn complete_folder(folder: &Folder) {
    for name in DATA {
        let mut archive = vec![0; 200];
        if name.ends_with(".lod") {
            archive[..4].copy_from_slice(b"LOD\0");
            archive[8] = 1;
        } else {
            archive[0] = 1;
        }
        // As some installations spell them.
        folder.write(&format!("game/data/{}", name.to_uppercase()), archive);
    }
    folder.write("game/HEROES3.EXE", "MZ the original");
}

fn settings(folder: &Folder) -> Settings {
    Settings {
        program: folder.path("build"),
        complete: folder.path("game"),
        ..Settings::default()
    }
}

fn inspect(folder: &Folder) -> Installation {
    Installation::inspect(folder.path("own"), &settings(folder))
}

#[test]
fn only_this_branchs_build_is_the_game() {
    let folder = Folder::new("build");
    let program = format!("build/{PROGRAM}");
    let choose = |name: &str| GameBuild::choose(&folder.path(name));
    folder.write(&program, "Heroes III");
    assert!(choose(&program).err().unwrap().contains("not the game built"));
    // The editors know the variable and not the setting.
    folder.write(&program, "HOMM3_DATA\0");
    assert!(choose(&program).is_err());
    folder.write(&program, OURS);
    assert!(choose(&program).is_ok());
    // The folder will do when the program has its usual name.
    assert_eq!(choose("build").unwrap().program, folder.path(&program));
    assert!(choose("nothing").err().unwrap().contains("There is no"));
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
        folder.write("game", [head.as_slice(), OURS.as_bytes()].concat());
        match GameBuild::read(&folder.path("game")) {
            Ok(_) => accepted.push(system),
            Err(reason) => assert!(reason.contains(&format!("the game for {system}."))),
        }
    }
    assert_eq!(accepted, [SYSTEM]);
}

#[test]
fn a_damaged_or_missing_archive_is_named() {
    let folder = Folder::new("complete");
    complete_folder(&folder);
    let read = |name: &str| Complete::read(&folder.path(name), &folder.path("own"));
    assert_eq!(read("game").ok().unwrap().folder, folder.path("game"));
    // Its folder Data stands for the installed game.
    assert_eq!(read("game/data").ok().unwrap().folder, folder.path("game"));
    folder.write("game/data/H3SPRITE.LOD", "LOD");
    fs::remove_file(folder.path("game/data/VIDEO.VID")).unwrap();
    let reason = read("game").err().unwrap();
    assert!(
        reason.contains("Missing game files: Video.vid."),
        "{reason}"
    );
    assert!(reason.contains("Cannot use H3sprite.lod"), "{reason}");
}

/// ```text
///         own               game
/// Maps    A.h3m             a.H3M  b.h3m
/// ```
#[test]
fn the_players_files_come_before_the_installed_ones() {
    let folder = Folder::new("folders");
    folder.write("game/Maps/a.H3M", "installed");
    folder.write("game/Maps/b.h3m", "installed");
    folder.write("own/Maps/A.h3m", "the player's");
    let both = folders(&folder);
    let own = folder.path("own/Maps/A.h3m");
    assert_eq!(both.find("Maps/A.h3m"), Some(own.clone()));
    assert_eq!(
        both.find("Maps/b.h3m"),
        Some(folder.path("game/Maps/b.h3m"))
    );
    assert_eq!(both.find("Maps/c.h3m"), None);
    let maps = both.list("Maps");
    assert_eq!(maps.len(), 2);
    assert_eq!(maps["a.h3m"], own);
    // Asking for a place makes no folder.
    assert_eq!(
        both.for_writing("_HD3_Data/Settings/sod.ini"),
        folder.path("own/_HD3_Data/Settings/sod.ini")
    );
    assert!(!folder.path("own/_HD3_Data").exists());
}

/// Linux alone has two files whose names differ in capitals only.
#[cfg(target_os = "linux")]
#[test]
fn a_name_in_other_capitals_must_be_the_only_one() {
    let folder = Folder::new("capitals");
    folder.write("game/DATA/one.txt", "");
    let both = folders(&folder);
    assert_eq!(
        both.find("data/ONE.TXT"),
        Some(folder.path("game/DATA/one.txt"))
    );
    assert_eq!(
        both.for_writing("data/new.txt"),
        folder.path("own/DATA/new.txt")
    );
    folder.write("game/Data/one.txt", "");
    assert_eq!(both.find("data/one.txt"), None);
    assert_eq!(
        both.find("Data/one.txt"),
        Some(folder.path("game/Data/one.txt"))
    );
}

#[test]
fn an_hd_mod_is_whole_or_named() {
    let folder = Folder::new("hd");
    folder.write("game/HD_LauncherNative.dll", "pictures");
    folder.write("own/_HD3_Data/Packs/Mine/a.pcx", "a");
    folder.write("own/_HD3_Data/Lang/#pl.ini", "");
    let hd = hd_mod(&folder);
    let languages: Vec<_> = hd.languages.iter().map(|(name, _)| name.as_str()).collect();
    assert_eq!(languages, ["#en.ini", "#pl.ini"]);
    assert_eq!(hd.packs, ["Mine"]);
    assert_eq!(hd.launcher, Some(folder.path("game/HD_LauncherNative.dll")));
    // What the player has of an HD mod that was removed.
    fs::remove_dir_all(folder.path("game/_HD3_Data")).unwrap();
    let Found::Unusable(reason) = HdData::look(&folders(&folder)) else {
        panic!("not a whole HD mod");
    };
    assert!(reason.contains("lacks Common, Settings"), "{reason}");
}

#[test]
fn a_settings_file_stays_in_its_folder() {
    let name = |text: &str| settings_name(&crate::ini::Document::parse(text.as_bytes()));
    assert_eq!(name("<Settings> = \"sod.ini\"").unwrap(), "sod.ini");
    assert_eq!(name("<Settings> = \"..\\..\\win.ini\""), None);
    assert_eq!(name("<Settings> = \"../sod.ini\""), None);
    assert_eq!(name("<Settings> = 5"), None);
}

#[test]
fn without_an_hd_mod_the_game_is_plain_complete() {
    let folder = Folder::new("plain");
    complete_folder(&folder);
    folder.write(&format!("build/{PROGRAM}"), OURS);
    let found = inspect(&folder);
    assert_eq!(found.problems(), Vec::<String>::new());
    assert!(found.player().is_none());
    hd_mod(&folder);
    let found = inspect(&folder);
    assert_eq!(found.problems(), Vec::<String>::new());
    assert_eq!(found.player().unwrap().unwrap().name(), "sod.ini");
}

#[test]
fn programs_and_games_are_found_and_told_apart() {
    let folder = Folder::new("search");
    complete_folder(&folder);
    let program = format!("build/{PROGRAM}");
    folder.write(&program, OURS);
    folder.write("half/Data/H3bitmap.lod", "only this");
    let mut found = Discovery::default();
    for name in ["half", "game", "build", "nowhere", "game"] {
        found.candidate(&folder.path(name));
    }
    found.whole_first();
    assert_eq!(found.programs, [folder.path(&program)]);
    assert_eq!(found.complete, [folder.path("game"), folder.path("half")]);

    let mut chosen = Settings {
        complete: folder.path("half"),
        program: folder.path("cleaned away"),
        ..Settings::default()
    };
    found.choose(&mut chosen);
    assert_eq!(chosen.program, folder.path(&program));
    assert_eq!(chosen.complete, folder.path("half"));
}

/// A stand-in for the game that notes the folders it was given.
#[cfg(unix)]
#[test]
fn play_writes_the_settings_and_names_both_folders() {
    use crate::options::RENDERER;
    use std::os::unix::fs::PermissionsExt;

    let folder = Folder::new("play");
    complete_folder(&folder);
    let program = format!("build/{PROGRAM}");
    let log = folder.path("log");
    let script = format!(
        "#!/bin/sh\nprintf '%s\\n' \"$HOMM3_DATA\" \"$HOMM3_USER_DATA\" > '{}'\nexit 0\n{OURS}",
        log.display()
    );
    folder.write(&program, script);
    let rights = fs::Permissions::from_mode(0o755);
    fs::set_permissions(folder.path(&program), rights).unwrap();
    let start = |player: Option<&mut Player>| {
        let child = play(&inspect(&folder), player);
        assert!(child.unwrap().wait().unwrap().success());
        let given = [folder.path("game"), folder.path("own")];
        let given = given.map(|path| format!("{}\n", path.display()));
        assert_eq!(folder.read("log"), given.concat());
    };
    start(None);
    assert!(!folder.path("own").exists());

    let installed = "<HD+> = 0\r\n";
    folder.write("game/_HD3_Data/Settings/sod.ini", installed);
    let mut player = Player::open(&hd_mod(&folder)).unwrap();
    // The game makes a missing file itself.
    start(Some(&mut player));
    assert!(!folder.path("own").exists());
    player.set(&RENDERER, 6);
    start(Some(&mut player));
    assert_eq!(
        folder.read("own/_HD3_Data/Settings/sod.ini"),
        "<HD+> = 0\r\n<Graphics.v2.Mode> = 6\r\n"
    );
    assert_eq!(folder.read("game/_HD3_Data/Settings/sod.ini"), installed);
}
