//! The window's own frame, the tabs and the launch controls.
use crate::{
    preset::Preset,
    theme::{self, *},
};
use eframe::egui::{
    self, Align, Align2, Color32, Context, CursorIcon, Frame, Layout, Rect, ResizeDirection,
    RichText, Sense, Shape, TopBottomPanel, Ui, Vec2, ViewportCommand, vec2,
};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Page {
    Home,
    Screen,
    Interface,
    Colours,
    Installation,
}

impl Page {
    /// The pages behind the editions, in the order of the tabs.
    const SETTINGS: [Self; 4] = [
        Self::Screen,
        Self::Interface,
        Self::Colours,
        Self::Installation,
    ];

    pub fn title(self) -> &'static str {
        match self {
            Self::Home => "Home",
            Self::Screen => "Screen",
            Self::Interface => "Interface",
            Self::Colours => "Colours",
            Self::Installation => "Installation",
        }
    }
}

#[derive(Clone, Copy, PartialEq, Eq)]
pub enum Action {
    Open(Page),
    Choose(Preset),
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

/// The page is absent while the launcher's own folder cannot be opened.
pub fn title_bar(ctx: &Context, page: Option<Page>) -> Option<Action> {
    let mut action = None;
    resize(ctx);
    let border = ctx.layer_painter(egui::LayerId::new(
        egui::Order::Foreground,
        egui::Id::new("frame"),
    ));
    for (i, color) in [0x67582f, 0xcdbf9c, 0x645a3f].into_iter().enumerate() {
        border.rect_stroke(
            ctx.content_rect().shrink(i as f32),
            0,
            (1.0, rgb(color)),
            egui::StrokeKind::Inside,
        );
    }
    TopBottomPanel::top("title")
        .exact_height(31.0)
        .frame(Frame::NONE.fill(Color32::BLACK))
        .show(ctx, |ui| {
            let frame = ui.max_rect();
            ui.painter()
                .hline(frame.x_range(), frame.bottom() - 1.5, (1.0, rgb(0xc0b9a9)));
            ui.painter()
                .hline(frame.x_range(), frame.bottom() - 0.5, (1.0, rgb(0x776f5a)));
            let area = frame
                .shrink2(vec2(4.0, 3.0))
                .with_max_x(frame.right() - 3.0);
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
                frame.center() + vec2(0.0, 1.5),
                Align2::CENTER_CENTER,
                "Heroes III HD Launcher",
                roman(17.5),
                TEXT,
            );
            ui.scope_builder(egui::UiBuilder::new().max_rect(area), |ui| {
                ui.spacing_mut().interact_size.y = area.height();
                ui.spacing_mut().button_padding = vec2(8.0, 2.0);
                ui.visuals_mut().widgets.inactive.weak_bg_fill = Color32::TRANSPARENT;
                ui.visuals_mut().widgets.inactive.bg_stroke = egui::Stroke::NONE;
                ui.horizontal(|ui| {
                    ui.menu_button(RichText::new("Menu  ≡").font(roman(14.5)), |ui| {
                        ui.set_min_width(190.0);
                        if let Some(page) = page {
                            for target in [Page::Home].into_iter().chain(Page::SETTINGS) {
                                if ui
                                    .selectable_label(page == target, target.title())
                                    .clicked()
                                {
                                    action = Some(Action::Open(target));
                                    ui.close();
                                }
                            }
                            ui.separator();
                        }
                        ui.label(
                            RichText::new(concat!(
                                "HD Launcher ",
                                env!("CARGO_PKG_VERSION"),
                                " · Rust"
                            ))
                            .small()
                            .color(MUTED),
                        );
                        if ui.button("Exit").clicked() {
                            ctx.send_viewport_cmd(ViewportCommand::Close);
                        }
                    });
                    ui.with_layout(Layout::right_to_left(Align::Center), |ui| {
                        ui.spacing_mut().item_spacing.x = 0.0;
                        window_buttons(ui, area.height());
                    });
                });
            });
        });
    action
}

