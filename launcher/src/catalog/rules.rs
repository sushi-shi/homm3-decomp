//! Declarative packs supply their own descriptions and memberships.
//! There is no Luau parser or script execution in the launcher.
use super::{Asset, Preset, Script, Selection, Setting};
use std::collections::{BTreeMap, BTreeSet};

#[derive(serde::Deserialize)]
#[serde(deny_unknown_fields)]
struct Feature {
    group: String,
    description: String,
    presets: Vec<Preset>,
    media: Option<Media>,
    exclusive: Option<String>,
}

#[derive(serde::Deserialize)]
#[serde(rename_all = "lowercase")]
enum Media {
    Wog,
}

#[derive(Debug, Default, Clone)]
pub(super) struct Library {
    memberships: BTreeMap<Preset, Selection>,
    roles: BTreeMap<String, String>,
}

fn label(value: &str, max: usize) -> bool {
    !value.is_empty()
        && value.len() <= max
        && value.trim() == value
        && !value.chars().any(char::is_control)
}

impl Library {
    pub fn feature(&mut self, id: &str, src: &[u8]) -> Result<Script, String> {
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
        let mut seen = BTreeSet::new();
        for preset in info.presets {
            if matches!(preset, Preset::Vanilla | Preset::Released) || !seen.insert(preset) {
                return Err(format!("Invalid preset membership for {id}."));
            }
            self.memberships
                .entry(preset)
                .or_default()
                .push((id.into(), 1));
        }
        if let Some(role) = info.exclusive {
            if !label(&role, 64) {
                return Err(format!("Invalid exclusive role for {id}."));
            }
            self.roles.insert(id.into(), role);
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
            default: 1,
            number: 0,
            setting: Setting::Toggle,
            sources: &[],
            requires: vec![],
            needs: vec![],
            disables: vec![],
            assets: match info.media {
                Some(Media::Wog) => vec![Asset::Wog],
                None => vec![],
            },
        })
    }

    pub fn preset(&self, preset: Preset) -> Result<Selection, String> {
        if preset == Preset::Vanilla {
            return Ok(vec![]);
        }
        let enabled = self
            .memberships
            .get(&preset)
            .ok_or_else(|| format!("This rule pack has no {} preset.", preset.title()))?;
        if let Some(problem) = self.conflict(enabled) {
            return Err(problem);
        }
        Ok(enabled.clone())
    }

    pub fn conflict(&self, selected: &Selection) -> Option<String> {
        let mut assigned = BTreeMap::new();
        for (id, _) in selected {
            if let Some(role) = self.roles.get(id)
                && let Some(other) = assigned.insert(role, id)
                && id != other
            {
                return Some(format!("Choose only one {role} between {other} and {id}."));
            }
        }
        None
    }
}
