//! Every kind of record as text and back, the maps that cannot have some of
//! them, and what the game never does.

use homm3_map::Version;
use homm3_map_text::{compile, doubts, print, Fault, Kind, Sheet, Why};

const EVENT: u32 = 26;
const PANDORAS_BOX: u32 = 6;
const ARTIFACT: u32 = 5;
const SCROLL: u32 = 93;
const RESOURCE: u32 = 79;
const MONSTER: u32 = 54;
const SIGN: u32 = 91;
const SEER: u32 = 83;
const QUEST_GUARD: u32 = 215;
const TOWN: u32 = 98;
const HERO: u32 = 34;

/// The smallest records of some objects.
fn payload(class: u32, version: Version) -> Vec<u8> {
    let identifier = if version == Version::Restoration {
        0
    } else {
        4
    };
    let sod = usize::from(version == Version::ShadowOfDeath);
    let box_size = 1 + 10 + 28 + 4 + 4 + 8;
    let size = match class {
        EVENT => box_size + 3 + 4,
        PANDORAS_BOX => box_size,
        ARTIFACT => 1,
        SCROLL => 5,
        RESOURCE => 9,
        MONSTER => identifier + 3 + 1 + 4,
        SIGN => 8,
        SEER if version == Version::Restoration => 4,
        SEER => 1 + 1 + 2,
        QUEST_GUARD => 1,
        // Owner, name, army, formation, buildings with a fort, spells, events.
        TOWN if version == Version::Restoration => 1 + 1 + 1 + 1 + 2 + 9 + 4 + 3,
        TOWN => 4 + 1 + 1 + 1 + 1 + 2 + 18 + 4 + sod + 3,
        // Every flag and the biography are not there.
        HERO => 4 + 2 + 1 + 1 + 1 + 1 + 1 + 1 + 1 + 1 + 1 + 1 + 1 + 1 + 16,
        _ => 0,
    };
    vec![0; size]
}

/// A map of two by two squares with one object of each class.
fn map(version: Version, classes: &[u32]) -> Vec<u8> {
    let mut map = Vec::new();
    let number = |map: &mut Vec<u8>, number: u32| map.extend_from_slice(&number.to_le_bytes());
    number(&mut map, version as u32);
    map.push(1);
    number(&mut map, 2);
    map.push(0);
    number(&mut map, 0);
    number(&mut map, 0);
    map.push(1);
    if version != Version::Restoration {
        // No hero may come further than level 10.
        map.push(10);
    }
    for player in 0..8 {
        // Red can be anybody, blue only the computer, and the others nobody.
        map.extend_from_slice(&[u8::from(player == 0), u8::from(player < 2), 0]);
        map.extend_from_slice(match version {
            Version::Restoration => &[1, 0, 0],
            Version::ArmageddonsBlade => &[1, 0, 0, 0],
            Version::ShadowOfDeath => &[0, 1, 0, 0, 0],
        });
        map.extend_from_slice(&[0, 0xff]);
        if version != Version::Restoration {
            map.extend_from_slice(&[0; 5]);
        }
    }
    map.extend_from_slice(&[0xff, 0xff, 0]);
    map.extend_from_slice(match version {
        Version::Restoration => &[0; 16],
        _ => &[0; 20 + 4],
    });
    if version == Version::ShadowOfDeath {
        map.push(0);
    }
    map.extend_from_slice(&[0; 31]);
    // The masks of artifacts, spells and skills, and no rumours.
    map.extend_from_slice(match version {
        Version::Restoration => &[0; 0],
        Version::ArmageddonsBlade => &[0; 17],
        Version::ShadowOfDeath => &[0; 18 + 9 + 4],
    });
    number(&mut map, 0);
    if version == Version::ShadowOfDeath {
        map.extend_from_slice(&[0; 156]);
    }
    map.extend_from_slice(&[0; 4 * 7]);
    let count = u32::try_from(classes.len()).unwrap();
    number(&mut map, count);
    for class in classes {
        number(&mut map, 0);
        map.extend_from_slice(&[0; 6 + 6 + 4]);
        number(&mut map, *class);
        map.extend_from_slice(&[0; 4 + 2 + 16]);
    }
    number(&mut map, count);
    for (index, class) in (0..).zip(classes) {
        map.extend_from_slice(&[4, 1, 0]);
        number(&mut map, index);
        map.extend_from_slice(&[0; 5]);
        map.extend(payload(*class, version));
    }
    number(&mut map, 0);
    map.extend_from_slice(&[0; 124]);
    map
}

