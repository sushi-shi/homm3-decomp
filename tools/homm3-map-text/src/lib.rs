//! What the makers of maps and campaigns wrote, as text and back to the same
//! bytes: events, quests, messages, rumours, biographies, the conditions of
//! victory and loss, and what a campaign says of its maps.
//!
//! `docs/formats/map-texts.md` describes the text form.

mod doubts;
mod names;
mod place;
mod records;
mod scenario;
mod sheet;
mod text;
mod wire;
mod words;

pub use doubts::{doubts, Doubt, Why};
pub use names::{
    Army, Artifact, Creature, Hero, Player, Players, Primary, Resources, Skill, Spell, Spot, Troop,
};
pub use place::{campaign_places, map_places, Kind, Place};
pub use records::{
    Event, Find, Gift, Goal, Humans, Identifier, Loss, Monster, Pile, Quest, QuestGuard, Reward,
    Rumour, Scroll, Seer, SeerQuest, Sign, Spoils, TimedEvent, TownEvent, Treasure, Victory, Wants,
};
pub use scenario::{
    ArtifactMask, Before, Bonus, Bonuses, Crossover, Cutscene, HeroChoice, Scenario, Start,
};
pub use sheet::{compile, print, Fault, Part, Sheet, Unsaid};
pub use text::Mistake;
pub use wire::{Letters, Long, Misfit, Reserved, Short, Unreadable};

use homm3_map::Version;

use records::Say;
use text::{Page, Text};
use wire::{Input, Output, Wire};

/// A record of any kind.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Record {
    /// How the map can be won.
    Victory(Victory),
    /// How it can be lost.
    Loss(Loss),
    /// What people say in taverns.
    Rumours(Long<Rumour>),
    /// What happens on a day.
    TimedEvents(Long<TimedEvent>),
    /// What happens in a town on a day.
    TownEvents(Long<TownEvent>),
    /// The biography of a hero, if it is not the game's own.
    Biography(Option<Letters>),
    /// An event on the map.
    Event(Event),
    /// Pandora's box.
    Box(Gift),
    /// An artifact.
    Artifact(Find),
    /// A spell scroll.
    Scroll(Scroll),
    /// A resource.
    Resource(Pile),
    /// Monsters.
    Monster(Monster),
    /// A sign or a bottle in the sea.
    Sign(Sign),
    /// A seer's hut.
    Seer(Seer),
    /// The guard of a quest.
    QuestGuard(QuestGuard),
    /// What the campaign says of a map.
    Scenario(Scenario),
}

impl Record {
    /// Reads a record from its bytes in a map of this version.
    ///
    /// # Errors
    ///
    /// Bytes that the text form cannot say, such as reserved ones that are set.
    pub fn read(kind: Kind, bytes: &[u8], version: Version) -> Result<Self, Unreadable> {
        fn whole<T: Wire>(bytes: &[u8], version: Version) -> Result<T, Unreadable> {
            Input::whole(bytes, version, T::read)
        }
        Ok(match kind {
            Kind::Victory => Self::Victory(whole(bytes, version)?),
            Kind::Loss => Self::Loss(whole(bytes, version)?),
            Kind::Rumours => Self::Rumours(whole(bytes, version)?),
            Kind::TimedEvents => Self::TimedEvents(whole(bytes, version)?),
            Kind::TownEvents => Self::TownEvents(whole(bytes, version)?),
            Kind::Biography => Self::Biography(whole(bytes, version)?),
            Kind::Event => Self::Event(whole(bytes, version)?),
            Kind::Box => Self::Box(whole(bytes, version)?),
            Kind::Artifact => Self::Artifact(whole(bytes, version)?),
            Kind::Scroll => Self::Scroll(whole(bytes, version)?),
            Kind::Resource => Self::Resource(whole(bytes, version)?),
            Kind::Monster => Self::Monster(whole(bytes, version)?),
            Kind::Sign => Self::Sign(whole(bytes, version)?),
            Kind::Seer => Self::Seer(whole(bytes, version)?),
            Kind::QuestGuard => Self::QuestGuard(whole(bytes, version)?),
            Kind::Scenario { maps } => Self::Scenario(Input::whole(bytes, version, |input| {
                Scenario::read(input, maps)
            })?),
        })
    }

