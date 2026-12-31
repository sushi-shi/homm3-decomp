//! What the window draws itself: its icon, and stand-ins of our own for the
//! HD mod's pictures when the player's HD folder does not have them.
use crate::kit::{bold, gradient, serif};
use eframe::egui::{
    Align2, Color32, CornerRadius, IconData, Painter, Rect, Stroke, StrokeKind, pos2, vec2,
};

const GOLD: Color32 = Color32::from_rgb(214, 178, 94);
const IVORY: Color32 = Color32::from_rgb(255, 246, 214);

/// ```text
/// +----------+
/// | +------+ |
/// | |  /\  | |
/// | |  \/  | |
/// | +------+ |
/// +----==----+
/// ```
pub fn icon() -> IconData {
    const SIDE: i32 = 64;
    let mut rgba = Vec::new();
    for y in 0..SIDE {
        for x in 0..SIDE {
            let (dx, dy) = ((2 * x - SIDE + 1).abs(), (2 * y - 51).abs());
            let color = if dx + dy <= 20 {
                IVORY
            } else if dx <= 52 && dy <= 32 {
                Color32::from_rgb(150, 12, 12)
            } else if dx <= 60 && dy <= 40
                || (46..=50).contains(&y) && dx <= 12
                || (51..=54).contains(&y) && dx <= 32
            {
                GOLD
            } else {
                Color32::TRANSPARENT
            };
            rgba.extend_from_slice(&color.to_array());
        }
    }
    IconData {
        rgba,
        width: SIDE as u32,
        height: SIDE as u32,
    }
}

/// Red with HD+, blue without it.
///
/// ```text
/// +==========================================+
/// |   HEROES III HD+                         |
/// |   OF MIGHT AND MAGIC                     |
/// +==========================================+
/// ```
pub fn banner(p: &Painter, area: Rect, plus: bool) {
    let (light, dark) = if plus {
        (Color32::from_rgb(168, 8, 8), Color32::from_rgb(104, 0, 0))
    } else {
        (
            Color32::from_rgb(38, 66, 156),
            Color32::from_rgb(18, 34, 96),
        )
    };
    gradient(p, area, light, dark);
    for (inset, width, color) in [
        (0.0, 1.0_f32, Color32::BLACK),
        (1.0, 2.0, GOLD),
        (4.0, 1.0, Color32::from_black_alpha(120)),
        (6.0, 1.0, GOLD),
    ] {
        let line = Stroke::new(width, color);
        p.rect_stroke(area.shrink(inset), 0, line, StrokeKind::Inside);
    }
    let name = if plus {
        "HEROES III HD+"
    } else {
        "HEROES III HD"
    };
    let at = pos2(area.left() + 50.0, area.center().y - 9.0);
    let text = p.layout_no_wrap(name.into(), serif(50.0), IVORY);
    let corner = at - vec2(0.0, text.size().y * 0.5);
    for offset in [vec2(2.0, 3.0), vec2(-1.0, 0.0), vec2(1.0, -1.0)] {
        p.galley_with_override_text_color(corner + offset, text.clone(), Color32::BLACK);
    }
    // Metal: the colour runs down the letters in strips of one pixel.
    let rows = text.size().y.ceil() as usize;
    for row in 0..rows {
        let way = row as f32 / rows as f32;
        let color = if way < 0.5 {
            GOLD.lerp_to_gamma(IVORY, way * 2.0)
        } else {
            IVORY.lerp_to_gamma(GOLD, way * 2.0 - 1.0)
        };
        let strip = Rect::from_min_size(
            corner + vec2(-2.0, row as f32),
            vec2(text.size().x + 4.0, 1.0),
        );
        p.with_clip_rect(strip)
            .galley_with_override_text_color(corner, text.clone(), color);
    }
    p.text(
        pos2(area.left() + 53.0, area.bottom() - 21.0),
        Align2::LEFT_CENTER,
        "OF MIGHT AND MAGIC",
        serif(13.0),
        IVORY,
    );
}

pub fn donate(p: &Painter, area: Rect) {
    gradient(
        p,
        area,
        Color32::from_rgb(255, 244, 224),
        Color32::from_rgb(255, 170, 50),
    );
    let line = Color32::from_rgb(245, 150, 50);
    p.rect_stroke(area, CornerRadius::ZERO, (1.0, line), StrokeKind::Inside);
    p.text(
        area.center(),
        Align2::CENTER_CENTER,
        "Donate",
        bold(14.0),
        Color32::from_rgb(12, 48, 104),
    );
}
