use crate::{
    catalog::{
        ARMY_TRAINING, Asset, CUSTOM, Catalog, FlagGroup, Script, Selection, Setting,
        TRAINING_RATES,
        difficulty::{Field, Input},
        map_rules, neutral,
    },
    theme::*,
};
use eframe::egui::{self, ComboBox, RichText, ScrollArea, Ui};
use std::collections::BTreeSet;

#[derive(Default, Eq, PartialEq)]
enum Filter {
    #[default]
    All,
    Group(String),
    Enabled,
}

#[derive(Default)]
pub struct Editor {
    filter: Filter,
    query: String,
    focus: String,
}

pub enum Edit {
    Toggle(String),
    EnableGroup(String),
    DisableGroup(String),
    Setting(usize, i32),
    Swap(usize),
}

pub enum Change {
    Save(Selection),
    Confirm(Review),
}

pub enum Review {
    Enable {
        group: String,
        next: Selection,
        skipped: Vec<String>,
    },
    Disable(Selection),
}

impl Review {
    pub fn show(
        &self,
        ui: &mut Ui,
        catalog: &Catalog,
        current: &Selection,
        assets: &[Asset],
    ) -> Option<Selection> {
        let (next, old, new, confirm) = match self {
            Self::Enable { group, next, .. } => {
                heading(ui, &format!("Enable {group}?"));
                muted(
                    ui,
                    "The list includes required scripts. Existing settings stay in place. Some selections can turn other scripts off.",
                );
                (next, current, next, "Enable listed scripts")
            }
            Self::Disable(next) => {
                heading(ui, "Disable scripts?");
                muted(
                    ui,
                    "Removing a dependency also disables any scripts that need it.",
                );
                (next, next, current, "Disable all listed")
            }
        };
        let changes: Vec<_> = new.iter().filter(|item| !old.contains(item)).collect();
        ScrollArea::vertical().max_height(240.0).show(ui, |ui| {
            if let Self::Enable { skipped, .. } = self
                && !skipped.is_empty()
            {
                caption(ui, "SKIPPED");
                for message in skipped {
                    ui.colored_label(ALERT, message);
                }
            }
            for message in catalog.advice(next, assets) {
                ui.colored_label(GOLD, message);
            }
            caption(ui, &format!("CHANGES    /    {}", changes.len()));
            for (id, _) in &changes {
                ui.label(title_for(catalog, id));
            }
        });
        if confirm_buttons(ui, confirm, !changes.is_empty()) {
            ui.close();
            Some(next.clone())
        } else {
            None
        }
    }
}

/// Edit a copy. Failed validation and declined cascade removals cannot
/// change either the running selection or its on-disk representation.
impl Edit {
    pub fn apply(
        self,
        catalog: &Catalog,
        active: &Selection,
        assets: &[Asset],
    ) -> Result<Change, String> {
        let mut next = active.clone();
        match self {
            Self::Toggle(id) => {
                if active.iter().any(|(key, _)| key == &id) {
                    catalog.disable(&mut next, &id);
                    if next.len() + 1 < active.len() {
                        return Ok(Change::Confirm(Review::Disable(next)));
                    }
                } else {
                    catalog.enable(&mut next, &id)?;
                }
            }
            Self::EnableGroup(group) => {
                let mut skipped = Vec::new();
                for s in catalog.scripts.iter().filter(|s| s.group == group) {
                    let proposed = match catalog.with_enabled(&next, &s.id) {
                        Ok(proposed) => proposed,
                        Err(why) => {
                            skipped.push(format!("{} — {why}", s.title));
                            continue;
                        }
                    };
                    // A missing prerequisite can be inserted before an
                    // existing entry anywhere in an imported profile.
                    let excluded = catalog.excluded(&proposed);
                    let added = proposed
                        .iter()
                        .filter(|(id, _)| !excluded.contains(id.as_str()))
                        .filter(|(id, _)| !next.iter().any(|(existing, _)| existing == id));
                    if let Some(asset) = added
                        .filter_map(|(id, _)| catalog.get(id))
                        .flat_map(|script| &script.assets)
                        .find(|a| !assets.contains(a))
                    {
                        skipped.push(format!("{} requires {}.", s.title, asset.title()));
                    } else {
                        next = proposed;
                    }
                }
                return Ok(Change::Confirm(Review::Enable {
                    group,
                    next,
                    skipped,
                }));
            }
            Self::DisableGroup(group) => {
                for (id, _) in active {
                    if catalog.get(id).is_some_and(|s| s.group == group) {
                        catalog.disable(&mut next, id);
                    }
                }
                return Ok(Change::Confirm(Review::Disable(next)));
            }
            Self::Setting(index, value) => next[index].1 = value,
            Self::Swap(i) => {
                // In a valid ordering only this adjacent pair can invert.
                let first = &active[i].0;
                let second = &active[i + 1].0;
                if let Some(script) = catalog.get(second)
                    && script.requires.contains(first)
                {
                    return Err(format!(
                        "{} must load before {}.",
                        title_for(catalog, first),
                        script.title
                    ));
                }
                next.swap(i, i + 1);
            }
        }
        Ok(Change::Save(next))
    }
}

