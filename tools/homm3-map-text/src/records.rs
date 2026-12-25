//! The records of a map in which its maker says what happens.

use homm3_map::Version;

use crate::names::{
    parse_amounts, parse_amounts_behind, parse_army, parse_short, parse_text, say_amounts,
    say_army, say_text, Amounts, Army, Artifact, Bits, Creature, Hero, Name, Player, Players,
    Primary, Resources, Skill, Spell, Spot, Troop,
};
use crate::text::{Mistake, Page, Text};
use crate::wire::{wire, Input, Letters, Misfit, Output, Reserved, Short, Unreadable, Wire};
use crate::words::{ARTIFACTS, BUILDINGS, CASTLES, DWELLINGS, HALLS, MOODS, PRIMARY, RESOURCES};

/// A record as lines of the text form.
pub(crate) trait Say: Sized {
    fn say(&self, page: &mut Page);
    fn parse(text: &mut Text<'_>) -> Result<Self, Mistake>;
}

wire! {
    /// What every guarded thing on the map can have.
    pub struct Treasure {
        /// Shown to a human player who comes.
        pub message: Letters,
        /// Who has to be beaten first.
        pub guards: Option<Army>,
        /// Unused.
        pub reserved: Reserved<4>,
    }

    /// What an event or a box gives and takes.
    pub struct Gift {
        /// The message and guards.
        pub treasure: Option<Treasure>,
        /// Experience for the hero.
        pub experience: i32,
        /// Spell points, or less of them.
        pub mana: i32,
        /// Morale until the next battle.
        pub morale: i8,
        /// Luck until the next battle.
        pub luck: i8,
        /// Resources, or less of them.
        pub resources: Resources,
        /// Levels of the primary skills.
        pub primary: Primary,
        /// Secondary skills.
        pub skills: Short<Skill>,
        /// Artifacts.
        pub artifacts: Short<Artifact>,
        /// Spells.
        pub spells: Short<Spell>,
        /// Creatures. The game has places for seven.
        pub creatures: Short<Troop>,
        /// Unused.
        pub reserved: Reserved<8>,
    }

    /// An event on the map.
    pub struct Event {
        /// What happens.
        pub gift: Gift,
        /// The players it is for.
        pub players: Players,
        /// Whether it is also for players whom the computer plays.
        pub computers: bool,
        /// Whether the first visit removes it.
        pub once: bool,
        /// Unused.
        pub reserved: Reserved<4>,
    }

    /// An artifact on the map.
    pub struct Find {
        /// The message and guards.
        pub treasure: Option<Treasure>,
    }

    /// A spell scroll on the map.
    pub struct Scroll {
        /// The message and guards.
        pub treasure: Option<Treasure>,
        /// Its spell.
        pub spell: Spell,
        /// Unused.
        pub reserved: Reserved<3>,
    }

    /// A pile of resources on the map.
    pub struct Pile {
        /// The message and guards.
        pub treasure: Option<Treasure>,
        /// How much, or 0 for the usual amount.
        pub amount: i32,
        /// Unused.
        pub reserved: Reserved<4>,
    }

    /// What monsters say and have.
    pub struct Spoils {
        /// Shown before the battle.
        pub message: Letters,
        /// Resources for the winner.
        pub resources: Resources,
        /// An artifact for the winner.
        pub artifact: Artifact,
    }

    /// Monsters on the map.
    pub struct Monster {
        /// The number by which a quest finds them.
        pub identifier: Identifier,
        /// How many, or 0 for the usual number.
        pub count: u16,
        /// What they think of a hero.
        pub mood: u8,
        /// What they say and have.
        pub spoils: Option<Spoils>,
        /// Whether they fight to the end.
        pub never_flees: bool,
        /// Whether their number stays as it is.
        pub never_grows: bool,
        /// Unused.
        pub reserved: Reserved<2>,
    }

    /// The text of a sign or of a bottle in the sea.
    pub struct Sign {
        /// The text, or none for one of the game's own.
        pub message: Letters,
        /// Unused.
        pub reserved: Reserved<4>,
    }

    /// Something that happens on a day.
    pub struct TimedEvent {
        /// The name in the editor. The game skips it.
        pub name: Letters,
        /// Shown to the player.
        pub message: Letters,
        /// Resources, or less of them.
        pub resources: Resources,
        /// The players it is for.
        pub players: Players,
        /// Whether it is for human players.
        pub humans: Humans,
        /// Whether it is for players whom the computer plays.
        pub computers: bool,
        /// The first day, from 0.
        pub first_day: u16,
        /// Days until it happens again, or 0 for never.
        pub interval: u16,
        /// Unused.
        pub reserved: Reserved<16>,
    }

    /// A timed event of a town. It is for the player who has the town.
    pub struct TownEvent {
        /// When it happens and what everybody sees.
        pub event: TimedEvent,
        /// Bits for the buildings it builds.
        pub buildings: [u8; 6],
        /// More creatures in the seven dwellings.
        pub growth: [u16; 7],
        /// Unused.
        pub reserved: Reserved<4>,
    }

    /// Something people say in taverns.
    pub struct Rumour {
        /// The name in the editor. The game skips it.
        pub name: Letters,
        /// The rumour.
        pub message: Letters,
    }

    /// A quest of a guard.
    pub struct QuestGuard {
        /// The quest, or none for a guard that lets nobody pass.
        pub quest: Option<Quest>,
    }

    /// A seer's hut.
    pub struct Seer {
        /// The quest.
        pub quest: SeerQuest,
        /// What the seer gives for it.
        pub reward: Reward,
        /// Unused.
        pub reserved: Reserved<2>,
    }
}

/// The number by which quests find monsters. Maps of Restoration of Erathia
/// do not have it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Identifier(pub Option<u32>);

impl Wire for Identifier {
    fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
        if input.version == Version::Restoration {
            Ok(Self(None))
        } else {
            u32::read(input).map(|identifier| Self(Some(identifier)))
        }
    }

