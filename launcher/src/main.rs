#![cfg_attr(all(windows, not(debug_assertions)), windows_subsystem = "windows")]

mod art;
mod chrome;
mod colours;
mod controls;
mod home;
mod ini;
mod interface;
mod launch;
mod options;
mod player;
mod preset;
mod screen;
mod setup;
mod storage;
mod theme;

use chrome::{Action, Launch, Page};
use eframe::egui::{self, CentralPanel, Context, Frame, Margin, Modal, Ui};
use player::Player;
use preset::Preset;
use std::process::Child;
use std::time::Duration;
use storage::{Edition, Settings, Storage};

fn main() -> eframe::Result {
    let options = eframe::NativeOptions {
        renderer: eframe::Renderer::Wgpu,
        viewport: egui::ViewportBuilder::default()
            .with_title("Heroes III HD Launcher")
            .with_decorations(false)
            .with_icon(art::icon())
            .with_inner_size([1024.0, 640.0])
            .with_min_inner_size([830.0, 560.0]),
        ..Default::default()
    };
    let result = eframe::run_native(
        "hd-launcher",
        options,
        Box::new(|cc| {
            theme::set_up(&cc.egui_ctx);
            Ok(Box::new(Desktop(Launcher::open())))
        }),
    );
    // The Windows release has no console for startup errors.
    #[cfg(windows)]
    if let Err(error) = &result {
        rfd::MessageDialog::new()
            .set_level(rfd::MessageLevel::Error)
            .set_title("The HD launcher could not open")
            .set_description(format!(
                "Check your display and graphics drivers, then try again.\n\n{error}"
            ))
            .show();
    }
    result
}

/// The launcher, or why its own folder cannot be used. Retry opens it again
/// once another launcher has closed or a damaged file is repaired.
struct Desktop(Result<Launcher, String>);

impl eframe::App for Desktop {
    fn update(&mut self, ctx: &Context, _frame: &mut eframe::Frame) {
        match &mut self.0 {
            Ok(app) => {
                if let Err(message) = app.show(ctx) {
                    app.message = Some(message);
                }
                app.modal(ctx);
            }
            Err(problem) => {
                chrome::title_bar(ctx, None);
                let retry = CentralPanel::default().show(ctx, |ui| {
                    theme::menu_background(ui);
                    theme::heading(ui, "The launcher cannot start");
                    ui.colored_label(theme::ALERT, problem.as_str());
                    theme::tool(ui, "Retry").clicked()
                });
                if retry.inner {
                    self.0 = Launcher::open();
                }
            }
        }
    }
}

/// The settings file of the HD edition.
enum Sheet {
    /// There is no HD data, so the game reads no settings file.
    Absent,
    Damaged(String),
    Open(Player),
}

impl Sheet {
    fn open(setup: &setup::Setup, store: &Storage) -> Self {
        match setup.installation.player(store) {
            None => Self::Absent,
            Some(Err(reason)) => Self::Damaged(reason),
            Some(Ok(player)) => Self::Open(player),
        }
    }

    fn player(&self) -> Option<&Player> {
        match self {
            Self::Open(player) => Some(player),
            _ => None,
        }
    }

    fn player_mut(&mut self) -> Option<&mut Player> {
        match self {
            Self::Open(player) => Some(player),
            _ => None,
        }
    }
}

/// The launcher starts one game at a time. While it runs the game owns the
/// settings file and writes all of it from memory.
enum Session {
    Idle,
    Playing { child: Child, preset: Preset },
}

struct Launcher {
    store: Storage,
    settings: Settings,
    setup: setup::Setup,
    sheet: Sheet,
    session: Session,
    page: Page,
    topic: home::Topic,
    interface: interface::Interface,
    channel: colours::Channel,
    message: Option<String>,
}

impl Launcher {
    fn open() -> Result<Self, String> {
        let store = Storage::open()?;
        let mut settings = store.load()?;
        let found = launch::discover(&store);
        let setup = setup::Setup::new(&store, &mut settings, found);
        store.save(&settings)?;
        Ok(Self {
            sheet: Sheet::open(&setup, &store),
            store,
            settings,
            setup,
            session: Session::Idle,
            page: Page::Home,
            topic: home::Topic::Overview,
            interface: interface::Interface::default(),
            channel: colours::Channel::All,
            message: None,
        })
    }

