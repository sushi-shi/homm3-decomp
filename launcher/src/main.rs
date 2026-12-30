#![cfg_attr(all(windows, not(debug_assertions)), windows_subsystem = "windows")]
//! The launcher of the HD mod for Heroes III, rebuilt for the game that is
//! built from this branch.

mod art;
mod codepage;
mod dialog;
mod ini;
mod kit;
mod launch;
mod options;
mod pictures;
mod player;
mod shortcut;
mod storage;
mod window;
mod words;

use dialog::{Answer, Captions, Dialog};
use eframe::egui::{Context, ViewportBuilder, ViewportCommand};
use eframe::{EframeWinitApplication, UserEvent};
use launch::Installation;
use std::process::ExitCode;
use storage::Storage;
use window::{Modes, Window};
use winit::application::ApplicationHandler;
use winit::event_loop::{ActiveEventLoop, EventLoop};

/// ```text
/// hd-launcher           the window
/// hd-launcher --play    the game at once, as a shortcut does
/// ```
fn main() -> ExitCode {
    let mut arguments = std::env::args().skip(1);
    let start = match (arguments.next().as_deref(), arguments.next()) {
        (None, _) => None,
        (Some(shortcut::OPTION), None) => match play() {
            Ok(code) => return code,
            Err(problem) => Some(problem),
        },
        _ => {
            eprintln!("Usage: hd-launcher [{}]", shortcut::OPTION);
            return ExitCode::from(2);
        }
    };
    match run(start) {
        Ok(()) => ExitCode::SUCCESS,
        Err(error) => {
            let text = format!("Check your display and graphics drivers.\n\n{error}");
            // The Windows release has no console.
            #[cfg(windows)]
            rfd::MessageDialog::new()
                .set_level(rfd::MessageLevel::Error)
                .set_title("The HD launcher could not open")
                .set_description(&text)
                .show();
            eprintln!("{text}");
            ExitCode::FAILURE
        }
    }
}

/// Start the game with the folders chosen before, and wait for its end.
fn play() -> Result<ExitCode, String> {
    let store = Storage::open_to_play()?;
    let settings = store.load()?;
    let installation = Installation::inspect(&store, &settings);
    let mut player = installation.player(&store).transpose()?;
    let mut game = launch::play(&store, &settings, &installation, player.as_mut())?;
    let status = game
        .wait()
        .map_err(|e| format!("Cannot check the game ({e})."))?;
    Ok(if status.success() {
        ExitCode::SUCCESS
    } else {
        ExitCode::FAILURE
    })
}

/// Open the window, with a message when there is one.
fn run(problem: Option<String>) -> eframe::Result {
    let modes = Modes::default();
    let options = eframe::NativeOptions {
        renderer: eframe::Renderer::Wgpu,
        centered: true,
        viewport: ViewportBuilder::default()
            .with_title("HoMM3 HD Launcher")
            .with_icon(art::icon())
            .with_inner_size(window::SIZE)
            .with_resizable(false)
            .with_maximize_button(false),
        ..Default::default()
    };
    let event_loop = EventLoop::<UserEvent>::with_user_event().build()?;
    let known = modes.clone();
    let app = eframe::create_native(
        "hd-launcher",
        options,
        Box::new(move |cc| {
            kit::set_up(&cc.egui_ctx);
            Ok(Box::new(Desktop {
                state: Window::open(&cc.egui_ctx, known).map(Box::new),
                problem,
            }))
        }),
        &event_loop,
    );
    event_loop.run_app(&mut Shell { app, modes })?;
    Ok(())
}

/// Only the running event loop knows the display modes of the monitors.
struct Shell<'a> {
    app: EframeWinitApplication<'a>,
    modes: Modes,
}

impl ApplicationHandler<UserEvent> for Shell<'_> {
    fn resumed(&mut self, event_loop: &ActiveEventLoop) {
        if let Ok(mut modes) = self.modes.lock() {
            *modes = event_loop
                .available_monitors()
                .flat_map(|monitor| monitor.video_modes())
                .map(|mode| mode.size().into())
                .collect();
        }
        self.app.resumed(event_loop);
    }

    fn window_event(
        &mut self,
        event_loop: &ActiveEventLoop,
        window: winit::window::WindowId,
        event: winit::event::WindowEvent,
    ) {
        self.app.window_event(event_loop, window, event);
    }

    fn new_events(&mut self, event_loop: &ActiveEventLoop, cause: winit::event::StartCause) {
        self.app.new_events(event_loop, cause);
    }

    fn user_event(&mut self, event_loop: &ActiveEventLoop, event: UserEvent) {
        self.app.user_event(event_loop, event);
    }

    fn device_event(
        &mut self,
        event_loop: &ActiveEventLoop,
        device: winit::event::DeviceId,
        event: winit::event::DeviceEvent,
    ) {
        self.app.device_event(event_loop, device, event);
    }

    fn about_to_wait(&mut self, event_loop: &ActiveEventLoop) {
        self.app.about_to_wait(event_loop);
    }

    fn suspended(&mut self, event_loop: &ActiveEventLoop) {
        self.app.suspended(event_loop);
    }

    fn exiting(&mut self, event_loop: &ActiveEventLoop) {
        self.app.exiting(event_loop);
    }
}

/// The window, or why the launcher's own folder cannot be used.
struct Desktop {
    state: Result<Box<Window>, String>,
    /// Why a shortcut could not start the game.
    problem: Option<String>,
}

impl eframe::App for Desktop {
    fn update(&mut self, ctx: &Context, _frame: &mut eframe::Frame) {
        match &mut self.state {
            Ok(window) => {
                if let Some(problem) = self.problem.take() {
                    window.tell(problem);
                }
                window.show(ctx);
            }
            Err(problem) => {
                let captions = Captions {
                    title: String::new(),
                    ok: "OK".into(),
                    cancel: String::new(),
                    delete: String::new(),
                };
                let answer = Dialog::error(problem.clone()).show(ctx, &captions);
                if !matches!(answer, Answer::Waiting) {
                    ctx.send_viewport_cmd(ViewportCommand::Close);
                }
            }
        }
    }

    fn on_exit(&mut self) {
        if let Ok(window) = &mut self.state {
            window.finish();
        }
    }
}
