//! Shared paint and typography for the desktop launcher.
use crate::{
    profiles::Storage,
    skin::{Folders, Layer},
};
use eframe::egui::Align2;
use eframe::egui::{
    self, Color32 as Color, Context, FontDefinitions, FontFamily, FontId, Frame, Mesh, Painter,
    Pos2, Rect, Response, RichText, Sense, Shape, Stroke, StrokeKind, TextStyle, Ui, Vec2,
    WidgetInfo, WidgetType, vec2,
};

pub const BG: Color = rgb(0x100e0c);
pub const PANEL: Color = rgb(0x100a06);
pub const RIM: Color = rgb(0xeed773);
pub const RIM_SHADOW: Color = rgb(0xa58e41);
pub const SHADE: Color = rgb(0x0c0907);
pub const EDGE: Color = rgb(0x82683c);
pub const LIT: Color = rgb(0x3f3321);
pub const TEXT: Color = rgb(0xedece8);
pub const MUTED: Color = rgb(0xc2b8a5);
pub const BRASS: Color = rgb(0xb49857);
pub const GOLD: Color = rgb(0xf2cc72);
pub const IVORY: Color = rgb(0xffefbf);
pub const GOOD: Color = rgb(0x83d8ad);
pub const ALERT: Color = rgb(0xffad83);

pub const fn rgb(value: u32) -> Color {
    Color::from_rgb((value >> 16) as u8, (value >> 8) as u8, value as u8)
}

pub fn title(size: f32) -> FontId {
    FontId::new(size, FontFamily::Name("Liberation Serif Bold".into()))
}

pub fn roman(size: f32) -> FontId {
    FontId::new(size, FontFamily::Name("Liberation Serif".into()))
}

pub fn sans(size: f32) -> FontId {
    FontId::new(size, FontFamily::Name("Topics".into()))
}

pub fn set_up(ctx: &Context, storage: Option<&Storage>) {
    let mut fonts = FontDefinitions::default();
    for (name, data) in [
        (
            "Liberation Serif",
            include_bytes!("../fonts/LiberationSerif-Regular.ttf").as_slice(),
        ),
        (
            "Liberation Serif Bold",
            include_bytes!("../fonts/LiberationSerif-Bold.ttf").as_slice(),
        ),
        (
            "Liberation Sans",
            include_bytes!("../fonts/LiberationSans-Bold.ttf").as_slice(),
        ),
    ] {
        fonts
            .font_data
            .insert(name.into(), egui::FontData::from_static(data).into());
        let mut faces = fonts.families[&FontFamily::Proportional].clone();
        faces.insert(0, name.into());
        fonts.families.insert(FontFamily::Name(name.into()), faces);
    }
    let folders = storage.map(Folders::from_store);
    for (name, filename) in [
        ("Topics", "NotoSans-Regular.ttf"),
        ("Buttons", "NotoSans-ExtraBold.ttf"),
    ] {
        let mut faces = fonts.families[&FontFamily::Proportional].clone();
        if name == "Buttons" {
            faces.insert(0, "Liberation Sans".into());
        }
        if let Some(data) = folders.as_ref().and_then(|d| d.font(filename)) {
            fonts.font_data.insert(name.into(), data.into());
            faces.insert(0, name.into());
        }
        fonts.families.insert(FontFamily::Name(name.into()), faces);
    }
    if let Some(folders) = folders {
        folders.install(ctx);
    }
    ctx.set_fonts(fonts);

    ctx.set_theme(egui::Theme::Dark);
    ctx.style_mut(|style| {
        style.text_styles.insert(TextStyle::Heading, title(25.0));
        style
            .text_styles
            .insert(TextStyle::Body, FontId::proportional(15.0));
        style
            .text_styles
            .insert(TextStyle::Small, FontId::proportional(13.0));
        style
            .text_styles
            .insert(TextStyle::Button, FontId::proportional(15.0));
        style
            .text_styles
            .insert(TextStyle::Monospace, FontId::monospace(14.0));
        style.spacing.interact_size = vec2(34.0, 30.0);
        style.spacing.icon_width = 18.0;
        style.spacing.icon_spacing = 12.0;
        style.spacing.item_spacing = vec2(9.0, 7.0);
        style.spacing.scroll.dormant_handle_opacity = 0.46;
        style.spacing.scroll.floating_width = 5.0;
        style.spacing.scroll.floating_allocated_width = 12.0;
        style.spacing.button_padding = vec2(12.0, 6.0);
        let v = &mut style.visuals;
        v.panel_fill = BG;
        v.window_fill = PANEL;
        v.extreme_bg_color = SHADE;
        v.faint_bg_color = LIT;
        v.hyperlink_color = GOLD;
        v.selection.bg_fill = rgb(0x273c76);
        v.selection.stroke = Stroke::new(1.0_f32, IVORY);
        v.window_stroke = Stroke::new(1.0_f32, RIM);
        v.window_corner_radius = 4.into();
        v.menu_corner_radius = 3.into();
        v.widgets.noninteractive.fg_stroke = Stroke::new(1.0_f32, TEXT);
        v.widgets.noninteractive.bg_stroke = Stroke::new(1.0_f32, EDGE);
        for (widget, bg, line, text) in [
            (&mut v.widgets.inactive, rgb(0x22190f), EDGE, IVORY),
            (&mut v.widgets.open, LIT, GOLD, IVORY),
            (&mut v.widgets.hovered, rgb(0x4d402c), GOLD, IVORY),
            (&mut v.widgets.active, rgb(0x55452d), IVORY, IVORY),
        ] {
            widget.weak_bg_fill = bg;
            widget.bg_fill = bg;
            widget.fg_stroke = Stroke::new(1.5_f32, text);
            widget.bg_stroke = Stroke::new(1.0_f32, line);
            widget.corner_radius = 3.into();
            widget.expansion = 0.0;
        }
    });
}

