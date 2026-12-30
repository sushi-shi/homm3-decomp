//! The Installation page: which folders and which Wine, and what they lack.
#[cfg(not(windows))]
use crate::storage::WineDisplay;
use crate::{
    launch::{Discovery, Installation, Runtime, State},
    storage::{Settings, Storage},
    theme::*,
};
use eframe::egui::{Align, Color32, Layout, RichText, ScrollArea, Ui};
use std::path::{Path, PathBuf};

pub enum Action {
    Apply(Settings),
    Scan,
}

/// The folders are read at startup, on request and before Play.
pub struct Setup {
    pub installation: Installation,
    found: Discovery,
    form: Form,
}

/// What stands in the fields, applied or not.
#[derive(PartialEq)]
struct Form {
    game: String,
    complete: String,
    hd: String,
    #[cfg(not(windows))]
    wine: String,
    #[cfg(not(windows))]
    wine_display: WineDisplay,
}

impl Form {
    fn of(settings: &Settings) -> Self {
        let text = |path: &Path| path.display().to_string();
        Self {
            game: text(&settings.game),
            complete: text(&settings.complete),
            hd: text(&settings.hd),
            #[cfg(not(windows))]
            wine: text(&settings.wine),
            #[cfg(not(windows))]
            wine_display: settings.wine_display,
        }
    }

    fn apply(&self, settings: &Settings) -> Settings {
        let path = |text: &str| PathBuf::from(text.trim());
        let mut next = settings.clone();
        next.game = path(&self.game);
        next.complete = path(&self.complete);
        next.hd = path(&self.hd);
        #[cfg(not(windows))]
        {
            next.wine = path(&self.wine);
            next.wine_display = self.wine_display;
        }
        next
    }
}

impl Setup {
    /// Fill in the folders the player has not chosen, and check them all.
    pub fn new(store: &Storage, settings: &mut Settings, found: Discovery) -> Self {
        found.choose(settings);
        Self {
            installation: Installation::inspect(store, settings),
            found,
            form: Form::of(settings),
        }
    }

    pub fn refresh(&mut self, store: &Storage, settings: &Settings) {
        self.installation = Installation::inspect(store, settings);
        self.form = Form::of(settings);
    }

    pub fn edited(&self, settings: &Settings) -> bool {
        self.form != Form::of(settings)
    }

