use crate::options::Size;
use crate::storage::Settings;
use std::env;
use std::fs;
use std::os::unix::fs::PermissionsExt;
use std::path::{Path, PathBuf};
use std::process::Command;

pub(super) fn wine_prefix() -> Option<PathBuf> {
    env::var_os("WINEPREFIX")
        .filter(|p| !p.is_empty())
        .map(PathBuf::from)
        .or_else(|| env::var_os("HOME").map(|p| PathBuf::from(p).join(".wine")))
}

/// The path as the game sees it, and its length there.
pub(super) fn windows_path(path: &Path) -> Result<(String, usize), String> {
    let prefix = wine_prefix().ok_or("Set WINEPREFIX or HOME to locate Wine.")?;
    if !prefix.is_absolute() {
        return Err("WINEPREFIX must be an absolute path.".into());
    }
    let name = drive_path(&prefix.join("dosdevices"), path)?;
    // UTF-8 is a conservative byte count for legacy Windows code pages.
    let length = name.len();
    Ok((name, length))
}

// Resolve drive links without running winepath, which can create a prefix.
// Prefer the most specific mapping. A new prefix mounts the host as Z:.
pub(super) fn drive_path(devices: &Path, path: &Path) -> Result<String, String> {
    let mut drive = None;
    match fs::read_dir(devices) {
        Ok(entries) => {
            for entry in entries.flatten() {
                let filename = entry.file_name();
                let [letter, b':'] = filename.as_encoded_bytes() else {
                    continue;
                };
                if !letter.is_ascii_alphabetic() {
                    continue;
                }
                let Ok(mount) = fs::canonicalize(entry.path()) else {
                    continue;
                };
                if let Ok(relative) = path.strip_prefix(&mount)
                    && drive.is_none_or(|(_, previous): (u8, &Path)| {
                        relative.as_os_str().len() < previous.as_os_str().len()
                    })
                {
                    drive = Some((letter.to_ascii_uppercase(), relative));
                }
            }
        }
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => {
            drive = path.strip_prefix("/").ok().map(|p| (b'Z', p));
        }
        Err(e) => return Err(format!("Wine drive mappings cannot be read ({e}).")),
    }
    let (drive, relative) =
        drive.ok_or_else(|| format!("No Wine drive maps to {}.", path.display()))?;
    let tail = relative
        .to_str()
        .ok_or("Wine requires a UTF-8 folder path.")?;
    if tail.contains(['\\', ':', '*', '?', '"', '<', '>', '|']) {
        return Err(format!(
            "Choose a folder name compatible with Windows. {}",
            path.display()
        ));
    }
    Ok(format!(
        "{}:\\{}",
        char::from(drive),
        tail.replace('/', "\\")
    ))
}

/// Open the file as the game does. Nothing is written.
pub(super) fn can_write(path: &Path) -> bool {
    fs::OpenOptions::new()
        .read(true)
        .write(true)
        .open(path)
        .is_ok()
}

/// The Wine that will run. It is found before the child changes its folder.
pub(super) fn runner(settings: &Settings) -> Result<PathBuf, String> {
    let wine = if settings.wine.as_os_str().is_empty() {
        Path::new("wine")
    } else {
        &settings.wine
    };
    let executable = |path: &Path| {
        path.metadata()
            .is_ok_and(|m| m.is_file() && m.permissions().mode() & 0o111 != 0)
    };
    if wine.is_absolute() {
        executable(wine).then(|| wine.to_path_buf())
    } else if wine.components().count() == 1 {
        env::split_paths(&env::var_os("PATH").unwrap_or_default())
            .filter(|dir| dir.is_absolute())
            .map(|dir| dir.join(wine))
            .find(|candidate| executable(candidate))
    } else {
        return Err("Use an absolute Wine executable path or a command name.".into());
    }
    .ok_or_else(|| {
        format!(
            "Cannot run {}. Install Wine with 32-bit support, or choose it under Installation.",
            wine.display()
        )
    })
}

pub(super) fn command(
    settings: &Settings,
    desktop: Option<Size>,
    program: &Path,
) -> Result<Command, String> {
    let mut command = Command::new(runner(settings)?);
    match desktop {
        // Wrappers expect one absolute Unix executable path.
        None => {
            command.arg(program);
        }
        Some(size) => {
            // Explorer is a Windows process. Pass the mapped path as one
            // argument, even if it contains spaces or shell punctuation.
            let (windows, _) = windows_path(program)?;
            let desktop = format!("/desktop=H3HD,{}x{}", size.width(), size.height());
            command.args(["explorer", &desktop, &windows]);
        }
    }
    Ok(command)
}
