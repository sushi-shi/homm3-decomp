//! The player's settings file, `sod.ini`, and the files behind it. The game
//! writes the same file while it runs, so the launcher never keeps one it
//! read earlier: a change is put into the file as it is at that moment.

use crate::ini::{Document, Value};
use crate::launch::HdData;
use crate::options::{self, Monitor, Renderer, Scaling, Setting, Size, Source};
use crate::storage::replace;
use std::fs;
use std::io;
use std::path::{Path, PathBuf};

/// Larger than any settings file, so that a wrong file is refused.
const MAX_FILE: u64 = 4 << 20;

#[derive(Clone, Debug)]
enum Change {
    Value {
        key: &'static str,
        index: usize,
        value: Value,
    },
    List {
        key: &'static str,
        values: Vec<Value>,
    },
    Whole(Document),
}

impl Change {
    fn apply(&self, document: &mut Document) {
        match self {
            Self::Value { key, index, value } => document.set(key, *index, value.clone()),
            Self::List { key, values } => document.set_all(key, values.clone()),
            Self::Whole(edited) => document.clone_from(edited),
        }
    }
}

pub struct Player {
    path: PathBuf,
    /// What the file holds before it exists: the settings of the player's
    /// HD mod, or else those the game would start with.
    first: Document,
    shipped: Document,
    common: Document,
    /// The file with the changes made since.
    document: Document,
    changes: Vec<Change>,
}

pub fn read(path: &Path) -> Result<Option<Document>, String> {
    let problem = |e: io::Error| format!("Cannot read {} ({e}).", path.display());
    match fs::metadata(path) {
        Err(e) if e.kind() == io::ErrorKind::NotFound => return Ok(None),
        Err(e) => return Err(problem(e)),
        Ok(file) if !file.is_file() || file.len() > MAX_FILE => {
            return Err(format!("{} is not a settings file.", path.display()));
        }
        Ok(_) => {}
    }
    let bytes = fs::read(path).map_err(problem)?;
    Ok(Some(Document::parse(&bytes)))
}

impl Player {
    /// Read the file at `path`, which need not be there yet, for the HD data
    /// whose defaults stand behind it.
    pub fn open(path: PathBuf, hd: &HdData) -> Result<Self, String> {
        let shipped = read(&hd.shipped_settings())?.unwrap_or_default();
        let common = read(&hd.common_settings())?.unwrap_or_default();
        // The game does the same when its file is missing (LoadEdition).
        let mut first = shipped.clone();
        if let Some(language) = &hd.edition_language {
            first.set(options::LANGUAGE, 0, Value::Text(language.clone()));
        }
        let own = hd.player_settings();
        if own != path
            && let Some(document) = read(&own)?
        {
            first = document;
        }
        let document = read(&path)?.unwrap_or_else(|| first.clone());
        Ok(Self {
            path,
            first,
            shipped,
            common,
            document,
            changes: Vec::new(),
        })
    }

    #[cfg(test)]
    pub fn path(&self) -> &Path {
        &self.path
    }

    /// The name of the file, for the second page.
    pub fn name(&self) -> String {
        let name = self.path.file_name().unwrap_or_default();
        name.to_string_lossy().into_owned()
    }

    /// The number the game takes: the first of the files that has one.
    pub fn number(&self, setting: &Setting) -> i32 {
        let key = setting.key;
        let found = self.document.number(key, 0);
        let found = match setting.source {
            Source::PlayerOnly => found,
            Source::Layered => found
                .or_else(|| self.shipped.number(key, 0))
                .or_else(|| self.common.number(key, 0)),
        };
        found.unwrap_or(setting.fresh)
    }

    pub fn is_on(&self, setting: &Setting) -> bool {
        self.number(setting) != 0
    }

    /// Whether the player's file has the key at all.
    pub fn has(&self, setting: &Setting) -> bool {
        self.document.has(setting.key)
    }

    pub fn set(&mut self, setting: &Setting, number: i32) {
        self.set_number(setting.key, 0, number);
    }

    fn set_number(&mut self, key: &'static str, index: usize, number: i32) {
        let value = Value::Number(number);
        self.change(Change::Value { key, index, value });
    }

    pub fn renderer(&self) -> Renderer {
        Renderer::from_number(self.number(&options::RENDERER))
    }

    /// The filter's place in its list.
    pub fn filter(&self, scaling: &Scaling) -> usize {
        let number = usize::try_from(self.number(&scaling.setting)).unwrap_or(0);
        number.min(scaling.names.len() - 1)
    }

    /// None when the game chooses the size.
    pub fn resolution(&self) -> Option<Size> {
        let side = |index| self.document.number(options::RESOLUTION, index);
        Size::new(side(0)?, side(1)?)
    }

    pub fn set_resolution(&mut self, size: Size) {
        self.set_number(options::RESOLUTION, 0, size.width());
        self.set_number(options::RESOLUTION, 1, size.height());
    }

