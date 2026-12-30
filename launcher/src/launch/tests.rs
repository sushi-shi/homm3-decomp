use super::*;
use crate::options::RENDERER;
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

/// An HD mod in `hd`, with what the test has written there already.
pub fn hd_folder(folder: &Folder) -> HdData {
    folder.write("hd/_HD3_Data/Common/picture.pcx", "a picture");
    if !folder.path("hd/_HD3_Data/Lang/#en.ini").exists() {
        folder.write("hd/_HD3_Data/Lang/#en.ini", "<Version> = 5008201");
    }
    if !folder.path("hd/_HD3_Data/Settings").exists() {
        fs::create_dir(folder.path("hd/_HD3_Data/Settings")).unwrap();
    }
    HdData::read(Directory::read(&folder.path("hd")).unwrap()).unwrap()
}

/// The head of a 32-bit Windows file with some text behind it.
fn windows_file(library: bool, text: &str) -> Vec<u8> {
    let mut file = vec![0; 64];
    file[..2].copy_from_slice(b"MZ");
    file[60] = 64;
    let mut pe = [0; 26];
    pe[..6].copy_from_slice(b"PE\0\0\x4c\x01");
    pe[23] = if library { 0x21 } else { 0x01 };
    pe[24..].copy_from_slice(b"\x0b\x01");
    file.extend(pe);
    file.extend(text.as_bytes());
    file
}

const OURS: &str = "_HD3_Data\0Graphics.v2.Mode\0";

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
    for name in MEDIA {
        folder.write(&format!("game/{name}"), windows_file(true, ""));
    }
    folder.write("game/HEROES3.EXE", windows_file(false, "the original"));
}

fn settings(folder: &Folder) -> Settings {
    Settings {
        program: folder.path("build/HEROES3.EXE"),
        complete: folder.path("game"),
        hd: folder.path("hd"),
        ..Settings::default()
    }
}

#[test]
fn only_this_branchs_build_is_the_game() {
    let folder = Folder::new("build");
    folder.write("build/heroes3.exe", windows_file(false, "Heroes III"));
    let read = || GameBuild::read(&folder.path("build/heroes3.exe"));
    assert!(read().err().unwrap().contains("not the game built"));
    folder.write("build/heroes3.exe", windows_file(false, OURS));
    assert!(!read().unwrap().is_hd_program());
    // The folder will do when the program has its usual name.
    let chosen = GameBuild::choose(&folder.path("build")).unwrap();
    assert_eq!(chosen.program, folder.path("build/heroes3.exe"));
    folder.write("build/heroes3.exe", "no program");
    assert!(read().is_err());
    assert!(GameBuild::choose(&folder.path("nothing")).is_err());
}

#[test]
fn a_damaged_or_missing_archive_is_named() {
    let folder = Folder::new("complete");
    complete_folder(&folder);
    let read = || Complete::read(Directory::read(&folder.path("game")).unwrap());
    assert!(read().is_ok());
    folder.write("game/data/H3SPRITE.LOD", "LOD");
    fs::remove_file(folder.path("game/mss32.dll")).unwrap();
    let reason = read().err().unwrap();
    assert!(
        reason.contains("Missing game files: mss32.dll."),
        "{reason}"
    );
    assert!(reason.contains("Cannot use H3sprite.lod"), "{reason}");
}

#[test]
fn archives_that_the_game_may_not_write_are_named() {
    let folder = Folder::new("read-only");
    complete_folder(&folder);
    let lock = |name: &str, locked: bool| {
        let path = folder.path(name);
        let mut rights = fs::metadata(&path).unwrap().permissions();
        rights.set_readonly(locked);
        fs::set_permissions(&path, rights).unwrap();
    };
    let read = || Complete::read(Directory::read(&folder.path("game")).unwrap());
    // The game only reads the sounds.
    lock("game/data/HEROES3.SND", true);
    assert!(read().is_ok());
    lock("game/data/H3SPRITE.LOD", true);
    let reason = read().err().unwrap();
    assert!(reason.contains("Read-only: H3sprite.lod."), "{reason}");
    lock("game/data/H3SPRITE.LOD", false);
    lock("game/data/HEROES3.SND", false);
    assert!(read().is_ok());
}

