//! Find and check what a game needs, and start it.
//!
//! ```text
//! the ERA build      heroes3, Heroes III.exe or Heroes III.app
//! H3ERA_PACK         era.pack, beside it or where the player says
//! HOMM3_DATA         the installed Heroes III Complete, only read:
//!                      Data, Maps, MP3, Mods, _HD3_Data
//! H3ERA_RESOURCES    more Mods, only read and only for rules
//! HOMM3_USER_DATA    the profile's folder, where the game writes:
//! H3ERA_PROFILE        era.cfg        the chosen rules, from the launcher
//!                      Games, random_maps, registry.reg, sessions, era.log
//!                      _HD3_Data      HD's settings, when the game has changed them
//!                      playing.lock   held while the game runs
//! ```
//!
//! The launcher itself writes only below its own folder (`Storage`), which the
//! profiles are part of.

use crate::catalog::{Asset, Catalog};
use crate::profiles::{Settings, Storage};
use std::fs::{self, File};
use std::io::{self, Read, Seek, SeekFrom};
use std::path::{Path, PathBuf};
use std::process::{Child, Command};

mod discovery;
mod folders;

pub use built::NAME;
pub use discovery::{Discovery, discover};

/// The game's file in the folder it was built into or unpacked to, the name
/// that the player sees there, that folder in a source checkout, and the
/// system as a player calls it.
#[cfg(windows)]
mod built {
    pub const PROGRAM: &str = "Heroes III.exe";
    pub const NAME: &str = PROGRAM;
    pub const BUILDS: [&str; 3] = ["build/windows/Game", "build/windows", "result/bin"];
    pub const SYSTEM: &str = "Windows";
}

#[cfg(target_os = "macos")]
mod built {
    pub const PROGRAM: &str = "Heroes III.app/Contents/MacOS/Heroes III";
    pub const NAME: &str = "Heroes III.app";
    pub const BUILDS: [&str; 1] = ["build/mac/Game"];
    pub const SYSTEM: &str = "a Mac";
}

#[cfg(not(any(windows, target_os = "macos")))]
mod built {
    pub const PROGRAM: &str = "heroes3";
    pub const NAME: &str = PROGRAM;
    pub const BUILDS: [&str; 2] = ["build/linux/Game", "result/bin"];
    pub const SYSTEM: &str = "Linux";
}

use built::{BUILDS, PROGRAM, SYSTEM};

#[derive(Debug, Default)]
pub struct Report {
    /// Enough by itself to look through the scripts.
    pub pack: Option<PathBuf>,
    pub installed: Vec<Asset>,
    pub problems: Vec<String>,
    pub warnings: Vec<String>,
    /// Only a profile with rules needs the optional resources.
    pub resource_error: Option<String>,
}

impl Report {
    /// The value, or one problem more.
    fn check<T>(&mut self, result: Result<T, String>) -> Option<T> {
        result.map_err(|problem| self.problems.push(problem)).ok()
    }
}

fn chosen<'a>(path: &'a Path, label: &str) -> Result<&'a Path, String> {
    if path.as_os_str().is_empty() {
        return Err(format!("Choose the {label} folder."));
    }
    if !path.is_absolute() {
        return Err(format!("Enter an absolute path for the {label} folder."));
    }
    fs::read_dir(path).map_err(|e| format!("Cannot open {} ({e}).", path.display()))?;
    Ok(path)
}

