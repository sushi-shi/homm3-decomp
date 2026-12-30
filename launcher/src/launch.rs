//! Find and check the three folders a game needs, and start it.
//!
//! ```text
//! this branch's build       HEROES3.EXE
//! Heroes III Complete       Data, Maps, the media DLLs: the folder the
//!                           game runs in, where it also keeps its saves
//! the player's HD mod       _HD3_Data: art, texts, templates, defaults
//! ```
//!
//! The game looks for `_HD3_Data` beside its own program
//! (`THDOptions::Load`). When the build does not lie there, the launcher
//! puts both together in a folder of its own (`launch/folder.rs`).

use crate::options::{Screen, Size};
use crate::player::{self, Player};
use crate::storage::{Edition, Settings, Storage, WineDisplay};
use std::collections::BTreeMap;
use std::fs::{self, File};
use std::io::{self, Read, Seek, SeekFrom};
use std::path::{Path, PathBuf};
use std::process::Child;

mod discovery;
mod folder;
#[cfg_attr(windows, path = "launch/windows.rs")]
#[cfg_attr(not(windows), path = "launch/wine.rs")]
mod platform;

pub use discovery::{Discovery, discover};

pub const PROGRAM: &str = "HEROES3.EXE";
pub const HD_DATA: &str = "_HD3_Data";
const HD_LIBRARY: &str = "HD_VGL2.dll";

/// A folder of the player's: none yet, one that will not do and why, or
/// one that has been checked.
pub enum Found<T> {
    Missing,
    Unusable(String),
    Ready(T),
}

pub type State<'a> = Result<Option<&'a Path>, &'a str>;

impl<T> Found<T> {
    fn check(path: &Path, read: impl FnOnce(Directory) -> Result<T, String>) -> Self {
        if path.as_os_str().is_empty() {
            return Self::Missing;
        }
        if !path.is_absolute() {
            return Self::Unusable("Enter the whole path of the folder.".into());
        }
        let folder = Directory::read(path)
            .map_err(|e| format!("Cannot open {} ({e}).", path.display()))
            .and_then(read);
        match folder {
            Ok(folder) => Self::Ready(folder),
            Err(reason) => Self::Unusable(reason),
        }
    }

    /// The folder, none, or the reason why it will not do.
    pub fn state<'a>(&'a self, folder: impl FnOnce(&'a T) -> &'a PathBuf) -> State<'a> {
        match self {
            Self::Missing => Ok(None),
            Self::Unusable(reason) => Err(reason),
            Self::Ready(found) => Ok(Some(folder(found))),
        }
    }

    pub fn ready(&self) -> Option<&T> {
        match self {
            Self::Ready(folder) => Some(folder),
            _ => None,
        }
    }
}

// Wine and Windows take the game's file names in any capitals, Linux does
// not. Keep the spelling on the disk for each name.
struct Directory {
    path: PathBuf,
    names: BTreeMap<String, PathBuf>,
}

