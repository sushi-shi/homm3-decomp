//! Commands for the events, quests and texts of maps and campaigns.

use std::collections::BTreeMap;
use std::fs;
use std::io::Write as _;
use std::path::{Path, PathBuf};

use flate2::write::GzEncoder;
use flate2::Compression;
use homm3_lod::Archive;
use homm3_map::campaign::Campaign;
use homm3_map_text::{compile, doubts, print, Doubt, Part, Record, Sheet};

use crate::{
    collect_paths, find_member, has_extension, inflate_campaign, inflate_gzip_members,
    invalid_data, load_archive, member_bytes, Result,
};

/// An unpacked map or campaign.
struct Unpacked {
    /// The header of a campaign, and whether it is packed in the file.
    campaign: Option<(Vec<u8>, HeaderForm)>,
    /// The maps with their numbers.
    maps: Vec<(usize, Vec<u8>)>,
}

/// How a campaign has its header.
#[derive(Clone, Copy)]
enum HeaderForm {
    Plain,
    Packed,
}

const GZIP_MAGIC: [u8; 2] = [0x1f, 0x8b];

impl Unpacked {
    fn new(name: &str, bytes: &[u8]) -> Result<Self> {
        if !has_extension(Path::new(name), &["h3c"]) {
            let mut members = inflate_gzip_members(bytes)?;
            if members.len() != 1 {
                return Err(invalid_data("a map is one gzip member"));
            }
            return Ok(Self {
                campaign: None,
                maps: vec![(0, members.remove(0).bytes)],
            });
        }
        let form = if bytes.starts_with(&GZIP_MAGIC) {
            HeaderForm::Packed
        } else {
            HeaderForm::Plain
        };
        let campaign = inflate_campaign(bytes)?;
        let header = Campaign::parse(&campaign.header)?;
        let scenarios = header.iter().enumerate();
        let numbers = scenarios.filter(|(_, scenario)| scenario.is_not_void());
        let numbers: Vec<_> = numbers.map(|(number, _)| number).collect();
        if numbers.len() != campaign.maps.len() {
            return Err(invalid_data(format!(
                "the campaign names {} maps and has {}",
                numbers.len(),
                campaign.maps.len()
            )));
        }
        let maps = campaign.maps.into_iter().map(|member| member.bytes);
        Ok(Self {
            maps: numbers.into_iter().zip(maps).collect(),
            campaign: Some((campaign.header, form)),
        })
    }

    /// Reads a file, or a member of an archive if there are archives.
    fn open(lods: &[PathBuf], file: &str) -> Result<Self> {
        let bytes = if lods.is_empty() {
            fs::read(file)?
        } else {
            find_member(lods, file)?
        };
        Self::new(file, &bytes)
    }

    fn sheets(&self) -> Result<Vec<Sheet<'_>>> {
        let mut sheets = Vec::new();
        if let Some((header, _)) = &self.campaign {
            sheets.push(Sheet::campaign(header)?);
        }
        for (number, map) in &self.maps {
            sheets.push(Sheet::map(*number, map)?);
        }
        Ok(sheets)
    }

    /// The same maps with other bytes, in the order of the sheets.
    fn with(&self, mut pieces: Vec<Vec<u8>>) -> Self {
        let campaign = self.campaign.as_ref();
        let campaign = campaign.map(|(_, form)| (pieces.remove(0), *form));
        let numbers = self.maps.iter().map(|(number, _)| *number);
        Self {
            campaign,
            maps: numbers.zip(pieces).collect(),
        }
    }

    /// The file. A campaign says how long its packed maps are.
    fn pack(mut self) -> Result<Vec<u8>> {
        let maps = self.maps.iter().map(|(_, map)| gzip(map));
        let maps = maps.collect::<Result<Vec<_>>>()?;
        let Some((header, form)) = &mut self.campaign else {
            return Ok(maps.concat());
        };
        let places: Vec<_> = Campaign::parse(header)?
            .iter()
            .filter(|scenario| scenario.is_not_void())
            .map(|scenario| scenario.size_span.offset)
            .collect();
        for (place, map) in places.into_iter().zip(&maps) {
            let size = u32::try_from(map.len())?.to_le_bytes();
            header[place..place + size.len()].copy_from_slice(&size);
        }
        let mut file = match form {
            HeaderForm::Plain => header.clone(),
            HeaderForm::Packed => gzip(header)?,
        };
        file.extend(maps.concat());
        Ok(file)
    }
}

