//! Find and check each installation separately. Game binaries and the checked
//! script pack stay together. The asset root becomes the game's working
//! directory. The only files written by the launcher are under Storage.

use crate::catalog::{Asset, Catalog};
use crate::profiles::{Settings, Storage};
use std::collections::BTreeMap;
use std::fs::{self, File};
use std::io::{self, Read, Seek, SeekFrom};
use std::path::{Path, PathBuf};
use std::process::{Child, Command};

mod discovery;
#[cfg_attr(windows, path = "launch/windows.rs")]
#[cfg_attr(not(windows), path = "launch/wine.rs")]
mod platform;
#[cfg(test)]
mod tests;

pub use discovery::{Discovery, discover};

#[derive(Debug, Default)]
pub struct Report {
    pub pack: PathBuf,
    pub installed: Vec<Asset>,
    pub problems: Vec<String>,
    pub warnings: Vec<String>,
    // Only modded profiles pass the optional resource folder to the game.
    pub resource_error: Option<String>,
}

// Wine accepts the game's original case-insensitive filenames even on a
// case-sensitive host. Keep actual spellings for native file and process I/O.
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

// Leave headroom for the game's fixed buffers, including the archive
// filename and, for profiles, "\Games\" plus the longest allowed save name.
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
        return Err(format!("Shorten {name} to {limit} bytes for the game."));
    }
    Ok(name)
}

fn folder(path: &Path, label: &str, report: &mut Report) -> Option<Directory> {
    if path.as_os_str().is_empty() {
        report.problems.push(format!("Choose the {label} folder."));
        return None;
    }
    if !path.is_absolute() {
        report
            .problems
            .push(format!("Enter an absolute path for {label}."));
        return None;
    }
    match Directory::read(path) {
        Ok(dir) => {
            if let Err(message) = windows_folder(&dir.path, 236) {
                report.problems.push(message);
            }
            Some(dir)
        }
        Err(e) => {
            report
                .problems
                .push(format!("Cannot open {} ({e}).", path.display()));
            None
        }
    }
}

enum Image {
    Game,
    Runtime,
    Media,
}

#[derive(Copy, Clone, Debug, Eq, PartialEq)]
struct Interface {
    version: u8,
    schema: u32,
}

fn image(path: &Path, kind: Image) -> io::Result<Option<Interface>> {
    let mut file = File::open(path)?;
    let mut header = [0; 64];
    file.read_exact(&mut header)?;
    let offset = u32::from_le_bytes(header[60..64].try_into().unwrap());
    file.seek(SeekFrom::Start(offset.into()))?;
    let mut pe = [0; 26];
    file.read_exact(&mut pe)?;
    if &header[..2] != b"MZ"
        || &pe[..6] != b"PE\0\0\x4c\x01"
        || &pe[24..26] != b"\x0b\x01"
        || (pe[23] & 0x20 != 0) != matches!(kind, Image::Runtime | Image::Media)
    {
        return Err(io::Error::other("expected a 32-bit Windows file"));
    }
    if matches!(kind, Image::Media) {
        return Ok(None);
    }
    let mut bytes = Vec::new();
    file.take(32 * 1024 * 1024).read_to_end(&mut bytes)?;
    if matches!(kind, Image::Game) {
        // Old source builds only read era.cfg beside the executable and
        // would silently use the base game's saves. Require the Win32
        // environment key used by the profiled build before starting it.
        let key = "H3ERA_PROFILE\0"
            .encode_utf16()
            .flat_map(u16::to_le_bytes)
            .collect::<Vec<_>>();
        if !bytes.windows(key.len()).any(|w| w == key) {
            return Err(io::Error::other("update H3ERA.EXE for separate saves"));
        }
    }
    const KEY: &[u8] = b"H3ERA-SCHEMA:";
    let Some(offset) = bytes.windows(KEY.len()).position(|w| w == KEY) else {
        return Ok(None);
    };
    let value = &bytes[offset + KEY.len()..];
    let id = value
        .iter()
        .take(11)
        .position(|&b| b == 0)
        .and_then(|n| std::str::from_utf8(&value[..n]).ok())
        .and_then(|s| s.parse().ok())
        .ok_or_else(|| io::Error::other("invalid script API identifier"))?;
    const OPEN_RULES: &[u8] = b"EraOpenRulesV2\0";
    let version = if bytes.windows(OPEN_RULES.len()).any(|w| w == OPEN_RULES) {
        2
    } else {
        1
    };
    Ok(Some(Interface {
        version,
        schema: id,
    }))
}

