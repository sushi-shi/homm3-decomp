//! The page with the Play button: the edition on the left, the plan of its
//! screen above a small notebook on the right.
use crate::{
    art,
    chrome::{Action, Launch, Page},
    options::Screen,
    player::Player,
    preset::Preset,
    setup::Setup,
    theme::{self, *},
};
use eframe::egui::{
    self, Align, Align2, Color32, Layout, Painter, Rect, RichText, ScrollArea, Ui, UiBuilder, Vec2,
    pos2, vec2,
};

#[derive(Debug, PartialEq, Eq, Clone, Copy)]
pub enum Topic {
    Overview,
    Settings,
    Saves,
    Files,
}

pub struct View<'a> {
    pub preset: Preset,
    pub launch: &'a Launch,
    pub setup: &'a Setup,
    /// The settings, once the HD data is there.
    pub player: Option<&'a Player>,
    pub monitor: Option<(i32, i32)>,
}

fn region(ui: &mut Ui, rect: Rect, align: Align) -> Ui {
    let mut child = ui.new_child(
        UiBuilder::new()
            .max_rect(rect)
            .layout(Layout::top_down(align)),
    );
    child.set_clip_rect(rect.intersect(ui.clip_rect()));
    child
}

/// Metal letters. The colours run down the line in strips one point high,
/// so the title stays sharp at any display scale.
fn lettering(p: &Painter, area: Rect, label: &str, size: f32, colors: &[u32]) {
    let mut text = p.layout_no_wrap(label.into(), title(size), Color32::WHITE);
    if text.size().x > area.width() {
        let fit = size * area.width() / text.size().x;
        text = p.layout_no_wrap(label.into(), title(fit), Color32::WHITE);
    }
    let at = area.center() - text.size() * 0.5;
    for offset in [
        vec2(2.0, 3.0),
        vec2(-1.0, -1.0),
        vec2(-1.0, 1.0),
        vec2(1.0, -1.0),
    ] {
        p.galley_with_override_text_color(at + offset, text.clone(), SHADE);
    }
    let lines = text.size().y.ceil() as usize;
    for row in 0..lines {
        let t = (row as f32 / lines as f32) * (colors.len() - 1) as f32;
        let i = t.floor() as usize;
        let color = rgb(colors[i]).lerp_to_gamma(rgb(colors[i + 1]), t.fract());
        let strip = Rect::from_min_size(
            pos2(at.x - 3.0, at.y + row as f32),
            vec2(text.size().x + 6.0, 1.0),
        );
        p.with_clip_rect(strip)
            .galley_with_override_text_color(at, text.clone(), color);
    }
}

/// ```text
///      HEROES III
/// <> MIGHT AND MAGIC <>
///      HD EDITION
/// ```
fn wordmark(p: &Painter, area: Rect, preset: Preset) {
    let width = area.width().min(area.height() * 1.9);
    let center = area.center();
    let top = Rect::from_center_size(center - vec2(0.0, width * 0.12), vec2(width, width * 0.21));
    lettering(
        p,
        top,
        "HEROES III",
        width * 0.18,
        &[
            0xb47c24, 0xffe98a, 0xfffbcd, 0xefc34e, 0xf3da91, 0xfffaeb, 0xdcdde1, 0xbbb9b0,
        ],
    );
    let line = center + vec2(0.0, width * 0.015);
    let size = title(width * 0.05);
    let words = "OF MIGHT AND MAGIC";
    let letters = p.text(line, Align2::CENTER_CENTER, words, size, IVORY);
    for side in [-1.0, 1.0] {
        let end = line + vec2(side * width * 0.47, 0.0);
        let start = line + vec2(side * (letters.width() * 0.5 + 6.0), 0.0);
        p.line_segment([start, end], (1.5, GOLD));
        diamond(p, end, 3.7, GOLD);
        diamond(p, end, 1.8, SHADE);
    }
    let words = match preset {
        Preset::Complete => "COMPLETE",
        Preset::Hd => "HD EDITION",
        Preset::HdPlus => "HD+ EDITION",
    };
    let bottom =
        Rect::from_center_size(center + vec2(0.0, width * 0.115), vec2(width, width * 0.13));
    lettering(
        p,
        bottom,
        words,
        width * 0.1,
        &[0xb1935e, 0xfff6d5, 0xffe9ad, 0xdcb570, 0xc89248],
    );
}

/// A soft blue glow behind the mark fades to black near Play.
/// +---------+
/// |    @    |
/// |    .    |
/// |   Play  |
/// +---------+
fn glow(p: &Painter, rect: Rect) {
    const COLS: u32 = 16;
    const ROWS: u32 = 32;
    let mut mesh = egui::Mesh::default();
    let center = rect.center_top() + vec2(0.0, rect.height() * 0.25);
    for j in 0..=ROWS {
        for i in 0..=COLS {
            let at = rect.left_top()
                + rect.size() * vec2(i as f32 / COLS as f32, j as f32 / ROWS as f32);
            let d = ((at - center).length() / (rect.height() * 0.75)).clamp(0.0, 1.0);
            let blue = rgb(0x1b2a63).lerp_to_gamma(rgb(0x060505), (d * 1.04).min(1.0).powf(1.12));
            mesh.colored_vertex(at, blue);
            if i < COLS && j < ROWS {
                let v = j * (COLS + 1) + i;
                let next = v + COLS + 1;
                mesh.add_triangle(v, v + 1, next);
                mesh.add_triangle(v + 1, next + 1, next);
            }
        }
    }
    p.add(mesh);
}