    fn write(&self, output: &mut Output) -> Result<(), Misfit> {
        match (self.0, output.version) {
            (None, Version::Restoration) => Ok(()),
            (Some(identifier), version) if version != Version::Restoration => {
                identifier.write(output)
            }
            (None, _) => Err(Misfit("monsters of this map need `identifier`")),
            (Some(_), _) => Err(Misfit(
                "monsters in a map of Restoration of Erathia have no `identifier`",
            )),
        }
    }
}

/// Whether an event is for human players. Only maps of The Shadow of Death say
/// it; events of older maps always are.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Humans(pub bool);

impl Wire for Humans {
    fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
        if input.version == Version::ShadowOfDeath {
            bool::read(input).map(Self)
        } else {
            Ok(Self(true))
        }
    }

    fn write(&self, output: &mut Output) -> Result<(), Misfit> {
        match output.version {
            Version::ShadowOfDeath => self.0.write(output),
            _ if self.0 => Ok(()),
            _ => Err(Misfit("events of this map are always for `humans`")),
        }
    }
}

/// What a quest asks for.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Wants {
    /// A hero of this level.
    Level(u32),
    /// A hero with these primary skills.
    Primary(Primary),
    /// The hero with this identifier beaten.
    DefeatHero(u32),
    /// The monsters with this identifier beaten.
    DefeatMonster(u32),
    /// These artifacts.
    Artifacts(Short<Artifact>),
    /// These creatures.
    Creatures(Short<Troop>),
    /// These resources.
    Resources(Resources),
    /// This hero.
    BeHero(Hero),
    /// This player.
    BePlayer(Player),
}

/// A quest with its texts.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Quest {
    /// What it asks for.
    pub wants: Wants,
    /// The last day on which it can be done, or -1 for no limit.
    pub last_day: i32,
    /// Shown at the first visit.
    pub proposal: Letters,
    /// Shown at a visit without what it asks for.
    pub progress: Letters,
    /// Shown at a visit with it.
    pub completed: Letters,
}

const NO_LAST_DAY: i32 = -1;

/// A type byte with 0 for no quest.
impl Wire for Option<Quest> {
    fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
        let unknown = input.error("an unknown kind of quest");
        let wants = match u8::read(input)? {
            0 => return Ok(None),
            1 => Wants::Level(Wire::read(input)?),
            2 => Wants::Primary(Wire::read(input)?),
            3 => Wants::DefeatHero(Wire::read(input)?),
            4 => Wants::DefeatMonster(Wire::read(input)?),
            5 => Wants::Artifacts(Wire::read(input)?),
            6 => Wants::Creatures(Wire::read(input)?),
            7 => Wants::Resources(Wire::read(input)?),
            8 => Wants::BeHero(Wire::read(input)?),
            9 => Wants::BePlayer(Wire::read(input)?),
            _ => return Err(unknown),
        };
        Ok(Some(Quest {
            wants,
            last_day: Wire::read(input)?,
            proposal: Wire::read(input)?,
            progress: Wire::read(input)?,
            completed: Wire::read(input)?,
        }))
    }

    fn write(&self, output: &mut Output) -> Result<(), Misfit> {
        let Some(quest) = self else {
            return 0u8.write(output);
        };
        match &quest.wants {
            Wants::Level(level) => output.tagged(1, level),
            Wants::Primary(levels) => output.tagged(2, levels),
            Wants::DefeatHero(identifier) => output.tagged(3, identifier),
            Wants::DefeatMonster(identifier) => output.tagged(4, identifier),
            Wants::Artifacts(artifacts) => output.tagged(5, artifacts),
            Wants::Creatures(creatures) => output.tagged(6, creatures),
            Wants::Resources(resources) => output.tagged(7, resources),
            Wants::BeHero(hero) => output.tagged(8, hero),
            Wants::BePlayer(player) => output.tagged(9, player),
        }?;
        quest.last_day.write(output)?;
        quest.proposal.write(output)?;
        quest.progress.write(output)?;
        quest.completed.write(output)
    }
}

