//! Optional local theme. Each missing or unusable layer falls back independently.
use crate::{catalog::Preset, profiles::Storage};
use eframe::egui::{self, Color32, Context, FontData, Id, Painter, Rect, TextureHandle};
use std::io::{Cursor, Read};
use std::path::{Path, PathBuf};

#[derive(Clone)]
pub struct Folders(Vec<PathBuf>);

impl Folders {
    pub fn from_store(store: &Storage) -> Self {
        let local = std::env::var_os("H3ERA_THEME_DIR")
            .map(PathBuf::from)
            .filter(|p| p.is_absolute());
        Self(
            local
                .into_iter()
                .chain([store.root().join("theme")])
                .chain(store.resources().ok().map(|root| root.join("theme")))
                .collect(),
        )
    }

    pub fn install(self, ctx: &Context) {
        ctx.data_mut(|d| d.insert_temp(Id::new("theme-folders"), self));
    }

    pub fn font(&self, name: &str) -> Option<FontData> {
        self.0.iter().find_map(|dir| {
            let bytes = read(&dir.join(name), 4 << 20)?;
            // egui expects a valid face at index zero and panics on bad data.
            ab_glyph::FontRef::try_from_slice(&bytes).ok()?;
            Some(FontData::from_owned(bytes))
        })
    }

    fn image(&self, name: &str) -> Option<egui::ColorImage> {
        self.0.iter().find_map(|dir| {
            let bytes = read(&dir.join(name), 24 << 20)?;
            let mut reader =
                image::ImageReader::with_format(Cursor::new(bytes), image::ImageFormat::Png);
            let mut limits = image::Limits::default();
            limits.max_image_width = Some(4096);
            limits.max_image_height = Some(4096);
            limits.max_alloc = Some(64 << 20);
            reader.limits(limits);
            let image = reader.decode().ok()?;
            Some(egui::ColorImage::from_rgba_unmultiplied(
                [image.width() as usize, image.height() as usize],
                &image.into_rgba8(),
            ))
        })
    }
}

fn read(file: &Path, max: u64) -> Option<Vec<u8>> {
    let meta = file.metadata().ok()?;
    if !meta.is_file() || meta.len() > max {
        return None;
    }
    let mut bytes = Vec::new();
    std::fs::File::open(file)
        .ok()?
        .take(max + 1)
        .read_to_end(&mut bytes)
        .ok()?;
    (bytes.len() as u64 <= max).then_some(bytes)
}

#[derive(Clone, Copy)]
pub enum Layer {
    Background(Preset),
    Title(Preset),
    Emblem(Preset),
    Tab(Preset),
    ModManager,
    MenuTexture,
    Settings,
}

impl Layer {
    fn file(self) -> String {
        let (preset, kind) = match self {
            Self::Background(preset) => (preset, "background"),
            Self::Title(preset) => (preset, "title"),
            Self::Emblem(preset) => (preset, "emblem"),
            Self::Tab(preset) => (preset, "tab"),
            Self::MenuTexture => return "mm_texture.png".into(),
            Self::ModManager => return "icon_mm.png".into(),
            Self::Settings => return "settings.png".into(),
        };
        let name = match preset {
            Preset::Vanilla => "vanilla",
            Preset::WoG => "wog",
            Preset::Era => "era",
            Preset::AdvancedClasses => "advanced",
            Preset::Released => "released",
        };
        format!("{name}-{kind}.png")
    }

    /// Cache both hits and misses so the render loop never polls a directory.
    fn texture(self, ctx: &Context) -> Option<TextureHandle> {
        let file = self.file();
        let key = Id::new(("theme", &file));
        if let Some(hit) = ctx.data(|d| d.get_temp::<Option<TextureHandle>>(key)) {
            return hit;
        }
        let folders = ctx.data(|d| d.get_temp::<Folders>(Id::new("theme-folders")))?;
        let texture = folders
            .image(&file)
            .map(|image| {
                let mut options = egui::TextureOptions::LINEAR;
                if matches!(self, Self::MenuTexture) {
                    options.wrap_mode = egui::TextureWrapMode::Repeat;
                }
                ctx.load_texture(file, image, options)
            })
            .or_else(|| match self {
                // These rulesets run under ERA. Share the scene, never the badges.
                Self::Background(Preset::WoG | Preset::AdvancedClasses | Preset::Released) => {
                    Self::Background(Preset::Era).texture(ctx)
                }
                _ => None,
            });
        ctx.data_mut(|d| d.insert_temp(key, texture.clone()));
        texture
    }