fn script_row(
    ui: &mut Ui,
    title: String,
    color: egui::Color32,
    group: &str,
    selected: bool,
) -> egui::Response {
    let r = button(
        ui,
        egui::vec2(ui.available_width(), ui.spacing().interact_size.y),
        &title,
    );
    let p = ui.painter_at(r.rect);
    if selected || r.hovered() || r.has_focus() {
        p.rect_filled(
            r.rect,
            2,
            if selected {
                ui.visuals().selection.bg_fill
            } else {
                LIT
            },
        );
    }
    // [  x  ][ name                       group ]
    // The checkbox has a square hit area. Include its right padding
    // in the same gap used by the option checkboxes on the right.
    let spacing = ui.spacing();
    let inset = spacing.icon_spacing - (spacing.interact_size.y - spacing.icon_width) * 0.5;
    let area = r.rect.shrink2(egui::vec2(inset, 0.0));
    let mut job =
        egui::text::LayoutJob::simple_singleline(title, egui::FontId::proportional(15.0), color);
    job.wrap.max_width = area.width();
    job.wrap.max_rows = 1;
    let name = p.layout_job(job);
    let name_width = name.size().x;
    p.galley(
        area.left_center() - egui::vec2(0.0, name.size().y * 0.5),
        name,
        color,
    );
    let family = p.layout_no_wrap(group.into(), egui::FontId::proportional(13.0), MUTED);
    if area.right() - family.size().x > area.left() + name_width + spacing.icon_spacing {
        p.galley(
            area.right_center() - egui::vec2(family.size().x, family.size().y * 0.5),
            family,
            MUTED,
        );
    }
    r
}

fn title_for<'a>(catalog: &'a Catalog, id: &'a str) -> &'a str {
    catalog.get(id).map_or(id, |s| s.title.as_str())
}

