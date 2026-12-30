//! The text files of the HD data folder, read by the game's own grammar
//! (`src/Game/hdini.cpp`) and kept to the last byte. Only the values that
//! the player changes are written anew, so comments, spacing, the order
//! and the keys the launcher does not know stay as they were.
//!
//! ```text
//! <Graphics.Resolution> = 1x1   {any comment}
//! +-- key -----------+   | |
//!                    | free text up to the next key, quote or digit
//!                        | + a second value of the same key
//!                        + a value
//! ```

/// A value is a whole number or a quoted text. The text stays in bytes: the
/// game writes it in the code page of the player's Windows.
#[derive(Clone, Debug, Eq, PartialEq)]
pub enum Value {
    Number(i32),
    Text(Vec<u8>),
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
enum Base {
    Decimal,
    Hexadecimal,
}

#[derive(Clone, Debug, Eq, PartialEq)]
enum Part {
    /// The name between `<` and `>`.
    Key(Vec<u8>),
    /// The value, and the characters that spell it in the file.
    Value(Value, Vec<u8>),
    /// Comments, equals signs, commas, spaces and line breaks.
    Free(Vec<u8>),
}

#[derive(Clone, Debug, Default, Eq, PartialEq)]
pub struct Document {
    parts: Vec<Part>,
}

/// Free text runs up to the next quote, digit, `<` or `-` before a digit.
/// Inside a `{ }` comment, or after `//` up to the end of the line, those
/// characters are text too. The flag tells of a comment that the end of the
/// file leaves open.
fn free_text(bytes: &[u8]) -> (usize, bool) {
    let mut brace = false;
    let mut line = false;
    let mut i = 0;
    while i < bytes.len() {
        let comment = brace || line;
        match bytes[i] {
            b'\n' => line = false,
            b'"' | b'<' | b'0'..=b'9' if !comment => break,
            b'-' if !comment && bytes.get(i + 1).is_some_and(u8::is_ascii_digit) => break,
            b'/' if bytes.get(i + 1) == Some(&b'/') => {
                line = true;
                i += 1;
            }
            b'{' => brace = true,
            b'}' => brace = false,
            _ => {}
        }
        i += 1;
    }
    (i.min(bytes.len()), brace && i >= bytes.len())
}

/// `0x` and upper-case digits, or decimal digits with an optional sign.
/// Too large a number wraps round, as it does in the game.
fn number(bytes: &[u8]) -> (i32, usize) {
    if let Some(digits) = bytes.strip_prefix(b"0x") {
        let digits: Vec<_> = digits
            .iter()
            .map_while(|c| match c {
                b'0'..=b'9' => Some(u32::from(c - b'0')),
                b'A'..=b'F' => Some(u32::from(c - b'A') + 10),
                _ => None,
            })
            .collect();
        if digits.is_empty() {
            // The number 0, and free text that starts with the x.
            return (0, 1);
        }
        let value = digits
            .iter()
            .fold(0u32, |n, d| n.wrapping_mul(16).wrapping_add(*d));
        return (value as i32, digits.len() + 2);
    }
    let sign = usize::from(bytes[0] == b'-');
    let digits = bytes[sign..].iter().take_while(|c| c.is_ascii_digit());
    let (value, length) = digits.fold((0u32, sign), |(n, length), c| {
        let n = n.wrapping_mul(10).wrapping_add(u32::from(c - b'0'));
        (n, length + 1)
    });
    let value = if sign == 1 {
        value.wrapping_neg()
    } else {
        value
    };
    (value as i32, length)
}

/// The place of the character that closes a key or a quoted text.
fn up_to(bytes: &[u8], close: u8) -> usize {
    let end = bytes.iter().position(|&c| c == close);
    end.unwrap_or(bytes.len())
}

fn spell(value: &Value, base: Base) -> Vec<u8> {
    match value {
        Value::Number(n) if base == Base::Hexadecimal => format!("0x{n:X}").into_bytes(),
        Value::Number(n) => n.to_string().into_bytes(),
        Value::Text(text) => {
            // A quote would end the text, and there is no way to write one.
            let text = text.iter().filter(|&&c| c != b'"' && c != 0);
            let mut raw = vec![b'"'];
            raw.extend(text);
            raw.push(b'"');
            raw
        }
    }
}

impl Document {
    /// Every text can be read. As in the game it ends at the first zero
    /// byte, and what the end of the file leaves open is closed.
    pub fn parse(bytes: &[u8]) -> Self {
        let text = &bytes[..up_to(bytes, 0)];
        let mut parts = Vec::new();
        let mut p = 0;
        while p < text.len() {
            let rest = &text[p..];
            match rest {
                [b'<', name @ ..] => {
                    let end = up_to(name, b'>');
                    parts.push(Part::Key(name[..end].to_vec()));
                    p += end + 2;
                }
                [b'"', words @ ..] => {
                    let end = up_to(words, b'"');
                    let value = Value::Text(words[..end].to_vec());
                    let raw = spell(&value, Base::Decimal);
                    parts.push(Part::Value(value, raw));
                    p += end + 2;
                }
                [b'0'..=b'9', ..] | [b'-', b'0'..=b'9', ..] => {
                    // The sign of a hexadecimal number is read and dropped.
                    let sign = usize::from(rest.starts_with(b"-0x"));
                    let (value, length) = number(&rest[sign..]);
                    let raw = rest[..sign + length].to_vec();
                    parts.push(Part::Value(Value::Number(value), raw));
                    p += sign + length;
                }
                _ => {
                    let (length, open) = free_text(rest);
                    let mut free = rest[..length].to_vec();
                    if open {
                        free.push(b'}');
                    }
                    parts.push(Part::Free(free));
                    p += length;
                }
            }
        }
        Self { parts }
    }

