use crate::{
    catalog::{Asset, Catalog, Selection},
    theme::*,
};
use eframe::egui::{self, ComboBox, RichText, ScrollArea, Ui};
use std::collections::BTreeSet;

#[derive(Default, Eq, PartialEq)]
enum Filter {
    #[default]
    All,
    Group(String),
    Enabled,
}

#[derive(Default)]
pub struct Editor {
    filter: Filter,
    query: String,
    focus: String,
}

pub enum Edit {
    Toggle(String),
    EnableGroup(String),
    DisableGroup(String),
}

pub enum Change {
    Save(Selection),
    Confirm(Review),
}

pub enum Review {
    Enable {
        group: String,
        next: Selection,
        skipped: Vec<String>,
    },
    Disable(Selection),
}

impl Review {
    pub fn show(&self, ui: &mut Ui, catalog: &Catalog, current: &Selection) -> Option<Selection> {
        let (next, old, new, confirm) = match self {
            Self::Enable { group, next, .. } => {
                heading(ui, &format!("Enable {group}?"));
                muted(ui, "Only the listed rules will be added to this profile.");
                (next, current, next, "Enable listed scripts")
            }
            Self::Disable(next) => {
                heading(ui, "Disable scripts?");
                muted(
                    ui,
                    "Only the listed rules will be removed from this profile.",
                );
                (next, next, current, "Disable all listed")
            }
        };
        let changes: Vec<_> = new.difference(old).collect();
        ScrollArea::vertical().max_height(240.0).show(ui, |ui| {
            if let Self::Enable { skipped, .. } = self
                && !skipped.is_empty()
            {
                caption(ui, "SKIPPED");
                for message in skipped {
                    ui.colored_label(ALERT, message);
                }
            }
            caption(ui, &format!("CHANGES    /    {}", changes.len()));
            for id in &changes {
                ui.label(title_for(catalog, id));
            }
        });
        if confirm_buttons(ui, confirm, !changes.is_empty()) {
            ui.close();
            Some(next.clone())
        } else {
            None
        }
    }
}

/// Edit a copy. Failed validation and declined group edits cannot
/// change either the running selection or its on-disk representation.
impl Edit {
    pub fn apply(
        self,
        catalog: &Catalog,
        active: &Selection,
        assets: &[Asset],
    ) -> Result<Change, String> {
        let mut next = active.clone();
        match self {
            Self::Toggle(id) => {
                if !next.remove(&id) {
                    catalog.enable(&mut next, &id)?;
                }
            }
            Self::EnableGroup(group) => {
                let mut skipped = Vec::new();
                for s in catalog
                    .scripts
                    .iter()
                    .filter(|s| s.group == group && !active.contains(&s.id))
                {
                    if let Some(asset) = s.media
                        && !assets.contains(&asset)
                    {
                        skipped.push(format!("{} requires {}.", s.title, asset.title()));
                    } else if let Err(why) = catalog.enable(&mut next, &s.id) {
                        skipped.push(format!("{} — {why}", s.title));
                    }
                }
                return Ok(Change::Confirm(Review::Enable {
                    group,
                    next,
                    skipped,
                }));
            }
            Self::DisableGroup(group) => {
                next.retain(|id| catalog.get(id).is_none_or(|s| s.group != group));
                return Ok(Change::Confirm(Review::Disable(next)));
            }
        }
        Ok(Change::Save(next))
    }
}

fn script_row(
    ui: &mut Ui,
    title: String,
    color: egui::Color32,
    group: &str,
    selected: bool,
) -> egui::Response {
    let r = button(
        ui,
        egui::vec2(ui.available_width(), ui.spacing().interact_size.y),
        &title,
    );
    let p = ui.painter_at(r.rect);
    if selected || r.hovered() || r.has_focus() {
        p.rect_filled(
            r.rect,
            2,
            if selected {
                ui.visuals().selection.bg_fill
            } else {
                LIT
            },
        );
    }
    // [  x  ][ name                       group ]
    // The checkbox has a square hit area. Include its right padding
    // in the space between the checkbox and its label.
    let spacing = ui.spacing();
    let inset = spacing.icon_spacing - (spacing.interact_size.y - spacing.icon_width) * 0.5;
    let area = r.rect.shrink2(egui::vec2(inset, 0.0));
    let mut job =
        egui::text::LayoutJob::simple_singleline(title, egui::FontId::proportional(15.0), color);
    job.wrap.max_width = area.width();
    job.wrap.max_rows = 1;
    let name = p.layout_job(job);
    let name_width = name.size().x;
    p.galley(
        area.left_center() - egui::vec2(0.0, name.size().y * 0.5),
        name,
        color,
    );
    let family = p.layout_no_wrap(group.into(), egui::FontId::proportional(13.0), MUTED);
    if area.right() - family.size().x > area.left() + name_width + spacing.icon_spacing {
        p.galley(
            area.right_center() - egui::vec2(family.size().x, family.size().y * 0.5),
            family,
            MUTED,
        );
    }
    r
}

