//! The folder in which the game finds the HD data beside its program. All
//! of it but the player's settings is a copy, made anew where the original
//! has changed, so that neither the build nor the HD mod is ever written.
//!
//! ```text
//! hd/
//!   HEROES3.EXE              the build
//!   HD_VGL2.dll              for two filters, when the HD mod has it
//!   _HD3_Data/
//!     Common/  Compability/  Lang/  Packs/  Templates/  CD Data/
//!     Settings/
//!       #default#sod.ini  #common.ini
//!       sod.ini              the player's own (player.rs)
//! ```

use super::{GameBuild, HD_DATA, HD_LIBRARY, HdData, PROGRAM};
use std::collections::BTreeSet;
use std::fs::{self, File};
use std::io;
use std::path::{Path, PathBuf};

/// The folders of `_HD3_Data` that the game reads.
const FOLDERS: [&str; 6] = [
    "Common",
    "Compability",
    "Lang",
    "Packs",
    "Templates",
    "CD Data",
];

/// More than HD has, so that a folder linked into itself comes to an end.
const DEEPEST: usize = 8;

pub fn put_together(
    folder: &Path,
    game: &GameBuild,
    hd: Option<&HdData>,
) -> Result<PathBuf, String> {
    let problem = |e: io::Error| {
        format!(
            "Cannot prepare {} ({e}). Is the game still running?",
            folder.display()
        )
    };
    let program = folder.join(PROGRAM);
    copy(&game.program, &program).map_err(problem)?;
    let library = hd.and_then(|hd| hd.library.as_deref());
    copy_or_remove(library, &folder.join(HD_LIBRARY)).map_err(problem)?;
    let Some(hd) = hd else {
        return Ok(program);
    };
    let data = folder.join(HD_DATA);
    let settings = data.join("Settings");
    fs::create_dir_all(&settings).map_err(problem)?;
    for name in FOLDERS {
        let source = hd.data.file(name);
        let target = data.join(name);
        if source.is_dir() {
            mirror(&source, &target, DEEPEST).map_err(problem)?;
        } else {
            remove(&target).map_err(problem)?;
        }
    }
    let shipped = format!("#default#{}", hd.settings_name);
    for (source, name) in [
        (hd.shipped_settings(), shipped.as_str()),
        (hd.common_settings(), "#common.ini"),
    ] {
        let source = source.is_file().then_some(source.as_path());
        copy_or_remove(source, &settings.join(name)).map_err(problem)?;
    }
    Ok(program)
}

fn copy_or_remove(source: Option<&Path>, target: &Path) -> io::Result<()> {
    match source {
        Some(source) => copy(source, target),
        None => remove(target),
    }
}

/// Copy a file unless the copy has its size and its time. The time is set
/// last, so a copy that was broken off is made again.
fn copy(source: &Path, target: &Path) -> io::Result<()> {
    let from = fs::metadata(source)?;
    let time = from.modified()?;
    if let Ok(to) = fs::symlink_metadata(target)
        && to.is_file()
        && to.len() == from.len()
        && to.modified()? == time
    {
        return Ok(());
    }
    remove(target)?;
    // Without the permissions: a build in the Nix store is read-only.
    let mut file = File::create_new(target)?;
    io::copy(&mut File::open(source)?, &mut file)?;
    file.set_modified(time)
}

/// Remove a file, a link or a folder of ours. A link's target stays.
fn remove(target: &Path) -> io::Result<()> {
    match fs::symlink_metadata(target) {
        Err(e) if e.kind() == io::ErrorKind::NotFound => Ok(()),
        Err(e) => Err(e),
        Ok(found) if found.is_dir() => fs::remove_dir_all(target),
        Ok(_) => fs::remove_file(target),
    }
}

/// Make a folder hold the same files as another, and nothing else.
fn mirror(source: &Path, target: &Path, depth: usize) -> io::Result<()> {
    if depth == 0 {
        return Err(io::Error::other("too many folders inside each other"));
    }
    if !fs::symlink_metadata(target).is_ok_and(|found| found.is_dir()) {
        remove(target)?;
        fs::create_dir(target)?;
    }
    let names = |folder: &Path| -> io::Result<BTreeSet<_>> {
        fs::read_dir(folder)?
            .map(|entry| entry.map(|entry| entry.file_name()))
            .collect()
    };
    let wanted = names(source)?;
    for stale in names(target)?.difference(&wanted) {
        remove(&target.join(stale))?;
    }
    for name in &wanted {
        let (from, to) = (source.join(name), target.join(name));
        if from.is_dir() {
            mirror(&from, &to, depth - 1)?;
        } else {
            copy(&from, &to)?;
        }
    }
    Ok(())
}
