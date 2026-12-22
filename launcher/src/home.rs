use crate::{
    art,
    catalog::{Asset, Catalog, Preset, Selection},
    chrome::{Action, Page},
    play,
    profiles::Settings,
    skin::Layer,
    theme::{self, *},
};
use eframe::egui::{self, Align, Align2, FontId, Rect, RichText, Ui, vec2};

pub fn active_preset(catalog: &Catalog, entries: &Selection) -> Option<Preset> {
    Preset::ALL.into_iter().find(|&preset| {
        catalog
            .preset(preset)
            .is_ok_and(|preset_entries| &preset_entries == entries)
    })
}

/// Selecting a preset never replaces an edited profile. Reuse an existing
/// exact match, otherwise create a new profile with its own save directory.
pub fn select_preset(s: &mut Settings, preset: Preset, entries: Selection) -> Result<(), String> {
    // The active tab is also the route back from the settings pages.
    // Reselecting a matching duplicate must keep its own saves.
    if s.current().entries == entries {
        return Ok(());
    }
    let base = preset.title();
    let matches = s
        .profiles()
        .iter()
        .position(|p| p.name == base && p.entries == entries)
        .or_else(|| s.profiles().iter().position(|p| p.entries == entries));
    if let Some(i) = matches {
        return s.select(i);
    }
    let mut name = base.to_owned();
    let mut suffix = 2;
    while s
        .profiles()
        .iter()
        .any(|p| p.name.eq_ignore_ascii_case(&name))
    {
        name = format!("{base} {suffix}");
        suffix += 1;
    }
    s.add(&name, entries)
}

pub fn count(n: usize) -> String {
    if n == 1 {
        "1 script".into()
    } else {
        format!("{n} scripts")
    }
}

fn card(
    ui: &mut Ui,
    size: egui::Vec2,
    preset: Preset,
    catalog: &Catalog,
    active: &Selection,
    assets: &[Asset],
) -> bool {
    let template = catalog.preset(preset);
    let selected = template.as_ref().is_ok_and(|s| s == active);
    let (label, tooltip) = match &template {
        Err(why) => ("Unavailable".to_owned(), why.clone()),
        Ok(entries) => {
            let issues = catalog.check(entries, assets);
            if !issues.is_empty() {
                ("Needs files".to_owned(), issues.join("\n"))
            } else {
                (count(entries.len()), String::new())
            }
        }
    };
    let mut r = theme::button(ui, size, preset.title());
    if !tooltip.is_empty() {
        r = r.on_hover_text(tooltip);
    }
    let hovered = r.hovered() || r.has_focus();
    let edge = if selected {
        RIM
    } else if hovered {
        GOLD
    } else {
        RIM_SHADOW
    };
    let p = ui.painter_at(r.rect);
    let rect = r.rect;
    let art_height = (size.y - 107.0).max(85.0);
    let sky = rect.shrink(2.0).with_max_y(rect.top() + art_height);
    p.rect_filled(rect, 3, if hovered || selected { LIT } else { PANEL });
    let banner = p.with_clip_rect(sky);
    if Layer::banner(&banner, sky, preset) {
        gradient(
            &banner,
            sky,
            egui::Color32::from_black_alpha(48),
            egui::Color32::from_black_alpha(168),
        );
        let side = sky.height() * 0.78;
        play::emblem(
            &banner,
            Rect::from_center_size(sky.center() - vec2(0.0, 4.0), egui::Vec2::splat(side)),
            Some(preset),
        );
    } else {
        art::vista(&p, sky, preset);
    }
    p.hline(
        sky.x_range(),
        sky.bottom(),
        (1.0, if selected { RIM } else { RIM_SHADOW }),
    );
    if template.is_err() {
        p.rect_filled(sky, 0, egui::Color32::from_black_alpha(85));
    }
    let label_font = FontId::proportional(13.0);
    let text = p.layout_no_wrap(
        label,
        label_font,
        if template.is_err() { MUTED } else { IVORY },
    );
    let pos = sky.left_bottom() + vec2(12.0, -text.size().y - 9.0);
    let badge = Rect::from_min_size(pos, text.size()).expand2(vec2(5.0, 3.0));
    p.rect_filled(badge, 2, SHADE);
    p.galley(pos, text, IVORY);
    if selected {
        let c = sky.right_top() + vec2(-19.0, 19.0);
        diamond(&p, c, 16.0, GOLD);
        diamond(&p, c, 14.0, SHADE);
        p.line_segment([c + vec2(-5.0, 0.0), c + vec2(-1.0, 4.0)], (2.0, GOLD));
        p.line_segment([c + vec2(-1.0, 4.0), c + vec2(6.0, -4.0)], (2.0, GOLD));
    }
    let left = sky.left_bottom() + vec2(11.0, 9.0);
    let mut size = 22.0;
    while size > 15.0
        && p.layout_no_wrap(preset.title().into(), title(size), TEXT)
            .size()
            .x
            > rect.width() - 22.0
    {
        size -= 1.0;
    }
    p.text(
        left,
        Align2::LEFT_TOP,
        preset.title(),
        title(size),
        if selected { IVORY } else { TEXT },
    );
    let body = p.layout(
        preset.description().to_owned(),
        FontId::proportional(14.0),
        if hovered || selected { TEXT } else { MUTED },
        rect.width() - 23.0,
    );
    p.galley(left + vec2(0.0, 30.0), body, TEXT);
    border(&p, rect, edge);
    if selected {
        border(&p, rect.shrink(2.0), BRASS);
    }
    r.clicked()
}

