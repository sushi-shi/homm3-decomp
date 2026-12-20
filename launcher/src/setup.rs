use crate::{
    catalog::{Asset, Catalog, Selection},
    launch::{self, Discovery, Report},
    profiles::{Settings, Storage},
    theme::*,
};
use eframe::egui::{Align, Button, Layout, RichText, ScrollArea, TextEdit, Ui};
use std::path::{Path, PathBuf};

pub enum Action {
    Apply,
    Scan,
}

/// Read the installation only at startup, on refresh and before Play.
pub struct Setup {
    pub catalog: Catalog,
    pub report: Report,
    found: Discovery,
    game: String,
    assets: String,
    #[cfg(not(windows))]
    wine: String,
}

impl Setup {
    pub fn new(store: &Storage, settings: &mut Settings, found: Discovery) -> Self {
        choose_if_empty(&mut settings.game, &found.games);
        choose_if_empty(&mut settings.assets, &found.assets);
        let mut setup = Self {
            catalog: Catalog::default(),
            report: Report::default(),
            found,
            game: String::new(),
            assets: String::new(),
            #[cfg(not(windows))]
            wine: String::new(),
        };
        setup.refresh(store, settings);
        setup
    }

    fn undo(&mut self, settings: &Settings) {
        self.game = settings.game.display().to_string();
        self.assets = settings.assets.display().to_string();
        #[cfg(not(windows))]
        {
            self.wine = settings.wine.display().to_string();
        }
    }

    pub fn refresh(&mut self, store: &Storage, settings: &Settings) {
        self.undo(settings);
        self.report = launch::inspect(store, settings);
        self.catalog = if self.report.pack.is_file() {
            Catalog::read(&self.report.pack).unwrap_or_else(|reason| {
                self.report.problems.push(reason);
                Catalog::default()
            })
        } else {
            Catalog::default()
        };
    }

    pub fn dirty(&self, settings: &Settings) -> bool {
        #[cfg(not(windows))]
        if self.wine != settings.wine.to_string_lossy() {
            return true;
        }
        self.game != settings.game.to_string_lossy()
            || self.assets != settings.assets.to_string_lossy()
    }

    pub fn apply(&self, settings: &mut Settings) {
        settings.game = self.game.trim().into();
        settings.assets = self.assets.trim().into();
        #[cfg(not(windows))]
        {
            settings.wine = self.wine.trim().into();
        }
    }

    pub fn issues(&self, entries: &Selection) -> Vec<String> {
        let mut issues = self.report.problems.clone();
        if !entries.is_empty()
            && let Some(error) = &self.report.resource_error
        {
            issues.push(error.clone());
        }
        if !self.catalog.scripts.is_empty() {
            issues.extend(self.catalog.check(entries, &self.report.installed));
        }
        issues
    }

    pub fn show(&mut self, ui: &mut Ui, store: &Storage, settings: &Settings) -> Option<Action> {
        let mut action = None;
        ScrollArea::vertical()
            .id_salt("installation")
            .show(ui, |ui| {
                ui.columns(2, |cols| {
                    panel().show(&mut cols[0], |ui| {
                        heading(ui, "Game files");
                        muted(
                            ui,
                            "The two folders can be the same. Keep original files in place.",
                        );
                        ui.add_space(8.0);
                        folder(
                            ui,
                            "ERA BUILD",
                            "H3ERA.EXE, EraLuau.dll and era.pack",
                            &mut self.game,
                            &self.found.games,
                        );
                        ui.add_space(8.0);
                        folder(
                            ui,
                            "HEROES III COMPLETE",
                            "The folder containing Data and the media DLLs",
                            &mut self.assets,
                            &self.found.assets,
                        );
                        #[cfg(not(windows))]
                        {
                            ui.add_space(8.0);
                            caption(ui, "WINE");
                            ui.horizontal(|ui| {
                                ui.add(
                                    TextEdit::singleline(&mut self.wine)
                                        .desired_width(ui.available_width() - 100.0)
                                        .hint_text("wine from PATH"),
                                );
                                if ui.button("Browse").clicked()
                                    && let Some(file) =
                                        rfd::FileDialog::new().set_title("Select Wine").pick_file()
                                {
                                    self.wine = file.display().to_string();
                                }
                            });
                        }
                        ui.add_space(8.0);
                        let edited = self.dirty(settings);
                        ui.horizontal_wrapped(|ui| {
                            if ui.add_enabled(edited, Button::new("Apply paths")).clicked() {
                                action = Some(Action::Apply);
                            }
                            if ui.add_enabled(edited, Button::new("Undo")).clicked() {
                                self.undo(settings);
                            }
                            if ui.add_enabled(!edited, Button::new("Scan again")).clicked() {
                                action = Some(Action::Scan);
                            }
                        });
                    });
                    panel().show(&mut cols[1], |ui| {
                        ui.set_width(ui.available_width());
                        ui.with_layout(Layout::top_down(Align::Min), |ui| {
                            heading(ui, "Installation check");
                            if self.dirty(settings) {
                                ui.colored_label(GOLD, "Apply paths to check the new locations.");
                            } else {
                                self.summary(ui, &settings.current().entries);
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
                            if ui.button("Copy profile path").clicked() {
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

    pub fn summary(&self, ui: &mut Ui, entries: &Selection) {
        let issues = self.issues(entries);
        if issues.is_empty() {
            ui.colored_label(GOOD, "Files ready");
        }
        for issue in issues {
            ui.colored_label(ALERT, issue);
        }
        for advice in self.catalog.advice(entries, &self.report.installed) {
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
        for asset in [Asset::Wog, Asset::EraScripts, Asset::Chronicles] {
            if self.report.installed.contains(&asset) {
                ui.colored_label(GOOD, format!("Found {}", asset.title()));
            } else {
                muted(ui, format!("Missing {}", asset.title()));
            }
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
        ui.add(
            TextEdit::singleline(path)
                .desired_width(ui.available_width() - 100.0)
                .hint_text("Select a folder"),
        );
        if ui.button("Browse").clicked() {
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