    /// +------------------+ +------------------+
    /// | three folders    | | what was found   |
    /// | Wine             | |                  |
    /// | [Apply] [Undo]   | | launcher's files |
    /// +------------------+ +------------------+
    pub fn show(
        &mut self,
        ui: &mut Ui,
        store: &Storage,
        settings: &Settings,
        file: Option<&Path>,
    ) -> Option<Action> {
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
                        heading(ui, "Folders");
                        folder(
                            ui,
                            "GAME BUILD",
                            "HEROES3.EXE built from this branch",
                            &mut self.form.game,
                            &self.found.games,
                        );
                        ui.add_space(6.0);
                        folder(
                            ui,
                            "HEROES III COMPLETE",
                            "The installed game, with Data and Maps",
                            &mut self.form.complete,
                            &self.found.complete,
                        );
                        ui.add_space(6.0);
                        folder(
                            ui,
                            "HD MOD",
                            "The folder that holds _HD3_Data, often the game's own",
                            &mut self.form.hd,
                            &self.found.hd,
                        );
                        #[cfg(not(windows))]
                        self.form.wine(ui);
                    });
                ui.add_space(ui.spacing().item_spacing.y);
                let edited = self.edited(settings);
                ui.horizontal_wrapped(|ui| {
                    if enabled_tool(ui, edited, "Apply changes").clicked() {
                        action = Some(Action::Apply(self.form.apply(settings)));
                    }
                    if enabled_tool(ui, edited, "Undo").clicked() {
                        self.form = Form::of(settings);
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
                            heading(ui, "What was found");
                            if self.edited(settings) {
                                ui.colored_label(GOLD, "Apply the changes to check the folders.");
                            } else {
                                self.summary(ui);
                            }
                            ui.add_space(8.0);
                            let own = [
                                ("SETTINGS FILE", file),
                                ("THE LAUNCHER'S OWN FOLDER", Some(store.root())),
                            ];
                            for (name, path) in own {
                                let Some(path) = path else { continue };
                                let path = path.display().to_string();
                                caption(ui, name);
                                ui.label(RichText::new(&path).monospace().small().color(MUTED));
                                if tool(ui, "Copy the path").clicked() {
                                    ui.ctx().copy_text(path);
                                }
                            }
                        });
                    });
            });
        });
        action
    }

    /// Each folder, and what it means when it is not there.
    pub fn summary(&self, ui: &mut Ui) {
        let installation = &self.installation;
        entry(
            ui,
            "Game build",
            installation.game.state(|game| &game.folder),
            "Build the game first (README.md), or choose the folder with its HEROES3.EXE.",
            ALERT,
        );
        let runtime = installation.game.ready().map(|game| game.runtime);
        if runtime == Some(Runtime::VisualCpp140) {
            muted(
                ui,
                if cfg!(windows) {
                    "This build needs VCRUNTIME140.dll. Install the x86 Visual C++ Redistributable."
                } else {
                    "This build needs VCRUNTIME140.dll. Wine has its own."
                },
            );
        }
        entry(
            ui,
            "Heroes III Complete",
            installation.complete.state(|complete| &complete.folder),
            "Choose your installed game. Its Data, Maps and media DLLs are needed.",
            ALERT,
        );
        if installation.complete.ready().is_some_and(|c| !c.has_maps) {
            ui.colored_label(GOLD, "It has no Maps folder, so there are no scenarios.");
        }
        entry(
            ui,
            "HD mod",
            installation.hd.state(|hd| &hd.folder),
            "Without _HD3_Data the game runs as plain Complete: 800 × 600, no HD windows, and the settings here do not apply.",
            GOLD,
        );
        if installation
            .hd
            .ready()
            .is_some_and(|hd| !hd.has_own_filters())
        {
            muted(
                ui,
                "HD_VGL2.dll is not there. The filters FSR Heroic and Custom show FSR.",
            );
        }
    }
}

fn entry(ui: &mut Ui, name: &str, found: State, missing: &str, color: Color32) {
    match found {
        Ok(Some(folder)) => {
            ui.colored_label(GOOD, format!("{name} found"));
            let path = folder.display().to_string();
            ui.label(RichText::new(path).monospace().small().color(MUTED));
        }
        Ok(None) => {
            ui.colored_label(color, format!("{name} not found"));
            ui.label(missing);
        }
        Err(reason) => {
            ui.colored_label(ALERT, format!("{name} cannot be used"));
            ui.label(reason);
        }
    }
    ui.add_space(4.0);
}

#[cfg(not(windows))]
impl Form {
    fn wine(&mut self, ui: &mut Ui) {
        ui.add_space(6.0);
        caption(ui, "WINE");
        ui.horizontal(|ui| {
            ui.add(
                text_field(&mut self.wine, field_width(ui, "Browse"))
                    .id("wine-runner".into())
                    .hint_text("wine from PATH"),
            );
            if tool(ui, "Browse").clicked()
                && let Some(file) = rfd::FileDialog::new().set_title("Select Wine").pick_file()
            {
                self.wine = file.display().to_string();
            }
        });
        ui.horizontal_wrapped(|ui| {
            for (display, label, tip) in [
                (
                    WineDisplay::Automatic,
                    "Automatic",
                    "HD starts directly. Complete gets a Wine desktop of 800 × 600.",
                ),
                (
                    WineDisplay::System,
                    "Direct",
                    "Start the game directly. A wrapper script gets the program's path.",
                ),
                (
                    WineDisplay::Desktop,
                    "Wine desktop",
                    "A window with a desktop of the game's size inside.",
                ),
            ] {
                ui.radio_value(&mut self.wine_display, display, label)
                    .on_hover_text(tip);
            }
        });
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
    // Nothing to choose when the only one stands in the field already.
    if candidates.iter().any(|found| Path::new(path) != found) {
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