impl Editor {
    pub fn show(
        &mut self,
        ui: &mut Ui,
        catalog: &Catalog,
        active: &Selection,
        assets: &[Asset],
    ) -> Option<Edit> {
        let mut change = None;
        let groups: BTreeSet<_> = catalog.scripts.iter().map(|s| s.group.as_str()).collect();
        let mut reset_scroll = false;
        // [ search             ][clear]  [ group            ][enabled]
        // [        script list        ]  [         settings          ]
        ui.columns(2, |cols| {
            cols[0].horizontal(|ui| {
                let input = ui.add(
                    text_field(&mut self.query, field_width(ui, "Clear"))
                        .hint_text("Search scripts and settings   (Ctrl+F)"),
                );
                if ui.input_mut(|i| i.consume_key(egui::Modifiers::COMMAND, egui::Key::F)) {
                    input.request_focus();
                }
                reset_scroll = input.changed();
                if enabled_tool(ui, !self.query.is_empty(), "Clear").clicked() {
                    self.query.clear();
                    reset_scroll = true;
                }
            });
            cols[1].horizontal(|ui| {
                let enabled = format!("Enabled ({})", active.len());
                let label = ui.painter().layout_no_wrap(
                    enabled.clone(),
                    egui::TextStyle::Button.resolve(ui.style()),
                    TEXT,
                );
                let width = ui.available_width()
                    - ui.spacing().item_spacing.x
                    - 2.0 * ui.spacing().button_padding.x
                    - label.size().x;
                let group = match &self.filter {
                    Filter::Group(name) => name.as_str(),
                    _ => "All groups",
                };
                ComboBox::from_id_salt("family")
                    .width(width)
                    .truncate()
                    .height(400.0)
                    .selected_text(group)
                    .show_ui(ui, |ui| {
                        dropdown_rows(ui);
                        reset_scroll |= ui
                            .selectable_value(&mut self.filter, Filter::All, "All groups")
                            .changed();
                        for name in groups {
                            reset_scroll |= ui
                                .selectable_value(
                                    &mut self.filter,
                                    Filter::Group(name.to_owned()),
                                    name,
                                )
                                .changed();
                        }
                    });
                if ui
                    .selectable_label(self.filter == Filter::Enabled, enabled)
                    .on_hover_text("Show selected scripts")
                    .clicked()
                {
                    self.filter = if self.filter == Filter::Enabled {
                        Filter::All
                    } else {
                        Filter::Enabled
                    };
                    reset_scroll = true;
                }
            });
        });
        ui.add_space(6.0);
        let rows = self.visible(catalog, active);
        let excluded = catalog.excluded(active);
        if !rows.contains(&self.focus.as_str()) {
            self.focus = rows.first().copied().unwrap_or_default().into();
        }
        ui.columns(2, |columns| {
            panel().show(&mut columns[0], |ui| {
                ui.set_min_size(ui.available_size());
                if rows.is_empty() {
                    if self.filter == Filter::Enabled && active.is_empty() {
                        muted(
                            ui,
                            "No scripts enabled. Select All groups to browse the pack.",
                        );
                    } else if catalog.scripts.is_empty() {
                        muted(
                            ui,
                            "Select the folder containing era.pack under Installation.",
                        );
                    } else {
                        muted(ui, "No results. Try another group or search term.");
                    }
                    return;
                }
                if let Filter::Group(group) = &self.filter
                    && self.query.trim().is_empty()
                {
                    let enabled = rows
                        .iter()
                        .filter(|id| active.iter().any(|(key, _)| key == **id))
                        .count();
                    ui.horizontal_wrapped(|ui| {
                        caption(ui, &format!("{enabled} / {}", rows.len()));
                        if enabled_tool(ui, enabled < rows.len(), "Enable group").clicked() {
                            change = Some(Edit::EnableGroup(group.clone()));
                        }
                        if enabled_tool(ui, enabled > 0, "Disable group").clicked() {
                            change = Some(Edit::DisableGroup(group.clone()));
                        }
                    });
                } else {
                    let label = if self.filter == Filter::Enabled && catalog.is_rules() {
                        "ENABLED RULES"
                    } else if self.filter == Filter::Enabled {
                        "PROFILE ORDER"
                    } else {
                        "SCRIPT LIBRARY"
                    };
                    caption(ui, &format!("{label}    /    {}", rows.len()));
                }
                let mut scroll = ScrollArea::vertical()
                    .auto_shrink([false, false])
                    .id_salt("library");
                if reset_scroll {
                    scroll = scroll.vertical_scroll_offset(0.0);
                }
                ui.spacing_mut().item_spacing = egui::vec2(0.0, 3.0);
                scroll.show_rows(ui, ui.spacing().interact_size.y, rows.len(), |ui, range| {
                    for i in range {
                        let id = rows[i];
                        let title = title_for(catalog, id);
                        let mut on = active.iter().any(|(key, _)| key == id);
                        let text = if self.filter == Filter::Enabled && self.query.is_empty() {
                            format!("{:02}   {title}", i + 1)
                        } else {
                            title.into()
                        };
                        let color = if catalog.get(id).is_none() {
                            ALERT
                        } else if on && excluded.contains(id) {
                            MUTED
                        } else if on {
                            GOLD
                        } else {
                            TEXT
                        };
                        ui.horizontal(|ui| {
                            if ui
                                .add(egui::Checkbox::without_text(&mut on))
                                .on_hover_text(format!("Toggle {title}"))
                                .changed()
                            {
                                change = Some(Edit::Toggle(id.into()));
                                self.focus = id.into();
                            }
                            let group = catalog.get(id).map_or("Missing", |s| s.group.as_str());
                            let response = script_row(ui, text, color, group, self.focus == id);
                            if response.on_hover_text(format!("{title}\n{id}")).clicked() {
                                self.focus = id.into();
                            }
                        });
                    }
                });
            });
            panel().show(&mut columns[1], |ui| {
                ui.set_min_size(ui.available_size());
                if self.focus.is_empty() {
                    heading(ui, "Script details");
                    muted(ui, "Select a script on the left to inspect its settings.");
                    return;
                }
                ScrollArea::vertical()
                    .auto_shrink([false, false])
                    .id_salt(("details", &self.focus))
                    .show(ui, |ui| {
                        ui.with_layout(egui::Layout::top_down(egui::Align::Min), |ui| {
                            if let Some(edit) = details(ui, &self.focus, catalog, active, assets) {
                                change = Some(edit);
                            }
                            // Leave room for the bottom button's outline after a checkbox reflows.
                            ui.add_space(ui.spacing().item_spacing.y);
                        });
                    });
            });
        });
        change
    }

