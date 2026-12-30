use super::{Complete, Directory, GameBuild, HD_DATA, HdData, Settings};
use crate::storage::Storage;
use std::env;
use std::fs;
use std::path::{Path, PathBuf};

/// Programs built from this branch, and folders that look right, best first.
/// Choosing one checks it in full.
#[derive(Debug)]
pub struct Discovery {
    /// The launcher's own folder, whose copies are not worth finding.
    own: PathBuf,
    pub programs: Vec<PathBuf>,
    pub complete: Vec<PathBuf>,
    pub hd: Vec<PathBuf>,
}

/// Where the build commands of the README put the game.
const BUILDS: [&str; 3] = ["build/src/Game", "build/cxx17/src/Game", "build/vs"];

// Probe only known installation roots and immediate game folders. Never
// walk a whole drive or run an installer to learn where the files are.
pub fn discover(storage: &Storage) -> Discovery {
    let mut found = Discovery::outside(storage.root());
    for var in ["H3HD_GAME_DIR", "H3HD_COMPLETE_DIR", "H3HD_DATA_DIR"] {
        if let Some(path) = env::var_os(var) {
            found.candidate(Path::new(&path));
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
    found.whole_first();
    found
}

impl Discovery {
    pub(super) fn outside(own: &Path) -> Self {
        Self {
            own: own.to_path_buf(),
            programs: Vec::new(),
            complete: Vec::new(),
            hd: Vec::new(),
        }
    }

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
        if settings.hd.as_os_str().is_empty() {
            first(&mut settings.hd, &self.hd);
        }
    }

    /// Look into a folder again, where a program may be new.
    pub fn add(&mut self, folder: &Path) {
        self.candidate(folder);
    }

    pub(super) fn candidate(&mut self, root: &Path) {
        if !root.is_absolute() {
            return;
        }
        let Ok(folder) = Directory::read(root) else {
            return;
        };
        let path = folder.path.clone();
        if path.starts_with(&self.own) {
            return;
        }
        // HD's folder and the installed game are often one and the same.
        let hd = folder.file(HD_DATA).is_dir();
        let complete = folder
            .child("Data")
            .is_some_and(|data| data.file("H3bitmap.lod").is_file());
        let read = || Directory::read(&path).map_err(|e| e.to_string());
        let programs = folder.names.iter();
        for (_, program) in programs.filter(|(name, _)| name.ends_with(".exe")) {
            if !self.programs.contains(program) && GameBuild::read(program).is_ok() {
                self.programs.push(program.clone());
            }
        }
        if complete && !self.complete.contains(&path) {
            self.complete.push(path.clone());
        }
        if hd && !self.hd.contains(&path) && read().and_then(HdData::read).is_ok() {
            self.hd.push(path);
        }
    }

    /// A whole installation is a better guess than one that lacks files.
    pub(super) fn whole_first(&mut self) {
        let whole = |path: &PathBuf| {
            let folder = Directory::read(path).map_err(|e| e.to_string());
            folder.and_then(Complete::read).is_ok()
        };
        self.complete.sort_by_key(|path| !whole(path));
    }

    fn checkout(&mut self, root: &Path) {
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
        for library in ["Games", "GOG Games", "GOG.com", "GOG Galaxy/Games", "3DO"] {
            for candidate in game_folders(&root.join(library)) {
                self.candidate(&candidate);
                self.candidate(&candidate.join("game"));
            }
        }
    }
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