impl Directory {
    fn read(path: &Path) -> io::Result<Self> {
        let path = fs::canonicalize(path)?;
        #[cfg(windows)]
        let path = path
            .to_str()
            .and_then(|s| s.strip_prefix(r"\\?\"))
            .map_or_else(|| path.clone(), PathBuf::from);
        let mut names = BTreeMap::new();
        for entry in fs::read_dir(&path)? {
            let item = entry?;
            if let Some(name) = item.file_name().to_str() {
                names.insert(name.to_ascii_lowercase(), item.path());
            }
        }
        Ok(Self { path, names })
    }

    fn file(&self, name: &str) -> PathBuf {
        self.names
            .get(&name.to_ascii_lowercase())
            .cloned()
            .unwrap_or_else(|| self.path.join(name))
    }

    fn child(&self, name: &str) -> Option<Self> {
        Self::read(&self.file(name)).ok()
    }
}

/// The library a build of the game needs beside the game's own.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum Runtime {
    /// Visual C++ 6.0 links its library into the game.
    Inside,
    /// The Clang build takes VCRUNTIME140.dll from the system.
    VisualCpp140,
}

/// A `HEROES3.EXE` built from this branch. The original has the same name.
pub struct GameBuild {
    pub folder: PathBuf,
    program: PathBuf,
    pub runtime: Runtime,
    /// `_HD3_Data` lies beside it, so the game finds that one.
    has_hd_data: bool,
}

/// Read a 32-bit Windows file. `library` tells which of the two kinds.
fn image(path: &Path, library: bool) -> io::Result<Vec<u8>> {
    let mut file = File::open(path)?;
    let mut header = [0; 64];
    file.read_exact(&mut header)?;
    let offset = u32::from_le_bytes([header[60], header[61], header[62], header[63]]);
    file.seek(SeekFrom::Start(offset.into()))?;
    let mut pe = [0; 26];
    file.read_exact(&mut pe)?;
    if &header[..2] != b"MZ"
        || &pe[..6] != b"PE\0\0\x4c\x01"
        || &pe[24..26] != b"\x0b\x01"
        || (pe[23] & 0x20 != 0) != library
    {
        return Err(io::Error::other("expected a 32-bit Windows file"));
    }
    let mut bytes = Vec::new();
    file.seek(SeekFrom::Start(0))?;
    file.take(32 << 20).read_to_end(&mut bytes)?;
    Ok(bytes)
}

fn holds(bytes: &[u8], text: &[u8]) -> bool {
    bytes.windows(text.len()).any(|part| part == text)
}

impl GameBuild {
    fn read(folder: Directory) -> Result<Self, String> {
        let program = folder.file(PROGRAM);
        let bytes = image(&program, false).map_err(|e| match e.kind() {
            io::ErrorKind::NotFound => format!("There is no {PROGRAM} in this folder."),
            _ => format!("Cannot use {} ({e}).", program.display()),
        })?;
        // Two names that only this branch's game asks for.
        if !holds(&bytes, b"_HD3_Data\0") || !holds(&bytes, b"Graphics.v2.Mode\0") {
            return Err(format!(
                "The {PROGRAM} in this folder is not the one built from this branch."
            ));
        }
        let runtime = if holds(&bytes, b"VCRUNTIME140.dll\0") {
            Runtime::VisualCpp140
        } else {
            Runtime::Inside
        };
        Ok(Self {
            has_hd_data: folder.file(HD_DATA).is_dir(),
            folder: folder.path,
            program,
            runtime,
        })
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
const MEDIA: [&str; 4] = ["binkw32.dll", "smackw32.dll", "mss32.dll", "IFC20.dll"];

/// An installed Heroes III Complete with every file the game cannot start
/// without.
pub struct Complete {
    pub folder: PathBuf,
    pub has_maps: bool,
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
    fn read(folder: Directory) -> Result<Self, String> {
        let data = folder
            .child("Data")
            .ok_or("This folder has no Data folder. Choose the installed game.")?;
        let mut missing = Vec::new();
        let mut damaged = Vec::new();
        let archives = DATA.iter().map(|name| (name, archive(&data.file(name))));
        let media = MEDIA
            .iter()
            .map(|name| (name, image(&folder.file(name), true).map(|_| ())));
        for (name, result) in archives.chain(media) {
            match result {
                Ok(()) => {}
                Err(e) if e.kind() == io::ErrorKind::NotFound => missing.push(*name),
                Err(e) => damaged.push(format!("Cannot use {name} ({e}).")),
            }
        }
        if !missing.is_empty() {
            damaged.insert(0, format!("Missing game files: {}.", missing.join(", ")));
        }
        // The game opens the LOD archives with "rb+" (LODFile::open). It does
        // not write into them, but it finds nothing in one it may not write.
        let locked: Vec<_> = DATA
            .into_iter()
            .filter(|name| name.ends_with(".lod"))
            .filter(|name| {
                let path = data.file(name);
                path.is_file() && !platform::can_write(&path)
            })
            .collect();
        if !locked.is_empty() {
            damaged.push(format!(
                "The game cannot open {} in Data without the right to write there. Change the rights, or choose a copy of the game that you own.",
                locked.join(", ")
            ));
        }
        if !damaged.is_empty() {
            return Err(damaged.join("\n"));
        }
        windows_folder(&folder.path, COMPLETE_PATH)?;
        Ok(Self {
            has_maps: folder.file("Maps").is_dir(),
            folder: folder.path,
        })
    }
}

/// The player's HD mod: the folder that holds `_HD3_Data`.
pub struct HdData {
    pub folder: PathBuf,
    data: Directory,
    settings: Directory,
    /// `HD_VGL2.dll`, from which the game reads two filters.
    library: Option<PathBuf>,
    settings_name: String,
    /// The language the edition starts with, when it names one.
    pub edition_language: Option<Vec<u8>>,
    /// The files in `Lang`, as sod.ini names them.
    pub languages: Vec<String>,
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
    fn read(mut folder: Directory) -> Result<Self, String> {
        // Whoever picks _HD3_Data itself means the folder above it.
        let name = folder.path.file_name().unwrap_or_default();
        if name.eq_ignore_ascii_case(HD_DATA)
            && let Some(above) = folder.path.parent()
        {
            folder = Directory::read(above)
                .map_err(|e| format!("Cannot open {} ({e}).", above.display()))?;
        }
        let data = folder.child(HD_DATA).ok_or_else(|| {
            format!("There is no {HD_DATA} in this folder. Choose the folder with the HD mod.")
        })?;
        let missing: Vec<_> = ["Common", "Lang", "Settings"]
            .into_iter()
            .filter(|name| !data.file(name).is_dir())
            .collect();
        let settings = match data.child("Settings") {
            Some(settings) if missing.is_empty() => settings,
            _ => {
                return Err(format!(
                    "{HD_DATA} is not complete. It lacks {}. Install the HD mod again.",
                    missing.join(", ")
                ));
            }
        };
        let edition = data
            .child("Compability")
            .and_then(|editions| editions.child("#com_en"));
        let edition = match edition {
            Some(edition) => player::read(&edition.file("Pack.ini"))?.unwrap_or_default(),
            None => Default::default(),
        };
        let listed = |name: &str| data.child(name).map(|list| list.names).unwrap_or_default();
        let spelled = |path: &PathBuf| {
            let name = path.file_name()?.to_str()?;
            name.is_ascii().then(|| name.to_owned())
        };
        let languages = listed("Lang")
            .iter()
            .filter(|(name, path)| {
                name.starts_with('#') && name.ends_with(".ini") && path.is_file()
            })
            .filter_map(|(_, path)| spelled(path))
            .collect();
        let packs = listed("Packs")
            .values()
            .filter(|path| path.is_dir())
            .filter_map(spelled)
            .collect();
        Ok(Self {
            library: Some(folder.file(HD_LIBRARY)).filter(|path| path.is_file()),
            settings_name: settings_name(&edition).unwrap_or_else(|| "sod.ini".into()),
            edition_language: edition.string("Language").map(<[u8]>::to_vec),
            languages,
            packs,
            folder: folder.path,
            settings,
            data,
        })
    }

    pub fn shipped_settings(&self) -> PathBuf {
        self.settings
            .file(&format!("#default#{}", self.settings_name))
    }

    pub fn common_settings(&self) -> PathBuf {
        self.settings.file("#common.ini")
    }

    /// The file the HD mod itself uses.
    pub fn player_settings(&self) -> PathBuf {
        self.settings.file(&self.settings_name)
    }

    /// The filters FSR Heroic and Custom come from HD's own library.
    pub fn has_own_filters(&self) -> bool {
        self.library.is_some()
    }
}

/// The longest folder of the installed game, in bytes. The game puts its
/// paths into fixed buffers, and a name in `Data` or `Games` follows.
const COMPLETE_PATH: usize = 236;
/// The longest folder with `_HD3_Data` in it, whose packs and templates have
/// longer names below them.
const HD_PATH: usize = 160;

fn windows_folder(path: &Path, limit: usize) -> Result<String, String> {
    let (name, bytes) = platform::windows_path(path)?;
    if !matches!(
        name.as_bytes(),
        [b'a'..=b'z' | b'A'..=b'Z', b':', b'\\', ..]
    ) {
        return Err(format!(
            "Choose a folder on a local drive instead of {name}."
        ));
    }
    if bytes > limit {
        return Err(format!(
            "The game needs a shorter path than {name}, at most {limit} bytes."
        ));
    }
    Ok(name)
}

/// What the player's folders hold. They are read when the launcher starts,
/// when the player asks for it, and before a game starts.
pub struct Installation {
    pub game: Found<GameBuild>,
    pub complete: Found<Complete>,
    pub hd: Found<HdData>,
}

/// The game's program and the HD data it will find.
enum Place<'a> {
    /// Start the build where it lies.
    Here(&'a GameBuild),
    /// Start a copy from a folder that the launcher puts together.
    Together {
        folder: PathBuf,
        game: &'a GameBuild,
        hd: Option<&'a HdData>,
    },
}

impl Installation {
    pub fn inspect(storage: &Storage, settings: &Settings) -> Self {
        // The folders put together here are made of the chosen ones.
        let own = |folder: &Path| {
            if folder.starts_with(storage.root()) {
                return Err("This is the launcher's own copy. Choose the original folder.");
            }
            Ok(())
        };
        let game = Found::check(&settings.game, |folder| {
            own(&folder.path)?;
            GameBuild::read(folder)
        });
        // The HD data beside the game is the one the game finds by itself.
        let beside = match &game {
            Found::Ready(game) if game.has_hd_data => game.folder.as_path(),
            _ => Path::new(""),
        };
        let hd = if settings.hd.as_os_str().is_empty() {
            beside
        } else {
            &settings.hd
        };
        Self {
            complete: Found::check(&settings.complete, Complete::read),
            hd: Found::check(hd, |folder| {
                own(&folder.path)?;
                HdData::read(folder)
            }),
            game,
        }
    }

    /// Without the HD data the game is plain Complete, whatever was asked.
    /// A folder that was chosen and will not do is a mistake to repair.
    pub fn edition(&self, wanted: Edition) -> Edition {
        match (wanted, &self.hd) {
            (Edition::Hd, Found::Missing) => Edition::Complete,
            (wanted, _) => wanted,
        }
    }

    fn place<'a>(
        &'a self,
        storage: &Storage,
        wanted: Edition,
        game: &'a GameBuild,
    ) -> Result<Place<'a>, String> {
        let together = |name: &str, hd| Place::Together {
            folder: storage.root().join(name),
            game,
            hd,
        };
        Ok(match (self.edition(wanted), &self.hd) {
            (Edition::Complete, _) if game.has_hd_data => together("complete", None),
            (Edition::Complete, _) => Place::Here(game),
            (Edition::Hd, Found::Ready(hd)) if hd.folder == game.folder => Place::Here(game),
            (Edition::Hd, Found::Ready(hd)) => together("hd", Some(hd)),
            (Edition::Hd, Found::Unusable(reason)) => return Err(reason.clone()),
            (Edition::Hd, Found::Missing) => return Err("The HD data is missing.".into()),
        })
    }

