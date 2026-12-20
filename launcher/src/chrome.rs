//! Window controls, preset tabs and launch commands.
use crate::{
    art,
    catalog::Preset,
    home,
    profiles::Settings,
    setup::Setup,
    theme::{self, *},
};
use eframe::egui::{
    self, Align, Align2, Color32, ComboBox, Context, CursorIcon, Frame, Layout, Rect,
    ResizeDirection, RichText, Sense, Shape, TopBottomPanel, Ui, Vec2, ViewportCommand, vec2,
};

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum Page {
    #[default]
    Game,
    Profiles,
    Scripts,
    Installation,
}

#[derive(Clone, Copy)]
pub enum Action {
    Open(Page),
    Select(usize),
    Preset(Preset),
    Copy,
    Rename,
    Play,
}

fn maximize(ctx: &Context) {
    let full = ctx.input(|i| i.viewport().maximized.unwrap_or(false));
    ctx.send_viewport_cmd(ViewportCommand::Maximized(!full));
}

/// A narrow border keeps all eight native resize handles on an undecorated window.
/// +---------+
/// |         |
/// +---------+
fn resize(ctx: &Context) {
    let Some(pos) = ctx.input(|i| i.pointer.hover_pos()) else {
        return;
    };
    let r = ctx.content_rect().shrink(4.0);
    if r.contains(pos) || ctx.input(|i| i.viewport().maximized.unwrap_or(false)) {
        return;
    }
    let (direction, cursor) = match (
        pos.x < r.left(),
        pos.x > r.right(),
        pos.y < r.top(),
        pos.y > r.bottom(),
    ) {
        (true, _, true, _) => (ResizeDirection::NorthWest, CursorIcon::ResizeNwSe),
        (true, _, _, true) => (ResizeDirection::SouthWest, CursorIcon::ResizeNeSw),
        (_, true, true, _) => (ResizeDirection::NorthEast, CursorIcon::ResizeNeSw),
        (_, true, _, true) => (ResizeDirection::SouthEast, CursorIcon::ResizeNwSe),
        (true, ..) => (ResizeDirection::West, CursorIcon::ResizeHorizontal),
        (_, true, ..) => (ResizeDirection::East, CursorIcon::ResizeHorizontal),
        (_, _, true, _) => (ResizeDirection::North, CursorIcon::ResizeVertical),
        _ => (ResizeDirection::South, CursorIcon::ResizeVertical),
    };
    ctx.set_cursor_icon(cursor);
    if ctx.input(|i| i.pointer.primary_pressed()) {
        ctx.send_viewport_cmd(ViewportCommand::BeginResize(direction));
    }
}

pub fn title_bar(ctx: &Context, page: Option<Page>) -> Option<Action> {
    let mut action = None;
    resize(ctx);
    TopBottomPanel::top("title")
        .exact_height(35.0)
        .frame(Frame::NONE.fill(Color32::BLACK))
        .show(ctx, |ui| {
            let frame = ui.max_rect();
            border(ui.painter(), frame, BRASS);
            let area = frame.shrink2(vec2(5.0, 4.0));
            let region = area
                .with_min_x(area.left() + 94.0)
                .with_max_x(area.right() - 112.0);
            let drag = ui.interact(region, ui.id().with("drag"), Sense::click_and_drag());
            if drag.double_clicked() {
                maximize(ctx);
            } else if drag.drag_started() {
                ctx.send_viewport_cmd(ViewportCommand::StartDrag);
            }
            ui.painter().text(
                frame.center(),
                Align2::CENTER_CENTER,
                "ERA Launcher",
                roman(21.0),
                TEXT,
            );
            ui.scope_builder(egui::UiBuilder::new().max_rect(area), |ui| {
                ui.spacing_mut().interact_size.y = area.height();
                ui.spacing_mut().button_padding = vec2(8.0, 2.0);
                ui.visuals_mut().widgets.inactive.weak_bg_fill = Color32::TRANSPARENT;
                ui.visuals_mut().widgets.inactive.bg_stroke = egui::Stroke::NONE;
                ui.horizontal(|ui| {
                    ui.menu_button(RichText::new("Menu  ≡").font(roman(17.0)), |ui| {
                        ui.set_min_width(155.0);
                        if let Some(page) = page {
                            for (target, label) in [
                                (Page::Game, "Home"),
                                (Page::Profiles, "Profiles"),
                                (Page::Scripts, "Script options"),
                                (Page::Installation, "Installation"),
                            ] {
                                if ui.selectable_label(page == target, label).clicked() {
                                    action = Some(Action::Open(target));
                                    ui.close();
                                }
                            }
                            ui.separator();
                            for (label, cmd) in [
                                ("Duplicate profile", Action::Copy),
                                ("Rename profile", Action::Rename),
                            ] {
                                if ui.button(label).clicked() {
                                    action = Some(cmd);
                                    ui.close();
                                }
                            }
                            ui.separator();
                        }
                        if ui.button("Exit").clicked() {
                            ctx.send_viewport_cmd(ViewportCommand::Close);
                        }
                    });
                    ui.with_layout(Layout::right_to_left(Align::Center), |ui| {
                        ui.spacing_mut().item_spacing.x = 0.0;
                        for label in ["Close", "Maximize or restore", "Minimize"] {
                            let b = theme::button(ui, vec2(36.0, area.height()), label)
                                .on_hover_text(label);
                            let p = ui.painter();
                            let hover = b.hovered() || b.has_focus();
                            if hover {
                                p.rect_filled(
                                    b.rect,
                                    2,
                                    if label == "Close" {
                                        rgb(0x9c201a)
                                    } else {
                                        rgb(0x323232)
                                    },
                                );
                            }
                            let pen = (1.7, if hover { Color32::WHITE } else { rgb(0x959595) });
                            let r = Rect::from_center_size(b.rect.center(), vec2(12.0, 10.0));
                            match label {
                                "Close" => {
                                    p.line_segment([r.left_top(), r.right_bottom()], pen);
                                    p.line_segment([r.left_bottom(), r.right_top()], pen);
                                    if b.clicked() {
                                        ctx.send_viewport_cmd(ViewportCommand::Close);
                                    }
                                }
                                "Minimize" => {
                                    p.hline(r.x_range(), r.center().y + 3.0, pen);
                                    if b.clicked() {
                                        ctx.send_viewport_cmd(ViewportCommand::Minimized(true));
                                    }
                                }
                                _ => {
                                    p.rect_stroke(r, 0, pen, egui::StrokeKind::Middle);
                                    if b.clicked() {
                                        maximize(ctx);
                                    }
                                }
                            }
                        }
                    });
                });
            });
        });
    action
}

