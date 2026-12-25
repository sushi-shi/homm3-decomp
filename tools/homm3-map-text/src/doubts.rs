//! What a map says and the game never does.
//!
//! Every doubt follows a rule of the game's own code. A map without doubts can
//! still have a quest that nobody can do: whether an artifact or a creature can
//! be had is not looked at.

use std::collections::BTreeSet;
use std::fmt::{self, Display, Formatter};

use homm3_map::{
    Error, MapBody, MapHeader, ObjectTable, PlayerSlot, Terrain, Version, WorldPrefix,
};

use crate::place::{map_places, Kind};
use crate::records::{Goal, Loss, Quest, Reward, TimedEvent, Victory, Wants};
use crate::{Letters, Players, Record, Short, Spot};

/// Something in a map that has no effect.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Doubt {
    /// Offset of the record in the unpacked map.
    pub offset: usize,
    /// What the record is.
    pub kind: Kind,
    /// Where it is on the map, or whose it is.
    pub about: String,
    /// The name of the event in a list of events.
    pub event: Option<Letters>,
    /// What has no effect.
    pub why: Why,
}

/// Why something has no effect.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Why {
    /// None of its players is on the map, or only as a human or computer player
    /// whom it leaves out.
    ForNobody,
    /// It comes after the last day of the map.
    TooLate(u32),
    /// It has a message, and only players whom the computer plays get it.
    UnseenMessage,
    /// The last day of the quest is over on the first turn.
    LastDayOver,
    /// The quest wants an empty list.
    WantsNothing,
    /// No hero on the map has the identifier.
    NoSuchHero(u32),
    /// No monsters on the map have the identifier.
    NoSuchMonster(u32),
    /// The map does not let heroes come so far.
    LevelTooHigh {
        /// The level of the quest.
        wants: u32,
        /// The highest level of the map.
        limit: u8,
    },
    /// The player is not on the map.
    NoSuchPlayer(u8),
    /// The hero is neither placed on the map nor allowed on it.
    HeroNotAllowed(u8),
    /// The seer has no quest, so nobody gets the reward.
    RewardWithoutQuest,
    /// The seer takes and gives nothing.
    QuestWithoutReward,
    /// The object of a condition is not where the condition says.
    NothingThere,
}

impl Display for Why {
    fn fmt(&self, f: &mut Formatter<'_>) -> fmt::Result {
        match self {
            Self::ForNobody => f.write_str("reaches no player"),
            Self::TooLate(day) => write!(f, "has day {day} after the last day of the map"),
            Self::UnseenMessage => f.write_str("has a message that no human player gets"),
            Self::LastDayOver => f.write_str("has a last day that is over on the first turn"),
            Self::WantsNothing => f.write_str("wants an empty list, which nobody can bring"),
            Self::NoSuchHero(identifier) => {
                write!(f, "wants hero {identifier} beaten, who is not on the map")
            }
            Self::NoSuchMonster(identifier) => {
                write!(
                    f,
                    "wants monsters {identifier} beaten, who are not on the map"
                )
            }
            Self::LevelTooHigh { wants, limit } => {
                write!(f, "wants level {wants} on a map with level {limit} at most")
            }
            Self::NoSuchPlayer(player) => {
                write!(
                    f,
                    "wants player {}, who is not on the map",
                    crate::Player(*player)
                )
            }
            Self::HeroNotAllowed(hero) => {
                write!(
                    f,
                    "wants hero {}, who is not on the map",
                    crate::Hero(*hero)
                )
            }
            Self::RewardWithoutQuest => f.write_str("has a reward without a quest"),
            Self::QuestWithoutReward => f.write_str("has a quest without a reward"),
            Self::NothingThere => f.write_str("names a place without its object"),
        }
    }
}

/// What a map has besides its records.
struct Facts<'a> {
    header: MapHeader<'a>,
    /// The last day, if there is one.
    last_day: Option<u16>,
    hero_identifiers: BTreeSet<u32>,
    monster_identifiers: BTreeSet<u32>,
    placed_heroes: BTreeSet<u8>,
    towns: BTreeSet<[u8; 3]>,
    heroes: BTreeSet<[u8; 3]>,
    monsters: BTreeSet<[u8; 3]>,
    /// Whether the map is one of a campaign, which brings its own heroes.
    in_campaign: bool,
}

