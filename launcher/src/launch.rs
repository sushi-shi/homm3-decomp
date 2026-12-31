//! Find and check what a game needs, and start it.
//!
//! ```text
//! this branch's build    heroes3, Heroes III.exe or Heroes III.app
//! HOMM3_DATA             the installed Heroes III Complete, only read:
//!                          Data, Maps, MP3
//!                          _HD3_Data     when the HD mod is installed
//! HOMM3_USER_DATA        the player's folder, where the game writes:
//!                          settings, saved games, sessions
//!                          _HD3_Data/Settings/sod.ini
//! ```
//!
//! The game takes both folders for one and looks into the player's first
//! (`launch/folders.rs`), so `_HD3_Data` works in either. With it the HD
//! features are on (`THDOptions::Load`).

use crate::player::{self, Player};
use crate::storage::Settings;
use folders::GameFolders;
use std::fs::{self, File};
use std::io::{self, Read};
use std::path::{Path, PathBuf};
use std::process::{Child, Command};

mod discovery;
mod folders;

pub use discovery::{Discovery, discover};

/// The game's file in the folder it was built into or copied to, that
/// folder in a source checkout, and the system as a player calls it.
#[cfg(windows)]
mod built {
    pub const PROGRAM: &str = "Heroes III.exe";
    pub const BUILDS: [&str; 3] = ["build/windows/Game", "build/windows", "result/bin"];
    pub const SYSTEM: &str = "Windows";
}

#[cfg(target_os = "macos")]
mod built {
    pub const PROGRAM: &str = "Heroes III.app/Contents/MacOS/Heroes III";
    pub const BUILDS: [&str; 1] = ["build/mac/Game"];
    pub const SYSTEM: &str = "a Mac";
}

#[cfg(not(any(windows, target_os = "macos")))]
mod built {
    pub const PROGRAM: &str = "heroes3";
    pub const BUILDS: [&str; 2] = ["build/linux/Game", "result/bin"];
    pub const SYSTEM: &str = "Linux";
}

use built::{BUILDS, PROGRAM, SYSTEM};

const HD_DATA: &str = "_HD3_Data";
const HD_LAUNCHER: &str = "HD_LauncherNative.dll";

/// Something of the player's: none yet, one that will not do and why, or one
/// that has been checked.
pub enum Found<T> {
    Missing,
    Unusable(String),
    Ready(T),
}

impl<T> Found<T> {
    fn check(path: &Path, read: impl FnOnce(&Path) -> Result<T, String>) -> Self {
        if path.as_os_str().is_empty() {
            return Self::Missing;
        }
        if !path.is_absolute() {
            return Self::Unusable("Enter the whole path.".into());
        }
        match read(path) {
            Ok(found) => Self::Ready(found),
            Err(reason) => Self::Unusable(reason),
        }
    }

    pub fn ready(&self) -> Option<&T> {
        match self {
            Self::Ready(found) => Some(found),
            Self::Missing | Self::Unusable(_) => None,
        }
    }

    /// The same with the path alone, for the player to see.
    pub fn place(&self, path: impl FnOnce(&T) -> &PathBuf) -> Found<PathBuf> {
        match self {
            Self::Missing => Found::Missing,
            Self::Unusable(reason) => Found::Unusable(reason.clone()),
            Self::Ready(found) => Found::Ready(path(found).clone()),
        }
    }
}

/// A program built from this branch for this system.
pub struct GameBuild {
    pub program: PathBuf,
}

/// The system that a program was made for, by the first bytes of its file.
fn made_for(program: &[u8]) -> Option<&'static str> {
    match program {
        [b'M', b'Z', ..] => Some("Windows"),
        [0x7f, b'E', b'L', b'F', ..] => Some("Linux"),
        [0xcf, 0xfa, 0xed, 0xfe, ..] | [0xca, 0xfe, 0xba, 0xbe, ..] => Some("a Mac"),
        _ => None,
    }
}

fn holds(bytes: &[u8], text: &[u8]) -> bool {
    bytes.windows(text.len()).any(|part| part == text)
}

impl GameBuild {
    /// More than a build with everything a debugger wants.
    const LARGEST: u64 = 512 << 20;

    fn read(program: &Path) -> Result<Self, String> {
        let bytes = || -> io::Result<Vec<u8>> {
            let mut bytes = Vec::new();
            let file = File::open(program)?;
            file.take(Self::LARGEST).read_to_end(&mut bytes)?;
            Ok(bytes)
        };
        let bytes = bytes().map_err(|e| match e.kind() {
            io::ErrorKind::NotFound => format!("There is no {}.", program.display()),
            _ => format!("Cannot use {} ({e}).", program.display()),
        })?;
        // The variable is read by every program of this branch, and only the
        // game has the setting.
        if !holds(&bytes, b"HOMM3_DATA") || !holds(&bytes, b"Graphics.v2.Mode\0") {
            return Err(format!(
                "{} is not the game built from this branch.",
                program.display()
            ));
        }
        match made_for(&bytes) {
            Some(system) if system != SYSTEM => Err(format!(
                "{} is the game for {system}. Choose the one for {SYSTEM}.",
                program.display()
            )),
            _ => Ok(Self {
                program: program.to_path_buf(),
            }),
        }
    }

