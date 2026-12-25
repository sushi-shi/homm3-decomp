//! What a campaign says of one of its maps: when it can be played, the texts
//! around it, and what heroes bring along.

use homm3_map::Version;

use crate::names::{
    parse_amounts, parse_text, say_text, Amounts, Artifact, Bits, Creature, Name, Player, Skill,
    Spell,
};
use crate::records::Say;
use crate::text::{Mistake, Page, Text};
use crate::wire::{wire, Input, Letters, Misfit, Output, Short, Unreadable, Wire};
use crate::words::{
    ARTIFACTS, BUILDINGS, CREATURES, DIFFICULTIES, HEROES, HERO_CHOICES, KEEPS, NONE, PRIMARY,
    RESOURCES, RESOURCE_CHOICES,
};

wire! {
    /// A film with music and a text.
    pub struct Cutscene {
        /// Number of the film.
        pub video: u8,
        /// Number of the music.
        pub music: u8,
        /// The text that is read out.
        pub text: Letters,
    }

    /// A player and a hero to start with.
    pub struct HeroChoice {
        /// The player.
        pub player: Player,
        /// The hero, or all bits set for a generated one.
        pub hero: u16,
    }

    /// A player and the map whose heroes come along.
    pub struct Crossover {
        /// The player.
        pub player: Player,
        /// Number of the map in the campaign, from 0.
        pub map: u8,
    }

    /// The bonuses, one of which the player takes.
    pub struct Bonuses {
        /// The player.
        pub player: Player,
        /// The choices.
        pub choices: Short<Bonus>,
    }
}

/// The maps that have to be won before, as bits of one byte, or of two in a
/// campaign with more than eight maps.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Before {
    /// A campaign with up to eight maps.
    Eight(u8),
    /// A campaign with more.
    Sixteen(u16),
}

/// What a campaign says of one of its maps, from behind the name of the map
/// and its size.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Scenario {
    /// The maps that have to be won before.
    pub before: Before,
    /// The colour of its region.
    pub colour: Player,
    /// Its difficulty.
    pub difficulty: u8,
    /// The text of its region.
    pub region: Letters,
    /// Shown before it.
    pub prologue: Option<Cutscene>,
    /// Shown after it.
    pub epilogue: Option<Cutscene>,
    /// What its heroes keep for later maps.
    pub keeps: u8,
    /// The creatures they can keep.
    pub creatures: [u8; 19],
    /// The artifacts they can keep.
    pub artifacts: ArtifactMask,
    /// What the player can choose at its start.
    pub start: Start,
}

/// Bits for 144 artifacts, or for 136 before The Shadow of Death.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ArtifactMask(pub [u8; 18]);

/// What the player chooses before a map.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Start {
    /// Nothing.
    Nothing,
    /// A bonus.
    Bonus(Bonuses),
    /// The heroes of an earlier map.
    Crossover(Short<Crossover>),
    /// A hero.
    Hero(Short<HeroChoice>),
}

/// A bonus at the start of a map. The first number is its hero.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Bonus {
    /// A spell.
    Spell(u16, Spell),
    /// Creatures.
    Creatures(u16, u16, u16),
    /// A building in the first town.
    Building(u8),
    /// An artifact.
    Artifact(u16, u16),
    /// A spell scroll.
    Scroll(u16, Spell),
    /// Levels of the primary skills.
    Primary(u16, [i8; 4]),
    /// A secondary skill.
    Skill(u16, Skill),
    /// A resource, or a group of them, and the amount.
    Resource(i8, i32),
}

impl Before {
    fn read(input: &mut Input<'_>, maps: usize) -> Result<Self, Unreadable> {
        if maps > 8 {
            Wire::read(input).map(Self::Sixteen)
        } else {
            Wire::read(input).map(Self::Eight)
        }
    }

    const fn mask(self) -> u16 {
        match self {
            Self::Eight(mask) => mask as u16,
            Self::Sixteen(mask) => mask,
        }
    }
}

impl Wire for ArtifactMask {
    fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
        let mut mask = [0; 18];
        let bytes = input.take(Self::size(input.version))?;
        mask[..bytes.len()].copy_from_slice(bytes);
        Ok(Self(mask))
    }

    fn write(&self, output: &mut Output) -> Result<(), Misfit> {
        let (bytes, more) = self.0.split_at(Self::size(output.version));
        if more.iter().any(|&byte| byte != 0) {
            return Err(Misfit("the campaign has no bits for these artifacts"));
        }
        output.bytes.extend_from_slice(bytes);
        Ok(())
    }
}

