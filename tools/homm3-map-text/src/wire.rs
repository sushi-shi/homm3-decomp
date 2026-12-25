//! Records as the bytes of a map.
//!
//! A type that implements [`Wire`] says once how its bytes lie, and [`wire!`]
//! makes both directions of a record from the order of its fields.

use homm3_map::Version;

/// Why bytes are no record that the text form can say.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Unreadable {
    /// Offset in the record.
    pub at: usize,
    /// What is wrong there.
    pub why: &'static str,
}

/// Why a record cannot stand in a map of this version.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Misfit(pub &'static str);

/// The bytes of a record, up to the ones that are read.
pub(crate) struct Input<'a> {
    bytes: &'a [u8],
    at: usize,
    pub version: Version,
}

impl<'a> Input<'a> {
    /// Reads one record, which has to use all bytes.
    pub fn whole<T>(
        bytes: &'a [u8],
        version: Version,
        read: impl FnOnce(&mut Self) -> Result<T, Unreadable>,
    ) -> Result<T, Unreadable> {
        let mut input = Self {
            bytes,
            at: 0,
            version,
        };
        let record = read(&mut input)?;
        if input.at == bytes.len() {
            Ok(record)
        } else {
            Err(input.error("bytes behind the record"))
        }
    }

    pub fn take(&mut self, size: usize) -> Result<&'a [u8], Unreadable> {
        let rest = &self.bytes[self.at..];
        let bytes = rest.get(..size).ok_or(self.error("the record ends"))?;
        self.at += size;
        Ok(bytes)
    }

    pub const fn error(&self, why: &'static str) -> Unreadable {
        Unreadable { at: self.at, why }
    }
}

/// The bytes of a record that is written.
pub(crate) struct Output {
    pub bytes: Vec<u8>,
    pub version: Version,
}

impl Output {
    /// Writes a kind and what belongs to it.
    pub fn tagged(&mut self, kind: u8, record: &impl Wire) -> Result<(), Misfit> {
        kind.write(self)?;
        record.write(self)
    }
}

/// Something that has bytes in a map.
pub(crate) trait Wire: Sized {
    fn read(input: &mut Input<'_>) -> Result<Self, Unreadable>;
    fn write(&self, output: &mut Output) -> Result<(), Misfit>;
}

macro_rules! numbers {
    ($($number:ty)*) => {$(
        impl Wire for $number {
            fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
                let mut bytes = [0; size_of::<Self>()];
                bytes.copy_from_slice(input.take(size_of::<Self>())?);
                Ok(Self::from_le_bytes(bytes))
            }

            fn write(&self, output: &mut Output) -> Result<(), Misfit> {
                output.bytes.extend_from_slice(&self.to_le_bytes());
                Ok(())
            }
        }
    )*};
}

numbers!(u8 i8 u16 i16 u32 i32);

/// A flag of one byte. The game takes any byte but 0 for a set one.
impl Wire for bool {
    fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
        match u8::read(input)? {
            0 => Ok(false),
            1 => Ok(true),
            _ => Err(input.error("a flag is neither 0 nor 1")),
        }
    }

    fn write(&self, output: &mut Output) -> Result<(), Misfit> {
        u8::from(*self).write(output)
    }
}

/// A flag, and what it announces.
impl<T: Wire> Wire for Option<T> {
    fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
        bool::read(input)?.then(|| T::read(input)).transpose()
    }

    fn write(&self, output: &mut Output) -> Result<(), Misfit> {
        self.is_some().write(output)?;
        self.as_ref().map_or(Ok(()), |inner| inner.write(output))
    }
}

impl<T: Wire + Copy + Default, const N: usize> Wire for [T; N] {
    fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
        let mut items = [T::default(); N];
        for item in &mut items {
            *item = T::read(input)?;
        }
        Ok(items)
    }

    fn write(&self, output: &mut Output) -> Result<(), Misfit> {
        self.iter().try_for_each(|item| item.write(output))
    }
}

/// Bytes that the editor fills with 0 and the game skips.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Reserved<const N: usize>;

impl<const N: usize> Wire for Reserved<N> {
    fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
        if input.take(N)?.iter().all(|&byte| byte == 0) {
            Ok(Self)
        } else {
            Err(input.error("reserved bytes are not 0"))
        }
    }

    fn write(&self, output: &mut Output) -> Result<(), Misfit> {
        [0u8; N].write(output)
    }
}

/// A text with its length in front. The game takes one of 65,535 bytes or more
/// for an empty one, except in quests and biographies.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Letters(pub Vec<u8>);

impl Letters {
    const LIMIT: usize = 0xffff;
}

impl Wire for Letters {
    fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
        let length = usize::try_from(u32::read(input)?).unwrap_or(usize::MAX);
        if length < Self::LIMIT {
            Ok(Self(input.take(length)?.to_vec()))
        } else {
            Err(input.error("a text is longer than the game reads"))
        }
    }

    fn write(&self, output: &mut Output) -> Result<(), Misfit> {
        match u32::try_from(self.0.len()) {
            Ok(length) if self.0.len() < Self::LIMIT => length.write(output)?,
            _ => return Err(Misfit("a text has 65,535 bytes or more")),
        }
        output.bytes.extend_from_slice(&self.0);
        Ok(())
    }
}

/// Things with their number in one byte in front.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Short<T>(pub Vec<T>);

impl<T: Wire> Wire for Short<T> {
    fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
        let count = u8::read(input)?;
        (0..count)
            .map(|_| T::read(input))
            .collect::<Result<_, _>>()
            .map(Self)
    }

    fn write(&self, output: &mut Output) -> Result<(), Misfit> {
        let count =
            u8::try_from(self.0.len()).map_err(|_| Misfit("a list has more than 255 parts"))?;
        count.write(output)?;
        self.0.iter().try_for_each(|item| item.write(output))
    }
}

/// Things with their number in four bytes in front.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Long<T>(pub Vec<T>);

impl<T: Wire> Wire for Long<T> {
    fn read(input: &mut Input<'_>) -> Result<Self, Unreadable> {
        let count = i32::read(input)?;
        (0..count)
            .map(|_| T::read(input))
            .collect::<Result<_, _>>()
            .map(Self)
    }

    fn write(&self, output: &mut Output) -> Result<(), Misfit> {
        let count = i32::try_from(self.0.len()).map_err(|_| Misfit("a list has too many parts"))?;
        count.write(output)?;
        self.0.iter().try_for_each(|item| item.write(output))
    }
}

/// Records whose bytes are those of their fields, one behind the other.
macro_rules! wire {
    ($($(#[$doc:meta])* pub struct $name:ident {
        $($(#[$field_doc:meta])* pub $field:ident: $kind:ty,)*
    })*) => {$(
        $(#[$doc])*
        #[derive(Clone, Debug, PartialEq, Eq)]
        pub struct $name {
            $($(#[$field_doc])* pub $field: $kind,)*
        }

        impl $crate::wire::Wire for $name {
            fn read(
                input: &mut $crate::wire::Input<'_>,
            ) -> Result<Self, $crate::wire::Unreadable> {
                Ok(Self { $($field: $crate::wire::Wire::read(input)?,)* })
            }

            fn write(
                &self,
                output: &mut $crate::wire::Output,
            ) -> Result<(), $crate::wire::Misfit> {
                $($crate::wire::Wire::write(&self.$field, output)?;)*
                Ok(())
            }
        }
    )*};
}

pub(crate) use wire;
