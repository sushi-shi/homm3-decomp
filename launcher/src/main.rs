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
mod places;
mod player;
mod shortcut;
mod storage;
mod window;
mod words;

use dialog::{Answer, Captions, Dialog};
use eframe::egui::{Context, ViewportBuilder, ViewportCommand};
use launch::Installation;
use std::process::ExitCode;
use storage::Storage;
use window::Window;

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

/// Start the game chosen before, and wait for its end.
fn play() -> Result<ExitCode, String> {
    let store = Storage::open_to_play()?;
    let settings = store.load()?;
    let installation = Installation::inspect(places::player_folder()?, &settings);
    let mut player = installation.player().transpose()?;
    let mut game = launch::play(&installation, player.as_mut())?;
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
    eframe::run_native(
        "hd-launcher",
        options,
        Box::new(|cc| {
            kit::set_up(&cc.egui_ctx);
            Ok(Box::new(Desktop {
                state: Window::open(&cc.egui_ctx).map(Box::new),
                problem,
            }))
        }),
    )
}

/// The window, or why the launcher's or the player's folder cannot be used.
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