fn title_for<'a>(catalog: &'a Catalog, id: &'a str) -> &'a str {
    catalog.get(id).map_or(id, |s| s.title.as_str())
}

impl Editor {
    pub fn show(
        &mut self,
        ui: &mut Ui,
        catalog: &Catalog,
        active: &Selection,
        assets: &[Asset],
    ) -> Option<Edit> {
        let mut change = None;
        let groups: BTreeSet<_> = catalog.scripts.iter().map(|s| s.group.as_str()).collect();
        let mut reset_scroll = false;
        // [ search             ][clear]  [ group            ][enabled]
        // [        script list        ]  [         details           ]
        ui.columns(2, |cols| {
            cols[0].horizontal(|ui| {
                let input = ui.add(
                    text_field(&mut self.query, field_width(ui, "Clear"))
                        .hint_text("Search scripts   (Ctrl+F)"),
                );
                if ui.input_mut(|i| i.consume_key(egui::Modifiers::COMMAND, egui::Key::F)) {
                    input.request_focus();
                }
                reset_scroll = input.changed();
                if enabled_tool(ui, !self.query.is_empty(), "Clear").clicked() {
                    self.query.clear();
                    reset_scroll = true;
                }
            });
            cols[1].horizontal(|ui| {
                let enabled = format!("Enabled ({})", active.len());
                let label = ui.painter().layout_no_wrap(
                    enabled.clone(),
                    egui::TextStyle::Button.resolve(ui.style()),
                    TEXT,
                );
                let width = ui.available_width()
                    - ui.spacing().item_spacing.x
                    - 2.0 * ui.spacing().button_padding.x
                    - label.size().x;
                let group = match &self.filter {
                    Filter::Group(name) => name.as_str(),
                    _ => "All groups",
                };
                ComboBox::from_id_salt("family")
                    .width(width)
                    .truncate()
                    .height(400.0)
                    .selected_text(group)
                    .show_ui(ui, |ui| {
                        dropdown_rows(ui);
                        reset_scroll |= ui
                            .selectable_value(&mut self.filter, Filter::All, "All groups")
                            .changed();
                        for name in groups {
                            reset_scroll |= ui
                                .selectable_value(
                                    &mut self.filter,
                                    Filter::Group(name.to_owned()),
                                    name,
                                )
                                .changed();
                        }
                    });
                if ui
                    .selectable_label(self.filter == Filter::Enabled, enabled)
                    .on_hover_text("Show selected scripts")
                    .clicked()
                {
                    self.filter = if self.filter == Filter::Enabled {
                        Filter::All
                    } else {
                        Filter::Enabled
                    };
                    reset_scroll = true;
                }
            });
        });
        ui.add_space(6.0);
        let rows = self.visible(catalog, active);
        if !rows.contains(&self.focus.as_str()) {
            self.focus = rows.first().copied().unwrap_or_default().into();
        }
        ui.columns(2, |columns| {
            panel().show(&mut columns[0], |ui| {
                ui.set_min_size(ui.available_size());
                if rows.is_empty() {
                    if self.filter == Filter::Enabled && active.is_empty() {
                        muted(
                            ui,
                            "No scripts enabled. Select All groups to browse the pack.",
                        );
                    } else if catalog.scripts.is_empty() {
                        muted(
                            ui,
                            "Select the folder containing era.pack under Installation.",
                        );
                    } else {
                        muted(ui, "No results. Try another group or search term.");
                    }
                    return;
                }
                if let Filter::Group(group) = &self.filter
                    && self.query.trim().is_empty()
                {
                    let enabled = rows.iter().filter(|id| active.contains(**id)).count();
                    ui.horizontal_wrapped(|ui| {
                        caption(ui, &format!("{enabled} / {}", rows.len()));
                        if enabled_tool(ui, enabled < rows.len(), "Enable group").clicked() {
                            change = Some(Edit::EnableGroup(group.clone()));
                        }
                        if enabled_tool(ui, enabled > 0, "Disable group").clicked() {
                            change = Some(Edit::DisableGroup(group.clone()));
                        }
                    });
                } else {
                    let label = if self.filter == Filter::Enabled {
                        "ENABLED RULES"
                    } else {
                        "SCRIPT LIBRARY"
                    };
                    caption(ui, &format!("{label}    /    {}", rows.len()));
                }
                let mut scroll = ScrollArea::vertical()
                    .auto_shrink([false, false])
                    .id_salt("library");
                if reset_scroll {
                    scroll = scroll.vertical_scroll_offset(0.0);
                }
                ui.spacing_mut().item_spacing = egui::vec2(0.0, 3.0);
                scroll.show_rows(ui, ui.spacing().interact_size.y, rows.len(), |ui, range| {
                    for i in range {
                        let id = rows[i];
                        let title = title_for(catalog, id);
                        let mut on = active.contains(id);
                        let text = if self.filter == Filter::Enabled && self.query.is_empty() {
                            format!("{:02}   {title}", i + 1)
                        } else {
                            title.into()
                        };
                        let color = if catalog.get(id).is_none() {
                            ALERT
                        } else if on {
                            GOLD
                        } else {
                            TEXT
                        };
                        ui.horizontal(|ui| {
                            if ui
                                .add(egui::Checkbox::without_text(&mut on))
                                .on_hover_text(format!("Toggle {title}"))
                                .changed()
                            {
                                change = Some(Edit::Toggle(id.into()));
                                self.focus = id.into();
                            }
                            let group = catalog.get(id).map_or("Missing", |s| s.group.as_str());
                            let response = script_row(ui, text, color, group, self.focus == id);
                            if response.on_hover_text(format!("{title}\n{id}")).clicked() {
                                self.focus = id.into();
                            }
                        });
                    }
                });
            });
            panel().show(&mut columns[1], |ui| {
                ui.set_min_size(ui.available_size());
                if self.focus.is_empty() {
                    heading(ui, "Script details");
                    muted(ui, "Select a script on the left to read its description.");
                    return;
                }
                ScrollArea::vertical()
                    .auto_shrink([false, false])
                    .id_salt(("details", &self.focus))
                    .show(ui, |ui| {
                        ui.with_layout(egui::Layout::top_down(egui::Align::Min), |ui| {
                            if let Some(edit) = details(ui, &self.focus, catalog, active, assets) {
                                change = Some(edit);
                            }
                            ui.add_space(ui.spacing().item_spacing.y);
                        });
                    });
            });
        });
        change
    }

