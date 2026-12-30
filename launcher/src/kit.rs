//! The controls of a Windows dialog, drawn with egui. A dialog template gives
//! each control a place in dialog units, a quarter of the width and an eighth
//! of the height of an average letter, 6 by 13 pixels in this font.
use crate::pictures::Picture;
use eframe::egui::{
    self, Align2, Color32, CornerRadius, CursorIcon, FontDefinitions, FontFamily, FontId, Frame,
    Key, Mesh, Popup, Pos2, Rect, Response, ScrollArea, Sense, Shape, Stroke, StrokeKind, TextEdit,
    Ui, Vec2, WidgetInfo, WidgetType, pos2, vec2,
};

pub const FACE: Color32 = Color32::from_gray(245);
const PAGE: Color32 = Color32::WHITE;
const LINE: Color32 = Color32::from_gray(174);
const GREY: Color32 = Color32::from_gray(160);
const INK: Color32 = Color32::BLACK;
const CHOSEN: Color32 = Color32::from_rgb(48, 150, 250);
const LINK: Color32 = Color32::from_rgb(0, 120, 215);
pub const ALERT: Color32 = Color32::from_rgb(176, 32, 16);

/// The height of a line of text and of a line in a list.
pub const ROW: f32 = 13.0;

pub fn font() -> FontId {
    FontId::proportional(11.0)
}

pub fn serif(size: f32) -> FontId {
    FontId::new(size, FontFamily::Name("Serif".into()))
}

pub fn bold(size: f32) -> FontId {
    FontId::new(size, FontFamily::Name("Bold".into()))
}

pub fn set_up(ctx: &egui::Context) {
    let mut fonts = FontDefinitions::default();
    let others = fonts.families[&FontFamily::Proportional].clone();
    for (name, family, data) in [
        (
            "Liberation Sans",
            FontFamily::Proportional,
            include_bytes!("../fonts/LiberationSans-Regular.ttf").as_slice(),
        ),
        (
            "Liberation Sans Bold",
            FontFamily::Name("Bold".into()),
            include_bytes!("../fonts/LiberationSans-Bold.ttf").as_slice(),
        ),
        (
            "Liberation Serif Bold",
            FontFamily::Name("Serif".into()),
            include_bytes!("../fonts/LiberationSerif-Bold.ttf").as_slice(),
        ),
    ] {
        let data = egui::FontData::from_static(data).into();
        fonts.font_data.insert(name.into(), data);
        let mut faces = others.clone();
        faces.insert(0, name.into());
        fonts.families.insert(family, faces);
    }
    ctx.set_fonts(fonts);
    ctx.set_theme(egui::Theme::Light);
    ctx.style_mut(|style| {
        style.override_font_id = Some(font());
        style.spacing.scroll = egui::style::ScrollStyle::solid();
        style.spacing.scroll.bar_width = 17.0;
        style.spacing.scroll.bar_inner_margin = 0.0;
        style.spacing.scroll.foreground_color = false;
        style.spacing.interact_size.y = ROW;
        style.animation_time = 0.0;
        let visuals = &mut style.visuals;
        visuals.panel_fill = FACE;
        // The handles of the scroll bars.
        visuals.widgets.inactive.bg_fill = Color32::from_gray(205);
        visuals.widgets.hovered.bg_fill = Color32::from_gray(166);
        visuals.widgets.active.bg_fill = Color32::from_gray(96);
        visuals.extreme_bg_color = PAGE;
        visuals.selection.bg_fill = CHOSEN;
        visuals.selection.stroke = Stroke::new(1.0_f32, Color32::WHITE);
        visuals.override_text_color = Some(INK);
        visuals.text_cursor.stroke = Stroke::new(1.0_f32, INK);
    });
}

/// A place in dialog units.
#[derive(Clone, Copy, Debug, Eq, Hash, PartialEq)]
pub struct Place {
    x: i32,
    y: i32,
    width: i32,
    height: i32,
}

pub const fn place(x: i32, y: i32, width: i32, height: i32) -> Place {
    Place {
        x,
        y,
        width,
        height,
    }
}