    /// Put numbers in place of the shipped "not chosen", as HD's launcher
    /// does as soon as it shows them. They are the ones the game would take.
    pub fn settle(&mut self, monitor: Option<Monitor>, threads: usize) {
        if self.resolution().is_none()
            && let Some(monitor) = monitor
        {
            self.set_resolution(Size::automatic(monitor));
        }
        let renderer = self.number(&options::RENDERER);
        if !(0..Renderer::ALL.len() as i32).contains(&renderer) {
            self.set(&options::RENDERER, Renderer::Gdi32.number());
        }
        const HERMITE: i32 = 3;
        if self.number(&options::OPENGL.setting) < 0 {
            self.set(&options::OPENGL.setting, HERMITE);
        }
        if self.number(&options::THREADS) == 0 {
            self.set(&options::THREADS, threads as i32);
        }
    }

    pub fn language(&self) -> String {
        let language = self.document.string(options::LANGUAGE);
        language.map_or_else(
            || crate::words::ENGLISH.into(),
            |name| String::from_utf8_lossy(name).into_owned(),
        )
    }

    pub fn set_language(&mut self, file: &str) {
        let value = Value::Text(file.as_bytes().to_vec());
        self.change(Change::Value {
            key: options::LANGUAGE,
            index: 0,
            value,
        });
    }

    /// The whole file as text, and the shipped one in the player's language.
    pub fn text(&self) -> Vec<u8> {
        self.document.text()
    }

    pub fn shipped_text(&self) -> Vec<u8> {
        let mut shipped = self.shipped.clone();
        let language = Value::Text(self.language().into_bytes());
        shipped.set(options::LANGUAGE, 0, language);
        shipped.text()
    }

    /// Take a text that the player has edited in place of the file.
    pub fn set_text(&mut self, text: &[u8]) {
        self.change(Change::Whole(Document::parse(text)));
    }

    /// The packs in their order, a later one winning.
    pub fn packs(&self) -> Vec<Vec<u8>> {
        let values = self.document.values(options::PACKS).into_iter();
        values
            .filter_map(|value| match value {
                Value::Text(name) => Some(name.clone()),
                Value::Number(_) => None,
            })
            .collect()
    }

    pub fn set_packs(&mut self, packs: Vec<Vec<u8>>) {
        self.change(Change::List {
            key: options::PACKS,
            values: packs.into_iter().map(Value::Text).collect(),
        });
    }

    fn change(&mut self, change: Change) {
        change.apply(&mut self.document);
        self.changes.push(change);
    }

    /// Write the changes into the file as it is now.
    pub fn save(&mut self) -> Result<(), String> {
        if self.changes.is_empty() {
            return Ok(());
        }
        let mut now = read(&self.path)?.unwrap_or_else(|| self.first.clone());
        for change in &self.changes {
            change.apply(&mut now);
        }
        self.write(&now)?;
        self.document = now;
        self.changes.clear();
        Ok(())
    }

    /// Have the file there before the game starts.
    pub fn create(&mut self) -> Result<(), String> {
        self.save()?;
        if read(&self.path)?.is_none() {
            let first = self.first.clone();
            self.write(&first)?;
        }
        Ok(())
    }

