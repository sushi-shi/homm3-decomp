//! Original painted scenery and emblems for Play and vector landscapes for the presets.
use crate::catalog::Preset;
use crate::theme::{self, BRASS, GOLD, IVORY, SHADE, diamond, rgb};
use eframe::egui::{
    self, Color32 as Color, IconData, Mesh, Painter, Pos2, Rect, Shape, Stroke, Vec2, vec2,
};

/// The same compass mark in a small RGBA surface for the window manager.
pub fn icon() -> IconData {
    let mut rgba = Vec::with_capacity(64 * 64 * 4);
    for y in 0..64 {
        for x in 0..64 {
            let dx = (x as f32 - 31.5).abs();
            let dy = (y as f32 - 31.5).abs();
            let radius = dx.hypot(dy);
            let color = if dx / 7.0 + dy / 17.0 <= 1.0 {
                if x < 32 { IVORY } else { GOLD }
            } else if (23.0..=26.0).contains(&radius)
                || (dx.max(dy) - 26.0).abs() + dx.min(dy) < 5.0
            {
                GOLD
            } else if radius <= 28.0 {
                SHADE
            } else {
                Color::TRANSPARENT
            };
            rgba.extend_from_slice(&color.to_array());
        }
    }
    IconData {
        rgba,
        width: 64,
        height: 64,
    }
}

/// Keep a few fixed texture sizes in the window. A single bilinear sample
/// loses the fine gold edges when a large emblem shrinks to a toolbar icon.
fn texture(
    p: &Painter,
    name: &'static str,
    bytes: &'static [u8],
    side: Option<u32>,
) -> egui::TextureId {
    let ctx = p.ctx();
    let key = egui::Id::new((name, side));
    if let Some(texture) = ctx.data(|d| d.get_temp::<egui::TextureHandle>(key)) {
        return texture.id();
    }
    let mut image = image::load_from_memory(bytes).expect("embedded launcher painting");
    if let Some(side) = side {
        image = image.resize_exact(side, side, image::imageops::FilterType::Lanczos3);
    }
    let size = [image.width() as usize, image.height() as usize];
    let image = egui::ColorImage::from_rgba_unmultiplied(size, &image.into_rgba8());
    let handle = ctx.load_texture(name, image, egui::TextureOptions::LINEAR);
    let id = handle.id();
    ctx.data_mut(|d| d.insert_temp(key, handle));
    id
}

/// Keep the tower and dragon visible while resizing. Crop from the
/// left or bottom edge of the painting before it touches the controls.
/// +--------------+
/// |     /\    @ |
/// |    /  \   | |
/// +--------------+
pub fn citadel(p: &Painter, rect: Rect) {
    let scale = rect.aspect_ratio() / (4.0 / 3.0);
    let uv = Rect::from_min_max(
        egui::pos2((1.0 - scale).clamp(0.0, 0.30), 0.0),
        egui::pos2(1.0, scale.recip().clamp(0.74, 1.0)),
    );
    let image = texture(p, "Citadel", include_bytes!("../art/citadel.png"), None);
    p.image(image, rect, uv, Color::WHITE);
}

/// +-------+-------+
/// |shield | sword |
/// +-------+-------+
/// | bird  | book  |
/// +-------+-------+
pub fn emblem(p: &Painter, rect: Rect, preset: Preset) {
    let (x, y) = match preset {
        Preset::Vanilla => (0.0, 0.0),
        Preset::WoG => (0.5, 0.0),
        Preset::Era | Preset::Released => (0.0, 0.5),
        Preset::AdvancedClasses => (0.5, 0.5),
    };
    let uv = Rect::from_min_size(egui::pos2(x, y), vec2(0.5, 0.5)).shrink(0.001);
    let side = match (rect.width() * p.ctx().pixels_per_point()) as u32 {
        0..=48 => Some(88),
        49..=80 => Some(160),
        81..=280 => Some(438),
        _ => None,
    };
    let image = texture(p, "Emblems", include_bytes!("../art/emblems.png"), side);
    p.image(
        image,
        rect.translate(vec2(1.5, 2.5)),
        uv,
        Color::from_black_alpha(176),
    );
    p.image(image, rect, uv, Color::WHITE);
}

