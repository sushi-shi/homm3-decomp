//! The two folders of the game seen as one, by the game's own rule
//! (`src/Platform/Posix/File.cpp`).
//!
//! ```text
//!                       player's folder        installed game
//! open _HD3_Data/a      1. here, if there      2. or here
//! list _HD3_Data        its names hide   --->  the same names here
//! write _HD3_Data/a     always here            never
//! ```

use std::collections::BTreeMap;
use std::fs;
use std::io;
use std::path::{Path, PathBuf};

pub struct GameFolders {
    pub player: PathBuf,
    pub installed: PathBuf,
}

impl GameFolders {
    /// What the game opens under a name, with `/` between its parts.
    pub fn find(&self, name: &str) -> Option<PathBuf> {
        find(&self.player, name).or_else(|| find(&self.installed, name))
    }

    /// The names in a folder, in small letters, and where each one lies.
    pub fn list(&self, name: &str) -> BTreeMap<String, PathBuf> {
        let mut names = BTreeMap::new();
        for root in [&self.installed, &self.player] {
            let Some(listing) = find(root, name).and_then(|folder| fs::read_dir(folder).ok())
            else {
                continue;
            };
            for item in listing.flatten() {
                if let Some(name) = item.file_name().to_str() {
                    names.insert(name.to_ascii_lowercase(), item.path());
                }
            }
        }
        names
    }

    /// Where the game writes a file. What is not in the player's folder yet
    /// gets the spelling of the installed game, if it is there.
    pub fn for_writing(&self, name: &str) -> PathBuf {
        let mut path = self.player.clone();
        let mut installed = Some(self.installed.clone());
        for part in name.split('/') {
            installed = installed.and_then(|folder| entry(&folder, part));
            path = entry(&path, part).unwrap_or_else(|| {
                let theirs = installed.as_deref().and_then(Path::file_name);
                path.join(theirs.unwrap_or(part.as_ref()))
            });
        }
        path
    }
}

/// A file or a folder below `root`, in any capitals.
pub fn find(root: &Path, name: &str) -> Option<PathBuf> {
    name.split('/')
        .try_fold(root.to_path_buf(), |folder, part| entry(&folder, part))
}

/// The entry with this very name, or else the only one that differs from it
/// in capitals. Linux tells those apart, the game's names do not.
fn entry(folder: &Path, name: &str) -> Option<PathBuf> {
    let exact = folder.join(name);
    if exact.exists() {
        return Some(exact);
    }
    let mut alike = fs::read_dir(folder).ok()?.flatten().filter(|item| {
        let other = item.file_name();
        other
            .to_str()
            .is_some_and(|other| other.eq_ignore_ascii_case(name))
    });
    let found = alike.next()?;
    alike.next().is_none().then(|| found.path())
}

/// The one path of a folder that several lead to.
pub fn real(path: &Path) -> io::Result<PathBuf> {
    let path = fs::canonicalize(path)?;
    // The long spelling of Windows is for programs that ask for it.
    #[cfg(windows)]
    let path = match path.to_str().and_then(|name| name.strip_prefix(r"\\?\")) {
        Some(name) => match name.strip_prefix(r"UNC\") {
            Some(share) => format!(r"\\{share}").into(),
            None => name.into(),
        },
        None => path,
    };
    Ok(path)
}