impl Place {
    /// `MapDialogRect`: a unit is 1.5 pixels wide and 1.625 high.
    fn on(self, origin: Pos2) -> Rect {
        let across = |n: i32| ((n * 6 + 2) / 4) as f32;
        let down = |n: i32| ((n * 13 + 4) / 8) as f32;
        let from = origin + vec2(across(self.x), down(self.y));
        Rect::from_min_size(from, vec2(across(self.width), down(self.height)))
    }
}

/// Whether a control can be used, and if not, why.
#[derive(Clone, Copy)]
pub enum Access<'a> {
    Open,
    Shut(&'a str),
}

/// A dialog or one of its pages.
pub struct Kit<'a> {
    pub ui: &'a mut Ui,
    origin: Pos2,
    /// Another dialog waits for an answer in front of this one.
    behind: bool,
}

impl<'a> Kit<'a> {
    pub fn new(ui: &'a mut Ui, origin: Pos2, behind: bool) -> Self {
        Self { ui, origin, behind }
    }

    /// The sense of a control that is a click away from doing something.
    fn touch(&self, area: Rect, name: &str, kind: WidgetType, access: Access) -> Response {
        let open = matches!(access, Access::Open);
        let sense = match kind {
            _ if !open || self.behind => Sense::hover(),
            // The Tab key passes over the links and pictures of a dialog.
            WidgetType::Link => Sense::CLICK,
            _ => Sense::click(),
        };
        // The place alone, for the words of a control may change under it.
        let id = self.ui.id().with((area.min.x as i32, area.min.y as i32));
        let response = self.ui.interact(area, id, sense);
        response.widget_info(|| WidgetInfo::labeled(kind, open, name));
        match access {
            Access::Shut(why) if !why.is_empty() && !self.behind => response.on_hover_text(why),
            _ => response,
        }
    }

    fn words(&self, at: Pos2, align: Align2, text: &str, color: Color32) -> Rect {
        self.ui.painter().text(at, align, text, font(), color)
    }

    /// The dotted line around what the keyboard would press.
    fn focus(&self, area: Rect) {
        let corners = [
            area.left_top(),
            area.right_top(),
            area.right_bottom(),
            area.left_bottom(),
            area.left_top(),
        ];
        let dots = Shape::dotted_line(&corners, INK, 2.0, 0.5);
        self.ui.painter().extend(dots);
    }

    fn frame(&self, area: Rect, round: u8, response: &Response) {
        let hot = response.hovered() || response.has_focus();
        let line = if hot && response.sense.senses_click() {
            CHOSEN
        } else {
            LINE
        };
        let fill = if response.is_pointer_button_down_on() {
            Color32::from_rgb(229, 241, 251)
        } else {
            PAGE
        };
        self.ui.painter().rect(
            area,
            CornerRadius::same(round),
            fill,
            (1.0, line),
            StrokeKind::Inside,
        );
    }

    pub fn button(&mut self, place: Place, text: &str, access: Access) -> bool {
        let area = place.on(self.origin);
        let response = self.touch(area, text, WidgetType::Button, access);
        self.frame(area, 2, &response);
        let color = match access {
            Access::Open => INK,
            Access::Shut(_) => GREY,
        };
        self.words(area.center(), Align2::CENTER_CENTER, text, color);
        if response.has_focus() {
            self.focus(area.shrink(3.0));
        }
        response.clicked()
    }

    /// The new state when it was clicked.
    pub fn check(&mut self, place: Place, text: &str, on: bool, access: Access) -> Option<bool> {
        let area = place.on(self.origin);
        let open = matches!(access, Access::Open);
        let response = self.touch(area, text, WidgetType::Checkbox, access);
        let square = Rect::from_min_size(
            pos2(area.left(), (area.center().y - 6.5).floor()),
            Vec2::splat(13.0),
        );
        self.frame(square, 2, &response);
        let color = if open { INK } else { GREY };
        if on {
            let at = |x: f32, y: f32| square.min + vec2(x, y);
            let tick = vec![at(3.0, 6.5), at(5.5, 9.0), at(10.0, 4.0)];
            self.ui
                .painter()
                .add(Shape::line(tick, Stroke::new(1.5_f32, color)));
        }
        let at = pos2(area.left() + 17.0, area.center().y);
        let words = self.words(at, Align2::LEFT_CENTER, text, color);
        if response.has_focus() {
            self.focus(words.expand2(vec2(1.0, 0.0)));
        }
        response.clicked().then_some(!on)
    }

