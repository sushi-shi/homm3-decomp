//! Read counted records and feature metadata. Never evaluate Luau or
//! search inside a module body for the next header.
use super::{Asset, Catalog, Preset, Script};
use std::collections::{BTreeMap, BTreeSet};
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

// Only selectable feature names are profile keys. Behavior paths are
// private to their package and never become filesystem paths.
fn record_name(kind: &str, id: &str) -> bool {
    if kind == "mod" {
        return super::module_name(id);
    }
    if id == "_encounters" {
        return true;
    }
    if let Some(name) = id.strip_prefix("_shared_") {
        return id.len() <= 64 && super::module_name(name);
    }
    let mut parts = id.split('/');
    matches!(
        (parts.next(), parts.next(), parts.next(), parts.next()),
        (Some(package), Some(area), Some(file), None)
            if super::module_name(package) && super::path_part(area) && super::path_part(file)
    )
}

fn header<'a>(input: &mut &'a [u8]) -> Result<&'a str, String> {
    let Some(end) = input.iter().position(|&b| b == b'\n') else {
        return Err("Missing record header in era.pack.".into());
    };
    let (line, rest) = input.split_at(end);
    *input = &rest[1..];
    std::str::from_utf8(line).map_err(|_| "Invalid record header in era.pack.".into())
}

#[derive(serde::Deserialize)]
#[serde(deny_unknown_fields)]
struct Feature {
    group: String,
    description: String,
    presets: Vec<Preset>,
    media: Option<Media>,
    #[serde(default)]
    providers: BTreeMap<String, String>,
}

#[derive(serde::Deserialize)]
#[serde(rename_all = "lowercase")]
enum Media {
    Wog,
}

fn label(value: &str, max: usize) -> bool {
    !value.is_empty()
        && value.len() <= max
        && value.trim() == value
        && !value.chars().any(char::is_control)
}

impl Catalog {
    fn feature(&mut self, id: &str, src: &[u8]) -> Result<Script, String> {
        let header = src
            .split(|c| *c == b'\n')
            .nth(1)
            .and_then(|line| line.strip_prefix(b"--@feature "))
            .filter(|data| data.len() <= 2048)
            .ok_or_else(|| format!("Missing feature information for {id}."))?;
        let info: Feature = serde_json::from_slice(header)
            .map_err(|e| format!("Invalid feature information for {id}. {e}"))?;
        if !label(&info.group, 48) || !label(&info.description, 220) {
            return Err(format!("Invalid group or description for {id}."));
        }
        for preset in info.presets {
            if preset == Preset::Vanilla
                || !self
                    .memberships
                    .entry(preset)
                    .or_default()
                    .insert(id.into())
            {
                return Err(format!("Invalid preset membership for {id}."));
            }
        }
        for (role, provider) in &info.providers {
            if !label(role, 32) || !super::module_name(provider) {
                return Err(format!("Invalid provider of {role} for {id}."));
            }
        }
        let title = id
            .replace('_', " ")
            .split_whitespace()
            .map(|word| {
                let mut s = word.to_owned();
                s[..1].make_ascii_uppercase();
                s
            })
            .collect::<Vec<_>>()
            .join(" ");
        Ok(Script {
            id: id.into(),
            title,
            group: info.group,
            description: info.description,
            providers: info.providers,
            media: info.media.map(|Media::Wog| Asset::Wog),
        })
    }
}

pub(super) fn parse(mut input: &[u8]) -> Result<Catalog, String> {
    if input.len() > MAX_PACK {
        return Err("The pack exceeds the game limit of 24 MiB.".into());
    }
    let schema = header(&mut input)?
        .strip_prefix("ERA-LUAU-2 ")
        .ok_or("Unsupported era.pack format. Choose an ERA Rules build.")?;
    let schema = schema
        .parse::<u32>()
        .ok()
        .filter(|v| v.to_string() == schema)
        .ok_or("Invalid rule schema in era.pack.")?;
    let mut catalog = Catalog {
        schema,
        ..Catalog::default()
    };
    let mut names = BTreeSet::new();
    let mut encounters = false;
    while !input.is_empty() {
        let line = header(&mut input)?;
        if line.len() > 224 {
            return Err("Invalid module header in era.pack.".into());
        }
        let mut fields = line.split_ascii_whitespace();
        let (Some(kind @ ("mod" | "lib")), Some(id), Some("1"), Some(size), None) = (
            fields.next(),
            fields.next(),
            fields.next(),
            fields.next(),
            fields.next(),
        ) else {
            return Err("Invalid module header in era.pack.".into());
        };
        if names.len() == MAX_FILES || !record_name(kind, id) || !names.insert((kind, id)) {
            return Err("Too many modules, invalid ID or duplicate module in era.pack.".into());
        }
        let size = size
            .parse::<usize>()
            .ok()
            .filter(|n| (1..=MAX_FILE).contains(n))
            .ok_or_else(|| format!("Invalid size for {id}."))?;
        let Some((source, rest)) = input.split_at_checked(size) else {
            return Err(format!("Incomplete module {id}."));
        };
        if !(source.starts_with(b"--!strict\n") || source.starts_with(b"--!strict\r\n"))
            || source.contains(&0)
        {
            return Err(format!("Invalid rule record for {id}."));
        }
        if kind == "mod" {
            if catalog.scripts.len() == MAX_SELECTABLE {
                return Err("Too many features in era.pack.".into());
            }
            let script = catalog.feature(id, source)?;
            catalog.scripts.push(script);
        } else if id == "_encounters" {
            encounters = true;
        }
        input = rest;
    }
    if catalog.scripts.is_empty() {
        return Err("No playable scripts were found in era.pack.".into());
    }
    if !encounters {
        return Err("Missing encounter catalogue.".into());
    }
    catalog.scripts.sort_by(|a, b| a.id.cmp(&b.id));
    Ok(catalog)
}
