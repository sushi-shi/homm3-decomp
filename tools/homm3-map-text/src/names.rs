//! What a record names by a number, and the things that several records share.

use std::fmt::{self, Display, Formatter};

use homm3_map::Version;

use crate::text::{Listed, Mistake, Page, Text};
use crate::wire::{Input, Letters, Misfit, Output, Short, Unreadable, Wire};
use crate::words::{
    Words, ALL, ARTIFACTS, COLOURS, CREATURES, HEROES, MASTERIES, NONE, SKILLS, SPELLS,
};

/// A word, or the number of something without a word.
pub(crate) struct Name(pub Words, pub i64);

impl Display for Name {
    fn fmt(&self, f: &mut Formatter<'_>) -> fmt::Result {
        match self.0.word(self.1) {
            Some(word) => f.write_str(word),
            None => self.1.fmt(f),
        }
    }
}

/// A creature or artifact has one byte in a map of Restoration of Erathia and
/// two in the later ones. All bits set are none.
fn read_item(input: &mut Input<'_>) -> Result<Option<u16>, Unreadable> {
    Ok(if input.version == Version::Restoration {
        Some(u8::read(input)?)
            .filter(|&item| item != u8::MAX)
            .map(u16::from)
    } else {
        Some(u16::read(input)?).filter(|&item| item != u16::MAX)
    })
}

fn write_item(item: Option<u16>, output: &mut Output) -> Result<(), Misfit> {
    if output.version != Version::Restoration {
        return item.unwrap_or(u16::MAX).write(output);
    }
    match item.map(u8::try_from) {
        None => u8::MAX.write(output),
        Some(Ok(item)) if item != u8::MAX => item.write(output),
        Some(_) => Err(Misfit(
            "a map of Restoration of Erathia has one byte for a creature or artifact",
        )),
    }
}

macro_rules! items {
    ($($(#[$doc:meta])* $name:ident, $words:ident;)*) => {$(
        $(#[$doc])*
        #[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
        pub struct $name(pub Option<u16>);

        impl Wire for $name {
            fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
                read_item(input).map(Self)
            }

            fn write(&self, output: &mut Output) -> Result<(), Misfit> {
                write_item(self.0, output)
            }
        }

        impl Display for $name {
            fn fmt(&self, f: &mut Formatter<'_>) -> fmt::Result {
                match self.0 {
                    None => f.write_str(NONE),
                    Some(item) => Name($words, item.into()).fmt(f),
                }
            }
        }

        impl $name {
            pub(crate) fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
                if text.accept(NONE)? {
                    return Ok(Self(None));
                }
                text.named($words, None).map(|item| Self(Some(item)))
            }
        }
    )*};
}

items! {
    /// A creature, or none.
    Creature, CREATURES;
    /// An artifact, or none.
    Artifact, ARTIFACTS;
}

macro_rules! identities {
    ($($(#[$doc:meta])* $name:ident, $words:ident;)*) => {$(
        $(#[$doc])*
        #[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
        pub struct $name(pub u8);

        impl Wire for $name {
            fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
                u8::read(input).map(Self)
            }

            fn write(&self, output: &mut Output) -> Result<(), Misfit> {
                self.0.write(output)
            }
        }

        impl Display for $name {
            fn fmt(&self, f: &mut Formatter<'_>) -> fmt::Result {
                match self.0 {
                    u8::MAX => f.write_str(NONE),
                    number => Name($words, number.into()).fmt(f),
                }
            }
        }

        impl $name {
            pub(crate) fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
                text.named($words, Some(u8::MAX)).map(Self)
            }
        }
    )*};
}

identities! {
    /// A spell, with 255 for none.
    Spell, SPELLS;
    /// A hero, with 255 for none.
    Hero, HEROES;
    /// A player, with 255 for none.
    Player, COLOURS;
}

/// A creature and how many of it.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Troop {
    /// The creature.
    pub creature: Creature,
    /// How many.
    pub count: u16,
}

impl Wire for Troop {
    fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
        Ok(Self {
            creature: Wire::read(input)?,
            count: Wire::read(input)?,
        })
    }

    fn write(&self, output: &mut Output) -> Result<(), Misfit> {
        self.creature.write(output)?;
        self.count.write(output)
    }
}