    pub fn label(&mut self, place: Place, text: &str) {
        let area = place.on(self.origin);
        self.words(area.left_center(), Align2::LEFT_CENTER, text, INK);
    }

    /// Small words that may take several lines.
    pub fn note(&mut self, place: Place, text: &str, color: Color32) {
        let area = place.on(self.origin);
        let painter = self.ui.painter().with_clip_rect(area);
        let lines = painter.layout(text.into(), font(), color, area.width());
        painter.galley(area.min, lines, color);
    }

    /// ```text
    ///  +- Graphics --------+
    ///  |                   |
    ///  +-------------------+
    /// ```
    pub fn group(&mut self, place: Place, text: &str) {
        let area = place.on(self.origin);
        let area = area.with_min_y(area.top() + 5.0);
        let painter = self.ui.painter();
        painter.rect_stroke(area, 2, (1.0, LINE), StrokeKind::Inside);
        if !text.is_empty() {
            let words = painter.layout_no_wrap(text.into(), font(), INK);
            let at = pos2(
                area.left() + 7.0,
                area.top() - (words.size().y * 0.5).floor(),
            );
            let gap = Rect::from_min_size(at, words.size()).expand2(vec2(1.0, 0.0));
            painter.rect_filled(gap, 0, PAGE);
            painter.galley(at, words, INK);
        }
    }

    /// The box of a drop-down list with the arrow at its right end.
    fn box_with_arrow(&self, area: Rect, response: &Response) {
        self.frame(area, 0, response);
        let side = area.height() - 4.0;
        let arrow = Rect::from_min_size(
            pos2(area.right() - side - 2.0, area.top() + 2.0),
            Vec2::splat(side),
        );
        self.frame(arrow, 2, response);
        let c = arrow.center();
        let tick = vec![
            c + vec2(-3.5, -1.5),
            c + vec2(0.0, 2.0),
            c + vec2(3.5, -1.5),
        ];
        let pen = Stroke::new(1.2_f32, Color32::from_gray(64));
        self.ui.painter().add(Shape::line(tick, pen));
    }

    fn box_area(&self, place: Place, height: f32) -> Rect {
        let area = place.on(self.origin);
        area.with_max_y(area.top() + height)
    }

    /// The list under a box. The line that was clicked.
    fn drop_down(
        &self,
        area: Rect,
        response: &Response,
        items: &[String],
        chosen: Option<usize>,
    ) -> Option<usize> {
        let below = self.ui.ctx().content_rect().bottom() - area.bottom() - 4.0;
        let height = (items.len() as f32 * ROW).min(below.max(8.0 * ROW));
        Popup::from_toggle_button_response(response)
            .anchor(area)
            .gap(0.0)
            .width(area.width())
            .frame(Frame::new().fill(PAGE).stroke((1.0, LINE)))
            .show(|ui| {
                ui.set_width(area.width());
                ui.spacing_mut().item_spacing = Vec2::ZERO;
                ScrollArea::vertical()
                    .max_height(height)
                    .min_scrolled_height(height)
                    .show(ui, |ui| lines(ui, items, chosen, true))
                    .inner
            })
            .and_then(|shown| shown.inner)
    }

    /// A drop-down list. The line that was chosen anew.
    pub fn combo(
        &mut self,
        place: Place,
        items: &[String],
        chosen: Option<usize>,
        access: Access,
    ) -> Option<usize> {
        self.combo_box(place, (21.0, 1.0), items, chosen, access)
    }

    /// The list of programs: higher, and with room for icons in the original.
    pub fn program_combo(
        &mut self,
        place: Place,
        items: &[String],
        chosen: Option<usize>,
        access: Access,
    ) -> Option<usize> {
        self.combo_box(place, (22.0, 7.0), items, chosen, access)
    }