fn offset(map: &[u8], kind: Kind) -> usize {
    let sheet = Sheet::map(0, map).unwrap();
    let place = sheet.places.iter().rfind(|place| place.kind == kind);
    place.expect("the map has the record").offset
}

/// Puts a record in place of the last one of its kind.
fn put(map: &[u8], kind: Kind, record: &str) -> Result<Vec<u8>, Fault> {
    let text = format!("at 0 {:#x}\n{record}", offset(map, kind));
    let sheet = Sheet::map(0, map).unwrap();
    compile(&text, &[sheet]).map(|mut maps| maps.remove(0))
}

/// The text of the last record of a kind.
fn said(map: &[u8], kind: Kind) -> String {
    let mut text = String::new();
    assert!(print(&mut text, &Sheet::map(0, map).unwrap(), true).is_empty());
    let start = format!("at 0 {:#x}\n", offset(map, kind));
    let record = text.split(&start).nth(1).expect("the record is printed");
    record.split("\n\n").next().unwrap().trim_end().to_owned()
}

fn class(kind: Kind) -> &'static [u32] {
    match kind {
        Kind::Event => &[EVENT],
        Kind::Box => &[PANDORAS_BOX],
        Kind::Artifact => &[ARTIFACT],
        Kind::Scroll => &[SCROLL],
        Kind::Resource => &[RESOURCE],
        Kind::Monster => &[MONSTER],
        Kind::Sign => &[SIGN],
        Kind::Seer => &[SEER],
        Kind::QuestGuard => &[QUEST_GUARD],
        Kind::TownEvents => &[TOWN],
        Kind::Biography => &[HERO],
        _ => &[],
    }
}

/// Takes a record to the bytes of a map and back to the same text.
fn there_and_back(version: Version, kind: Kind, record: &str) {
    let map = map(version, class(kind));
    let changed = put(&map, kind, record).unwrap_or_else(|fault| panic!("{fault}: {record}"));
    assert_eq!(said(&changed, kind), record);
}