impl Display for Troop {
    fn fmt(&self, f: &mut Formatter<'_>) -> fmt::Result {
        if *self == Self::default() {
            f.write_str(NONE)
        } else {
            write!(f, "{} {}", self.count, self.creature)
        }
    }
}

impl Troop {
    pub(crate) fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
        if text.accept(NONE)? {
            return Ok(Self::default());
        }
        Ok(Self {
            count: text.number()?,
            creature: Creature::parse(text)?,
        })
    }
}

/// The seven troops of an army.
pub type Army = [Troop; 7];

/// Guards without the empty places behind the last troop.
pub(crate) fn say_army(page: &mut Page, word: &str, army: &Army) {
    let last = army.iter().rposition(|troop| *troop != Troop::default());
    page.line(format_args!(
        "{word} {}",
        Listed(&army[..=last.unwrap_or(0)])
    ));
}

pub(crate) fn parse_army(text: &mut Text<'_>) -> Result<Army, Mistake> {
    let troops = text.list(Troop::parse)?;
    let mut army = Army::default();
    let places = army.get_mut(..troops.len());
    places
        .ok_or(text.expected("no more than seven troops"))?
        .copy_from_slice(&troops);
    Ok(army)
}

/// A secondary skill and its level.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Skill {
    /// The skill.
    pub skill: u8,
    /// 1 basic, 2 advanced, 3 expert.
    pub level: u8,
}

impl Wire for Skill {
    fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
        let [skill, level] = Wire::read(input)?;
        Ok(Self { skill, level })
    }

    fn write(&self, output: &mut Output) -> Result<(), Misfit> {
        [self.skill, self.level].write(output)
    }
}

impl Display for Skill {
    fn fmt(&self, f: &mut Formatter<'_>) -> fmt::Result {
        let level = Name(MASTERIES, self.level.into());
        write!(f, "{level} {}", Name(SKILLS, self.skill.into()))
    }
}

impl Skill {
    pub(crate) fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
        Ok(Self {
            level: text.named(MASTERIES, None)?,
            skill: text.named(SKILLS, None)?,
        })
    }
}

/// The amounts of the seven resources.
pub type Resources = [i32; 7];

/// The levels of the four primary skills.
pub type Primary = [i8; 4];

/// The amounts that are not 0, each with its word.
pub(crate) struct Amounts<'a, T>(pub &'a [T], pub Words);

impl<T: Copy + Into<i64>> Display for Amounts<'_, T> {
    fn fmt(&self, f: &mut Formatter<'_>) -> fmt::Result {
        let named = self.0.iter().zip(0..).filter_map(|(&amount, number)| {
            let amount = amount.into();
            (amount != 0).then(|| format!("{amount} {}", Name(self.1, number)))
        });
        let named: Vec<_> = named.collect();
        if named.is_empty() {
            f.write_str(NONE)
        } else {
            Listed(&named).fmt(f)
        }
    }
}

/// The amounts behind a word, or nothing if all are 0.
pub(crate) fn say_amounts<T>(page: &mut Page, word: &str, amounts: &[T], words: Words)
where
    T: Copy + Into<i64>,
{
    if amounts.iter().any(|&amount| amount.into() != 0) {
        page.line(format_args!("{word} {}", Amounts(amounts, words)));
    }
}

pub(crate) fn parse_amounts<T, const N: usize>(
    text: &mut Text<'_>,
    words: Words,
) -> Result<[T; N], Mistake>
where
    T: TryFrom<i64> + Copy + Default,
{
    let mut amounts = [T::default(); N];
    if text.accept(NONE)? {
        return Ok(amounts);
    }
    text.list(|text| {
        let amount = text.number()?;
        let place = text.one_of::<usize>(words)?;
        let place = place.and_then(|place| amounts.get_mut(place));
        *place.ok_or(text.expected(words.what))? = amount;
        Ok(())
    })?;
    Ok(amounts)
}

/// The amounts behind a word, or all 0 if the word is not there.
pub(crate) fn parse_amounts_behind<T, const N: usize>(
    text: &mut Text<'_>,
    word: &str,
    words: Words,
) -> Result<[T; N], Mistake>
where
    T: TryFrom<i64> + Copy + Default,
{
    if text.accept(word)? {
        parse_amounts(text, words)
    } else {
        Ok([T::default(); N])
    }
}