/// A program built from this branch for this system, and the script interface
/// that is built into it.
#[derive(Debug)]
struct GameBuild {
    program: PathBuf,
    schema: u32,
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

/// The number that `era/schema.py` puts into the game: `H3ERA-SCHEMA:123` and
/// a zero byte.
fn schema(program: &[u8]) -> Option<u32> {
    const KEY: &[u8] = b"H3ERA-SCHEMA:";
    const DIGITS: usize = 10;
    program
        .windows(KEY.len())
        .enumerate()
        .filter(|(_, bytes)| *bytes == KEY)
        .find_map(|(at, _)| {
            let value = &program[at + KEY.len()..];
            let end = value.iter().take(DIGITS + 1).position(|&b| b == 0)?;
            std::str::from_utf8(&value[..end]).ok()?.parse().ok()
        })
}

#[cfg(unix)]
fn may_run(program: &Path) -> bool {
    use std::os::unix::fs::PermissionsExt;
    program
        .metadata()
        .is_ok_and(|data| data.permissions().mode() & 0o111 != 0)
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
        let bytes = bytes().map_err(|e| format!("Cannot use {} ({e}).", program.display()))?;
        let schema = schema(&bytes)
            .ok_or_else(|| format!("{} is not an ERA Rules build.", program.display()))?;
        if let Some(system) = made_for(&bytes)
            && system != SYSTEM
        {
            return Err(format!(
                "{} is the game for {system}. Choose the one for {SYSTEM}.",
                program.display()
            ));
        }
        #[cfg(unix)]
        if !may_run(program) {
            return Err(format!(
                "{} is not marked as a program. Allow it to run with chmod +x.",
                program.display()
            ));
        }
        Ok(Self {
            program: program.to_path_buf(),
            schema,
        })
    }

    fn find(folder: &Path) -> Result<Self, String> {
        let program = program_in(folder)
            .ok_or_else(|| format!("There is no {NAME} in {}.", folder.display()))?;
        Self::read(&program)
    }

    /// The game refuses a pack that was made for another interface.
    fn matches(&self, pack: &Path) -> Result<(), String> {
        let header = format!("ERA-LUAU-2 {}\n", self.schema);
        let mut bytes = vec![0; header.len()];
        File::open(pack)
            .and_then(|mut file| file.read_exact(&mut bytes))
            .ok()
            .filter(|()| bytes == header.as_bytes())
            .ok_or_else(|| {
                format!("Script API versions differ. Use {NAME} and era.pack from one build.")
            })
    }
}

fn program_in(folder: &Path) -> Option<PathBuf> {
    let program = folders::find(folder, PROGRAM);
    // A Mac's application is a folder and can be chosen as one.
    #[cfg(target_os = "macos")]
    let program = program.or_else(|| folders::find(folder, "Contents/MacOS/Heroes III"));
    program
}

/// The pack beside the game. On a Mac that is beside the application, or
/// beside the program inside it.
fn pack_in(folder: &Path) -> Option<PathBuf> {
    let beside = |folder: &Path| folders::find(folder, "era.pack").filter(|pack| pack.is_file());
    beside(folder).or_else(|| beside(program_in(folder)?.parent()?))
}

