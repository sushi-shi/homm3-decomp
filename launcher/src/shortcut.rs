//! "Create shortcut": a file for the desktop that starts the game at once,
//! through this launcher and without its window (`--play`).
use std::env;
use std::fs;
use std::path::{Path, PathBuf};

pub const OPTION: &str = "--play";
#[cfg(windows)]
pub const EXTENSION: &str = "lnk";
#[cfg(target_os = "macos")]
pub const EXTENSION: &str = "command";
#[cfg(not(any(windows, target_os = "macos")))]
pub const EXTENSION: &str = "desktop";

pub fn create(target: &Path) -> Result<(), String> {
    let launcher = env::current_exe().map_err(|e| format!("Cannot find the launcher ({e})."))?;
    let target = target.with_extension(EXTENSION);
    write(&target, &launcher)
}

/// A name of the shortcut that nobody has to change.
pub fn suggested(program: &Path) -> PathBuf {
    let name = program.file_stem().unwrap_or_default().to_string_lossy();
    PathBuf::from(format!("{name} HD.{EXTENSION}"))
}

/// The shell of Windows writes its own shortcuts best.
#[cfg(windows)]
fn write(target: &Path, launcher: &Path) -> Result<(), String> {
    const SCRIPT: &str = "$s = (New-Object -ComObject WScript.Shell).CreateShortcut($env:H3HD_LINK); \
        $s.TargetPath = $env:H3HD_LAUNCHER; $s.Arguments = $env:H3HD_OPTION; $s.Save()";
    let status = std::process::Command::new("powershell")
        .args(["-NoProfile", "-NonInteractive", "-Command", SCRIPT])
        .env("H3HD_LINK", target)
        .env("H3HD_LAUNCHER", launcher)
        .env("H3HD_OPTION", OPTION)
        .status();
    match status {
        Ok(status) if status.success() && fs::exists(target).unwrap_or(false) => Ok(()),
        Ok(status) => Err(format!("Windows did not write the shortcut ({status}).")),
        Err(e) => Err(format!("Cannot start PowerShell for the shortcut ({e}).")),
    }
}

#[cfg(not(windows))]
fn write(target: &Path, launcher: &Path) -> Result<(), String> {
    use std::os::unix::fs::PermissionsExt;
    let launcher = launcher
        .to_str()
        .ok_or("The path of the launcher is not UTF-8.")?;
    let problem = |e| format!("Cannot write {} ({e}).", target.display());
    fs::write(target, text(launcher)).map_err(problem)?;
    // The system starts only a file that the player may execute.
    fs::set_permissions(target, fs::Permissions::from_mode(0o755)).map_err(problem)
}

/// A double click on a file with this ending runs it in the Terminal.
#[cfg(target_os = "macos")]
fn text(launcher: &str) -> String {
    let word = launcher.replace('\'', r"'\''");
    format!("#!/bin/sh\nexec '{word}' {OPTION}\n")
}

/// The words of `Exec` are quoted twice, once for the list of words and once
/// for the file, and `%` begins a field.
#[cfg(not(any(windows, target_os = "macos")))]
fn text(launcher: &str) -> String {
    let mut word = String::new();
    for c in launcher.chars() {
        match c {
            '"' | '`' | '$' => word.extend(['\\', '\\', c]),
            '\\' => word.push_str("\\\\\\\\"),
            '%' => word.push_str("%%"),
            c => word.push(c),
        }
    }
    format!(
        "[Desktop Entry]\nType=Application\nName=Heroes III HD\nExec=\"{word}\" {OPTION}\nTerminal=false\nCategories=Game;\n"
    )
}

#[cfg(all(test, not(any(windows, target_os = "macos"))))]
mod tests {
    use super::*;
    use crate::launch::tests::Folder;
    use std::os::unix::fs::PermissionsExt;

    #[test]
    fn a_desktop_entry_starts_the_game() {
        let folder = Folder::new("shortcut");
        create(&folder.path("My game.txt")).unwrap();
        let target = folder.path("My game.desktop");
        let text = folder.read("My game.desktop");
        let launcher = env::current_exe().unwrap();
        assert!(text.contains(&format!("Exec=\"{}\" --play\n", launcher.display())));
        let mode = fs::metadata(target).unwrap().permissions().mode();
        assert_eq!(mode & 0o111, 0o111);
        assert_eq!(
            suggested(Path::new("/x/heroes3")),
            Path::new("heroes3 HD.desktop")
        );
    }

    #[test]
    fn a_strange_path_stays_one_word() {
        let text = text("/a b/50%/$x\"y\\z");
        assert!(
            text.contains("Exec=\"/a b/50%%/\\\\$x\\\\\"y\\\\\\\\z\" --play"),
            "{text}"
        );
    }
}