/// The quest of a seer. In a map of Restoration of Erathia it is one byte for
/// an artifact, which the game reads as a quest without a last day and texts.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct SeerQuest(pub Option<Quest>);

impl SeerQuest {
    fn bring(artifact: Artifact) -> Quest {
        Quest {
            wants: Wants::Artifacts(Short(vec![artifact])),
            last_day: NO_LAST_DAY,
            proposal: Letters::default(),
            progress: Letters::default(),
            completed: Letters::default(),
        }
    }
}

impl Wire for SeerQuest {
    fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
        if input.version != Version::Restoration {
            return Wire::read(input).map(Self);
        }
        let artifact = Artifact::read(input)?;
        Ok(Self(artifact.0.map(|_| Self::bring(artifact))))
    }

    fn write(&self, output: &mut Output) -> Result<(), Misfit> {
        if output.version != Version::Restoration {
            return self.0.write(output);
        }
        let Some(quest) = &self.0 else {
            return Artifact(None).write(output);
        };
        match &quest.wants {
            Wants::Artifacts(Short(artifacts))
                if artifacts.len() == 1 && *quest == Self::bring(artifacts[0]) =>
            {
                artifacts[0].write(output)
            }
            _ => Err(Misfit(
                "a seer in a map of Restoration of Erathia wants one artifact, without texts and last day",
            )),
        }
    }
}

/// What a seer gives.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Reward {
    /// Nothing.
    Nothing,
    /// Experience.
    Experience(i32),
    /// Spell points.
    Mana(i32),
    /// Morale.
    Morale(u8),
    /// Luck.
    Luck(u8),
    /// A resource and its amount.
    Resource(u8, i32),
    /// A primary skill and its levels.
    Primary(u8, u8),
    /// A secondary skill.
    Skill(Skill),
    /// An artifact.
    Artifact(Artifact),
    /// A spell.
    Spell(Spell),
    /// Creatures.
    Creatures(Troop),
}

impl Wire for Reward {
    fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
        let unknown = input.error("an unknown reward");
        Ok(match u8::read(input)? {
            0 => Self::Nothing,
            1 => Self::Experience(Wire::read(input)?),
            2 => Self::Mana(Wire::read(input)?),
            3 => Self::Morale(Wire::read(input)?),
            4 => Self::Luck(Wire::read(input)?),
            5 => Self::Resource(Wire::read(input)?, Wire::read(input)?),
            6 => Self::Primary(Wire::read(input)?, Wire::read(input)?),
            7 => Self::Skill(Wire::read(input)?),
            8 => Self::Artifact(Wire::read(input)?),
            9 => Self::Spell(Wire::read(input)?),
            10 => Self::Creatures(Wire::read(input)?),
            _ => return Err(unknown),
        })
    }

    fn write(&self, output: &mut Output) -> Result<(), Misfit> {
        match self {
            Self::Nothing => 0u8.write(output),
            Self::Experience(points) => output.tagged(1, points),
            Self::Mana(points) => output.tagged(2, points),
            Self::Morale(points) => output.tagged(3, points),
            Self::Luck(points) => output.tagged(4, points),
            Self::Resource(kind, amount) => {
                output.tagged(5, kind)?;
                amount.write(output)
            }
            Self::Primary(skill, levels) => [6, *skill, *levels].write(output),
            Self::Skill(skill) => output.tagged(7, skill),
            Self::Artifact(artifact) => output.tagged(8, artifact),
            Self::Spell(spell) => output.tagged(9, spell),
            Self::Creatures(troop) => output.tagged(10, troop),
        }
    }
}

/// How a map can be won besides beating everybody.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Goal {
    /// A hero has this artifact.
    Artifact(Artifact),
    /// A player has so many of these creatures.
    Creatures(Creature, u32),
    /// A player has so much of this resource.
    Resource(u8, u32),
    /// The town has this hall and this castle.
    Upgrade(Spot, u8, u8),
    /// The Grail is in this town, or in any.
    Grail(Spot),
    /// The hero who starts there is beaten.
    DefeatHero(Spot),
    /// The town is taken.
    Capture(Spot),
    /// The monsters are beaten.
    DefeatMonster(Spot),
    /// One player has all dwellings of creatures.
    Dwellings,
    /// One player has all mines.
    Mines,
    /// A hero brings the artifact to the town.
    Transport(u8, Spot),
    /// No monsters are left. The editor does not offer it.
    AllMonsters,
    /// So many days have passed. The editor does not offer it.
    Survive(u32),
}