fn named_pack(path: &Path) -> Result<PathBuf, String> {
    if !path.is_absolute() {
        return Err("Enter an absolute path for the script pack.".into());
    }
    if !path.is_file() {
        return Err(format!("There is no script pack at {}.", path.display()));
    }
    Ok(path.to_path_buf())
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

// OpenModPictures looks for the ZIP directory in the last 64 KiB plus
// the end record. A partial download can still have a valid local header.
fn picture_index(mut file: File) -> io::Result<()> {
    let len = file.metadata()?.len();
    let tail = len.min(22 + u64::from(u16::MAX));
    let mut bytes = vec![0; tail as usize];
    file.seek(SeekFrom::Start(len - tail))?;
    file.read_exact(&mut bytes)?;
    let end = bytes
        .windows(22)
        .rposition(|row| row.starts_with(b"PK\x05\x06"))
        .ok_or_else(|| io::Error::other("missing ZIP directory"))?;
    let size = u32::from_le_bytes(bytes[end + 12..end + 16].try_into().unwrap());
    let start = u32::from_le_bytes(bytes[end + 16..end + 20].try_into().unwrap());
    if size < 46 || u64::from(start) + u64::from(size) > len - tail + end as u64 {
        return Err(io::Error::other("empty or incomplete ZIP directory"));
    }
    file.seek(SeekFrom::Start(u64::from(start)))?;
    let mut row = [0; 4];
    file.read_exact(&mut row)?;
    if &row != b"PK\x01\x02" {
        return Err(io::Error::other("invalid ZIP directory"));
    }
    Ok(())
}

// The reader in the game immediately uses count to allocate and read the
// directory. Check only the index header and length, never the artwork.
fn archive(path: &Path) -> io::Result<()> {
    let mut file = File::open(path)?;
    let ext = path.extension().unwrap_or_default().to_ascii_lowercase();
    if ext == "zip" {
        return picture_index(file);
    }
    let mut header = [0; 12];
    file.read_exact(&mut header)?;
    let (start, width, n) = match ext.to_str() {
        Some("snd") => (4, 48, 0),
        Some("vid") => (4, 44, 0),
        _ if &header[..4] == b"LOD\0" => (92, 32, 8),
        _ => return Err(io::Error::other("expected a LOD archive")),
    };
    let count = u32::from_le_bytes(header[n..n + 4].try_into().unwrap());
    if count == 0 || start + width * u64::from(count) > file.metadata()?.len() {
        return Err(io::Error::other("empty or incomplete archive index"));
    }
    Ok(())
}

/// The installed game's folder. Whoever names its folder Data means the one
/// above, for the game as well.
fn complete_folder(named: &Path) -> Result<PathBuf, String> {
    let folder = folders::real(chosen(named, "Complete installation")?)
        .map_err(|e| format!("Cannot open {} ({e}).", named.display()))?;
    let name = folder.file_name().unwrap_or_default();
    Ok(match folder.parent() {
        Some(above) if name.eq_ignore_ascii_case("Data") => above.to_path_buf(),
        _ => folder,
    })
}

/// Whether the game will have the HD mod's features: their folder lies in the
/// player's folder, here the profile's, or in the installed game
/// (`THDOptions::Load` in `src/Game/hdoptions.cpp`). Then HD's settings choose
/// the size of the screen. The launcher takes them as they are.
pub fn hd_mod(storage: &Storage, settings: &Settings) -> bool {
    let profile = storage.profile_dir(settings.current());
    [Some(profile), complete_folder(&settings.assets).ok()]
        .into_iter()
        .flatten()
        .any(|root| folders::find(&root, "_HD3_Data/Common").is_some())
}

fn inspect_complete(root: &Path, report: &mut Report) {
    let Some(data) = folders::find(root, "Data") else {
        report
            .problems
            .push("Choose the Complete installation containing Data.".into());
        return;
    };
    let mut missing = vec![];
    for name in DATA {
        match folders::find(&data, name).map(|path| archive(&path)) {
            None => missing.push(name),
            Some(Err(e)) => report
                .problems
                .push(format!("Cannot read Data/{name} ({e}).")),
            Some(Ok(())) => (),
        }
    }
    if !missing.is_empty() {
        report.problems.push(format!(
            "Complete needs these files in Data. {}",
            missing.join(", ")
        ));
    }
    if folders::find(root, "Maps").is_none_or(|maps| !maps.is_dir()) {
        report
            .warnings
            .push("The installation has no Maps folder.".into());
    }
}

// ResourceManager::openModFile tries each archive until one opens. Keep
// diagnosing damaged local copies even when a shared copy is usable.
fn inspect_assets(complete: Option<&Path>, resources: Option<&Path>, report: &mut Report) {
    for asset in Asset::ALL {
        let (package, names) = asset.archives();
        'archives: for &name in names {
            // OpenMods only looks in Mods/<name>/Data for ZIP pictures.
            // PAC archives can also be installed in Complete's Data folder.
            let local = complete
                .filter(|_| !name.ends_with(".zip"))
                .and_then(|root| folders::find(root, &format!("Data/{name}")));
            let packages = [complete, resources]
                .into_iter()
                .flatten()
                .filter_map(|root| folders::find(root, &format!("Mods/{package}/Data/{name}")));
            for file in local
                .into_iter()
                .chain(packages)
                .filter(|file| file.is_file())
            {
                match archive(&file) {
                    Ok(()) => {
                        report.installed.push(asset);
                        break 'archives;
                    }
                    Err(e) => report
                        .warnings
                        .push(format!("Cannot read {} ({e}).", file.display())),
                }
            }
        }
    }
    let Some(root) = complete else { return };
    if !report.installed.contains(&Asset::Chronicles)
        && "WUECBF".chars().any(|id| {
            ["S", "L"].iter().all(|size| {
                folders::find(root, &format!("Data/Tarnum{id}{size}.pcx"))
                    .is_some_and(|file| file.is_file())
            })
        })
    {
        report.installed.push(Asset::Chronicles);
    }
}

