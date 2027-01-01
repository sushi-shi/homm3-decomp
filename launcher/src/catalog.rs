//! The pack supplies all rules, including their presets and constraints.
//! Enabled rules form a set, independent of selection order.
use std::collections::{BTreeMap, BTreeSet};
use std::fmt::Write;
use std::path::Path;

mod pack;

pub type Selection = BTreeSet<String>;

#[derive(Debug, Copy, Clone, PartialEq, Eq, PartialOrd, Ord, serde::Deserialize)]
pub enum Preset {
    Vanilla,
    WoG,
    Era,
    AdvancedClasses,
}

impl Preset {
    pub const ALL: [Self; 4] = [Self::Vanilla, Self::Era, Self::WoG, Self::AdvancedClasses];

    pub fn title(self) -> &'static str {
        match self {
            Self::Vanilla => "Vanilla",
            Self::WoG => "WoG",
            Self::Era => "ERA",
            Self::AdvancedClasses => "Advanced Classes",
        }
    }

    pub fn description(self) -> &'static str {
        match self {
            Self::Vanilla => "Play Complete with scripts off.",
            Self::Era => "Fund towns, train armies and search camps. Uses the Complete roster.",
            Self::WoG => {
                "Explore caves, train companions and visit the Emerald Tower. Requires WoG."
            }
            Self::AdvancedClasses => "Choose careers and promote a Seer or Warden. Requires WoG.",
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Asset {
    Wog,
    EraScripts,
    GemHota,
    TenSkills,
    Wallpapers,
    Chronicles,
    BattleQueue,
    Trainer,
    Battlefields,
    Classes,
    Workshops,
    GemInterface,
    Difficulty,
    MixedNeutrals,
}

impl Asset {
    pub const ALL: [Self; 14] = [
        Self::Wog,
        Self::EraScripts,
        Self::GemHota,
        Self::TenSkills,
        Self::Wallpapers,
        Self::Chronicles,
        Self::BattleQueue,
        Self::Trainer,
        Self::Battlefields,
        Self::Classes,
        Self::Workshops,
        Self::GemInterface,
        Self::Difficulty,
        Self::MixedNeutrals,
    ];

    // Keep the search locations and the installation tips in agreement
    // with ResourceManager::OpenMods. Any one of the files suffices.
    pub fn archives(self) -> (&'static str, &'static [&'static str]) {
        match self {
            Self::Wog => ("WoG", &["hmm35wog.pac"]),
            Self::EraScripts => ("ERA Scripts", &["ERA Scripts.pac"]),
            Self::GemHota => ("Game Enhancement Mod", &["gem_hota.pac"]),
            Self::TenSkills => ("10SSkills", &["10SSkills.pac", "10SSkills.zip"]),
            Self::Wallpapers => ("Random wallpaper", &["rwm_png.zip"]),
            Self::Chronicles => ("WoG", &["campaigns_data.pac"]),
            Self::BattleQueue => ("BattleQueue", &["BattleQueue.pac"]),
            Self::Trainer => ("TrainerX", &["Trainer.pac"]),
            Self::Battlefields => ("TrainerX", &["Custom_BF.pac"]),
            Self::Classes => ("Advanced Classes Mod", &["advanced classes mod.pac"]),
            Self::Workshops => ("Advanced Classes Mod", &["warmachines.pac"]),
            Self::GemInterface => ("Game Enhancement Mod", &["gem_interface.pac"]),
            Self::Difficulty => ("Difficulty Mod", &["difficulty mod.pac"]),
            Self::MixedNeutrals => ("Mixed Neutrals", &["mixed neutrals.pac"]),
        }
    }

    pub fn title(self) -> &'static str {
        match self {
            Self::TenSkills => "10SSkills.pac or 10SSkills.zip",
            Self::Chronicles => "Tarnum portraits",
            _ => self.archives().1[0],
        }
    }
}

#[derive(Debug, Clone)]
pub struct Script {
    pub id: String,
    pub title: String,
    pub description: String,
    pub group: String,
    pub media: Option<Asset>,
    providers: BTreeMap<String, String>,
}

// Module identifiers follow the same rules in the pack and in era.cfg.
pub(crate) fn module_name(id: &str) -> bool {
    id != "contracts" && path_part(id)
}

fn path_part(id: &str) -> bool {
    (1..=64).contains(&id.len())
        && id.as_bytes()[0].is_ascii_lowercase()
        && id
            .bytes()
            .all(|c| c.is_ascii_lowercase() || c.is_ascii_digit() || c == b'_')
}

#[derive(Debug, Default, Clone)]
pub struct Catalog {
    pub schema: u32,
    pub scripts: Vec<Script>,
    memberships: BTreeMap<Preset, Selection>,
}

impl Catalog {
    pub fn read(pack_path: &Path) -> Result<Self, String> {
        pack::read(pack_path)
    }

    pub fn get(&self, id: &str) -> Option<&Script> {
        self.scripts
            .binary_search_by(|s| s.id.as_str().cmp(id))
            .ok()
            .map(|i| &self.scripts[i])
    }

    pub fn preset(&self, preset: Preset) -> Result<Selection, String> {
        if preset == Preset::Vanilla {
            return Ok(Selection::new());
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

    fn conflict(&self, selected: &Selection) -> Option<String> {
        let mut assigned = BTreeMap::new();
        for id in selected {
            let Some(script) = self.get(id) else { continue };
            for (role, provider) in &script.providers {
                let (owner, previous) = *assigned.entry(role).or_insert((provider, id));
                if owner != provider {
                    return Some(format!("Choose only one {role} between {previous} and {id}."));
                }
            }
        }
        None
    }

    pub fn enable(&self, selected: &mut Selection, id: &str) -> Result<(), String> {
        let rule = self.get(id).ok_or_else(|| format!("Unknown rule {id}."))?;
        if selected.insert(rule.id.clone())
            && let Some(problem) = self.conflict(selected)
        {
            selected.remove(id);
            return Err(problem);
        }
        Ok(())
    }

    /// Check the profile against the installed pack just before Play.
    pub fn check(&self, selected: &Selection, assets: &[Asset]) -> Vec<String> {
        let mut errors = Vec::new();
        errors.extend(self.conflict(selected));
        let mut missing = Vec::new();
        for id in selected {
            let Some(script) = self.get(id) else {
                errors.push(format!("This pack does not include {id}."));
                continue;
            };
            if let Some(asset) = script.media
                && !assets.contains(&asset)
                && !missing.contains(&asset)
            {
                errors.push(format!("{} requires {}.", script.title, asset.title()));
                missing.push(asset);
            }
        }
        errors
    }

    pub fn config(&self, selected: &Selection, assets: &[Asset]) -> Result<String, Vec<String>> {
        let errors = self.check(selected, assets);
        if !errors.is_empty() {
            return Err(errors);
        }
        let mut text = String::new();
        for id in selected {
            writeln!(text, "{id} 1").unwrap();
        }
        Ok(text)
    }
}
