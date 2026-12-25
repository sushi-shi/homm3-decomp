//! Reading and writing the text form, word by word.

use std::fmt::{self, Display, Formatter, Write as _};

use crate::wire::Letters;
use crate::words::{Words, NONE};

/// Where a text is no text form, and what should stand there.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Mistake {
    /// Offset in the text.
    pub at: usize,
    /// What should stand there.
    pub expected: &'static str,
}

impl Mistake {
    /// The line of the mistake, from 1.
    #[must_use]
    pub fn line(self, text: &str) -> usize {
        text.as_bytes()[..self.at.min(text.len())]
            .iter()
            .filter(|&&byte| byte == b'\n')
            .count()
            + 1
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Token<'t> {
    Word(&'t str),
    Number(i64),
    /// What stands between quotation marks, still with its `\`.
    Quoted(&'t str),
    Sign(char),
    End,
}

/// A text form that is read up to `at`.
#[derive(Clone, Copy, Debug)]
pub(crate) struct Text<'t> {
    text: &'t str,
    at: usize,
}

impl<'t> Text<'t> {
    pub const fn new(text: &'t str) -> Self {
        Self { text, at: 0 }
    }

    /// The next token and the offset behind it.
    fn token(&mut self) -> Result<(Token<'t>, usize), Mistake> {
        loop {
            let rest = &self.text[self.at..];
            let blank = rest.len() - rest.trim_start().len();
            self.at += blank;
            if !self.text[self.at..].starts_with('#') {
                break;
            }
            let comment = &self.text[self.at..];
            self.at += comment.find('\n').unwrap_or(comment.len());
        }
        let rest = &self.text[self.at..];
        let Some(first) = rest.chars().next() else {
            return Ok((Token::End, self.at));
        };
        let is_word = |letter: char| letter.is_ascii_alphanumeric() || letter == '_';
        if first == '"' {
            let mut escaped = false;
            let end = rest[1..].find(|letter| {
                let ends = letter == '"' && !escaped;
                escaped = letter == '\\' && !escaped;
                ends
            });
            let end = end.ok_or(self.expected("a \" at the end of the text"))? + 1;
            return Ok((Token::Quoted(&rest[1..end]), self.at + end + 1));
        }
        if first == '-' || is_word(first) {
            let end = rest[1..].find(|letter| !is_word(letter));
            let word = &rest[..end.map_or(rest.len(), |end| end + 1)];
            let end = self.at + word.len();
            if first != '-' && !first.is_ascii_digit() {
                return Ok((Token::Word(word), end));
            }
            let number = match word.strip_prefix("0x") {
                Some(digits) => i64::from_str_radix(digits, 16),
                None => word.parse(),
            };
            let number = number.map_err(|_| self.expected("a number"))?;
            return Ok((Token::Number(number), end));
        }
        Ok((Token::Sign(first), self.at + first.len_utf8()))
    }

    /// A mistake at the next token.
    pub const fn expected(&self, expected: &'static str) -> Mistake {
        Mistake {
            at: self.at,
            expected,
        }
    }

    fn accept_token(&mut self, wanted: Token<'_>) -> Result<bool, Mistake> {
        let (token, end) = self.token()?;
        let found = token == wanted;
        if found {
            self.at = end;
        }
        Ok(found)
    }

    /// Goes behind the next word if it is this one.
    pub fn accept(&mut self, word: &str) -> Result<bool, Mistake> {
        self.accept_token(Token::Word(word))
    }

    pub fn accept_sign(&mut self, sign: char) -> Result<bool, Mistake> {
        self.accept_token(Token::Sign(sign))
    }

    pub fn word(&mut self, word: &'static str) -> Result<(), Mistake> {
        if self.accept(word)? {
            Ok(())
        } else {
            Err(self.expected(word))
        }
    }

    pub fn at_end(&mut self) -> Result<bool, Mistake> {
        Ok(self.token()?.0 == Token::End)
    }

    /// Any word, if the next token is one.
    pub fn any_word(&mut self) -> Result<Option<&'t str>, Mistake> {
        let (token, end) = self.token()?;
        let Token::Word(word) = token else {
            return Ok(None);
        };
        self.at = end;
        Ok(Some(word))
    }

    pub fn number<T: TryFrom<i64>>(&mut self) -> Result<T, Mistake> {
        let (token, end) = self.token()?;
        let Token::Number(number) = token else {
            return Err(self.expected("a number"));
        };
        let number = T::try_from(number).map_err(|_| self.expected("a number that fits"))?;
        self.at = end;
        Ok(number)
    }

    /// The number behind a word, or 0 if the word is not there.
    pub fn number_behind<T: TryFrom<i64> + Default>(&mut self, word: &str) -> Result<T, Mistake> {
        if self.accept(word)? {
            self.number()
        } else {
            Ok(T::default())
        }
    }

    pub fn quoted(&mut self) -> Result<Letters, Mistake> {
        let (token, end) = self.token()?;
        let Token::Quoted(inside) = token else {
            return Err(self.expected("a text between quotation marks"));
        };
        let mut letters = Vec::with_capacity(inside.len());
        let mut rest = inside;
        while let Some(&first) = rest.as_bytes().first() {
            let at = self.at + 1 + inside.len() - rest.len();
            let (byte, length) = match *rest.as_bytes() {
                [b'\\', b'n', ..] => (b'\n', 2),
                [b'\\', b'r', ..] => (b'\r', 2),
                [b'\\', byte @ (b'"' | b'\\'), ..] => (byte, 2),
                [b'\\', b'x', ..] => {
                    let digits = rest.get(2..4);
                    let byte = digits.and_then(|digits| u8::from_str_radix(digits, 16).ok());
                    let expected = "two digits of a byte";
                    (byte.ok_or(Mistake { at, expected })?, 4)
                }
                [b' '..=b'~', ..] if first != b'\\' => (first, 1),
                _ => {
                    let expected = "a plain character, or \\x and its byte";
                    return Err(Mistake { at, expected });
                }
            };
            letters.push(byte);
            rest = &rest[length..];
        }
        self.at = end;
        Ok(Letters(letters))
    }

    /// The text behind a word, if the word is there.
    pub fn quoted_behind(&mut self, word: &str) -> Result<Option<Letters>, Mistake> {
        self.accept(word)?.then(|| self.quoted()).transpose()
    }

    /// The number of a word of the list, if the next word is in it.
    pub fn one_of<T: TryFrom<i64>>(&mut self, words: Words) -> Result<Option<T>, Mistake> {
        let (Token::Word(word), end) = self.token()? else {
            return Ok(None);
        };
        let number = words
            .number(word)
            .and_then(|number| T::try_from(number).ok());
        if number.is_some() {
            self.at = end;
        }
        Ok(number)
    }

    /// A word of the list, the number of something without a word, or `none`
    /// for `none`.
    pub fn named<T: TryFrom<i64>>(&mut self, words: Words, none: Option<T>) -> Result<T, Mistake> {
        if let Some(number) = self.one_of(words)? {
            return Ok(number);
        }
        if let Some(none) = none {
            if self.accept(NONE)? {
                return Ok(none);
            }
        }
        if let (Token::Number(_), _) = self.token()? {
            return self.number();
        }
        Err(self.expected(words.what))
    }

    /// Things with a `,` between them.
    pub fn list<T>(
        &mut self,
        mut read: impl FnMut(&mut Self) -> Result<T, Mistake>,
    ) -> Result<Vec<T>, Mistake> {
        let mut items = vec![read(self)?];
        while self.accept_sign(',')? {
            items.push(read(self)?);
        }
        Ok(items)
    }

    /// The list behind a word, or an empty one if the word is not there.
    pub fn list_behind<T>(
        &mut self,
        word: &str,
        read: impl FnMut(&mut Self) -> Result<T, Mistake>,
    ) -> Result<Vec<T>, Mistake> {
        if self.accept(word)? {
            self.list(read)
        } else {
            Ok(Vec::new())
        }
    }

    /// Things between `{` and `}`.
    pub fn block<T>(
        &mut self,
        mut read: impl FnMut(&mut Self) -> Result<T, Mistake>,
    ) -> Result<Vec<T>, Mistake> {
        if !self.accept_sign('{')? {
            return Err(self.expected("{"));
        }
        let mut items = Vec::new();
        while !self.accept_sign('}')? {
            items.push(read(self)?);
        }
        Ok(items)
    }
}

/// Lines of the text form, each with the blanks of its depth.
#[derive(Debug, Default)]
pub(crate) struct Page {
    pub text: String,
    depth: usize,
}

impl Page {
    pub fn line(&mut self, line: impl Display) {
        const INDENT: usize = 4;
        // Writing to a string does not fail.
        let _ = writeln!(self.text, "{:1$}{line}", "", self.depth * INDENT);
    }

