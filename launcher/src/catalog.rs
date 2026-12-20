//! The installed pack supplies script IDs and default values. Only modules
//! present in that pack can enter a profile, in the chosen dispatch order.
use std::collections::{BTreeMap, BTreeSet};
use std::fmt::Write;
use std::path::Path;

mod descriptions;
pub mod difficulty;
pub mod map_rules;
mod modules;
pub mod neutral;
mod pack;
#[cfg(test)]
mod tests;

pub type Selection = Vec<(String, i32)>;

pub const ARMY_TRAINING: &str = "wog_ai_experience";
pub const CUSTOM: i32 = 7;
pub const TRAINING_RATES: [&str; 4] = [
    "wog_ai_multiplier",
    "wog_ai_garrison",
    "wog_ai_base",
    "wog_human_multiplier",
];

#[derive(Debug, Copy, Clone, PartialEq, Eq)]
pub enum Preset {
    Vanilla,
    WoG,
    Era,
    AdvancedClasses,
}

impl Preset {
    pub const ALL: [Self; 4] = [Self::Vanilla, Self::WoG, Self::Era, Self::AdvancedClasses];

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
            Self::WoG => "Lead commanders and send spies. Requires the WoG archive.",
            Self::Era => "Learn extra skills, earn achievements and save with hotkeys.",
            Self::AdvancedClasses => "Train heroes with new classes and combat skills.",
        }
    }

    /// Companion scripts are optional, since a profile can use an older pack.
    fn companions(self) -> &'static [&'static str] {
        match self {
            Self::Vanilla | Self::WoG => &[],
            Self::Era => &[
                "gem_settings",
                "gem_town",
                "gem_scripts",
                "gem_fixes",
                "gem_hints",
                "gem_spell_research",
                "gem_monoliths",
                "gem_orders",
                "gem_hota",
                "gem_darkness",
            ],
            Self::AdvancedClasses => &[
                "ac_switching_actions",
                "wog_commanders",
                "es_battle_experience",
                "wog_commander_class",
                "wog_banner_orders",
                ARMY_TRAINING,
            ],
        }
    }

    fn modules(self) -> &'static [&'static str] {
        match self {
            Self::Vanilla => &[],
            Self::WoG => &[
                "quick_savings",
                "wog_rename_hero",
                "wog_rename_town",
                "wog_dwelling_hint",
                "es_battle_experience",
                ARMY_TRAINING,
                "wog_banner_orders",
                "wog_commanders",
                "wog_commander_class",
                "wog_henchmen",
                "wog_witch_huts",
                "wog_mysticism",
                "wog_living_scrolls",
                "wog_week_of_monsters",
                "wogify",
                "wog_world",
                "wog_chest",
                "wog_arcane_tower",
                "wog_market_of_time",
                "wog_forgotten_shrine",
                "wog_adventure_cave",
                "wog_garrisons",
                "wog_neutral_units",
                "wog_castle_upgrading",
                "wog_espionage",
                "wog_scouting_i",
                "wog_scouting_ii",
                "wog_sorcery",
                "wog_sorcery_ii",
                "wog_eagle_eye_i",
                "wog_eagle_eye_ii",
                "wog_learning_i",
                "wog_learning_ii",
                "wog_scholar",
                "wog_mysticism_ii",
                "wog_resistance_i",
                "wog_resistance_ii",
                "wog_pathfinding",
                "wog_navigation",
                "wog_luck",
                "wog_tactics",
                "wog_armorer",
                "wog_artillery",
                "wog_first_aid",
                "wog_skill_text",
            ],
            Self::Era => &[
                "quick_savings",
                "es_artifact_helper",
                "es_tavern_preview",
                "es_secondary_skills",
                "secondary_skills_scrolling",
                "es_advanced_stones",
                "es_mana_shrines",
                "es_achievements",
                "es_scholars",
                "es_experience_exchange",
                "es_battle_experience",
                "es_external_upgrades",
                "es_additional_upgrades",
                "es_field_repairs",
                "es_medicine",
                "es_study_scrolls",
                "es_monster_resources",
            ],
            Self::AdvancedClasses => &["advanced_classes"],
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Asset {
    Wog,
    EraScripts,
    GemHota,
    Chronicles,
}

impl Asset {
    pub const ALL: [Self; 4] = [Self::Wog, Self::EraScripts, Self::GemHota, Self::Chronicles];

    pub fn title(self) -> &'static str {
        match self {
            Self::Wog => "hmm35wog.pac",
            Self::EraScripts => "ERA Scripts.pac",
            Self::GemHota => "gem_hota.pac",
            Self::Chronicles => "Tarnum portraits",
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FlagGroup {
    pub label: &'static str,
    pub values: &'static [(i32, &'static str)],
}

impl FlagGroup {
    pub fn mask(self) -> i32 {
        self.values.iter().fold(0, |mask, (bit, _)| mask | bit)
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Setting {
    Toggle,
    MapRules,
    NeutralDifficulty,
    Difficulty {
        fields: &'static [difficulty::Field],
        groups: &'static [FlagGroup],
    },
    Range {
        label: &'static str,
        min: i32,
        max: i32,
    },
    Choice {
        label: &'static str,
        values: &'static [(i32, &'static str)],
    },
    Flags {
        minimum: u32,
        groups: &'static [FlagGroup],
    },
}

impl Setting {
    fn accepts(self, value: i32, default: i32) -> bool {
        match self {
            Self::Toggle => value == default,
            Self::MapRules => value & !map_rules::VALID == 0,
            Self::NeutralDifficulty => neutral::accepts(value),
            Self::Difficulty { fields, groups } => difficulty::accepts(value, fields, groups),
            Self::Range { min, max, .. } => (min..=max).contains(&value),
            Self::Choice { values, .. } => values.iter().any(|&(option, _)| value == option),
            Self::Flags { minimum, groups } => {
                let allowed = groups.iter().fold(0, |mask, group| mask | group.mask());
                value.count_ones() >= minimum && value & !allowed == 0
            }
        }
    }
}

#[derive(Debug, Clone)]
pub struct Script {
    pub id: String,
    pub sources: &'static [&'static str],
    pub title: String,
    pub description: String,
    pub group: String,
    pub default: i32,
    pub setting: Setting,
    pub requires: Vec<String>,
    pub conflicts: Vec<String>,
    pub assets: Vec<Asset>,
}

#[derive(Debug, Default, Clone)]
pub struct Catalog {
    pub schema: u32,
    pub scripts: Vec<Script>,
}

impl Catalog {
    // Resolve conflicts once the complete pack is known. A declaration on
    // either endpoint applies both ways, independent of record and load order.
    fn from_scripts(schema: u32, mut scripts: Vec<Script>) -> Self {
        let index: BTreeMap<_, _> = scripts
            .iter()
            .enumerate()
            .map(|(i, s)| (s.id.as_str(), i))
            .collect();
        let mut conflicts = vec![BTreeSet::new(); scripts.len()];
        for (i, script) in scripts.iter().enumerate() {
            for other in &script.conflicts {
                if let Some(&j) = index.get(other.as_str())
                    && i != j
                {
                    conflicts[i].insert(other.clone());
                    conflicts[j].insert(script.id.clone());
                }
            }
        }
        for (script, resolved) in scripts.iter_mut().zip(conflicts) {
            script.conflicts = resolved.into_iter().collect();
        }
        Self { schema, scripts }
    }

    pub fn read(pack_path: &Path) -> Result<Self, String> {
        pack::read(pack_path)
    }

    pub fn get(&self, id: &str) -> Option<&Script> {
        self.scripts.iter().find(|s| s.id == id)
    }

    pub fn preset(&self, preset: Preset) -> Result<Selection, String> {
        // The entire preset is one edit. The home screen builds it each frame,
        // so avoid cloning the growing selection for each script.
        let mut selected = Selection::new();
        let mut visiting = BTreeSet::new();
        for id in preset.modules() {
            self.plan(&mut selected, id, &mut visiting)?;
        }
        for id in preset.companions() {
            // A conflict or missing prerequisite skips the whole optional edit.
            if let Ok(next) = self.with_enabled(&selected, id) {
                selected = next;
            }
        }
        Ok(selected)
    }

    /// Build a complete edit before changing the profile. A missing dependency
    /// or conflict must leave the player's original order and settings intact.
    pub fn enable(&self, selected: &mut Selection, id: &str) -> Result<(), String> {
        *selected = self.with_enabled(selected, id)?;
        Ok(())
    }

    pub fn with_enabled(&self, selected: &Selection, id: &str) -> Result<Selection, String> {
        let mut draft = selected.clone();
        self.plan(&mut draft, id, &mut BTreeSet::new())?;
        // A newly added training dependency must use the requested custom
        // rate. Keep a tier the player had selected explicitly.
        if TRAINING_RATES.contains(&id)
            && !selected.iter().any(|(key, _)| key == ARMY_TRAINING)
            && let Some((_, tier)) = draft.iter_mut().find(|(key, _)| key == ARMY_TRAINING)
        {
            *tier = CUSTOM;
        }
        Ok(draft)
    }

    fn plan<'a>(
        &'a self,
        draft: &mut Selection,
        id: &str,
        visiting: &mut BTreeSet<&'a str>,
    ) -> Result<(), String> {
        let script = self
            .get(id)
            .ok_or_else(|| format!("This pack does not include {id}."))?;
        if !visiting.insert(&script.id) {
            return Err(format!("Circular dependency involving {}.", script.title));
        }
        for (active, _) in draft.iter() {
            if script.conflicts.contains(active) {
                let name = self
                    .get(active)
                    .map_or(active.as_str(), |s| s.title.as_str());
                return Err(format!("Disable {name} before enabling {}.", script.title));
            }
        }
        if !draft.iter().any(|(active, _)| active == id) {
            // Repair a missing prerequisite in an imported profile without
            // moving any of the player's already enabled entries.
            let position = draft
                .iter()
                .position(|(active, _)| {
                    self.get(active)
                        .is_some_and(|other| other.requires.contains(&script.id))
                })
                .unwrap_or(draft.len());
            draft.insert(position, (script.id.clone(), script.default));
        }
        for dependency in &script.requires {
            self.plan(draft, dependency, visiting)?;
        }
        visiting.remove(script.id.as_str());
        Ok(())
    }

    pub fn disable(&self, selected: &mut Selection, id: &str) {
        let mut remove = BTreeSet::from([id.to_owned()]);
        loop {
            let count = remove.len();
            for (active, _) in selected.iter() {
                if let Some(script) = self.get(active)
                    && script.requires.iter().any(|s| remove.contains(s))
                {
                    remove.insert(active.clone());
                }
            }
            if count == remove.len() {
                break;
            }
        }
        selected.retain(|(id, _)| !remove.contains(id));
    }

    /// Profiles can outlive a pack update or be edited outside the launcher.
    /// Check them again against the actual installation just before Play.
    pub fn check(&self, selected: &Selection, assets: &[Asset]) -> Vec<String> {
        let mut errors = Vec::new();
        let mut seen = BTreeSet::new();
        let mut missing = Vec::new();
        for (id, value) in selected {
            if !seen.insert(id) {
                errors.push(format!("Remove the duplicate script {id}."));
                continue;
            }
            let Some(script) = self.get(id) else {
                errors.push(format!("This pack does not include {id}."));
                continue;
            };
            if *value == 0 && matches!(script.setting, Setting::Flags { minimum: 1, .. }) {
                errors.push(format!("Select at least one option for {}.", script.title));
            } else if !script.setting.accepts(*value, script.default) {
                errors.push(format!(
                    "{} cannot use {value}. Reset its setting to {}.",
                    script.title, script.default
                ));
            }
            for required in &script.requires {
                if !seen.contains(required) {
                    let name = self
                        .get(required)
                        .map_or(required.as_str(), |s| s.title.as_str());
                    errors.push(format!("Enable {name} before {}.", script.title));
                }
            }
            for conflict in &script.conflicts {
                if seen.contains(conflict) {
                    let name = self
                        .get(conflict)
                        .map_or(conflict.as_str(), |s| s.title.as_str());
                    errors.push(format!("Choose either {name} or {}.", script.title));
                }
            }
            for &asset in &script.assets {
                if !assets.contains(&asset) && !missing.contains(&asset) {
                    errors.push(format!("{} requires {}.", script.title, asset.title()));
                    missing.push(asset);
                }
            }
        }
        errors
    }

    /// Features with a working fallback remain playable. These messages only
    /// explain what the player would gain from another asset or companion.
    pub fn advice(&self, selected: &Selection, assets: &[Asset]) -> Vec<String> {
        let value = |name| selected.iter().find(|(id, _)| id == name).map(|(_, n)| *n);
        let mut tips = Vec::new();
        if value("es_secondary_skills").is_some_and(|n| n > 8)
            && value("secondary_skills_scrolling").is_none()
            && value("wog_hidden_skills").is_none()
        {
            tips.push(
                "Enable Skill pages or Hidden skills to browse more than eight secondary skills."
                    .into(),
            );
        }
        if value("es_remagic").is_some() && !assets.contains(&Asset::EraScripts) {
            tips.push(
                "Add ERA Scripts.pac to see spell names and descriptions that match ReMagic."
                    .into(),
            );
        }
        if let Some(guards) = value("difficulty_guards") {
            if guards & difficulty::GUARD_ABILITIES != 0 && value("es_battle_experience").is_none()
            {
                tips.push("Enable Stack experience to give neutral stacks random abilities in Difficulty Mod guards.".into());
            }
            if guards & difficulty::GUARD_COMMANDERS != 0 && !assets.contains(&Asset::Wog) {
                tips.push(
                    "Add hmm35wog.pac for the neutral Commanders in Difficulty Mod guards.".into(),
                );
            }
        }
        if value("gem_hota").is_some() && !assets.contains(&Asset::GemHota) {
            tips.push("Add gem_hota.pac in Data or Mods/Game Enhancement Mod/Data for hero battle sprites. The Mana Vortex works without it.".into());
        }
        let enhancements = value("gem_settings").unwrap_or(511);
        if value("gem_spell_research").is_some() && enhancements & modules::GEM_RESEARCH == 0 {
            tips.push(
                "Check Spell research in Enhancement settings to replace Mage Guild spells.".into(),
            );
        }
        if value("gem_hints").is_some() && enhancements & modules::GEM_HINTS == 0 {
            tips.push(
                "Select at least one hint in Enhancement settings to see map or artifact details."
                    .into(),
            );
        }
        if value("gem_town").is_some()
            && [
                "gem_settings",
                "gem_spell_research",
                "gem_scripts",
                "advanced_classes",
            ]
            .iter()
            .all(|id| value(id).is_none())
        {
            tips.push("The town menu needs a script that adds commands. Enable Enhancement settings, Spell research, Map, town and battle shortcuts or Advanced Classes.".into());
        }
        if value("gem_darkness").is_some() && !assets.contains(&Asset::Wog) {
            tips.push("Add hmm35wog.pac for the Darkness Dragons that shroud the map.".into());
        }
        if value("ac_santa_guards").is_some() && !assets.contains(&Asset::Wog) {
            tips.push("Add hmm35wog.pac for the Santa Gremlins used by Santa’s guards.".into());
        }
        if value("chronicles").is_some() && !assets.contains(&Asset::Chronicles) {
            tips.push("Add the campaign’s Tarnum portraits to Data. The original portraits remain in use.".into());
        }
        let landmarks = selected.iter().any(|(id, _)| modules::landmark(id));
        if landmarks && !assets.contains(&Asset::Wog) {
            tips.push(
                "New landmarks need matching map sprites. Add hmm35wog.pac for the WoG buildings."
                    .into(),
            );
        }
        if value("wogify").unwrap_or(0) == 0
            && (landmarks || value("wog_chest").is_some() || value("wog_chest_ii").is_some())
        {
            tips.push(
                "Enable WoGify with a positive rate to place these sites or chests on new maps."
                    .into(),
            );
        }
        if let Some(world) = value("wog_world") {
            if world & modules::WORLD_EXPANSION != 0 && !assets.contains(&Asset::Wog) {
                tips.push("Add hmm35wog.pac for the WoG dwellings, banks, creatures and artifacts in World changes.".into());
            }
            if world & modules::WORLD_BUILDINGS != 0 && value("wogify") == Some(0) {
                tips.push("Raise the WoGify replacement rate above zero to place the dwellings and banks selected in World changes.".into());
            }
        }
        if value(ARMY_TRAINING).is_some_and(|tier| tier != CUSTOM)
            && TRAINING_RATES.iter().any(|id| value(id).is_some())
        {
            tips.push(
                "Select Custom in Army training to use your individual experience settings.".into(),
            );
        }
        if value("wog_bank") == Some(1) && value("es_leprechaun_bank").is_some() {
            tips.push("Leprechaun bank handles loans. WoG bank still handles transfers.".into());
        }
        if let Some(rules) = value("wog_map_rules") {
            if rules & map_rules::ELITE_UPGRADE != 0 && !assets.contains(&Asset::Wog) {
                tips.push(
                    "Add hmm35wog.pac for the map rule that upgrades elite troops to level eight."
                        .into(),
                );
            }
            if rules & map_rules::TOWN_BANNERS != 0 {
                if value("wog_artifact_bans").is_some_and(|bans| bans & modules::BAN_BANNERS != 0) {
                    tips.push("Lift the Warlord’s Banner ban in Artifact bans to place banners at town gates.".into());
                }
                if value("es_battle_experience").is_none() {
                    tips.push(
                        "Enable Stack experience to allow Warlord’s Banners at town gates.".into(),
                    );
                }
            }
        }
        if value("wog_spell_bans").is_some_and(|bans| (1..(1 << 11)).contains(&bans)) {
            tips.push("Check at least one source in Spell bans to apply the selected bans.".into());
        }
        if value("wog_quick_combat").is_some()
            && value("wog_message_settings").is_some_and(|muted| muted & modules::MUTE_COMBAT != 0)
        {
            tips.push("Quick Combat prompts start muted. Uncheck Quick Combat in Message settings to choose before each battle.".into());
        }
        if value("es_additional_upgrades").is_some() && value("wog_extended_upgrades").is_some() {
            tips.push("More Hill Fort upgrades and Extended upgrades offer different upgrades for Grand Elves. The later script decides.".into());
        }
        if value("es_elemental_suppression").is_some() {
            if value("wog_eagle_eye_ii").is_some() {
                tips.push("Eagle Eye II grants counterspells for each rank in Elemental Suppression and keeps the skill when every eligible spell is known.".into());
            } else if value("wog_eagle_eye_i").is_some() {
                tips.push("Elemental Suppression shares Eagle Eye’s skill slot. Eagle Eye I can clear that slot once all eligible spells are known.".into());
            }
        }
        if value("wog_resistance_ii").is_some() && value("es_enhanced_resistance").is_some() {
            tips.push("Resistance II sets the Expert chance to resist a spell to 30%. Enhanced Resistance still reduces spell damage.".into());
        }
        if value("wog_neutral_town").is_some() && value("es_non_neutrals").is_some() {
            tips.push("Neutral Conflux and Neutral allegiances both assign factions to Boars and Enchanters. The later script decides their faction.".into());
        }
        tips
    }

    pub fn config(&self, selected: &Selection, assets: &[Asset]) -> Result<String, Vec<String>> {
        let errors = self.check(selected, assets);
        if !errors.is_empty() {
            return Err(errors);
        }
        let mut text = String::new();
        for (id, value) in selected {
            writeln!(text, "{id} {value}").unwrap();
        }
        Ok(text)
    }
}
