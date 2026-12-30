//! Find and check the three folders a game needs, and start it.
//!
//! ```text
//! this branch's build       HEROES3.EXE, or whatever it is called
//! Heroes III Complete       Data, Maps, the media DLLs: the folder the
//!                           game runs in, where it also keeps its saves
//! the player's HD mod       _HD3_Data: art, texts, templates, defaults
//! ```
//!
//! The game looks for `_HD3_Data` beside its own program
//! (`THDOptions::Load`). When the build does not lie there, the launcher
//! puts both together in a folder of its own (`launch/folder.rs`).

use crate::options::Size;
use crate::player::{self, Player};
use crate::storage::{Settings, Storage};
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
const HD_LAUNCHER: &str = "HD_LauncherNative.dll";

/// A folder of the player's: none yet, one that will not do and why, or
/// one that has been checked.
pub enum Found<T> {
    Missing,
    Unusable(String),
    Ready(T),
}

pub type State<'a> = Result<Option<&'a Path>, &'a str>;

impl<T> Found<T> {
    fn check(path: &Path, read: impl FnOnce(&Path) -> Result<T, String>) -> Self {
        if path.as_os_str().is_empty() {
            return Self::Missing;
        }
        if !path.is_absolute() {
            return Self::Unusable("Enter the whole path.".into());
        }
        match read(path) {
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
        // The game does not know the long spelling of a path.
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

    fn open(path: &Path) -> Result<Self, String> {
        Self::read(path).map_err(|e| format!("Cannot open {} ({e}).", path.display()))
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

/// A program built from this branch. The original's has the same name.
pub struct GameBuild {
    pub folder: PathBuf,
    pub program: PathBuf,
    /// `_HD3_Data` lies beside it, so it is an HD program that starts
    /// without the launcher.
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
    pub fn read(program: &Path) -> Result<Self, String> {
        let bytes = image(program, false).map_err(|e| match e.kind() {
            io::ErrorKind::NotFound => format!("There is no {}.", program.display()),
            _ => format!("Cannot use {} ({e}).", program.display()),
        })?;
        // Two names that only this branch's game asks for.
        if !holds(&bytes, b"_HD3_Data\0") || !holds(&bytes, b"Graphics.v2.Mode\0") {
            return Err(format!(
                "{} is not the game built from this branch.",
                program.display()
            ));
        }
        let folder = program.parent().unwrap_or(Path::new(""));
        let folder = Directory::read(folder)
            .map_err(|e| format!("Cannot open {} ({e}).", folder.display()))?;
        Ok(Self {
            has_hd_data: folder.file(HD_DATA).is_dir(),
            program: folder
                .path
                .join(program.file_name().unwrap_or(PROGRAM.as_ref())),
            folder: folder.path,
        })
    }

    /// The program that the player has chosen: a file, or a folder that
    /// holds one under the usual name.
    fn choose(path: &Path) -> Result<Self, String> {
        match Directory::read(path) {
            Ok(folder) => Self::read(&folder.file(PROGRAM)),
            Err(_) => Self::read(path),
        }
    }

    pub fn is_hd_program(&self) -> bool {
        self.has_hd_data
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
                "Read-only: {}. The game must be able to write to these files in Data.",
                locked.join(", ")
            ));
        }
        if !damaged.is_empty() {
            return Err(damaged.join("\n"));
        }
        windows_folder(&folder.path, COMPLETE_PATH)?;
        Ok(Self {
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
    /// The library of HD's launcher, which holds the pictures of its window.
    pub launcher: Option<PathBuf>,
    settings_name: String,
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
    fn read(mut folder: Directory) -> Result<Self, String> {
        // Whoever picks _HD3_Data itself means the folder above it.
        let name = folder.path.file_name().unwrap_or_default();
        if name.eq_ignore_ascii_case(HD_DATA)
            && let Some(above) = folder.path.parent()
        {
            folder = Directory::open(above)?;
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
            .filter_map(|(_, path)| Some((spelled(path)?, path.clone())))
            .collect();
        let packs = listed("Packs")
            .values()
            .filter(|path| path.is_dir())
            .filter_map(spelled)
            .collect();
        Ok(Self {
            library: Some(folder.file(HD_LIBRARY)).filter(|path| path.is_file()),
            launcher: Some(folder.file(HD_LAUNCHER)).filter(|path| path.is_file()),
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
/// when one of them changes, and before a game starts.
pub struct Installation {
    pub game: Found<GameBuild>,
    pub complete: Found<Complete>,
    /// Without it the game is plain Complete.
    pub hd: Found<HdData>,
}

impl Installation {
    pub fn inspect(storage: &Storage, settings: &Settings) -> Self {
        // The folder put together here is made of the chosen ones.
        let own = |folder: &Path| {
            if folder.starts_with(storage.root()) {
                return Err("This is the launcher's own copy. Choose the original.");
            }
            Ok(())
        };
        let game = Found::check(&settings.program, |path| {
            let game = GameBuild::choose(path)?;
            own(&game.folder)?;
            Ok(game)
        });
        // The HD data beside the program is what the game finds by itself.
        let hd = match &game {
            Found::Ready(game) if game.has_hd_data => game.folder.as_path(),
            _ => &settings.hd,
        };
        Self {
            complete: Found::check(&settings.complete, |path| {
                Complete::read(Directory::open(path)?)
            }),
            hd: Found::check(hd, |path| {
                let hd = HdData::read(Directory::open(path)?)?;
                own(&hd.folder)?;
                Ok(hd)
            }),
            game,
        }
    }

    /// The player's settings file, once the HD data is there.
    pub fn player(&self, storage: &Storage) -> Option<Result<Player, String>> {
        let hd = self.hd.ready()?;
        let path = match &self.game {
            Found::Ready(game) if game.has_hd_data => hd.player_settings(),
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
        match self.game.state(|game| &game.folder) {
            Ok(None) => problems.push("Choose the game built from this branch.".into()),
            Err(reason) => problems.push(reason.into()),
            Ok(Some(_)) => {}
        }
        match self.complete.state(|complete| &complete.folder) {
            Ok(None) => problems.push("Choose the folder of Heroes III Complete.".into()),
            Err(reason) => problems.push(reason.into()),
            Ok(Some(_)) => {}
        }
        if let Err(reason) = self.hd.state(|hd| &hd.folder) {
            problems.push(reason.into());
        }
        if let Err(reason) = platform::runner(settings) {
            problems.push(reason);
        }
        problems
    }

    /// The folder in which a copy of the build is an HD program: that of the
    /// installed game with the HD mod in it.
    pub fn hd_program_folder(&self) -> Option<&Path> {
        let (hd, complete) = (self.hd.ready()?, self.complete.ready()?);
        let game = self.game.ready()?;
        (hd.folder == complete.folder && !game.has_hd_data).then_some(hd.folder.as_path())
    }

    /// Copy the build beside `_HD3_Data`, where it starts without the
    /// launcher. The HD mod patches a copy of the original for this.
    pub fn create_hd_program(&self, target: &Path) -> Result<PathBuf, String> {
        let (Some(folder), Some(game)) = (self.hd_program_folder(), self.game.ready()) else {
            return Err("The HD mod must be in the folder of the installed game.".into());
        };
        let own = target.parent().and_then(|own| fs::canonicalize(own).ok());
        let Some(name) = target
            .file_name()
            .filter(|_| own.is_some() && own == fs::canonicalize(folder).ok())
        else {
            return Err("The file must be saved in the folder of the game.".into());
        };
        // Wine and Windows would take "HEROES3.exe" and "Heroes3.EXE" for one.
        let name = Path::new(name).with_extension("exe");
        let target = Directory::open(folder)?.file(&name.to_string_lossy());
        if target.exists() && GameBuild::read(&target).is_err() {
            return Err(format!(
                "{} is another program. Choose another name.",
                target.display()
            ));
        }
        folder::copy(&game.program, &target)
            .map_err(|e| format!("Cannot write {} ({e}).", target.display()))?;
        Ok(target)
    }
}

/// The Wine that would run, for the player to see.
#[cfg(not(windows))]
pub fn runner(settings: &Settings) -> Result<PathBuf, String> {
    platform::runner(settings)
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
    let (program, desktop) = match installation.hd.ready() {
        // HD's own windows and full screen need nothing from Wine.
        Some(_) if game.has_hd_data => {
            windows_folder(&game.folder, HD_PATH)?;
            if let Some(player) = player {
                player.save()?;
            }
            (game.program.clone(), None)
        }
        Some(hd) => {
            let folder = storage.root().join("hd");
            fs::create_dir_all(&folder)
                .map_err(|e| format!("Cannot create {} ({e}).", folder.display()))?;
            windows_folder(&folder, HD_PATH)?;
            let program = folder::put_together(&folder, game, hd)?;
            if let Some(player) = player {
                player.create()?;
            }
            (program, None)
        }
        // Without the HD data the game changes the display to 16 bits, which
        // few Linux desktops can do, so it gets a desktop of its own.
        None => {
            windows_folder(&game.folder, COMPLETE_PATH)?;
            (game.program.clone(), Some(Size::ORIGINAL))
        }
    };
    platform::command(settings, desktop, &program)?
        .current_dir(&complete.folder)
        .spawn()
        .map_err(|e| format!("Cannot start {} ({e}).", program.display()))
}

#[cfg(test)]
pub mod tests;
