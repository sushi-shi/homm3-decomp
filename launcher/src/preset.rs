//! The three ways to play that the tabs offer. The launcher's own choice is
//! only whether the game finds the HD data; HD+ is a setting in sod.ini.
use crate::art;
use eframe::egui::{Painter, Rect};

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum Preset {
    Complete,
    Hd,
    HdPlus,
}

impl Preset {
    pub const ALL: [Self; 3] = [Self::Complete, Self::Hd, Self::HdPlus];

    pub fn title(self) -> &'static str {
        match self {
            Self::Complete => "Complete",
            Self::Hd => "HD",
            Self::HdPlus => "HD+",
        }
    }

    pub fn description(self) -> &'static str {
        match self {
            Self::Complete => {
                "Heroes III Complete as it was: 800 × 600, 16-bit colours, none of the HD features. The other pages do not apply."
            }
            Self::Hd => {
                "Larger screens, the HD windows and pictures, smooth movement, dragging the map, quick army keys. The rules stay those of Complete."
            }
            Self::HdPlus => {
                "HD, and the changes to the game itself: more fixes, a changed random map generator, mirrored maps, a save before each battle."
            }
        }
    }

    pub fn mark(self, p: &Painter, area: Rect) {
        art::mark(p, area, self);
    }
}