fn gzip(bytes: &[u8]) -> Result<Vec<u8>> {
    let mut encoder = GzEncoder::new(Vec::new(), Compression::default());
    encoder.write_all(bytes)?;
    Ok(encoder.finish()?)
}

pub(crate) fn print_texts(lods: &[PathBuf], file: &str, all: bool) -> Result<()> {
    let unpacked = Unpacked::open(lods, file)?;
    let mut text = String::new();
    for sheet in &unpacked.sheets()? {
        let unsaid = print(&mut text, sheet, all);
        for record in unsaid {
            let place = record.place;
            eprintln!(
                "at {} {:#x}: {} {} has {} at {:#x}",
                sheet.part,
                place.offset,
                place.kind.name(),
                place.about,
                record.why.why,
                place.offset + record.why.at
            );
        }
    }
    print!("{}", text.trim_start());
    Ok(())
}

pub(crate) fn compile_texts(
    lods: &[PathBuf],
    text: &Path,
    output: &Path,
    base: &str,
) -> Result<()> {
    let unpacked = Unpacked::open(lods, base)?;
    let source = fs::read_to_string(text)?;
    let pieces = compile(&source, &unpacked.sheets()?).map_err(|fault| {
        let line = fault.line(&source);
        invalid_data(format!("{}:{line}: {fault}", text.display()))
    })?;
    let compiled = unpacked.with(pieces);
    // The new maps have to have the same records.
    let sheets = compiled.sheets()?;
    let same = sheets.iter().zip(&unpacked.sheets()?).all(|(new, old)| {
        let kinds = |sheet: &Sheet<'_>| {
            sheet
                .places
                .iter()
                .map(|place| place.kind)
                .collect::<Vec<_>>()
        };
        kinds(new) == kinds(old)
    });
    if !same {
        return Err(invalid_data("the text changes which records there are"));
    }
    fs::write(output, compiled.pack()?)?;
    println!("wrote {}", output.display());
    Ok(())
}

const EXTENSIONS: [&str; 3] = ["h3m", "tut", "h3c"];

/// What a check has seen.
#[derive(Default)]
struct Check {
    files: usize,
    maps: usize,
    bytes: usize,
    records: BTreeMap<&'static str, [usize; 2]>,
    failures: Vec<String>,
}

/// Reads all maps and campaigns under the paths and in the archives.
fn for_each_file(
    maps: &[PathBuf],
    lods: &[PathBuf],
    mut visit: impl FnMut(&str, &[u8]),
) -> Result<()> {
    let mut paths = Vec::new();
    for map in maps {
        collect_paths(map, &EXTENSIONS, &mut paths)?;
    }
    paths.sort();
    for path in paths {
        visit(&path.display().to_string(), &fs::read(path)?);
    }
    for lod in lods {
        let image = load_archive(lod)?;
        let archive = Archive::parse(&image)
            .map_err(|error| invalid_data(format!("{}: {error}", lod.display())))?;
        for entry in archive.entries() {
            let name = crate::display_name(entry);
            if has_extension(Path::new(&name), &EXTENSIONS) {
                visit(&name, &member_bytes(&archive, entry)?);
            }
        }
    }
    Ok(())
}

pub(crate) fn check_texts(maps: &[PathBuf], lods: &[PathBuf]) -> Result<()> {
    let mut check = Check::default();
    for_each_file(maps, lods, |name, bytes| check.file(name, bytes))?;
    check.report()
}