    fn commit(&mut self, next: Settings) -> Result<(), String> {
        if next != self.settings {
            self.store.save(&next)?;
            self.settings = next;
        }
        Ok(())
    }

    /// Look at the folders and the settings file anew.
    fn refresh(&mut self) {
        self.setup.refresh(&self.store, &self.settings);
        self.sheet = Sheet::open(&self.setup, &self.store);
    }

    fn preset(&self) -> Preset {
        match (
            self.setup.installation.edition(self.settings.edition),
            self.sheet.player(),
        ) {
            (Edition::Complete, _) => Preset::Complete,
            (Edition::Hd, Some(player)) if !player.is_on(&options::HD_PLUS) => Preset::Hd,
            (Edition::Hd, _) => Preset::HdPlus,
        }
    }

    fn launch(&self) -> Launch {
        if let Session::Playing { preset, .. } = &self.session {
            return Launch::Playing(*preset);
        }
        if self.setup.edited(&self.settings) {
            return Launch::Review(vec![
                "Apply or undo the changes on the Installation page.".into(),
            ]);
        }
        let mut problems = self.setup.installation.problems(&self.settings);
        if let (Sheet::Damaged(reason), Edition::Hd) = (&self.sheet, self.settings.edition) {
            problems.push(reason.clone());
        }
        let wanted = self.settings.edition;
        if !problems.is_empty() {
            Launch::Review(problems)
        } else if self.setup.installation.edition(wanted) == wanted {
            Launch::Ready
        } else {
            Launch::ReadyWithoutHd
        }
    }

    fn command(&mut self, action: Action) -> Result<(), String> {
        match action {
            Action::Open(page) => self.page = page,
            Action::Play => return self.play(),
            Action::Choose(preset) => return self.choose(preset),
        }
        Ok(())
    }

    fn choose(&mut self, preset: Preset) -> Result<(), String> {
        if matches!(self.session, Session::Playing { .. }) {
            return Err("Close the game before you choose another edition.".into());
        }
        if preset == Preset::Complete {
            self.page = Page::Home;
            return self.commit(Settings {
                edition: Edition::Complete,
                ..self.settings.clone()
            });
        }
        let next = Settings {
            edition: Edition::Hd,
            ..self.settings.clone()
        };
        self.commit(next)?;
        let Some(player) = self.sheet.player_mut() else {
            self.page = Page::Installation;
            return Ok(());
        };
        let plus = preset == Preset::HdPlus;
        if player.is_on(&options::HD_PLUS) != plus {
            player.set(&options::HD_PLUS, i32::from(plus));
        }
        if self.page == Page::Installation {
            self.page = Page::Home;
        }
        Ok(())
    }

    fn play(&mut self) -> Result<(), String> {
        let preset = self.preset();
        self.setup.refresh(&self.store, &self.settings);
        let child = launch::play(
            &self.store,
            &self.settings,
            &self.setup.installation,
            self.sheet.player_mut(),
        )?;
        self.session = Session::Playing { child, preset };
        Ok(())
    }

    fn poll_game(&mut self, ctx: &Context) -> Result<(), String> {
        let Session::Playing { child, .. } = &mut self.session else {
            return Ok(());
        };
        let status = child.try_wait();
        if let Ok(None) = status {
            ctx.request_repaint_after(Duration::from_millis(300));
            return Ok(());
        }
        self.session = Session::Idle;
        // The game has written its settings.
        self.refresh();
        match status {
            Ok(Some(code)) if !code.success() => Err(format!(
                "The game ended with {code}. After a crash of the HD edition HD_CRASH_LOG.TXT lies beside the program that ran."
            )),
            Err(e) => Err(format!("Cannot check the game ({e}).")),
            _ => Ok(()),
        }
    }