/// Compass and flared crown for a custom profile.
pub fn crest(p: &Painter, c: Pos2) {
    for (r, color) in [(21.0, BRASS), (17.0, GOLD)] {
        p.circle_stroke(c, r, (1.0, color));
    }
    for i in 0..4 {
        let v = Vec2::angled(std::f32::consts::FRAC_PI_2 * i as f32);
        diamond(p, c + 22.0 * v, 4.2, GOLD);
        diamond(p, c + 22.0 * v, 1.8, SHADE);
    }
    for side in [-1.0, 1.0] {
        let pt = |x: f32, y| c + vec2(side * x, y);
        p.add(Shape::convex_polygon(
            vec![pt(0.0, -13.0), pt(5.5, 1.0), pt(0.0, 12.0)],
            if side > 0.0 { BRASS } else { IVORY },
            Stroke::NONE,
        ));
        p.add(Shape::convex_polygon(
            vec![pt(12.0, -6.0), pt(8.5, 4.0), pt(4.0, 8.0), pt(7.5, 0.0)],
            GOLD,
            Stroke::NONE,
        ));
    }
}

struct Palette {
    sky: Color,
    horizon: Color,
    light: Color,
    ridge: Color,
    rock: Color,
    shadow: Color,
}

// Each swatch runs from sky through silhouettes, in draw order.
fn palette(preset: Preset) -> Palette {
    let [sky, horizon, light, ridge, rock, shadow] = match preset {
        Preset::Vanilla => [0x385b79, 0xffc674, 0xffedb5, 0x997873, 0x38535a, 0x152d34],
        Preset::WoG => [0x2d233b, 0xe34925, 0xffb345, 0x792938, 0x4f2635, 0x261d2b],
        Preset::Era | Preset::Released => [0x102e52, 0x54d8c8, 0xb5fff1, 0x348b98, 0x21536a, 0x10283e],
        Preset::AdvancedClasses => [0x29214d, 0xb982ba, 0xffd0d2, 0x6a5895, 0x373a62, 0x1b1b38],
    }
    .map(rgb);
    Palette {
        sky,
        horizon,
        light,
        ridge,
        rock,
        shadow,
    }
}

/// Each scene fills a 240 by 140 frame, cropped to its card.
/// +-----------------------+
/// |     *      @          |   @ = sun or moon
/// |      +     |     +    |   | = foreground landmark
/// |    +---+  ###   +--+  |
/// +-----------------------+
struct Scene {
    p: Painter,
    frame: Rect,
    colors: Palette,
}

impl Scene {
    fn at(&self, x: f32, y: f32) -> Pos2 {
        self.frame.left_top() + self.frame.size() * vec2(x / 240.0, y / 140.0)
    }

    fn line(&self, x: f32, y: f32, end_x: f32, end_y: f32, width: f32, color: Color) {
        self.p
            .line_segment([self.at(x, y), self.at(end_x, end_y)], (width, color));
    }

    fn block(&self, x: f32, y: f32, width: f32, height: f32, color: Color) {
        let rect = Rect::from_two_pos(self.at(x, y), self.at(x + width, y + height));
        self.p.rect_filled(rect, 0, color);
    }

    fn polygon(&self, points: &[(f32, f32)], color: Color) {
        self.p.add(Shape::convex_polygon(
            points.iter().map(|&(x, y)| self.at(x, y)).collect(),
            color,
            Stroke::NONE,
        ));
    }

    fn sky(&self, x: f32, y: f32, radius: f32) {
        let c = &self.colors;
        let upper = self.frame.with_max_y(self.at(0.0, 100.0).y);
        theme::gradient(&self.p, upper, c.sky, c.horizon);
        theme::gradient(
            &self.p,
            self.frame.with_min_y(upper.bottom()),
            c.horizon,
            c.rock,
        );
        for n in 0..45 {
            let at = self.at((n * 73 % 239) as f32, (n * n * 79 % 62) as f32);
            self.p
                .circle_filled(at, (n % 3 + 1) as f32 * 0.35, c.light.gamma_multiply(0.55));
        }
        let center = self.at(x, y);
        let r = radius * self.frame.height() / 140.0;
        let mut glow = Mesh::default();
        glow.colored_vertex(center, c.light.gamma_multiply(0.65));
        for n in 0..=48 {
            let v = Vec2::angled(n as f32 * std::f32::consts::TAU / 48.0);
            glow.colored_vertex(center + v * (r + 44.0), Color::TRANSPARENT);
            if n > 0 {
                glow.add_triangle(0, n, n + 1);
            }
        }
        self.p.add(glow);
        self.p.circle_filled(center, r, c.light);
    }