fn resource_folder(storage: &Storage) -> Result<Option<PathBuf>, String> {
    let path = storage.resources()?;
    match fs::read_dir(&path) {
        Ok(_) => Ok(Some(path)),
        Err(e) if e.kind() == io::ErrorKind::NotFound && !path.is_symlink() => Ok(None),
        Err(e) => Err(format!(
            "Cannot open ERA resources at {} ({e}).",
            path.display()
        )),
    }
}

/// What a start takes, once all of it has been checked.
#[derive(Debug)]
struct Start {
    program: PathBuf,
    pack: PathBuf,
    complete: PathBuf,
    resources: Option<PathBuf>,
}

impl Start {
    fn command(&self, settings: &Settings, profile: &Path) -> Command {
        let mut game = Command::new(&self.program);
        // The launcher's own environment must not decide for a profile.
        game.env("HOMM3_DATA", &self.complete)
            .env("HOMM3_USER_DATA", profile)
            .env("H3ERA_PROFILE", profile)
            .env("H3ERA_PACK", &self.pack)
            .env_remove("H3ERA_RESOURCES")
            .env_remove("H3ERA_WIDE_BATTLES");
        if settings.current().is_era()
            && let Some(resources) = &self.resources
        {
            game.env("H3ERA_RESOURCES", resources);
        }
        if settings.wide_battles() {
            game.env("H3ERA_WIDE_BATTLES", "1");
        }
        game
    }
}

fn check(storage: &Storage, settings: &Settings) -> (Report, Option<Start>) {
    let mut report = Report::default();
    let build = report.check(chosen(&settings.game, "ERA build"));
    let game = build.and_then(|folder| report.check(GameBuild::find(folder)));
    let pack = if settings.pack.as_os_str().is_empty() {
        build.and_then(|folder| {
            let beside = pack_in(folder);
            report.check(beside.ok_or_else(|| {
                format!("Place era.pack beside {NAME} or choose another script pack.")
            }))
        })
    } else {
        report.check(named_pack(&settings.pack))
    };
    if let (Some(game), Some(pack)) = (&game, &pack) {
        report.check(game.matches(pack));
    }
    report.pack.clone_from(&pack);

    let complete = report.check(complete_folder(&settings.assets));
    if let Some(folder) = &complete {
        inspect_complete(folder, &mut report);
    }
    let resources = match resource_folder(storage) {
        Ok(folder) => folder,
        Err(error) => {
            report.resource_error = Some(error);
            None
        }
    };
    inspect_assets(complete.as_deref(), resources.as_deref(), &mut report);
    let start = match (game, pack, complete) {
        (Some(game), Some(pack), Some(complete)) if report.problems.is_empty() => Some(Start {
            program: game.program,
            pack,
            complete,
            resources,
        }),
        _ => None,
    };
    (report, start)
}

pub fn inspect(storage: &Storage, settings: &Settings) -> Report {
    check(storage, settings).0
}

fn prepare(storage: &Storage, settings: &Settings, config: &str) -> Result<Command, String> {
    let (report, start) = check(storage, settings);
    let Some(start) = start else {
        return Err(report.problems.join("\n"));
    };
    let profile = settings.current();
    if profile.is_era()
        && let Some(error) = report.resource_error
    {
        return Err(error);
    }
    let expected = Catalog::read(&start.pack)?
        .config(&profile.entries, &report.installed)
        .map_err(|problems| problems.join("\n"))?;
    if expected != config {
        return Err("The scripts changed. Review your selection before playing.".into());
    }
    storage.save(settings)?;
    storage.prepare(profile, config)?;
    Ok(start.command(settings, &storage.profile_dir(profile)))
}

pub fn play(storage: &Storage, settings: &Settings, config: &str) -> Result<Child, String> {
    let mut game = prepare(storage, settings, config)?;
    game.spawn()
        .map_err(|e| format!("Cannot start {} ({e}).", game.get_program().display()))
}

#[cfg(test)]
mod tests;