    /// The program that the player has chosen: the file, or the folder that
    /// holds it under its usual name.
    fn choose(path: &Path) -> Result<Self, String> {
        if !path.is_dir() {
            return Self::read(path);
        }
        let inside = folders::find(path, PROGRAM);
        // A Mac shows an application, which is a folder, as one file.
        #[cfg(target_os = "macos")]
        let inside = inside.or_else(|| folders::find(path, "Contents/MacOS/Heroes III"));
        Self::read(&inside.unwrap_or_else(|| path.join(PROGRAM)))
    }
}

const DATA: [&str; 8] = [
    "H3bitmap.lod",
    "H3sprite.lod",
    "H3ab_bmp.lod",
    "H3ab_spr.lod",
    "Heroes3.snd",
    "H3ab_ahd.snd",
    "Video.vid",
    "H3ab_ahd.vid",
];

/// An installed Heroes III Complete with every file the game cannot start
/// without, and the HD mod as the game finds it.
pub struct Complete {
    pub folder: PathBuf,
    /// Without it the game is plain Complete.
    pub hd: Found<HdData>,
}

// The game takes the number of entries as it stands and reads that many.
// Check the head of the archive and its length, never the artwork.
fn archive(path: &Path) -> io::Result<()> {
    let mut file = File::open(path)?;
    let mut header = [0; 12];
    file.read_exact(&mut header)?;
    let ext = path.extension().unwrap_or_default().to_ascii_lowercase();
    let (start, width, count) = match ext.to_str() {
        Some("snd") => (4, 48, &header[0..4]),
        Some("vid") => (4, 44, &header[0..4]),
        _ if &header[..4] == b"LOD\0" => (92, 32, &header[8..12]),
        _ => return Err(io::Error::other("expected a LOD archive")),
    };
    let count = u32::from_le_bytes([count[0], count[1], count[2], count[3]]);
    if count == 0 || start + width * u64::from(count) > file.metadata()?.len() {
        return Err(io::Error::other("empty or incomplete archive"));
    }
    Ok(())
}

impl Complete {
    /// The folder of an installed game. Whoever names its folder Data means
    /// the one above, for the game as well.
    fn folder(named: &Path) -> Result<PathBuf, String> {
        let folder = folders::real(named)
            .map_err(|e| format!("Cannot open {} ({e}).", named.display()))?;
        let name = folder.file_name().unwrap_or_default();
        Ok(match folder.parent() {
            Some(above) if name.eq_ignore_ascii_case("Data") => above.to_path_buf(),
            _ => folder,
        })
    }

    /// Whether the folder has the game's archives, or which it lacks.
    fn whole(folder: &Path) -> Result<(), String> {
        let data = folders::find(folder, "Data")
            .ok_or("This folder has no Data folder. Choose the installed game.")?;
        let mut missing = Vec::new();
        let mut problems = Vec::new();
        for name in DATA {
            match folders::find(&data, name).map(|path| archive(&path)) {
                Some(Ok(())) => {}
                Some(Err(e)) => problems.push(format!("Cannot use {name} ({e}).")),
                None => missing.push(name),
            }
        }
        if !missing.is_empty() {
            problems.insert(0, format!("Missing game files: {}.", missing.join(", ")));
        }
        if problems.is_empty() {
            Ok(())
        } else {
            Err(problems.join("\n"))
        }
    }

    fn read(named: &Path, player: &Path) -> Result<Self, String> {
        let folder = Self::folder(named)?;
        Self::whole(&folder)?;
        let folders = GameFolders {
            player: player.to_path_buf(),
            installed: folder.clone(),
        };
        Ok(Self {
            hd: HdData::look(&folders),
            folder,
        })
    }
}

/// The player's HD mod, which the game reads from `_HD3_Data`.
pub struct HdData {
    /// The folder `_HD3_Data`.
    pub folder: PathBuf,
    /// The player's file. It need not be there yet.
    pub settings: PathBuf,
    /// The same file in the installed game, which the HD mod's own launcher
    /// has written. The game reads it as long as the player has none.
    pub installed_settings: Option<PathBuf>,
    /// The two files whose values stand behind the player's.
    pub shipped_settings: Option<PathBuf>,
    pub common_settings: Option<PathBuf>,
    /// The library of HD's launcher, which holds the pictures of its window.
    pub launcher: Option<PathBuf>,
    /// The language the edition starts with, when it names one.
    pub edition_language: Option<Vec<u8>>,
    /// The files in `Lang`: their names, as sod.ini has them, and places.
    pub languages: Vec<(String, PathBuf)>,
    /// The folders in `Packs`.
    pub packs: Vec<String>,
}