/// The victory condition of a map.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Victory {
    /// Beat everybody.
    Standard,
    /// Something else.
    Special {
        /// What.
        goal: Goal,
        /// Whether beating everybody also wins.
        normal: bool,
        /// Whether players win by it whom the computer plays.
        computers: bool,
    },
}

const STANDARD: u8 = 0xff;

impl Wire for Victory {
    fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
        let unknown = input.error("an unknown victory condition");
        let kind = u8::read(input)?;
        if kind == STANDARD {
            return Ok(Self::Standard);
        }
        let normal = Wire::read(input)?;
        let computers = Wire::read(input)?;
        let goal = match kind {
            0 => Goal::Artifact(Wire::read(input)?),
            1 => Goal::Creatures(Wire::read(input)?, Wire::read(input)?),
            2 => Goal::Resource(Wire::read(input)?, Wire::read(input)?),
            3 => Goal::Upgrade(Wire::read(input)?, Wire::read(input)?, Wire::read(input)?),
            4 => Goal::Grail(Wire::read(input)?),
            5 => Goal::DefeatHero(Wire::read(input)?),
            6 => Goal::Capture(Wire::read(input)?),
            7 => Goal::DefeatMonster(Wire::read(input)?),
            8 => Goal::Dwellings,
            9 => Goal::Mines,
            10 => Goal::Transport(Wire::read(input)?, Wire::read(input)?),
            11 => Goal::AllMonsters,
            12 => Goal::Survive(Wire::read(input)?),
            _ => return Err(unknown),
        };
        Ok(Self::Special {
            goal,
            normal,
            computers,
        })
    }

    fn write(&self, output: &mut Output) -> Result<(), Misfit> {
        let Self::Special {
            goal,
            normal,
            computers,
        } = self
        else {
            return STANDARD.write(output);
        };
        let kind: u8 = match goal {
            Goal::Artifact(_) => 0,
            Goal::Creatures(..) => 1,
            Goal::Resource(..) => 2,
            Goal::Upgrade(..) => 3,
            Goal::Grail(_) => 4,
            Goal::DefeatHero(_) => 5,
            Goal::Capture(_) => 6,
            Goal::DefeatMonster(_) => 7,
            Goal::Dwellings => 8,
            Goal::Mines => 9,
            Goal::Transport(..) => 10,
            Goal::AllMonsters => 11,
            Goal::Survive(_) => 12,
        };
        kind.write(output)?;
        normal.write(output)?;
        computers.write(output)?;
        match goal {
            Goal::Artifact(artifact) => artifact.write(output),
            Goal::Creatures(creature, count) => {
                creature.write(output)?;
                count.write(output)
            }
            Goal::Resource(kind, amount) => {
                kind.write(output)?;
                amount.write(output)
            }
            Goal::Upgrade(town, hall, castle) => {
                town.write(output)?;
                [*hall, *castle].write(output)
            }
            Goal::Grail(place)
            | Goal::DefeatHero(place)
            | Goal::Capture(place)
            | Goal::DefeatMonster(place) => place.write(output),
            Goal::Dwellings | Goal::Mines | Goal::AllMonsters => Ok(()),
            Goal::Transport(artifact, town) => output.tagged(*artifact, town),
            Goal::Survive(days) => days.write(output),
        }
    }
}

/// How a map can be lost besides losing everything.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Loss {
    /// Lose everything.
    Standard,
    /// The town is lost.
    Town(Spot),
    /// The hero who starts there is lost.
    Hero(Spot),
    /// This day has passed.
    LastDay(u16),
}

impl Wire for Loss {
    fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
        let unknown = input.error("an unknown loss condition");
        Ok(match u8::read(input)? {
            STANDARD => Self::Standard,
            0 => Self::Town(Wire::read(input)?),
            1 => Self::Hero(Wire::read(input)?),
            2 => Self::LastDay(Wire::read(input)?),
            _ => return Err(unknown),
        })
    }

    fn write(&self, output: &mut Output) -> Result<(), Misfit> {
        match self {
            Self::Standard => STANDARD.write(output),
            Self::Town(place) => output.tagged(0, place),
            Self::Hero(place) => output.tagged(1, place),
            Self::LastDay(day) => output.tagged(2, day),
        }
    }
}