    fn show(&mut self, ctx: &Context) -> Result<(), String> {
        self.poll_game(ctx)?;
        let mut actions = Vec::new();
        actions.extend(chrome::title_bar(ctx, Some(self.page)));
        let preset = self.preset();
        let has_data = self.setup.installation.hd.ready().is_some();
        actions.extend(chrome::navigation(ctx, self.page, preset, has_data));
        let launch = self.launch();
        let home = self.page == Page::Home;
        let inset = if home {
            Margin::ZERO
        } else {
            actions.extend(launch.footer(ctx, preset));
            Margin::symmetric(20, 16)
        };
        let page = CentralPanel::default()
            .frame(Frame::new().inner_margin(inset).fill(theme::BG))
            .show(ctx, |ui| {
                if !home {
                    theme::menu_background(ui);
                }
                self.page(ui, preset, &launch)
            })
            .inner;
        actions.extend(page?);
        for action in actions {
            self.command(action)?;
        }
        // Wait for the end of a drag, so that a slider writes the file once.
        if !ctx.is_using_pointer()
            && let Some(player) = self.sheet.player_mut()
            && let Err(problem) = player.save()
        {
            // Go back to what the file has, or the change would be tried
            // again and fail again with every frame.
            self.refresh();
            return Err(problem);
        }
        Ok(())
    }

    fn page(
        &mut self,
        ui: &mut Ui,
        preset: Preset,
        launch: &Launch,
    ) -> Result<Option<Action>, String> {
        let monitor = monitor(ui.ctx());
        match self.page {
            Page::Home => {
                let view = home::View {
                    preset,
                    launch,
                    setup: &self.setup,
                    player: self.sheet.player(),
                    monitor,
                };
                return Ok(self.topic.show(ui, &view));
            }
            Page::Installation => {
                let file = self.sheet.player().map(Player::path);
                let action = self.setup.show(ui, &self.store, &self.settings, file);
                match action {
                    None => {}
                    Some(setup::Action::Apply(next)) => {
                        self.commit(next)?;
                        self.refresh();
                    }
                    Some(setup::Action::Scan) => {
                        let mut next = self.settings.clone();
                        let found = launch::discover(&self.store);
                        self.setup = setup::Setup::new(&self.store, &mut next, found);
                        self.commit(next)?;
                        self.sheet = Sheet::open(&self.setup, &self.store);
                    }
                }
                return Ok(None);
            }
            Page::Screen | Page::Interface | Page::Colours => {}
        }
        let (Sheet::Open(player), Some(hd)) = (&mut self.sheet, self.setup.installation.hd.ready())
        else {
            return Ok(no_settings(ui, &self.sheet));
        };
        if matches!(self.session, Session::Playing { .. }) {
            ui.colored_label(theme::GOLD, "Close the game to change its settings.");
            ui.disable();
        } else if preset == Preset::Complete {
            ui.colored_label(
                theme::GOLD,
                "Complete does not read these settings. They are for HD and HD+.",
            );
        }
        match self.page {
            Page::Screen => screen::show(ui, player, monitor, hd.has_own_filters()),
            Page::Interface => self.interface.show(ui, player, hd),
            _ => colours::show(ui, player, &mut self.channel),
        }
        Ok(None)
    }

    fn modal(&mut self, ctx: &Context) {
        let Some(message) = &self.message else {
            return;
        };
        let response = Modal::new("message".into())
            .frame(theme::panel().fill(theme::PANEL))
            .show(ctx, |ui| {
                ui.set_width(410.0);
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
            });
        if response.should_close() {
            self.message = None;
        }
    }
}

/// What the settings pages say when there is no file to show.
fn no_settings(ui: &mut Ui, sheet: &Sheet) -> Option<Action> {
    let mut action = None;
    theme::panel().show(ui, |ui| {
        ui.set_min_width(ui.available_width());
        match sheet {
            Sheet::Damaged(reason) => {
                theme::heading(ui, "The settings cannot be read");
                ui.colored_label(theme::ALERT, reason);
            }
            _ => {
                theme::heading(ui, "These settings need the HD mod");
                ui.label("The game reads them from _HD3_Data, which comes with the HD mod. Without it the game runs as plain Complete, 800 × 600, and none of them apply.");
            }
        }
        if theme::tool(ui, "Choose the folder").clicked() {
            action = Some(Action::Open(Page::Installation));
        }
    });
    action
}

/// The monitor's size in pixels.
fn monitor(ctx: &Context) -> Option<(i32, i32)> {
    ctx.input(|i| {
        let size = i.viewport().monitor_size? * i.pixels_per_point;
        (size.x >= 1.0 && size.y >= 1.0).then_some((size.x as i32, size.y as i32))
    })
}
