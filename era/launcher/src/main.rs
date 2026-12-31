#![cfg_attr(all(windows, not(debug_assertions)), windows_subsystem = "windows")]

mod art;
mod catalog;
mod chrome;
mod editor;
mod home;
mod launch;
mod places;
mod play;
mod profiles;
mod setup;
mod skin;
mod theme;

use catalog::Selection;
use chrome::{Action, Page};
use eframe::egui::{self, CentralPanel, Context, Frame, Margin, Modal, Ui};
use profiles::{Settings, Storage};
use std::path::{Path, PathBuf};
use std::process::{Child, ExitStatus};
use std::time::Duration;

fn main() -> eframe::Result {
    let options = eframe::NativeOptions {
        renderer: eframe::Renderer::Wgpu,
        viewport: egui::ViewportBuilder::default()
            .with_title("ERA Launcher")
            .with_decorations(false)
            .with_icon(art::icon())
            .with_inner_size([1024.0, 640.0])
            .with_min_inner_size([830.0, 560.0]),
        ..Default::default()
    };
    let result = eframe::run_native(
        "era-launcher",
        options,
        Box::new(|cc| {
            let app = Launcher::open();
            theme::set_up(&cc.egui_ctx, app.as_ref().ok().map(|app| &app.store));
            Ok(Box::new(Desktop(app)))
        }),
    );
    // The Windows release has no console for startup errors.
    #[cfg(windows)]
    if let Err(error) = &result {
        rfd::MessageDialog::new()
            .set_level(rfd::MessageLevel::Error)
            .set_title("ERA Launcher could not open")
            .set_description(format!(
                "Check your display and graphics drivers, then try again.\n\n{error}"
            ))
            .show();
    }
    result
}

// Keep damaged settings intact. Retry releases and reopens the storage
// lock so another instance can finish or the file can be repaired.
struct Desktop(Result<Launcher, String>);

impl eframe::App for Desktop {
    fn update(&mut self, ctx: &Context, _frame: &mut eframe::Frame) {
        match &mut self.0 {
            Ok(app) => {
                let opening = app.dialog.is_none();
                if let Err(message) = app.show(ctx) {
                    app.dialog = Some(Dialog::Error(message));
                }
                app.modal(ctx, opening);
            }
            Err(problem) => {
                chrome::title_bar(ctx, None);
                let retry = CentralPanel::default().show(ctx, |ui| {
                    theme::menu_background(ui);
                    theme::heading(ui, "Profiles unavailable");
                    ui.colored_label(theme::ALERT, problem.as_str());
                    theme::tool(ui, "Retry").clicked()
                });
                if retry.inner {
                    self.0 = Launcher::open();
                    if let Ok(app) = &self.0 {
                        theme::set_up(ctx, Some(&app.store));
                    }
                }
            }
        }
    }
}

enum Dialog {
    Name {
        operation: Name,
        text: String,
        validation: String,
    },
    Review(editor::Review),
    Notice(String),
    Error(String),
}

/// What the player reads after the launcher has taken scripts over from the game.
fn changed_in_game(names: &[String]) -> Option<String> {
    (!names.is_empty()).then(|| {
        format!(
            "Scripts were changed in the game. The launcher now uses them in {}.",
            names.join(", ")
        )
    })
}

enum Name {
    Copy,
    Rename,
}

struct Running {
    child: Child,
    profile: String,
    folder: PathBuf,
}

/// What the player reads after a game that did not end well.
fn failure(status: ExitStatus, folder: &Path) -> Option<String> {
    match status.code() {
        Some(0) => None,
        Some(1) => Some(format!(
            "The game could not start. Another one may have this profile open, or {} cannot be written to.",
            folder.display()
        )),
        Some(2) => Some(format!(
            "The scripts did not start. The end of {} says why.",
            folder.join("era.log").display()
        )),
        // The system's own answer, before the game runs.
        Some(127) if cfg!(target_os = "linux") => Some(
            "A library that the game needs is missing. Start the game in a terminal to read which."
                .into(),
        ),
        _ => Some(format!(
            "The game stopped with {status}. The newest folder in {} has its log and a crash report.",
            folder.join("sessions").display()
        )),
    }
}

struct Launcher {
    store: Storage,
    settings: Settings,
    setup: setup::Setup,
    editor: editor::Editor,
    page: Page,
    topic: play::Topic,
    dialog: Option<Dialog>,
    game: Option<Running>,
}

impl Launcher {
    fn open() -> Result<Self, String> {
        Self::load(Storage::open()?, launch::discover())
    }

    fn load(store: Storage, discovery: launch::Discovery) -> Result<Self, String> {
        let mut settings = store.load()?;
        let setup = setup::Setup::new(&store, &mut settings, discovery);
        store.save(&settings)?;
        let dialog = match store.adopt_changes(&mut settings) {
            Ok(names) => changed_in_game(&names).map(Dialog::Notice),
            Err(reason) => Some(Dialog::Error(reason)),
        };
        Ok(Self {
            store,
            settings,
            setup,
            editor: editor::Editor::default(),
            page: Page::Game,
            topic: play::Topic::default(),
            dialog,
            game: None,
        })
    }