fn sidebar(ui: &mut Ui, rect: Rect, view: &View) -> Option<Action> {
    let p = ui.painter_at(rect);
    glow(&p, rect);
    let center = rect.center_top();
    let heading =
        Rect::from_center_size(center + vec2(0.75, 50.0), vec2(rect.width() - 24.0, 40.0));
    lettering(
        &p,
        heading,
        view.preset.title(),
        36.0,
        &[0xb47c24, 0xffe98a, 0xfffbcd, 0xefc34e, 0xc89248],
    );
    let size = (rect.width() * 0.8).min(rect.height() * 0.36);
    let mark = Rect::from_center_size(center + vec2(0.5, 80.0 + size * 0.5), Vec2::splat(size));
    view.preset.mark(&p, mark);

    let width = 203.0_f32.min(rect.width() - 24.0);
    let x = (rect.center().x - width * 0.5).round();
    let play = Rect::from_min_size(pos2(x, rect.bottom() - 62.0), vec2(width, 44.0));
    let status = rect
        .with_min_y(play.top() - 34.0)
        .with_max_y(play.top() - 4.0);
    let action = view.launch.status(&mut region(ui, status, Align::Center));
    let mut buttons = region(ui, play, Align::Min);
    buttons.set_clip_rect(rect);
    view.launch
        .button(&mut buttons, play.size(), view.preset)
        .or(action)
}

/// | | Heading
/// | Body text wraps inside the rules, even in a narrow window.
fn note(ui: &mut Ui, heading: &str, body: &str) {
    let line = (1.3, Color32::from_gray(221));
    let frame = egui::Frame::NONE.inner_margin(egui::Margin::symmetric(6, 4));
    let area = frame
        .show(ui, |ui| {
            ui.spacing_mut().item_spacing.y = 1.0;
            let label = egui::Frame::NONE
                .inner_margin(egui::Margin::symmetric(5, 2))
                .show(ui, |ui| ui.colored_label(IVORY, heading))
                .response
                .rect;
            ui.painter()
                .vline(label.left() + 0.5, label.y_range(), line);
            ui.label(body);
        })
        .response
        .rect;
    ui.painter().vline(area.left() + 0.5, area.y_range(), line);
}

impl Topic {
    /// +---------+---------------------------------+
    /// |  title  |                  +-----------+  |
    /// |         |    HEROES III    |  plan of  |  |
    /// |  mark   |                  |  screen   |  |
    /// |         |                  +-----------+  |
    /// |         | +--------+--------------------+ |
    /// |  Play   | | topics | details            | |
    /// |         | +--------+--------------------+ |
    /// +---------+---------------------------------+
    pub fn show(&mut self, ui: &mut Ui, view: &View) -> Option<Action> {
        let frame = ui.max_rect();
        let area = frame
            .shrink2(vec2(3.0, 0.0))
            .with_max_y(frame.bottom() - 3.0);
        let split = area.left() + (area.width() * 0.265).round().clamp(210.0, 380.0);
        let mut action = sidebar(ui, area.with_max_x(split), view);
        for (i, color) in [0x6a5434, 0xe4c680, 0x8c7046].into_iter().enumerate() {
            ui.painter()
                .vline(split + 0.5 + i as f32, area.y_range(), (1.0, rgb(color)));
        }
        let scene = area.with_min_x(split + 3.0);
        let p = ui.painter_at(scene);
        gradient(&p, scene, rgb(0x2f2417), rgb(0x0f0b08));
        let notes = scene
            .shrink(10.0)
            .with_min_y(scene.center().y.floor() + 4.0);
        let upper = scene.with_max_y(notes.top()).shrink2(vec2(14.0, 10.0));
        let half = upper.left() + upper.width() * 0.43;
        wordmark(&p, upper.with_max_x(half - 8.0), view.preset);
        self.plan(&p, upper.with_min_x(half + 8.0), view);
        action = self.notebook(ui, notes, view).or(action);
        action
    }

    fn plan(&self, p: &Painter, area: Rect, view: &View) {
        let screen = match (view.preset, view.player) {
            (Preset::Hd | Preset::HdPlus, Some(player)) => player.screen(),
            _ => Screen::Original,
        };
        let size = art::size_on(screen, view.monitor);
        art::plan(p, area, size, &size.to_string());
    }

