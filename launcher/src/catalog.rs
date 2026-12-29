//! The installed pack supplies script IDs and default values. Only modules
//! present in that pack can enter a profile. New rules compose in any order.
use std::collections::{BTreeMap, BTreeSet};
use std::fmt::Write;
use std::path::Path;
use std::sync::LazyLock;

mod descriptions;
pub mod difficulty;
pub mod map_rules;
mod modules;
pub mod neutral;
mod pack;
mod rules;
#[cfg(test)]
mod tests;
#[cfg(test)]
pub(crate) use tests::source_catalog;

pub type Selection = Vec<(String, i32)>;

pub const ARMY_TRAINING: &str = "wog_ai_experience";
pub const CUSTOM: i32 = 7;
pub const TRAINING_RATES: [&str; 4] = [
    "wog_ai_multiplier",
    "wog_ai_garrison",
    "wog_ai_base",
    "wog_human_multiplier",
];

#[derive(Debug, Copy, Clone, PartialEq, Eq, PartialOrd, Ord, serde::Deserialize)]
pub enum Preset {
    Vanilla,
    WoG,
    Era,
    AdvancedClasses,
    /// ERA 2.306 with its 15 mods and the options that are on when nobody has
    /// saved any.
    Released,
}

impl Preset {
    pub const ALL: [Self; 5] = [
        Self::Vanilla,
        Self::Era,
        Self::WoG,
        Self::AdvancedClasses,
        Self::Released,
    ];

    pub fn title(self) -> &'static str {
        match self {
            Self::Vanilla => "Vanilla",
            Self::WoG => "WoG",
            Self::Era => "ERA",
            Self::AdvancedClasses => "Advanced Classes",
            Self::Released => "As released",
        }
    }

    pub fn description(self) -> &'static str {
        match self {
            Self::Vanilla => "Play Complete with scripts off.",
            Self::WoG => "Lead commanders and send spies. Requires the WoG archive.",
            Self::Era => "Learn extra skills, earn achievements and save with hotkeys.",
            Self::AdvancedClasses => "Train heroes with new classes and combat skills.",
            Self::Released => "Play ERA 2.306 as it starts. Requires the WoG archive.",
        }
    }

    fn modules(self) -> &'static [&'static str] {
        &PRESETS[&self].modules
    }

    /// Companions may be absent from older packs.
    fn companions(self) -> &'static [&'static str] {
        &PRESETS[&self].companions
    }

    fn settings(self) -> &'static BTreeMap<&'static str, i32> {
        &PRESETS[&self].settings
    }
}

// Shared with the replay and pack tests. The release preset follows zsetup01.txt,
// the defaults set by "9000 wog - stdlib.erm" and scripts without options in
// original file order. It asks for map rules with none checked, shows the rules
// afterwards and bans Vial of Dragon Blood and Armageddon's Blade. Only the ERA
// preset uses the extra battle experience of ERA Scripts option 736.
#[derive(serde::Deserialize)]
#[serde(deny_unknown_fields)]
struct Definition<'a> {
    #[serde(borrow)]
    modules: Vec<&'a str>,
    #[serde(borrow, default)]
    companions: Vec<&'a str>,
    #[serde(borrow, default)]
    settings: BTreeMap<&'a str, i32>,
}

static PRESETS: LazyLock<BTreeMap<Preset, Definition<'static>>> = LazyLock::new(|| {
    serde_json::from_str(include_str!("../presets.json")).expect("invalid embedded presets")
});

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
    /// Original script file number. The VM loads higher numbers first.
    pub number: i32,
    pub setting: Setting,
    /// Without these the script cannot run.
    pub requires: Vec<String>,
    /// Without these it runs and changes nothing.
    pub needs: Vec<String>,
    /// These do not run beside this one.
    pub disables: Vec<String>,
    pub assets: Vec<Asset>,
}

impl Script {
    fn prerequisites(&self) -> impl Iterator<Item = &String> {
        self.requires.iter().chain(&self.needs)
    }
}

