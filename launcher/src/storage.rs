//! The launcher's own folder. It holds the launcher's choices and the
//! folders it puts together for the game:
//!
//! ```text
//! launcher.json   the folders, Wine and the edition
//! launcher.lock   held while a launcher runs
//! hd/             the game with the HD data (launch/folder.rs)
//! complete/       the game without it
//! ```

use serde::{Deserialize, Serialize};
use std::env;
use std::fs::{self, File, OpenOptions};
use std::io::{self, Write};
use std::path::{Path, PathBuf};
use std::time::{SystemTime, UNIX_EPOCH};

const SETTINGS: &str = "launcher.json";

/// Complete is the game as it was. HD is the game with the HD data, whose
/// settings file says whether HD+ is on.
#[derive(Clone, Copy, Debug, Default, Deserialize, Eq, PartialEq, Serialize)]
#[serde(rename_all = "snake_case")]
pub enum Edition {
    Complete,
    #[default]
    Hd,
}

/// HD's own windows and full screen need nothing from Wine. Without the HD
/// data the game changes the display to 16 bits, which few Linux desktops
/// can do, so it gets a desktop of its own.
#[derive(Clone, Copy, Debug, Default, Deserialize, Eq, PartialEq, Serialize)]
#[serde(rename_all = "snake_case")]
pub enum WineDisplay {
    #[default]
    Automatic,
    System,
    Desktop,
}

/// An empty path is a folder that has not been found or chosen.
#[derive(Clone, Debug, Default, Deserialize, Eq, PartialEq, Serialize)]
#[serde(deny_unknown_fields)]
pub struct Settings {
    pub edition: Edition,
    pub game: PathBuf,
    pub complete: PathBuf,
    pub hd: PathBuf,
    pub wine: PathBuf,
    pub wine_display: WineDisplay,
}

pub struct Storage {
    root: PathBuf,
    // Two launchers would overwrite each other's choices.
    _lock: File,
}

fn home() -> Option<PathBuf> {
    let dir = |name| {
        env::var_os(name)
            .filter(|v| !v.is_empty())
            .map(PathBuf::from)
    };
    if let Some(home) = dir("H3HD_HOME") {
        return Some(home);
    }
    #[cfg(windows)]
    return dir("LOCALAPPDATA").map(|p| p.join("H3HD"));
    #[cfg(not(windows))]
    dir("XDG_DATA_HOME")
        .filter(|p| p.is_absolute())
        .or_else(|| dir("HOME").map(|p| p.join(".local/share")))
        .map(|p| p.join("h3hd"))
}

impl Storage {
    pub fn open() -> Result<Self, String> {
        let root = home().ok_or("Set H3HD_HOME to a folder the launcher can write to.")?;
        Self::at(root)
    }

    pub fn at(root: PathBuf) -> Result<Self, String> {
        if !root.is_absolute() {
            return Err("H3HD_HOME must be an absolute path.".into());
        }
        fs::create_dir_all(&root)
            .map_err(|e| format!("Cannot create {} ({e}).", root.display()))?;
        let lock = OpenOptions::new()
            .read(true)
            .write(true)
            .create(true)
            .truncate(false)
            .open(root.join("launcher.lock"))
            .map_err(|e| format!("Cannot write to {} ({e}).", root.display()))?;
        lock.try_lock().map_err(|e| match e {
            fs::TryLockError::WouldBlock => "Another launcher is open.".to_owned(),
            fs::TryLockError::Error(e) => format!("Cannot lock {} ({e}).", root.display()),
        })?;
        Ok(Self { root, _lock: lock })
    }

    pub fn root(&self) -> &Path {
        &self.root
    }

    pub fn load(&self) -> Result<Settings, String> {
        let path = self.root.join(SETTINGS);
        match fs::read(&path) {
            Ok(bytes) => serde_json::from_slice(&bytes)
                .map_err(|e| format!("Cannot load {} ({e}).", path.display())),
            Err(e) if e.kind() == io::ErrorKind::NotFound => Ok(Settings::default()),
            Err(e) => Err(format!("Cannot read {} ({e}).", path.display())),
        }
    }

    pub fn save(&self, settings: &Settings) -> Result<(), String> {
        let bytes = serde_json::to_vec_pretty(settings).map_err(|e| e.to_string())?;
        let path = self.root.join(SETTINGS);
        replace(&path, &bytes).map_err(|e| format!("Cannot save {} ({e}).", path.display()))
    }
}

/// Finish the new file beside the old one before it takes its place. The
/// file is closed first, which Windows asks for.
pub fn replace(path: &Path, bytes: &[u8]) -> io::Result<()> {
    let stamp = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .unwrap_or_default()
        .as_nanos();
    let temp = path.with_extension(format!("{stamp:x}.tmp"));
    let mut file = File::create_new(&temp)?;
    let result = file.write_all(bytes).and_then(|_| file.sync_all());
    drop(file);
    let result = result.and_then(|_| fs::rename(&temp, path));
    if result.is_err() {
        let _ = fs::remove_file(temp);
    }
    result
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::launch::tests::Folder;

    #[test]
    fn choices_are_kept_and_a_second_launcher_waits() {
        let folder = Folder::new("storage");
        let store = Storage::at(folder.path("home")).unwrap();
        assert_eq!(store.load().unwrap(), Settings::default());
        let settings = Settings {
            edition: Edition::Complete,
            complete: "/games/heroes".into(),
            wine_display: WineDisplay::Desktop,
            ..Settings::default()
        };
        store.save(&settings).unwrap();
        assert_eq!(store.load().unwrap(), settings);
        assert!(Storage::at(folder.path("home")).is_err());
        assert!(Storage::at("relative".into()).is_err());
    }

    #[test]
    fn a_damaged_file_is_reported_and_left_alone() {
        let folder = Folder::new("damaged");
        folder.write("home/launcher.json", "{ \"edition\": 7 }");
        let store = Storage::at(folder.path("home")).unwrap();
        assert!(store.load().is_err());
        assert_eq!(folder.read("home/launcher.json"), "{ \"edition\": 7 }");
    }
}
