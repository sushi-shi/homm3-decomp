//! The list of the other settings, with the details of one beside it.
use crate::{
    controls::choices,
    launch::HdData,
    options::{self, Group, INTERFACE, Kind, Setting},
    player::Player,
    theme::*,
};
use eframe::egui::{self, ComboBox, RichText, ScrollArea, Ui};

/// A line of the list. Two of them are texts, not numbers.
#[derive(Clone, Copy)]
enum Item {
    Number(&'static Setting),
    Language,
    Packs,
}

impl Item {
    fn all() -> impl Iterator<Item = Self> {
        // The texts stand with the menus and keys, before the saved games.
        let place = INTERFACE.iter().position(|s| s.group == Group::Saves);
        let (before, after) = INTERFACE.split_at(place.unwrap_or(INTERFACE.len()));
        let numbers = |part: &'static [&'static Setting]| part.iter().map(|s| Self::Number(s));
        numbers(before)
            .chain([Self::Language, Self::Packs])
            .chain(numbers(after))
    }

    fn key(self) -> &'static str {
        match self {
            Self::Number(setting) => setting.key,
            Self::Language => options::LANGUAGE,
            Self::Packs => options::PACKS,
        }
    }

    fn title(self) -> &'static str {
        match self {
            Self::Number(setting) => setting.title,
            Self::Language => "Language of the HD texts",
            Self::Packs => "Packs",
        }
    }

    fn help(self) -> &'static str {
        match self {
            Self::Number(setting) => setting.help,
            Self::Language => {
                "The texts and pictures that HD adds. The game's own texts stay in the language of the installed game."
            }
            Self::Packs => {
                "Folders of _HD3_Data\\Packs whose files take the place of the game's pictures and sounds. Of two packs with the same file the lower one wins."
            }
        }
    }

    fn group(self) -> Group {
        match self {
            Self::Number(setting) => setting.group,
            Self::Language | Self::Packs => Group::Keys,
        }
    }

    /// What stands at the right end of the line. A checkbox says it already.
    fn value(self, player: &Player) -> String {
        match self {
            Self::Number(Setting {
                kind: Kind::Switch { .. },
                ..
            }) => String::new(),
            Self::Number(setting) => setting.kind.name(player.number(setting)),
            Self::Language => language_name(&player.language()),
            Self::Packs => match player.packs().len() {
                0 => "None".into(),
                n => n.to_string(),
            },
        }
    }
}

/// HD names its language files after countries. Their own names are written
/// in as many code pages.
fn language_name(file: &str) -> String {
    let code = file.trim_start_matches('#').trim_end_matches(".ini");
    let name = match code.to_ascii_lowercase().as_str() {
        "en" => "English",
        "es" => "Spanish",
        "fr" => "French",
        "pl" => "Polish",
        "ru" => "Russian",
        "ua" => "Ukrainian",
        _ => return file.into(),
    };
    name.into()
}

pub struct Interface {
    group: Option<Group>,
    query: String,
    focus: &'static str,
}

impl Default for Interface {
    fn default() -> Self {
        Self {
            group: None,
            query: String::new(),
            focus: INTERFACE[0].key,
        }
    }
}

impl Interface {
    /// [ search              ][clear]  [ group                    ]
    /// [        settings            ]  [        details           ]
    pub fn show(&mut self, ui: &mut Ui, player: &mut Player, hd: &HdData) {
        ui.columns(2, |cols| {
            cols[0].horizontal(|ui| {
                let input = ui.add(
                    text_field(&mut self.query, field_width(ui, "Clear"))
                        .hint_text("Search settings   (Ctrl+F)"),
                );
                if ui.input_mut(|i| i.consume_key(egui::Modifiers::COMMAND, egui::Key::F)) {
                    input.request_focus();
                }
                if enabled_tool(ui, !self.query.is_empty(), "Clear").clicked() {
                    self.query.clear();
                }
            });
            let ui = &mut cols[1];
            ComboBox::from_id_salt("group")
                .width(ui.available_width())
                .selected_text(self.group.map_or("All settings", Group::title))
                .show_ui(ui, |ui| {
                    dropdown_rows(ui);
                    ui.selectable_value(&mut self.group, None, "All settings");
                    for group in Group::INTERFACE {
                        ui.selectable_value(&mut self.group, Some(group), group.title());
                    }
                });
        });
        ui.add_space(6.0);
        let items = self.visible();
        let focus = items.iter().find(|item| item.key() == self.focus);
        let focus = focus.or(items.first()).copied();
        ui.columns(2, |cols| {
            panel().show(&mut cols[0], |ui| {
                ui.set_min_size(ui.available_size());
                if items.is_empty() {
                    muted(ui, "No results. Try another group or search term.");
                }
                ScrollArea::vertical()
                    .auto_shrink([false, false])
                    .id_salt("settings")
                    .show(ui, |ui| {
                        let mut group = None;
                        for item in &items {
                            if group != Some(item.group()) {
                                ui.add_space(if group.is_none() { 0.0 } else { 8.0 });
                                caption(ui, &item.group().title().to_uppercase());
                                group = Some(item.group());
                            }
                            let selected = focus.is_some_and(|f| f.key() == item.key());
                            if self.line(ui, player, *item, selected) {
                                self.focus = item.key();
                            }
                        }
                    });
            });
            panel().show(&mut cols[1], |ui| {
                ui.set_min_size(ui.available_size());
                let Some(item) = focus else { return };
                ScrollArea::vertical()
                    .auto_shrink([false, false])
                    .id_salt(("details", item.key()))
                    .show(ui, |ui| {
                        // A column would stretch the lines and the buttons.
                        ui.with_layout(egui::Layout::top_down(egui::Align::Min), |ui| {
                            details(ui, player, item, hd);
                        });
                    });
            });
        });
    }

