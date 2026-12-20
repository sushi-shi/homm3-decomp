//! The game screen keeps Play available while the notebook changes pages.
use crate::{
    art,
    catalog::Preset,
    chrome::{self, Action, Launch, Page},
    profiles::{Settings, Storage},
    setup::Setup,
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
        Some(Preset::Era) | None => "ERA PROJECT",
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

fn sidebar(
    ui: &mut Ui,
    rect: Rect,
    preset: Option<Preset>,
    settings: &Settings,
    launch: &Launch,
) -> Option<Action> {
    let p = ui.painter_at(rect);
    let center = rect.top() + rect.height() * 0.28;
    gradient(&p, rect.with_max_y(center), rgb(0x0b1256), rgb(0x1626a5));
    gradient(&p, rect.with_min_y(center), rgb(0x1626a5), rgb(0x010315));
    gradient(
        &p,
        rect.with_min_y(rect.bottom() - 115.0),
        Color32::TRANSPARENT,
        rgb(0x100605),
    );
    p.vline(rect.right() - 1.0, rect.y_range(), (2.0, BRASS));
    let name = preset.map_or("Custom", Preset::title);
    let text = rect
        .shrink2(vec2(12.0, 0.0))
        .with_max_y(rect.top() + rect.height() * 0.16);
    lettering(
        &p,
        text,
        name,
        34.0,
        &[0xea6333, 0xff7734, 0xffb93c, 0xfce79b, 0xeea146, 0x9f4f23],
    );
    let size = (rect.width() * 0.67).min(rect.height() * 0.36);
    let badge = Rect::from_center_size(
        rect.center_top() + vec2(0.0, rect.height() * 0.305),
        Vec2::splat(size),
    );
    art::emblem(&p, badge, preset.unwrap_or(Preset::Era));
    if preset.is_none() {
        let center = badge.right_bottom() - vec2(15.0, 15.0);
        p.circle_filled(center, 27.0, SHADE);
        art::crest(&p, center);
    }

    let width = (rect.width() * 0.79).max(183.0).min(rect.width() - 18.0);
    let x = rect.center().x - width * 0.5;
    let play = Rect::from_min_size(pos2(x, rect.bottom() - 72.0), vec2(width, 50.0));
    let options = Rect::from_min_size(pos2(x, play.top() - 106.0), vec2(width, 104.0));
    let mut fields = region(ui, options, Align::Center);
    fields.label(
        RichText::new("Active profile")
            .font(title(16.0))
            .color(IVORY),
    );
    let mut action = chrome::picker(&mut fields, settings, width);
    action = launch.status(&mut fields).or(action);
    let mut buttons = region(ui, play.expand(3.0), Align::Center);
    action = launch.button(&mut buttons, play.size()).or(action);
    action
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
        let area = ui.max_rect();
        let split = area.left() + (area.width() * 0.266).clamp(210.0, 380.0);
        let mut action = sidebar(ui, area.with_max_x(split), preset, settings, launch);
        let scene = area.with_min_x(split);
        let p = ui.painter_at(scene);
        art::citadel(&p, scene);
        wordmark(&p, scene, preset);
        let gutter = (scene.width() * 0.21).clamp(133.0, 210.0);
        let width = (gutter - 24.0).min(149.0);
        let x = scene.right() - (gutter + width) * 0.5;
        let r = Rect::from_min_size(pos2(x, scene.top() + 26.0), vec2(width, 29.0));
        let mut toggle = region(ui, r.expand(3.0), Align::Center);
        let hidden = *self == Self::Hidden;
        let (arrow, hint) = if hidden {
            ("←", "Show profile information")
        } else {
            ("→", "Hide profile information")
        };
        let button = brass_button(&mut toggle, r.size(), arrow, 21.0)
            .on_hover_text(format!("{hint} (Alt+I)"));
        button.widget_info(|| egui::WidgetInfo::labeled(egui::WidgetType::Button, true, hint));
        let shortcut = ui.memory(|m| m.top_modal_layer().is_none())
            && ui.input_mut(|input| input.consume_key(egui::Modifiers::ALT, egui::Key::I));
        if button.clicked() || shortcut {
            *self = if hidden { Self::Overview } else { Self::Hidden };
        }
        let tools = Rect::from_min_max(
            pos2(x, scene.top() + scene.height() * 0.39),
            pos2(x + width, scene.bottom()),
        );
        let mut buttons = region(ui, tools.expand(3.0), Align::Center);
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
            if brass_button(&mut buttons, vec2(width, 33.0), label, 14.0)
                .on_hover_text(tip)
                .clicked()
            {
                action = Some(command);
            }
        }
        if !hidden {
            let notebook = scene
                .shrink(12.0)
                .with_max_x(scene.right() - gutter)
                .with_min_y(scene.top() + scene.height() * 0.50);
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
        p.rect_filled(rect, 5, Color32::from_rgba_unmultiplied(11, 6, 3, 222));
        border(&p, rect, BRASS);
        let x = rect.left() + (rect.width() * 0.30).clamp(122.0, 202.0);
        p.vline(x, rect.y_range(), (1.0, BRASS));
        let left = rect.with_max_x(x).shrink(6.0);
        let mut topics = region(ui, left, Align::Center);
        topics.spacing_mut().item_spacing.y = 0.0;
        let items = [
            (Self::Overview, "Overview"),
            (Self::Order, "Load order"),
            (Self::Saves, "Save games"),
            (Self::Files, "File check"),
        ];
        for (topic, label) in items {
            let response = theme::button(&mut topics, vec2(left.width(), 33.0), label);
            let row = response.rect;
            let selected = *self == topic;
            if response.hovered() || response.has_focus() {
                p.rect_filled(row, 2, Color32::from_white_alpha(25));
            }
            p.text(
                row.center(),
                Align2::CENTER_CENTER,
                label,
                title(16.0),
                if selected { GOLD } else { TEXT },
            );
            p.hline(row.x_range(), row.bottom(), (1.0, EDGE));
            if response.clicked() {
                *self = topic;
            }
        }
        let body = rect.with_min_x(x).shrink2(vec2(12.0, 5.0));
        let heading = match self {
            Self::Overview => "Profile information",
            Self::Order => "Enabled scripts",
            Self::Saves => "Profile saves",
            Self::Files => "Installation check",
            Self::Hidden => return,
        };
        let head = body.with_max_y(body.top() + 31.0);
        p.text(
            head.center(),
            Align2::CENTER_CENTER,
            heading,
            roman(19.0),
            TEXT,
        );
        p.hline(head.x_range(), head.bottom(), (1.0, BRASS));
        let bottom = body.bottom() - 24.0;
        p.hline(body.x_range(), bottom, (1.0, BRASS));
        let current = settings.current();
        let caption = if setup.catalog.scripts.is_empty() {
            "Script pack unavailable".to_owned()
        } else {
            format!(
                "{} of {} scripts enabled",
                current.entries.len(),
                setup.catalog.scripts.len()
            )
        };
        p.text(
            body.right_bottom() - vec2(0.0, 1.0),
            Align2::RIGHT_BOTTOM,
            caption,
            title(14.0),
            MUTED,
        );
        let inner = body
            .with_min_y(head.bottom() + 9.0)
            .with_max_y(bottom - 6.0);
        let mut info = region(ui, inner, Align::Min);
        info.style_mut()
            .text_styles
            .insert(eframe::egui::TextStyle::Body, roman(17.0));
        ScrollArea::vertical().auto_shrink([false, false])
            .id_salt(("info", *self as u8, settings.active())).show(&mut info, |ui| {
            match self {
                Self::Overview => {
                    ui.label(RichText::new(&current.name).font(title(18.0)).color(GOLD));
                    if let Some(preset) = preset {
                        ui.label(preset.description());
                    } else {
                        ui.label("This profile uses your own selection of scripts and settings.");
                    }
                    ui.add_space(3.0);
                    if setup.dirty(settings) {
                        ui.colored_label(ALERT, "Apply your path changes on the Installation page.");
                    } else if let Some(problem) = setup.issues(&current.entries).first() {
                        ui.colored_label(ALERT, problem);
                    } else {
                        ui.label(RichText::new("Before you play").font(title(17.0)).color(GOLD));
                        if current.entries.is_empty() {
                            ui.label("Choose a preset above or open Mod Manager to enable scripts.");
                        } else {
                            ui.label("Choose single player for scripts. Multiplayer and hot seat use the base rules.");
                        }
                        ui.label("Duplicate the profile before changing rules for a new campaign.");
                    }
                }
                Self::Order => {
                    if current.entries.is_empty() {
                        ui.label("No scripts enabled. Make a selection in Mod Manager.");
                    }
                    for (n, (key, _)) in current.entries.iter().enumerate() {
                        let name = setup.catalog.get(key).map(|s| &s.title).unwrap_or(key);
                        ui.label(format!("{:02}   {name}", n + 1));
                    }
                }
                Self::Saves => {
                    let path = storage.profile_dir(current).join("Games");
                    ui.label("The game keeps saves for this profile in this folder.");
                    ui.label(RichText::new(path.display().to_string()).monospace().color(GOLD));
                    if ui.button("Copy save path").clicked() {
                        ui.ctx().copy_text(path.display().to_string());
                    }
                    ui.label("Keep the same script settings and archives when continuing a saved game.");
                }
                Self::Files => setup.summary(ui, &current.entries),
                Self::Hidden => {}
            }
        });
    }
}
