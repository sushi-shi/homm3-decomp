use super::{BUILDS, Complete, GameBuild, PROGRAM, folders};
use crate::places;
use crate::storage::Settings;
use std::env;
use std::fs;
use std::path::{Path, PathBuf};

/// Programs built from this branch, and installed games, best first.
/// Choosing one checks it in full.
#[derive(Debug, Default)]
pub struct Discovery {
    pub programs: Vec<PathBuf>,
    pub complete: Vec<PathBuf>,
}

/// Where stores and installers put games, below a drive, a folder for
/// programs or the player's own.
const LIBRARIES: [&str; 9] = [
    "Games",
    "GOG Games",
    "GOG.com",
    "GOG Galaxy/Games",
    "3DO",
    "Steam/steamapps/common",
    ".local/share/Steam/steamapps/common",
    ".steam/steam/steamapps/common",
    "Library/Application Support/Steam/steamapps/common",
];

// Probe only known installation roots and immediate game folders. Never
// walk a whole drive or run an installer to learn where the files are.
pub fn discover() -> Discovery {
    let mut found = Discovery::default();
    for name in ["H3HD_GAME_DIR", "HOMM3_DATA"] {
        if let Some(path) = places::variable(name) {
            found.candidate(&path);
        }
    }
    if let Ok(exe) = env::current_exe()
        && let Some(parent) = exe.parent()
    {
        found.candidate(parent);
        // cargo run beside a build in a source checkout.
        for ancestor in parent.ancestors().take(5) {
            found.checkout(ancestor);
        }
    }
    if let Ok(cwd) = env::current_dir() {
        found.candidate(&cwd);
        found.checkout(&cwd);
        found.checkout(&cwd.join(".."));
    }
    for game in places::remembered_games() {
        found.candidate(&game);
    }

    #[cfg(windows)]
    {
        if let Some(game) = places::registered_game() {
            found.candidate(&game);
        }
        if let Some(drive) = places::variable("SystemDrive") {
            found.windows_drive(&drive.join(r"\"));
        }
        for name in ["ProgramFiles(x86)", "ProgramFiles", "USERPROFILE"] {
            if let Some(folder) = places::variable(name) {
                found.libraries(&folder);
            }
        }
    }

    #[cfg(not(windows))]
    {
        if let Some(home) = places::variable("HOME") {
            found.libraries(&home);
            // Where a Windows installer that was run with Wine put the game.
            for folder in game_folders(&home.join("Games")) {
                found.windows_drive(&folder.join("drive_c"));
            }
            found.windows_drive(&home.join(".wine/drive_c"));
        }
    }
    found.whole_first();
    found
}

impl Discovery {
    /// Fill in what the player has not chosen. A build that has gone, as
    /// after a cleaned checkout, is looked for again.
    pub fn choose(&self, settings: &mut Settings) {
        let gone = |path: &PathBuf| matches!(path.try_exists(), Ok(false));
        if settings.program.as_os_str().is_empty() || gone(&settings.program) {
            first(&mut settings.program, &self.programs);
        }
        if settings.complete.as_os_str().is_empty() {
            first(&mut settings.complete, &self.complete);
        }
    }

    /// Look for both in a folder: the program can lie in the installed game.
    pub(super) fn candidate(&mut self, folder: &Path) {
        if !folder.is_absolute() {
            return;
        }
        // The path of a program stays as it is: a link such as Nix's result
        // leads to the next build tomorrow.
        if let Some(program) = folders::find(folder, PROGRAM)
            && !self.programs.iter().any(|known| same(known, &program))
            && GameBuild::read(&program).is_ok()
        {
            self.programs.push(program);
        }
        if let Ok(folder) = Complete::folder(folder)
            && folders::find(&folder, "Data/H3bitmap.lod").is_some()
            && !self.complete.contains(&folder)
        {
            self.complete.push(folder);
        }
    }

    /// A whole installation is a better guess than one that lacks files.
    pub(super) fn whole_first(&mut self) {
        self.complete
            .sort_by_key(|folder| Complete::whole(folder).is_err());
    }

    fn checkout(&mut self, root: &Path) {
        let Ok(root) = folders::real(root) else {
            return;
        };
        for build in BUILDS {
            self.candidate(&root.join(build));
        }
    }

    fn windows_drive(&mut self, drive: &Path) {
        self.libraries(drive);
        self.libraries(&drive.join("Program Files"));
        self.libraries(&drive.join("Program Files (x86)"));
    }

    pub(super) fn libraries(&mut self, root: &Path) {
        for library in LIBRARIES {
            for candidate in game_folders(&root.join(library)) {
                self.candidate(&candidate);
                self.candidate(&candidate.join("game"));
            }
        }
    }
}

fn same(a: &Path, b: &Path) -> bool {
    matches!((folders::real(a), folders::real(b)), (Ok(a), Ok(b)) if a == b)
}

fn first(path: &mut PathBuf, candidates: &[PathBuf]) {
    if let Some(candidate) = candidates.first() {
        path.clone_from(candidate);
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
            ["heroes", "homm", "h3hd", "h3 complete"]
                .iter()
                .any(|id| name.contains(id))
                .then(|| entry.path())
        })
        .collect();
    folders.sort();
    folders
}
