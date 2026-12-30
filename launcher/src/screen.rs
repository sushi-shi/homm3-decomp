//! The size of the game's screen, the graphics mode with its filter, and
//! the window.
use crate::{
    art,
    controls::{checkbox, row},
    options::{self, Mode, Screen, Size},
    player::Player,
    theme::*,
};
use eframe::egui::{self, ComboBox, DragValue, Rect, RichText, ScrollArea, Sense, Ui, vec2};

/// ```text
/// +--------------------+ +--------------------+
/// | size               | | plan of the screen |
/// | graphics mode      | | filter             |
/// |   (o) ...          | | window             |
/// |   ( ) ...          | | OpenGL             |
/// +--------------------+ +--------------------+
/// ```
pub fn show(ui: &mut Ui, player: &mut Player, monitor: Option<(i32, i32)>, own_filters: bool) {
    ui.columns(2, |cols| {
        panel().show(&mut cols[0], |ui| {
            ui.set_min_size(ui.available_size());
            ScrollArea::vertical()
                .auto_shrink([false, false])
                .id_salt("screen")
                .show(ui, |ui| {
                    size(ui, player, monitor);
                    ui.add_space(10.0);
                    modes(ui, player);
                });
        });
        panel().show(&mut cols[1], |ui| {
            ui.set_min_size(ui.available_size());
            let height = (ui.available_height() * 0.42).clamp(120.0, 260.0);
            let place = vec2(ui.available_width(), height);
            let (area, _) = ui.allocate_exact_size(place, Sense::hover());
            let size = art::size_on(player.screen(), monitor);
            art::plan(ui.painter(), area, size, &size.to_string());
            ui.add_space(4.0);
            ScrollArea::vertical()
                .auto_shrink([false, false])
                .id_salt("window")
                .show(ui, |ui| details(ui, player, own_filters));
        });
    });
}

fn size(ui: &mut Ui, player: &mut Player, monitor: Option<(i32, i32)>) {
    heading(ui, "Screen size");
    let screen = player.screen();
    let automatic = art::size_on(Screen::Automatic, monitor);
    if ui
        .radio(
            screen == Screen::Automatic,
            format!("Automatic, {automatic} on this monitor"),
        )
        .on_hover_text("664 rows, and as many columns as the shape of the monitor gives.")
        .clicked()
    {
        player.set_screen(Screen::Automatic);
    }
    ui.horizontal(|ui| {
        let fixed = matches!(screen, Screen::Fixed(_));
        let shown = art::size_on(screen, monitor);
        if ui.radio(fixed, "Fixed").clicked() && !fixed {
            player.set_screen(Screen::Fixed(automatic));
        }
        ui.add_enabled_ui(fixed, |ui| {
            let (mut width, mut height) = (shown.width(), shown.height());
            let across = ui.add(DragValue::new(&mut width).range(Size::WIDTH).speed(4));
            ui.label("×");
            let down = ui.add(DragValue::new(&mut height).range(Size::HEIGHT).speed(4));
            if across.changed() || down.changed() {
                player.set_screen(Screen::Fixed(Size::nearest(width, height)));
            }
            ComboBox::from_id_salt("sizes")
                .selected_text("Sizes")
                .width(74.0)
                .show_ui(ui, |ui| {
                    dropdown_rows(ui);
                    for size in Size::COMMON {
                        let label = size.to_string();
                        if ui.selectable_label(size == shown, label).clicked() {
                            player.set_screen(Screen::Fixed(size));
                        }
                    }
                });
        });
    });
    if ui
        .radio(
            screen == Screen::Original,
            "Original, 800 × 600 and its windows",
        )
        .on_hover_text(options::HD_LAYOUT.help)
        .clicked()
    {
        player.set_screen(Screen::Original);
    }
}

fn modes(ui: &mut Ui, player: &mut Player) {
    heading(ui, "Graphics mode");
    let current = player.mode();
    ui.spacing_mut().item_spacing.y = 3.0;
    for mode in Mode::ALL {
        let name = options::MODE.kind.name(mode.number());
        if mode_row(ui, &name, mode.description(), mode == current).clicked() {
            player.set(&options::MODE, mode.number());
        }
    }
}

/// +----------------------------------------+
/// | (o)  Name                              |
/// |      What it does, in small letters    |
/// +----------------------------------------+
fn mode_row(ui: &mut Ui, name: &str, words: &str, selected: bool) -> egui::Response {
    const INSET: f32 = 30.0;
    let width = ui.available_width();
    let body = ui.painter().layout(
        words.into(),
        egui::FontId::proportional(13.0),
        MUTED,
        width - INSET - 8.0,
    );
    let r = button(ui, vec2(width, body.size().y + 27.0), name);
    let p = ui.painter_at(r.rect);
    if selected || r.hovered() || r.has_focus() {
        let fill = if selected {
            ui.visuals().selection.bg_fill
        } else {
            LIT
        };
        p.rect_filled(r.rect, 2, fill);
    }
    let dot = r.rect.left_top() + vec2(15.0, 14.0);
    p.circle(dot, 6.5, SHADE, (1.0, if selected { IVORY } else { EDGE }));
    if selected {
        p.circle_filled(dot, 3.2, IVORY);
    }
    let at = r.rect.left_top() + vec2(INSET, 4.0);
    let color = if selected { IVORY } else { TEXT };
    p.text(
        at,
        egui::Align2::LEFT_TOP,
        name,
        egui::FontId::proportional(15.0),
        color,
    );
    let place = Rect::from_min_size(at + vec2(0.0, 19.0), body.size());
    p.galley(place.min, body, if selected { TEXT } else { MUTED });
    r
}

fn details(ui: &mut Ui, player: &mut Player, own_filters: bool) {
    let mode = player.mode();
    if let Some(filter) = mode.filter() {
        caption(ui, "PICTURE");
        row(ui, player, filter);
        // The last two filters are programs of HD's own library.
        if mode.open_gl() && player.number(filter) >= 9 && !own_filters {
            ui.colored_label(
                GOLD,
                "HD_VGL2.dll does not lie beside _HD3_Data, so the game shows FSR instead.",
            );
        }
        if mode.shown() == Mode::GdiScaled32 {
            row(ui, player, &options::SCALING_THREADS);
        }
    }
    caption(ui, "WINDOW");
    ui.add_enabled_ui(player.is_on(&options::PREFERENCES), |ui| {
        checkbox(ui, player, &options::FULL_SCREEN);
    });
    if !player.is_on(&options::PREFERENCES) {
        ui.label(
            RichText::new("The game keeps this one in the registry. Press F4 in the game.")
                .small()
                .color(MUTED),
        );
    }
    if mode.resizable() {
        checkbox(ui, player, &options::MAXIMIZED);
    }
    checkbox(ui, player, &options::MINIMIZE);
    if mode.shown() == Mode::GdiScaled32 {
        // This mode has no other pointers (SystemCursorsWanted).
        ui.add_enabled_ui(false, |ui| {
            ui.checkbox(&mut true, "Windows pointers, always in this mode")
        });
    } else {
        checkbox(ui, player, &options::SYSTEM_POINTERS);
    }
    row(ui, player, &options::CLIP_POINTER);
    if mode.open_gl() {
        caption(ui, "OPENGL");
        for setting in &options::OPENGL {
            row(ui, player, setting);
        }
    }
}
