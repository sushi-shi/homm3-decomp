//! The words of the window. They are the HD mod's own, read from its language
//! files in the player's `_HD3_Data\Lang` as its launcher does. Without them
//! the window has plain English labels.
use crate::codepage::CodePage;
use crate::ini::Document;
use crate::launch::HdData;
use crate::player;

/// Older files lack keys that the game needs, and the launcher of HD leaves
/// them out of its list.
const OLDEST_VERSION: i32 = 5_004_385;

pub const ENGLISH: &str = "#en.ini";
const RUSSIAN: &str = "#ru.ini";

/// One file of `Lang`.
pub struct Language {
    /// The name of the file, as sod.ini has it.
    pub file: String,
    /// Its own name for itself.
    pub name: String,
    page: CodePage,
    document: Document,
}

impl Language {
    fn text(&self, key: &str) -> Option<String> {
        self.document
            .string(key)
            .map(|text| self.page.decode(text).replace("\r\n", "\n"))
    }
}

/// The languages in the order of the list, English first, and the one chosen.
#[derive(Default)]
pub struct Words {
    pub languages: Vec<Language>,
    chosen: usize,
}

impl Words {
    pub fn read(hd: &HdData) -> Self {
        let mut languages: Vec<_> = hd
            .languages
            .iter()
            .filter_map(|(file, path)| {
                let document = player::read(path).ok().flatten()?;
                let page = CodePage::from_number(document.number("CodePage", 0));
                let recent = document.number("Version", 0) >= Some(OLDEST_VERSION);
                (recent || file.eq_ignore_ascii_case(ENGLISH)).then(|| Language {
                    name: document
                        .string("Name")
                        .map_or_else(|| file.clone(), |name| page.decode(name)),
                    file: file.clone(),
                    page,
                    document,
                })
            })
            .collect();
        languages.sort_by_key(|language| !language.file.eq_ignore_ascii_case(ENGLISH));
        Self {
            languages,
            chosen: 0,
        }
    }

    /// A file that is not there means the first of the list.
    pub fn choose(&mut self, file: &str) {
        let place = self
            .languages
            .iter()
            .position(|language| language.file.eq_ignore_ascii_case(file));
        self.chosen = place.unwrap_or(0);
    }

    pub fn chosen(&self) -> Option<usize> {
        (!self.languages.is_empty()).then_some(self.chosen)
    }

    pub fn russian(&self) -> bool {
        let chosen = self.languages.get(self.chosen);
        chosen.is_some_and(|language| language.file.eq_ignore_ascii_case(RUSSIAN))
    }

    pub fn page(&self) -> CodePage {
        let chosen = self.languages.get(self.chosen);
        chosen.map_or(CodePage::Western, |language| language.page)
    }

    /// The text of a key in the language chosen, else in English, else ours.
    pub fn get(&self, key: &str, ours: &str) -> String {
        let chosen = self.languages.get(self.chosen);
        chosen
            .and_then(|language| language.text(key))
            .or_else(|| self.languages.first()?.text(key))
            .unwrap_or_else(|| ours.to_owned())
    }
}

/// A piece of a text with links.
#[derive(Debug, Eq, PartialEq)]
pub enum Piece {
    Text(String),
    /// The words, and the address behind them.
    Page(String, String),
    /// An address to copy.
    Mail(String, String),
}

/// Split a text with `<A HREF=^address^>words</A>` in it. The files write a
/// `^` for each quote, which would end the text.
pub fn pieces(text: &str) -> Vec<Piece> {
    let mut pieces = Vec::new();
    let mut rest = text;
    while let Some(start) = rest.find("<A ") {
        let Some((head, tail)) = rest[start..].split_once('>') else {
            break;
        };
        let Some((words, after)) = tail.split_once("</A>") else {
            break;
        };
        if start > 0 {
            pieces.push(Piece::Text(rest[..start].to_owned()));
        }
        let value = |name: &str| {
            let (_, value) = head.split_once(&format!("{name}=^"))?;
            value.split_once('^').map(|(value, _)| value.to_owned())
        };
        let address = value("HREF").unwrap_or_default();
        let words = words.to_owned();
        pieces.push(if value("ID").as_deref() == Some("mail") {
            Piece::Mail(words, address)
        } else {
            Piece::Page(words, address)
        });
        rest = after;
    }
    if !rest.is_empty() {
        pieces.push(Piece::Text(rest.to_owned()));
    }
    pieces
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::launch::tests::{Folder, hd_folder};

    #[test]
    fn words_come_from_the_language_then_from_english_then_from_us() {
        let folder = Folder::new("words");
        folder.write(
            "hd/_HD3_Data/Lang/#en.ini",
            "<Version> = 5008201 <Name> = \"English\" <A> = \"one\" <B> = \"two\"",
        );
        folder.write(
            "hd/_HD3_Data/Lang/#ua.ini",
            b"<Version> = 5008201 <Name> = \"\xd3\xea\xf0\" <CodePage> = 1251 <A> = \"\xe0\"",
        );
        folder.write(
            "hd/_HD3_Data/Lang/#ab.ini",
            "<Version> = 5 <Name> = \"Old\"",
        );
        let mut words = Words::read(&hd_folder(&folder));
        let names: Vec<_> = words.languages.iter().map(|l| l.name.as_str()).collect();
        assert_eq!(names, ["English", "\u{423}\u{43a}\u{440}"]);
        assert_eq!(words.get("A", "ours"), "one");
        words.choose("#UA.ini");
        assert_eq!(words.get("A", "ours"), "\u{430}");
        assert_eq!(words.get("B", "ours"), "two");
        assert_eq!(words.get("C", "ours"), "ours");
        words.choose("#xx.ini");
        assert_eq!(words.chosen(), Some(0));
        assert_eq!(Words::default().get("A", "ours"), "ours");
    }

    #[test]
    fn links_are_taken_out_of_a_text() {
        let text = "See <A HREF=^http://a.b/?c=1^>this</A>\nor <A ID=^mail^ HREF=^me@a.b^>me</A>";
        assert_eq!(
            pieces(text),
            [
                Piece::Text("See ".into()),
                Piece::Page("this".into(), "http://a.b/?c=1".into()),
                Piece::Text("\nor ".into()),
                Piece::Mail("me".into(), "me@a.b".into()),
            ]
        );
        assert_eq!(pieces("a < b"), [Piece::Text("a < b".into())]);
        assert_eq!(pieces("<A HREF"), [Piece::Text("<A HREF".into())]);
    }
}