    pub fn text(&self) -> Vec<u8> {
        let mut text = Vec::new();
        for part in &self.parts {
            match part {
                Part::Key(name) => {
                    text.push(b'<');
                    text.extend(name);
                    text.push(b'>');
                }
                Part::Value(_, raw) | Part::Free(raw) => text.extend(raw),
            }
        }
        text
    }

    /// The part that starts a key. A key met again drops the values it had
    /// before, so the last one counts. Capitals do not matter.
    fn find(&self, key: &str) -> Option<usize> {
        self.parts.iter().rposition(
            |part| matches!(part, Part::Key(name) if name.eq_ignore_ascii_case(key.as_bytes())),
        )
    }

    /// The places of the values between a key and the next one.
    fn places(&self, key: usize) -> Vec<usize> {
        let rest = self.parts.iter().enumerate().skip(key + 1);
        rest.take_while(|(_, part)| !matches!(part, Part::Key(_)))
            .filter(|(_, part)| matches!(part, Part::Value(..)))
            .map(|(place, _)| place)
            .collect()
    }

    pub fn has(&self, key: &str) -> bool {
        self.find(key).is_some()
    }

    pub fn values(&self, key: &str) -> Vec<&Value> {
        let places = self.find(key).map(|key| self.places(key));
        let places = places.unwrap_or_default().into_iter();
        places
            .filter_map(|place| match &self.parts[place] {
                Part::Value(value, _) => Some(value),
                _ => None,
            })
            .collect()
    }

    pub fn number(&self, key: &str, index: usize) -> Option<i32> {
        match self.values(key).get(index) {
            Some(Value::Number(n)) => Some(*n),
            _ => None,
        }
    }

    pub fn string(&self, key: &str) -> Option<&[u8]> {
        match self.values(key).first() {
            Some(Value::Text(text)) => Some(text),
            _ => None,
        }
    }

    /// Replace a value, or add one behind the last when the key has fewer.
    /// A new key goes to the end of the file, on a line of its own.
    pub fn set(&mut self, key: &str, index: usize, value: Value) {
        let start = self.find(key).unwrap_or_else(|| self.add_key(key));
        let places = self.places(start);
        if let Some(&place) = places.get(index) {
            let base = match &self.parts[place] {
                Part::Value(Value::Number(_), raw) if raw.starts_with(b"0x") => Base::Hexadecimal,
                _ => Base::Decimal,
            };
            let raw = spell(&value, base);
            self.parts[place] = Part::Value(value, raw);
            return;
        }
        let raw = spell(&value, Base::Decimal);
        let value = Part::Value(value, raw);
        match places.last() {
            Some(&last) => {
                let separator = Part::Free(b", ".to_vec());
                self.parts.splice(last + 1..last + 1, [separator, value]);
            }
            None => self.first_value(start, value),
        }
    }