pub fn show(
    ui: &mut Ui,
    settings: &Settings,
    catalog: &Catalog,
    assets: &[Asset],
) -> Option<Action> {
    let mut action = None;
    let height = ui.available_height();
    egui::ScrollArea::vertical().id_salt("home").show(ui, |ui| {
        ui.horizontal_wrapped(|ui| {
            heading(ui, "Presets");
            ui.add_space(8.0);
            muted(ui, "Each profile keeps its own scripts and saves.");
        });
        ui.add_space(4.0);
        let width = ui.available_width();
        let columns = if width >= 735.0 { 4 } else { 2 };
        let gap = ui.spacing().item_spacing.x;
        let size = vec2(
            (width + gap) / columns as f32 - gap,
            (height * 0.56).clamp(236.0, 340.0),
        );
        for row in Preset::ALL.chunks(columns) {
            ui.horizontal(|ui| {
                for &preset in row {
                    if card(
                        ui,
                        size,
                        preset,
                        catalog,
                        &settings.current().entries,
                        assets,
                    ) {
                        action = Some(Action::Preset(preset));
                    }
                }
            });
        }
        ui.add_space(10.0);
        ui.horizontal(|ui| {
            heading(ui, "Saved profiles");
            ui.with_layout(egui::Layout::right_to_left(Align::Center), |ui| {
                if tool(ui, "Edit scripts").clicked() {
                    action = Some(Action::Open(Page::Scripts));
                }
                if tool(ui, "Rename")
                    .on_hover_text("Rename the active profile and keep its saves")
                    .clicked()
                {
                    action = Some(Action::Rename);
                }
                if tool(ui, "Duplicate")
                    .on_hover_text("Copy these rules into a profile with new saves")
                    .clicked()
                {
                    action = Some(Action::Copy);
                }
            });
        });
        ui.horizontal_wrapped(|ui| {
            for (i, p) in settings.profiles().iter().enumerate() {
                let active = settings.active() == i;
                let response = ui.selectable_label(
                    active,
                    RichText::new(format!("{}    ·    {}", p.name, count(p.entries.len())))
                        .color(if active { IVORY } else { TEXT }),
                );
                if response.clicked() {
                    action = Some(Action::Select(i));
                }
            }
        });
    });
    action
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn presets_keep_customizations_and_reuse_existing_saves() {
        let mut s = Settings::default();
        let custom = vec![("quick_savings".into(), 1)];
        s.current_mut().entries = custom.clone();
        let previous = s.current().clone();
        select_preset(&mut s, Preset::Vanilla, vec![]).unwrap();
        assert_eq!(s.current().name, "Vanilla 2");
        assert_eq!(s.profiles()[0], previous);
        select_preset(&mut s, Preset::Era, custom).unwrap();
        assert_eq!(s.current(), &previous);
        select_preset(&mut s, Preset::Vanilla, vec![]).unwrap();
        assert_eq!(s.profiles().len(), 2);
    }
}