#[test]
fn every_record_comes_back() {
    use Kind::{
        Artifact, Biography, Box, Event, Loss, Monster, QuestGuard, Resource, Rumours, Scroll,
        Seer, Sign, TimedEvents, TownEvents, Victory,
    };
    let records = [
        (Victory, "victory standard"),
        (Victory, "victory artifact golden_bow or_standard computers"),
        (Victory, "victory creatures 100 pikeman"),
        (Victory, "victory resource 5000 gold"),
        (Victory, "victory upgrade capitol citadel at 1, 2, 0"),
        (Victory, "victory grail anywhere"),
        (Victory, "victory defeat_hero at 1, 2, 1"),
        (Victory, "victory capture_town at 1, 2, 1"),
        (Victory, "victory defeat_monster at 1, 2, 1"),
        (Victory, "victory all_dwellings"),
        (Victory, "victory all_mines computers"),
        (Victory, "victory transport the_grail at 1, 2, 0"),
        (Victory, "victory all_monsters"),
        (Victory, "victory survive 28"),
        (Loss, "loss standard"),
        (Loss, "loss town at 1, 2, 0"),
        (Loss, "loss hero at 1, 2, 0"),
        (Loss, "loss last_day 65535"),
        (Rumours, "rumours {\n    rumour \"a\" \"b \\\"c\\\" \\\\ \\n\\r\\xe4\"\n    rumour \"\" \"\"\n}"),
        (TimedEvents, "timed_events {}"),
        (
            TimedEvents,
            "timed_events {\n    event \"a\" day 65536 every 7 for red, pink humans computers\n        \
             gives -5 wood, 500 gold\n        message \"b\"\n    event \"\" day 1 for none\n}",
        ),
        (
            TownEvents,
            "town_events {\n    event \"\" day 1 for all humans\n        message \"b\"\n        \
             builds town_hall, upgraded_dwelling_7, 47\n        grows 3 dwelling_1, 65535 dwelling_7\n}",
        ),
        (Biography, "biography none"),
        (Biography, "biography \"\""),
        (Event, "event for none"),
        (
            Event,
            "event for blue computers once\n    message \"\"\n    guards 1 imp, none, 5 none, 2 150\n    \
             experience -1\n    mana 2\n    morale -3\n    luck 3\n    gives -1 mercury\n    \
             primary 1 attack, -1 knowledge\n    skills expert first_aid, no 200\n    \
             artifacts spell_book, none\n    spells titans_lightning_bolt, none\n    creatures 1 pixie",
        ),
        (Box, "box"),
        (Box, "box\n    message \"Open?\""),
        (Artifact, "artifact\n    message \"\"\n    guards none"),
        (Scroll, "scroll town_portal\n    message \"a\""),
        (Resource, "resource -5\n    message \"a\""),
        (Monster, "monster 0 compliant\n    identifier 4294967295"),
        (
            Monster,
            "monster 4000 savage never_flees never_grows\n    identifier 1\n    message \"\"\n    \
             gives 1 gems\n    artifact 144",
        ),
        (Sign, "sign \"\""),
        (Seer, "seer\n    reward experience 1"),
        (Seer, "seer\n    wants level 5\n    last_day 3\n    reward mana 1"),
        (Seer, "seer\n    wants primary none\n    reward morale 1"),
        (Seer, "seer\n    wants primary 5 power\n    reward luck 1"),
        (Seer, "seer\n    wants defeated_hero 7\n    reward resource 10 ore"),
        (Seer, "seer\n    wants defeated_monster 7\n    reward primary 2 defense"),
        (Seer, "seer\n    wants artifacts {}\n    reward skill basic wisdom"),
        (Seer, "seer\n    wants artifacts bow_of_elven_cherrywood\n    reward artifact none"),
        (Seer, "seer\n    wants creatures 5 imp, 6 gog\n    reward spell fly"),
        (Seer, "seer\n    wants resources 1 wood\n    reward creatures 1 peasant"),
        (QuestGuard, "quest_guard"),
        (QuestGuard, "quest_guard\n    wants hero lord_haart_150\n    proposal \"a\""),
        (
            QuestGuard,
            "quest_guard\n    wants player tan\n    last_day -5\n    proposal \"a\"\n    progress \"b\"\n    \
             completed \"c\"",
        ),
    ];
    for (kind, record) in records {
        there_and_back(Version::ShadowOfDeath, kind, record);
    }
}

#[test]
fn older_maps_have_less() {
    let old = Version::Restoration;
    let seer = "seer\n    wants artifacts golden_bow\n    reward creatures 20 skeleton";
    there_and_back(old, Kind::Seer, seer);
    there_and_back(old, Kind::Seer, "seer");
    there_and_back(old, Kind::Monster, "monster 5 hostile");
    there_and_back(old, Kind::Victory, "victory creatures 5 imp");
    let events = "timed_events {\n    event \"\" day 1 for all humans\n}";
    there_and_back(Version::ArmageddonsBlade, Kind::TimedEvents, events);

    let misfits = [
        (Kind::Seer, "seer wants level 5"),
        (Kind::Seer, "seer wants artifacts golden_bow last_day 5"),
        (Kind::Monster, "monster 5 hostile identifier 5"),
        (Kind::Victory, "victory artifact 255"),
        (
            Kind::TimedEvents,
            "timed_events { event \"\" day 1 for all }",
        ),
    ];
    for (kind, record) in misfits {
        let fault = put(&map(old, class(kind)), kind, record).unwrap_err();
        assert!(matches!(fault, Fault::Misfit(..)), "{fault}: {record}");
    }
    let new = map(Version::ShadowOfDeath, &[MONSTER]);
    let fault = put(&new, Kind::Monster, "monster 5 hostile").unwrap_err();
    assert!(matches!(fault, Fault::Misfit(..)), "{fault}");
}