    fn visible<'a>(&self, catalog: &'a Catalog, active: &'a Selection) -> Vec<&'a str> {
        let mut ids = match &self.filter {
            Filter::Enabled => active.iter().map(|(id, _)| id.as_str()).collect(),
            filter => {
                let mut available: Vec<_> = catalog
                    .scripts
                    .iter()
                    .filter(|s| !matches!(filter, Filter::Group(name) if &s.group!=name))
                    .collect();
                available.sort_by_key(|s| &s.title);
                available.iter().map(|s| s.id.as_str()).collect::<Vec<_>>()
            }
        };
        let term = self.query.trim().to_lowercase();
        if !term.is_empty() {
            ids.retain(|id| {
                id.contains(&term)
                    || term.strip_suffix(".luau") == Some(*id)
                    || catalog.get(id).is_some_and(|s| {
                        [&s.title, &s.group, &s.description]
                            .iter()
                            .any(|v| v.to_lowercase().contains(&term))
                            || s.sources
                                .iter()
                                .any(|path| path.to_lowercase().contains(&term))
                            || setting_mentions(s.setting, &term)
                    })
            });
        }
        ids
    }
}

fn setting_mentions(setting: Setting, term: &str) -> bool {
    let matches = |label: &str| label.to_lowercase().contains(term);
    let matches_flags = |groups: &[FlagGroup]| {
        groups
            .iter()
            .any(|group| matches(group.label) || group.values.iter().any(|(_, text)| matches(text)))
    };
    match setting {
        Setting::Toggle => false,
        Setting::Range { label, .. } => matches(label),
        Setting::Choice { label, values } => {
            matches(label) || values.iter().any(|(_, text)| matches(text))
        }
        Setting::Flags { groups, .. } => matches_flags(groups),
        Setting::Difficulty { fields, groups } => {
            matches_flags(groups)
                || fields.iter().any(|field| {
                    matches(field.label)
                        || match field.input {
                            Input::Choices(names) => names.iter().copied().any(matches),
                            _ => false,
                        }
                })
        }
        Setting::NeutralDifficulty => {
            neutral::LEVELS.iter().copied().any(matches)
                || neutral::OPTIONS.iter().any(|(_, text)| matches(text))
                || neutral::PRESETS.iter().any(|preset| matches(preset.label))
        }
        Setting::MapRules => {
            matches(map_rules::ANNOUNCE_LABEL)
                || map_rules::Mode::OPTIONS
                    .iter()
                    .any(|(_, text)| matches(text))
                || map_rules::RULES.iter().copied().any(matches)
        }
    }
}

