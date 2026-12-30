//! The pictures of the window. They belong to the HD mod and are read, as
//! data, from the library of its launcher in the player's HD folder. Without
//! that file the window draws its own (art.rs).
use eframe::egui::{self, Color32, Context, Painter, Rect, TextureHandle, Vec2};
use std::fs;
use std::path::Path;

/// Larger than the library has ever been.
const MAX_FILE: u64 = 16 << 20;
const MAX_SIDE: u32 = 4096;

pub struct Picture(TextureHandle);

impl Picture {
    pub fn size(&self) -> Vec2 {
        self.0.size_vec2()
    }

    pub fn paint(&self, painter: &Painter, area: Rect) {
        let whole = Rect::from_min_max(egui::pos2(0.0, 0.0), egui::pos2(1.0, 1.0));
        painter.image(self.0.id(), area, whole, Color32::WHITE);
    }
}

#[derive(Default)]
pub struct Pictures {
    pub hd: Option<Picture>,
    pub hd_plus: Option<Picture>,
    pub donate: Option<Picture>,
    pub donate_russian: Option<Picture>,
    /// The two of the page "Information".
    pub expansion: Option<Picture>,
    pub other_project: Option<Picture>,
}

impl Pictures {
    pub fn read(ctx: &Context, library: &Path) -> Self {
        let small = fs::metadata(library).is_ok_and(|file| file.len() <= MAX_FILE);
        let Some(library) = small.then(|| fs::read(library).ok()).flatten() else {
            return Self::default();
        };
        let picture = |id| {
            let image = decode(resource(&library, id)?)?;
            let options = egui::TextureOptions {
                mipmap_mode: Some(egui::TextureFilter::Linear),
                ..egui::TextureOptions::LINEAR
            };
            let name = format!("picture {id}");
            Some(Picture(ctx.load_texture(name, image, options)))
        };
        Self {
            hd: picture(111),
            hd_plus: picture(112),
            donate: picture(113),
            donate_russian: picture(114),
            expansion: picture(117),
            other_project: picture(118),
        }
    }
}

fn decode(png: &[u8]) -> Option<egui::ColorImage> {
    let mut reader =
        image::ImageReader::with_format(std::io::Cursor::new(png), image::ImageFormat::Png);
    let mut limits = image::Limits::default();
    limits.max_image_width = Some(MAX_SIDE);
    limits.max_image_height = Some(MAX_SIDE);
    reader.limits(limits);
    let image = reader.decode().ok()?;
    let size = [image.width() as usize, image.height() as usize];
    Some(egui::ColorImage::from_rgba_unmultiplied(
        size,
        &image.into_rgba8(),
    ))
}

fn u16_at(file: &[u8], at: usize) -> Option<usize> {
    let bytes = file.get(at..at.checked_add(2)?)?;
    Some(usize::from(u16::from_le_bytes([bytes[0], bytes[1]])))
}

fn u32_at(file: &[u8], at: usize) -> Option<usize> {
    let bytes = file.get(at..at.checked_add(4)?)?;
    Some(u32::from_le_bytes([bytes[0], bytes[1], bytes[2], bytes[3]]) as usize)
}

/// The top bit of an entry: a name instead of a number, or a table instead
/// of data.
const HIGH: usize = 1 << 31;