pub(crate) fn doubt_texts(maps: &[PathBuf], lods: &[PathBuf]) -> Result<()> {
    let mut failures = 0;
    for_each_file(maps, lods, |name, bytes| {
        if let Err(error) = print_doubts(name, bytes) {
            println!("{name}: {error}");
            failures += 1;
        }
    })?;
    if failures == 0 {
        Ok(())
    } else {
        Err(invalid_data(format!("{failures} files cannot be read")))
    }
}

fn print_doubts(name: &str, bytes: &[u8]) -> Result<()> {
    let unpacked = Unpacked::new(name, bytes)?;
    for (number, map) in &unpacked.maps {
        for doubt in doubts(map, unpacked.campaign.is_some())? {
            let Doubt {
                offset, kind, why, ..
            } = doubt;
            let what = if doubt.about.is_empty() {
                kind.name()
            } else {
                &doubt.about
            };
            let event = doubt.event.as_ref();
            let event = event.map_or_else(String::new, |event| format!(", event {event}"));
            println!("{name}: at {number} {offset:#x}: {what}{event} {why}");
        }
    }
    Ok(())
}

impl Check {
    fn file(&mut self, name: &str, bytes: &[u8]) {
        if let Err(error) = self.there_and_back(name, bytes) {
            self.failures.push(format!("{name}: {error}"));
        }
    }

    fn there_and_back(&mut self, name: &str, bytes: &[u8]) -> Result<()> {
        let unpacked = Unpacked::new(name, bytes)?;
        let sheets = unpacked.sheets()?;
        let mut text = String::new();
        for sheet in &sheets {
            for record in print(&mut text, sheet, true) {
                let place = record.place;
                self.failures.push(format!(
                    "{name}: at {} {:#x}: {} {}: {} (+{:#x})",
                    sheet.part,
                    place.offset,
                    place.kind.name(),
                    place.about,
                    record.why.why,
                    record.why.at
                ));
            }
            for place in &sheet.places {
                let record = Record::read(place.kind, place.bytes, sheet.version);
                let said = record.is_ok_and(|record| !record.is_blank());
                let [all, filled] = self.records.entry(place.kind.name()).or_default();
                *all += 1;
                *filled += usize::from(said);
            }
        }
        // Without the old bytes of the records, nothing but the text can bring
        // Every record has a block or is a failure above, so no bytes of a
        // record come from the old map.
        let compiled = compile(&text, &sheets).map_err(|fault| {
            invalid_data(format!("line {} of its text: {fault}", fault.line(&text)))
        })?;
        for (sheet, piece) in sheets.iter().zip(&compiled) {
            if sheet.data() != piece {
                let mut pairs = sheet.data().iter().zip(piece);
                let at = pairs.position(|(old, new)| old != new);
                let at = at.unwrap_or(piece.len().min(sheet.data().len()));
                let place = sheet.places.iter().rfind(|place| place.offset <= at);
                let name = place.map_or("nothing", |place| place.kind.name());
                return Err(invalid_data(format!(
                    "{} comes back different at {at:#x}, in or behind {name}",
                    sheet.part
                )));
            }
            self.bytes += piece.len();
            self.maps += usize::from(sheet.part != Part::Campaign);
        }
        // The packed file has the same contents.
        let packed = unpacked.with(compiled).pack()?;
        let again = Unpacked::new(name, &packed)?;
        if again.maps != unpacked.maps {
            return Err(invalid_data("the packed maps differ"));
        }
        self.files += 1;
        Ok(())
    }

    fn report(&self) -> Result<()> {
        println!(
            "{} files with {} maps, {} unpacked bytes, there and back",
            self.files, self.maps, self.bytes
        );
        println!("{:24} {:>8} {:>8}", "record", "all", "filled");
        for (name, [all, filled]) in &self.records {
            println!("{name:24} {all:8} {filled:8}");
        }
        for failure in &self.failures {
            println!("{failure}");
        }
        if self.failures.is_empty() {
            Ok(())
        } else {
            Err(invalid_data(format!("{} failures", self.failures.len())))
        }
    }
}
