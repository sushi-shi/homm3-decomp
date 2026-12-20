use crate::{
    art, home,
    profiles::Settings,
    setup::Setup,
    theme::{self, *},
};
use eframe::egui::{
    self, Align, Align2, ComboBox, Context, FontId, Frame, Layout, RichText, TopBottomPanel,
    UiBuilder, vec2,
};

#[derive(Clone, Copy, PartialEq, Eq, Default)]
pub enum Page {
    #[default]
    Profiles,
    Scripts,
    Installation,
}

pub enum Action {
    Select(usize),
    Review,
    Play,
}

pub fn header(ctx: &Context, page: &mut Page) {
    TopBottomPanel::top("navigation")
        .exact_height(76.0)
        .frame(Frame::NONE)
        .show(ctx, |ui| {
            let r = ui.max_rect();
            let p = ui.painter();
            gradient(p, r, rgb(0x213847), SHADE);
            p.hline(r.x_range(), r.bottom() - 0.5, (1.0, BRASS));
            let c = r.left_center() + vec2(48.0, 0.0);
            art::crest(p, c);
            p.text(
                c + vec2(38.0, -10.0),
                Align2::LEFT_CENTER,
                "ERA Launcher",
                title(27.0),
                IVORY,
            );
            p.text(
                c + vec2(39.0, 13.0),
                Align2::LEFT_CENTER,
                "HEROES III   /   COMPLETE",
                FontId::proportional(11.5),
                MUTED,
            );

            let start = r.left() + 294.0;
            let end = r.right() - 466.0;
            if end > start + 24.0 {
                p.hline(start..=end, r.center().y, (1.0, rgb(0x5b5445)));
                let center = egui::pos2((start + end) * 0.5, r.center().y);
                diamond(p, center, 5.0, BRASS);
                diamond(p, center, 3.0, SHADE);
                diamond(p, center - vec2(12.0, 0.0), 2.0, BRASS);
                diamond(p, center + vec2(12.0, 0.0), 2.0, BRASS);
            }
            let mut tabs = ui.new_child(
                UiBuilder::new()
                    .max_rect(r.shrink2(vec2(24.0, 0.0)))
                    .layout(Layout::right_to_left(Align::Center)),
            );
            tabs.spacing_mut().item_spacing.x = 2.0;
            for (tab, label) in [
                (Page::Installation, "Installation"),
                (Page::Scripts, "Scripts"),
                (Page::Profiles, "Profiles"),
            ] {
                let response = theme::button(&mut tabs, vec2(136.0, r.height() - 1.0), label);
                if response.clicked() {
                    *page = tab;
                }
                let active = *page == tab;
                let hover = response.hovered() || response.has_focus();
                let rect = response.rect;
                let p = tabs.painter();
                if active || hover {
                    gradient(p, rect, egui::Color32::TRANSPARENT, rgb(0x324952));
                    p.hline(rect.x_range(), rect.bottom() - 1.0, (2.0, GOLD));
                    diamond(p, rect.center_bottom() - vec2(0.0, 2.0), 4.0, IVORY);
                }
                p.text(
                    rect.center(),
                    Align2::CENTER_CENTER,
                    label,
                    title(19.0),
                    if active || hover { IVORY } else { TEXT },
                );
            }
        });
}

pub fn footer(ctx: &Context, s: &Settings, setup: &Setup, playing: Option<&str>) -> Option<Action> {
    let mut action = None;
    TopBottomPanel::bottom("launch")
        .exact_height(92.0)
        .frame(Frame::NONE)
        .show(ctx, |ui| {
            let frame = ui.max_rect();
            let p = ui.painter();
            gradient(p, frame, PANEL, SHADE);
            p.hline(frame.x_range(), frame.top() + 0.5, (1.0, BRASS));
            let area = frame.shrink2(vec2(26.0, 16.0));
            let mut left = ui.new_child(
                UiBuilder::new()
                    .max_rect(area.with_max_x(area.left() + 300.0))
                    .layout(Layout::top_down(Align::Min)),
            );
            caption(&mut left, "ACTIVE PROFILE");
            ComboBox::from_id_salt("active-profile")
                .selected_text(format!(
                    "{}    ·    {}",
                    s.current().name,
                    home::count(s.current().entries.len())
                ))
                .width(290.0)
                .truncate()
                .show_ui(&mut left, |ui| {
                    for (i, p) in s.profiles().iter().enumerate() {
                        if ui.selectable_label(i == s.active(), &p.name).clicked() {
                            action = Some(Action::Select(i));
                        }
                    }
                });
            let mut right = ui.new_child(
                UiBuilder::new()
                    .max_rect(area.with_min_x(area.left() + 301.0))
                    .layout(Layout::right_to_left(Align::Center)),
            );
            let dirty = setup.dirty(s);
            let issues = setup.issues(&s.current().entries);
            let ready = !dirty && issues.is_empty() && playing.is_none();
            let width = (area.width() * 0.22).clamp(160.0, 265.0);
            if right
                .add_enabled_ui(ready, |ui| theme::play(ui, vec2(width, 56.0)))
                .inner
                .clicked()
            {
                action = Some(Action::Play);
            }
            right.add_space(12.0);
            if let Some(name) = playing {
                right.spinner();
                right.add(
                    egui::Label::new(RichText::new(format!("Running {name}")).color(GOOD))
                        .truncate(),
                );
            } else if dirty || !issues.is_empty() {
                let label = if dirty {
                    "Check path changes".to_owned()
                } else if s.assets.as_os_str().is_empty() || s.game.as_os_str().is_empty() {
                    "Choose game folders".to_owned()
                } else if issues.len() == 1 {
                    "Review 1 issue".to_owned()
                } else {
                    format!("Review {} issues", issues.len())
                };
                if right
                    .button(RichText::new(label).color(ALERT))
                    .on_hover_text(issues.join("\n"))
                    .clicked()
                {
                    action = Some(Action::Review);
                }
            } else {
                right.colored_label(GOOD, "Files ready");
            }
        });
    action
}