    /// The bytes of the record in a map of this version.
    ///
    /// # Errors
    ///
    /// Something that a map of this version cannot have.
    pub fn write(&self, version: Version) -> Result<Vec<u8>, Misfit> {
        let mut output = Output {
            bytes: Vec::new(),
            version,
        };
        match self {
            Self::Victory(record) => record.write(&mut output),
            Self::Loss(record) => record.write(&mut output),
            Self::Rumours(record) => record.write(&mut output),
            Self::TimedEvents(record) => record.write(&mut output),
            Self::TownEvents(record) => record.write(&mut output),
            Self::Biography(record) => record.write(&mut output),
            Self::Event(record) => record.write(&mut output),
            Self::Box(record) => record.write(&mut output),
            Self::Artifact(record) => record.write(&mut output),
            Self::Scroll(record) => record.write(&mut output),
            Self::Resource(record) => record.write(&mut output),
            Self::Monster(record) => record.write(&mut output),
            Self::Sign(record) => record.write(&mut output),
            Self::Seer(record) => record.write(&mut output),
            Self::QuestGuard(record) => record.write(&mut output),
            Self::Scenario(record) => record.write(&mut output),
        }?;
        Ok(output.bytes)
    }

    /// Whether the maker of the map said nothing here.
    #[must_use]
    pub fn is_blank(&self) -> bool {
        match self {
            Self::TownEvents(events) => events.0.is_empty(),
            Self::Biography(biography) => biography.is_none(),
            Self::Artifact(find) => find.treasure.is_none(),
            Self::Scroll(scroll) => scroll.treasure.is_none(),
            Self::Resource(pile) => pile.treasure.is_none(),
            Self::Monster(monster) => monster.spoils.is_none(),
            Self::Sign(sign) => sign.message.0.is_empty(),
            Self::QuestGuard(guard) => guard.quest.is_none(),
            Self::Seer(seer) => seer.quest.0.is_none() && seer.reward == Reward::Nothing,
            _ => false,
        }
    }

    fn say(&self, page: &mut Page) {
        match self {
            Self::Victory(record) => record.say(page),
            Self::Loss(record) => record.say(page),
            Self::Rumours(rumours) => {
                page.block("rumours", &rumours.0, |page, rumour| rumour.say(page));
            }
            Self::TimedEvents(events) => {
                page.block("timed_events", &events.0, |page, event| event.say(page));
            }
            Self::TownEvents(events) => {
                page.block("town_events", &events.0, |page, event| event.say(page));
            }
            Self::Biography(None) => page.line("biography none"),
            Self::Biography(Some(letters)) => page.line(format_args!("biography {letters}")),
            Self::Event(record) => record.say(page),
            Self::Box(record) => record.say(page),
            Self::Artifact(record) => record.say(page),
            Self::Scroll(record) => record.say(page),
            Self::Resource(record) => record.say(page),
            Self::Monster(record) => record.say(page),
            Self::Sign(record) => record.say(page),
            Self::Seer(record) => record.say(page),
            Self::QuestGuard(record) => record.say(page),
            Self::Scenario(record) => record.say(page),
        }
    }

    /// Reads the text form of a record of this kind.
    fn parse(kind: Kind, text: &mut Text<'_>) -> Result<Self, Mistake> {
        Ok(match kind {
            Kind::Victory => Self::Victory(Say::parse(text)?),
            Kind::Loss => Self::Loss(Say::parse(text)?),
            Kind::Rumours => {
                text.word("rumours")?;
                Self::Rumours(Long(text.block(Say::parse)?))
            }
            Kind::TimedEvents => {
                text.word("timed_events")?;
                Self::TimedEvents(Long(text.block(Say::parse)?))
            }
            Kind::TownEvents => {
                text.word("town_events")?;
                Self::TownEvents(Long(text.block(Say::parse)?))
            }
            Kind::Biography => {
                text.word("biography")?;
                Self::Biography(if text.accept(words::NONE)? {
                    None
                } else {
                    Some(text.quoted()?)
                })
            }
            Kind::Event => Self::Event(Say::parse(text)?),
            Kind::Box => Self::Box(Say::parse(text)?),
            Kind::Artifact => Self::Artifact(Say::parse(text)?),
            Kind::Scroll => Self::Scroll(Say::parse(text)?),
            Kind::Resource => Self::Resource(Say::parse(text)?),
            Kind::Monster => Self::Monster(Say::parse(text)?),
            Kind::Sign => Self::Sign(Say::parse(text)?),
            Kind::Seer => Self::Seer(Say::parse(text)?),
            Kind::QuestGuard => Self::QuestGuard(Say::parse(text)?),
            Kind::Scenario { .. } => Self::Scenario(Say::parse(text)?),
        })
    }
}