fn details(
    ui: &mut Ui,
    id: &str,
    catalog: &Catalog,
    active: &Selection,
    assets: &[Asset],
) -> Option<Edit> {
    let Some(s) = catalog.get(id) else {
        heading(ui, id);
        ui.colored_label(ALERT,"The selected pack has no script with this ID. Remove the entry or choose another folder.");
        return tool(ui, "Remove from profile")
            .clicked()
            .then(|| Edit::Toggle(id.into()));
    };
    let mut edit = None;
    let position = active.iter().position(|(key, _)| key == id);
    caption(ui, &s.group.to_uppercase());
    heading(ui, &s.title);
    ui.label(RichText::new(id).monospace().small().color(MUTED))
        .on_hover_ui(|ui| {
            if catalog.is_rules() {
                ui.label("Use this feature name in era.cfg.");
            } else {
                ui.monospace(format!("{id}.luau"));
            }
            for source in s.sources.iter().take(4) {
                ui.small(*source);
            }
            if s.sources.len() > 4 {
                ui.small(format!("{} more ERM sources", s.sources.len() - 4));
            }
        });
    ui.add_space(2.0);
    ui.label(&s.description);
    let excluded = catalog.excluded(active);
    if excluded.contains(id) {
        for script in active.iter().filter_map(|(key, _)| catalog.get(key)) {
            if script.disables.contains(&s.id) {
                ui.colored_label(GOLD, format!("{} turns this script off.", script.title));
            }
        }
    }
    if s.number != 0 {
        muted(
            ui,
            format!("Script number {}. Higher numbers load first.", s.number),
        );
    }
    ui.add_space(6.0);
    ui.separator();
    ui.horizontal_wrapped(|ui| {
        let toggle = if position.is_some() {
            "Disable"
        } else {
            "Enable"
        };
        if tool(ui, toggle).clicked() {
            edit = Some(Edit::Toggle(id.into()));
        }
        if let Some(index) = position
            && !catalog.is_rules()
        {
            muted(ui, format!("Profile   {} / {}", index + 1, active.len()));
            if enabled_tool(ui, index > 0, "Earlier").clicked() {
                edit = Some(Edit::Swap(index - 1));
            }
            if enabled_tool(ui, index + 1 < active.len(), "Later").clicked() {
                edit = Some(Edit::Swap(index));
            }
        }
    });
    let current = position.map_or(s.default, |index| active[index].1);
    if s.setting != Setting::Toggle || current != s.default {
        ui.add_space(5.0);
        ui.add_enabled_ui(position.is_some(), |ui| {
            if let Some(value) = setting(ui, s, current)
                && let Some(index) = position
            {
                edit = Some(Edit::Setting(index, value));
            }
        });
    }
    if position.is_some()
        && !excluded.contains(id)
        && let Some(change) = related_settings(ui, id, current, catalog, active)
    {
        edit = Some(change);
    }
    for (heading, keys) in [
        ("REQUIRES", &s.requires),
        ("NEEDS", &s.needs),
        ("TURNS OFF", &s.disables),
    ] {
        if keys.is_empty() {
            continue;
        }
        ui.add_space(6.0);
        caption(ui, heading);
        for key in keys {
            let title = title_for(catalog, key);
            let enabled = active.iter().any(|(k, _)| k == key);
            if enabled && excluded.contains(key.as_str()) {
                ui.colored_label(GOLD, format!("{title} will not run"));
            } else if enabled && s.disables.contains(key) {
                ui.colored_label(GOLD, format!("Enabling this will turn off {title}"));
            } else if enabled {
                ui.colored_label(GOOD, format!("{title} is enabled"));
            } else {
                muted(ui, title);
            }
        }
        if matches!(heading, "REQUIRES" | "NEEDS") {
            muted(ui, "Dependencies are enabled automatically.");
        }
    }
    if excluded.contains(id) {
        return edit;
    }
    for asset in &s.assets {
        if assets.contains(asset) {
            ui.colored_label(GOOD, format!("Found {}", asset.title()));
        } else {
            ui.colored_label(
                ALERT,
                format!("Requires {}. Check Installation.", asset.title()),
            );
        }
    }
    edit
}

fn flag(ui: &mut Ui, value: &mut i32, mask: i32, text: &str, minimum: u32) {
    let mut checked = *value & mask == mask;
    let last = checked && value.count_ones() <= minimum;
    let toggle = ui.add_enabled(!last, egui::Checkbox::new(&mut checked, text));
    if last {
        toggle.on_disabled_hover_text("Select another option before clearing this one.");
    } else if toggle.changed() {
        *value ^= mask;
    }
}

fn flag_heading(ui: &mut Ui, value: &mut i32, mask: i32, label: &str, minimum: u32) {
    let total = mask.count_ones();
    if total <= 5 {
        ui.label(label);
        return;
    }
    let count = (*value & mask).count_ones();
    ui.horizontal_wrapped(|ui| {
        caption(ui, &format!("{}   {count} / {total}", label.to_uppercase()));
        if enabled_tool(ui, count < total, "Select all").clicked() {
            *value |= mask;
        }
        if minimum == 0 && enabled_tool(ui, count > 0, "Clear list").clicked() {
            *value &= !mask;
        }
    });
}