    fn commit(&mut self, next: Settings) -> Result<(), String> {
        if next != self.settings {
            self.store.save(&next)?;
            self.settings = next;
            self.setup.look_for_hd(&self.store, &self.settings);
        }
        Ok(())
    }

    fn take_changes(&mut self) -> Result<Option<String>, String> {
        let names = self.store.adopt_changes(&mut self.settings)?;
        Ok(changed_in_game(&names))
    }

    // A game can outlive the launcher. Recheck a profile when opening its
    // scripts even when a missing file prevents the player from pressing Play.
    fn review_current(&mut self) -> Result<bool, String> {
        let names = self.store.adopt_current(&mut self.settings)?;
        if let Some(message) = changed_in_game(&names) {
            self.dialog = Some(Dialog::Notice(message));
            return Ok(true);
        }
        Ok(false)
    }

    fn replace_entries(&mut self, entries: Selection) -> Result<(), String> {
        self.store.require_editable(self.settings.current())?;
        let mut next = self.settings.clone();
        next.current_mut().entries = entries;
        self.commit(next)
    }

    fn command(&mut self, action: Action) -> Result<(), String> {
        if matches!(action, Action::Copy) && self.review_current()? {
            return Ok(());
        }
        let mut next = self.settings.clone();
        match action {
            Action::Select(index) => next.select(index)?,
            Action::Preset(preset) => {
                home::select_preset(&mut next, preset, self.setup.catalog.preset(preset)?)?;
                self.page = Page::Game;
                self.topic = play::Topic::Overview;
            }
            Action::Rename | Action::Copy => {
                let (operation, text) = match action {
                    Action::Rename => (Name::Rename, next.current().name.clone()),
                    _ => (Name::Copy, String::new()),
                };
                self.dialog = Some(Dialog::Name {
                    operation,
                    text,
                    validation: String::new(),
                });
            }
            Action::Open(page) => self.page = page,
            Action::Saves => {
                self.page = Page::Game;
                self.topic = play::Topic::Saves;
            }
            Action::Play => return self.play(),
        }
        self.commit(next)?;
        if matches!(
            action,
            Action::Open(Page::Scripts) | Action::Select(_) | Action::Preset(_)
        ) {
            self.review_current()?;
        }
        Ok(())
    }

    fn show(&mut self, ctx: &Context) -> Result<(), String> {
        self.poll_game(ctx)?;
        if let Some(action) = chrome::title_bar(ctx, Some((self.page, &self.settings))) {
            self.command(action)?;
        }
        let preset = home::active_preset(&self.setup.catalog, self.settings.current());
        if let Some(action) = chrome::navigation(ctx, self.page, preset, &self.setup) {
            self.command(action)?;
        }
        let launch = chrome::Launch::check(
            &self.settings,
            &self.setup,
            self.game.as_ref().map(|g| g.profile.as_str()),
        );
        let inset = if self.page == Page::Game {
            Margin::ZERO
        } else {
            if let Some(action) = launch.footer(ctx, &self.settings) {
                self.command(action)?;
            }
            Margin::symmetric(20, 16)
        };
        CentralPanel::default()
            .frame(Frame::new().inner_margin(inset).fill(theme::BG))
            .show(ctx, |ui| {
                if self.page != Page::Game {
                    theme::menu_background(ui);
                }
                self.page(ui, &launch)
            })
            .inner
    }

    fn page(&mut self, ui: &mut Ui, launch: &chrome::Launch) -> Result<(), String> {
        let active = &self.settings.current().entries;
        let catalog = &self.setup.catalog;
        let assets = &self.setup.report.installed;
        match self.page {
            Page::Game => {
                let preset = home::active_preset(catalog, self.settings.current());
                if let Some(action) =
                    self.topic
                        .show(ui, preset, launch, &self.settings, &self.setup, &self.store)
                {
                    self.command(action)?;
                }
            }
            Page::Profiles => {
                if let Some(action) = home::show(ui, &self.settings, catalog, assets) {
                    self.command(action)?;
                }
            }
            Page::Scripts => {
                if let Some(edit) = self.editor.show(ui, catalog, active, assets) {
                    match edit.apply(catalog, active, assets)? {
                        editor::Change::Save(entries) => self.replace_entries(entries)?,
                        editor::Change::Confirm(preview) => {
                            self.dialog = Some(Dialog::Review(preview));
                        }
                    }
                }
            }
            Page::Installation => {
                if let Some(action) = self.setup.show(ui, &self.store, &self.settings) {
                    let mut next = self.settings.clone();
                    match action {
                        setup::Action::Apply => {
                            self.setup.apply(&mut next);
                            self.commit(next)?;
                            self.setup.refresh(&self.store, &self.settings);
                        }
                        setup::Action::Scan => {
                            let found =
                                setup::Setup::new(&self.store, &mut next, launch::discover());
                            self.commit(next)?;
                            self.setup = found;
                        }
                    }
                    self.editor = editor::Editor::default();
                }
            }
        }
        Ok(())
    }