impl ArtifactMask {
    const fn size(version: Version) -> usize {
        if matches!(version, Version::ShadowOfDeath) {
            18
        } else {
            17
        }
    }
}

impl Scenario {
    pub(crate) fn read(input: &mut Input<'_>, maps: usize) -> Result<Self, Unreadable> {
        Ok(Self {
            before: Before::read(input, maps)?,
            colour: Wire::read(input)?,
            difficulty: Wire::read(input)?,
            region: Wire::read(input)?,
            prologue: Wire::read(input)?,
            epilogue: Wire::read(input)?,
            keeps: Wire::read(input)?,
            creatures: Wire::read(input)?,
            artifacts: Wire::read(input)?,
            start: Wire::read(input)?,
        })
    }

    pub(crate) fn write(&self, output: &mut Output) -> Result<(), Misfit> {
        match self.before {
            Before::Eight(mask) => mask.write(output),
            Before::Sixteen(mask) => mask.write(output),
        }?;
        self.colour.write(output)?;
        self.difficulty.write(output)?;
        self.region.write(output)?;
        self.prologue.write(output)?;
        self.epilogue.write(output)?;
        self.keeps.write(output)?;
        self.creatures.write(output)?;
        self.artifacts.write(output)?;
        self.start.write(output)
    }
}

impl Wire for Start {
    fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
        let unknown = input.error("an unknown choice at the start");
        Ok(match u8::read(input)? {
            0 => Self::Nothing,
            1 => Self::Bonus(Wire::read(input)?),
            2 => Self::Crossover(Wire::read(input)?),
            3 => Self::Hero(Wire::read(input)?),
            _ => return Err(unknown),
        })
    }

    fn write(&self, output: &mut Output) -> Result<(), Misfit> {
        match self {
            Self::Nothing => 0u8.write(output),
            Self::Bonus(bonuses) => output.tagged(1, bonuses),
            Self::Crossover(choices) => output.tagged(2, choices),
            Self::Hero(choices) => output.tagged(3, choices),
        }
    }
}

impl Wire for Bonus {
    fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
        let unknown = input.error("an unknown bonus");
        Ok(match u8::read(input)? {
            0 => Self::Spell(Wire::read(input)?, Wire::read(input)?),
            1 => {
                let [hero, creature, count] = Wire::read(input)?;
                Self::Creatures(hero, creature, count)
            }
            2 => Self::Building(Wire::read(input)?),
            3 => Self::Artifact(Wire::read(input)?, Wire::read(input)?),
            4 => Self::Scroll(Wire::read(input)?, Wire::read(input)?),
            5 => Self::Primary(Wire::read(input)?, Wire::read(input)?),
            6 => Self::Skill(Wire::read(input)?, Wire::read(input)?),
            7 => Self::Resource(Wire::read(input)?, Wire::read(input)?),
            _ => return Err(unknown),
        })
    }

    fn write(&self, output: &mut Output) -> Result<(), Misfit> {
        match self {
            Self::Spell(hero, spell) => {
                output.tagged(0, hero)?;
                spell.write(output)
            }
            Self::Creatures(hero, creature, count) => output.tagged(1, &[*hero, *creature, *count]),
            Self::Building(building) => output.tagged(2, building),
            Self::Artifact(hero, artifact) => output.tagged(3, &[*hero, *artifact]),
            Self::Scroll(hero, spell) => {
                output.tagged(4, hero)?;
                spell.write(output)
            }
            Self::Primary(hero, levels) => {
                output.tagged(5, hero)?;
                levels.write(output)
            }
            Self::Skill(hero, skill) => {
                output.tagged(6, hero)?;
                skill.write(output)
            }
            Self::Resource(kind, amount) => {
                output.tagged(7, kind)?;
                amount.write(output)
            }
        }
    }
}

/// The hero of a bonus. The two highest numbers but one are choices.
fn hero_name(hero: u16) -> Name {
    match hero.checked_sub(FIRST_HERO_CHOICE) {
        Some(choice) if usize::from(choice) < HERO_CHOICES.len() => {
            Name(HERO_CHOICES, choice.into())
        }
        _ => Name(HEROES, hero.into()),
    }
}

const FIRST_HERO_CHOICE: u16 = 0xfffd;
const FIRST_RESOURCE_CHOICE: i8 = -3;

fn parse_hero(text: &mut Text<'_>) -> Result<u16, Mistake> {
    if let Some(choice) = text.one_of::<u16>(HERO_CHOICES)? {
        return Ok(FIRST_HERO_CHOICE + choice);
    }
    text.named(HEROES, Some(u16::MAX))
}