    /// Give a key exactly these values, for instance the list of packs.
    pub fn set_all(&mut self, key: &str, values: Vec<Value>) {
        if let Some(start) = self.find(key) {
            let places = self.places(start);
            if let (Some(&first), Some(&last)) = (places.get(values.len()), places.last()) {
                // Take the separator in front of the values that go away.
                let from = match values.len() {
                    0 => start + 1,
                    kept => places[kept - 1] + 1,
                };
                debug_assert!(from <= first);
                self.parts.drain(from..=last);
            }
        }
        for (index, value) in values.into_iter().enumerate() {
            self.set(key, index, value);
        }
    }

    /// ```text
    /// <Key>             becomes   <Key> = 5
    /// <Key> =  {words}  becomes   <Key> = 5  {words}
    /// ```
    fn first_value(&mut self, key: usize, value: Part) {
        let sign = match self.parts.get(key + 1) {
            Some(Part::Free(text)) => {
                let blank = |c: &&u8| matches!(c, b' ' | b'\t');
                let at = text.iter().take_while(blank).count();
                (text.get(at) == Some(&b'=')).then(|| at + 1)
            }
            _ => None,
        };
        let equals = match (sign, self.parts.get_mut(key + 1)) {
            (Some(end), Some(Part::Free(text))) => {
                let mut equals: Vec<_> = text.drain(..end).collect();
                equals.push(b' ');
                equals
            }
            _ => b" = ".to_vec(),
        };
        let parts = [Part::Free(equals), value];
        self.parts.splice(key + 1..key + 1, parts);
    }