// Leave the Play bar clear even with all eleven script groups plus
// All groups at 830 x 560. Longer profile lists can still scroll.
pub fn dropdown_rows(ui: &mut Ui) {
    let spacing = ui.spacing_mut();
    spacing.interact_size.y = 26.0;
    spacing.button_padding.y = 4.0;
    spacing.item_spacing.y = 2.0;
}

pub fn panel() -> Frame {
    Frame::new()
        .inner_margin(16)
        .fill(Color::from_rgba_unmultiplied(8, 3, 1, 237))
        .stroke(Stroke::new(1.0_f32, RIM_SHADOW))
        .corner_radius(5)
}

pub fn menu_background(ui: &Ui) {
    let area = ui.clip_rect();
    if Layer::MenuTexture.paint(ui.painter(), area) {
        gradient(
            ui.painter(),
            area,
            Color::TRANSPARENT,
            Color::from_black_alpha(100),
        );
    }
}

pub fn heading(ui: &mut Ui, text: &str) {
    ui.label(RichText::new(text).font(title(24.0)).color(IVORY));
}

pub fn caption(ui: &mut Ui, text: &str) {
    ui.label(
        RichText::new(text)
            .size(12.0)
            .extra_letter_spacing(1.3)
            .color(GOLD),
    );
}

pub fn muted(ui: &mut Ui, text: impl Into<String>) {
    ui.label(RichText::new(text).color(MUTED));
}

pub fn gradient(p: &Painter, rect: Rect, top: Color, bottom: Color) {
    let mut mesh = Mesh::default();
    mesh.colored_vertex(rect.left_top(), top);
    mesh.colored_vertex(rect.right_top(), top);
    mesh.colored_vertex(rect.right_bottom(), bottom);
    mesh.colored_vertex(rect.left_bottom(), bottom);
    mesh.add_triangle(0, 1, 2);
    mesh.add_triangle(0, 2, 3);
    p.add(mesh);
}

pub fn border(p: &Painter, rect: Rect, color: Color) {
    p.rect_stroke(rect, 2, Stroke::new(1.0_f32, color), StrokeKind::Inside);
}

pub fn diamond(p: &Painter, c: Pos2, radius: f32, fill: Color) {
    let x = Vec2::X * radius;
    let y = Vec2::Y * radius;
    p.add(Shape::convex_polygon(
        vec![c - x, c - y, c + x, c + y],
        fill,
        Stroke::NONE,
    ));
}

/// Custom-painted controls keep focus and keyboard activation via egui.
pub fn button(ui: &mut Ui, size: Vec2, label: &str) -> Response {
    let (_, r) = ui.allocate_exact_size(size, Sense::click());
    r.widget_info(|| WidgetInfo::labeled(WidgetType::Button, r.enabled(), label));
    r.on_hover_cursor(egui::CursorIcon::PointingHand)
}

pub enum Brass {
    Play,
    Gear,
    Tool,
    Manager,
    ShowInfo,
    HideInfo,
}

/// Keep the same button face and label metrics as the Home toolbar.
fn tool_width(ui: &Ui, label: &str) -> f32 {
    let font = FontId::new(11.0, FontFamily::Name("Buttons".into()));
    let text = ui
        .painter()
        .layout_no_wrap(label.into(), font, Color::BLACK);
    (text.size().x + 24.0).ceil().max(58.0)
}

pub fn tool(ui: &mut Ui, label: &str) -> Response {
    brass_button(ui, vec2(tool_width(ui, label), 28.0), label, Brass::Tool)
}

pub fn enabled_tool(ui: &mut Ui, enabled: bool, label: &str) -> Response {
    ui.add_enabled_ui(enabled, |ui| tool(ui, label)).inner
}

pub fn field_width(ui: &Ui, action: &str) -> f32 {
    ui.available_width() - ui.spacing().item_spacing.x - tool_width(ui, action)
}