fn say_treasure(page: &mut Page, treasure: Option<&Treasure>) {
    if let Some(treasure) = treasure {
        page.line(format_args!("message {}", treasure.message));
        if let Some(guards) = &treasure.guards {
            say_army(page, "guards", guards);
        }
    }
}

fn parse_treasure(text: &mut Text<'_>) -> Result<Option<Treasure>, Mistake> {
    let Some(message) = text.quoted_behind("message")? else {
        return Ok(None);
    };
    Ok(Some(Treasure {
        message,
        guards: text
            .accept("guards")?
            .then(|| parse_army(text))
            .transpose()?,
        reserved: Reserved,
    }))
}

fn say_gift(page: &mut Page, gift: &Gift) {
    say_treasure(page, gift.treasure.as_ref());
    page.number("experience", gift.experience);
    page.number("mana", gift.mana);
    page.number("morale", gift.morale);
    page.number("luck", gift.luck);
    say_amounts(page, "gives", &gift.resources, RESOURCES);
    say_amounts(page, "primary", &gift.primary, PRIMARY);
    page.list("skills", &gift.skills.0);
    page.list("artifacts", &gift.artifacts.0);
    page.list("spells", &gift.spells.0);
    page.list("creatures", &gift.creatures.0);
}

fn parse_gift(text: &mut Text<'_>) -> Result<Gift, Mistake> {
    Ok(Gift {
        treasure: parse_treasure(text)?,
        experience: text.number_behind("experience")?,
        mana: text.number_behind("mana")?,
        morale: text.number_behind("morale")?,
        luck: text.number_behind("luck")?,
        resources: parse_amounts_behind(text, "gives", RESOURCES)?,
        primary: parse_amounts_behind(text, "primary", PRIMARY)?,
        skills: parse_short(text, "skills", Skill::parse)?,
        artifacts: parse_short(text, "artifacts", Artifact::parse)?,
        spells: parse_short(text, "spells", Spell::parse)?,
        creatures: parse_short(text, "creatures", Troop::parse)?,
        reserved: Reserved,
    })
}

/// The word if the flag is set.
const fn flag(set: bool, word: &'static str) -> &'static str {
    if set {
        word
    } else {
        ""
    }
}

impl Say for Event {
    fn say(&self, page: &mut Page) {
        let computers = flag(self.computers, " computers");
        let once = flag(self.once, " once");
        page.line(format_args!("event for {}{computers}{once}", self.players));
        page.inside(|page| say_gift(page, &self.gift));
    }

    fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
        text.word("event")?;
        text.word("for")?;
        Ok(Self {
            players: Players::parse(text)?,
            computers: text.accept("computers")?,
            once: text.accept("once")?,
            gift: parse_gift(text)?,
            reserved: Reserved,
        })
    }
}

impl Say for Gift {
    fn say(&self, page: &mut Page) {
        page.line("box");
        page.inside(|page| say_gift(page, self));
    }

    fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
        text.word("box")?;
        parse_gift(text)
    }
}

impl Say for Find {
    fn say(&self, page: &mut Page) {
        page.line("artifact");
        page.inside(|page| say_treasure(page, self.treasure.as_ref()));
    }

    fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
        text.word("artifact")?;
        parse_treasure(text).map(|treasure| Self { treasure })
    }
}

impl Say for Scroll {
    fn say(&self, page: &mut Page) {
        page.line(format_args!("scroll {}", self.spell));
        page.inside(|page| say_treasure(page, self.treasure.as_ref()));
    }

    fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
        text.word("scroll")?;
        Ok(Self {
            spell: Spell::parse(text)?,
            treasure: parse_treasure(text)?,
            reserved: Reserved,
        })
    }
}

impl Say for Pile {
    fn say(&self, page: &mut Page) {
        page.line(format_args!("resource {}", self.amount));
        page.inside(|page| say_treasure(page, self.treasure.as_ref()));
    }

    fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
        text.word("resource")?;
        Ok(Self {
            amount: text.number()?,
            treasure: parse_treasure(text)?,
            reserved: Reserved,
        })
    }
}

impl Say for Monster {
    fn say(&self, page: &mut Page) {
        let mood = Name(MOODS, self.mood.into());
        let flees = flag(self.never_flees, " never_flees");
        let grows = flag(self.never_grows, " never_grows");
        page.line(format_args!("monster {} {mood}{flees}{grows}", self.count));
        page.inside(|page| {
            if let Some(identifier) = self.identifier.0 {
                page.line(format_args!("identifier {identifier}"));
            }
            if let Some(spoils) = &self.spoils {
                page.line(format_args!("message {}", spoils.message));
                say_amounts(page, "gives", &spoils.resources, RESOURCES);
                if spoils.artifact.0.is_some() {
                    page.line(format_args!("artifact {}", spoils.artifact));
                }
            }
        });
    }

    fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
        text.word("monster")?;
        let count = text.number()?;
        let mood = text.named(MOODS, None)?;
        let never_flees = text.accept("never_flees")?;
        let never_grows = text.accept("never_grows")?;
        let identifier = text.accept("identifier")?;
        let identifier = identifier.then(|| text.number()).transpose()?;
        let message = text.quoted_behind("message")?;
        let spoils = message.map(|message| {
            Ok(Spoils {
                message,
                resources: parse_amounts_behind(text, "gives", RESOURCES)?,
                artifact: if text.accept("artifact")? {
                    Artifact::parse(text)?
                } else {
                    Artifact(None)
                },
            })
        });
        Ok(Self {
            identifier: Identifier(identifier),
            count,
            mood,
            spoils: spoils.transpose()?,
            never_flees,
            never_grows,
            reserved: Reserved,
        })
    }
}

impl Say for Sign {
    fn say(&self, page: &mut Page) {
        page.line(format_args!("sign {}", self.message));
    }

    fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
        text.word("sign")?;
        Ok(Self {
            message: text.quoted()?,
            reserved: Reserved,
        })
    }
}

impl Say for TimedEvent {
    fn say(&self, page: &mut Page) {
        let day = u32::from(self.first_day) + 1;
        let every = match self.interval {
            0 => String::new(),
            interval => format!(" every {interval}"),
        };
        let humans = flag(self.humans.0, " humans");
        let computers = flag(self.computers, " computers");
        page.line(format_args!(
            "event {} day {day}{every} for {}{humans}{computers}",
            self.name, self.players
        ));
        page.inside(|page| {
            say_amounts(page, "gives", &self.resources, RESOURCES);
            say_text(page, "message", &self.message);
        });
    }

    fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
        text.word("event")?;
        let name = text.quoted()?;
        text.word("day")?;
        let start = text.expected("a day from 1 to 65536");
        let day: u32 = text.number()?;
        let first_day = day.checked_sub(1).and_then(|day| u16::try_from(day).ok());
        let interval = text.number_behind("every")?;
        text.word("for")?;
        Ok(Self {
            name,
            first_day: first_day.ok_or(start)?,
            interval,
            players: Players::parse(text)?,
            humans: Humans(text.accept("humans")?),
            computers: text.accept("computers")?,
            resources: parse_amounts_behind(text, "gives", RESOURCES)?,
            message: parse_text(text, "message")?,
            reserved: Reserved,
        })
    }
}

const BUILDING_BITS: u32 = 48;

impl Say for TownEvent {
    fn say(&self, page: &mut Page) {
        self.event.say(page);
        page.inside(|page| {
            let mut mask = [0; 8];
            mask[..self.buildings.len()].copy_from_slice(&self.buildings);
            let mask = u64::from_le_bytes(mask);
            if mask != 0 {
                let bits = Bits {
                    words: BUILDINGS,
                    mask,
                    all: None,
                };
                page.line(format_args!("builds {bits}"));
            }
            say_amounts(page, "grows", &self.growth, DWELLINGS);
        });
    }

    fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
        let event = TimedEvent::parse(text)?;
        let mask = if text.accept("builds")? {
            Bits::parse(text, BUILDINGS, BUILDING_BITS, None)?
        } else {
            0
        };
        let mut buildings = [0; 6];
        buildings.copy_from_slice(&mask.to_le_bytes()[..6]);
        Ok(Self {
            event,
            buildings,
            growth: parse_amounts_behind(text, "grows", DWELLINGS)?,
            reserved: Reserved,
        })
    }
}

impl Say for Rumour {
    fn say(&self, page: &mut Page) {
        page.line(format_args!("rumour {} {}", self.name, self.message));
    }

    fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
        text.word("rumour")?;
        Ok(Self {
            name: text.quoted()?,
            message: text.quoted()?,
        })
    }
}

fn say_quest(page: &mut Page, quest: Option<&Quest>) {
    let Some(quest) = quest else {
        return;
    };
    match &quest.wants {
        Wants::Level(level) => page.line(format_args!("wants level {level}")),
        Wants::Primary(levels) => {
            page.line(format_args!("wants primary {}", Amounts(levels, PRIMARY)));
        }
        Wants::DefeatHero(identifier) => {
            page.line(format_args!("wants defeated_hero {identifier}"));
        }
        Wants::DefeatMonster(identifier) => {
            page.line(format_args!("wants defeated_monster {identifier}"));
        }
        Wants::Artifacts(Short(artifacts)) if artifacts.is_empty() => {
            page.line("wants artifacts {}");
        }
        Wants::Artifacts(artifacts) => page.list("wants artifacts", &artifacts.0),
        Wants::Creatures(Short(creatures)) if creatures.is_empty() => {
            page.line("wants creatures {}");
        }
        Wants::Creatures(creatures) => page.list("wants creatures", &creatures.0),
        Wants::Resources(resources) => {
            let amounts = Amounts(resources, RESOURCES);
            page.line(format_args!("wants resources {amounts}"));
        }
        Wants::BeHero(hero) => page.line(format_args!("wants hero {hero}")),
        Wants::BePlayer(player) => page.line(format_args!("wants player {player}")),
    }
    if quest.last_day != NO_LAST_DAY {
        page.line(format_args!("last_day {}", quest.last_day));
    }
    say_text(page, "proposal", &quest.proposal);
    say_text(page, "progress", &quest.progress);
    say_text(page, "completed", &quest.completed);
}