#[test]
fn a_fault_names_its_line() {
    let map = map(Version::ShadowOfDeath, &[SIGN]);
    let sheets = [Sheet::map(0, &map).unwrap()];
    let at = offset(&map, Kind::Sign);
    let faults = [
        (
            format!("at 0 {at}\n\nsign 5"),
            3,
            "a text between quotation marks",
        ),
        (
            format!("at 0 {at} # sign\nsign \"\\q\""),
            2,
            "a plain character, or \\x and its byte",
        ),
        (
            format!("at 0 {at}\nsign \"ä\""),
            2,
            "a plain character, or \\x and its byte",
        ),
        (
            format!("at 0 {at} sign \"\"\nat 0 {at} sign \"\""),
            2,
            "the record has two blocks",
        ),
        ("\nat 0 5 sign \"\"".to_owned(), 2, "no record begins there"),
        (format!("at 1 {at} sign \"\""), 1, "no record begins there"),
        (format!("at 0 {at} sign \"\"\nsign \"\""), 2, "at"),
    ];
    for (text, line, why) in faults {
        let fault = compile(&text, &sheets).unwrap_err();
        assert_eq!(fault.line(&text), line, "{text}");
        assert!(fault.to_string().ends_with(why), "{fault}: {text}");
    }
}

#[test]
fn doubts_follow_the_game() {
    let objects = [TOWN, HERO, MONSTER, EVENT, SEER, QUEST_GUARD];
    let base = map(Version::ShadowOfDeath, &objects);
    let base = put(&base, Kind::Event, "event for red").unwrap();
    let whys = |records: &[(Kind, &str)], in_campaign| {
        let mut map = base.clone();
        for (kind, record) in records {
            map = put(&map, *kind, record).unwrap();
        }
        let found = doubts(&map, in_campaign).unwrap();
        found.into_iter().map(|doubt| doubt.why).collect::<Vec<_>>()
    };
    // The town is entered at 2, 1 and the hero met at 3, 1.
    let nothing = [
        (Kind::Victory, "victory defeat_hero at 3, 1, 0 or_standard"),
        (Kind::Loss, "loss town at 2, 1, 0"),
        (
            Kind::TimedEvents,
            "timed_events { event \"\" day 1 for red humans message \"a\" }",
        ),
        (Kind::Event, "event for blue computers"),
        (
            Kind::Seer,
            "seer wants defeated_monster 0 last_day 1 reward mana 1",
        ),
        (Kind::QuestGuard, "quest_guard wants level 10"),
    ];
    assert_eq!(whys(&nothing, false), []);

    let cases: [(Kind, &str, &[Why]); 17] = [
        (Kind::Event, "event for all", &[]),
        (
            Kind::Event,
            "event for blue message \"a\"",
            &[Why::ForNobody],
        ),
        (
            Kind::Event,
            "event for blue, pink computers message \"a\"",
            &[Why::UnseenMessage],
        ),
        (
            Kind::TimedEvents,
            "timed_events { event \"\" day 1 for red event \"\" day 1 for tan humans computers }",
            &[Why::ForNobody, Why::ForNobody],
        ),
        (
            Kind::TownEvents,
            "town_events { event \"\" day 1 for all computers message \"a\" }",
            &[Why::UnseenMessage],
        ),
        (
            Kind::Seer,
            "seer wants defeated_hero 9 reward mana 1",
            &[Why::NoSuchHero(9)],
        ),
        (
            Kind::Seer,
            "seer wants defeated_monster 9 reward mana 1",
            &[Why::NoSuchMonster(9)],
        ),
        (Kind::Seer, "seer reward mana 1", &[Why::RewardWithoutQuest]),
        (Kind::Seer, "seer wants level 1", &[Why::QuestWithoutReward]),
        (
            Kind::QuestGuard,
            "quest_guard wants artifacts {}",
            &[Why::WantsNothing],
        ),
        (
            Kind::QuestGuard,
            "quest_guard wants level 11 last_day 0",
            &[
                Why::LevelTooHigh {
                    wants: 11,
                    limit: 10,
                },
                Why::LastDayOver,
            ],
        ),
        (
            Kind::QuestGuard,
            "quest_guard wants player pink",
            &[Why::NoSuchPlayer(7)],
        ),
        (
            Kind::QuestGuard,
            "quest_guard wants hero valeska",
            &[Why::HeroNotAllowed(1)],
        ),
        // The hero on the map.
        (Kind::QuestGuard, "quest_guard wants hero orrin", &[]),
        (
            Kind::Victory,
            "victory capture_town at 4, 1, 0",
            &[Why::NothingThere],
        ),
        (Kind::Loss, "loss hero at 4, 1, 0", &[Why::NothingThere]),
        (Kind::Victory, "victory grail anywhere", &[]),
    ];
    for (kind, record, expected) in cases {
        assert_eq!(whys(&[(kind, record)], false), expected, "{record}");
    }
    let late = [
        (Kind::Loss, "loss last_day 5"),
        (
            Kind::TimedEvents,
            "timed_events { event \"\" day 5 for red humans event \"\" day 6 for red humans }",
        ),
    ];
    assert_eq!(whys(&late, false), [Why::TooLate(6)]);
    // A campaign brings heroes.
    let campaign = [(Kind::QuestGuard, "quest_guard wants hero valeska")];
    assert_eq!(whys(&campaign, true), []);
}