    fn mountains(&self, seed: i32, base: f32, color: Color) {
        let height = |n: i32| {
            let k = (n + seed) as f32;
            base + (k * 1.9).sin() * 5.0 + (k * 0.51).cos() * 11.0 - ((n as f32 - 15.0).abs() * 1.8)
        };
        // Shared vertices prevent antialiasing gaps between adjacent slopes.
        let mut ridge = Mesh::default();
        for i in 0..=30 {
            let x = i as f32 * 8.0;
            ridge.colored_vertex(self.at(x, height(i)), color);
            ridge.colored_vertex(self.at(x, 141.0), self.colors.shadow);
            if i > 0 {
                let v = 2 * i as u32;
                ridge.add_triangle(v - 2, v - 1, v);
                ridge.add_triangle(v - 1, v, v + 1);
            }
        }
        self.p.add(ridge);
    }

    fn forest(&self) {
        for i in 0..45 {
            let x = i as f32 * 5.6;
            let y = 131.0 - (x - 120.0).abs() * 0.18 - (i * 13 % 11) as f32 * 1.4;
            let half = (140.0 - y) * 0.22;
            self.polygon(
                &[(x, y), (x - half, 140.0), (x + half, 140.0)],
                self.colors.shadow,
            );
        }
    }

    fn citadel(&self) {
        let c = &self.colors;
        self.polygon(
            &[(69.0, 140.0), (113.0, 85.0), (189.0, 90.0), (239.0, 140.0)],
            c.shadow,
        );
        self.block(120.0, 66.0, 60.0, 29.0, c.shadow);
        for (x, y, w) in [
            (149.0, 40.0, 18.0),
            (127.0, 53.0, 12.0),
            (171.0, 57.0, 14.0),
            (110.0, 73.0, 10.0),
            (185.0, 70.0, 11.0),
        ] {
            self.block(x - w * 0.5, y, w, 97.0 - y, c.shadow);
            self.block(x - w * 0.5, y, w * 0.28, 92.0 - y, c.rock);
            self.polygon(
                &[
                    (x - w * 0.7, y + 1.0),
                    (x, y - w * 1.35),
                    (x + w * 0.7, y + 1.0),
                ],
                c.shadow,
            );
            self.polygon(
                &[
                    (x - w * 0.7, y + 1.0),
                    (x, y - w * 1.35),
                    (x - w * 0.15, y + 1.0),
                ],
                c.rock,
            );
            self.block(x - w * 0.61, y, w * 1.22, 2.4, c.shadow);
            for row in 0..2 {
                self.block(x - 0.8, y + 5.0 + row as f32 * 9.0, 1.6, 4.0, c.light);
            }
        }
        for x in [127.0, 149.0, 171.0] {
            let y = if x == 149.0 { 7.0 } else { 29.0 };
            self.line(x, y, x, y + 21.0, 1.0, c.shadow);
            self.polygon(&[(x, y), (x + 15.0, y + 3.0), (x, y + 6.0)], rgb(0xb24532));
        }
    }

    fn volcano(&self) {
        let c = &self.colors;
        for side in [-1.0, 1.0] {
            let t = |x: f32| 120.0 + side * x;
            self.polygon(
                &[
                    (t(0.0), 50.0),
                    (t(14.0), 42.0),
                    (t(124.0), 130.0),
                    (t(0.0), 140.0),
                ],
                c.shadow,
            );
            self.polygon(
                &[(t(7.0), 51.0), (t(14.0), 42.0), (t(101.0), 111.0)],
                c.rock,
            );
            self.polygon(
                &[(t(1.0), 54.0), (t(14.0), 42.0), (t(50.0), 84.0)],
                c.horizon,
            );
            self.polygon(&[(t(0.0), 53.0), (t(14.0), 42.0), (t(18.0), 52.0)], c.light);
            for (x, y, dx, dy) in [
                (12.0, 48.0, 20.0, 67.0),
                (20.0, 67.0, 47.0, 87.0),
                (47.0, 87.0, 56.0, 106.0),
            ] {
                self.line(t(x), y, t(dx), dy, 2.1, c.horizon);
                self.line(t(x), y, t(dx), dy, 0.8, c.light);
            }
        }
        for i in 0..24 {
            let x = (i * 37 % 83) as f32 + 79.0;
            let y = (i * 23 % 40) as f32 + 3.0;
            self.line(x, y, x + (120.0 - x) / 6.0, y + 4.0, 1.2, c.light);
        }
    }

