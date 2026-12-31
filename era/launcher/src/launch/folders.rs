//! File names by the game's own rule (`src/Platform/Posix/File.cpp`).
//!
//! ```text
//! asked for    Data/H3bitmap.lod
//! on disk      DATA/h3bitmap.LOD      the only entry alike is taken
//! ```

use std::fs;
use std::io;
use std::path::{Path, PathBuf};

/// A file or a folder below `root`, in any capitals, with `/` between the
/// parts of its name.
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
