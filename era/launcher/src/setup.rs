use crate::{
    catalog::{Asset, Catalog},
    launch::{self, Discovery, Report},
    profiles::{BattleView, Profile, Settings, Storage},
    theme::*,
};
use eframe::egui::{Align, Layout, RichText, ScrollArea, Ui};
use std::path::{Path, PathBuf};

pub enum Action {
    Apply,
    Scan,
}

/// Read the installation only at startup, on refresh and before Play.
pub struct Setup {
    pub catalog: Catalog,
    pub report: Report,
    /// The HD mod is there for the active profile.
    hd: bool,
    found: Discovery,
    game: String,
    pack: String,
    assets: String,
    battle_view: BattleView,
}

impl Setup {
    pub fn new(store: &Storage, settings: &mut Settings, found: Discovery) -> Self {
        found.select_game(&mut settings.game);
        choose_if_empty(&mut settings.assets, &found.assets);
        let mut setup = Self {
            catalog: Catalog::default(),
            report: Report::default(),
            hd: false,
            found,
            game: String::new(),
            pack: String::new(),
            assets: String::new(),
            battle_view: settings.battle_view,
        };
        setup.refresh(store, settings);
        setup
    }

    fn undo(&mut self, settings: &Settings) {
        self.game = settings.game.display().to_string();
        self.pack = settings.pack.display().to_string();
        self.assets = settings.assets.display().to_string();
        self.battle_view = settings.battle_view;
    }

    pub fn refresh(&mut self, store: &Storage, settings: &Settings) {
        self.undo(settings);
        self.report = launch::inspect(store, settings);
        self.look_for_hd(store, settings);
        self.catalog = match self.report.pack.as_deref().map(Catalog::read) {
            Some(Ok(catalog)) => catalog,
            Some(Err(reason)) => {
                self.report.problems.push(reason);
                Catalog::default()
            }
            None => Catalog::default(),
        };
    }

    /// Another profile can have an HD mod of its own.
    pub fn look_for_hd(&mut self, store: &Storage, settings: &Settings) {
        self.hd = launch::hd_mod(store, settings);
    }

    pub fn dirty(&self, settings: &Settings) -> bool {
        self.game != settings.game.to_string_lossy()
            || self.pack != settings.pack.to_string_lossy()
            || self.assets != settings.assets.to_string_lossy()
            || self.battle_view != settings.battle_view
    }

    pub fn apply(&self, settings: &mut Settings) {
        settings.game = self.game.trim().into();
        settings.pack = self.pack.trim().into();
        settings.assets = self.assets.trim().into();
        settings.battle_view = self.battle_view;
    }

    pub fn issues(&self, profile: &Profile) -> Vec<String> {
        let mut issues = self.report.problems.clone();
        if profile.is_era()
            && let Some(error) = &self.report.resource_error
        {
            issues.push(error.clone());
        }
        if !self.catalog.scripts.is_empty() {
            issues.extend(self.catalog.check(&profile.entries, &self.report.installed));
        }
        issues
    }

    pub fn show(&mut self, ui: &mut Ui, store: &Storage, settings: &Settings) -> Option<Action> {
        let mut action = None;
        ui.columns(2, |cols| {
            panel().show(&mut cols[0], |ui| {
                ui.spacing_mut().item_spacing.y = 5.0;
                let footer = ui.spacing().interact_size.y + 2.0 * ui.spacing().item_spacing.y;
                ScrollArea::vertical()
                    .max_height(ui.available_height() - footer)
                    .id_salt("folders")
                    .auto_shrink([false, false])
                    .show(ui, |ui| {
                        heading(ui, "Game files");
                        muted(
                            ui,
                            "The two folders can be the same. Keep original files in place.",
                        );
                        ui.add_space(8.0);
                        folder(
                            ui,
                            "ERA BUILD",
                            &format!("The folder containing {} and era.pack", launch::NAME),
                            &mut self.game,
                            &self.found.games,
                        );
                        pack(ui, &mut self.pack);
                        ui.add_space(8.0);
                        folder(
                            ui,
                            "HEROES III COMPLETE",
                            "The installed game, with Data and Maps in it",
                            &mut self.assets,
                            &self.found.assets,
                        );
                        caption(ui, "ERA BATTLES");
                        ui.horizontal_wrapped(|ui| {
                            ui.radio_value(&mut self.battle_view, BattleView::Classic, "Classic");
                            ui.radio_value(
                                &mut self.battle_view,
                                BattleView::Wide,
                                "Wide panels (1280 × 720)",
                            )
                            .on_hover_text(
                                "Make room for turn order and marked spells. Without the HD mod Vanilla stays at 800 × 600.",
                            );
                        });
                        if self.hd {
                            muted(
                                ui,
                                "HD's settings choose the size of the screen. This choice counts only while they switch HD's large screen off (UI.HiRezCore = 0).",
                            );
                        }
                    });
                ui.add_space(ui.spacing().item_spacing.y);
                let edited = self.dirty(settings);
                ui.horizontal_wrapped(|ui| {
                    if enabled_tool(ui, edited, "Apply changes").clicked() {
                        action = Some(Action::Apply);
                    }
                    if enabled_tool(ui, edited, "Undo").clicked() {
                        self.undo(settings);
                    }
                    if enabled_tool(ui, !edited, "Scan again").clicked() {
                        action = Some(Action::Scan);
                    }
                });
            });
            panel().show(&mut cols[1], |ui| {
                ScrollArea::vertical()
                    .id_salt("report")
                    .auto_shrink([false, false])
                    .show(ui, |ui| {
                        ui.with_layout(Layout::top_down(Align::Min), |ui| {
                            heading(ui, "Installation check");
                            if self.dirty(settings) {
                                ui.colored_label(GOLD, "Apply changes to check the installation.");
                            } else {
                                self.summary(ui, settings.current());
                            }
                            ui.add_space(8.0);
                            caption(ui, "SAVES AND LOG");
                            let profile = store.profile_dir(settings.current());
                            ui.label(
                                RichText::new(profile.display().to_string())
                                    .monospace()
                                    .small()
                                    .color(MUTED),
                            );
                            if tool(ui, "Copy profile path").clicked() {
                                ui.ctx().copy_text(profile.display().to_string());
                            }
                            ui.label(
                                RichText::new(format!("Settings in {}", store.root().display()))
                                    .small()
                                    .color(MUTED),
                            );
                        });
                    });
            });
        });
        action
    }

