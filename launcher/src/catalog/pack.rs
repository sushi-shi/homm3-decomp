//! Read the byte-counted records used by both runtimes. Never evaluate
//! Luau, and never search inside a module body for the next header.
use super::{Catalog, Setting, modules, rules};
use std::collections::BTreeSet;
use std::fs::File;
use std::io::Read;
use std::path::Path;

const MAX_FILE: usize = 1024 * 1024;
const MAX_PACK: usize = 24 * MAX_FILE;
const MAX_FILES: usize = 1024;
const MAX_SELECTABLE: usize = 512;

pub(super) fn read(path: &Path) -> Result<Catalog, String> {
    let mut bytes = Vec::new();
    File::open(path)
        .and_then(|f| f.take(MAX_PACK as u64 + 1).read_to_end(&mut bytes))
        .map_err(|e| format!("Cannot read {}. {e}", path.display()))?;
    parse(&bytes)
}

fn header<'a>(input: &mut &'a [u8]) -> Result<&'a str, String> {
    let Some(end) = input.iter().position(|&b| b == b'\n') else {
        return Err("Missing record header in era.pack.".into());
    };
    let (line, rest) = input.split_at(end);
    *input = &rest[1..];
    std::str::from_utf8(line).map_err(|_| "Invalid record header in era.pack.".into())
}

fn bounds(line: &[u8], default: i32) -> Option<Setting> {
    let (low, high) = std::str::from_utf8(line.strip_prefix(b"--@range ")?)
        .ok()?
        .split_once(' ')?;
    if low.starts_with('+') || high.starts_with('+') {
        return None;
    }
    let min = low.parse::<i32>().ok()?;
    let max = high.parse::<i32>().ok()?;
    (min < max && (min..=max).contains(&default)).then_some(Setting::Range {
        label: "Setting",
        min,
        max,
    })
}

fn metadata(kind: &str, id: &str, default: i32, source: &[u8]) -> Result<Option<Setting>, String> {
    if source.contains(&0)
        || !(source.starts_with(b"--!strict\n") || source.starts_with(b"--!strict\r\n"))
    {
        return Err(format!("{id} needs strict Luau source without NUL bytes."));
    }
    if kind == "mod" && id == "api" {
        return Err("The API module must be a library.".into());
    }
    // Match readMetadata in the VM. Only the game knows which builtin IDs
    // are registered for this version of the API.
    let mut builtin = false;
    let mut range = None;
    for (index, line) in source.split(|&b| b == b'\n').enumerate().skip(1) {
        let line = line.strip_suffix(b"\r").unwrap_or(line);
        if index == 1 && line == b"--@builtin" {
            if kind != "lib" || id == "api" || default != 1 {
                return Err(format!("Invalid built-in registration for {id}."));
            }
            builtin = true;
        } else if line.starts_with(b"--@builtin") || (builtin && line.starts_with(b"--@")) {
            return Err(format!("Invalid built-in declaration for {id}."));
        } else if line.starts_with(b"--@range") {
            if range.is_some() || kind != "mod" {
                return Err(format!("Unexpected setting range for {id}."));
            }
            range = Some(
                bounds(line, default).ok_or_else(|| format!("Invalid setting range for {id}."))?,
            );
        }
    }
    Ok(range)
}

pub(super) fn parse(mut input: &[u8]) -> Result<Catalog, String> {
    if input.len() > MAX_PACK {
        return Err("The pack exceeds the game limit of 24 MiB.".into());
    }
    let (version, value) = header(&mut input)?
        .split_once(' ')
        .ok_or("Missing pack version.")?;
    let mut library = match version {
        "ERA-LUAU-1" => None,
        "ERA-LUAU-2" => Some(rules::Library::default()),
        _ => return Err("Unsupported era.pack format.".into()),
    };
    let schema = value
        .parse::<u32>()
        .ok()
        .filter(|v| v.to_string() == value)
        .ok_or("Unsupported era.pack format.")?;
    let mut names = BTreeSet::new();
    let mut scripts = Vec::new();
    while !input.is_empty() {
        // A fifth token already makes the row invalid. Do not allocate a
        // vector proportional to an arbitrarily long malformed line.
        let row: Vec<_> = header(&mut input)?
            .split_ascii_whitespace()
            .take(5)
            .collect();
        let &[kind @ ("mod" | "lib"), id, setting, size] = row.as_slice() else {
            return Err("Invalid module header in era.pack.".into());
        };
        if names.len() == MAX_FILES || !super::module_name(id) || !names.insert(id) {
            return Err("Too many modules, invalid ID or duplicate module in era.pack.".into());
        }
        let default = setting
            .parse::<i32>()
            .map_err(|_| format!("Invalid setting for {id}."))?;
        let size = size
            .parse::<usize>()
            .ok()
            .filter(|n| (1..=MAX_FILE).contains(n))
            .ok_or_else(|| format!("Invalid size for {id}."))?;
        let Some((source, rest)) = input.split_at_checked(size) else {
            return Err(format!("Incomplete module {id}."));
        };
        if let Some(rules) = &mut library {
            if setting != "1"
                || !source.starts_with(b"--!strict\n") && !source.starts_with(b"--!strict\r\n")
                || source.contains(&0)
            {
                return Err(format!("Invalid rule record for {id}."));
            }
            if kind == "mod" {
                if scripts.len() == MAX_SELECTABLE {
                    return Err("Too many features in era.pack.".into());
                }
                scripts.push(rules.feature(id, source)?);
            }
            input = rest;
            continue;
        }
        let range = metadata(kind, id, default, source)?;
        if kind == "mod" {
            if scripts.len() == MAX_SELECTABLE {
                return Err("The pack exceeds the game limit of 512 selectable modules.".into());
            }
            let mut script = modules::script(id, default, source);
            if let Some(setting) = range {
                script.setting = setting;
            }
            scripts.push(script);
        }
        input = rest;
    }
    if scripts.is_empty() {
        return Err("No playable scripts were found in era.pack.".into());
    }
    if let Some(rules) = library {
        if !names.contains("_encounters") {
            return Err("Missing encounter catalogue.".into());
        }
        scripts.sort_by(|a, b| a.id.cmp(&b.id));
        return Ok(Catalog {
            schema,
            scripts,
            rules: Some(rules),
        });
    }
    Ok(Catalog::from_scripts(schema, scripts))
}
