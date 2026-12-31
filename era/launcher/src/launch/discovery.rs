use super::{BUILDS, Catalog, GameBuild, complete_folder, folders, pack_in};
use crate::places;
use std::env;
use std::fs;
use std::path::{Path, PathBuf};

/// Folders with a build of this branch, and installed games, best first.
#[derive(Debug, Default)]
pub struct Discovery {
    pub games: Vec<PathBuf>,
    pub assets: Vec<PathBuf>,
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
    for name in ["H3ERA_GAME_DIR", "HOMM3_DATA"] {
        if let Some(path) = places::variable(name) {
            found.candidate(&path);
        }
    }
    if let Ok(exe) = env::current_exe()
        && let Some(parent) = exe.parent()
    {
        found.candidate(parent);
        // A build of the launcher in a source checkout, whose root is above
        // era/launcher/target/release, or one more folder for another system.
        for ancestor in parent.ancestors().take(6) {
            found.checkout(ancestor);
        }
    }
    if let Ok(cwd) = env::current_dir() {
        found.candidate(&cwd);
        // The checkout's root, or era/launcher in it.
        for ancestor in cwd.ancestors().take(3) {
            found.checkout(ancestor);
        }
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
    found
}

impl Discovery {
    /// A vanished temporary build must not strand an existing profile.
    /// Keep a deliberate selection (including a pack-only preview) and
    /// replace a missing path only with a complete, matching package.
    pub fn select_game(&self, saved: &mut PathBuf) {
        let matching = |folder: &&PathBuf| {
            let (Ok(game), Some(pack)) = (GameBuild::find(folder), pack_in(folder)) else {
                return false;
            };
            game.matches(&pack).is_ok() && Catalog::read(&pack).is_ok()
        };
        let choice = if saved.as_os_str().is_empty() {
            self.games.first()
        } else if matches!(saved.try_exists(), Ok(false)) {
            self.games.iter().find(matching)
        } else {
            None
        };
        if let Some(folder) = choice {
            saved.clone_from(folder);
        }
    }

    /// Look for both in a folder: a build can lie in the installed game.
    pub(super) fn candidate(&mut self, folder: &Path) {
        if !folder.is_absolute() {
            return;
        }
        // The folder of a build stays as it is named: a link such as Nix's
        // result leads to the next build tomorrow. A pack on its own is
        // enough for previewing and editing presets.
        if !self.games.iter().any(|known| same(known, folder))
            && (pack_in(folder).is_some() || GameBuild::find(folder).is_ok())
        {
            self.games.push(folder.to_path_buf());
        }
        if let Ok(folder) = complete_folder(folder)
            && folders::find(&folder, "Data/H3bitmap.lod").is_some()
            && !self.assets.contains(&folder)
        {
            self.assets.push(folder);
        }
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

    fn libraries(&mut self, root: &Path) {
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