fn map_rules_setting(ui: &mut Ui, value: &mut i32) {
    use map_rules::Mode;

    let original = Mode::from_setting(*value);
    let mut mode = original;
    ui.horizontal_wrapped(|ui| {
        for (choice, label) in Mode::OPTIONS {
            ui.radio_value(&mut mode, choice, label);
        }
    });
    if mode != original {
        *value = mode.apply(*value);
    }
    let count = (*value & map_rules::ALL).count_ones();
    muted(
        ui,
        match mode {
            Mode::Fixed => "Use the checked rules on each new map.",
            Mode::Prompt => "Review the checked rules in the game before starting a map.",
            Mode::EmptyPrompt => "Choose rules in the game before starting a map.",
            Mode::AnyPair => "Draw two from all eligible rules on each new map.",
            Mode::RandomPair if count == 0 => {
                "No rules selected. Check rules below or choose Any random pair."
            }
            Mode::RandomPair if count == 1 => {
                "Only one rule is in the draw. Check more rules for a random pair."
            }
            Mode::RandomPair => "Draw two from the checked rules that are eligible on this map.",
        },
    );
    flag(ui, value, map_rules::ANNOUNCE, map_rules::ANNOUNCE_LABEL, 0);
    ui.separator();
    flag_heading(ui, value, map_rules::ALL, "Rules", 0);
    for (bit, title) in map_rules::RULES.iter().enumerate() {
        flag(ui, value, 1 << bit, title, 0);
    }
}

fn linked_setting(ui: &mut Ui, catalog: &Catalog, active: &Selection, key: &str) -> Option<Edit> {
    let script = catalog.get(key)?;
    let position = active.iter().position(|(id, _)| id == key);
    let mut enabled = position.is_some();
    ui.push_id(key, |ui| {
        if ui
            .checkbox(&mut enabled, &script.title)
            .on_hover_text(&script.description)
            .changed()
        {
            return Some(Edit::Toggle(key.to_owned()));
        }
        let index = position?;
        setting(ui, script, active[index].1).map(|value| Edit::Setting(index, value))
    })
    .inner
}

fn related_settings(
    ui: &mut Ui,
    id: &str,
    current: i32,
    catalog: &Catalog,
    active: &Selection,
) -> Option<Edit> {
    if id == "trainer" {
        ui.separator();
        caption(ui, "TRAINERX OPTIONS");
        muted(
            ui,
            "To edit companions, enable Commanders or a Henchmen script. Only commander editing needs the WoG archive.",
        );
        let hints = catalog.get("trainer_tile_hint").and_then(|script| {
            let index = active.iter().position(|(key, _)| key == &script.id)?;
            setting(ui, script, active[index].1).map(|value| Edit::Setting(index, value))
        });
        let battlefield = linked_setting(ui, catalog, active, "trainer_battlefield");
        return hints.or(battlefield);
    }
    if id == "gem_settings" {
        let companions = [
            "gem_scripts",
            "gem_spell_research",
            "gem_orders",
            "gem_hints",
        ];
        if companions.iter().any(|id| catalog.get(id).is_some()) {
            ui.separator();
            caption(ui, "ENHANCEMENT SCRIPTS");
            muted(
                ui,
                "Enable the scripts that use these options. Without Enhancement settings, they use the default switches.",
            );
            for key in companions {
                if let Some(change) = linked_setting(ui, catalog, active, key) {
                    return Some(change);
                }
            }
        }
    }
    if id == "wog_world" && catalog.get("wogify").is_some() {
        ui.separator();
        caption(ui, "BUILDING PLACEMENT");
        muted(
            ui,
            "WoGify also controls landmarks and chests. With it off, World changes uses the usual 100% rate.",
        );
        return linked_setting(ui, catalog, active, "wogify");
    }
    if id == ARMY_TRAINING && current == CUSTOM {
        ui.separator();
        caption(ui, "CUSTOM TRAINING");
        muted(
            ui,
            "Enable only the values you want to adjust. The defaults are 100% for armies, 10% for garrisons and 50 base experience.",
        );
        for key in TRAINING_RATES {
            if let Some(change) = linked_setting(ui, catalog, active, key) {
                return Some(change);
            }
        }
    }
    if TRAINING_RATES.contains(&id)
        && let Some(index) = active
            .iter()
            .position(|(key, tier)| key == ARMY_TRAINING && *tier != CUSTOM)
    {
        muted(ui, "Your selected training level overrides this value.");
        if tool(ui, "Use Custom training").clicked() {
            return Some(Edit::Setting(index, CUSTOM));
        }
    }
    None
}

