//! Where the records lie in an unpacked map or campaign header.

use homm3_map::campaign::{self, Campaign};
use homm3_map::{Error, MapBody, MapHeader, ObjectTable, Span, Terrain, Version, WorldPrefix};

/// What lies at a place.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[allow(missing_docs)]
pub enum Kind {
    Victory,
    Loss,
    Rumours,
    TimedEvents,
    TownEvents,
    Biography,
    Event,
    Box,
    Artifact,
    Scroll,
    Resource,
    Monster,
    Sign,
    Seer,
    QuestGuard,
    /// Of a campaign with so many maps.
    Scenario {
        maps: usize,
    },
}

/// The bytes of one record.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Place<'a> {
    /// What they are.
    pub kind: Kind,
    /// Offset in the unpacked map or header.
    pub offset: usize,
    /// The record.
    pub bytes: &'a [u8],
    /// Where it is on the map, or whose it is, for the reader of a text.
    pub about: String,
    /// The square of an object: from the left, from the top, underground.
    pub square: Option<[u8; 3]>,
}

/// The records of an unpacked map, in the order of its bytes.
///
/// # Errors
///
/// A map that the game cannot read.
pub fn map_places(map: &[u8]) -> Result<(Version, Vec<Place<'_>>), Error> {
    let header = MapHeader::parse(map)?;
    let world = WorldPrefix::parse(header.world(), header.version)?;
    let terrain = Terrain::parse(world.map(), header.size, header.two_layers)?;
    let table = ObjectTable::parse(terrain.objects())?;
    let body = MapBody::parse(table, header.version)?;

    // A stage begins where the bytes of the map less its own do.
    let world_start = map.len() - header.world().len();
    let objects_start = map.len() - table.objects().len();
    let mut places = Vec::new();
    let mut add = |kind, start: usize, span: Span<'_>, about: String, square| {
        let offset = start + span.offset;
        places.push(Place {
            kind,
            offset,
            bytes: &map[offset..offset + span.bytes.len()],
            about,
            square,
        });
    };
    add(Kind::Victory, 0, header.victory.span, String::new(), None);
    add(Kind::Loss, 0, header.loss.span, String::new(), None);
    add(
        Kind::Rumours,
        world_start,
        world.rumours,
        String::new(),
        None,
    );
    for (hero, span) in world.biographies() {
        let name = crate::words::HEROES.word(hero).unwrap_or_default();
        add(Kind::Biography, world_start, span, name.to_owned(), None);
    }
    for object in body.objects() {
        let (kind, name, span) = match (object.object_class, object.nested) {
            (34 | 62 | 70, Some(span)) => (Kind::Biography, "hero", span),
            (77 | 98, Some(span)) => (Kind::TownEvents, "town", span),
            (26, _) => (Kind::Event, "event", object.payload),
            (6, _) => (Kind::Box, "Pandora's box", object.payload),
            (5 | 65..=69, _) => (Kind::Artifact, "artifact", object.payload),
            (93, _) => (Kind::Scroll, "spell scroll", object.payload),
            (76 | 79, _) => (Kind::Resource, "resource", object.payload),
            (54 | 71..=75 | 162..=164, _) => (Kind::Monster, "monster", object.payload),
            (91, _) => (Kind::Sign, "sign", object.payload),
            (59, _) => (Kind::Sign, "ocean bottle", object.payload),
            (83, _) => (Kind::Seer, "seer's hut", object.payload),
            (215, _) => (Kind::QuestGuard, "quest guard", object.payload),
            _ => continue,
        };
        let [x, y, z] = object.coordinates;
        let about = format!("{name} at {x}, {y}, {z}");
        add(kind, objects_start, span, about, Some([x, y, z]));
    }
    let events = Span {
        offset: body.object_bytes().len(),
        bytes: body.event_bytes(),
    };
    add(
        Kind::TimedEvents,
        objects_start,
        events,
        String::new(),
        None,
    );
    Ok((header.version, places))
}

/// The records of an unpacked campaign header.
///
/// # Errors
///
/// A header that the game cannot read.
pub fn campaign_places(header: &[u8]) -> Result<(Version, Vec<Place<'_>>), campaign::Error> {
    let campaign = Campaign::parse(header)?;
    let version = match campaign.version {
        // Its maps have only a list of the ones before them.
        campaign::Version::LegacyRestoration => return Ok((Version::Restoration, Vec::new())),
        campaign::Version::Restoration => Version::Restoration,
        campaign::Version::ArmageddonsBlade => Version::ArmageddonsBlade,
        campaign::Version::ShadowOfDeath => Version::ShadowOfDeath,
    };
    let maps = campaign.scenario_count();
    let places = campaign.iter().enumerate();
    let places = places.filter(|(_, scenario)| scenario.is_not_void());
    let places = places.map(|(number, scenario)| Place {
        kind: Kind::Scenario { maps },
        offset: scenario.settings.offset,
        bytes: scenario.settings.bytes,
        about: format!("map {number}"),
        square: None,
    });
    Ok((version, places.collect()))
}
