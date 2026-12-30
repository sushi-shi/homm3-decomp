//! The controls of the settings pages. Each shows what the game would read
//! and puts a change straight into the player's file.
use crate::options::{Kind, Setting};
use crate::player::Player;
use crate::theme::*;
use eframe::egui::{self, ComboBox, Slider, Ui};

fn tip(setting: &Setting) -> String {
    format!("{}\n\n{}", setting.help, setting.key)
}

pub fn checkbox(ui: &mut Ui, player: &mut Player, setting: &Setting) {
    let mut on = player.is_on(setting);
    let clicked = ui
        .checkbox(&mut on, setting.title)
        .on_hover_text(tip(setting))
        .changed();
    if clicked {
        player.set(setting, i32::from(on));
    }
}

/// A choice or a count in one line.
pub fn field(ui: &mut Ui, player: &mut Player, setting: &Setting, width: f32) {
    let current = player.number(setting);
    match &setting.kind {
        Kind::Switch { .. } => checkbox(ui, player, setting),
        Kind::Choice { names, .. } => {
            ComboBox::from_id_salt(setting.key)
                .width(width)
                .truncate()
                .height(400.0)
                .selected_text(setting.kind.name(current))
                .show_ui(ui, |ui| {
                    dropdown_rows(ui);
                    for (value, name) in *names {
                        if ui.selectable_label(current == *value, *name).clicked() {
                            player.set(setting, *value);
                        }
                    }
                })
                .response
                .on_hover_text(tip(setting));
        }
        Kind::Count { .. } => count(ui, player, setting, width),
    }
}

fn count(ui: &mut Ui, player: &mut Player, setting: &Setting, width: f32) {
    let Kind::Count { max, special, .. } = &setting.kind else {
        return;
    };
    let least = special.iter().map(|(value, _)| *value).min().unwrap_or(1);
    let mut number = player.number(setting);
    ui.spacing_mut().slider_width = (width - 70.0).max(60.0);
    let names = |n: f64, _: std::ops::RangeInclusive<usize>| setting.kind.name(n as i32);
    let slider = Slider::new(&mut number, least..=*max).custom_formatter(names);
    if ui.add(slider).on_hover_text(tip(setting)).changed() {
        player.set(setting, number);
    }
}

/// ```text
/// Title                  [ choice      v ]
/// ```
pub fn row(ui: &mut Ui, player: &mut Player, setting: &Setting) {
    if matches!(setting.kind, Kind::Switch { .. }) {
        return checkbox(ui, player, setting);
    }
    ui.horizontal(|ui| {
        let width = ui.available_width();
        let field_width = (width * 0.52).min(210.0);
        let label = egui::Label::new(setting.title).truncate();
        let height = ui.spacing().interact_size.y;
        ui.allocate_ui_with_layout(
            egui::vec2(width - field_width - 34.0, height),
            egui::Layout::left_to_right(egui::Align::Center),
            |ui| {
                ui.set_min_width(width - field_width - 34.0);
                ui.add(label);
            },
        );
        field(ui, player, setting, field_width);
    });
}

/// Every choice in sight, for the details of one setting.
pub fn choices(ui: &mut Ui, player: &mut Player, setting: &Setting) {
    let current = player.number(setting);
    match &setting.kind {
        Kind::Switch { .. } => {
            for value in [1, 0] {
                if ui
                    .radio(current == value, setting.kind.name(value))
                    .clicked()
                {
                    player.set(setting, value);
                }
            }
        }
        Kind::Choice { names, .. } => {
            for (value, name) in *names {
                if ui.radio(current == *value, *name).clicked() {
                    player.set(setting, *value);
                }
            }
        }
        Kind::Count { .. } => {
            let width = ui.available_width().min(320.0);
            count(ui, player, setting, width);
        }
    }
}