// Module identifiers follow the same rules in the pack and in era.cfg.
pub(crate) fn module_name(id: &str) -> bool {
    (1..=64).contains(&id.len())
        && id != "contracts"
        && !id.as_bytes()[0].is_ascii_digit()
        && id
            .bytes()
            .all(|c| c.is_ascii_lowercase() || c.is_ascii_digit() || c == b'_')
}

#[derive(Debug, Default, Clone)]
pub struct Catalog {
    pub schema: u32,
    pub scripts: Vec<Script>,
    rules: Option<rules::Library>,
}

impl Catalog {
    // Keep only the scripts of the complete pack in the lists of those that are turned off.
    fn from_scripts(schema: u32, mut scripts: Vec<Script>) -> Self {
        let known: BTreeSet<String> = scripts.iter().map(|s| s.id.clone()).collect();
        for script in &mut scripts {
            let id = script.id.clone();
            let named: BTreeSet<String> = script
                .disables
                .drain(..)
                .filter(|other| known.contains(other) && *other != id)
                .collect();
            script.disables = named.into_iter().collect();
        }
        Self {
            schema,
            scripts,
            rules: None,
        }
    }

    pub fn read(pack_path: &Path) -> Result<Self, String> {
        pack::read(pack_path)
    }

    pub fn get(&self, id: &str) -> Option<&Script> {
        self.scripts.iter().find(|s| s.id == id)
    }

    pub fn is_rules(&self) -> bool {
        self.rules.is_some()
    }