    fn add_key(&mut self, key: &str) -> usize {
        let text = self.text();
        if !text.is_empty() && !text.ends_with(b"\n") {
            self.parts.push(Part::Free(b"\r\n".to_vec()));
        }
        self.parts.push(Part::Key(key.as_bytes().to_vec()));
        self.parts.push(Part::Free(b"\r\n".to_vec()));
        self.parts.len() - 2
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const SAMPLE: &[u8] = include_bytes!("../tests/sod.ini");

    fn parsed(text: &str) -> Document {
        Document::parse(text.as_bytes())
    }

    fn spelled(document: &Document) -> String {
        String::from_utf8(document.text()).unwrap()
    }

    #[test]
    fn an_unchanged_file_is_written_to_the_last_byte() {
        assert_eq!(Document::parse(SAMPLE).text(), SAMPLE);
        for text in [
            "",
            "words before any key 5\r\n<A> = 007, 0x1F -3",
            "<A>=1<B>\"two\nlines\"// <C> = 3\n<D>4",
            "{ <A> = 1 } <B> = -x- - 5 --5",
        ] {
            assert_eq!(spelled(&parsed(text)), text);
        }
    }

    #[test]
    fn values_are_read_as_the_game_reads_them() {
        let sample = Document::parse(SAMPLE);
        assert_eq!(sample.number("Graphics.Resolution", 0), Some(1280));
        assert_eq!(sample.number("Graphics.Resolution", 1), Some(720));
        assert_eq!(sample.number("graphics.v2.mode", 0), Some(-1));
        assert_eq!(sample.string("Language"), Some(b"#en.ini".as_slice()));
        assert_eq!(sample.number("Language", 0), None);
        // A number in a comment is no value.
        assert_eq!(sample.values("UI.AdvMgr.HigherFPS").len(), 1);
        assert_eq!(sample.values("Packs"), Vec::<&Value>::new());
        assert_eq!(sample.values("No such key"), Vec::<&Value>::new());
    }

    #[test]
    fn numbers_follow_the_games_rules() {
        let n = |text: &str| parsed(&format!("<A> = {text}")).number("A", 0);
        assert_eq!(n("42"), Some(42));
        assert_eq!(n("-42"), Some(-42));
        assert_eq!(n("0xFF"), Some(255));
        // Small letters are free text, and a hexadecimal sign is dropped.
        assert_eq!(n("0x1f"), Some(1));
        assert_eq!(n("0x"), Some(0));
        assert_eq!(n("-0x10"), Some(16));
        assert_eq!(n("4294967295"), Some(-1));
        assert_eq!(n("{5} 6"), Some(6));
        assert_eq!(n("// 5\n 6"), Some(6));
    }

    #[test]
    fn the_last_of_two_equal_keys_counts() {
        let mut twice = parsed("<A> = 1\r\n<B> = 2\r\n<a> = 3\r\n");
        assert_eq!(twice.number("A", 0), Some(3));
        twice.set("A", 0, Value::Number(4));
        assert_eq!(spelled(&twice), "<A> = 1\r\n<B> = 2\r\n<a> = 4\r\n");
    }

    #[test]
    fn a_change_leaves_everything_else_alone() {
        let mut sample = Document::parse(SAMPLE);
        sample.set("Graphics.Resolution", 0, Value::Number(1920));
        sample.set("Graphics.Resolution", 1, Value::Number(1080));
        sample.set("UI.AdvMgr.HigherFPS", 0, Value::Number(0));
        let before = String::from_utf8(SAMPLE.to_vec()).unwrap();
        let after = before
            .replace("1280x720", "1920x1080")
            .replace("<UI.AdvMgr.HigherFPS> = 2", "<UI.AdvMgr.HigherFPS> = 0");
        assert_ne!(before, after);
        assert_eq!(spelled(&sample), after);
    }

    #[test]
    fn values_can_be_added() {
        let cases = [
            ("<A>\r\n<B>", "<A> = 5\r\n<B>"),
            ("<A> = \r\n<B>", "<A> = 5 \r\n<B>"),
            ("<A> {why = 1}\r\n", "<A> = 5 {why = 1}\r\n"),
            ("<A>", "<A> = 5"),
            ("<B> = 1 // the end", "<B> = 1 // the end\r\n<A> = 5\r\n"),
            ("<B> = 1 {the end", "<B> = 1 {the end}\r\n<A> = 5\r\n"),
            ("", "<A> = 5\r\n"),
            ("<A> = \"old\"", "<A> = 5"),
            ("<A> = 0x1F", "<A> = 0x5"),
        ];
        for (before, after) in cases {
            let mut document = parsed(before);
            document.set("A", 0, Value::Number(5));
            assert_eq!(spelled(&document), after);
            assert_eq!(parsed(after).number("A", 0), Some(5));
        }
        let mut place = parsed("<A>\r\n");
        place.set("A", 0, Value::Number(-7));
        place.set("A", 1, Value::Number(8));
        assert_eq!(spelled(&place), "<A> = -7, 8\r\n");
    }

    #[test]
    fn lists_grow_and_shrink() {
        let list = |names: &[&str]| {
            let text = |name: &&str| Value::Text(name.as_bytes().to_vec());
            names.iter().map(text).collect::<Vec<_>>()
        };
        let mut packs = parsed("<Packs>\r\n<End> = 1");
        packs.set_all("Packs", list(&["one", "two", "three"]));
        let three = "<Packs> = \"one\", \"two\", \"three\"\r\n<End> = 1";
        assert_eq!(spelled(&packs), three);
        packs.set_all("Packs", list(&["two"]));
        assert_eq!(spelled(&packs), "<Packs> = \"two\"\r\n<End> = 1");
        packs.set_all("Packs", vec![]);
        assert_eq!(spelled(&packs), "<Packs>\r\n<End> = 1");
        assert_eq!(packs.values("Packs").len(), 0);
    }

    #[test]
    fn a_text_cannot_break_out_of_its_quotes() {
        let mut document = Document::default();
        document.set("A", 0, Value::Text(b"a\" <B> = \"b\0".to_vec()));
        let again = Document::parse(&document.text());
        assert_eq!(again.string("A"), Some(b"a <B> = b".as_slice()));
        assert_eq!(again.find("B"), None);
    }
}