pub fn text_field(text: &mut String, width: f32) -> egui::TextEdit<'_> {
    egui::TextEdit::singleline(text)
        .desired_width(width - 12.0)
        .margin(egui::Margin::symmetric(6, 3))
        .min_size(vec2(0.0, 28.0))
        .vertical_align(egui::Align::Center)
}

pub fn confirm_buttons(ui: &mut Ui, label: &str, enabled: bool) -> bool {
    let width = tool_width(ui, label) + ui.spacing().item_spacing.x + tool_width(ui, "Cancel");
    ui.horizontal(|ui| {
        ui.add_space((ui.available_width() - width) * 0.5);
        let confirm = enabled_tool(ui, enabled, label).clicked();
        if tool(ui, "Cancel").clicked() {
            ui.close();
        }
        confirm
    })
    .inner
}

/// +-----------+--+   +----------+
/// |   Play    |@ |   |   Tool   |
/// +-----------+--+   +----------+
/// The two Play controls share a straight seam and a diagonal glint.
pub fn brass_button(ui: &mut Ui, size: Vec2, label: &str, kind: Brass) -> Response {
    let r = button(ui, size, label);
    let p = ui.painter();
    let rect = r.rect;
    let down = r.is_pointer_button_down_on();
    let (a, b) = if down {
        (rgb(0x9d712f), rgb(0xefd595))
    } else if r.hovered() || r.has_focus() {
        (rgb(0xf7cd70), rgb(0xffffd6))
    } else {
        match kind {
            Brass::Play => (rgb(0xcca55f), rgb(0xf9df94)),
            Brass::Gear => (rgb(0xcba65d), rgb(0xe2c278)),
            _ => (rgb(0xefd193), rgb(0xf9dc98)),
        }
    };
    let mut corners = egui::CornerRadius::same(3);
    if matches!(kind, Brass::Play) {
        corners.ne = 0;
        corners.se = 0;
    } else if matches!(kind, Brass::Gear) {
        corners.nw = 0;
        corners.sw = 0;
    }
    p.rect_filled(
        rect.translate(vec2(1.0, 2.0)).expand(1.0),
        corners,
        Color::from_black_alpha(143),
    );
    p.rect_filled(rect.expand(0.75), corners, rgb(0x452a11));
    p.rect_filled(rect, corners, b);
    let face = rect.shrink(1.0);
    let mut mesh = Mesh::default();
    for (pos, col) in [
        (face.left_top(), a),
        (face.right_top(), b),
        (face.right_bottom(), a),
        (face.left_bottom(), b),
        (face.center(), b),
    ] {
        mesh.colored_vertex(pos, col);
    }
    for i in 0..4 {
        mesh.add_triangle(i, (i + 1) % 4, 4);
    }
    p.add(mesh);
    let mut y = face.top() + 1.5;
    while y < face.bottom() {
        p.hline(face.x_range(), y, (0.6, Color::from_black_alpha(13)));
        y += 3.0;
    }
    p.rect_stroke(
        rect,
        corners,
        (1.0, Color::from_white_alpha(63)),
        StrokeKind::Inside,
    );
    if r.has_focus() {
        border(p, rect.expand(2.0), IVORY);
    }
    let mut center = rect.center() + vec2(0.0, if down { 1.0 } else { 0.0 });
    let text = match kind {
        Brass::Gear => return r,
        Brass::Manager => {
            let at = rect.left_center() + vec2(12.0, 0.0);
            let area = Rect::from_center_size(at, Vec2::splat(21.0));
            if !Layer::ModManager.paint(p, area) {
                for side in [-1.0, 1.0] {
                    let v = vec2(6.5 * side, 7.0);
                    p.line_segment([at - v, at + v], (2.5, EDGE));
                    let head = at - v;
                    let head_dir = vec2(3.0, -3.0 * side);
                    p.line_segment([head - head_dir, head + head_dir], (4.0, SHADE));
                }
            }
            center += vec2(8.5, -1.5);
            11.0
        }
        Brass::Tool => {
            center.y -= 1.0;
            11.0
        }
        Brass::ShowInfo | Brass::HideInfo => {
            // The shaft and head align to the button rather than a font baseline.
            let sign = if matches!(kind, Brass::HideInfo) {
                1.0
            } else {
                -1.0
            };
            center.x += 0.75;
            let tip = center + vec2(7.0 * sign, 0.0);
            let back = tip - vec2(5.0 * sign, 0.0);
            let stroke = Stroke::new(2.7_f32, Color::BLACK);
            p.line_segment([center - vec2(7.5 * sign, 0.0), tip], stroke);
            p.line(
                vec![back - vec2(0.0, 4.0), tip, back + vec2(0.0, 4.0)],
                stroke,
            );
            return r;
        }
        Brass::Play => {
            center += vec2(-1.0, -2.0);
            20.5
        }
    };
    let font = FontId::new(text, FontFamily::Name("Buttons".into()));
    p.text(center, Align2::CENTER_CENTER, label, font, Color::BLACK);
    r
}