/// A picture among the resources of a 32-bit Windows file:
///
/// ```text
/// file -> sections -> .rsrc: table of types  "PNG"
///                              -> table of numbers  111, 112 ...
///                                   -> table of languages
///                                        -> address and size
/// ```
fn resource(file: &[u8], id: usize) -> Option<&[u8]> {
    let pe = u32_at(file, 60)?;
    if file.get(pe..pe.checked_add(4)?)? != b"PE\0\0" || u16_at(file, pe + 24)? != 0x10b {
        return None;
    }
    let sections = pe + 24 + u16_at(file, pe + 20)?;
    let count = u16_at(file, pe + 6)?;
    // From an address in memory to a place in the file.
    let place = |address: usize| {
        (0..count).find_map(|n| {
            let section = sections + 40 * n;
            let start = u32_at(file, section + 12)?;
            let size = u32_at(file, section + 16)?;
            let inside = address.checked_sub(start).filter(|inside| *inside < size)?;
            u32_at(file, section + 20)?.checked_add(inside)
        })
    };
    let root = place(u32_at(file, pe + 24 + 96 + 16)?)?;
    let named = |entry: usize, name: &[u8]| {
        let at = root + (entry & !HIGH);
        entry & HIGH != 0
            && u16_at(file, at) == Some(name.len())
            && (0..name.len()).all(|n| u16_at(file, at + 2 + 2 * n) == Some(name[n].into()))
    };
    // The first entry of a table that passes, and where it leads.
    let enter = |table: usize, wanted: &dyn Fn(usize) -> bool| {
        let table = root.checked_add(table)?;
        let entries = u16_at(file, table + 12)? + u16_at(file, table + 14)?;
        (0..entries).find_map(|n| {
            let entry = table + 16 + 8 * n;
            let leads = u32_at(file, entry + 4)?;
            wanted(u32_at(file, entry)?).then_some(leads)
        })
    };
    let kind = enter(0, &|entry| named(entry, b"PNG"))?;
    let number = enter(kind & !HIGH, &|entry| entry == id)?;
    let data = root + enter(number & !HIGH, &|_| true)?;
    let start = place(u32_at(file, data)?)?;
    file.get(start..start.checked_add(u32_at(file, data + 4)?)?)
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A file with one section that holds a picture under the number 111.
    fn library(picture: &[u8]) -> Vec<u8> {
        const SECTION: u32 = 0x1000;
        let mut rsrc = Vec::new();
        let table = |out: &mut Vec<u8>, named: u16, numbered: u16, entry: u32, leads: u32| {
            out.extend([0; 12]);
            out.extend(named.to_le_bytes());
            out.extend(numbered.to_le_bytes());
            out.extend(entry.to_le_bytes());
            out.extend(leads.to_le_bytes());
        };
        let high = 1u32 << 31;
        table(&mut rsrc, 1, 0, high | 88, high | 24);
        table(&mut rsrc, 0, 1, 111, high | 48);
        table(&mut rsrc, 0, 1, 1033, 72);
        rsrc.extend((SECTION + 96).to_le_bytes());
        rsrc.extend((picture.len() as u32).to_le_bytes());
        rsrc.extend([0; 8]);
        rsrc.extend(b"\x03\0P\0N\0G\0");
        rsrc.extend(picture);

        let mut file = vec![0; 64];
        file[60] = 64;
        file.extend(b"PE\0\0");
        file.extend([0x4c, 1, 1, 0]);
        file.extend([0; 12]);
        file.extend(224u16.to_le_bytes());
        file.extend([0; 2]);
        let mut header = vec![0; 224];
        header[..2].copy_from_slice(&0x10bu16.to_le_bytes());
        header[112..116].copy_from_slice(&SECTION.to_le_bytes());
        file.extend(header);
        let mut section = vec![0; 40];
        section[12..16].copy_from_slice(&SECTION.to_le_bytes());
        section[16..20].copy_from_slice(&(rsrc.len() as u32).to_le_bytes());
        let start = file.len() as u32 + 40;
        section[20..24].copy_from_slice(&start.to_le_bytes());
        file.extend(section);
        file.extend(rsrc);
        file
    }

    #[test]
    fn a_picture_is_found_by_its_number() {
        let file = library(b"a picture");
        assert_eq!(resource(&file, 111), Some(b"a picture".as_slice()));
        assert_eq!(resource(&file, 112), None);
        assert_eq!(resource(b"MZ", 111), None);
        // A file cut short anywhere is no reason to stop.
        for end in 0..file.len() {
            assert_eq!(resource(&file[..end], 111), None);
        }
    }

    #[test]
    fn what_is_no_picture_is_left_out() {
        assert!(decode(b"a picture").is_none());
    }
}