fn inspect_build(dir: &Directory, report: &mut Report) {
    report.pack = dir.file("era.pack");
    if !report.pack.is_file() {
        report
            .problems
            .push("Place era.pack beside H3ERA.EXE.".into());
    }
    let mut ids = Vec::new();
    for (name, kind) in [("H3ERA.EXE", Image::Game), ("EraLuau.dll", Image::Runtime)] {
        match image(&dir.file(name), kind) {
            Ok(id) => ids.push(id),
            Err(e) => report.problems.push(format!("Cannot use {name} ({e}).")),
        }
    }
    if let [game, runtime] = ids.as_slice() {
        let header_matches = |Interface { version, schema }| {
            let header = format!("ERA-LUAU-{version} {schema}\n");
            let mut bytes = vec![0; header.len()];
            File::open(&report.pack)
                .and_then(|mut file| file.read_exact(&mut bytes))
                .is_ok()
                && bytes == header.as_bytes()
        };
        if game != runtime || (report.pack.is_file() && game.is_some_and(|id| !header_matches(id)))
        {
            report.problems.push("Script API versions differ. Use H3ERA.EXE, EraLuau.dll and era.pack from one release.".into());
        }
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

fn inspect_complete(root: &Directory, report: &mut Report) -> Option<Directory> {
    let Some(data) = root.child("Data") else {
        report
            .problems
            .push("Choose the Complete installation containing Data.".into());
        return None;
    };
    let mut missing = vec![];
    for name in DATA {
        match archive(&data.file(name)) {
            Err(e) if e.kind() == io::ErrorKind::NotFound => missing.push(name),
            Err(e) => report
                .problems
                .push(format!("Cannot read Data/{name} ({e}).")),
            Ok(()) => (),
        }
    }
    if !missing.is_empty() {
        report.problems.push(format!(
            "Complete needs these files in Data. {}",
            missing.join(", ")
        ));
    }
    if !root.file("Maps").is_dir() {
        report
            .warnings
            .push("The installation has no Maps folder.".into());
    }
    Some(data)
}

// ResourceManager::openModFile tries each archive until one opens. Keep
// diagnosing damaged local copies even when a shared copy is usable.
fn inspect_assets(
    complete: Option<&Directory>,
    resources: Option<&Directory>,
    report: &mut Report,
) {
    let data = complete.and_then(|dir| inspect_complete(dir, report));
    let mods = [complete, resources].map(|root| root.and_then(|dir| dir.child("Mods")));
    for asset in Asset::ALL {
        let (package, names) = asset.archives();
        'archives: for &name in names {
            // OpenMods only looks in Mods/<name>/Data for ZIP pictures.
            // PAC archives can also be installed in Complete's Data folder.
            let local = data
                .as_ref()
                .filter(|_| !name.ends_with(".zip"))
                .map(|dir| dir.file(name));
            let packages = mods
                .iter()
                .flatten()
                .filter_map(|dir| Some(dir.child(package)?.child("Data")?.file(name)));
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
    let Some(data) = data else { return };
    if !report.installed.contains(&Asset::Chronicles)
        && "WUECBF".chars().any(|id| {
            ["S", "L"]
                .iter()
                .all(|size| data.file(&format!("Tarnum{id}{size}.pcx")).is_file())
        })
    {
        report.installed.push(Asset::Chronicles);
    }
}

fn resource_folder(storage: &Storage) -> Result<Option<(Directory, String)>, String> {
    let path = storage.resources()?;
    let dir = match Directory::read(&path) {
        Ok(dir) => dir,
        Err(e) if e.kind() == io::ErrorKind::NotFound && !path.is_symlink() => return Ok(None),
        Err(e) => {
            return Err(format!(
                "Cannot open ERA resources at {} ({e}).",
                path.display()
            ));
        }
    };
    let windows =
        windows_folder(&dir.path, 187).map_err(|e| format!("Cannot use ERA resources. {e}"))?;
    Ok(Some((dir, windows)))
}

fn plan(storage: &Storage, settings: &Settings) -> Result<(Report, Command), Report> {
    let mut report = Report::default();
    let game = folder(&settings.game, "H3ERA", &mut report);
    let assets = folder(&settings.assets, "Complete installation", &mut report);
    if let Some(dir) = &game {
        inspect_build(dir, &mut report);
    }
    let resources = match resource_folder(storage) {
        Ok(dir) => dir,
        Err(error) => {
            report.resource_error = Some(error);
            None
        }
    };
    inspect_assets(
        assets.as_ref(),
        resources.as_ref().map(|(dir, _)| dir),
        &mut report,
    );
    let (Some(game), Some(assets)) = (game, assets) else {
        return Err(report);
    };
    let mut missing = vec![];
    for name in MEDIA {
        let mut file = game.file(name);
        if !file.is_file() {
            file = assets.file(name);
        }
        match image(&file, Image::Media) {
            Err(e) if e.kind() == io::ErrorKind::NotFound => missing.push(name),
            Err(e) => report.problems.push(format!("Cannot use {name} ({e}).")),
            Ok(_) => (),
        }
    }
    if !missing.is_empty() {
        report
            .problems
            .push(format!("Missing game DLLs. {}", missing.join(", ")));
    }
    match platform::command(settings, &game.file("H3ERA.EXE")) {
        Ok(mut launch) if report.problems.is_empty() => {
            // Never inherit a native Unix path, or any mod folder at all
            // for a vanilla game. Only the child gets the mapped drive.
            launch
                .current_dir(assets.path)
                .env_remove("H3ERA_RESOURCES")
                .env_remove("H3ERA_WIDE_BATTLES");
            if settings.wide_battles() {
                launch.env("H3ERA_WIDE_BATTLES", "1");
            }
            if settings.current().is_era()
                && let Some((_, windows)) = resources
            {
                launch.env("H3ERA_RESOURCES", windows);
            }
            Ok((report, launch))
        }
        other => {
            if let Err(error) = other {
                report.problems.push(error);
            }
            Err(report)
        }
    }
}

pub fn inspect(storage: &Storage, settings: &Settings) -> Report {
    match plan(storage, settings) {
        Ok((report, _)) | Err(report) => report,
    }
}

fn prepare_command(
    storage: &Storage,
    settings: &Settings,
    config: &str,
) -> Result<Command, String> {
    let (report, mut launch) = plan(storage, settings).map_err(|r| r.problems.join("\n"))?;
    let profile = settings.current();
    if profile.is_era()
        && let Some(error) = report.resource_error
    {
        return Err(error);
    }
    let expected = Catalog::read(&report.pack)?
        .config(&profile.entries, &report.installed)
        .map_err(|problems| problems.join("\n"))?;
    if expected != config {
        return Err("The scripts changed. Review your selection before playing.".into());
    }
    let directory = storage.profile_dir(profile);
    let windows = windows_folder(&directory, 187)?;
    storage.save(settings)?;
    storage.prepare(profile, config)?;
    launch.env("H3ERA_PROFILE", windows);
    Ok(launch)
}

pub fn play(storage: &Storage, settings: &Settings, config: &str) -> Result<Child, String> {
    prepare_command(storage, settings, config)?
        .spawn()
        .map_err(|e| format!("Cannot start H3ERA.EXE ({e})."))
}
