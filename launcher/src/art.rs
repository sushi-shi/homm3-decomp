//! Everything the launcher draws itself: its icon, the marks of the
//! editions and the plan of the game's screen. No picture of the game's.
use crate::options::{Screen, Size};
use crate::preset::Preset;
use crate::theme::*;
use eframe::egui::{
    self, Align2, Color32 as Color, CornerRadius, IconData, Painter, Rect, Stroke, StrokeKind,
    pos2, vec2,
};

/// The mark of the HD edition for the window manager.
///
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
                if 2 * x < SIDE { IVORY } else { GOLD }
            } else if dx <= 52 && dy <= 32 {
                rgb(0x273c76)
            } else if dx <= 60 && dy <= 40 {
                GOLD
            } else if (46..=50).contains(&y) && dx <= 12 || (51..=54).contains(&y) && dx <= 32 {
                BRASS
            } else {
                Color::TRANSPARENT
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

/// The three editions as monitors. The first has the shape of 800 x 600.
///
/// ```text
/// +------+   +----------+   +----------+
/// |      |   |          |   |        + |
/// +------+   +----------+   +----------+
///   ====        ======         ======
/// ```
pub fn mark(p: &Painter, area: Rect, preset: Preset) {
    let unit = area.height() / 20.0;
    let width = match preset {
        Preset::Complete => 14.0,
        Preset::Hd | Preset::HdPlus => 19.0,
    } * unit;
    let screen = Rect::from_center_size(
        area.center() - vec2(0.0, 1.6 * unit),
        vec2(width, 11.0 * unit),
    );
    let corner = CornerRadius::same((unit * 1.2) as u8);
    p.rect_filled(screen.translate(vec2(unit, unit) * 0.7), corner, SHADE);
    p.rect_filled(screen, corner, BRASS);
    let glass = screen.shrink(1.1 * unit);
    gradient(p, glass, rgb(0x3a5cab), rgb(0x10183c));
    p.rect_stroke(screen, corner, (0.35 * unit, GOLD), StrokeKind::Inside);
    let foot = screen.center_bottom();
    let neck = Rect::from_center_size(foot + vec2(0.0, 1.1 * unit), vec2(2.6, 2.2) * unit);
    p.rect_filled(neck, 0, rgb(0x82683c));
    let base = Rect::from_center_size(foot + vec2(0.0, 2.6 * unit), vec2(8.0, 1.2) * unit);
    p.rect_filled(base, corner, GOLD);
    let center = glass.center();
    match preset {
        Preset::HdPlus => {
            for bar in [vec2(6.6, 2.0), vec2(2.0, 6.6)] {
                p.rect_filled(Rect::from_center_size(center, bar * unit), 0, IVORY);
            }
        }
        Preset::Hd | Preset::Complete => {
            let color = if preset == Preset::Hd { IVORY } else { GOLD };
            diamond(p, center, 2.6 * unit, color);
            diamond(p, center, 1.1 * unit, rgb(0x273c76));
        }
    }
}

/// How many cells of the adventure map a screen shows, the cut ones at the
/// edges included (`TScreenGeometry::Compute`).
pub fn map_cells(size: Size) -> (i32, i32) {
    let cells = |pixels: i32| (pixels + 31) / 32;
    (cells(size.width() - 192), cells(size.height() - 56))
}

/// Land of our own for the plan: water, shore, grass, woods and rock.
pub fn land(column: i32, row: i32) -> Color {
    let (x, y) = (column as f32, row as f32);
    let height = (x * 0.31 + 0.7).sin() * (y * 0.43 + 0.4).cos()
        + 0.55 * (x * 0.17 - y * 0.29).sin()
        + 0.2 * (x * 1.9 + y * 2.3).sin();
    let color = match height {
        h if h < -0.62 => 0x1d3f66,
        h if h < -0.45 => 0x7d6b41,
        h if h < 0.35 => 0x3f5a2b,
        h if h < 0.85 => 0x2d4522,
        _ => 0x59503f,
    };
    // Every second cell is a little darker, so that they can be counted.
    let shade = if (column + row) % 2 == 0 { 0.0 } else { 0.12 };
    rgb(color).lerp_to_gamma(Color::BLACK, shade)
}

/// The adventure screen to scale, in the places the game gives its parts.
/// The dashed frame has the size of the original screen, in the middle,
/// where the game's windows open.
///
/// ```text
/// +---------------------------+------+
/// |   map, 32 pixels a cell   | radar|
/// |    + - - - - - - +        | lists|   200 pixels wide
/// |    :  800 x 600  :        |      |
/// |    + - - - - - - +        | army |
/// +---------------------------+------+
/// | resource bar                     |   48 pixels high
/// +----------------------------------+
///                ======
/// ```
pub fn plan(p: &Painter, area: Rect, size: Size, name: &str) {
    let full = vec2(size.width() as f32, size.height() as f32);
    // The bezel and the foot take their part of the area.
    let room = area.shrink2(vec2(8.0, 0.0));
    let room = Rect::from_min_max(room.min + vec2(0.0, 7.0), room.max - vec2(0.0, 19.0));
    let scale = (room.size() / full).min_elem();
    let screen = Rect::from_center_size(room.center(), full * scale);
    let bezel = screen.expand(6.0);
    p.rect_filled(
        bezel.translate(vec2(2.0, 3.0)),
        5,
        Color::from_black_alpha(130),
    );
    p.rect_filled(bezel, 5, rgb(0x1a1511));
    p.rect_stroke(bezel, 5, (1.0, BRASS), StrokeKind::Inside);
    let foot = bezel.center_bottom();
    p.rect_filled(
        Rect::from_center_size(foot + vec2(0.0, 3.0), vec2(22.0, 6.0)),
        0,
        rgb(0x4b3b22),
    );
    p.rect_filled(
        Rect::from_center_size(foot + vec2(0.0, 7.5), vec2(76.0, 4.0)),
        2,
        BRASS,
    );

    // From here on in the game's own pixels.
    let at = |x: f32, y: f32| screen.min + vec2(x, y) * scale;
    let part = |x: f32, y: f32, w: f32, h: f32| Rect::from_min_max(at(x, y), at(x + w, y + h));
    p.rect_filled(screen, 0, rgb(0x33200f));
    let map = part(8.0, 8.0, full.x - 208.0, full.y - 56.0);
    let clipped = p.with_clip_rect(map.intersect(p.clip_rect()));
    let (columns, rows) = map_cells(size);
    for row in 0..rows {
        for column in 0..columns {
            let (x, y) = (column as f32 * 32.0, 8.0 + row as f32 * 32.0);
            clipped.rect_filled(part(x, y, 32.4, 32.4), 0, land(column, row));
        }
    }
    // The hero stands in the middle column of all and the middle row of the
    // whole ones.
    let whole = (size.height() - 56) / 32;
    let (column, row) = ((columns + 1) / 2 - 1, (whole + 1) / 2 - 1);
    let hero = at(column as f32 * 32.0 + 16.0, row as f32 * 32.0 + 24.0);
    diamond(&clipped, hero, (18.0 * scale).max(3.5), SHADE);
    diamond(&clipped, hero, (13.0 * scale).max(2.5), GOLD);

    let line = Stroke::new(1.0_f32, rgb(0x8c7046));
    let left = full.x - 192.0;
    let frame = |x: f32, y: f32, w: f32, h: f32, fill: u32| {
        let place = part(x, y, w, h);
        p.rect_filled(place, 0, rgb(fill));
        p.rect_stroke(place, 0, line, StrokeKind::Inside);
    };
    frame(left + 22.0, 26.0, 144.0, 144.0, 0x253a1c);
    let lists = full.y - 48.0 - 178.0 - 196.0;
    frame(left + 14.0, 196.0, 48.0, lists - 8.0, 0x1b130b);
    frame(left + 66.0, 196.0, 60.0, lists - 8.0, 0x4a3820);
    frame(left + 130.0, 196.0, 48.0, lists - 8.0, 0x1b130b);
    frame(left + 8.0, full.y - 214.0, 176.0, 164.0, 0x1b130b);
    frame(8.0, full.y - 24.0, full.x - 16.0, 20.0, 0x4a3820);

    if size != Size::ORIGINAL {
        let original = part((full.x - 800.0) / 2.0, (full.y - 600.0) / 2.0, 800.0, 600.0);
        let corners = [
            original.left_top(),
            original.right_top(),
            original.right_bottom(),
            original.left_bottom(),
            original.left_top(),
        ];
        let dashes = egui::Shape::dashed_line(&corners, (1.2, IVORY), 5.0, 4.0);
        p.extend(dashes);
        label(
            p,
            original.left_bottom() + vec2(6.0, -6.0),
            Align2::LEFT_BOTTOM,
            "800 × 600",
            12.0,
        );
    }
    label(
        p,
        pos2(screen.left() + 6.0, screen.top() + 6.0),
        Align2::LEFT_TOP,
        name,
        14.0,
    );
}

/// Words that stay legible on the land.
fn label(p: &Painter, at: egui::Pos2, align: Align2, text: &str, size: f32) {
    let text = p.layout_no_wrap(text.into(), roman(size), IVORY);
    let place = align.anchor_size(at, text.size());
    p.rect_filled(
        place.expand2(vec2(5.0, 2.0)),
        2,
        Color::from_black_alpha(200),
    );
    p.galley(place.min, text, IVORY);
}

/// The size a choice gives on this monitor.
pub fn size_on(screen: Screen, monitor: Option<(i32, i32)>) -> Size {
    match screen {
        Screen::Original => Size::ORIGINAL,
        Screen::Automatic => Size::automatic(monitor.unwrap_or((1920, 1080))),
        Screen::Fixed(size) => size,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn cells_are_counted_as_the_game_counts_them() {
        // The original's 19 columns and 17 rows, then the game's own sum:
        // (800 + 480 - 800 + 608 + 31) / 32 and (720 - 600 + 544 + 31) / 32.
        assert_eq!(map_cells(Size::ORIGINAL), (19, 17));
        assert_eq!(map_cells(Size::new(1280, 720).unwrap()), (34, 21));
    }
}
