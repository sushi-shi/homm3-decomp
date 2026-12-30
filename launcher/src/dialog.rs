//! The windows that open in front of the launcher's and wait for an answer.
use crate::kit::{self, Access, Kit, Place, place};
use eframe::egui::{
    self, CentralPanel, Context, Frame, Key, Pos2, ViewportBuilder, ViewportId, vec2,
};

pub const TITLE: &str = "Heroes III HD Launcher";

pub enum Dialog {
    Message {
        title: &'static str,
        text: String,
    },
    /// The folders in `Packs` that are not in the list yet.
    AddPlugin {
        packs: Vec<String>,
        chosen: Option<usize>,
    },
}

impl Dialog {
    pub fn error(text: String) -> Self {
        Self::Message { title: TITLE, text }
    }
}

/// The captions of the dialog, in the player's language.
pub struct Captions {
    pub title: String,
    pub ok: String,
    pub cancel: String,
    pub delete: String,
}

pub enum Answer {
    Waiting,
    Closed,
    Add(String),
}

/// Where a dialog opens: in the middle of the launcher's window, or at its
/// corner, as the template of the original says.
#[derive(Clone, Copy)]
enum Spot {
    Middle,
    Corner,
}

/// A window of its own, as wide and as high as its contents.
fn window<T>(
    ctx: &Context,
    title: &str,
    size: egui::Vec2,
    spot: Spot,
    mut contents: impl FnMut(&mut Kit) -> T,
) -> (T, bool) {
    let mut window = ViewportBuilder::default()
        .with_title(title)
        .with_inner_size(size)
        .with_resizable(false)
        .with_minimize_button(false)
        .with_maximize_button(false);
    if let Some(parent) = ctx.input(|i| i.viewport().inner_rect) {
        window = window.with_position(match spot {
            Spot::Middle => (parent.center() - size * 0.5).round(),
            Spot::Corner => parent.min,
        });
    }
    ctx.show_viewport_immediate(ViewportId::from_hash_of("dialog"), window, |ctx, _| {
        let answer = CentralPanel::default()
            .frame(Frame::NONE.fill(kit::FACE))
            .show(ctx, |ui| contents(&mut Kit::new(ui, Pos2::ZERO, false)))
            .inner;
        let closed = ctx.input(|i| i.viewport().close_requested() || i.key_pressed(Key::Escape));
        (answer, closed)
    })
}

impl Dialog {
    pub fn show(&mut self, ctx: &Context, captions: &Captions) -> Answer {
        match self {
            Self::Message { title, text } => message(ctx, title, text, &captions.ok),
            Self::AddPlugin { packs, chosen } => add_plugin(ctx, captions, packs, chosen),
        }
    }
}

/// ```text
/// +------------------------+
/// |  words                 |
/// +------------------------+
/// |                 [ Ok ] |
/// +------------------------+
/// ```
fn message(ctx: &Context, title: &str, text: &str, ok: &str) -> Answer {
    // In dialog units, 6 by 13 pixels to 4 by 8.
    const WIDTH: i32 = 280;
    let words = ctx.fonts_mut(|fonts| {
        let width = (WIDTH - 20) as f32 * 1.5;
        fonts.layout(text.to_owned(), kit::font(), egui::Color32::BLACK, width)
    });
    let rows = (words.size().y / 1.625).ceil() as i32 + 2;
    let button = place(WIDTH - 66, rows + 22, 60, 15);
    let size = vec2(WIDTH as f32 * 1.5, (rows + 43) as f32 * 1.625).ceil();
    let (pressed, closed) = window(ctx, title, size, Spot::Middle, |kit| {
        kit.note(place(10, 10, WIDTH - 20, rows), text, egui::Color32::BLACK);
        let enter = kit.ui.input(|i| i.key_pressed(Key::Enter));
        kit.button(button, ok, Access::Open) || enter
    });
    if pressed || closed {
        Answer::Closed
    } else {
        Answer::Waiting
    }
}

/// ```text
/// +------------------------+
/// | packs                  |
/// |                        |
/// +------------------------+
/// [Delete]    [ Ok ][Cancel]
/// ```
fn add_plugin(
    ctx: &Context,
    captions: &Captions,
    packs: &[String],
    chosen: &mut Option<usize>,
) -> Answer {
    const LIST: Place = place(6, 6, 219, 141);
    enum Press {
        Nothing,
        Ok,
        Cancel,
    }
    let (press, closed) = window(
        ctx,
        &captions.title,
        vec2(347.0, 283.0),
        Spot::Corner,
        |kit| {
            if let Some(new) = kit.list(LIST, packs, *chosen) {
                *chosen = Some(new);
            }
            let cancel = kit.button(place(171, 153, 54, 15), &captions.cancel, Access::Open);
            let ok = kit.button(place(111, 153, 54, 15), &captions.ok, Access::Open);
            let why = "The launcher leaves the files of your HD mod alone. Delete the folder in _HD3_Data/Packs yourself.";
            kit.button(place(6, 153, 54, 15), &captions.delete, Access::Shut(why));
            let enter = kit.ui.input(|i| i.key_pressed(Key::Enter));
            if cancel {
                Press::Cancel
            } else if ok || enter {
                Press::Ok
            } else {
                Press::Nothing
            }
        },
    );
    match (press, chosen.and_then(|n| packs.get(n))) {
        (Press::Ok, Some(pack)) => Answer::Add(pack.clone()),
        (Press::Ok | Press::Cancel, _) => Answer::Closed,
        (Press::Nothing, _) if closed => Answer::Closed,
        (Press::Nothing, _) => Answer::Waiting,
    }
}