    fn play(&mut self) -> Result<(), String> {
        if self.review_current()? {
            return Ok(());
        }
        let config = self
            .setup
            .catalog
            .config(
                &self.settings.current().entries,
                &self.setup.report.installed,
            )
            .map_err(|issues| issues.join("\n"))?;
        match launch::play(&self.store, &self.settings, &config) {
            Ok(child) => {
                let profile = self.settings.current();
                self.game = Some(Running {
                    child,
                    profile: profile.name.clone(),
                    folder: self.store.profile_dir(profile),
                });
                Ok(())
            }
            Err(reason) => {
                self.setup.refresh(&self.store, &self.settings);
                Err(reason)
            }
        }
    }

    fn poll_game(&mut self, ctx: &Context) -> Result<(), String> {
        // Keep a pending rename or script review intact when the game closes.
        if self.dialog.is_some() {
            return Ok(());
        }
        let Some(game) = &mut self.game else {
            return Ok(());
        };
        let failure = match game.child.try_wait() {
            Ok(None) => {
                ctx.request_repaint_after(Duration::from_millis(300));
                return Ok(());
            }
            Ok(Some(status)) => failure(status, &game.folder),
            Err(e) => Some(format!("Cannot check the game process ({e}).")),
        };
        self.game = None;
        match (failure, self.take_changes()) {
            (None, Ok(change)) => {
                if let Some(text) = change {
                    self.dialog = Some(Dialog::Notice(text));
                }
                Ok(())
            }
            (None, Err(text)) | (Some(text), Ok(None)) => Err(text),
            (Some(failure), Ok(Some(text)) | Err(text)) => Err(format!("{failure}\n\n{text}")),
        }
    }

    fn modal(&mut self, ctx: &Context, opening: bool) {
        let Some(mut dialog) = self.dialog.take() else {
            return;
        };
        let response = Modal::new("prompt".into())
            .frame(theme::panel().fill(theme::PANEL))
            .show(ctx, |ui| {
                ui.set_width(410.0);
                self.dialog_contents(ui, &mut dialog, opening);
            });
        if !response.should_close() {
            self.dialog = Some(dialog);
        }
    }

    fn dialog_contents(&mut self, ui: &mut Ui, dialog: &mut Dialog, opening: bool) {
        match dialog {
            Dialog::Notice(message) => {
                theme::heading(ui, "Launcher message");
                egui::ScrollArea::vertical()
                    .max_height(240.0)
                    .show(ui, |ui| {
                        ui.label(message.as_str());
                    });
                ui.vertical_centered(|ui| {
                    if theme::tool(ui, "Close").clicked() {
                        ui.close();
                    }
                });
            }
            Dialog::Error(message) => {
                theme::heading(ui, "Launcher message");
                egui::ScrollArea::vertical()
                    .max_height(240.0)
                    .show(ui, |ui| {
                        ui.colored_label(theme::ALERT, message.as_str());
                    });
                ui.vertical_centered(|ui| {
                    if theme::tool(ui, "Close").clicked() {
                        ui.close();
                    }
                });
            }
            Dialog::Name {
                operation,
                text,
                validation,
            } => {
                match operation {
                    Name::Rename => theme::heading(ui, "Rename profile"),
                    Name::Copy => {
                        theme::heading(ui, "Duplicate profile");
                        theme::muted(
                            ui,
                            "The new profile starts with these scripts and an empty save folder.",
                        );
                    }
                }
                let field = ui.add(
                    theme::text_field(text, f32::INFINITY)
                        .id("profile-name".into())
                        .hint_text("Profile name"),
                );
                if opening {
                    field.request_focus();
                }
                if !validation.is_empty() {
                    ui.colored_label(theme::ALERT, validation.as_str());
                }
                if theme::confirm_buttons(ui, "Save", true)
                    || (field.lost_focus() && ui.input(|i| i.key_pressed(egui::Key::Enter)))
                {
                    let mut next = self.settings.clone();
                    let change = match operation {
                        Name::Rename => next.rename(text),
                        Name::Copy => next.duplicate(text),
                    };
                    match change.and_then(|()| self.commit(next)) {
                        Ok(()) => ui.close(),
                        Err(error) => {
                            *validation = error;
                            field.request_focus();
                        }
                    }
                }
            }
            Dialog::Review(preview) => {
                if let Some(entries) =
                    preview.show(ui, &self.setup.catalog, &self.settings.current().entries)
                    && let Err(error) = self.replace_entries(entries)
                {
                    self.dialog = Some(Dialog::Error(error));
                }
            }
        }
    }
}