    fn combo_box(
        &mut self,
        place: Place,
        (height, indent): (f32, f32),
        items: &[String],
        chosen: Option<usize>,
        access: Access,
    ) -> Option<usize> {
        let area = self.box_area(place, height);
        let text = chosen.and_then(|n| items.get(n)).map_or("", String::as_str);
        let response = self.touch(area, text, WidgetType::ComboBox, access);
        self.box_with_arrow(area, &response);
        let room = area.with_max_x(area.right() - height + 2.0).shrink(2.0);
        let mut color = match access {
            Access::Open => INK,
            Access::Shut(_) => GREY,
        };
        if response.has_focus() {
            self.ui.painter().rect_filled(room, 0, CHOSEN);
            color = Color32::WHITE;
        }
        self.ui.painter().with_clip_rect(room).text(
            room.left_center() + vec2(indent, 0.0),
            Align2::LEFT_CENTER,
            text,
            font(),
            color,
        );
        let clicked = self.drop_down(area, &response, items, chosen);
        let stepped = step(self.ui, &response, Arrows::All, items.len(), chosen);
        clicked.or(stepped).filter(|new| Some(*new) != chosen)
    }

    /// A drop-down list whose text can be typed. The text when it is done.
    pub fn typed_combo(&mut self, place: Place, text: &mut String, items: &[String]) -> bool {
        let area = self.box_area(place, 21.0);
        let arrow = area.with_min_x(area.right() - 19.0);
        let button = self.touch(arrow, "Sizes", WidgetType::Link, Access::Open);
        self.box_with_arrow(area, &button);
        let room = area.with_max_x(arrow.left()).shrink(1.0);
        let field = self.edit(room, text, 9);
        let chosen = items.iter().position(|item| item == text);
        let clicked = self.drop_down(area, &button, items, chosen);
        // Left and right move in the text.
        let stepped = step(self.ui, &field, Arrows::UpAndDown, items.len(), chosen);
        if let Some(new) = clicked.or(stepped) {
            text.clone_from(&items[new]);
            return true;
        }
        field.lost_focus()
    }

    fn edit(&mut self, area: Rect, text: &mut String, limit: usize) -> Response {
        let edit = TextEdit::singleline(text)
            .id(self.ui.id().with((area.min.x as i32, area.min.y as i32)))
            .frame(false)
            .margin(egui::Margin::symmetric(4, 0))
            .char_limit(limit)
            .vertical_align(egui::Align::Center)
            .interactive(!self.behind);
        self.ui.put(area, edit)
    }

    /// A text of one line.
    pub fn field(&mut self, place: Place, text: &mut String, hint: &str) -> Response {
        let area = place.on(self.origin);
        self.ui
            .painter()
            .rect(area, 0, PAGE, (1.0, LINE), StrokeKind::Inside);
        let response = self.edit(area.shrink(1.0), text, usize::MAX);
        if text.is_empty() && !response.has_focus() {
            let at = area.left_center() + vec2(5.0, 0.0);
            self.words(at, Align2::LEFT_CENTER, hint, GREY);
        }
        response
    }

    /// The line that was clicked, or the next one by the arrow keys.
    pub fn list(&mut self, place: Place, items: &[String], chosen: Option<usize>) -> Option<usize> {
        let area = place.on(self.origin);
        self.ui
            .painter()
            .rect(area, 0, PAGE, (1.0, LINE), StrokeKind::Inside);
        let live = !self.behind;
        let mut inside = self.ui.new_child(
            egui::UiBuilder::new()
                .id_salt(place)
                .max_rect(area.shrink(1.0)),
        );
        inside.spacing_mut().item_spacing = Vec2::ZERO;
        let clicked = ScrollArea::vertical()
            .auto_shrink([false, false])
            .show(&mut inside, |ui| lines(ui, items, chosen, live))
            .inner;
        let focus = self.ui.interact(
            area,
            self.ui.id().with(("list", place)),
            Sense::focusable_noninteractive(),
        );
        if clicked.is_some() {
            focus.request_focus();
        }
        let stepped = step(self.ui, &focus, Arrows::All, items.len(), chosen);
        clicked.or(stepped)
    }

