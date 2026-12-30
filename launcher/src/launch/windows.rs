use crate::options::Size;
use crate::storage::Settings;
use std::path::{Path, PathBuf};
use std::process::Command;

use windows_sys::Win32::Foundation::ERROR_SUCCESS;
use windows_sys::Win32::Globalization::{
    CP_UTF8, GetACP, WC_NO_BEST_FIT_CHARS, WideCharToMultiByte,
};
use windows_sys::Win32::System::Registry::{
    HKEY_LOCAL_MACHINE, RRF_RT_REG_SZ, RRF_SUBKEY_WOW6432KEY, RegGetValueW,
};
use windows_sys::core::w;

pub(super) fn registered_game() -> Option<PathBuf> {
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

pub(super) fn windows_path(path: &Path) -> Result<(String, usize), String> {
    let name = path
        .to_str()
        .ok_or("The folder path cannot be read by Windows.")?;
    let name = name
        .strip_prefix(r"\\?\")
        .unwrap_or(name)
        .replace('/', r"\");
    // All game filenames flow through Win32 A APIs with fixed-size buffers.
    // Ask Windows for the lossless byte count in the current ANSI code page.
    let page = unsafe { GetACP() };
    let bytes = if page == CP_UTF8 {
        name.len()
    } else {
        let wide: Vec<_> = name.encode_utf16().collect();
        let mut fallback = 0;
        // A null output with size zero requests the count. The input length
        // is the number of initialized UTF-16 code units, excluding the NUL.
        let count = unsafe {
            WideCharToMultiByte(
                page,
                WC_NO_BEST_FIT_CHARS,
                wide.as_ptr(),
                wide.len() as i32,
                std::ptr::null_mut(),
                0,
                std::ptr::null(),
                &mut fallback,
            )
        };
        if count <= 0 || fallback != 0 {
            return Err(format!(
                "The game cannot read {name} with the current Windows language settings."
            ));
        }
        count as usize
    };
    Ok((name, bytes))
}

/// Whether the read-only mark is off. Windows gives an old program like the
/// game a copy of its own of a protected file, as under Program Files, so
/// that the launcher's own rights say nothing.
pub(super) fn can_write(path: &Path) -> bool {
    path.metadata()
        .is_ok_and(|file| !file.permissions().readonly())
}

/// Windows starts the program itself.
pub(super) fn runner(_settings: &Settings) -> Result<(), String> {
    Ok(())
}

pub(super) fn command(
    _settings: &Settings,
    _desktop: Option<Size>,
    program: &Path,
) -> Result<Command, String> {
    Ok(Command::new(program))
}