/// The set bits of a mask as words, `none` for no bit or `all` for `all` bits.
pub(crate) struct Bits {
    pub words: Words,
    pub mask: u64,
    /// The mask that `all` stands for, if the word can stand there.
    pub all: Option<u64>,
}

impl Display for Bits {
    fn fmt(&self, f: &mut Formatter<'_>) -> fmt::Result {
        if self.mask == 0 {
            return f.write_str(NONE);
        }
        if self.all == Some(self.mask) {
            return f.write_str(ALL);
        }
        let set = (0..i64::from(u64::BITS)).filter(|bit| self.mask >> bit & 1 != 0);
        let names: Vec<_> = set.map(|bit| Name(self.words, bit)).collect();
        Listed(&names).fmt(f)
    }
}

impl Bits {
    /// Reads a mask of `width` bits.
    pub fn parse(
        text: &mut Text<'_>,
        words: Words,
        width: u32,
        all: Option<u64>,
    ) -> Result<u64, Mistake> {
        if text.accept(NONE)? {
            return Ok(0);
        }
        if let Some(all) = all {
            if text.accept(ALL)? {
                return Ok(all);
            }
        }
        let bits = text.list(|text| {
            let start = text.expected("a bit of the mask");
            let bit: u32 = text.named(words, None)?;
            if bit < width {
                Ok(1 << bit)
            } else {
                Err(start)
            }
        })?;
        Ok(bits.into_iter().fold(0, |mask, bit: u64| mask | bit))
    }
}

/// Players as the bits of a byte, from red.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Players(pub u8);

impl Wire for Players {
    fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
        u8::read(input).map(Self)
    }

    fn write(&self, output: &mut Output) -> Result<(), Misfit> {
        self.0.write(output)
    }
}

impl Display for Players {
    fn fmt(&self, f: &mut Formatter<'_>) -> fmt::Result {
        let bits = Bits {
            words: COLOURS,
            mask: self.0.into(),
            all: Some(u8::MAX.into()),
        };
        bits.fmt(f)
    }
}

impl Players {
    pub(crate) fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
        let start = text.expected("players");
        let mask = Bits::parse(text, COLOURS, u8::BITS, Some(u8::MAX.into()))?;
        u8::try_from(mask).map(Self).map_err(|_| start)
    }
}

/// A place on the map: from the left, from the top, and 1 for underground.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Spot(pub [u8; 3]);

impl Spot {
    /// What the map has for any place.
    pub const ANY: Self = Self([u8::MAX; 3]);
}

impl Wire for Spot {
    fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
        Wire::read(input).map(Self)
    }

    fn write(&self, output: &mut Output) -> Result<(), Misfit> {
        self.0.write(output)
    }
}

impl Display for Spot {
    fn fmt(&self, f: &mut Formatter<'_>) -> fmt::Result {
        if *self == Self::ANY {
            return f.write_str("anywhere");
        }
        let [x, y, z] = self.0;
        write!(f, "at {x}, {y}, {z}")
    }
}

impl Spot {
    pub(crate) fn parse(text: &mut Text<'_>) -> Result<Self, Mistake> {
        if text.accept("anywhere")? {
            return Ok(Self::ANY);
        }
        text.word("at")?;
        let start = text.expected("three numbers of a place");
        let place = text.list(Text::number)?;
        place.try_into().map(Self).map_err(|_| start)
    }
}

/// Texts of a list or a quest, left out if they are empty.
pub(crate) fn say_text(page: &mut Page, word: &str, letters: &Letters) {
    if !letters.0.is_empty() {
        page.line(format_args!("{word} {letters}"));
    }
}

pub(crate) fn parse_text(text: &mut Text<'_>, word: &str) -> Result<Letters, Mistake> {
    text.quoted_behind(word).map(Option::unwrap_or_default)
}

/// A list behind a word, without the word if the list is empty.
pub(crate) fn parse_short<T>(
    text: &mut Text<'_>,
    word: &str,
    read: impl FnMut(&mut Text<'_>) -> Result<T, Mistake>,
) -> Result<Short<T>, Mistake> {
    text.list_behind(word, read).map(Short)
}