impl<'a> Facts<'a> {
    /// A condition names the square on which one enters a town or meets a hero,
    /// and an object has the coordinates of its lower right square.
    ///
    /// ```text
    ///   town            hero            hero who visits the town
    ///   . . . . .       . . .           . . . . .
    ///   . . . . .       . E @           . . . . .
    ///   . . E . @                       . . E . @    @ town and hero
    ///
    ///   E  the square of the condition  @  coordinates of the object
    /// ```
    ///
    /// The game moves a hero whose left neighbour is the entrance of a town onto
    /// that entrance.
    fn read(map: &'a [u8], in_campaign: bool) -> Result<Self, Error> {
        const TOWN_ENTRANCE: u8 = 2;
        const HERO_ENTRANCE: u8 = 1;
        let header = MapHeader::parse(map)?;
        let world = WorldPrefix::parse(header.world(), header.version)?;
        let terrain = Terrain::parse(world.map(), header.size, header.two_layers)?;
        let body = MapBody::parse(ObjectTable::parse(terrain.objects())?, header.version)?;
        let mut facts = Self {
            header,
            last_day: None,
            hero_identifiers: BTreeSet::new(),
            monster_identifiers: BTreeSet::new(),
            placed_heroes: BTreeSet::new(),
            towns: BTreeSet::new(),
            heroes: BTreeSet::new(),
            monsters: BTreeSet::new(),
            in_campaign,
        };
        for object in body.objects() {
            let [x, y, z] = object.coordinates;
            let mut payload = object.payload.bytes;
            let mut identifier = None;
            if header.version != Version::Restoration {
                if let Some((bytes, rest)) = payload.split_first_chunk() {
                    identifier = Some(u32::from_le_bytes(*bytes));
                    payload = rest;
                }
            }
            match object.object_class {
                // A place for a hero from an earlier map of the campaign.
                214 => {
                    facts.heroes.insert([x.wrapping_sub(HERO_ENTRANCE), y, z]);
                }
                34 | 62 | 70 => {
                    // The owner and the hero.
                    facts.placed_heroes.extend(payload.get(1));
                    facts.hero_identifiers.extend(identifier);
                    facts.heroes.insert([x.wrapping_sub(HERO_ENTRANCE), y, z]);
                }
                77 | 98 => {
                    facts.towns.insert([x.wrapping_sub(TOWN_ENTRANCE), y, z]);
                }
                54 | 71..=75 | 162..=164 => {
                    facts.monster_identifiers.extend(identifier);
                    facts.monsters.insert([x, y, z]);
                }
                _ => {}
            }
        }
        let visitors = facts
            .heroes
            .iter()
            .map(|[x, y, z]| [x.wrapping_sub(1), *y, *z]);
        let visitors: Vec<_> = visitors
            .filter(|square| facts.towns.contains(square))
            .collect();
        facts.heroes.extend(visitors);
        Ok(facts)
    }

