#![cfg_attr(all(windows, not(debug_assertions)), windows_subsystem = "windows")]

mod art;
mod catalog;
mod chrome;
mod editor;
mod home;
mod launch;
mod profiles;
mod setup;
mod theme;
#[cfg(test)]
mod ui_tests;

use catalog::Selection;
use chrome::Page;
use eframe::egui::{self, CentralPanel, Context, Frame, Margin, Modal, TextEdit, Ui};
use profiles::{Settings, Storage};
use std::process::Child;
use std::time::Duration;

fn main() -> eframe::Result {
    let options = eframe::NativeOptions {
        renderer: eframe::Renderer::Wgpu,
        viewport: egui::ViewportBuilder::default()
            .with_title("ERA Launcher")
            .with_inner_size([1104.0, 734.0])
            .with_min_inner_size([830.0, 560.0]),
        ..Default::default()
    };
    eframe::run_native(
        "era-launcher",
        options,
        Box::new(|cc| {
            theme::set_up(&cc.egui_ctx);
            Ok(Box::new(Desktop(Launcher::open())))
        }),
    )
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
                let retry = CentralPanel::default().show(ctx, |ui| {
                    theme::heading(ui, "Profiles unavailable");
                    ui.colored_label(theme::ALERT, problem.as_str());
                    ui.button("Retry").clicked()
                });
                if retry.inner {
                    self.0 = Launcher::open();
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
    Removal {
        entries: Selection,
        names: Vec<String>,
    },
    Error(String),
}

enum Name {
    Copy,
    Rename,
}

struct Running {
    child: Child,
    profile: String,
}

struct Launcher {
    store: Storage,
    settings: Settings,
    setup: setup::Setup,
    editor: editor::Editor,
    page: Page,
    dialog: Option<Dialog>,
    game: Option<Running>,
}

impl Launcher {
    fn open() -> Result<Self, String> {
        Self::load(Storage::open()?, launch::discover())
    }

    fn load(store: Storage, discovery: launch::Discovery) -> Result<Self, String> {
        let mut settings = store.load()?;
        let setup = setup::Setup::new(&mut settings, discovery);
        store.save(&settings)?;
        Ok(Self {
            store,
            settings,
            setup,
            editor: editor::Editor::default(),
            page: Page::Profiles,
            dialog: None,
            game: None,
        })
    }

    fn commit(&mut self, next: Settings) -> Result<(), String> {
        if next != self.settings {
            self.store.save(&next)?;
            self.settings = next;
        }
        Ok(())
    }

    fn replace_entries(&mut self, entries: Selection) -> Result<(), String> {
        let mut next = self.settings.clone();
        next.current_mut().entries = entries;
        self.commit(next)
    }

    fn profile(&mut self, action: home::Action) -> Result<(), String> {
        let mut next = self.settings.clone();
        match action {
            home::Action::Select(index) => next.select(index)?,
            home::Action::Preset(preset) => {
                home::select_preset(&mut next, preset, self.setup.catalog.preset(preset)?)?;
            }
            home::Action::Rename | home::Action::Copy => {
                let (operation, text) = match action {
                    home::Action::Rename => (Name::Rename, next.current().name.clone()),
                    _ => (Name::Copy, String::new()),
                };
                self.dialog = Some(Dialog::Name {
                    operation,
                    text,
                    validation: String::new(),
                });
            }
            home::Action::Scripts => self.page = Page::Scripts,
        }
        self.commit(next)
    }

    fn show(&mut self, ctx: &Context) -> Result<(), String> {
        self.poll_game(ctx)?;
        chrome::header(ctx, &mut self.page);
        if let Some(action) = chrome::footer(
            ctx,
            &self.settings,
            &self.setup,
            self.game.as_ref().map(|g| g.profile.as_str()),
        ) {
            match action {
                chrome::Action::Select(i) => self.profile(home::Action::Select(i))?,
                chrome::Action::Review => self.page = Page::Installation,
                chrome::Action::Play => self.play()?,
            }
        }
        CentralPanel::default()
            .frame(
                Frame::new()
                    .inner_margin(Margin::symmetric(26, 20))
                    .fill(theme::BG),
            )
            .show(ctx, |ui| self.page(ui))
            .inner
    }

    fn page(&mut self, ui: &mut Ui) -> Result<(), String> {
        let active = &self.settings.current().entries;
        let catalog = &self.setup.catalog;
        let assets = &self.setup.report.installed;
        match self.page {
            Page::Profiles => {
                if let Some(action) = home::show(ui, &self.settings, catalog, assets) {
                    self.profile(action)?;
                }
            }
            Page::Scripts => {
                if let Some(edit) = self.editor.show(ui, catalog, active, assets) {
                    match edit.apply(catalog, active)? {
                        editor::Change::Save(entries) => self.replace_entries(entries)?,
                        editor::Change::ConfirmRemoval(entries, names) => {
                            self.dialog = Some(Dialog::Removal { entries, names });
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
                            self.setup.refresh(&self.settings);
                        }
                        setup::Action::Scan => {
                            let found = setup::Setup::new(&mut next, launch::discover());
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
                self.game = Some(Running {
                    child,
                    profile: self.settings.current().name.clone(),
                });
                Ok(())
            }
            Err(reason) => {
                self.setup.refresh(&self.settings);
                Err(reason)
            }
        }
    }

    fn poll_game(&mut self, ctx: &Context) -> Result<(), String> {
        let Some(game) = &mut self.game else {
            return Ok(());
        };
        let status = game.child.try_wait();
        if let Ok(None) = status {
            ctx.request_repaint_after(Duration::from_millis(300));
            return Ok(());
        }
        self.game = None;
        match status {
            Ok(Some(code)) if !code.success() => Err(format!(
                "H3ERA.EXE ended with {code}. Check the profile log and media files."
            )),
            Err(e) => Err(format!("Cannot check the game process ({e}).")),
            _ => Ok(()),
        }
    }

    fn modal(&mut self, ctx: &Context, opening: bool) {
        let Some(mut dialog) = self.dialog.take() else {
            return;
        };
        let response = Modal::new("prompt".into())
            .frame(theme::panel())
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
            Dialog::Error(message) => {
                theme::heading(ui, "Launcher message");
                egui::ScrollArea::vertical()
                    .max_height(240.0)
                    .show(ui, |ui| {
                        ui.colored_label(theme::ALERT, message.as_str());
                    });
                if ui.button("Close").clicked() {
                    ui.close();
                }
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
                    TextEdit::singleline(text)
                        .id("profile-name".into())
                        .desired_width(f32::INFINITY)
                        .hint_text("Profile name"),
                );
                if opening {
                    field.request_focus();
                }
                if !validation.is_empty() {
                    ui.colored_label(theme::ALERT, validation.as_str());
                }
                ui.horizontal(|ui| {
                    if ui.button("Save").clicked()
                        || (field.lost_focus() && ui.input(|i| i.key_pressed(egui::Key::Enter)))
                    {
                        let mut next = self.settings.clone();
                        let change = match operation {
                            Name::Rename => next.rename(text),
                            Name::Copy => next.add(text, self.settings.current().entries.clone()),
                        };
                        match change.and_then(|()| self.commit(next)) {
                            Ok(()) => ui.close(),
                            Err(error) => {
                                *validation = error;
                                field.request_focus();
                            }
                        }
                    }
                    if ui.button("Cancel").clicked() {
                        ui.close();
                    }
                });
            }
            Dialog::Removal { entries, names } => {
                theme::heading(ui, "Disable related scripts?");
                theme::muted(
                    ui,
                    "These scripts share a dependency and will be removed from this profile together.",
                );
                egui::ScrollArea::vertical()
                    .max_height(220.0)
                    .show(ui, |ui| {
                        for name in names {
                            ui.label(name.as_str());
                        }
                    });
                ui.horizontal(|ui| {
                    if ui.button("Disable all listed").clicked() {
                        if let Err(error) = self.replace_entries(entries.clone()) {
                            self.dialog = Some(Dialog::Error(error));
                        }
                        ui.close();
                    }
                    if ui.button("Cancel").clicked() {
                        ui.close();
                    }
                });
            }
        }
    }
}