/// A list, or `{}` for an empty one.
fn parse_demand<T>(
    text: &mut Text<'_>,
    read: impl FnMut(&mut Text<'_>) -> Result<T, Mistake>,
) -> Result<Short<T>, Mistake> {
    if text.accept_sign('{')? {
        return if text.accept_sign('}')? {
            Ok(Short(Vec::new()))
        } else {
            Err(text.expected("}"))
        };
    }
    text.list(read).map(Short)
}

fn parse_quest(text: &mut Text<'_>) -> Result<Option<Quest>, Mistake> {
    if !text.accept("wants")? {
        return Ok(None);
    }
    let wants = if text.accept("level")? {
        Wants::Level(text.number()?)
    } else if text.accept("primary")? {
        Wants::Primary(parse_amounts(text, PRIMARY)?)
    } else if text.accept("defeated_hero")? {
        Wants::DefeatHero(text.number()?)
    } else if text.accept("defeated_monster")? {
        Wants::DefeatMonster(text.number()?)
    } else if text.accept("artifacts")? {
        Wants::Artifacts(parse_demand(text, Artifact::parse)?)
    } else if text.accept("creatures")? {
        Wants::Creatures(parse_demand(text, Troop::parse)?)
    } else if text.accept("resources")? {
        Wants::Resources(parse_amounts(text, RESOURCES)?)
    } else if text.accept("hero")? {
        Wants::BeHero(Hero::parse(text)?)
    } else if text.accept("player")? {
        Wants::BePlayer(Player::parse(text)?)
    } else {
        return Err(text.expected("what the quest wants"));
    };
    Ok(Some(Quest {
        wants,
        last_day: if text.accept("last_day")? {
            text.number()?
        } else {
            NO_LAST_DAY
        },
        proposal: parse_text(text, "proposal")?,
        progress: parse_text(text, "progress")?,
        completed: parse_text(text, "completed")?,
    }))
}

impl Say for QuestGuard {
    fn say(&self, page: &mut Page) {
        page.line("quest_guard");
        page.inside(|page| say_quest(page, self.quest.as_ref()));
    }

    fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
        text.word("quest_guard")?;
        parse_quest(text).map(|quest| Self { quest })
    }
}

impl Say for Seer {
    fn say(&self, page: &mut Page) {
        page.line("seer");
        page.inside(|page| {
            say_quest(page, self.quest.0.as_ref());
            self.reward.say(page);
        });
    }

    fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
        text.word("seer")?;
        Ok(Self {
            quest: SeerQuest(parse_quest(text)?),
            reward: Reward::parse(text)?,
            reserved: Reserved,
        })
    }
}

impl Say for Reward {
    fn say(&self, page: &mut Page) {
        match self {
            Self::Nothing => {}
            Self::Experience(points) => page.line(format_args!("reward experience {points}")),
            Self::Mana(points) => page.line(format_args!("reward mana {points}")),
            Self::Morale(points) => page.line(format_args!("reward morale {points}")),
            Self::Luck(points) => page.line(format_args!("reward luck {points}")),
            Self::Resource(kind, amount) => {
                let kind = Name(RESOURCES, (*kind).into());
                page.line(format_args!("reward resource {amount} {kind}"));
            }
            Self::Primary(skill, levels) => {
                let skill = Name(PRIMARY, (*skill).into());
                page.line(format_args!("reward primary {levels} {skill}"));
            }
            Self::Skill(skill) => page.line(format_args!("reward skill {skill}")),
            Self::Artifact(artifact) => page.line(format_args!("reward artifact {artifact}")),
            Self::Spell(spell) => page.line(format_args!("reward spell {spell}")),
            Self::Creatures(troop) => page.line(format_args!("reward creatures {troop}")),
        }
    }

    fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
        if !text.accept("reward")? {
            return Ok(Self::Nothing);
        }
        let start = text.expected("a kind of reward");
        Ok(match text.any_word()?.ok_or(start)? {
            "experience" => Self::Experience(text.number()?),
            "mana" => Self::Mana(text.number()?),
            "morale" => Self::Morale(text.number()?),
            "luck" => Self::Luck(text.number()?),
            "resource" => {
                let amount = text.number()?;
                Self::Resource(text.named(RESOURCES, None)?, amount)
            }
            "primary" => {
                let levels = text.number()?;
                Self::Primary(text.named(PRIMARY, None)?, levels)
            }
            "skill" => Self::Skill(Skill::parse(text)?),
            "artifact" => Self::Artifact(Artifact::parse(text)?),
            "spell" => Self::Spell(Spell::parse(text)?),
            "creatures" => Self::Creatures(Troop::parse(text)?),
            _ => return Err(start),
        })
    }
}

const STANDARD_WORD: &str = "standard";

impl Say for Victory {
    fn say(&self, page: &mut Page) {
        let Self::Special {
            goal,
            normal,
            computers,
        } = self
        else {
            return page.line(format_args!("victory {STANDARD_WORD}"));
        };
        let goal = match goal {
            Goal::Artifact(artifact) => format!("artifact {artifact}"),
            Goal::Creatures(creature, count) => format!("creatures {count} {creature}"),
            Goal::Resource(kind, amount) => {
                format!("resource {amount} {}", Name(RESOURCES, (*kind).into()))
            }
            Goal::Upgrade(town, hall, castle) => {
                let hall = Name(HALLS, (*hall).into());
                format!("upgrade {hall} {} {town}", Name(CASTLES, (*castle).into()))
            }
            Goal::Grail(town) => format!("grail {town}"),
            Goal::DefeatHero(hero) => format!("defeat_hero {hero}"),
            Goal::Capture(town) => format!("capture_town {town}"),
            Goal::DefeatMonster(monster) => format!("defeat_monster {monster}"),
            Goal::Dwellings => "all_dwellings".into(),
            Goal::Mines => "all_mines".into(),
            Goal::Transport(artifact, town) => {
                let artifact = Artifact(Some((*artifact).into()));
                format!("transport {artifact} {town}")
            }
            Goal::AllMonsters => "all_monsters".into(),
            Goal::Survive(days) => format!("survive {days}"),
        };
        let normal = flag(*normal, " or_standard");
        let computers = flag(*computers, " computers");
        page.line(format_args!("victory {goal}{normal}{computers}"));
    }

    fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
        text.word("victory")?;
        let start = text.expected("a victory condition");
        let goal = match text.any_word()?.ok_or(start)? {
            STANDARD_WORD => return Ok(Self::Standard),
            "artifact" => Goal::Artifact(Artifact::parse(text)?),
            "creatures" => {
                let count = text.number()?;
                Goal::Creatures(Creature::parse(text)?, count)
            }
            "resource" => {
                let amount = text.number()?;
                Goal::Resource(text.named(RESOURCES, None)?, amount)
            }
            "upgrade" => {
                let hall = text.named(HALLS, None)?;
                let castle = text.named(CASTLES, None)?;
                Goal::Upgrade(Spot::parse(text)?, hall, castle)
            }
            "grail" => Goal::Grail(Spot::parse(text)?),
            "defeat_hero" => Goal::DefeatHero(Spot::parse(text)?),
            "capture_town" => Goal::Capture(Spot::parse(text)?),
            "defeat_monster" => Goal::DefeatMonster(Spot::parse(text)?),
            "all_dwellings" => Goal::Dwellings,
            "all_mines" => Goal::Mines,
            "transport" => {
                let artifact = text.named(ARTIFACTS, None)?;
                Goal::Transport(artifact, Spot::parse(text)?)
            }
            "all_monsters" => Goal::AllMonsters,
            "survive" => Goal::Survive(text.number()?),
            _ => return Err(start),
        };
        Ok(Self::Special {
            goal,
            normal: text.accept("or_standard")?,
            computers: text.accept("computers")?,
        })
    }
}

impl Say for Loss {
    fn say(&self, page: &mut Page) {
        match self {
            Self::Standard => page.line(format_args!("loss {STANDARD_WORD}")),
            Self::Town(place) => page.line(format_args!("loss town {place}")),
            Self::Hero(place) => page.line(format_args!("loss hero {place}")),
            Self::LastDay(day) => page.line(format_args!("loss last_day {day}")),
        }
    }

    fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
        text.word("loss")?;
        let start = text.expected("a loss condition");
        Ok(match text.any_word()?.ok_or(start)? {
            STANDARD_WORD => Self::Standard,
            "town" => Self::Town(Spot::parse(text)?),
            "hero" => Self::Hero(Spot::parse(text)?),
            "last_day" => Self::LastDay(text.number()?),
            _ => return Err(start),
        })
    }
}
