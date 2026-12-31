//! Where the game keeps the player's files and what it remembers of the
//! installed game, as `src/Platform/*/System.cpp` has it.
//!
//! ```text
//!            the player's folder                   installed-game lies in
//! Linux      ~/.local/share/homm3                  ~/.config/homm3
//! Mac        ~/Library/Application Support/homm3   the player's folder
//! Windows    %APPDATA%\homm3                       the player's folder
//! ```

use std::env;
use std::fs;
use std::path::PathBuf;

/// A folder named by a variable that is set to something.
pub fn variable(name: &str) -> Option<PathBuf> {
    env::var_os(name)
        .filter(|value| !value.is_empty())
        .map(PathBuf::from)
}

/// The system's folder for what programs keep for a player.
#[cfg(windows)]
pub fn data() -> Option<PathBuf> {
    variable("APPDATA")
}

#[cfg(target_os = "macos")]
pub fn data() -> Option<PathBuf> {
    variable("HOME").map(|home| home.join("Library/Application Support"))
}

#[cfg(not(any(windows, target_os = "macos")))]
pub fn data() -> Option<PathBuf> {
    variable("XDG_DATA_HOME").or_else(|| variable("HOME").map(|home| home.join(".local/share")))
}

/// The folder of the player's settings, saved games and sessions. It need not
/// be there yet. `HOMM3_USER_DATA` names another, as it does for the game.
pub fn player_folder() -> Result<PathBuf, String> {
    let folder = variable("HOMM3_USER_DATA")
        .or_else(|| data().map(|data| data.join("homm3")))
        .ok_or("Set HOMM3_USER_DATA to a folder for the settings and saved games.")?;
    std::path::absolute(&folder).map_err(|e| format!("Cannot use {} ({e}).", folder.display()))
}

/// The installed games in the game's own notes: the player showed it one when
/// it was started by itself.
pub fn remembered_games() -> Vec<PathBuf> {
    #[cfg(any(windows, target_os = "macos"))]
    let folder = data();
    #[cfg(not(any(windows, target_os = "macos")))]
    let folder =
        variable("XDG_CONFIG_HOME").or_else(|| variable("HOME").map(|home| home.join(".config")));
    let notes = folder.map(|folder| folder.join("homm3/installed-game"));
    let text = notes.and_then(|notes| fs::read_to_string(notes).ok());
    let text = text.unwrap_or_default();
    text.lines().map(PathBuf::from).collect()
}

/// The folder that the installer of the original wrote down.
#[cfg(windows)]
pub fn registered_game() -> Option<PathBuf> {
    use windows_sys::Win32::Foundation::ERROR_SUCCESS;
    use windows_sys::Win32::System::Registry::{
        HKEY_LOCAL_MACHINE, RRF_RT_REG_SZ, RRF_SUBKEY_WOW6432KEY, RegGetValueW,
    };
    use windows_sys::core::w;

    let mut name = [0u16; 260];
    let mut bytes = size_of_val(&name) as u32;
    // The original game registers a 32-bit AppPath. Pass the buffer capacity
    // in bytes and accept only a REG_SZ value with a terminating NUL.
    let result = unsafe {
        RegGetValueW(
            HKEY_LOCAL_MACHINE,
            w!("SOFTWARE\\New World Computing\\Heroes of Might and Magic® III\\1.0"),
            w!("AppPath"),
            RRF_RT_REG_SZ | RRF_SUBKEY_WOW6432KEY,
            std::ptr::null_mut(),
            name.as_mut_ptr().cast(),
            &mut bytes,
        )
    };
    if result != ERROR_SUCCESS {
        return None;
    }
    let end = name.iter().position(|&n| n == 0)?;
    Some(PathBuf::from(String::from_utf16(&name[..end]).ok()?))
}