pub fn navigation(
    ctx: &Context,
    page: Page,
    active: Option<Preset>,
    setup: &Setup,
) -> Option<Action> {
    let mut action = None;
    TopBottomPanel::top("navigation")
        .exact_height(53.0)
        .frame(Frame::NONE.fill(Color32::BLACK))
        .show(ctx, |ui| {
            let frame = ui.max_rect();
            let p = ui.painter();
            p.hline(frame.x_range(), frame.bottom() - 1.0, (1.5, BRASS));
            for x in [frame.left() + 0.5, frame.right() - 0.5] {
                p.vline(x, frame.y_range(), (1.0, BRASS));
            }
            let area = frame.shrink2(vec2(6.0, 4.0));
            ui.scope_builder(
                egui::UiBuilder::new()
                    .max_rect(area)
                    .layout(Layout::left_to_right(Align::Center)),
                |ui| {
                    ui.spacing_mut().item_spacing.x = 3.0;
                    let scale = ((area.width() - 21.0) / 786.0).clamp(0.65, 1.14);
                    for (target, label, width) in [
                        (Action::Open(Page::Profiles), "Profiles", 40.0),
                        (Action::Open(Page::Game), "Home", 68.0),
                        (Action::Preset(Preset::Vanilla), "Vanilla", 106.0),
                        (Action::Preset(Preset::WoG), "WoG", 94.0),
                        (Action::Preset(Preset::Era), "ERA", 88.0),
                        (
                            Action::Preset(Preset::AdvancedClasses),
                            "Advanced Classes",
                            193.0,
                        ),
                        (Action::Open(Page::Scripts), "Scripts", 85.0),
                        (Action::Open(Page::Installation), "Installation", 112.0),
                    ] {
                        let b = theme::button(ui, vec2(width * scale, area.height()), label);
                        let selected = match target {
                            Action::Preset(preset) => page == Page::Game && active == Some(preset),
                            Action::Open(tab) => {
                                page == tab && (page != Page::Game || active.is_none())
                            }
                            _ => false,
                        };
                        let r = b.rect;
                        let p = ui.painter_at(r);
                        let hover = b.hovered() || b.has_focus();
                        let bg = if hover {
                            rgb(0x3e3931)
                        } else if selected {
                            rgb(0x28282c)
                        } else {
                            rgb(0x171719)
                        };
                        p.rect_filled(r, 3, bg);
                        if selected || b.has_focus() {
                            p.rect_filled(
                                r.with_min_y(r.bottom() - 3.0),
                                0,
                                if selected { rgb(0x2d60fb) } else { GOLD },
                            );
                        }
                        if b.clicked() {
                            action = Some(target);
                        }
                        let mut center = r.center();
                        let mut color = if hover || selected {
                            Color32::WHITE
                        } else {
                            TEXT
                        };
                        if let Action::Preset(preset) = target {
                            let size = 32.0 * scale;
                            let rect = Rect::from_center_size(
                                r.left_center() + vec2(size * 0.5 + 6.0, -1.0),
                                Vec2::splat(size),
                            );
                            art::emblem(&p, rect, preset);
                            center.x += size * 0.5 + 2.0;
                            if let Err(why) = setup.catalog.preset(preset) {
                                color = MUTED;
                                b.on_hover_text(why);
                            } else {
                                b.on_hover_text(preset.description());
                            }
                        } else if matches!(target, Action::Open(Page::Profiles)) {
                            for i in -1..=1 {
                                for j in -1..=1 {
                                    let point = center + vec2(i as f32, j as f32) * 7.0;
                                    p.rect_filled(
                                        Rect::from_center_size(point, Vec2::splat(5.0)),
                                        1,
                                        color,
                                    );
                                }
                            }
                            b.on_hover_text("Presets and saved profiles");
                            continue;
                        }
                        p.text(
                            center,
                            Align2::CENTER_CENTER,
                            label,
                            roman(19.0 * scale),
                            color,
                        );
                    }
                },
            );
        });
    action
}