    /// ```text
    /// +------+--------+--------+
    /// | this | that   | other  |
    /// |      +--------+--------+----+
    /// |                             |
    /// +-----------------------------+
    /// ```
    pub fn tabs(&mut self, place: Place, names: &[String], chosen: usize) -> usize {
        const HEIGHT: f32 = 21.0;
        let area = place.on(self.origin);
        let page = area.with_min_y(area.top() + HEIGHT - 1.0);
        let painter = self.ui.painter().clone();
        painter.rect(page, 0, PAGE, (1.0, LINE), StrokeKind::Inside);
        let row = self.ui.interact(
            area.with_max_y(page.top()),
            self.ui.id().with("tabs"),
            Sense::focusable_noninteractive(),
        );
        let mut next = chosen;
        let mut x = area.left() + 2.0;
        for (n, name) in names.iter().enumerate() {
            let words = painter.layout_no_wrap(name.clone(), font(), INK);
            let width = (words.size().x + 18.0).round();
            let mut tab = Rect::from_min_size(pos2(x, area.top() + 2.0), vec2(width, HEIGHT - 2.0));
            x += width - 1.0;
            // The row of tabs is one stop of the Tab key, the arrow keys go on.
            let response = self.touch(tab, name, WidgetType::Link, Access::Open);
            if response.clicked() {
                next = n;
                row.request_focus();
            }
            let round = CornerRadius {
                nw: 2,
                ne: 2,
                sw: 0,
                se: 0,
            };
            let mut at = tab.min + vec2(6.0, 3.0);
            if n == chosen {
                tab = tab.expand2(vec2(2.0, 0.0)).with_min_y(tab.top() - 2.0);
                at.y -= 1.0;
            }
            let fill = if n == chosen { PAGE } else { FACE };
            painter.rect(tab, round, fill, (1.0, LINE), StrokeKind::Inside);
            if n == chosen {
                // The chosen tab has no line towards its page.
                let foot = Rect::from_min_max(
                    pos2(tab.left() + 1.0, tab.bottom() - 1.0),
                    pos2(tab.right() - 1.0, tab.bottom() + 1.0),
                );
                painter.rect_filled(foot, 0, PAGE);
            }
            painter.galley(at, words.clone(), INK);
            if n == chosen && row.has_focus() {
                self.focus(Rect::from_min_size(at, words.size()).expand(1.0));
            }
        }
        step(self.ui, &row, Arrows::All, names.len(), Some(chosen)).unwrap_or(next)
    }