fn neutral_difficulty(ui: &mut Ui, value: &mut i32) {
    let mut level = neutral::level(*value);
    ui.label("Neutral strength");
    ui.horizontal_wrapped(|ui| {
        for (index, label) in neutral::LEVELS.iter().enumerate() {
            ui.radio_value(&mut level, index as i32, *label);
        }
    });
    if level != neutral::level(*value) {
        *value = neutral::with_level(*value, level);
    }
    let mut bonus = neutral::bonus(*value);
    ui.label("Starting Attack and Defense bonus");
    if ui
        .add(
            egui::Slider::new(&mut bonus, 0..=neutral::MAX_BONUS)
                .clamping(egui::SliderClamping::Edits),
        )
        .changed()
    {
        *value = neutral::with_bonus(*value, bonus);
    }
    muted(ui, "Each point also adds 5% health to neutral guards.");
    for preset in neutral::PRESETS {
        let mut choice = preset.read(*value);
        ui.label(preset.label);
        if ui
            .add(
                egui::Slider::new(&mut choice, 0..=preset.levels.len() as i32)
                    .custom_formatter(|n, _| match n as usize {
                        0 => "As the strength above".to_owned(),
                        n => preset.levels.get(n - 1).copied().unwrap_or("").to_owned(),
                    })
                    .clamping(egui::SliderClamping::Edits),
            )
            .changed()
        {
            *value = preset.write(*value, choice);
        }
    }
    for (mask, label) in neutral::OPTIONS {
        flag(ui, value, mask, label, 0);
    }
}

fn difficulty_field(ui: &mut Ui, value: &mut i32, field: Field) {
    ui.label(field.label);
    let original = field.read(*value);
    let mut choice = original;
    match field.input {
        Input::Choices(labels) => {
            ui.horizontal_wrapped(|ui| {
                for (index, label) in labels.iter().enumerate() {
                    ui.radio_value(&mut choice, index as i32, *label);
                }
            });
        }
        Input::Count(max) => {
            ui.add(egui::Slider::new(&mut choice, 0..=max).clamping(egui::SliderClamping::Edits));
        }
        Input::BattleExperience => {
            let mut percent = choice * 10;
            if ui
                .add(
                    egui::Slider::new(&mut percent, 10..=200)
                        .step_by(10.0)
                        .suffix("%")
                        .clamping(egui::SliderClamping::Edits),
                )
                .changed()
            {
                choice = percent / 10;
            }
        }
    }
    if choice != original {
        *value = field.write(*value, choice);
    }
}

fn flag_groups(ui: &mut Ui, value: &mut i32, minimum: u32, groups: &[FlagGroup]) {
    for group in groups {
        flag_heading(ui, value, group.mask(), group.label, minimum);
        for &(mask, text) in group.values {
            flag(ui, value, mask, text, minimum);
        }
    }
}

fn setting(ui: &mut Ui, script: &Script, current: i32) -> Option<i32> {
    let mut value = current;
    match script.setting {
        Setting::Toggle if current == script.default => return None,
        Setting::Toggle => {
            ui.colored_label(ALERT, "Unknown value. Restore the default to play.");
        }
        Setting::MapRules => map_rules_setting(ui, &mut value),
        Setting::NeutralDifficulty => neutral_difficulty(ui, &mut value),
        Setting::Range { label, min, max } => {
            ui.label(label);
            if max.saturating_sub(min) <= 1000 {
                ui.add(
                    egui::Slider::new(&mut value, min..=max).clamping(egui::SliderClamping::Edits),
                );
            } else {
                ui.add(
                    egui::DragValue::new(&mut value)
                        .range(min..=max)
                        .clamp_existing_to_range(false),
                );
            }
        }
        Setting::Choice { label, values } => {
            ui.label(label);
            ui.horizontal_wrapped(|ui| {
                for &(n, text) in values {
                    ui.radio_value(&mut value, n, text);
                }
            });
        }
        Setting::Flags { minimum, groups } => flag_groups(ui, &mut value, minimum, groups),
        Setting::Difficulty { fields, groups } => {
            for field in fields {
                difficulty_field(ui, &mut value, *field);
            }
            flag_groups(ui, &mut value, 0, groups);
        }
    }
    if enabled_tool(ui, current != script.default, "Reset to default").clicked() {
        value = script.default;
    }
    (value != current).then_some(value)
}
