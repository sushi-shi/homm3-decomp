//! Shared paint and typography for the desktop launcher.
use eframe::egui::{
    self, Color32 as Color, Context, FontDefinitions, FontFamily, FontId, Frame, Mesh, Painter,
    Pos2, Rect, Response, RichText, Sense, Shape, Stroke, StrokeKind, TextStyle, Ui, Vec2,
    WidgetInfo, WidgetType, vec2,
};

pub const BG: Color = rgb(0x0d1822);
pub const PANEL: Color = rgb(0x142533);
pub const SHADE: Color = rgb(0x0a141e);
pub const EDGE: Color = rgb(0x364853);
pub const LIT: Color = rgb(0x203a46);
pub const TEXT: Color = rgb(0xeee7d9);
pub const MUTED: Color = rgb(0xa6b8bf);
pub const BRASS: Color = rgb(0x937647);
pub const GOLD: Color = rgb(0xe4bb73);
pub const IVORY: Color = rgb(0xffe6ae);
pub const GOOD: Color = rgb(0x83d8ad);
pub const ALERT: Color = rgb(0xffad83);

pub const fn rgb(value: u32) -> Color {
    Color::from_rgb((value >> 16) as u8, (value >> 8) as u8, value as u8)
}

fn heading_family() -> FontFamily {
    FontFamily::Name("Liberation Serif".into())
}

pub fn title(size: f32) -> FontId {
    FontId::new(size, heading_family())
}

pub fn set_up(ctx: &Context) {
    let mut fonts = FontDefinitions::default();
    fonts.font_data.insert(
        "Liberation Serif".into(),
        egui::FontData::from_static(include_bytes!("../fonts/LiberationSerif-Bold.ttf")).into(),
    );
    let mut headings = fonts.families[&FontFamily::Proportional].clone();
    headings.insert(0, "Liberation Serif".into());
    fonts.families.insert(heading_family(), headings);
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
        style.spacing.item_spacing = vec2(9.0, 7.0);
        style.spacing.scroll.dormant_handle_opacity = 0.46;
        style.spacing.scroll.floating_width = 5.0;
        style.spacing.scroll.floating_allocated_width = 6.0;
        style.spacing.button_padding = vec2(12.0, 6.0);
        let v = &mut style.visuals;
        v.panel_fill = BG;
        v.window_fill = PANEL;
        v.extreme_bg_color = SHADE;
        v.faint_bg_color = LIT;
        v.hyperlink_color = GOLD;
        v.selection.bg_fill = rgb(0x345868);
        v.selection.stroke = Stroke::new(1.0_f32, IVORY);
        v.window_stroke = Stroke::new(1.0_f32, BRASS);
        v.window_corner_radius = 4.into();
        v.menu_corner_radius = 3.into();
        v.widgets.noninteractive.fg_stroke = Stroke::new(1.0_f32, TEXT);
        v.widgets.noninteractive.bg_stroke = Stroke::new(1.0_f32, EDGE);
        for (widget, bg, line, text) in [
            (&mut v.widgets.inactive, rgb(0x1b3040), rgb(0x485d66), TEXT),
            (&mut v.widgets.open, LIT, GOLD, IVORY),
            (&mut v.widgets.hovered, rgb(0x2a4652), GOLD, IVORY),
            (&mut v.widgets.active, rgb(0x38596b), IVORY, IVORY),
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

pub fn panel() -> Frame {
    Frame::new()
        .inner_margin(16)
        .fill(PANEL)
        .stroke(Stroke::new(1.0_f32, EDGE))
        .corner_radius(3)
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

pub fn play(ui: &mut Ui, size: Vec2) -> Response {
    let r = button(ui, size, "Play");
    let rect = r.rect;
    let p = ui.painter();
    let (top, bottom, stroke, inner, fg) = if r.is_pointer_button_down_on() {
        (BRASS, GOLD, IVORY, BRASS, SHADE)
    } else if r.hovered() || r.has_focus() {
        (rgb(0xffebb2), rgb(0xe2a14b), IVORY, rgb(0xa5611a), SHADE)
    } else {
        (
            rgb(0xf0cd82),
            rgb(0xb47c34),
            GOLD,
            rgb(0x855627),
            rgb(0x281b10),
        )
    };
    border(p, rect, stroke);
    gradient(p, rect.shrink(3.0), top, bottom);
    border(p, rect.shrink(5.0), inner);
    for side in [-1.0, 1.0] {
        let c = rect.center() + vec2(side * (rect.width() / 2.0 - 16.0), 0.0);
        diamond(p, c, 4.0, inner);
    }
    let c = rect.center() - Vec2::X * 33.0;
    p.add(Shape::convex_polygon(
        vec![
            c + vec2(-4.0, -7.5),
            c + vec2(7.5, 0.0),
            c + vec2(-4.0, 7.5),
        ],
        fg,
        Stroke::NONE,
    ));
    p.text(
        rect.center() + vec2(10.0, -1.0),
        egui::Align2::CENTER_CENTER,
        "Play",
        title(26.0),
        fg,
    );
    r
}
