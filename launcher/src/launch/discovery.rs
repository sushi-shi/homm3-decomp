use super::{Directory, Report, inspect_build};
use std::env;
use std::fs;
use std::path::{Path, PathBuf};

#[derive(Debug, Default)]
pub struct Discovery {
    pub games: Vec<PathBuf>,
    pub assets: Vec<PathBuf>,
}

// Probe only known installation roots and immediate game folders. Never
// walk a whole drive or run an installer to learn where the files are.
pub fn discover() -> Discovery {
    let mut found = Discovery::default();
    for var in ["H3ERA_GAME_DIR", "H3ERA_ASSETS_DIR"] {
        if let Some(path) = env::var_os(var) {
            found.candidate(Path::new(&path));
        }
    }
    if let Ok(exe) = env::current_exe()
        && let Some(parent) = exe.parent()
    {
        found.candidate(parent);
        // cargo run and the adjacent CMake build in a source checkout.
        for ancestor in parent.ancestors().take(4) {
            found.candidate(&ancestor.join("build/src/Game"));
        }
    }
    if let Ok(cwd) = env::current_dir() {
        found.candidate(&cwd);
        found.candidate(&cwd.join("build/src/Game"));
        found.candidate(&cwd.join("../build/src/Game"));
    }

    #[cfg(windows)]
    {
        if let Some(app) = super::platform::registered_game() {
            found.candidate(&app);
        }
        if let Some(drive) = env::var_os("SystemDrive") {
            found.windows_drive(&PathBuf::from(drive).join(r"\"));
        }
        for var in ["ProgramFiles(x86)", "ProgramFiles", "USERPROFILE"] {
            if let Some(folder) = env::var_os(var) {
                found.libraries(Path::new(&folder));
            }
        }
    }

    #[cfg(not(windows))]
    {
        if let Some(home) = env::var_os("HOME") {
            let root = Path::new(&home);
            found.libraries(root);
            for candidate in game_folders(&root.join("Games")) {
                let drive = candidate.join("drive_c");
                if drive.is_dir() {
                    found.windows_drive(&drive);
                }
            }
        }
        if let Some(prefix) = super::platform::wine_prefix() {
            found.windows_drive(&prefix.join("drive_c"));
        }
    }
    found
}

impl Discovery {
    /// A vanished temporary build must not strand an existing profile.
    /// Keep a deliberate selection (including a pack-only preview) and
    /// replace a missing path only with a complete, matching package.
    pub fn select_game(&self, saved: &mut PathBuf) {
        if saved.as_os_str().is_empty() {
            if let Some(first) = self.games.first() {
                saved.clone_from(first);
            }
        } else if matches!(saved.try_exists(), Ok(false)) {
            for path in &self.games {
                let Ok(dir) = Directory::read(path) else {
                    continue;
                };
                let mut report = Report::default();
                inspect_build(&dir, &mut report);
                if report.problems.is_empty() && super::Catalog::read(&report.pack).is_ok() {
                    saved.clone_from(path);
                    break;
                }
            }
        }
    }

    fn candidate(&mut self, root: &Path) {
        if !root.is_absolute() {
            return;
        }
        let Ok(dir) = Directory::read(root) else {
            return;
        };
        // A pack on its own is enough for previewing and editing presets.
        if (dir.file("H3ERA.EXE").is_file() || dir.file("era.pack").is_file())
            && !self.games.contains(&dir.path)
        {
            self.games.push(dir.path.clone());
        }
        if !self.assets.contains(&dir.path)
            && let Some(data) = dir.child("Data")
            && data.file("H3bitmap.lod").is_file()
        {
            self.assets.push(dir.path);
        }
    }

    fn windows_drive(&mut self, drive: &Path) {
        self.libraries(drive);
        self.libraries(&drive.join("Program Files"));
        self.libraries(&drive.join("Program Files (x86)"));
    }

    pub(super) fn libraries(&mut self, root: &Path) {
        for library in ["Games", "GOG Games", "GOG.com", "GOG Galaxy/Games", "3DO"] {
            for candidate in game_folders(&root.join(library)) {
                self.candidate(&candidate);
                self.candidate(&candidate.join("game"));
            }
        }
    }
}

fn game_folders(library: &Path) -> Vec<PathBuf> {
    let Ok(entries) = fs::read_dir(library) else {
        return vec![];
    };
    let mut folders: Vec<_> = entries
        .flatten()
        .filter_map(|entry| {
            let name = entry.file_name().to_string_lossy().to_ascii_lowercase();
            ["heroes", "homm", "h3era", "h3 complete"]
                .iter()
                .any(|id| name.contains(id))
                .then(|| entry.path())
        })
        .collect();
    folders.sort();
    folders
}