fn window_buttons(ui: &mut Ui, height: f32) {
    for label in ["Close", "Maximize or restore", "Minimize"] {
        let b = theme::button(ui, vec2(33.5, height), label).on_hover_text(label);
        let p = ui.painter();
        let ctx = ui.ctx();
        let hover = b.hovered() || b.has_focus();
        if hover {
            let fill = if label == "Close" { 0x9c201a } else { 0x323232 };
            p.rect_filled(b.rect, 2, rgb(fill));
        }
        let pen = (1.3, if hover { Color32::WHITE } else { rgb(0x686868) });
        let r = Rect::from_center_size(b.rect.center(), vec2(11.0, 9.0));
        match label {
            "Close" => {
                p.line_segment([r.left_top(), r.right_bottom()], pen);
                p.line_segment([r.left_bottom(), r.right_top()], pen);
                if b.clicked() {
                    ctx.send_viewport_cmd(ViewportCommand::Close);
                }
            }
            "Minimize" => {
                p.hline(r.x_range(), r.center().y, pen);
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
}

/// [Home]   [Complete|HD|HD+]   [Screen|Interface|Colours|Installation]
pub fn navigation(ctx: &Context, page: Page, active: Preset, has_data: bool) -> Option<Action> {
    let mut action = None;
    TopBottomPanel::top("navigation")
        .exact_height(48.0)
        .frame(Frame::NONE.fill(Color32::BLACK))
        .show(ctx, |ui| {
            let frame = ui.max_rect();
            for (i, color) in [0x685e43, 0xb9af96, 0x423628].into_iter().enumerate() {
                ui.painter().hline(
                    frame.x_range(),
                    frame.bottom() - 2.5 + i as f32,
                    (1.0, rgb(color)),
                );
            }
            let area = frame
                .shrink2(vec2(8.0, 2.0))
                .with_max_y(frame.bottom() - 5.0);
            let mut tabs = ui.new_child(
                egui::UiBuilder::new()
                    .max_rect(area)
                    .layout(Layout::left_to_right(Align::Center)),
            );
            tabs.spacing_mut().item_spacing.x = 0.0;
            if tab(
                &mut tabs,
                "Home",
                62.0,
                Side::Alone,
                page == Page::Home,
                None,
            )
            .clicked()
            {
                action = Some(Action::Open(Page::Home));
            }
            tabs.add_space(9.0);
            for preset in Preset::ALL {
                let tip = if preset == Preset::Complete || has_data {
                    preset.description()
                } else {
                    "It needs the HD mod. Choose its folder under Installation."
                };
                let chosen = preset == active;
                let side = Side::of(preset, &Preset::ALL);
                let width = if preset == Preset::Complete {
                    118.0
                } else {
                    88.0
                };
                if tab(&mut tabs, preset.title(), width, side, chosen, Some(preset))
                    .on_hover_text(tip)
                    .clicked()
                {
                    action = Some(Action::Choose(preset));
                }
            }
            tabs.add_space(9.0);
            for target in Page::SETTINGS {
                let side = Side::of(target, &Page::SETTINGS);
                if tab(&mut tabs, target.title(), 100.0, side, page == target, None).clicked() {
                    action = Some(Action::Open(target));
                }
            }
        });
    action
}

/// The place of a tab in its row, which decides the round corners.
#[derive(Clone, Copy)]
enum Side {
    Alone,
    First,
    Middle,
    Last,
}

impl Side {
    fn of<T: PartialEq>(item: T, row: &[T]) -> Self {
        match (row.first() == Some(&item), row.last() == Some(&item)) {
            (true, _) => Self::First,
            (_, true) => Self::Last,
            _ => Self::Middle,
        }
    }

    fn corners(self) -> egui::CornerRadius {
        let (left, right) = match self {
            Self::Alone => (3, 3),
            Self::First => (3, 0),
            Self::Middle => (0, 0),
            Self::Last => (0, 3),
        };
        egui::CornerRadius {
            nw: left,
            sw: left,
            ne: right,
            se: right,
        }
    }
}

fn tab(
    ui: &mut Ui,
    label: &str,
    width: f32,
    side: Side,
    selected: bool,
    mark: Option<Preset>,
) -> egui::Response {
    let b = theme::button(ui, vec2(width, ui.available_height()), label);
    let r = b.rect;
    let p = ui.painter_at(r);
    let hover = b.hovered() || b.has_focus();
    let fill = match (hover, selected) {
        (true, _) => 0x3e3931,
        (_, true) => 0x28282a,
        _ => 0x151515,
    };
    p.rect_filled(r, side.corners(), rgb(fill));
    if selected || b.has_focus() {
        let color = if selected { rgb(0x2861e9) } else { GOLD };
        p.rect_filled(r.with_min_y(r.bottom() - 3.0), 0, color);
    }
    let mut center = r.center();
    if let Some(preset) = mark {
        let place = Rect::from_center_size(r.left_center() + vec2(23.0, 0.0), Vec2::splat(28.0));
        preset.mark(&p, place);
        center.x += 17.0;
    }
    let color = if hover || selected {
        Color32::WHITE
    } else {
        rgb(0xd0d0d0)
    };
    p.text(center, Align2::CENTER_CENTER, label, roman(16.0), color);
    b
}

fn gear(p: &egui::Painter, center: egui::Pos2, radius: f32, color: Color32) {
    let stroke = (radius * 0.2, color);
    let points = (0..32)
        .map(|i| {
            let v = Vec2::angled(std::f32::consts::TAU * i as f32 / 32.0);
            center + v * radius * if i % 4 < 2 { 1.0 } else { 0.75 }
        })
        .collect();
    p.add(Shape::closed_line(points, stroke));
    p.circle_stroke(center, radius * 0.32, stroke);
}

/// What the Play button can do now.
pub enum Launch {
    Ready,
    /// HD was asked for, but there is no HD data. The game starts as plain
    /// Complete.
    ReadyWithoutHd,
    Playing(Preset),
    Review(Vec<String>),
}

impl Launch {
    pub fn status(&self, ui: &mut Ui) -> Option<Action> {
        match self {
            Self::Ready => {
                ui.colored_label(GOOD, "Files ready");
            }
            Self::ReadyWithoutHd => {
                ui.colored_label(GOLD, "Ready, without the HD mod");
            }
            Self::Playing(preset) => {
                ui.colored_label(GOOD, format!("Playing {}", preset.title()));
            }
            Self::Review(problems) => {
                let label = match problems.len() {
                    1 => "Review 1 problem".to_owned(),
                    n => format!("Review {n} problems"),
                };
                if ui
                    .link(RichText::new(label).color(ALERT))
                    .on_hover_text(problems.join("\n"))
                    .clicked()
                {
                    return Some(Action::Open(Page::Installation));
                }
            }
        }
        None
    }

    pub fn button(&self, ui: &mut Ui, size: Vec2, preset: Preset) -> Option<Action> {
        let mut action = None;
        ui.horizontal(|ui| {
            ui.spacing_mut().item_spacing.x = 0.0;
            let gear_width = (size.y * 0.615).round();
            let button = vec2(size.x - gear_width, size.y);
            let ready = matches!(self, Self::Ready | Self::ReadyWithoutHd);
            let play = ui
                .add_enabled_ui(ready, |ui| brass_button(ui, button, "Play", Brass::Play))
                .inner
                .on_hover_text(format!("Play {}", preset.title()));
            if play.clicked() {
                action = Some(Action::Play);
            }
            let b = brass_button(
                ui,
                vec2(gear_width, size.y),
                "Installation settings",
                Brass::Gear,
            )
            .on_hover_text("Installation settings");
            if b.clicked() {
                action = Some(Action::Open(Page::Installation));
            }
            let c = b.rect.center();
            ui.painter()
                .vline(b.rect.left() - 0.5, b.rect.y_range(), (1.0, rgb(0x452a11)));
            gear(ui.painter(), c, 6.5, SHADE);
        });
        action
    }

    /// +----------------------------------------------------------+
    /// | [mark] HD+  its description       Files ready  [Play|@]  |
    /// +----------------------------------------------------------+
    pub fn footer(&self, ctx: &Context, preset: Preset) -> Option<Action> {
        let mut action = None;
        TopBottomPanel::bottom("launch")
            .exact_height(74.0)
            .frame(Frame::NONE.fill(Color32::BLACK))
            .show(ctx, |ui| {
                let frame = ui.max_rect();
                border(ui.painter(), frame, BRASS);
                let area = frame.shrink2(vec2(20.0, 12.0));
                let play = area.with_min_x(area.right() - 215.0);
                let mark = area.with_max_x(area.left() + area.height());
                preset.mark(ui.painter(), mark);
                let mut fields = ui.new_child(
                    egui::UiBuilder::new()
                        .max_rect(
                            area.with_min_x(mark.right() + 12.0)
                                .with_max_x(play.left() - 18.0),
                        )
                        .layout(Layout::left_to_right(Align::Center)),
                );
                fields.label(RichText::new(preset.title()).font(title(22.0)).color(IVORY));
                fields.with_layout(Layout::right_to_left(Align::Center), |ui| {
                    action = self.status(ui);
                });
                let mut buttons = ui.new_child(
                    egui::UiBuilder::new()
                        .max_rect(play)
                        .layout(Layout::top_down(Align::Min)),
                );
                action = self.button(&mut buttons, play.size(), preset).or(action);
            });
        action
    }
}