    /// Lines that belong to the one above.
    pub fn inside(&mut self, write: impl FnOnce(&mut Self)) {
        self.depth += 1;
        write(self);
        self.depth -= 1;
    }

    /// Things between `{` and `}`, behind a word.
    pub fn block<T>(&mut self, word: impl Display, items: &[T], write: impl Fn(&mut Self, &T)) {
        if items.is_empty() {
            return self.line(format_args!("{word} {{}}"));
        }
        self.line(format_args!("{word} {{"));
        self.inside(|page| items.iter().for_each(|item| write(page, item)));
        self.line("}");
    }

    /// A word with a list behind it, if there is something in the list.
    pub fn list<T: Display>(&mut self, word: &str, items: &[T]) {
        if !items.is_empty() {
            self.line(format_args!("{word} {}", Listed(items)));
        }
    }

    /// A word with a number behind it, unless that is 0.
    pub fn number(&mut self, word: &str, number: impl Into<i64>) {
        let number = number.into();
        if number != 0 {
            self.line(format_args!("{word} {number}"));
        }
    }
}

/// Things with `, ` between them.
pub(crate) struct Listed<'a, T>(pub &'a [T]);

impl<T: Display> Display for Listed<'_, T> {
    fn fmt(&self, f: &mut Formatter<'_>) -> fmt::Result {
        for (number, item) in self.0.iter().enumerate() {
            if number != 0 {
                f.write_str(", ")?;
            }
            item.fmt(f)?;
        }
        Ok(())
    }
}

/// The text between quotation marks. Everything but the plain characters of
/// ASCII is written as a number: a map does not say its code page.
impl Display for Letters {
    fn fmt(&self, f: &mut Formatter<'_>) -> fmt::Result {
        f.write_char('"')?;
        for &byte in &self.0 {
            match byte {
                b'"' => f.write_str("\\\""),
                b'\\' => f.write_str("\\\\"),
                b'\n' => f.write_str("\\n"),
                b'\r' => f.write_str("\\r"),
                b' '..=b'~' => f.write_char(byte.into()),
                _ => write!(f, "\\x{byte:02x}"),
            }?;
        }
        f.write_char('"')
    }
}