fn say_cutscene(page: &mut Page, word: &str, cutscene: Option<&Cutscene>) {
    if let Some(Cutscene { video, music, text }) = cutscene {
        page.line(format_args!("{word} video {video} music {music} {text}"));
    }
}

fn parse_cutscene(text: &mut Text<'_>, word: &str) -> Result<Option<Cutscene>, Mistake> {
    if !text.accept(word)? {
        return Ok(None);
    }
    text.word("video")?;
    let video = text.number()?;
    text.word("music")?;
    Ok(Some(Cutscene {
        video,
        music: text.number()?,
        text: text.quoted()?,
    }))
}

/// The bits of bytes as words, on one line.
fn say_mask(page: &mut Page, word: &str, bytes: &[u8], words: crate::words::Words) {
    let known = (0..words.len()).filter(|bit| bytes[bit / 8] >> (bit % 8) & 1 != 0);
    let mut names: Vec<_> = known
        .map(|bit| words.word(bit).unwrap_or_default().to_owned())
        .collect();
    let bits = bytes.len() * 8;
    let unknown = (words.len()..bits).filter(|bit| bytes[bit / 8] >> (bit % 8) & 1 != 0);
    names.extend(unknown.map(|bit| bit.to_string()));
    page.list(word, &names);
}

fn parse_mask<const N: usize>(
    text: &mut Text<'_>,
    word: &str,
    words: crate::words::Words,
) -> Result<[u8; N], Mistake> {
    let mut bytes = [0; N];
    text.list_behind(word, |text| {
        let start = text.expected(words.what);
        let bit: usize = text.named(words, None)?;
        *bytes.get_mut(bit / 8).ok_or(start)? |= 1 << (bit % 8);
        Ok(())
    })?;
    Ok(bytes)
}

impl Say for Scenario {
    fn say(&self, page: &mut Page) {
        let maps = match self.before {
            Before::Eight(_) => "scenario",
            Before::Sixteen(_) => "scenario_of_many",
        };
        page.line(maps);
        page.inside(|page| {
            let bits = (0..u16::BITS).filter(|bit| self.before.mask() >> bit & 1 != 0);
            page.list("after", &bits.collect::<Vec<_>>());
            page.line(format_args!("colour {}", self.colour));
            let difficulty = Name(DIFFICULTIES, self.difficulty.into());
            page.line(format_args!("difficulty {difficulty}"));
            say_text(page, "region", &self.region);
            say_cutscene(page, "prologue", self.prologue.as_ref());
            say_cutscene(page, "epilogue", self.epilogue.as_ref());
            let keeps = Bits {
                words: KEEPS,
                mask: self.keeps.into(),
                all: None,
            };
            if self.keeps != 0 {
                page.line(format_args!("keeps {keeps}"));
            }
            say_mask(page, "creatures", &self.creatures, CREATURES);
            say_mask(page, "artifacts", &self.artifacts.0, ARTIFACTS);
            self.start.say(page);
        });
    }

    fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
        let many = text.accept("scenario_of_many")?;
        if !many {
            text.word("scenario")?;
        }
        let start = text.expected("the numbers of maps");
        let bits = text.list_behind("after", Text::number::<u32>)?;
        let mask = bits
            .into_iter()
            .try_fold(0u16, |mask, bit| Some(mask | 1u16.checked_shl(bit)?));
        let mask = mask.ok_or(start)?;
        let before = if many {
            Before::Sixteen(mask)
        } else {
            Before::Eight(u8::try_from(mask).map_err(|_| start)?)
        };
        text.word("colour")?;
        let colour = Player::parse(text)?;
        text.word("difficulty")?;
        let difficulty = text.named(DIFFICULTIES, None)?;
        let region = parse_text(text, "region")?;
        let prologue = parse_cutscene(text, "prologue")?;
        let epilogue = parse_cutscene(text, "epilogue")?;
        let start = text.expected("what heroes keep");
        let keeps = if text.accept("keeps")? {
            Bits::parse(text, KEEPS, u8::BITS, None)?
        } else {
            0
        };
        Ok(Self {
            before,
            colour,
            difficulty,
            region,
            prologue,
            epilogue,
            keeps: u8::try_from(keeps).map_err(|_| start)?,
            creatures: parse_mask(text, "creatures", CREATURES)?,
            artifacts: ArtifactMask(parse_mask(text, "artifacts", ARTIFACTS)?),
            start: Start::parse(text)?,
        })
    }
}