    fn visible(&self) -> Vec<Item> {
        let term = self.query.trim().to_lowercase();
        let holds = |text: &str| text.to_lowercase().contains(&term);
        Item::all()
            .filter(|item| self.group.is_none_or(|group| group == item.group()))
            .filter(|item| holds(item.title()) || holds(item.key()) || holds(item.help()))
            .collect()
    }

    /// Whether the line is the one to show in full from now on.
    fn line(&self, ui: &mut Ui, player: &mut Player, item: Item, selected: bool) -> bool {
        let mut focus = false;
        ui.spacing_mut().item_spacing.y = 2.0;
        ui.horizontal(|ui| {
            ui.spacing_mut().item_spacing.x = 4.0;
            let side = egui::Vec2::splat(ui.spacing().interact_size.y);
            if let Item::Number(setting) = item
                && matches!(setting.kind, Kind::Switch { .. })
            {
                let mut on = player.is_on(setting);
                let check = egui::Checkbox::without_text(&mut on);
                if ui
                    .add_sized(side, check)
                    .on_hover_text(item.title())
                    .changed()
                {
                    player.set(setting, i32::from(on));
                    focus = true;
                }
            } else {
                let (place, _) = ui.allocate_exact_size(side, egui::Sense::hover());
                diamond(ui.painter(), place.center(), 4.0, EDGE);
            }
            focus |= entry(ui, item.title(), &item.value(player), selected).clicked();
        });
        focus
    }
}

/// [ title                       value ]
fn entry(ui: &mut Ui, title: &str, value: &str, selected: bool) -> egui::Response {
    let size = egui::vec2(ui.available_width(), ui.spacing().interact_size.y);
    let r = button(ui, size, title);
    let p = ui.painter_at(r.rect);
    if selected || r.hovered() || r.has_focus() {
        let fill = if selected {
            ui.visuals().selection.bg_fill
        } else {
            LIT
        };
        p.rect_filled(r.rect, 2, fill);
    }
    let area = r.rect.shrink2(egui::vec2(8.0, 0.0));
    let small = egui::FontId::proportional(13.0);
    let value = p.layout_no_wrap(value.into(), small, GOLD);
    let mut job = egui::text::LayoutJob::simple_singleline(
        title.into(),
        egui::FontId::proportional(15.0),
        if selected { IVORY } else { TEXT },
    );
    job.wrap.max_width = area.width() - value.size().x - 10.0;
    job.wrap.max_rows = 1;
    let name = p.layout_job(job);
    let middle = |galley: &egui::Galley| egui::vec2(0.0, galley.size().y * 0.5);
    p.galley(area.left_center() - middle(&name), name, TEXT);
    let right = area.right_center() - egui::vec2(value.size().x, 0.0);
    p.galley(right - middle(&value), value, GOLD);
    r
}

fn details(ui: &mut Ui, player: &mut Player, item: Item, hd: &HdData) {
    caption(ui, &item.group().title().to_uppercase());
    heading(ui, item.title());
    ui.label(RichText::new(item.key()).monospace().small().color(MUTED))
        .on_hover_text("The name of the setting in sod.ini.");
    ui.add_space(2.0);
    ui.label(item.help());
    ui.add_space(6.0);
    ui.separator();
    match item {
        Item::Number(setting) => {
            choices(ui, player, setting);
            let fresh = setting.kind.fresh();
            ui.add_space(6.0);
            ui.horizontal(|ui| {
                muted(
                    ui,
                    format!("A new installation has: {}", setting.kind.name(fresh)),
                );
                if enabled_tool(ui, player.number(setting) != fresh, "Reset").clicked() {
                    player.set(setting, fresh);
                }
            });
        }
        Item::Language => {
            let current = player.language();
            for file in &hd.languages {
                let chosen = file.eq_ignore_ascii_case(&current);
                if ui.radio(chosen, language_name(file)).clicked() {
                    player.set_language(file);
                }
            }
        }
        Item::Packs => packs(ui, player, hd),
    }
}

/// The chosen packs in their order, then the others.
fn packs(ui: &mut Ui, player: &mut Player, hd: &HdData) {
    let chosen = player.packs();
    let mut next = chosen.clone();
    for (place, pack) in chosen.iter().enumerate() {
        let name = String::from_utf8_lossy(pack);
        ui.horizontal(|ui| {
            if ui.checkbox(&mut true, name.as_ref()).clicked() {
                next.remove(place);
            }
            if enabled_tool(ui, place > 0, "Up").clicked() {
                next.swap(place - 1, place);
            }
            if enabled_tool(ui, place + 1 < chosen.len(), "Down").clicked() {
                next.swap(place, place + 1);
            }
        });
        if !hd.packs.iter().any(|p| p.eq_ignore_ascii_case(&name)) {
            ui.colored_label(GOLD, "There is no such folder, so the game passes it over.");
        }
    }
    let known = |pack: &str| {
        let same = |c: &Vec<u8>| c.eq_ignore_ascii_case(pack.as_bytes());
        chosen.iter().any(same)
    };
    // The game passes these over (AddResourceFolders).
    let superseded = |pack: &str| {
        let head = pack.get(..options::SUPERSEDED_PACK.len());
        head.is_some_and(|head| head.eq_ignore_ascii_case(options::SUPERSEDED_PACK))
    };
    for pack in hd.packs.iter().filter(|p| !known(p) && !superseded(p)) {
        if ui.checkbox(&mut false, pack).clicked() {
            next.push(pack.clone().into_bytes());
        }
    }
    if chosen.is_empty() && hd.packs.is_empty() {
        muted(
            ui,
            "Your HD mod has no packs. Put them into _HD3_Data/Packs.",
        );
    }
    if next != chosen {
        player.set_packs(next);
    }
}