/// A campaign with three maps, of which the last is there.
fn campaign(version: u32) -> Vec<u8> {
    let mut header = version.to_le_bytes().to_vec();
    header.push(1);
    header.extend_from_slice(&[0; 8]);
    header.push(0);
    if version > 4 {
        header.push(0);
    }
    let artifacts = if version == 6 { 18 } else { 17 };
    for size in [0u32, 0, 1] {
        header.extend_from_slice(&[0; 4]);
        header.extend_from_slice(&size.to_le_bytes());
        header.extend_from_slice(&[0; 3 + 4 + 2 + 1 + 19]);
        header.extend(vec![0; artifacts + 1]);
    }
    header
}

#[test]
fn a_campaign_says_what_comes_along() {
    let scenarios = [
        "scenario\n    colour red\n    difficulty easy",
        "scenario\n    after 0, 7\n    colour pink\n    difficulty impossible\n    region \"a\"\n    \
         prologue video 1 music 2 \"b\"\n    epilogue video 3 music 4 \"\"\n    \
         keeps experience, artifacts\n    creatures pikeman, 151\n    artifacts spell_book, titans_thunder\n    \
         start red bonus {\n        spell fly for strongest_hero\n        \
         creatures 5 imp for generated_hero\n        building capitol\n        \
         artifact golden_bow for none\n        scroll fly for orrin\n        \
         primary 1 attack, 2 power for orrin\n        skill basic wisdom for 200\n        \
         resource 5 wood_and_ore\n        resource 6 rare_resources\n        resource 7 gold\n    }",
        "scenario\n    colour red\n    difficulty easy\n    \
         start heroes_of_map {\n        red 0\n    }",
        "scenario\n    colour red\n    difficulty easy\n    \
         start hero {\n        red orrin\n        blue none\n    }",
    ];
    for version in 4..=6 {
        let header = campaign(version);
        let sheet = Sheet::campaign(&header).unwrap();
        assert_eq!(sheet.places.len(), 1);
        let offset = sheet.places[0].offset;
        for scenario in scenarios {
            let text = format!("at campaign {offset:#x}\n{scenario}\n");
            let changed = compile(&text, &[sheet.clone()]).unwrap().remove(0);
            let mut again = String::new();
            let changed = Sheet::campaign(&changed).unwrap();
            assert!(print(&mut again, &changed, false).is_empty());
            assert!(again.ends_with(&text), "{again}\n{text}");
        }
        let text =
            format!("at campaign {offset}\nscenario colour red difficulty easy artifacts 143");
        assert_eq!(compile(&text, &[sheet]).is_ok(), version == 6);
    }
}