pub fn picker(ui: &mut Ui, s: &Settings, width: f32) -> Option<Action> {
    let mut next = None;
    ComboBox::from_id_salt("profile")
        .selected_text(format!(
            "{}    ·    {}",
            s.current().name,
            home::count(s.current().entries.len())
        ))
        .width(width)
        .truncate()
        .show_ui(ui, |ui| {
            for (i, p) in s.profiles().iter().enumerate() {
                if ui.selectable_label(i == s.active(), &p.name).clicked() {
                    next = Some(Action::Select(i));
                }
            }
        });
    next
}

pub enum Launch {
    Ready,
    Running(String),
    Review { label: String, details: String },
}

impl Launch {
    pub fn check(s: &Settings, setup: &Setup, playing: Option<&str>) -> Self {
        if let Some(name) = playing {
            return Self::Running(name.into());
        }
        let issues = setup.issues(&s.current().entries);
        let label = if setup.dirty(s) {
            "Check path changes".to_owned()
        } else if issues.is_empty() {
            return Self::Ready;
        } else if s.assets.as_os_str().is_empty() || s.game.as_os_str().is_empty() {
            "Choose game folders".to_owned()
        } else if issues.len() == 1 {
            "Review 1 issue".to_owned()
        } else {
            format!("Review {} issues", issues.len())
        };
        Self::Review {
            label,
            details: issues.join("\n"),
        }
    }

    pub fn status(&self, ui: &mut Ui) -> Option<Action> {
        match self {
            Self::Ready => {
                ui.colored_label(GOOD, "Files ready");
            }
            Self::Running(name) => {
                ui.add(
                    egui::Label::new(RichText::new(format!("Running {name}")).color(GOOD))
                        .truncate(),
                );
            }
            Self::Review { label, details } => {
                if ui
                    .link(RichText::new(label).color(ALERT))
                    .on_hover_text(details)
                    .clicked()
                {
                    return Some(Action::Open(Page::Installation));
                }
            }
        }
        None
    }

    pub fn button(&self, ui: &mut Ui, size: Vec2) -> Option<Action> {
        let mut action = None;
        ui.horizontal(|ui| {
            ui.spacing_mut().item_spacing.x = 0.0;
            let gear = (size.y * 0.78).round();
            let button = vec2(size.x - gear, size.y);
            let ready = matches!(self, Self::Ready);
            if ui
                .add_enabled_ui(ready, |ui| brass_button(ui, button, "Play", 24.0))
                .inner
                .clicked()
            {
                action = Some(Action::Play);
            }
            let b = brass_button(ui, vec2(gear, size.y), "", 14.0)
                .on_hover_text("Installation settings");
            b.widget_info(|| {
                egui::WidgetInfo::labeled(egui::WidgetType::Button, true, "Installation settings")
            });
            if b.clicked() {
                action = Some(Action::Open(Page::Installation));
            }
            let c = b.rect.center();
            let stroke = (1.6, SHADE);
            let points = (0..32)
                .map(|i| {
                    let v = Vec2::angled(std::f32::consts::TAU * i as f32 / 32.0);
                    c + v * if i % 4 < 2 { 8.5 } else { 6.5 }
                })
                .collect();
            ui.painter().add(Shape::closed_line(points, stroke));
            ui.painter().circle_stroke(c, 2.6, stroke);
        });
        action
    }

    pub fn footer(&self, ctx: &Context, s: &Settings) -> Option<Action> {
        let mut action = None;
        TopBottomPanel::bottom("launch")
            .exact_height(74.0)
            .frame(Frame::NONE.fill(Color32::BLACK))
            .show(ctx, |ui| {
                let frame = ui.max_rect();
                border(ui.painter(), frame, BRASS);
                let area = frame.shrink2(vec2(18.0, 12.0));
                let play = area.with_min_x(area.right() - 215.0);
                let mut fields = ui.new_child(
                    egui::UiBuilder::new()
                        .max_rect(area.with_max_x(play.left() - 18.0))
                        .layout(Layout::left_to_right(Align::Center)),
                );
                action = picker(&mut fields, s, 270.0);
                fields.with_layout(Layout::right_to_left(Align::Center), |ui| {
                    action = self.status(ui).or(action);
                });
                let mut buttons = ui.new_child(
                    egui::UiBuilder::new()
                        .max_rect(play)
                        .layout(Layout::top_down(Align::Min)),
                );
                action = self.button(&mut buttons, play.size()).or(action);
            });
        action
    }
}