    /// The settings file of the HD edition, once the HD data is there.
    pub fn player(&self, storage: &Storage) -> Option<Result<Player, String>> {
        let hd = self.hd.ready()?;
        let path = match &self.game {
            Found::Ready(game) if game.folder == hd.folder => hd.player_settings(),
            _ => storage
                .root()
                .join("hd")
                .join(HD_DATA)
                .join("Settings")
                .join(&hd.settings_name),
        };
        Some(Player::open(path, hd))
    }

    /// Everything that keeps the game from starting.
    pub fn problems(&self, settings: &Settings) -> Vec<String> {
        let mut problems = Vec::new();
        match &self.game {
            Found::Missing => problems.push("Choose the folder of the game's build.".into()),
            Found::Unusable(reason) => problems.push(reason.clone()),
            Found::Ready(_) => {}
        }
        match &self.complete {
            Found::Missing => {
                problems.push("Choose the folder of Heroes III Complete.".into());
            }
            Found::Unusable(reason) => problems.push(reason.clone()),
            Found::Ready(_) => {}
        }
        if self.edition(settings.edition) == Edition::Hd
            && let Found::Unusable(reason) = &self.hd
        {
            problems.push(reason.clone());
        }
        if let Err(reason) = platform::runner(settings) {
            problems.push(reason);
        }
        problems
    }
}

/// Start the game. The player's settings are written first, and the folder
/// put together when the build does not lie beside the HD data.
pub fn play(
    storage: &Storage,
    settings: &Settings,
    installation: &Installation,
    player: Option<&mut Player>,
) -> Result<Child, String> {
    let problems = installation.problems(settings);
    let (Some(game), Some(complete), []) = (
        installation.game.ready(),
        installation.complete.ready(),
        problems.as_slice(),
    ) else {
        return Err(problems.join("\n"));
    };
    let edition = installation.edition(settings.edition);
    // Complete reads no settings file, so it does not get one either.
    let player = player.filter(|_| edition == Edition::Hd);
    let screen = player
        .as_ref()
        .map_or(Screen::Original, |player| player.screen());
    let program = match installation.place(storage, settings.edition, game)? {
        Place::Here(game) => {
            let limit = match edition {
                Edition::Complete => COMPLETE_PATH,
                Edition::Hd => HD_PATH,
            };
            windows_folder(&game.folder, limit)?;
            if let Some(player) = player {
                player.save()?;
            }
            game.program.clone()
        }
        Place::Together { folder, game, hd } => {
            fs::create_dir_all(&folder)
                .map_err(|e| format!("Cannot create {} ({e}).", folder.display()))?;
            windows_folder(&folder, HD_PATH)?;
            let program = folder::put_together(&folder, game, hd)?;
            if let Some(player) = player {
                player.create()?;
            }
            program
        }
    };
    let desktop = match (settings.wine_display, edition) {
        (WineDisplay::System, _) | (WineDisplay::Automatic, Edition::Hd) => None,
        (WineDisplay::Desktop, Edition::Hd) => Some(desktop_size(screen)),
        (_, Edition::Complete) => Some(Size::ORIGINAL),
    };
    platform::command(settings, desktop, &program)?
        .current_dir(&complete.folder)
        .spawn()
        .map_err(|e| format!("Cannot start {PROGRAM} ({e})."))
}

/// A Wine desktop that holds the game's screen. The game takes the shape
/// of the desktop when it chooses the size itself.
fn desktop_size(screen: Screen) -> Size {
    match screen {
        Screen::Original => Size::ORIGINAL,
        Screen::Automatic => Size::nearest(1280, 720),
        Screen::Fixed(size) => size,
    }
}

#[cfg(test)]
pub mod tests;