    pub fn advice(&self, profile: &Profile) -> Vec<String> {
        let mut tips = Vec::new();
        // HD brings a larger screen and a turn order of its own.
        if (self.hd || self.battle_view == BattleView::Wide) && profile.is_era() {
            if !self.hd && !self.report.installed.contains(&Asset::BattleQueue) {
                tips.push("Add BattleQueue.pac in Mods/BattleQueue/Data to show turn order in wide battles.".into());
            }
            if !profile.entries.contains("spell_bar") && self.catalog.get("spell_bar").is_some() {
                tips.push("For marked spells in wide battles, enable Spell Bar in Scripts.".into());
            }
        }
        tips
    }

    pub fn summary(&self, ui: &mut Ui, profile: &Profile) {
        let issues = self.issues(profile);
        if issues.is_empty() {
            ui.colored_label(GOOD, "Files ready");
        }
        for issue in issues {
            ui.colored_label(ALERT, issue);
        }
        for advice in self.advice(profile) {
            ui.colored_label(GOLD, advice);
        }
        for warning in &self.report.warnings {
            ui.colored_label(GOLD, warning);
        }
        if !self.catalog.scripts.is_empty() {
            muted(
                ui,
                format!(
                    "{} scripts   ·   API {:08x}",
                    self.catalog.scripts.len(),
                    self.catalog.schema
                ),
            );
        }
        ui.add_space(6.0);
        caption(ui, "OPTIONAL FILES");
        for asset in Asset::ALL {
            if self.report.installed.contains(&asset) {
                ui.colored_label(GOOD, format!("Found {}", asset.title()));
            } else {
                muted(ui, format!("Missing {}", asset.title()));
            }
        }
        if self.hd {
            ui.colored_label(GOOD, "Found HD mod");
        } else {
            muted(ui, "Missing HD mod");
        }
    }
}

fn choose_if_empty(path: &mut PathBuf, candidates: &[PathBuf]) {
    if path.as_os_str().is_empty()
        && let Some(candidate) = candidates.first()
    {
        path.clone_from(candidate);
    }
}

fn folder(ui: &mut Ui, title: &str, hint: &str, path: &mut String, candidates: &[PathBuf]) {
    caption(ui, title);
    muted(ui, hint);
    ui.horizontal(|ui| {
        ui.add(text_field(path, field_width(ui, "Browse")).hint_text("Select a folder"));
        if tool(ui, "Browse").clicked() {
            let mut picker = rfd::FileDialog::new().set_title(title);
            if Path::new(path).is_dir() {
                picker = picker.set_directory(Path::new(path));
            }
            if let Some(chosen) = picker.pick_folder() {
                *path = chosen.display().to_string();
            }
        }
    });
    if !candidates.is_empty() {
        ui.menu_button(format!("Detected folders ({})", candidates.len()), |ui| {
            for location in candidates {
                let name = location.display().to_string();
                if ui.selectable_label(*path == name, &name).clicked() {
                    *path = name;
                    ui.close();
                }
            }
        });
    }
}

fn pack(ui: &mut Ui, path: &mut String) {
    caption(ui, "ANOTHER SCRIPT PACK");
    ui.horizontal(|ui| {
        ui.add(
            text_field(path, field_width(ui, "Browse"))
                .id("script-pack".into())
                .hint_text("The one beside the game"),
        )
        .on_hover_text("Leave this empty unless you have built a pack of your own.");
        if tool(ui, "Browse").clicked()
            && let Some(chosen) = rfd::FileDialog::new()
                .set_title("Select a script pack")
                .add_filter("Script pack", &["pack"])
                .pick_file()
        {
            *path = chosen.display().to_string();
        }
    });
}