impl Say for Start {
    fn say(&self, page: &mut Page) {
        match self {
            Self::Nothing => {}
            Self::Bonus(bonuses) => {
                let word = format!("start {} bonus", bonuses.player);
                page.block(word, &bonuses.choices.0, |page, bonus| bonus.say(page));
            }
            Self::Crossover(choices) => {
                page.block("start heroes_of_map", &choices.0, |page, choice| {
                    page.line(format_args!("{} {}", choice.player, choice.map));
                });
            }
            Self::Hero(choices) => page.block("start hero", &choices.0, |page, choice| {
                let hero = match choice.hero {
                    u16::MAX => NONE.to_owned(),
                    hero => hero_name(hero).to_string(),
                };
                page.line(format_args!("{} {hero}", choice.player));
            }),
        }
    }

    fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
        if !text.accept("start")? {
            return Ok(Self::Nothing);
        }
        if text.accept("heroes_of_map")? {
            let choices = text.block(|text| {
                Ok(Crossover {
                    player: Player::parse(text)?,
                    map: text.number()?,
                })
            })?;
            return Ok(Self::Crossover(Short(choices)));
        }
        if text.accept("hero")? {
            let choices = text.block(|text| {
                Ok(HeroChoice {
                    player: Player::parse(text)?,
                    hero: parse_hero(text)?,
                })
            })?;
            return Ok(Self::Hero(Short(choices)));
        }
        let player = Player::parse(text)?;
        text.word("bonus")?;
        Ok(Self::Bonus(Bonuses {
            player,
            choices: Short(text.block(Bonus::parse)?),
        }))
    }
}

impl Say for Bonus {
    fn say(&self, page: &mut Page) {
        let hero = |hero: &u16| match *hero {
            u16::MAX => NONE.to_owned(),
            hero => hero_name(hero).to_string(),
        };
        match self {
            Self::Spell(who, spell) => {
                page.line(format_args!("spell {spell} for {}", hero(who)));
            }
            Self::Creatures(who, creature, count) => {
                let creature = Creature(Some(*creature).filter(|&creature| creature != u16::MAX));
                page.line(format_args!(
                    "creatures {count} {creature} for {}",
                    hero(who)
                ));
            }
            Self::Building(building) => {
                let building = Name(BUILDINGS, (*building).into());
                page.line(format_args!("building {building}"));
            }
            Self::Artifact(who, artifact) => {
                let artifact = Artifact(Some(*artifact).filter(|&artifact| artifact != u16::MAX));
                page.line(format_args!("artifact {artifact} for {}", hero(who)));
            }
            Self::Scroll(who, spell) => {
                page.line(format_args!("scroll {spell} for {}", hero(who)));
            }
            Self::Primary(who, levels) => {
                let levels = Amounts(levels, PRIMARY);
                page.line(format_args!("primary {levels} for {}", hero(who)));
            }
            Self::Skill(who, skill) => {
                page.line(format_args!("skill {skill} for {}", hero(who)));
            }
            Self::Resource(kind, amount) => {
                let choice = i64::from(*kind) - i64::from(FIRST_RESOURCE_CHOICE);
                let kind = match RESOURCE_CHOICES.word(choice) {
                    Some(word) => word.to_owned(),
                    None => Name(RESOURCES, (*kind).into()).to_string(),
                };
                page.line(format_args!("resource {amount} {kind}"));
            }
        }
    }

    fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
        fn hero(text: &mut Text<'_>) -> Result<u16, Mistake> {
            text.word("for")?;
            parse_hero(text)
        }
        let start = text.expected("a bonus");
        Ok(match text.any_word()?.ok_or(start)? {
            "spell" => {
                let spell = Spell::parse(text)?;
                Self::Spell(hero(text)?, spell)
            }
            "creatures" => {
                let count = text.number()?;
                let creature = Creature::parse(text)?.0.unwrap_or(u16::MAX);
                Self::Creatures(hero(text)?, creature, count)
            }
            "building" => Self::Building(text.named(BUILDINGS, None)?),
            "artifact" => {
                let artifact = Artifact::parse(text)?.0.unwrap_or(u16::MAX);
                Self::Artifact(hero(text)?, artifact)
            }
            "scroll" => {
                let spell = Spell::parse(text)?;
                Self::Scroll(hero(text)?, spell)
            }
            "primary" => {
                let levels = parse_amounts(text, PRIMARY)?;
                Self::Primary(hero(text)?, levels)
            }
            "skill" => {
                let skill = Skill::parse(text)?;
                Self::Skill(hero(text)?, skill)
            }
            "resource" => {
                let amount = text.number()?;
                let kind = match text.one_of::<i8>(RESOURCE_CHOICES)? {
                    Some(choice) => FIRST_RESOURCE_CHOICE + choice,
                    None => text.named(RESOURCES, None)?,
                };
                Self::Resource(kind, amount)
            }
            _ => return Err(start),
        })
    }
}