    fn spire(&self) {
        let c = &self.colors;
        let center = self.at(120.0, 56.0);
        let r = self.frame.height() / 4.0;
        for radius in [r, r + 4.0] {
            self.p.circle_stroke(center, radius, (1.0, c.light));
        }
        for i in 0..8 {
            let a = Vec2::angled(i as f32 * std::f32::consts::FRAC_PI_4);
            diamond(&self.p, center + a * (r + 2.0), 4.0, c.light);
        }
        for (x, y, w) in [
            (120.0, 66.0, 19.0),
            (91.0, 82.0, 11.0),
            (149.0, 82.0, 11.0),
            (70.0, 102.0, 8.0),
            (170.0, 102.0, 8.0),
        ] {
            self.polygon(
                &[
                    (x - w, 139.0),
                    (x - w * 0.42, y + 13.0),
                    (x, y),
                    (x + w, 139.0),
                ],
                c.shadow,
            );
            self.polygon(
                &[
                    (x, y),
                    (x + w * 0.4, y + 12.0),
                    (x + w, 139.0),
                    (x + 1.0, 139.0),
                ],
                c.rock,
            );
            self.line(x, y + 7.0, x, y + 25.0, 1.5, c.light);
        }
        self.polygon(
            &[(120.0, 28.0), (130.0, 44.0), (120.0, 59.0), (110.0, 44.0)],
            c.rock,
        );
        self.polygon(&[(120.0, 28.0), (130.0, 44.0), (120.0, 44.0)], IVORY);
        self.polygon(&[(120.0, 59.0), (120.0, 44.0), (110.0, 44.0)], GOLD);
    }

    fn standards(&self) {
        let c = &self.colors;
        for (x, y, banner) in [
            (77.0, 34.0, rgb(0x235f68)),
            (163.0, 34.0, rgb(0x973b54)),
            (120.0, 18.0, rgb(0x364993)),
        ] {
            self.block(x - 1.6, y - 3.0, 3.2, 140.0, c.shadow);
            self.line(x - 18.0, y, x + 18.0, y, 2.0, GOLD);
            diamond(&self.p, self.at(x, y - 5.0), 4.0, IVORY);
            self.polygon(
                &[
                    (x - 14.0, y + 1.0),
                    (x + 14.0, y + 1.0),
                    (x + 14.0, y + 43.0),
                    (x, y + 55.0),
                    (x - 14.0, y + 43.0),
                ],
                banner,
            );
            for sign in [-1.0, 1.0] {
                self.line(
                    x + sign * 11.0,
                    y + 2.0,
                    x + sign * 11.0,
                    y + 42.0,
                    1.0,
                    GOLD,
                );
                self.line(x + sign * 11.0, y + 42.0, x, y + 51.0, 1.0, GOLD);
            }
            diamond(&self.p, self.at(x, y + 24.0), 8.0, IVORY);
            diamond(&self.p, self.at(x, y + 24.0), 4.0, banner);
        }
    }
}

pub fn vista(painter: &Painter, frame: Rect, preset: Preset) {
    let s = Scene {
        p: painter.with_clip_rect(frame),
        frame,
        colors: palette(preset),
    };
    let (x, y, radius) = match preset {
        Preset::Vanilla => (72.0, 58.0, 24.0),
        Preset::WoG => (61.0, 46.0, 15.0),
        Preset::Era | Preset::Released => (120.0, 47.0, 20.0),
        Preset::AdvancedClasses => (176.0, 42.0, 20.0),
    };
    s.sky(x, y, radius);
    s.mountains(x as i32, 98.0, s.colors.ridge);
    s.mountains(y as i32, 115.0, s.colors.rock);
    match preset {
        Preset::Vanilla => s.citadel(),
        Preset::WoG => s.volcano(),
        Preset::Era | Preset::Released => s.spire(),
        Preset::AdvancedClasses => s.standards(),
    }
    s.forest();
    theme::gradient(
        &s.p,
        frame.with_min_y(frame.bottom() - 30.0),
        Color::TRANSPARENT,
        SHADE,
    );
}