    /// Where the pages of the tabs begin.
    pub fn page(&mut self) -> Kit<'_> {
        Kit {
            origin: self.origin + vec2(13.0, 168.0),
            behind: self.behind,
            ui: self.ui,
        }
    }

    /// A picture as high as its place. It is clicked like a link.
    pub fn picture(&mut self, place: Place, picture: &Picture, name: &str) -> bool {
        let mut area = place.on(self.origin);
        let size = picture.size();
        area.set_width((area.height() * size.x / size.y).floor());
        let response = self.touch(area, name, WidgetType::Link, Access::Open);
        picture.paint(self.ui.painter(), area);
        response.on_hover_cursor(CursorIcon::PointingHand).clicked()
    }

    /// The area of a place, for something drawn by hand.
    pub fn canvas(&mut self, place: Place, name: &str) -> (Rect, bool) {
        let area = place.on(self.origin);
        let response = self.touch(area, name, WidgetType::Link, Access::Open);
        (area, response.clicked())
    }

    /// One piece of a text with links. Returns where the next one goes, and
    /// whether this one was clicked.
    pub fn link(&mut self, at: Pos2, text: &str) -> (Pos2, bool) {
        let words = self.ui.painter().layout_no_wrap(text.into(), font(), LINK);
        let area = Rect::from_min_size(at, words.size());
        let response = self
            .touch(area, text, WidgetType::Link, Access::Open)
            .on_hover_cursor(CursorIcon::PointingHand);
        let painter = self.ui.painter();
        painter.galley(at, words, LINK);
        painter.hline(area.x_range(), area.bottom() - 1.0, (1.0, LINK));
        (area.right_top(), response.clicked())
    }

    pub fn text(&mut self, at: Pos2, text: &str) -> Pos2 {
        self.words(at, Align2::LEFT_TOP, text, INK).right_top()
    }

    pub fn corner(&self, place: Place) -> Pos2 {
        place.on(self.origin).min
    }

    /// A text of many lines, edited as it stands, with some of it marked.
    pub fn text_box(&mut self, place: Place, text: &mut String, mark: &mut Mark) {
        let area = place.on(self.origin);
        self.ui
            .painter()
            .rect(area, 0, PAGE, (1.0, LINE), StrokeKind::Inside);
        let live = !self.behind;
        let mut inside = self.ui.new_child(
            egui::UiBuilder::new()
                .id_salt("text box")
                .max_rect(area.shrink(1.0)),
        );
        ScrollArea::both()
            .auto_shrink([false, false])
            .scroll_bar_visibility(egui::scroll_area::ScrollBarVisibility::AlwaysVisible)
            .show_viewport(&mut inside, |ui, seen| {
                // Long lines go on to the right.
                let mut one_line_each = |ui: &Ui, text: &dyn egui::TextBuffer, _: f32| {
                    ui.painter()
                        .layout_no_wrap(text.as_str().to_owned(), font(), INK)
                };
                let output = TextEdit::multiline(text)
                    .id_salt("text")
                    .frame(false)
                    .margin(egui::Margin::symmetric(5, 2))
                    .desired_width(seen.width() - 12.0)
                    .clip_text(false)
                    .min_size(seen.size())
                    .interactive(live)
                    .lock_focus(true)
                    .layouter(&mut one_line_each)
                    .show(ui);
                let Some(found) = mark.found() else { return };
                let edge = |at| {
                    let place = output.galley.pos_from_cursor(egui::text::CCursor::new(at));
                    place.translate(output.galley_pos.to_vec2())
                };
                let area = edge(found.from).union(edge(found.to));
                ui.painter()
                    .rect_filled(area, 0, CHOSEN.gamma_multiply(0.45));
                if matches!(mark, Mark::New(_)) {
                    ui.scroll_to_rect(area.expand2(vec2(0.0, 4.0 * ROW)), None);
                    *mark = Mark::Old(found);
                }
            });
    }

    pub fn area(&self, place: Place) -> Rect {
        place.on(self.origin)
    }
}

/// What "Find" marks in a text.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum Mark {
    None,
    /// Not shown yet: the text moves to it.
    New(Found),
    Old(Found),
}

impl Mark {
    pub fn found(self) -> Option<Found> {
        match self {
            Self::None => None,
            Self::New(found) | Self::Old(found) => Some(found),
        }
    }
}

/// Characters of a text, from one up to another.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct Found {
    pub from: usize,
    pub to: usize,
}

/// The next place of some words, whatever their capitals, after one place
/// or else from the start.
pub fn find_next(text: &str, words: &str, after: usize) -> Option<Found> {
    if words.is_empty() {
        return None;
    }
    let fold = |text: &str| -> Vec<char> {
        // One character for one, so that the places stay.
        text.chars()
            .map(|c| c.to_lowercase().next().unwrap_or(c))
            .collect()
    };
    let (text, words) = (fold(text), fold(words));
    let search = |from: usize| {
        let rest = text.get(from.min(text.len())..)?;
        let place = rest.windows(words.len()).position(|part| part == words)?;
        Some(from + place)
    };
    let from = search(after).or_else(|| search(0))?;
    Some(Found {
        from,
        to: from + words.len(),
    })
}

