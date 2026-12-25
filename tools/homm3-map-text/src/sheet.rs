//! The text form of a whole map or campaign, and the way back.

use std::error::Error;
use std::fmt::{self, Display, Formatter};

use homm3_map::{campaign, Error as MapError, Version};

use crate::place::{campaign_places, map_places, Kind, Place};
use crate::text::{Mistake, Page, Text};
use crate::wire::{Misfit, Unreadable};
use crate::Record;

/// One of the unpacked pieces of a file.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Part {
    /// The header of a campaign.
    Campaign,
    /// The map with this number in the file, from 0.
    Map(usize),
}

impl Display for Part {
    fn fmt(&self, f: &mut Formatter<'_>) -> fmt::Result {
        match self {
            Self::Campaign => f.write_str("campaign"),
            Self::Map(number) => number.fmt(f),
        }
    }
}

/// An unpacked piece of a file with the places of its records.
#[derive(Clone, Debug)]
pub struct Sheet<'a> {
    /// Which piece it is.
    pub part: Part,
    /// The version of the map, or of the maps of the campaign.
    pub version: Version,
    /// The records in the order of their bytes.
    pub places: Vec<Place<'a>>,
    data: &'a [u8],
}

impl<'a> Sheet<'a> {
    /// Finds the records of an unpacked map.
    ///
    /// # Errors
    ///
    /// A map that the game cannot read.
    pub fn map(number: usize, data: &'a [u8]) -> Result<Self, MapError> {
        let (version, places) = map_places(data)?;
        Ok(Self {
            part: Part::Map(number),
            version,
            places,
            data,
        })
    }

    /// Finds the records of an unpacked campaign header.
    ///
    /// # Errors
    ///
    /// A header that the game cannot read.
    pub fn campaign(data: &'a [u8]) -> Result<Self, campaign::Error> {
        let (version, places) = campaign_places(data)?;
        Ok(Self {
            part: Part::Campaign,
            version,
            places,
            data,
        })
    }

    /// The unpacked bytes.
    #[must_use]
    pub const fn data(&self) -> &'a [u8] {
        self.data
    }

    /// The bytes of the sheet with some records replaced.
    fn replace(&self, records: &[Option<Vec<u8>>]) -> Vec<u8> {
        let mut result = Vec::with_capacity(self.data.len());
        let mut copied = 0;
        for (place, bytes) in self.places.iter().zip(records) {
            if let Some(bytes) = bytes {
                result.extend_from_slice(&self.data[copied..place.offset]);
                result.extend_from_slice(bytes);
                copied = place.offset + place.bytes.len();
            }
        }
        result.extend_from_slice(&self.data[copied..]);
        result
    }
}

/// A record that the text form cannot say.
#[derive(Clone, Copy, Debug)]
pub struct Unsaid<'s, 'a> {
    /// The record.
    pub place: &'s Place<'a>,
    /// Why it cannot be said.
    pub why: Unreadable,
}

/// Appends the records of a sheet to a text, and gives the ones that the text
/// form cannot say. Blank records are left out unless `all` is set.
pub fn print<'s, 'a>(text: &mut String, sheet: &'s Sheet<'a>, all: bool) -> Vec<Unsaid<'s, 'a>> {
    let mut page = Page::default();
    let mut unsaid = Vec::new();
    for place in &sheet.places {
        let record = match Record::read(place.kind, place.bytes, sheet.version) {
            Ok(record) => record,
            Err(why) => {
                unsaid.push(Unsaid { place, why });
                continue;
            }
        };
        if record.is_blank() && !all {
            continue;
        }
        page.line("");
        if !place.about.is_empty() {
            page.line(format_args!("# {}", place.about));
        }
        page.line(format_args!("at {} {:#x}", sheet.part, place.offset));
        record.say(&mut page);
    }
    text.push_str(&page.text);
    unsaid
}

/// Why a text cannot be compiled into a map.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Fault {
    /// It is no text form.
    Mistake(Mistake),
    /// No record of the map begins where a block says, at this offset of the
    /// text.
    NoRecord(usize),
    /// A second block for the record, at this offset of the text.
    Twice(usize),
    /// The block at this offset of the text says something that the map cannot
    /// have.
    Misfit(usize, Misfit),
}

impl From<Mistake> for Fault {
    fn from(mistake: Mistake) -> Self {
        Self::Mistake(mistake)
    }
}

impl Fault {
    /// The line of the fault in the text, from 1.
    #[must_use]
    pub fn line(self, text: &str) -> usize {
        let at = match self {
            Self::Mistake(mistake) => mistake.at,
            Self::NoRecord(at) | Self::Twice(at) | Self::Misfit(at, _) => at,
        };
        text.bytes().take(at).filter(|&byte| byte == b'\n').count() + 1
    }
}

impl Display for Fault {
    fn fmt(&self, f: &mut Formatter<'_>) -> fmt::Result {
        match self {
            Self::Mistake(mistake) => write!(f, "expected {}", mistake.expected),
            Self::NoRecord(_) => f.write_str("no record begins there"),
            Self::Twice(_) => f.write_str("the record has two blocks"),
            Self::Misfit(_, Misfit(why)) => f.write_str(why),
        }
    }
}

impl Error for Fault {}

/// Puts the records of a text into the sheets of a file and gives their new
/// bytes. Records without a block stay as they are.
///
/// # Errors
///
/// A [`Fault`] of the text.
pub fn compile(text: &str, sheets: &[Sheet<'_>]) -> Result<Vec<Vec<u8>>, Fault> {
    let mut records: Vec<Vec<Option<Vec<u8>>>> = sheets
        .iter()
        .map(|sheet| vec![None; sheet.places.len()])
        .collect();
    let mut text = Text::new(text);
    while !text.at_end()? {
        let start = text.expected("at").at;
        text.word("at")?;
        let part = if text.accept("campaign")? {
            Part::Campaign
        } else {
            Part::Map(text.number()?)
        };
        let offset: usize = text.number()?;
        let sheet = sheets.iter().position(|sheet| sheet.part == part);
        let sheet = sheet.ok_or(Fault::NoRecord(start))?;
        let Sheet {
            version, places, ..
        } = &sheets[sheet];
        let place = places.binary_search_by_key(&offset, |place| place.offset);
        let place = place.map_err(|_| Fault::NoRecord(start))?;
        let record = Record::parse(places[place].kind, &mut text)?;
        let bytes = record.write(*version);
        let bytes = bytes.map_err(|misfit| Fault::Misfit(start, misfit))?;
        if records[sheet][place].replace(bytes).is_some() {
            return Err(Fault::Twice(start));
        }
    }
    let sheets = sheets.iter().zip(&records);
    Ok(sheets
        .map(|(sheet, records)| sheet.replace(records))
        .collect())
}

impl Kind {
    /// What it is called.
    #[must_use]
    pub const fn name(self) -> &'static str {
        match self {
            Self::Victory => "victory condition",
            Self::Loss => "loss condition",
            Self::Rumours => "list of rumours",
            Self::TimedEvents => "list of timed events",
            Self::TownEvents => "list of town events",
            Self::Biography => "biography",
            Self::Event => "event",
            Self::Box => "Pandora's box",
            Self::Artifact => "artifact",
            Self::Scroll => "spell scroll",
            Self::Resource => "resource",
            Self::Monster => "monster",
            Self::Sign => "sign or bottle",
            Self::Seer => "seer's hut",
            Self::QuestGuard => "quest guard",
            Self::Scenario { .. } => "map of a campaign",
        }
    }
}
