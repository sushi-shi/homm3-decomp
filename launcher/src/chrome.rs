//! Window controls, preset tabs and launch commands.
use crate::{
    art,
    catalog::Preset,
    home,
    profiles::Settings,
    setup::Setup,
    skin::Layer,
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
    Saves,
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

pub fn title_bar(ctx: &Context, state: Option<(Page, &Settings)>) -> Option<Action> {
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
                frame.center() + vec2(33.0, 1.5),
                Align2::CENTER_CENTER,
                "Heroes Launcher",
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
                        ui.set_min_width(228.0);
                        if let Some((page, settings)) = state {
                            ui.label("Active profile");
                            // Leave room for four complete rows. Additional saved
                            // profiles scroll without covering the commands.
                            let rows = 4.0;
                            let height = rows * ui.spacing().interact_size.y
                                + (rows - 1.0) * ui.spacing().item_spacing.y;
                            egui::ScrollArea::vertical()
                                .id_salt("saved profiles")
                                .max_height(height)
                                .show(ui, |ui| {
                                    ui.set_width(228.0);
                                    for (index, profile) in settings.profiles().iter().enumerate() {
                                        if ui
                                            .add(
                                                egui::Button::selectable(
                                                    index == settings.active(),
                                                    &profile.name,
                                                )
                                                .truncate(),
                                            )
                                            .clicked()
                                        {
                                            action = Some(Action::Select(index));
                                            ui.close();
                                        }
                                    }
                                });
                            ui.separator();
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
                        ui.label(
                            RichText::new(concat!(
                                "ERA Launcher ",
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
                        for label in ["Close", "Maximize or restore", "Minimize"] {
                            let b = theme::button(ui, vec2(33.5, area.height()), label)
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
            // [#] [Home] [Saves]  [Vanilla|ERA|WoG|Classes]  [Scripts|Installation]
            // "As released" has its card on the profile page and no tab here.
            for (target, label, gap, width, size) in [
                (Action::Open(Page::Profiles), "Profiles", 0.0, 27.0, 0.0),
                (Action::Open(Page::Game), "Home", 5.0, 35.0, 11.0),
                (Action::Saves, "Saves", 5.0, 35.0, 11.0),
                (Action::Preset(Preset::Vanilla), "Vanilla", 9.0, 88.0, 15.0),
                (Action::Preset(Preset::Era), "ERA", 0.0, 88.0, 17.5),
                (Action::Preset(Preset::WoG), "WoG", 0.0, 88.0, 17.5),
                (
                    Action::Preset(Preset::AdvancedClasses),
                    "Advanced Classes",
                    0.0,
                    88.0,
                    12.5,
                ),
                (Action::Open(Page::Scripts), "Scripts", 9.0, 90.0, 16.0),
                (
                    Action::Open(Page::Installation),
                    "Installation",
                    0.0,
                    100.0,
                    14.0,
                ),
            ] {
                tabs.add_space(gap);
                let b = theme::button(&mut tabs, vec2(width, area.height()), label);
                let selected = match target {
                    Action::Preset(preset) => page == Page::Game && active == Some(preset),
                    Action::Open(tab) => {
                        page == tab
                            && (page != Page::Game
                                || matches!(active, None | Some(Preset::Released)))
                    }
                    _ => false,
                };
                let r = b.rect;
                let p = tabs.painter_at(r);
                let hover = b.hovered() || b.has_focus();
                let bg = if hover {
                    rgb(0x3e3931)
                } else if selected {
                    rgb(0x28282a)
                } else {
                    rgb(0x151515)
                };
                let left = if gap > 0.0 || width < 30.0 { 3 } else { 0 };
                let right = if width < 40.0
                    || matches!(
                        target,
                        Action::Preset(Preset::AdvancedClasses) | Action::Open(Page::Installation)
                    ) {
                    3
                } else {
                    0
                };
                p.rect_filled(
                    r,
                    egui::CornerRadius {
                        nw: left,
                        sw: left,
                        ne: right,
                        se: right,
                    },
                    bg,
                );
                if selected || b.has_focus() {
                    p.rect_filled(
                        r.with_min_y(r.bottom() - 3.0),
                        0,
                        if selected { rgb(0x2861e9) } else { GOLD },
                    );
                }
                if b.clicked() {
                    action = Some(target);
                }
                let mut center = r.center();
                let mut color = if hover || selected {
                    Color32::WHITE
                } else if width < 40.0 {
                    GOLD
                } else {
                    rgb(0xd0d0d0)
                };
                match target {
                    Action::Preset(preset) => {
                        let rect = Rect::from_center_size(
                            r.left_center()
                                + vec2(
                                    if preset == Preset::AdvancedClasses {
                                        19.0
                                    } else {
                                        24.5
                                    },
                                    0.5,
                                ),
                            Vec2::splat(32.0),
                        );
                        if !Layer::Tab(preset).paint(&p, rect) {
                            art::emblem(&p, rect, preset);
                        }
                        center += vec2(
                            if preset == Preset::AdvancedClasses {
                                16.5
                            } else {
                                18.0
                            },
                            1.0,
                        );
                        if let Err(why) = setup.catalog.preset(preset) {
                            color = MUTED;
                            b.on_hover_text(why);
                        } else {
                            b.on_hover_text(setup.catalog.describe(preset));
                        }
                        if preset == Preset::AdvancedClasses {
                            let mut job = egui::text::LayoutJob::simple(
                                label.into(),
                                roman(size),
                                color,
                                53.0,
                            );
                            job.halign = Align::Center;
                            let text = p.layout_job(job);
                            p.galley(center - vec2(0.0, text.size().y * 0.5), text, color);
                            continue;
                        }
                    }
                    Action::Open(Page::Profiles) => {
                        for i in -1..=1 {
                            for j in -1..=1 {
                                let point = center + vec2(i as f32, j as f32) * 6.0;
                                p.rect_filled(
                                    Rect::from_center_size(point, Vec2::splat(4.0)),
                                    0,
                                    rgb(0xc3c3c3),
                                );
                            }
                        }
                        b.on_hover_text("Presets and saved profiles");
                        continue;
                    }
                    Action::Open(Page::Scripts) | Action::Open(Page::Installation) => {
                        let at = r.left_center() + vec2(16.0, 0.0);
                        center.x += 13.0;
                        if matches!(target, Action::Open(Page::Scripts)) {
                            let card = Rect::from_center_size(at, vec2(20.0, 23.0));
                            for i in 0..3 {
                                let y = card.top() + i as f32 * 8.0;
                                p.rect_filled(
                                    Rect::from_min_size(
                                        egui::pos2(card.left(), y),
                                        vec2(20.0, 6.0),
                                    ),
                                    1,
                                    BRASS,
                                );
                                p.circle_filled(egui::pos2(card.left() + 3.0, y + 3.0), 1.4, SHADE);
                            }
                        } else {
                            gear(&p, at, 11.5, rgb(0xce3026));
                        }
                    }
                    Action::Saves => {
                        b.on_hover_text("Show the save folder for this profile");
                    }
                    _ => {}
                }
                p.text(center, Align2::CENTER_CENTER, label, roman(size), color);
            }
        });
    action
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
            dropdown_rows(ui);
            for (i, p) in s.profiles().iter().enumerate() {
                if ui
                    .add(egui::Button::selectable(i == s.active(), &p.name).truncate())
                    .clicked()
                {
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
        let issues = setup.issues(s.current());
        let label = if setup.dirty(s) {
            "Review changes".to_owned()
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

    pub fn button(&self, ui: &mut Ui, size: Vec2, settings: &Settings) -> Option<Action> {
        let mut action = None;
        ui.horizontal(|ui| {
            ui.spacing_mut().item_spacing.x = 0.0;
            let gear_width = (size.y * 0.615).round();
            let button = vec2(size.x - gear_width, size.y);
            let ready = matches!(self, Self::Ready);
            let play = ui
                .add_enabled_ui(ready, |ui| brass_button(ui, button, "Play", Brass::Play))
                .inner
                .on_hover_text(format!("Play {}", settings.current().name));
            if play.clicked() {
                action = Some(Action::Play);
            }
            ui.painter().text(
                play.rect.right_bottom() - vec2(5.0, 1.0),
                Align2::RIGHT_BOTTOM,
                home::count(settings.current().entries.len()),
                sans(8.5),
                SHADE,
            );
            let b = brass_button(
                ui,
                vec2(gear_width, size.y),
                "Installation settings",
                Brass::Gear,
            )
            .on_hover_text("Installation settings");
            b.widget_info(|| {
                egui::WidgetInfo::labeled(egui::WidgetType::Button, true, "Installation settings")
            });
            if b.clicked() {
                action = Some(Action::Open(Page::Installation));
            }
            let c = b.rect.center();
            ui.painter()
                .vline(b.rect.left() - 0.5, b.rect.y_range(), (1.0, rgb(0x452a11)));
            if !Layer::Settings.paint(ui.painter(), Rect::from_center_size(c, Vec2::splat(14.0))) {
                gear(ui.painter(), c, 6.5, SHADE);
            }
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
                let area = frame.shrink2(vec2(20.0, 12.0));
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
                action = self.button(&mut buttons, play.size(), s).or(action);
            });
        action
    }
}