#[test]
fn the_hd_data_may_be_chosen_itself() {
    let folder = Folder::new("hd");
    hd_folder(&folder);
    let data = folder.path("hd/_HD3_Data");
    let hd = HdData::read(Directory::read(&data).unwrap()).unwrap();
    assert_eq!(hd.folder, folder.path("hd"));
    assert_eq!(hd.languages.len(), 1);
    assert_eq!(hd.languages[0].0, "#en.ini");
    assert_eq!(hd.launcher, None);
    fs::remove_dir_all(data.join("Common")).unwrap();
    let reason = HdData::read(Directory::read(&data).unwrap()).err().unwrap();
    assert!(reason.contains("lacks Common"), "{reason}");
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
fn without_hd_data_the_game_is_plain_complete() {
    let folder = Folder::new("plain");
    complete_folder(&folder);
    folder.write("build/HEROES3.EXE", windows_file(false, OURS));
    let store = Storage::at(folder.path("home")).unwrap();
    let mut chosen = settings(&folder);
    let wrong = |found: &Installation, chosen: &Settings| {
        found.problems(chosen).join("\n").contains("no _HD3_Data")
    };
    chosen.hd = PathBuf::new();
    let found = Installation::inspect(&store, &chosen);
    assert!(found.player(&store).is_none());
    assert!(!wrong(&found, &chosen));

    // A chosen folder without the data is a mistake, not a wish for Complete.
    chosen.hd = folder.path("game");
    let found = Installation::inspect(&store, &chosen);
    assert!(wrong(&found, &chosen));
}

#[test]
fn the_settings_lie_where_the_game_will_look() {
    let folder = Folder::new("places");
    complete_folder(&folder);
    hd_folder(&folder);
    folder.write("build/HEROES3.EXE", windows_file(false, OURS));
    let store = Storage::at(folder.path("home")).unwrap();
    let mut chosen = settings(&folder);
    let place = |chosen: &Settings| {
        let found = Installation::inspect(&store, chosen);
        let player = found.player(&store).unwrap().unwrap();
        assert_eq!(player.name(), "sod.ini");
        player.path().to_path_buf()
    };
    assert_eq!(
        place(&chosen),
        folder.path("home/hd/_HD3_Data/Settings/sod.ini")
    );
    // The build copied into the folder of the HD mod, as the README says. It
    // finds the data there whatever folder was chosen.
    folder.write("hd/HEROES3.EXE", windows_file(false, OURS));
    chosen.program = folder.path("hd/HEROES3.EXE");
    chosen.hd = folder.path("elsewhere");
    assert_eq!(place(&chosen), folder.path("hd/_HD3_Data/Settings/sod.ini"));
}

#[test]
fn an_hd_program_is_a_copy_in_the_games_folder() {
    let folder = Folder::new("hd-program");
    complete_folder(&folder);
    hd_folder(&folder);
    folder.write("build/HEROES3.EXE", windows_file(false, OURS));
    let store = Storage::at(folder.path("home")).unwrap();
    let mut chosen = settings(&folder);
    // The HD mod in a folder without the game would leave it without Data.
    let found = Installation::inspect(&store, &chosen);
    assert_eq!(found.hd_program_folder(), None);
    assert!(found.create_hd_program(&folder.path("hd/A.exe")).is_err());

    fs::rename(folder.path("hd/_HD3_Data"), folder.path("game/_HD3_Data")).unwrap();
    chosen.hd = folder.path("game");
    let found = Installation::inspect(&store, &chosen);
    assert_eq!(found.hd_program_folder(), Some(&*folder.path("game")));
    assert!(
        found
            .create_hd_program(&folder.path("build/A.exe"))
            .is_err()
    );
    let original = fs::read(folder.path("game/HEROES3.EXE")).unwrap();
    assert!(
        found
            .create_hd_program(&folder.path("game/HEROES3.EXE"))
            .is_err()
    );
    assert_eq!(fs::read(folder.path("game/HEROES3.EXE")).unwrap(), original);
    let program = found.create_hd_program(&folder.path("game/Mine")).unwrap();
    assert_eq!(program, folder.path("game/Mine.exe"));

    chosen.program = program;
    let found = Installation::inspect(&store, &chosen);
    assert!(found.game.ready().unwrap().is_hd_program());
    assert_eq!(found.hd_program_folder(), None);
}

#[test]
fn the_folder_for_the_game_follows_its_sources() {
    let folder = Folder::new("together");
    folder.write("build/HEROES3.EXE", windows_file(false, OURS));
    folder.write("hd/HD_VGL2.dll", "filters");
    folder.write("hd/_HD3_Data/Settings/#default#sod.ini", "<HD+> = 1");
    folder.write("hd/_HD3_Data/Settings/sod.ini", "<HD+> = 0");
    folder.write("hd/_HD3_Data/Packs/Mine/a.pcx", "a");
    folder.write("hd/_HD3_Data/HD3_Update.exe", "not for the game");
    let game = GameBuild::read(&folder.path("build/HEROES3.EXE")).unwrap();
    let target = folder.path("home/hd");
    fs::create_dir_all(&target).unwrap();
    let program = folder::put_together(&target, &game, &hd_folder(&folder)).unwrap();
    assert_eq!(program, target.join("HEROES3.EXE"));
    assert_eq!(fs::read(&program).unwrap(), windows_file(false, OURS));
    assert_eq!(folder.read("home/hd/HD_VGL2.dll"), "filters");
    assert_eq!(folder.read("home/hd/_HD3_Data/Packs/Mine/a.pcx"), "a");
    assert_eq!(
        folder.read("home/hd/_HD3_Data/Settings/#default#sod.ini"),
        "<HD+> = 1"
    );
    // The player's file is not the folder's business.
    assert!(!folder.path("home/hd/_HD3_Data/Settings/sod.ini").exists());
    assert!(!folder.path("home/hd/_HD3_Data/HD3_Update.exe").exists());

    folder.write("home/hd/_HD3_Data/Settings/sod.ini", "<HD+> = 1 {mine}");
    folder.write("home/hd/HD_CRASH_LOG.TXT", "kept");
    folder.write("hd/_HD3_Data/Packs/Mine/a.pcx", "another");
    folder.write("hd/_HD3_Data/Packs/New/b.pcx", "b");
    folder.write("hd/_HD3_Data/Common/deep/c.pcx", "c");
    fs::remove_file(folder.path("hd/_HD3_Data/Common/picture.pcx")).unwrap();
    fs::remove_file(folder.path("hd/HD_VGL2.dll")).unwrap();
    let hd = HdData::read(Directory::read(&folder.path("hd")).unwrap()).unwrap();
    folder::put_together(&target, &game, &hd).unwrap();
    assert_eq!(folder.read("home/hd/_HD3_Data/Packs/Mine/a.pcx"), "another");
    assert_eq!(folder.read("home/hd/_HD3_Data/Packs/New/b.pcx"), "b");
    assert_eq!(folder.read("home/hd/_HD3_Data/Common/deep/c.pcx"), "c");
    assert!(!folder.path("home/hd/_HD3_Data/Common/picture.pcx").exists());
    assert!(!folder.path("home/hd/HD_VGL2.dll").exists());
    assert_eq!(
        folder.read("home/hd/_HD3_Data/Settings/sod.ini"),
        "<HD+> = 1 {mine}"
    );
    assert_eq!(folder.read("home/hd/HD_CRASH_LOG.TXT"), "kept");
    // Nothing goes the other way.
    assert_eq!(folder.read("hd/_HD3_Data/Settings/sod.ini"), "<HD+> = 0");
}

#[test]
fn folders_are_found_and_told_apart() {
    let folder = Folder::new("search");
    complete_folder(&folder);
    hd_folder(&folder);
    folder.write("build/HEROES3.EXE", windows_file(false, OURS));
    folder.write("half/Data/H3bitmap.lod", "only this");
    let mut found = Discovery::outside(&folder.path("home"));
    for name in ["half", "game", "hd", "build", "nowhere", "game"] {
        found.candidate(&folder.path(name));
    }
    found.whole_first();
    // The original HEROES3.EXE in the game's folder is not a build.
    assert_eq!(found.programs, [folder.path("build/HEROES3.EXE")]);
    assert_eq!(found.complete, [folder.path("game"), folder.path("half")]);
    assert_eq!(found.hd, [folder.path("hd")]);

    let mut chosen = Settings {
        complete: folder.path("half"),
        program: folder.path("cleaned away"),
        ..Settings::default()
    };
    found.choose(&mut chosen);
    assert_eq!(chosen.program, folder.path("build/HEROES3.EXE"));
    assert_eq!(chosen.complete, folder.path("half"));
    assert_eq!(chosen.hd, folder.path("hd"));
}

#[cfg(unix)]
mod wine {
    use super::*;
    use std::os::unix::fs::{PermissionsExt, symlink};

    /// A stand-in for Wine that notes its folder and its arguments.
    fn stand_in(folder: &Folder) -> PathBuf {
        let log = folder.path("log");
        let script = format!(
            "#!/bin/sh\npwd > '{0}'\nprintf '%s\\n' \"$@\" >> '{0}'\n",
            log.display()
        );
        folder.write("wine", script);
        let wine = folder.path("wine");
        fs::set_permissions(&wine, fs::Permissions::from_mode(0o755)).unwrap();
        wine
    }

    #[test]
    fn drives_are_found_without_asking_wine() {
        let folder = Folder::new("drives");
        fs::create_dir_all(folder.path("drive_c/games")).unwrap();
        fs::create_dir_all(folder.path("dosdevices")).unwrap();
        symlink("../drive_c", folder.path("dosdevices/c:")).unwrap();
        symlink("/", folder.path("dosdevices/z:")).unwrap();
        let path =
            |name: &str| platform::drive_path(&folder.path("dosdevices"), &folder.path(name));
        assert_eq!(path("drive_c/games").unwrap(), "C:\\games");
        assert!(path("elsewhere").unwrap().starts_with("Z:\\"));
        assert!(path("a:b").is_err());
        let fresh = platform::drive_path(&folder.path("no prefix"), Path::new("/a/b"));
        assert_eq!(fresh.unwrap(), "Z:\\a\\b");
    }

    #[test]
    fn play_writes_the_settings_and_starts_the_copy_in_the_games_folder() {
        let folder = Folder::new("play");
        complete_folder(&folder);
        hd_folder(&folder);
        folder.write("build/HEROES3.EXE", windows_file(false, OURS));
        let store = Storage::at(folder.path("home")).unwrap();
        let mut chosen = settings(&folder);
        chosen.wine = stand_in(&folder);
        let start = |chosen: &Settings, player: Option<&mut Player>| {
            let found = Installation::inspect(&store, chosen);
            assert_eq!(found.problems(chosen), Vec::<String>::new());
            let child = play(&store, chosen, &found, player);
            assert!(child.unwrap().wait().unwrap().success());
            folder.read("log")
        };
        let found = Installation::inspect(&store, &chosen);
        let mut player = found.player(&store).unwrap().unwrap();
        player.set(&RENDERER, 6);
        let program = folder.path("home/hd/HEROES3.EXE");
        let expected = format!("{}\n{}\n", folder.path("game").display(), program.display());
        assert_eq!(start(&chosen, Some(&mut player)), expected);
        assert_eq!(
            folder.read("home/hd/_HD3_Data/Settings/sod.ini"),
            "<Graphics.v2.Mode> = 6\r\n"
        );

        // Complete runs in a small desktop, straight from the build.
        chosen.hd = PathBuf::new();
        let log = start(&chosen, None);
        assert!(log.contains("explorer\n/desktop=H3HD,800x600\n"), "{log}");
        assert!(log.trim_end().ends_with("build\\HEROES3.EXE"), "{log}");
    }
}