    fn write(&self, document: &Document) -> Result<(), String> {
        let problem = |e: io::Error| format!("Cannot save {} ({e}).", self.path.display());
        if let Some(folder) = self.path.parent() {
            fs::create_dir_all(folder).map_err(problem)?;
        }
        replace(&self.path, &document.text()).map_err(problem)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::launch::tests::{Folder, hd_folder};
    use crate::options::{BATTLE_SAVER, DAY_SAVER, FULL_SCREEN, HD_PLUS, RENDERER, THREADS};

    fn open(folder: &Folder, hd: &HdData) -> Player {
        Player::open(folder.path("own/Settings/sod.ini"), hd).unwrap()
    }

    #[test]
    fn a_missing_file_begins_with_the_shipped_defaults() {
        let folder = Folder::new("defaults");
        let shipped = "<Misc.BattleSaver> = 0 {of HD}\r\n<Language> = \"#en.ini\"\r\n";
        folder.write("hd/_HD3_Data/Settings/#default#sod.ini", shipped);
        folder.write(
            "hd/_HD3_Data/Compability/#com_en/Pack.ini",
            "<Settings> = \"sod.ini\" <Language> = \"#pl.ini\"",
        );
        let mut player = open(&folder, &hd_folder(&folder));
        assert!(!player.is_on(&BATTLE_SAVER));
        assert_eq!(player.language(), "#pl.ini");
        // Looking at the settings does not write them.
        assert!(!folder.path("own/Settings/sod.ini").exists());
        player.create().unwrap();
        assert_eq!(
            folder.read("own/Settings/sod.ini"),
            shipped.replace("#en.ini", "#pl.ini")
        );
    }

    #[test]
    fn values_come_from_the_first_file_that_has_them() {
        let folder = Folder::new("layers");
        folder.write("hd/_HD3_Data/Settings/#default#sod.ini", "<HD+> = 0\r\n");
        folder.write(
            "hd/_HD3_Data/Settings/#common.ini",
            "<HD+> = 1 <Misc.BattleSaver> = 0 <Main Game Full Screen> = 1",
        );
        let hd = hd_folder(&folder);
        folder.write("own/Settings/sod.ini", "<Graphics.Threads> = 3");
        let player = open(&folder, &hd);
        assert_eq!(player.number(&THREADS), 3);
        assert!(!player.is_on(&HD_PLUS));
        assert!(!player.has(&HD_PLUS) && player.has(&THREADS));
        assert!(!player.is_on(&BATTLE_SAVER));
        // This one the game reads from the player's file alone.
        assert!(!player.is_on(&FULL_SCREEN));
        assert!(player.is_on(&DAY_SAVER));
        assert_eq!(player.renderer(), Renderer::Gdi32);
        assert_eq!(player.resolution(), None);
        assert_eq!(player.language(), "#en.ini");
    }

    #[test]
    fn changes_go_into_the_file_the_game_has_written_meanwhile() {
        let folder = Folder::new("meanwhile");
        let hd = hd_folder(&folder);
        folder.write(
            "own/Settings/sod.ini",
            "<HD+> = 1\r\n<Music Volume> = 5\r\n",
        );
        let mut player = open(&folder, &hd);
        player.set(&RENDERER, 6);
        folder.write(
            "own/Settings/sod.ini",
            "<HD+> = 1\r\n<Music Volume> = 9\r\n",
        );
        player.save().unwrap();
        assert_eq!(
            folder.read("own/Settings/sod.ini"),
            "<HD+> = 1\r\n<Music Volume> = 9\r\n<Graphics.v2.Mode> = 6\r\n"
        );
        assert_eq!(player.renderer(), Renderer::OpenGl32);
    }

    #[test]
    fn the_players_hd_settings_are_taken_over_once() {
        let folder = Folder::new("taken");
        let hd = hd_folder(&folder);
        let theirs = "<Graphics.Resolution> = 1920x1080 {mine}\r\n";
        folder.write("hd/_HD3_Data/Settings/sod.ini", theirs);
        let mut player = open(&folder, &hd);
        assert_eq!(player.resolution(), Size::new(1920, 1080));
        player.create().unwrap();
        assert_eq!(folder.read("own/Settings/sod.ini"), theirs);
        player.set_resolution(Size::ORIGINAL);
        player.save().unwrap();
        assert_eq!(
            folder.read("own/Settings/sod.ini"),
            "<Graphics.Resolution> = 800x600 {mine}\r\n"
        );
        assert_eq!(folder.read("hd/_HD3_Data/Settings/sod.ini"), theirs);
    }

    #[test]
    fn numbers_take_the_place_of_not_chosen() {
        let folder = Folder::new("settle");
        let hd = hd_folder(&folder);
        // As HD ships them, and as its launcher leaves them on this monitor.
        folder.write(
            "own/Settings/sod.ini",
            "<Graphics.v2.Mode> = -1\r\n<Graphics.Resolution> = 1x1\r\n<Graphics.Threads> = 0\r\n<Graphics.OpenGL.Scaling> = -1\r\n",
        );
        let mut player = open(&folder, &hd);
        let monitor = Monitor::new(1920, 1080);
        player.settle(None, 16);
        assert_eq!(player.resolution(), None);
        player.settle(monitor, 16);
        player.save().unwrap();
        let settled = "<Graphics.v2.Mode> = 5\r\n<Graphics.Resolution> = 1180x664\r\n<Graphics.Threads> = 16\r\n<Graphics.OpenGL.Scaling> = 3\r\n";
        assert_eq!(folder.read("own/Settings/sod.ini"), settled);
        // Chosen numbers stay.
        player.settle(Monitor::new(800, 600), 2);
        assert!(player.changes.is_empty());
    }

    #[test]
    fn an_edited_text_replaces_the_file() {
        let folder = Folder::new("text");
        folder.write(
            "hd/_HD3_Data/Settings/#default#sod.ini",
            "<Language> = \"#en.ini\"\r\n<HD+> = 1",
        );
        let hd = hd_folder(&folder);
        folder.write(
            "own/Settings/sod.ini",
            "<Language> = \"#ru.ini\"\r\n<HD+> = 0",
        );
        let mut player = open(&folder, &hd);
        assert_eq!(player.text(), b"<Language> = \"#ru.ini\"\r\n<HD+> = 0");
        assert_eq!(
            player.shipped_text(),
            b"<Language> = \"#ru.ini\"\r\n<HD+> = 1"
        );
        player.set_text(b"<HD+> = 1 {on}\r\n<Mine>");
        player.save().unwrap();
        assert!(player.is_on(&HD_PLUS));
        assert_eq!(
            folder.read("own/Settings/sod.ini"),
            "<HD+> = 1 {on}\r\n<Mine>"
        );
    }

    #[test]
    fn packs_keep_their_order() {
        let folder = Folder::new("packs");
        let hd = hd_folder(&folder);
        let mut player = open(&folder, &hd);
        assert_eq!(player.packs(), Vec::<Vec<u8>>::new());
        let packs = vec![b"Second".to_vec(), b"First".to_vec()];
        player.set_packs(packs.clone());
        player.save().unwrap();
        assert_eq!(open(&folder, &hd).packs(), packs);
    }
}