/// The lines of a list, one of them chosen. The line that was clicked.
fn lines(ui: &mut Ui, items: &[String], chosen: Option<usize>, live: bool) -> Option<usize> {
    let mut clicked = None;
    for (n, item) in items.iter().enumerate() {
        let sense = if live { Sense::click() } else { Sense::hover() };
        let (area, _) = ui.allocate_exact_size(vec2(ui.available_width(), ROW), Sense::hover());
        // Not a stop of the Tab key: the list as a whole is one.
        let response = ui.interact(area, ui.id().with(n), sense - Sense::FOCUSABLE);
        response.widget_info(|| {
            WidgetInfo::selected(WidgetType::SelectableLabel, live, chosen == Some(n), item)
        });
        let mut color = INK;
        if chosen == Some(n) {
            ui.painter().rect_filled(area, 0, CHOSEN);
            color = Color32::WHITE;
        }
        ui.painter().text(
            area.left_center() + vec2(1.0, 0.0),
            Align2::LEFT_CENTER,
            item,
            font(),
            color,
        );
        if response.clicked() {
            clicked = Some(n);
        }
    }
    clicked
}

#[derive(Clone, Copy, Eq, PartialEq)]
enum Arrows {
    UpAndDown,
    /// And Home and End.
    All,
}

/// The line, or the tab, that the arrow keys lead to from the chosen one.
fn step(
    ui: &Ui,
    list: &Response,
    arrows: Arrows,
    count: usize,
    chosen: Option<usize>,
) -> Option<usize> {
    if !list.has_focus() {
        return None;
    }
    // Or the arrows would lead to another control.
    let filter = egui::EventFilter {
        horizontal_arrows: true,
        vertical_arrows: true,
        ..Default::default()
    };
    ui.memory_mut(|m| m.set_focus_lock_filter(list.id, filter));
    let last = count.checked_sub(1)?;
    ui.input_mut(|input| {
        let mut key = |key| input.consume_key(egui::Modifiers::NONE, key);
        let now = chosen.unwrap_or(0);
        if key(Key::ArrowDown) {
            Some((now + 1).min(last))
        } else if key(Key::ArrowUp) {
            Some(now.saturating_sub(1))
        } else if arrows == Arrows::UpAndDown {
            None
        } else if key(Key::ArrowRight) {
            Some((now + 1).min(last))
        } else if key(Key::ArrowLeft) {
            Some(now.saturating_sub(1))
        } else if key(Key::Home) {
            Some(0)
        } else if key(Key::End) {
            Some(last)
        } else {
            None
        }
    })
}

/// Two colours, one above the other.
pub fn gradient(painter: &egui::Painter, area: Rect, top: Color32, bottom: Color32) {
    let mut mesh = Mesh::default();
    mesh.colored_vertex(area.left_top(), top);
    mesh.colored_vertex(area.right_top(), top);
    mesh.colored_vertex(area.right_bottom(), bottom);
    mesh.colored_vertex(area.left_bottom(), bottom);
    mesh.add_triangle(0, 1, 2);
    mesh.add_triangle(0, 2, 3);
    painter.add(mesh);
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn dialog_units_are_those_of_windows() {
        // The whole dialog, 426 by 336 units, is 639 by 546 pixels.
        let area = place(0, 0, 426, 336).on(Pos2::ZERO);
        assert_eq!(area.size(), vec2(639.0, 546.0));
        let area = place(87, 9, 153, 192).on(pos2(13.0, 168.0));
        assert_eq!(area.min, pos2(144.0, 183.0));
    }

    #[test]
    fn find_goes_on_and_starts_again() {
        let text = "<HD+> = 1\n<hd+.Settings>";
        let found = |after| find_next(text, "hd+", after).map(|found| (found.from, found.to));
        assert_eq!(found(0), Some((1, 4)));
        assert_eq!(found(4), Some((11, 14)));
        assert_eq!(found(14), Some((1, 4)));
        assert_eq!(found(999), Some((1, 4)));
        assert_eq!(find_next(text, "", 0), None);
        assert_eq!(find_next(text, "none", 0), None);
        assert_eq!(
            find_next("\u{416}\u{416}hd", "HD", 0),
            Some(Found { from: 2, to: 4 })
        );
    }
}