/// The settings file named by the edition. Only a plain file name counts.
fn settings_name(edition: &crate::ini::Document) -> Option<String> {
    let name = std::str::from_utf8(edition.string("Settings")?).ok()?;
    let plain = |c: char| c.is_ascii_alphanumeric() || "#_-.".contains(c);
    (name.to_ascii_lowercase().ends_with(".ini") && name.chars().all(plain)).then(|| name.into())
}

impl HdData {
    fn look(folders: &GameFolders) -> Found<Self> {
        match folders.find(HD_DATA) {
            None => Found::Missing,
            Some(folder) => match Self::read(folder, folders) {
                Ok(hd) => Found::Ready(hd),
                Err(reason) => Found::Unusable(reason),
            },
        }
    }

    fn read(folder: PathBuf, folders: &GameFolders) -> Result<Self, String> {
        let inside = |name: &str| format!("{HD_DATA}/{name}");
        let missing: Vec<_> = ["Common", "Lang", "Settings"]
            .into_iter()
            .filter(|name| folders.find(&inside(name)).is_none_or(|path| !path.is_dir()))
            .collect();
        if !missing.is_empty() {
            // The player's settings stay when the HD mod is removed from the
            // installed game, and the game takes them for the HD mod.
            return Err(format!(
                "{} is not a whole HD mod. It lacks {}. Install the HD mod again, or move this folder away to play without it.",
                folder.display(),
                missing.join(", ")
            ));
        }
        let edition = match folders.find(&inside("Compability/#com_en/Pack.ini")) {
            Some(pack) => player::read(&pack)?.unwrap_or_default(),
            None => Default::default(),
        };
        let settings_name = settings_name(&edition).unwrap_or_else(|| "sod.ini".into());
        let settings = inside(&format!("Settings/{settings_name}"));
        let spelled = |path: &PathBuf| {
            let name = path.file_name()?.to_str()?;
            name.is_ascii().then(|| name.to_owned())
        };
        let languages = folders
            .list(&inside("Lang"))
            .iter()
            .filter(|(name, path)| {
                name.starts_with('#') && name.ends_with(".ini") && path.is_file()
            })
            .filter_map(|(_, path)| Some((spelled(path)?, path.clone())))
            .collect();
        let packs = folders
            .list(&inside("Packs"))
            .values()
            .filter(|path| path.is_dir())
            .filter_map(spelled)
            .collect();
        Ok(Self {
            folder,
            settings: folders.for_writing(&settings),
            installed_settings: folders::find(&folders.installed, &settings),
            shipped_settings: folders
                .find(&inside(&format!("Settings/#default#{settings_name}"))),
            common_settings: folders.find(&inside("Settings/#common.ini")),
            launcher: folders.find(HD_LAUNCHER),
            edition_language: edition.string("Language").map(<[u8]>::to_vec),
            languages,
            packs,
        })
    }
}

/// What the player's folders hold. They are read when the launcher starts,
/// when one of them changes, and before a game starts.
pub struct Installation {
    /// Everything that the game and the launcher write for the player.
    pub player_folder: PathBuf,
    pub game: Found<GameBuild>,
    pub complete: Found<Complete>,
}

impl Installation {
    pub fn inspect(player_folder: PathBuf, settings: &Settings) -> Self {
        Self {
            game: Found::check(&settings.program, GameBuild::choose),
            complete: Found::check(&settings.complete, |path| {
                Complete::read(path, &player_folder)
            }),
            player_folder,
        }
    }

    pub fn hd(&self) -> Option<&HdData> {
        self.complete.ready()?.hd.ready()
    }

    /// The player's settings file, once there is an HD mod to read them.
    pub fn player(&self) -> Option<Result<Player, String>> {
        self.hd().map(Player::open)
    }

    /// Everything that keeps the game from starting.
    pub fn problems(&self) -> Vec<String> {
        let mut problems = Vec::new();
        match &self.game {
            Found::Missing => problems.push("Choose the game built from this branch.".into()),
            Found::Unusable(reason) => problems.push(reason.clone()),
            Found::Ready(_) => {}
        }
        match &self.complete {
            Found::Missing => problems.push("Choose the folder of Heroes III Complete.".into()),
            Found::Unusable(reason) => problems.push(reason.clone()),
            Found::Ready(complete) => {
                if let Found::Unusable(reason) = &complete.hd {
                    problems.push(reason.clone());
                }
            }
        }
        problems
    }
}

/// Start the game. The player's settings are written first. A file that is
/// not there yet the game makes itself.
pub fn play(installation: &Installation, player: Option<&mut Player>) -> Result<Child, String> {
    let problems = installation.problems();
    let (Some(game), Some(complete), []) = (
        installation.game.ready(),
        installation.complete.ready(),
        problems.as_slice(),
    ) else {
        return Err(problems.join("\n"));
    };
    if let Some(player) = player {
        player.save()?;
    }
    Command::new(&game.program)
        .env("HOMM3_DATA", &complete.folder)
        .env("HOMM3_USER_DATA", &installation.player_folder)
        .spawn()
        .map_err(|e| format!("Cannot start {} ({e}).", game.program.display()))
}

#[cfg(test)]
pub mod tests;