    fn notebook(&mut self, ui: &mut Ui, rect: Rect, view: &View) -> Option<Action> {
        let p = ui.painter_at(rect);
        p.rect_filled(rect, 5, Color32::from_rgba_unmultiplied(8, 3, 1, 242));
        p.rect_stroke(rect, 5, (1.0, RIM), egui::StrokeKind::Inside);
        p.rect_stroke(
            rect.shrink(1.0),
            4,
            (1.0, RIM_SHADOW),
            egui::StrokeKind::Inside,
        );
        let x = rect.left() + (rect.width() * 0.24).round().clamp(118.0, 200.0);
        p.vline(x, rect.y_range(), (1.0, RIM));
        let left = rect.with_max_x(x).shrink2(vec2(9.0, 1.0));
        let mut topics = region(ui, left, Align::Center);
        topics.spacing_mut().item_spacing.y = 0.0;
        for (topic, label) in [
            (Self::Overview, "Overview"),
            (Self::Settings, "Settings"),
            (Self::Saves, "Saved games"),
            (Self::Files, "File check"),
        ] {
            let response = theme::button(&mut topics, vec2(left.width(), 26.0), label);
            let row = response.rect;
            let selected = *self == topic;
            if response.hovered() || response.has_focus() {
                p.rect_filled(row, 2, Color32::from_white_alpha(25));
            } else if selected {
                p.rect_filled(row, 0, Color32::BLACK);
            }
            p.text(
                row.center(),
                Align2::CENTER_CENTER,
                label,
                roman(14.5),
                if selected {
                    rgb(0xffd700)
                } else {
                    Color32::WHITE
                },
            );
            p.hline(row.x_range(), row.bottom(), (1.0, RIM));
            if response.clicked() {
                *self = topic;
            }
        }
        let inner = rect.with_min_x(x).shrink2(vec2(10.0, 8.0));
        let mut info = region(ui, inner, Align::Min);
        info.spacing_mut().item_spacing.y = 4.0;
        info.style_mut()
            .text_styles
            .insert(egui::TextStyle::Body, roman(15.0));
        ScrollArea::vertical()
            .auto_shrink([false, false])
            .id_salt(("info", *self as u8))
            .show(&mut info, |ui| match self {
                Self::Overview => overview(ui, view),
                Self::Settings => settings(ui, view),
                Self::Saves => {
                    saves(ui, view);
                    None
                }
                Self::Files => {
                    view.setup.summary(ui);
                    None
                }
            })
            .inner
    }
}

fn overview(ui: &mut Ui, view: &View) -> Option<Action> {
    note(ui, view.preset.title(), view.preset.description());
    ui.add_space(4.0);
    if let Launch::Review(problems) = view.launch {
        if let Some(problem) = problems.first() {
            ui.colored_label(ALERT, problem);
        }
        return None;
    }
    if view.player.is_none() {
        note(
            ui,
            "Without the HD mod",
            "No _HD3_Data folder was found, so the game runs as plain Complete. HD's pictures, texts and templates come from the HD mod, which you install yourself.",
        );
        return tool(ui, "Choose the folder")
            .clicked()
            .then_some(Action::Open(Page::Installation));
    }
    let keys = match view.preset {
        Preset::Complete => "F4 switches between a window and full screen.",
        Preset::Hd | Preset::HdPlus => {
            "F4 switches between a window and full screen. F5 opens a menu on the map and System Options in the main menu."
        }
    };
    note(ui, "In the game", keys);
    None
}

fn settings(ui: &mut Ui, view: &View) -> Option<Action> {
    let Some(player) = view.player.filter(|_| view.preset != Preset::Complete) else {
        ui.label("Complete has its own settings only, in System Options.");
        return None;
    };
    let mode = player.mode();
    let size = art::size_on(player.screen(), view.monitor);
    let screen = match player.screen() {
        Screen::Automatic => format!("{size}, from this monitor"),
        Screen::Original => format!("{size}, the original layout"),
        Screen::Fixed(_) => size.to_string(),
    };
    let full = if player.is_on(&crate::options::FULL_SCREEN) {
        "Full screen"
    } else {
        "Window"
    };
    let filter = mode.filter().map(|filter| {
        let name = filter.kind.name(player.number(filter));
        ("Filter", name)
    });
    let rows = [
        ("Screen", screen),
        ("Shown with", crate::options::MODE.kind.name(mode.number())),
        ("Starts in", full.into()),
    ];
    egui::Grid::new("settings")
        .num_columns(2)
        .spacing(vec2(24.0, 4.0))
        .show(ui, |ui| {
            for (name, value) in rows.into_iter().chain(filter) {
                ui.colored_label(MUTED, name);
                ui.label(value);
                ui.end_row();
            }
        });
    ui.add_space(6.0);
    tool(ui, "Change")
        .clicked()
        .then_some(Action::Open(Page::Screen))
}

fn saves(ui: &mut Ui, view: &View) {
    let Some(complete) = view.setup.installation.complete.ready() else {
        ui.label("The game keeps its saved games in the folder of Heroes III Complete.");
        return;
    };
    let path = complete.folder.join("Games");
    ui.label("The game keeps its saved games in the installed game's folder, like the original.");
    let path = path.display().to_string();
    ui.label(RichText::new(&path).monospace().color(GOLD));
    if tool(ui, "Copy the path").clicked() {
        ui.ctx().copy_text(path);
    }
    ui.label("Complete opens saves of all three editions. HD+ lists only saves of the current version of the game.");
}
