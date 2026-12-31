//! The launcher's own folder, beside the game's folder of the player:
//!
//! ```text
//! launcher.json   the chosen game and folder, and the launcher's own setting
//! launcher.lock   held while its window is open
//! ```

use crate::places;
use serde::{Deserialize, Serialize};
use std::fs::{self, File, OpenOptions};
use std::io::{self, Write};
use std::path::{Path, PathBuf};
use std::time::{SystemTime, UNIX_EPOCH};

const SETTINGS: &str = "launcher.json";

/// An empty path has not been found or chosen.
#[derive(Clone, Debug, Default, Deserialize, Eq, PartialEq, Serialize)]
#[serde(default)]
pub struct Settings {
    /// The build of the game.
    pub program: PathBuf,
    /// The installed Heroes III Complete.
    pub complete: PathBuf,
    pub close_after_launch: bool,
}

pub struct Storage {
    root: PathBuf,
    // Two windows would overwrite each other's choices. A game started from
    // a shortcut changes none and holds no lock.
    _lock: Option<File>,
}

fn home() -> Result<PathBuf, String> {
    #[cfg(windows)]
    let data = places::variable("LOCALAPPDATA");
    #[cfg(not(windows))]
    let data = places::data();
    places::variable("H3HD_HOME")
        .or_else(|| data.map(|data| data.join("h3hd")))
        .ok_or_else(|| "Set H3HD_HOME to a folder the launcher can write to.".into())
}

impl Storage {
    pub fn open() -> Result<Self, String> {
        Self::at(home()?)
    }

    /// For a start without a window, which may happen beside one.
    pub fn open_to_play() -> Result<Self, String> {
        Ok(Self {
            root: home()?,
            _lock: None,
        })
    }

    pub fn at(root: PathBuf) -> Result<Self, String> {
        if !root.is_absolute() {
            return Err(format!(
                "{} is not a whole path. Set H3HD_HOME to one.",
                root.display()
            ));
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
        Ok(Self {
            root,
            _lock: Some(lock),
        })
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
            complete: "/games/heroes".into(),
            close_after_launch: true,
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
        folder.write("home/launcher.json", "{ \"complete\": 7 }");
        let store = Storage::at(folder.path("home")).unwrap();
        assert!(store.load().is_err());
        assert_eq!(folder.read("home/launcher.json"), "{ \"complete\": 7 }");
    }
}