    /// The ERA presets share a landscape below the Home title, "As released" the
    /// part of ERA.
    /// A preset with its own image gets a centered, independent view.
    /// +--------+  +--------+--------+--------+
    /// |Vanilla |  |  ERA   |  WoG   |Classes |
    /// +--------+  +--------+--------+--------+
    pub fn banner(p: &Painter, area: Rect, preset: Preset) -> bool {
        let Some(scene) = Self::Background(preset).texture(p.ctx()) else {
            return false;
        };
        let shared = preset != Preset::Vanilla
            && Self::Background(Preset::Era)
                .texture(p.ctx())
                .is_some_and(|t| t.id() == scene.id());
        let (x, width) = if shared {
            let x = match preset {
                Preset::Era | Preset::Released => 0.5,
                Preset::WoG => 1.5,
                _ => 2.5,
            };
            (x / 3.0, 1.0 / 3.0)
        } else {
            (0.5, 1.0)
        };
        let aspect = area.aspect_ratio() * scene.size_vec2().y / scene.size_vec2().x;
        let h = (width / aspect).min(0.52);
        let uv = Rect::from_center_size(egui::pos2(x, 0.66), egui::vec2(h * aspect, h));
        p.image(scene.id(), area, uv, Color32::WHITE);
        true
    }

    pub fn paint(self, p: &Painter, area: Rect) -> bool {
        let Some(texture) = self.texture(p.ctx()) else {
            return false;
        };
        if matches!(self, Self::MenuTexture) {
            // Tile the leather at its native size. The menu can grow in both directions.
            // +-----+-----+--+
            // |     |     |  |
            // +-----+-----+--+
            let uv = Rect::from_min_size(egui::Pos2::ZERO, area.size() / texture.size_vec2());
            p.image(texture.id(), area, uv, Color32::from_gray(188));
            return true;
        }
        let rect = if matches!(self, Self::Background(_)) {
            area
        } else {
            let fit = area.size() / texture.size_vec2();
            Rect::from_center_size(area.center(), texture.size_vec2() * fit.min_elem())
        };
        let mut uv = Rect::ZERO.with_max_x(1.0).with_max_y(1.0);
        if matches!(self, Self::Background(_)) {
            // Keep the edge pixels under the bevel on each side.
            let canvas = Rect::from_min_max(
                rect.min + egui::vec2(1.5, 0.25),
                rect.max - egui::vec2(0.5, 0.75),
            );
            uv = egui::emath::RectTransform::from_to(canvas, uv).transform_rect(rect);
        }
        if matches!(self, Self::Emblem(_) | Self::Title(_)) {
            // Draw a soft shadow in concentric rings, leaving the texture unmodified.
            for (radius, alpha) in [(2.5, 33), (5.0, 18), (8.0, 11)] {
                for step in 0..8 {
                    let delta =
                        egui::Vec2::angled(step as f32 * std::f32::consts::FRAC_PI_4) * radius;
                    let shade = rect.translate(delta + egui::vec2(1.0, 2.0));
                    p.image(texture.id(), shade, uv, Color32::from_black_alpha(alpha));
                }
            }
        }
        p.image(texture.id(), rect, uv, Color32::WHITE);
        true
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::fs;

    #[test]
    fn era_scene_is_shared_until_a_preset_supplies_its_own() {
        let dir = tempfile::tempdir().unwrap();
        for preset in [Preset::Era, Preset::AdvancedClasses] {
            image::RgbaImage::new(4, 3)
                .save(dir.path().join(Layer::Background(preset).file()))
                .unwrap();
        }
        let ctx = Context::default();
        Folders(vec![dir.path().to_owned()]).install(&ctx);
        let id = |layer: Layer| layer.texture(&ctx).map(|t| t.id());
        let era = id(Layer::Background(Preset::Era)).unwrap();
        assert_eq!(id(Layer::Background(Preset::WoG)), Some(era));
        assert_ne!(id(Layer::Background(Preset::AdvancedClasses)).unwrap(), era);
        assert_eq!(id(Layer::Background(Preset::Vanilla)), None);
        assert_eq!(id(Layer::Emblem(Preset::WoG)), None);
    }

    #[test]
    fn individual_layers_can_override_or_fall_back_to_resources() {
        let dir = tempfile::tempdir().unwrap();
        let custom = dir.path().join("custom");
        fs::create_dir(&custom).unwrap();
        let folders = Folders(vec![custom.clone(), dir.path().into()]);
        let file = Layer::Background(Preset::Era).file();
        let image = image::RgbaImage::new(4, 3);
        image.save(dir.path().join(&file)).unwrap();
        assert_eq!(folders.image(&file).unwrap().size, [4, 3]);
        image::RgbaImage::new(8, 6)
            .save(custom.join(&file))
            .unwrap();
        assert_eq!(folders.image(&file).unwrap().size, [8, 6]);
        for invalid in [b"invalid".to_vec(), vec![]] {
            fs::write(custom.join(&file), invalid).unwrap();
            assert_eq!(folders.image(&file).unwrap().size, [4, 3]);
            assert!(folders.font(&file).is_none());
        }
        image::RgbaImage::new(4097, 1)
            .save(custom.join(&file))
            .unwrap();
        assert_eq!(folders.image(&file).unwrap().size, [4, 3]);
        assert!(folders.image(&Layer::Emblem(Preset::Era).file()).is_none());
        assert!(
            folders
                .image(&Layer::Background(Preset::WoG).file())
                .is_none()
        );
    }
}
