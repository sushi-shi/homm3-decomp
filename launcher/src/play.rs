//! The game screen keeps Play available while the notebook changes pages.
use crate::{
    art,
    catalog::Preset,
    chrome::{Action, Launch, Page},
    profiles::{Settings, Storage},
    setup::Setup,
    skin::Layer,
    theme::{self, *},
};
use eframe::egui::{
    self, Align, Align2, Color32, Layout, Painter, Rect, RichText, ScrollArea, Ui, UiBuilder, Vec2,
    pos2, vec2,
};

#[derive(Debug, Default, PartialEq, Eq, Clone, Copy)]
pub enum Topic {
    #[default]
    Overview,
    Order,
    Saves,
    Files,
    Hidden,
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

/// Fit the two lines of type over the sky, with the metallic highlight
/// drawn in strips so the title stays sharp at any display scale.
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

fn wordmark(p: &Painter, scene: Rect, preset: Option<Preset>) {
    let width = (scene.width() * 0.49).min(scene.height() * 0.72);
    let at = scene.left_top() + vec2(width * 0.08, width * 0.036);
    let top = Rect::from_min_size(at, vec2(width, width * 0.21));
    lettering(
        p,
        top,
        "HEROES III",
        width * 0.192,
        &[
            0xb47c24, 0xffe98a, 0xfffbcd, 0xefc34e, 0xf3da91, 0xfffaeb, 0xdcdde1, 0xbbb9b0,
        ],
    );
    let line = top.center_bottom() + vec2(0.0, 1.0);
    let subtitle = "OF MIGHT AND MAGIC";
    let size = title(width * 0.044);
    p.text(
        line + vec2(1.0, 2.0),
        Align2::CENTER_CENTER,
        subtitle,
        size.clone(),
        SHADE,
    );
    let letters = p.text(line, Align2::CENTER_CENTER, subtitle, size, IVORY);
    for side in [-1.0, 1.0] {
        let end = line + vec2(side * width * 0.47, 0.0);
        let start = line + vec2(side * (letters.width() * 0.5 + 6.0), 0.0);
        p.line_segment([start, end], (1.5, GOLD));
        diamond(p, end, 3.7, GOLD);
        diamond(p, end, 1.8, SHADE);
    }
    let caption = match preset {
        Some(Preset::Vanilla) => "COMPLETE EDITION",
        Some(Preset::WoG) => "IN THE WAKE OF GODS",
        Some(Preset::AdvancedClasses) => "ADVANCED CLASSES",
        Some(Preset::Era | Preset::Released) | None => "ERA PROJECT",
    };
    let bottom = Rect::from_min_size(
        top.left_bottom() + vec2(0.0, width * 0.03),
        vec2(width, width * 0.13),
    );
    lettering(
        p,
        bottom,
        caption,
        width * 0.097,
        &[0xb1935e, 0xfff6d5, 0xffe9ad, 0xdcb570, 0xc89248],
    );
}

/// A soft radial blue glow behind the crest fades to black near Play.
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
            let blue = rgb(0x1522b7).lerp_to_gamma(rgb(0x000505), (d * 1.04).min(1.0).powf(1.12));
            let color = blue.lerp_to_gamma(rgb(0x0c0606), ((d - 0.8) * 5.0).clamp(0.0, 1.0));
            mesh.colored_vertex(at, color);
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

pub fn emblem(p: &Painter, badge: Rect, preset: Option<Preset>) {
    if !preset.is_some_and(|preset| Layer::Emblem(preset).paint(p, badge)) {
        art::emblem(p, badge, preset.unwrap_or(Preset::Era));
    }
}

fn sidebar(
    ui: &mut Ui,
    rect: Rect,
    preset: Option<Preset>,
    settings: &Settings,
    launch: &Launch,
) -> Option<Action> {
    let p = ui.painter_at(rect);
    glow(&p, rect);
    let center = rect.center_top();
    let name = preset.map_or("Custom", Preset::title);
    let title_box =
        Rect::from_center_size(center + vec2(0.75, 50.0), vec2(rect.width() - 24.0, 29.0));
    if !preset.is_some_and(|preset| Layer::Title(preset).paint(&p, title_box)) {
        lettering(
            &p,
            title_box,
            name,
            34.0,
            &[0x601000, 0x7d1b09, 0xbc3510, 0xe59a42, 0x944516],
        );
    }
    let size = (rect.width() * 0.654).min(rect.height() * 0.34);
    let badge = Rect::from_center_size(center + vec2(0.5, 73.0 + size * 0.5), Vec2::splat(size));
    emblem(&p, badge, preset);
    if preset.is_none() {
        let center = badge.right_bottom() - vec2(15.0, 15.0);
        p.circle_filled(center, 27.0, SHADE);
        art::crest(&p, center);
    }

    let width = 203.0_f32.min(rect.width() - 24.0);
    let x = (rect.center().x - width * 0.5).round();
    let play = Rect::from_min_size(pos2(x, rect.bottom() - 62.0), vec2(width, 44.0));
    let mut action = None;
    if !matches!(launch, Launch::Ready) {
        let options = rect
            .with_min_y(play.top() - 34.0)
            .with_max_y(play.top() - 4.0);
        let mut fields = region(ui, options, Align::Center);
        action = launch.status(&mut fields);
    }
    let mut buttons = region(ui, play, Align::Min);
    buttons.set_clip_rect(rect);
    launch
        .button(&mut buttons, play.size(), settings)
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
    /// |         |   title                 toggle  |
    /// | emblem  |                                 |
    /// |         |                      +--------+ |
    /// |         | +--------+---------+ | tools  | |
    /// | profile | | topics | details | +--------+ |
    /// |  Play   | +--------+---------+            |
    /// +---------+---------------------------------+
    pub fn show(
        &mut self,
        ui: &mut Ui,
        preset: Option<Preset>,
        launch: &Launch,
        settings: &Settings,
        setup: &Setup,
        storage: &Storage,
    ) -> Option<Action> {
        let frame = ui.max_rect();
        let area = frame
            .shrink2(vec2(3.0, 0.0))
            .with_max_y(frame.bottom() - 3.0);
        let split = area.left() + (area.width() * 0.265).round().clamp(210.0, 380.0);
        let mut action = sidebar(ui, area.with_max_x(split), preset, settings, launch);
        for (i, color) in [0x6a5434, 0xe4c680, 0x8c7046].into_iter().enumerate() {
            ui.painter()
                .vline(split + 0.5 + i as f32, area.y_range(), (1.0, rgb(color)));
        }
        let scene = area.with_min_x(split + 3.0);
        let p = ui.painter_at(scene);
        if !Layer::Background(preset.unwrap_or(Preset::Era)).paint(&p, scene) {
            art::citadel(&p, scene);
            wordmark(&p, scene, preset);
        }
        let x = scene.right() - 74.5;
        let r = Rect::from_center_size(pos2(x, scene.top() + 55.0), vec2(89.0, 22.0));
        let mut toggle = region(ui, r, Align::Center);
        toggle.set_clip_rect(scene);
        let hidden = *self == Self::Hidden;
        let (arrow, hint) = if hidden {
            (Brass::ShowInfo, "Show profile information")
        } else {
            (Brass::HideInfo, "Hide profile information")
        };
        let button = brass_button(&mut toggle, r.size(), hint, arrow)
            .on_hover_text(format!("{hint} (Alt+I)"));
        let shortcut = ui.memory(|m| m.top_modal_layer().is_none())
            && ui.input_mut(|input| input.consume_key(egui::Modifiers::ALT, egui::Key::I));
        if button.clicked() || shortcut {
            *self = if hidden { Self::Overview } else { Self::Hidden };
        }
        let tools = Rect::from_min_max(
            pos2(x - 53.5, scene.top() + 111.0),
            pos2(x + 53.5, scene.bottom()),
        );
        let mut buttons = region(ui, tools, Align::Center);
        buttons.set_clip_rect(scene);
        buttons.spacing_mut().item_spacing.y = 9.0;
        for (command, label, tip) in [
            (
                Action::Open(Page::Scripts),
                "Mod Manager",
                "Choose scripts, change their settings and adjust load order",
            ),
            (
                Action::Open(Page::Profiles),
                "Profiles",
                "Presets and profiles with separate saves",
            ),
            (
                Action::Copy,
                "Duplicate",
                "Copy this profile to a fresh save folder",
            ),
            (
                Action::Rename,
                "Rename",
                "Rename this profile and keep its saves",
            ),
            (
                Action::Open(Page::Installation),
                "Installation",
                "Check game files and folders",
            ),
        ] {
            let (width, kind) = if matches!(command, Action::Open(Page::Scripts)) {
                (107.0, Brass::Manager)
            } else {
                (89.0, Brass::Tool)
            };
            if brass_button(&mut buttons, vec2(width, 28.0), label, kind)
                .on_hover_text(tip)
                .clicked()
            {
                action = Some(command);
            }
        }
        if !hidden {
            let notebook = scene
                .shrink(10.0)
                .with_max_x(scene.right() - 158.0)
                .with_min_y(scene.center().y.floor() - 10.0);
            self.notebook(ui, notebook, preset, settings, setup, storage);
        }
        action
    }

    fn notebook(
        &mut self,
        ui: &mut Ui,
        rect: Rect,
        preset: Option<Preset>,
        settings: &Settings,
        setup: &Setup,
        storage: &Storage,
    ) {
        let p = ui.painter_at(rect);
        p.rect_filled(rect, 5, Color32::from_rgba_unmultiplied(8, 3, 1, 242));
        let line = RIM;
        let dim = RIM_SHADOW;
        p.rect_stroke(rect, 5, (1.0, line), egui::StrokeKind::Inside);
        p.rect_stroke(rect.shrink(1.0), 4, (1.0, dim), egui::StrokeKind::Inside);
        let x = rect.left() + (rect.width() * 0.312).round().clamp(122.0, 235.0);
        p.vline(x, rect.y_range(), (1.0, line));
        let left = rect.with_max_x(x).shrink2(vec2(9.0, 1.0));
        let mut topics = region(ui, left, Align::Center);
        topics.spacing_mut().item_spacing.y = 0.0;
        let items = [
            (Self::Overview, "Overview"),
            (
                Self::Order,
                if setup.catalog.is_rules() {
                    "Rules"
                } else {
                    "Load order"
                },
            ),
            (Self::Saves, "Save games"),
            (Self::Files, "File check"),
        ];
        for (topic, label) in items {
            let response = theme::button(&mut topics, vec2(left.width(), 22.0), label);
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
                sans(11.5),
                if selected {
                    rgb(0xffd700)
                } else {
                    Color32::WHITE
                },
            );
            p.hline(row.x_range(), row.bottom(), (1.0, line));
            if response.clicked() {
                *self = topic;
            }
        }
        let body = rect.with_min_x(x - 1.0).shrink2(vec2(8.5, 1.0));
        let heading = match self {
            Self::Overview => "Profile information",
            Self::Order if setup.catalog.is_rules() => "Enabled rules",
            Self::Order => "Script order at launch",
            Self::Saves => "Profile saves",
            Self::Files => "Installation check",
            Self::Hidden => return,
        };
        let head = body.with_max_y(body.top() + 22.0);
        p.text(
            head.center(),
            Align2::CENTER_CENTER,
            heading,
            roman(14.5),
            Color32::WHITE,
        );
        p.hline(head.x_range(), head.bottom(), (1.0, line));
        let bottom = body.bottom() - 19.0;
        p.hline(body.x_range(), bottom, (1.0, line));
        let current = settings.current();
        let order = setup.catalog.load_order(&current.entries);
        let caption = if setup.catalog.scripts.is_empty() {
            "Script pack unavailable".to_owned()
        } else if order.len() != current.entries.len() {
            format!(
                "{} of {} selected scripts active",
                order.len(),
                current.entries.len()
            )
        } else {
            format!(
                "{} of {} scripts enabled",
                order.len(),
                setup.catalog.scripts.len()
            )
        };
        p.text(
            body.right_bottom() - vec2(0.0, 3.0),
            Align2::RIGHT_BOTTOM,
            caption,
            roman(11.0),
            Color32::WHITE,
        );
        let inner = body
            .with_min_y(head.bottom() + 5.0)
            .with_max_y(bottom - 6.0);
        let mut info = region(ui, inner, Align::Min);
        info.spacing_mut().item_spacing.y = 4.0;
        info.style_mut()
            .text_styles
            .insert(egui::TextStyle::Body, roman(14.5));
        ScrollArea::vertical().auto_shrink([false, false])
            .id_salt(("info", *self as u8, settings.active())).show(&mut info, |ui| {
            match self {
                Self::Overview => {
                    let description = preset.map_or(
                        "This profile uses your own selection of scripts and settings.",
                        |p| setup.catalog.describe(p));
                    note(ui, &current.name, description);
                    ui.add_space(6.0);
                    if setup.dirty(settings) {
                        ui.colored_label(ALERT, "Apply your changes on the Installation page.");
                    } else if let Some(problem) = setup.issues(current).first() {
                        ui.colored_label(ALERT, problem);
                    } else {
                        let tips = setup.advice(current);
                        if let Some(first) = tips.first() {
                            ui.colored_label(GOLD, first);
                            if tips.len() > 1 {
                                ui.colored_label(GOLD, format!("See File check for all {} notes.", tips.len()));
                            }
                        }
                        let advice = if setup.catalog.is_rules() {
                            "Choose rules in Mod Manager. The order of selection has no effect. Use the same rule pack to resume a save."
                        } else if current.is_era() && current.entries.is_empty() {
                            "ERA is active with no scripts. Use WoG Options in the game or choose scripts in Mod Manager."
                        } else if current.entries.is_empty() {
                            "Choose a preset above or open Mod Manager to enable scripts."
                        } else {
                            "Scripts run in single player and hot seat games. Network games use the base rules."
                        };
                        note(ui, "Before you play", &format!("{advice}\nDuplicate this profile before changing rules for a new campaign."));
                    }
                }
                Self::Order => {
                    if current.entries.is_empty() {
                        ui.label("No scripts enabled. Make a selection in Mod Manager.");
                    }
                    if order.len() < current.entries.len() {
                        ui.colored_label(GOLD, "Some selections are inactive. See File check for details.");
                    }
                    for (n, script) in order.iter().enumerate() {
                        ui.label(format!("{:02}   {}", n + 1, script.title));
                    }
                }
                Self::Saves => {
                    let path = storage.profile_dir(current).join("Games");
                    ui.label("The game keeps saves for this profile in this folder.");
                    ui.label(RichText::new(path.display().to_string()).monospace().color(GOLD));
                    if tool(ui, "Copy save path").clicked() {
                        ui.ctx().copy_text(path.display().to_string());
                    }
                    ui.label("Keep the same script settings and archives when continuing a saved game.");
                }
                Self::Files => setup.summary(ui, current),
                Self::Hidden => {}
            }
        });
    }
}