    pub fn presets(&self) -> &'static [Preset] {
        if self.is_rules() {
            &[
                Preset::Vanilla,
                Preset::Era,
                Preset::WoG,
                Preset::AdvancedClasses,
            ]
        } else {
            &Preset::ALL
        }
    }

    pub fn describe(&self, preset: Preset) -> &'static str {
        match (self.is_rules(), preset) {
            (true, Preset::Era) => {
                "Fund towns, train armies and search camps. Uses the Complete roster."
            }
            (true, Preset::WoG) => {
                "Explore caves, train companions and visit the Emerald Tower. Requires WoG."
            }
            (true, Preset::AdvancedClasses) => {
                "Choose careers and promote a Seer or Warden. Requires WoG."
            }
            _ => preset.description(),
        }
    }

    pub fn preset(&self, preset: Preset) -> Result<Selection, String> {
        if let Some(rules) = &self.rules {
            return rules.preset(preset);
        }
        // The entire preset is one edit. The home screen builds it each frame,
        // so avoid cloning the growing selection for each script.
        let mut selected = Selection::new();
        let mut visiting = BTreeSet::new();
        for id in preset.modules() {
            self.plan(&mut selected, id, &mut visiting)?;
        }
        for id in preset.companions() {
            // A missing prerequisite or a script that would not run skips the
            // whole optional edit.
            if let Ok(next) = self.with_enabled(&selected, id)
                && self.silenced(&next).is_empty()
            {
                selected = next;
            }
        }
        for (id, value) in &mut selected {
            if let Some(&setting) = preset.settings().get(id.as_str()) {
                *value = setting;
            }
        }
        Ok(selected)
    }

    /// Build a complete edit before changing the profile. A missing dependency
    /// must leave the player's original order and settings intact.
    pub fn enable(&self, selected: &mut Selection, id: &str) -> Result<(), String> {
        *selected = self.with_enabled(selected, id)?;
        Ok(())
    }

    pub fn with_enabled(&self, selected: &Selection, id: &str) -> Result<Selection, String> {
        let mut draft = selected.clone();
        if let Some(rules) = &self.rules {
            let rule = self.get(id).ok_or_else(|| format!("Unknown rule {id}."))?;
            if !draft.iter().any(|(key, _)| key == id) {
                draft.push((rule.id.clone(), 1));
            }
            if let Some(problem) = rules.conflict(&draft) {
                return Err(problem);
            }
            draft.sort();
            return Ok(draft);
        }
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
        if !draft.iter().any(|(active, _)| active == id) {
            // Repair a missing prerequisite in an imported profile without
            // moving any of the player's already enabled entries.
            let position = draft
                .iter()
                .position(|(active, _)| {
                    self.get(active)
                        .is_some_and(|other| other.prerequisites().any(|s| *s == script.id))
                })
                .unwrap_or(draft.len());
            draft.insert(position, (script.id.clone(), script.default));
        }
        for dependency in script.prerequisites() {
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
                    && script.prerequisites().any(|s| remove.contains(s))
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

    // readProfile in era/vm/runtime.cpp collects exclusions from every entry
    // before loading any module, even when another entry excludes that module.
    pub fn excluded(&self, selected: &Selection) -> BTreeSet<&str> {
        selected
            .iter()
            .filter_map(|(id, _)| self.get(id))
            .flat_map(|script| script.disables.iter().map(String::as_str))
            .collect()
    }

    pub fn load_order(&self, selected: &Selection) -> Vec<&Script> {
        let excluded = self.excluded(selected);
        let mut order: Vec<_> = selected
            .iter()
            .filter(|(id, _)| !excluded.contains(id.as_str()))
            .filter_map(|(id, _)| self.get(id))
            .collect();
        if self.is_rules() {
            order.sort_by(|a, b| a.id.cmp(&b.id));
        } else {
            order.sort_by_key(|script| std::cmp::Reverse(script.number));
        }
        order
    }

    /// Every selected script that turns others off, with those that are selected too.
    fn silenced(&self, selected: &Selection) -> Vec<(&Script, Vec<&Script>)> {
        let chosen: Vec<_> = selected.iter().filter_map(|(id, _)| self.get(id)).collect();
        chosen
            .iter()
            .filter_map(|script| {
                let off: Vec<_> = chosen
                    .iter()
                    .copied()
                    .filter(|other| script.disables.contains(&other.id))
                    .collect();
                (!off.is_empty()).then_some((*script, off))
            })
            .collect()
    }

    /// Profiles can outlive a pack update or be edited outside the launcher.
    /// Check them again against the actual installation just before Play.
    pub fn check(&self, selected: &Selection, assets: &[Asset]) -> Vec<String> {
        let mut errors = Vec::new();
        if let Some(library) = &self.rules {
            errors.extend(library.conflict(selected));
        }
        let mut seen = BTreeSet::new();
        let excluded = self.excluded(selected);
        for (id, value) in selected {
            if !seen.insert(id) {
                errors.push(format!("Remove the duplicate script {id}."));
                continue;
            }
            let Some(script) = self.get(id) else {
                errors.push(format!("This pack does not include {id}."));
                continue;
            };
            if excluded.contains(id.as_str()) {
                continue;
            }
            if *value == 0 && matches!(script.setting, Setting::Flags { minimum: 1, .. }) {
                errors.push(format!("Select at least one option for {}.", script.title));
            } else if !script.setting.accepts(*value, script.default) {
                let hint = match script.setting {
                    Setting::Range { min, max, .. } => {
                        format!("Choose {min} through {max} or reset to {}.", script.default)
                    }
                    _ => format!("Reset its setting to {}.", script.default),
                };
                errors.push(format!("{} cannot use {value}. {hint}", script.title));
            }
        }
        let mut loaded = BTreeSet::new();
        let mut missing = Vec::new();
        for script in self.load_order(selected) {
            for required in &script.requires {
                if !loaded.contains(required.as_str()) {
                    let name = self
                        .get(required)
                        .map_or(required.as_str(), |s| s.title.as_str());
                    errors.push(format!("Enable {name} before {}.", script.title));
                }
            }
            loaded.insert(script.id.as_str());
            for &asset in &script.assets {
                if !assets.contains(&asset) && !missing.contains(&asset) {
                    errors.push(format!("{} requires {}.", script.title, asset.title()));
                    missing.push(asset);
                }
            }
        }
        errors
    }

    /// Optional assets, exclusions and interactions remain playable.
    pub fn advice(&self, selected: &Selection, assets: &[Asset]) -> Vec<String> {
        if self.is_rules() {
            return vec![];
        }
        let excluded = self.excluded(selected);
        let value = |name: &str| {
            if excluded.contains(name) {
                return None;
            }
            selected.iter().find(|(id, _)| id == name).map(|(_, n)| *n)
        };
        let mut tips = Vec::new();
        for (script, off) in self.silenced(selected) {
            let names: Vec<_> = off.iter().map(|other| other.title.as_str()).collect();
            tips.push(format!("{} turns off {}.", script.title, names.join(", ")));
        }
        for script in selected
            .iter()
            .filter(|(id, _)| !excluded.contains(id.as_str()))
            .filter_map(|(id, _)| self.get(id))
        {
            for other in &script.needs {
                if value(other.as_str()).is_none() {
                    let name = self.get(other).map_or(other.as_str(), |s| s.title.as_str());
                    tips.push(format!("{} has no effect without {name}.", script.title));
                }
            }
        }
        let ten = value("ten_skills").is_some();
        let (shown, word) = if ten { (10, "ten") } else { (8, "eight") };
        if value("es_secondary_skills").is_some_and(|n| n > shown)
            && value("secondary_skills_scrolling").is_none()
            && value("wog_hidden_skills").is_none()
        {
            tips.push(format!(
                "Enable Skill pages or Hidden skills to browse more than {word} secondary skills."
            ));
        }
        if ten && !assets.contains(&Asset::TenSkills) {
            tips.push(
                "Add 10SSkills.pac or 10SSkills.zip in Mods/10SSkills/Data for the hero window with ten skills."
                    .into(),
            );
        }
        if value("random_wallpaper").is_some() && !assets.contains(&Asset::Wallpapers) {
            tips.push(
                "Add rwm_png.zip in Mods/Random wallpaper/Data for the pictures of the menus."
                    .into(),
            );
        }
        if let Some(guards) = value("difficulty_guards")
            && guards & difficulty::GUARD_COMMANDERS != 0
            && !assets.contains(&Asset::Wog)
        {
            tips.push(
                "Add hmm35wog.pac for the neutral Commanders in Difficulty Mod guards.".into(),
            );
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
        // Object previews in gem_hints.luau ignore the saved ninth switch.
        if value("gem_hints").is_some() && enhancements & modules::GEM_ARTIFACT_HINTS == 0 {
            tips.push(
                "Map hints still appear. Enable artifact bonuses or combination parts in Enhancement settings for extra artifact details."
                    .into(),
            );
        }
        // Only ac_workshop.luau contributes onTownMenu rows. GEM's Upgrade
        // all and GEM-Settings buttons are independent of this list.
        if value("gem_town").is_some() && value("advanced_classes").is_none() {
            tips.push("The town menu appears with Advanced Classes and a visiting hero. The usual GEM buttons work independently.".into());
        }
        if value("gem_darkness").is_some() && !assets.contains(&Asset::Wog) {
            tips.push("Add hmm35wog.pac for the Darkness Dragons that shroud the map.".into());
        }
        if value("ac_santa_guards").is_some() && !assets.contains(&Asset::Wog) {
            tips.push("Add hmm35wog.pac for the Santa Gremlins used by Santa’s guards.".into());
        }
        if value("chronicles").is_some() && !assets.contains(&Asset::Chronicles) {
            tips.push("Add campaigns_data.pac in Mods/WoG/Data or the campaign’s two Tarnum PCX files in Data. Without them the hero keeps the original portraits.".into());
        }
        let landmarks = selected
            .iter()
            .any(|(id, _)| !excluded.contains(id.as_str()) && modules::landmark(id));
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
                tips.push("Add hmm35wog.pac for the WoG dwellings, banks, Sphinxes, creatures and artifacts in World changes.".into());
            }
            if world & modules::WORLD_BUILDINGS != 0 && value("wogify") == Some(0) {
                tips.push("Raise the WoGify replacement rate above zero to place the dwellings, banks and Sphinxes selected in World changes.".into());
            }
        }
        if value(ARMY_TRAINING).is_some_and(|tier| tier != CUSTOM)
            && TRAINING_RATES.iter().any(|id| value(id).is_some())
        {
            tips.push(
                "Select Custom in Army training to use your individual experience settings.".into(),
            );
        }
        let any = |scripts: &[&str]| scripts.iter().any(|id| value(id).is_some());
        let trainer_blocked =
            value("wog_options").is_some_and(|bits| bits & modules::NO_CHEATS != 0);
        if trainer_blocked && any(&["trainer", "trainer_battlefield", "wog_cheat_menu"]) {
            tips.push("The cheat restriction in WoG options blocks the shortcuts for TrainerX and the cheat menu.".into());
        }

        // Each archive supplies one or more template windows (era_window.cpp).
        // Report it once, even if several active scripts use the same file.
        let classes = value("advanced_classes").is_some();
        let gem_windows = any(&["gem_settings", "gem_hints", "gem_spell_research"])
            || classes && value("gem_town").is_some();
        let era_windows = any(&[
            "es_achievements",
            "es_bounty_hunting",
            "es_nightly_scouting",
            "es_leprechaun_bank",
            "es_third_class",
        ]);
        let difficulty = any(&["difficulty_ai", "difficulty_guards", "difficulty_neutrals"])
            || value("difficulty_henchmen").is_some() && value("enhanced_henchmen").is_some();
        for (asset, needed, panel) in [
            (
                Asset::Trainer,
                !trainer_blocked && value("trainer").is_some(),
                "hero and commander editors",
            ),
            (
                Asset::Battlefields,
                !trainer_blocked && value("trainer_battlefield").is_some(),
                "battlefield selector",
            ),
            (
                Asset::Classes,
                classes,
                "Advanced Classes settings and hero windows",
            ),
            (Asset::Workshops, classes, "war machine workshops"),
            (Asset::GemInterface, gem_windows, "GEM windows"),
            (
                Asset::EraScripts,
                era_windows || value("es_remagic").is_some(),
                "ERA Scripts windows and ReMagic spell descriptions",
            ),
            (Asset::Difficulty, difficulty, "Difficulty Mod options"),
            (
                Asset::MixedNeutrals,
                value("mixed_neutrals").is_some(),
                "mixed army preview",
            ),
        ] {
            if needed && !assets.contains(&asset) {
                let (package, _) = asset.archives();
                tips.push(format!(
                    "Add {} in Mods/{package}/Data for the {panel}.",
                    asset.title()
                ));
            }
        }
        // Each of WoG options 54, 55 and 73 contributes a separate heal.
        // Options 54 and 73 also use the same hero variables for different
        // purposes (era_machines.cpp, tentHeals and levelSlot).
        let levels = value("wog_war_machines_1").is_some();
        let field = value("wog_war_machines_2").is_some();
        let numbers = value("wog_war_machines_3").is_some();
        let heals = usize::from(levels) + usize::from(field) + usize::from(numbers);
        if heals > 1 {
            tips.push(format!("With these Enhanced War Machines options, a First Aid Tent can heal the same stack up to {heals} times in one turn."));
        }
        if levels && numbers {
            tips.push("Enhanced War Machines I and III share counters. Upgrading a Ballista adds another Ballista. Upgrading a tent changes the Ammo Cart count and vice versa.".into());
        }
        if value("wog_bank") == Some(1) && value("es_leprechaun_bank").is_some() {
            tips.push("Leprechaun bank handles loans. WoG bank still handles transfers.".into());
        }
        if let Some(rules) = value("wog_map_rules")
            && !matches!(
                map_rules::Mode::from_setting(rules),
                map_rules::Mode::AnyPair | map_rules::Mode::EmptyPrompt
            )
        {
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
            tips.push("Enhanced Resistance switches Resistance II off.".into());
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
        if self.is_rules() {
            for script in self.load_order(selected) {
                writeln!(text, "{} 1", script.id).unwrap();
            }
            return Ok(text);
        }
        for (id, value) in selected {
            writeln!(text, "{id} {value}").unwrap();
        }
        Ok(text)
    }
}
