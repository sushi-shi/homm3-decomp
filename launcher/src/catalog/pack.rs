//! Read the same byte-counted records as era/vm/runtime.cpp. Never evaluate
//! Luau, and never search inside a module body for the next header.
use super::{Catalog, modules};
use std::collections::BTreeSet;
use std::fs::File;
use std::io::Read;
use std::path::Path;

const MAX_FILE: usize = 1024 * 1024;
const MAX_PACK: usize = 24 * MAX_FILE;
const MAX_FILES: usize = 512;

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

pub(super) fn parse(mut input: &[u8]) -> Result<Catalog, String> {
    if input.len() > MAX_PACK {
        return Err("The pack exceeds the game limit of 24 MiB.".into());
    }
    let schema = header(&mut input)?
        .strip_prefix("ERA-LUAU-1 ")
        .and_then(|value| value.parse::<u32>().ok().filter(|v| v.to_string() == value))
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
        if names.len() == MAX_FILES
            || id.len() > 64
            || !names.insert(id)
            || !id
                .bytes()
                .all(|c| c.is_ascii_lowercase() || c.is_ascii_digit() || c == b'_')
        {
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
        if !source.starts_with(b"--!strict") {
            return Err(format!("{id} needs strict Luau source."));
        }
        if kind == "mod" {
            scripts.push(modules::script(id, default, source));
        }
        input = rest;
    }
    if scripts.is_empty() {
        return Err("No playable scripts were found in era.pack.".into());
    }
    Ok(Catalog::from_scripts(schema, scripts))
}