    fn visible<'a>(&self, catalog: &'a Catalog, active: &'a Selection) -> Vec<&'a str> {
        let mut ids = match &self.filter {
            Filter::Enabled => active.iter().map(String::as_str).collect(),
            filter => {
                let mut available: Vec<_> = catalog
                    .scripts
                    .iter()
                    .filter(|s| !matches!(filter, Filter::Group(name) if &s.group!=name))
                    .collect();
                available.sort_by_key(|s| &s.title);
                available.iter().map(|s| s.id.as_str()).collect::<Vec<_>>()
            }
        };
        let term = self.query.trim().to_lowercase();
        if !term.is_empty() {
            ids.retain(|id| {
                id.contains(&term)
                    || catalog.get(id).is_some_and(|s| {
                        [&s.title, &s.group, &s.description]
                            .iter()
                            .any(|v| v.to_lowercase().contains(&term))
                    })
            });
        }
        ids
    }
}

fn details(
    ui: &mut Ui,
    id: &str,
    catalog: &Catalog,
    active: &Selection,
    assets: &[Asset],
) -> Option<Edit> {
    let Some(s) = catalog.get(id) else {
        heading(ui, id);
        ui.colored_label(ALERT,"The selected pack has no script with this ID. Remove the entry or choose another folder.");
        return tool(ui, "Remove from profile")
            .clicked()
            .then(|| Edit::Toggle(id.into()));
    };
    let mut edit = None;
    let enabled = active.contains(id);
    caption(ui, &s.group.to_uppercase());
    heading(ui, &s.title);
    ui.label(RichText::new(id).monospace().small().color(MUTED))
        .on_hover_text("Use this feature name in era.cfg.");
    ui.add_space(2.0);
    ui.label(&s.description);
    ui.add_space(6.0);
    ui.separator();
    if tool(ui, if enabled { "Disable" } else { "Enable" }).clicked() {
        edit = Some(Edit::Toggle(id.into()));
    }
    if let Some(asset) = &s.media {
        if assets.contains(asset) {
            ui.colored_label(GOOD, format!("Found {}", asset.title()));
        } else {
            ui.colored_label(
                ALERT,
                format!("Requires {}. Check Installation.", asset.title()),
            );
        }
    }
    edit
}