    /// The players of a mask who can be on the map.
    fn slots(&self, players: Players) -> impl Iterator<Item = &PlayerSlot<'a>> {
        let slots = self.header.players.iter().enumerate();
        slots
            .filter(move |(number, _)| players.0 >> number & 1 != 0)
            .map(|(_, slot)| slot)
    }

    /// Who gets something that is for these players.
    fn audience(
        &self,
        players: Players,
        for_humans: bool,
        for_computers: bool,
        has_message: bool,
    ) -> Option<Why> {
        let human = for_humans && self.slots(players).any(|slot| slot.can_be_human);
        let computer = for_computers && self.slots(players).any(|slot| slot.can_be_computer);
        if !human && !computer {
            return Some(Why::ForNobody);
        }
        (!human && has_message).then_some(Why::UnseenMessage)
    }

    fn timed_event(&self, event: &TimedEvent) -> Vec<Why> {
        let has_message = !event.message.0.is_empty();
        let audience = self.audience(event.players, event.humans.0, event.computers, has_message);
        let day = u32::from(event.first_day) + 1;
        let too_late = self.last_day.is_some_and(|last| day > last.into());
        let too_late = too_late.then_some(Why::TooLate(day));
        audience.into_iter().chain(too_late).collect()
    }

    /// Whether a hero can be somewhere on the map.
    fn has_hero(&self, hero: u8) -> bool {
        let allowed = self.header.available_heroes.get(usize::from(hero / 8));
        self.in_campaign
            || allowed.is_some_and(|bits| bits >> (hero % 8) & 1 != 0)
            || self.placed_heroes.contains(&hero)
            || self.header.players.iter().any(|slot| slot.hero_id == hero)
    }

    fn quest(&self, quest: &Quest) -> Vec<Why> {
        let wants = match &quest.wants {
            Wants::Level(level) => {
                // 0 is no limit.
                let limit = u8::try_from(self.header.max_hero_level).unwrap_or_default();
                let too_high = limit != 0 && *level > limit.into();
                let wants = *level;
                too_high.then_some(Why::LevelTooHigh { wants, limit })
            }
            Wants::DefeatHero(identifier) => {
                let known = self.hero_identifiers.contains(identifier);
                (!known).then_some(Why::NoSuchHero(*identifier))
            }
            Wants::DefeatMonster(identifier) => {
                let known = self.monster_identifiers.contains(identifier);
                (!known).then_some(Why::NoSuchMonster(*identifier))
            }
            Wants::Artifacts(Short(artifacts)) => artifacts.is_empty().then_some(Why::WantsNothing),
            Wants::Creatures(Short(troops)) => troops.is_empty().then_some(Why::WantsNothing),
            Wants::BeHero(hero) => (!self.has_hero(hero.0)).then_some(Why::HeroNotAllowed(hero.0)),
            Wants::BePlayer(player) => {
                let mut slots = self.slots(Players(1u8.checked_shl(player.0.into()).unwrap_or(0)));
                let known = slots.any(|slot| slot.can_be_human || slot.can_be_computer);
                (!known).then_some(Why::NoSuchPlayer(player.0))
            }
            Wants::Primary(_) | Wants::Resources(_) => None,
        };
        let over = (quest.last_day == 0).then_some(Why::LastDayOver);
        wants.into_iter().chain(over).collect()
    }

    /// Whether the object of a goal is where the goal says.
    fn is_there(&self, goal: &Goal) -> bool {
        match goal {
            Goal::Upgrade(town, ..) | Goal::Capture(town) | Goal::Transport(_, town) => {
                self.towns.contains(&town.0)
            }
            Goal::Grail(town) => *town == Spot::ANY || self.towns.contains(&town.0),
            Goal::DefeatHero(hero) => self.heroes.contains(&hero.0),
            Goal::DefeatMonster(monster) => self.monsters.contains(&monster.0),
            _ => true,
        }
    }

    /// Doubts about the events of a list, with their names.
    fn events<'e>(
        &self,
        events: impl Iterator<Item = &'e TimedEvent>,
    ) -> Vec<(Option<Letters>, Why)> {
        let whys = events.flat_map(|event| {
            let whys = self.timed_event(event).into_iter();
            whys.map(|why| (Some(event.name.clone()), why))
        });
        whys.collect()
    }

    fn whys(&self, record: &Record) -> Vec<(Option<Letters>, Why)> {
        let whys = match record {
            Record::TimedEvents(events) => return self.events(events.0.iter()),
            Record::TownEvents(events) => {
                return self.events(events.0.iter().map(|event| &event.event));
            }
            Record::Victory(Victory::Special { goal, .. }) if !self.is_there(goal) => {
                vec![Why::NothingThere]
            }
            Record::Loss(Loss::Town(town)) if !self.towns.contains(&town.0) => {
                vec![Why::NothingThere]
            }
            Record::Loss(Loss::Hero(hero)) if !self.heroes.contains(&hero.0) => {
                vec![Why::NothingThere]
            }
            Record::Event(event) => {
                let treasure = event.gift.treasure.as_ref();
                let message = treasure.is_some_and(|treasure| !treasure.message.0.is_empty());
                let why = self.audience(event.players, true, event.computers, message);
                why.into_iter().collect()
            }
            Record::QuestGuard(guard) => {
                let quest = guard.quest.as_ref();
                quest.map_or_else(Vec::new, |quest| self.quest(quest))
            }
            Record::Seer(seer) => match (&seer.quest.0, &seer.reward) {
                (None, Reward::Nothing) => Vec::new(),
                (None, _) => vec![Why::RewardWithoutQuest],
                (Some(quest), reward) => {
                    let mut whys = self.quest(quest);
                    whys.extend((*reward == Reward::Nothing).then_some(Why::QuestWithoutReward));
                    whys
                }
            },
            _ => Vec::new(),
        };
        whys.into_iter().map(|why| (None, why)).collect()
    }
}

/// Finds what an unpacked map says without effect.
///
/// # Errors
///
/// A map that the game cannot read.
pub fn doubts(map: &[u8], in_campaign: bool) -> Result<Vec<Doubt>, Error> {
    let (version, places) = map_places(map)?;
    let mut facts = Facts::read(map, in_campaign)?;
    let mut doubts = Vec::new();
    for place in places {
        let Ok(record) = Record::read(place.kind, place.bytes, version) else {
            continue;
        };
        // The conditions come before everything else in a map.
        if let Record::Loss(Loss::LastDay(day)) = record {
            facts.last_day = Some(day);
        }
        let whys = facts.whys(&record).into_iter();
        doubts.extend(whys.map(|(event, why)| Doubt {
            offset: place.offset,
            kind: place.kind,
            about: place.about.clone(),
            event,
            why,
        }));
    }
    Ok(doubts)
}
