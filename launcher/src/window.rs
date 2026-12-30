//! The launcher's window: that of the HD mod's launcher, control by control,
//! in the places of its dialog templates (`HD_LauncherNative.dll`, dialogs
//! 1047, 1041, 1044, 1053, 1054 and 1065).
//!
//! ```text
//! +--------------------------------------------------+
//! | banner                                           |
//! | [program v] [Create shortcut] [Create HD exe] +----------+
//! |                                               | [ Play ] |
//! | Main | Tweaks | Launcher | Information | Un.. +----------+
//! | +----------------------------------------------+ |
//! | | the page                                     | |
//! | +----------------------------------------------+ |
//! | Donate                                  [ Exit ] |
//! +--------------------------------------------------+
//! ```
use crate::codepage::CodePage;
use crate::dialog::{Answer, Captions, Dialog, TITLE};
use crate::kit::{self, Access, Kit, place};
use crate::launch::{self, Discovery, Found as Folder, Installation};
use crate::options::{self, Monitor, Renderer, Size};
use crate::pictures::{Picture, Pictures};
use crate::player::Player;
use crate::storage::{Settings, Storage};
use crate::words::{Piece, Words, pieces};
use crate::{art, shortcut};
use eframe::egui::{self, CentralPanel, Context, Frame, Key, ViewportCommand};
use std::path::{Path, PathBuf};
use std::process::Child;
use std::sync::{Arc, Mutex};
use std::time::Duration;

/// 426 by 336 dialog units.
pub const SIZE: [f32; 2] = [639.0, 546.0];

/// The display modes of the monitors, which only the event loop can tell.
pub type Modes = Arc<Mutex<Vec<(u32, u32)>>>;

const NEEDS_HD: &str = "The game's settings belong to the HD features. Choose the folder of your HD mod among the launcher's own settings.";
const NO_UPDATES: &str =
    "This game is built from source. A new build takes the place of an update.";
const NO_DISC: &str = "This game never asks for the disc.";
const NOT_OURS: &str =
    "This launcher did not install the HD mod. Its own uninstaller lies in its folder.";

/// The settings file.
enum Sheet {
    /// There is no HD data, so the game reads no settings file.
    Absent,
    Damaged(String),
    Open(Player),
}

impl Sheet {
    fn player(&mut self) -> Option<&mut Player> {
        match self {
            Self::Open(player) => Some(player),
            Self::Absent | Self::Damaged(_) => None,
        }
    }

    /// Why there are no settings to show.
    fn reason(&self) -> String {
        match self {
            Self::Damaged(reason) => reason.clone(),
            Self::Absent | Self::Open(_) => NEEDS_HD.into(),
        }
    }
}

#[derive(Clone, Copy, Eq, PartialEq)]
enum Tab {
    Main,
    Tweaks,
    Launcher,
    Information,
    Uninstall,
}

impl Tab {
    const ALL: [Self; 5] = [
        Self::Main,
        Self::Tweaks,
        Self::Launcher,
        Self::Information,
        Self::Uninstall,
    ];
}

/// The settings file as text.
struct Tweaks {
    text: String,
    /// The text as it was read, to tell whether it was edited.
    read: String,
    words: String,
    mark: kit::Mark,
}

impl Tweaks {
    fn new() -> Self {
        Self {
            text: String::new(),
            read: String::new(),
            words: String::new(),
            mark: kit::Mark::None,
        }
    }

    fn load(&mut self, bytes: &[u8], page: CodePage) {
        self.text = page.decode(bytes).replace("\r\n", "\n");
        self.read.clone_from(&self.text);
        self.mark = kit::Mark::None;
    }

    /// The bytes of an edited text.
    fn edited(&mut self, page: CodePage) -> Option<Vec<u8>> {
        if self.text == self.read {
            return None;
        }
        self.read.clone_from(&self.text);
        Some(page.encode(&self.text.replace('\n', "\r\n")))
    }

    fn find(&mut self) {
        let after = self.mark.found().map_or(0, |found| found.to);
        let found = kit::find_next(&self.text, &self.words, after);
        self.mark = found.map_or(kit::Mark::None, kit::Mark::New);
    }
}

/// The folders as they stand in the fields of the third page.
#[derive(Default)]
struct Folders {
    program: String,
    complete: String,
    hd: String,
    #[cfg(not(windows))]
    wine: String,
}

impl Folders {
    fn of(settings: &Settings) -> Self {
        let text = |path: &Path| path.display().to_string();
        Self {
            program: text(&settings.program),
            complete: text(&settings.complete),
            hd: text(&settings.hd),
            #[cfg(not(windows))]
            wine: text(&settings.wine),
        }
    }

    fn apply(&self, settings: &mut Settings) {
        let path = |text: &str| PathBuf::from(text.trim());
        settings.program = path(&self.program);
        settings.complete = path(&self.complete);
        settings.hd = path(&self.hd);
        #[cfg(not(windows))]
        {
            settings.wine = path(&self.wine);
        }
    }
}

pub struct Window {
    store: Storage,
    settings: Settings,
    found: Discovery,
    installation: Installation,
    sheet: Sheet,
    words: Words,
    pictures: Pictures,
    /// The library that the pictures came from.
    pictured: Option<PathBuf>,
    modes: Modes,
    tab: Tab,
    /// What stands in the box of the size, typed or chosen.
    size: String,
    plugin: Option<usize>,
    tweaks: Tweaks,
    folders: Folders,
    dialog: Option<Dialog>,
    games: Vec<Child>,
    focused: bool,
}

impl Window {
    pub fn open(ctx: &Context, modes: Modes) -> Result<Self, String> {
        let store = Storage::open()?;
        let mut settings = store.load()?;
        let found = launch::discover(&store);
        found.choose(&mut settings);
        store.save(&settings)?;
        let installation = Installation::inspect(&store, &settings);
        let mut window = Self {
            // Without the folders the first page has nothing to show.
            tab: if installation.problems(&settings).is_empty() && installation.hd.ready().is_some()
            {
                Tab::Main
            } else {
                Tab::Launcher
            },
            folders: Folders::of(&settings),
            store,
            settings,
            found,
            installation,
            sheet: Sheet::Absent,
            words: Words::default(),
            pictures: Pictures::default(),
            pictured: None,
            modes,
            size: String::new(),
            plugin: None,
            tweaks: Tweaks::new(),
            dialog: None,
            games: Vec::new(),
            focused: true,
        };
        window.reload(ctx);
        window.plugin = window
            .sheet
            .player()
            .and_then(|player| player.packs().len().checked_sub(1));
        Ok(window)
    }

    /// Read the settings file and what the HD folder holds anew.
    fn reload(&mut self, ctx: &Context) {
        self.sheet = match self.installation.player(&self.store) {
            None => Sheet::Absent,
            Some(Err(reason)) => Sheet::Damaged(reason),
            Some(Ok(player)) => Sheet::Open(player),
        };
        let hd = self.installation.hd.ready();
        self.words = hd.map(Words::read).unwrap_or_default();
        let library = hd.and_then(|hd| hd.launcher.clone());
        if library != self.pictured {
            self.pictures = library
                .as_deref()
                .map(|library| Pictures::read(ctx, library))
                .unwrap_or_default();
            self.pictured = library;
        }
        self.show_values(ctx);
        self.load_tweaks();
    }

    fn show_values(&mut self, ctx: &Context) {
        let Some(player) = self.sheet.player() else {
            self.size.clear();
            return;
        };
        player.settle(monitor(ctx), options::processors());
        self.size = player
            .resolution()
            .map_or_else(String::new, |size| size.to_string());
        let language = player.language();
        self.words.choose(&language);
    }

    fn load_tweaks(&mut self) {
        let page = self.words.page();
        let text = self.sheet.player().map(|player| player.text());
        self.tweaks.load(&text.unwrap_or_default(), page);
    }

    /// Take over what was edited on the second page, and write all changes.
    fn save(&mut self, ctx: &Context) -> Result<(), String> {
        let before = self.tweaks.read.clone();
        let result = self.write();
        if result.is_err() {
            // Go back to what the file has, or the change would fail again
            // and again.
            self.reload(ctx);
        } else if self.tweaks.read != before {
            self.show_values(ctx);
        }
        result
    }

    fn write(&mut self) -> Result<(), String> {
        let edited = self.tweaks.edited(self.words.page());
        let Some(player) = self.sheet.player() else {
            return Ok(());
        };
        if let Some(text) = &edited {
            player.set_text(text);
        }
        player.save()
    }

    /// Other folders or another program.
    fn change(&mut self, ctx: &Context, next: Settings) -> Result<(), String> {
        if next == self.settings {
            return Ok(());
        }
        self.save(ctx)?;
        self.settings = next;
        self.found.choose(&mut self.settings);
        self.store.save(&self.settings)?;
        self.folders = Folders::of(&self.settings);
        self.installation = Installation::inspect(&self.store, &self.settings);
        self.reload(ctx);
        Ok(())
    }

    fn play(&mut self, ctx: &Context) -> Result<(), String> {
        self.save(ctx)?;
        self.installation = Installation::inspect(&self.store, &self.settings);
        let player = self.sheet.player();
        let game = launch::play(&self.store, &self.settings, &self.installation, player)?;
        self.games.push(game);
        if self.settings.close_after_launch {
            ctx.send_viewport_cmd(ViewportCommand::Close);
        }
        Ok(())
    }

    /// A game that ends with an error under Wine often says nothing itself.
    fn poll_games(&mut self, ctx: &Context) -> Result<(), String> {
        let mut problem = None;
        self.games.retain_mut(|game| match game.try_wait() {
            Ok(None) => true,
            Ok(Some(code)) => {
                if !code.success() {
                    problem = Some(format!(
                        "The game ended with an error ({code}).\nAfter a crash HD_CRASH_LOG.TXT lies beside the program that ran."
                    ));
                }
                false
            }
            Err(e) => {
                problem = Some(format!("Cannot check the game ({e})."));
                false
            }
        });
        if !self.games.is_empty() {
            ctx.request_repaint_after(Duration::from_millis(500));
        }
        problem.map_or(Ok(()), Err)
    }

    pub fn show(&mut self, ctx: &Context) {
        if let Err(problem) = self.update(ctx) {
            self.dialog = Some(Dialog::error(problem));
        }
        let Some(mut dialog) = self.dialog.take() else {
            return;
        };
        let captions = Captions {
            title: self.words.get("IDD_PACKS", "Add a pack"),
            ok: self.words.get("IDC_BTN_OK", "OK"),
            cancel: self.words.get("IDC_BTN_CANCEL", "Cancel"),
            delete: self.words.get("IDC_BTN_DELETE", "Delete"),
        };
        match dialog.show(ctx, &captions) {
            Answer::Waiting => self.dialog = Some(dialog),
            Answer::Closed => {}
            Answer::Add(pack) => {
                if let Some(player) = self.sheet.player() {
                    let mut packs = player.packs();
                    packs.push(pack.into_bytes());
                    self.plugin = Some(packs.len() - 1);
                    player.set_packs(packs);
                }
            }
        }
        ctx.request_repaint();
    }

    fn update(&mut self, ctx: &Context) -> Result<(), String> {
        self.poll_games(ctx)?;
        // As in the original: another program may have changed the file while
        // it was in front, and may want to read it.
        let focused = ctx.input(|i| i.viewport().focused).unwrap_or(true);
        if focused != self.focused {
            self.focused = focused;
            if focused && self.dialog.is_none() {
                self.reload(ctx);
            } else {
                self.save(ctx)?;
            }
        }
        if self.size.is_empty() {
            // The monitor is not known in the first frame.
            self.show_values(ctx);
        }
        CentralPanel::default()
            .frame(Frame::NONE.fill(kit::FACE))
            .show(ctx, |ui| {
                let origin = ui.max_rect().min;
                let behind = self.dialog.is_some();
                self.main_window(ctx, &mut Kit::new(ui, origin, behind))
            })
            .inner?;
        if self.tab != Tab::Tweaks {
            self.save(ctx)?;
        }
        Ok(())
    }

    fn main_window(&mut self, ctx: &Context, kit: &mut Kit) -> Result<(), String> {
        self.banner(kit);
        kit.group(place(317, 63, 103, 24), "");
        let problems = self.problems();
        let reason = problems.join("\n");
        let ready = if problems.is_empty() {
            Access::Open
        } else {
            Access::Shut(&reason)
        };
        let text = self.words.get("IDC_BTN_SHORTCUT", "Shortcut...");
        if kit.button(place(118, 69, 96, 15), &text, ready) {
            self.create_shortcut()?;
        }
        let text = self.words.get("IDC_BTN_HDEXE", "HD program");
        let access = if self.installation.hd_program_folder().is_some() {
            Access::Open
        } else {
            Access::Shut(self.no_hd_program())
        };
        if kit.button(place(217, 69, 96, 15), &text, access) {
            self.create_hd_program(ctx)?;
        }
        let text = self.words.get("IDC_BTN_LAUNCH", "Start");
        let play = kit.button(place(321, 69, 95, 15), &text, ready);
        // The default button of the dialog.
        let enter = kit.ui.input(|i| i.key_pressed(Key::Enter))
            && kit.ui.memory(|m| m.focused().is_none())
            && self.dialog.is_none()
            && problems.is_empty();
        if play || enter {
            self.play(ctx)?;
        }

        let names = [
            self.words.get("IDD_TAB_MAIN", "Settings"),
            self.words.get("IDD_TAB_INI", "All settings"),
            self.words.get("IDD_TAB_OWN_SETTINGS", "Launcher"),
            self.words.get("IDD_TAB_INFO", "About"),
            self.words.get("IDD_TAB_UNINSTALL", "Remove"),
        ];
        let next = Tab::ALL[kit.tabs(place(6, 90, 414, 217), &names, self.tab as usize)];
        if next != self.tab {
            self.save(ctx)?;
            if next == Tab::Tweaks {
                self.load_tweaks();
            }
            self.tab = next;
        }
        if kit.button(
            place(324, 314, 95, 15),
            &self.words.get("IDC_BTN_EXIT", "Close"),
            Access::Open,
        ) {
            ctx.send_viewport_cmd(ViewportCommand::Close);
        }
        self.program_list(ctx, kit)?;
        self.donate(ctx, kit);
        let mut page = kit.page();
        match self.tab {
            Tab::Main => self.main_page(ctx, &mut page),
            Tab::Tweaks => self.tweaks_page(&mut page),
            Tab::Launcher => self.launcher_page(ctx, &mut page)?,
            Tab::Information => self.information_page(ctx, &mut page),
            Tab::Uninstall => self.uninstall_page(&mut page),
        }
        Ok(())
    }

    fn problems(&self) -> Vec<String> {
        let mut problems = self.installation.problems(&self.settings);
        if let Sheet::Damaged(reason) = &self.sheet {
            problems.push(reason.clone());
        }
        problems
    }

    fn banner(&mut self, kit: &mut Kit) {
        let plus = self
            .sheet
            .player()
            .is_some_and(|player| player.is_on(&options::HD_PLUS));
        let picture = if plus {
            &self.pictures.hd_plus
        } else {
            &self.pictures.hd
        };
        let area = kit.area(place(6, 3, 413, 59));
        match picture {
            Some(picture) => picture.paint(kit.ui.painter(), area),
            None => art::banner(kit.ui.painter(), area, plus),
        }
    }

    fn donate(&mut self, ctx: &Context, kit: &mut Kit) {
        const PLACE: kit::Place = place(6, 314, 57, 15);
        let russian = self.words.russian();
        let picture = if russian {
            &self.pictures.donate_russian
        } else {
            &self.pictures.donate
        };
        let clicked = match picture {
            Some(picture) => kit.picture(PLACE, picture, "Donate"),
            None => {
                let (area, clicked) = kit.canvas(PLACE, "Donate");
                art::donate(kit.ui.painter(), area);
                clicked
            }
        };
        if clicked {
            // The author of the HD mod, whose pictures and texts these are.
            let page = if russian { "rus" } else { "eng" };
            browse(
                ctx,
                &format!("https://sites.google.com/site/heroes3hd/{page}/donate"),
            );
        }
    }

    /// The programs in the list, the chosen one among them.
    fn programs(&self) -> Vec<PathBuf> {
        let mut programs = self.found.programs.clone();
        if let Folder::Ready(game) = &self.installation.game
            && !programs.contains(&game.program)
        {
            programs.insert(0, game.program.clone());
        }
        programs
    }

    fn program_list(&mut self, ctx: &Context, kit: &mut Kit) -> Result<(), String> {
        let programs = self.programs();
        let names = program_names(&programs);
        let game = self.installation.game.ready();
        let chosen = game.and_then(|game| programs.iter().position(|p| *p == game.program));
        let access = if programs.is_empty() {
            Access::Shut("No game built from this branch was found.")
        } else {
            Access::Open
        };
        let new = kit.program_combo(place(6, 69, 108, 240), &names, chosen, access);
        if let Some(new) = new {
            let mut next = self.settings.clone();
            next.program.clone_from(&programs[new]);
            self.change(ctx, next)?;
        }
        Ok(())
    }

    fn create_shortcut(&mut self) -> Result<(), String> {
        let Some(game) = self.installation.game.ready() else {
            return Ok(());
        };
        let name = shortcut::suggested(&game.program);
        let folder = self.installation.complete.ready().map(|c| &c.folder);
        let picked = save_as(&name, folder, "Shortcuts", shortcut::EXTENSION);
        picked.map_or(Ok(()), |target| shortcut::create(&target))
    }

    fn no_hd_program(&self) -> &'static str {
        match self.installation.game.ready() {
            Some(game) if game.is_hd_program() => {
                "This program lies beside the HD mod already and starts without the launcher."
            }
            _ => {
                "A program that starts without the launcher needs the HD mod in the folder of the installed game."
            }
        }
    }

    /// The original patches a copy of the game for this. This game needs no
    /// patch, only `_HD3_Data` beside it.
    fn create_hd_program(&mut self, ctx: &Context) -> Result<(), String> {
        let (Some(game), Some(folder)) = (
            self.installation.game.ready(),
            self.installation.hd_program_folder(),
        ) else {
            return Ok(());
        };
        let stem = game.program.file_stem().unwrap_or_default();
        let name = PathBuf::from(format!("{}_HD.exe", stem.to_string_lossy()));
        let folder = folder.to_path_buf();
        let Some(target) = save_as(&name, Some(&folder), "Executables", "exe") else {
            return Ok(());
        };
        let program = self.installation.create_hd_program(&target)?;
        self.found.add(&folder);
        let mut next = self.settings.clone();
        next.program = program;
        self.change(ctx, next)
    }

    /// Dialog 1041.
    fn main_page(&mut self, ctx: &Context, kit: &mut Kit) {
        kit.group(place(3, 1, 243, 26), "");
        kit.group(
            place(3, 27, 243, 129),
            &self.words.get("IDC_S_GRAPHICS", "Picture"),
        );
        kit.group(
            place(249, 27, 156, 129),
            &self.words.get("IDC_S_PACKS", "Packs"),
        );
        kit.group(place(249, 1, 156, 26), "");
        kit.group(place(3, 155, 243, 41), "");
        kit.group(place(249, 155, 156, 40), "");

        let player = match &mut self.sheet {
            Sheet::Open(player) => player,
            shut => return empty_page(kit, &self.words, &shut.reason()),
        };
        let words = &self.words;

        let languages: Vec<_> = words.languages.iter().map(|l| l.name.clone()).collect();
        let language = kit.combo(
            place(87, 9, 153, 192),
            &languages,
            words.chosen(),
            Access::Open,
        );
        let renderer = player.renderer();
        let names: Vec<_> = Renderer::ALL.iter().map(|r| r.name().to_owned()).collect();
        let place_now = Some(renderer as usize);
        let changed = kit.combo(place(87, 39, 153, 192), &names, place_now, Access::Open);
        let mut covers = false;
        if let Some(new) = changed {
            player.set(&options::RENDERER, Renderer::ALL[new].number());
            covers = true;
        }
        let renderer = player.renderer();

        let monitor = monitor(ctx);
        let sizes = if renderer.resizable() {
            monitor.map(Monitor::sizes).unwrap_or_default()
        } else {
            let modes = self.modes.lock().map(|modes| modes.clone());
            options::mode_sizes(&modes.unwrap_or_default())
        };
        let sizes: Vec<_> = sizes.iter().map(Size::to_string).collect();
        if kit.typed_combo(place(87, 53, 153, 193), &mut self.size, &sizes) {
            let size = Size::parse(&self.size);
            if player.resolution() != Some(size) {
                player.set_resolution(size);
            }
            self.size = size.to_string();
        }
        if let Some(scaling) = renderer.scaling() {
            let names: Vec<_> = scaling.names.iter().map(|&name| name.into()).collect();
            let now = Some(player.filter(scaling));
            let new = kit.combo(place(87, 67, 153, 191), &names, now, Access::Open);
            if let Some(new) = new {
                player.set(&scaling.setting, new as i32);
            }
        }

        let text = words.get("IDC_CHK_SYSCURSORS", "Windows cursors");
        let mut check = |kit: &mut Kit, at, text: &str, setting, access| {
            let on = player.is_on(setting);
            let new = kit.check(at, text, on, access);
            if let Some(new) = new {
                player.set(setting, i32::from(new));
            }
            new == Some(true)
        };
        check(
            kit,
            place(12, 96, 114, 14),
            &text,
            &options::SYSTEM_CURSORS,
            Access::Open,
        );
        let mut maximized = false;
        if renderer.resizable() {
            let text = words.get("IDC_CHK_MAXIMIZED", "Maximised window");
            maximized = check(
                kit,
                place(12, 111, 114, 14),
                &text,
                &options::MAXIMIZED,
                Access::Open,
            );
        }
        let text = words.get("IDC_CHK_FULLSCREEN", "Full screen");
        let full = check(
            kit,
            place(12, 126, 114, 14),
            &text,
            &options::FULL_SCREEN,
            Access::Open,
        );
        if renderer.resizable() {
            let text = words.get("IDC_CHK_MINIMIZE", "Minimise a full screen on Alt+Tab");
            check(
                kit,
                place(12, 140, 228, 14),
                &text,
                &options::MINIMIZE,
                Access::Open,
            );
        }
        let text = words.get("IDC_CHK_UPDATE", "Look for updates at every start");
        check(
            kit,
            place(12, 161, 231, 15),
            &text,
            &options::CHECK_UPDATES,
            Access::Shut(NO_UPDATES),
        );
        kit.button(
            place(8, 176, 151, 16),
            &words.get("IDC_BTN_UPDATE", "Update"),
            Access::Shut(NO_UPDATES),
        );
        let text = words.get("IDC_CHK_IG", "HD+");
        let access = if player.has(&options::HD_PLUS) {
            Access::Open
        } else {
            Access::Shut("The settings file has no key HD+.")
        };
        let mut check = |kit: &mut Kit, at, text: &str, setting, access| {
            let new = kit.check(at, text, player.is_on(setting), access);
            if let Some(new) = new {
                player.set(setting, i32::from(new));
            }
        };
        check(kit, place(254, 9, 69, 15), &text, &options::HD_PLUS, access);
        let text = words.get("IDC_CHK_NOCD", "No disc");
        kit.check(place(327, 9, 75, 15), &text, true, Access::Shut(NO_DISC));

        let packs = player.packs();
        let plugins = plugins(kit, words, &packs, &mut self.plugin);

        if renderer.threads() {
            let names: Vec<_> = (1..=options::processors()).map(|n| n.to_string()).collect();
            let now = usize::try_from(player.number(&options::THREADS)).unwrap_or(1);
            let now = Some(now.clamp(1, names.len()) - 1);
            let new = kit.combo(place(87, 81, 153, 192), &names, now, Access::Open);
            if let Some(new) = new {
                player.set(&options::THREADS, new as i32 + 1);
            }
        }
        // The button has the first word of the longer caption on page five.
        let text = words.get("IDC_BTN_ROLLBACK", "Undo update");
        kit.button(
            place(162, 176, 78, 16),
            text.split(' ').next().unwrap_or_default(),
            Access::Shut(NO_UPDATES),
        );
        for (at, key, ours, setting) in [
            (
                place(254, 163, 148, 14),
                "IDC_CHK_BATTLE_SAVER",
                "Save before a battle",
                &options::BATTLE_SAVER,
            ),
            (
                place(254, 177, 148, 14),
                "IDC_CHK_SAVER",
                "Keep a save of every day",
                &options::DAY_SAVER,
            ),
        ] {
            let text = words.get(key, ours);
            if let Some(new) = kit.check(at, &text, player.is_on(setting), Access::Open) {
                player.set(setting, i32::from(new));
            }
        }

        // A window is maximised or full, not both, and either takes the
        // shape of the monitor.
        if maximized {
            player.set(&options::FULL_SCREEN, 0);
        } else if full {
            player.set(&options::MAXIMIZED, 0);
        }
        covers |= maximized || full;
        let filled = player.is_on(&options::MAXIMIZED) || player.is_on(&options::FULL_SCREEN);
        if covers
            && filled
            && renderer.resizable()
            && let (Some(monitor), Some(size)) = (monitor, player.resolution())
        {
            let size = size.covering(monitor);
            player.set_resolution(size);
            self.size = size.to_string();
        }
        if covers && !renderer.resizable() {
            player.set(&options::MAXIMIZED, 0);
        }

        page_labels(kit, words, renderer);
        match plugins {
            Plugins::Leave => {}
            Plugins::Set(packs) => player.set_packs(packs),
            Plugins::Add => self.add_plugin(packs),
        }
        if let Some(new) = language {
            let file = self.words.languages[new].file.clone();
            if let Some(player) = self.sheet.player() {
                player.set_language(&file);
            }
            self.words.choose(&file);
        }
    }

    fn add_plugin(&mut self, packs: Vec<Vec<u8>>) {
        let Some(hd) = self.installation.hd.ready() else {
            return;
        };
        let listed = |name: &String| {
            packs
                .iter()
                .any(|pack| pack.eq_ignore_ascii_case(name.as_bytes()))
        };
        // The game passes these over (AddResourceFolders).
        let superseded = |name: &String| {
            let head = name.get(..options::SUPERSEDED_PACK.len());
            head.is_some_and(|head| head.eq_ignore_ascii_case(options::SUPERSEDED_PACK))
        };
        let rest = hd.packs.iter().filter(|p| !listed(p) && !superseded(p));
        let packs: Vec<_> = rest.cloned().collect();
        let chosen = (!packs.is_empty()).then_some(0);
        self.dialog = Some(Dialog::AddPlugin { packs, chosen });
    }

    /// Dialog 1044.
    fn tweaks_page(&mut self, kit: &mut Kit) {
        const TEXT: kit::Place = place(2, 3, 328, 192);
        let words = &self.words;
        let undo = (place(332, 165, 74, 15), words.get("IDC_BTN_UNDO", "Undo"));
        let default = (
            place(332, 180, 74, 15),
            words.get("IDC_BTN_DEFAULT", "Reset"),
        );
        let find = (place(332, 17, 74, 16), words.get("IDC_BTN_FIND", "Find"));
        let warning = words.get("IDC_S_ACHTUNG", "Change only what you know.");
        kit.note(place(336, 92, 70, 40), &warning, egui::Color32::BLACK);
        let tweaks = &mut self.tweaks;
        let player = match &mut self.sheet {
            Sheet::Open(player) => player,
            shut => {
                let reason = shut.reason();
                kit.text_box(TEXT, &mut String::new(), &mut kit::Mark::None);
                kit.note(place(8, 8, 310, 60), &reason, kit::ALERT);
                kit.field(place(332, 3, 74, 13), &mut tweaks.words, "");
                for (at, text) in [find, undo, default] {
                    kit.button(at, &text, Access::Shut(&reason));
                }
                return;
            }
        };
        let before = tweaks.text.len();
        kit.text_box(TEXT, &mut tweaks.text, &mut tweaks.mark);
        if tweaks.text.len() != before {
            // The places after an edit are others.
            tweaks.mark = kit::Mark::None;
        }
        let page = words.page();
        if kit.button(undo.0, &undo.1, Access::Open) {
            tweaks.load(&player.text(), page);
        }
        if kit.button(default.0, &default.1, Access::Open) {
            // Undo still knows the text that was read.
            tweaks.text = page.decode(&player.shipped_text()).replace("\r\n", "\n");
            tweaks.mark = kit::Mark::None;
        }
        kit.note(place(336, 71, 70, 22), &player.name(), egui::Color32::BLACK);
        let field = kit.field(place(332, 3, 74, 13), &mut tweaks.words, "");
        let enter = field.lost_focus() && kit.ui.input(|i| i.key_pressed(Key::Enter));
        if enter {
            field.request_focus();
        }
        if field.changed() {
            tweaks.mark = kit::Mark::None;
        }
        if kit.button(find.0, &find.1, Access::Open) || enter {
            tweaks.find();
        }
    }

    /// Dialog 1054, which has one check box. The folders below it are ours:
    /// the original lies in the folder of the game and needs none.
    fn launcher_page(&mut self, ctx: &Context, kit: &mut Kit) -> Result<(), String> {
        let text = self.words.get("IDC_CHK_CLOSE", "Close when a game starts");
        let on = self.settings.close_after_launch;
        if let Some(new) = kit.check(place(9, 9, 243, 15), &text, on, Access::Open) {
            self.settings.close_after_launch = new;
            self.store.save(&self.settings)?;
        }
        kit.group(place(3, 30, 402, 162), "Folders");
        let mut next = self.settings.clone();
        let installation = &self.installation;
        let rows = [
            Row {
                name: "Game built from source:",
                pick: Pick::File("Programs", "exe"),
                text: &mut self.folders.program,
                state: state(installation.game.state(|game| &game.program)),
                missing: "Not found. Build the game, or choose its HEROES3.EXE.",
            },
            Row {
                name: "Heroes III Complete:",
                pick: Pick::Folder,
                text: &mut self.folders.complete,
                state: state(installation.complete.state(|complete| &complete.folder)),
                missing: "Not found. Choose the installed game, the folder with Data and Maps.",
            },
            Row {
                name: "HD mod:",
                pick: Pick::Folder,
                text: &mut self.folders.hd,
                state: state(installation.hd.state(|hd| &hd.folder)),
                missing: "Not found. Without the folder that holds _HD3_Data the game is plain Complete.",
            },
            #[cfg(not(windows))]
            Row {
                name: "Wine:",
                pick: Pick::File("", ""),
                text: &mut self.folders.wine,
                state: launch::runner(&self.settings).map(Some),
                missing: "",
            },
        ];
        let mut done = false;
        for (n, row) in rows.into_iter().enumerate() {
            done |= row.show(kit, 40 + 37 * n as i32);
        }
        if done {
            self.folders.apply(&mut next);
            self.change(ctx, next)?;
        }
        Ok(())
    }

    /// Dialog 1053.
    fn information_page(&mut self, ctx: &Context, kit: &mut Kit) {
        const OURS: &str = "The HD features of Heroes III, built from source.\n<A HREF=^https://github.com/sushi-shi/homm3-decomp^>github.com/sushi-shi/homm3-decomp</A>\n\nThis launcher follows the one of the HD mod.";
        let text = self.words.get("IDC_LNK_INFO", OURS);
        let corner = kit.corner(place(9, 9, 230, 117));
        let mut at = corner;
        for piece in pieces(&text) {
            let (words, clicked) = match &piece {
                Piece::Text(words) => {
                    let mut lines = words.split('\n');
                    if let Some(first) = lines.next() {
                        at = kit.text(at, first);
                    }
                    for line in lines {
                        at = egui::pos2(corner.x, at.y + kit::ROW);
                        at = kit.text(at, line);
                    }
                    continue;
                }
                Piece::Page(words, _) | Piece::Mail(words, _) => kit.link(at, words),
            };
            at = words;
            if !clicked {
                continue;
            }
            match piece {
                Piece::Page(_, address) => browse(ctx, &address),
                Piece::Mail(_, address) => {
                    ctx.copy_text(address);
                    self.dialog = Some(Dialog::Message {
                        title: TITLE,
                        text: "The address is in the clipboard.".into(),
                    });
                }
                Piece::Text(_) => {}
            }
        }
        // The two pictures are links of the mod's author.
        let mut picture = |at, picture: &Option<Picture>, address: [&str; 2]| {
            if let Some(picture) = picture
                && kit.picture(at, picture, address[0])
            {
                browse(ctx, address[usize::from(self.words.russian())]);
            }
        };
        picture(
            place(9, 126, 177, 63),
            &self.pictures.expansion,
            [
                "http://heroescommunity.com/viewthread.php3?TID=39830",
                "http://vk.com/h3hota",
            ],
        );
        picture(
            place(249, 126, 141, 63),
            &self.pictures.other_project,
            [
                "https://sites.google.com/site/mmdoc4ever/home",
                "https://sites.google.com/site/mmdoc4ever/rus/home",
            ],
        );
        if self.pictures.other_project.is_some() {
            let text = self.words.get("IDC_LNK_MMDOC", "Another project:");
            kit.note(place(249, 108, 147, 18), &text, egui::Color32::BLACK);
        }
    }

    /// Dialog 1065.
    fn uninstall_page(&mut self, kit: &mut Kit) {
        kit.button(
            place(111, 64, 189, 15),
            &self.words.get("IDC_BTN_ROLLBACK", "Undo update"),
            Access::Shut(NO_UPDATES),
        );
        kit.button(
            place(110, 90, 189, 14),
            &self.words.get("IDC_BTN_UNINSTALL", "Remove the HD mod"),
            Access::Shut(NOT_OURS),
        );
    }

    /// The window closes. There is none left to say what went wrong in.
    pub fn finish(&mut self) {
        if let Err(problem) = self.write() {
            eprintln!("{problem}");
        }
    }

    pub fn tell(&mut self, problem: String) {
        self.dialog = Some(Dialog::error(problem));
    }
}

/// The controls of the first page when there is no settings file: in their
/// places, empty and shut.
fn empty_page(kit: &mut Kit, words: &Words, reason: &str) {
    let shut = Access::Shut(reason);
    for y in [9, 39, 53, 67, 81] {
        kit.combo(place(87, y, 153, 192), &[], None, shut);
    }
    for (at, key, ours) in [
        (
            place(12, 96, 114, 14),
            "IDC_CHK_SYSCURSORS",
            "Windows cursors",
        ),
        (
            place(12, 111, 114, 14),
            "IDC_CHK_MAXIMIZED",
            "Maximised window",
        ),
        (place(12, 126, 114, 14), "IDC_CHK_FULLSCREEN", "Full screen"),
        (
            place(12, 140, 228, 14),
            "IDC_CHK_MINIMIZE",
            "Minimise a full screen on Alt+Tab",
        ),
        (
            place(12, 161, 231, 15),
            "IDC_CHK_UPDATE",
            "Look for updates at every start",
        ),
        (place(254, 9, 69, 15), "IDC_CHK_IG", "HD+"),
        (place(327, 9, 75, 15), "IDC_CHK_NOCD", "No disc"),
        (
            place(254, 163, 148, 14),
            "IDC_CHK_BATTLE_SAVER",
            "Save before a battle",
        ),
        (
            place(254, 177, 148, 14),
            "IDC_CHK_SAVER",
            "Keep a save of every day",
        ),
    ] {
        kit.check(at, &words.get(key, ours), false, shut);
    }
    kit.list(place(254, 39, 143, 78), &[], None);
    for (at, key, ours) in [
        (place(8, 176, 151, 16), "IDC_BTN_UPDATE", "Update"),
        (place(162, 176, 78, 16), "", "Undo"),
        (place(254, 120, 93, 15), "IDC_BTN_PACK_ADD", "Add"),
        (place(254, 135, 93, 15), "IDC_BTN_PACK_REMOVE", "Remove"),
        (place(352, 120, 47, 15), "IDC_BTN_PACK_UP", "Up"),
        (place(352, 135, 47, 15), "IDC_BTN_PACK_DOWN", "Down"),
    ] {
        kit.button(at, &words.get(key, ours), shut);
    }
    page_labels(kit, words, Renderer::Gdi32);
}

fn page_labels(kit: &mut Kit, words: &Words, renderer: Renderer) {
    let size = if renderer.resizable() {
        ("IDC_S_REZ_2", "Game's size:")
    } else {
        ("IDC_S_REZ", "Display mode:")
    };
    for (at, (key, ours)) in [
        (place(8, 9, 79, 12), ("IDC_S_LANG", "Language:")),
        (place(8, 40, 79, 12), ("IDC_S_COLORMODE", "Shown with:")),
        (place(8, 53, 79, 13), size),
        (place(8, 68, 79, 12), ("IDC_S_FILTER", "Filter:")),
    ] {
        kit.label(at, &words.get(key, ours));
    }
    if renderer.threads() {
        kit.label(
            place(8, 81, 78, 12),
            &words.get("IDC_S_THREADS", "Processors:"),
        );
    }
}

enum Plugins {
    Leave,
    Set(Vec<Vec<u8>>),
    Add,
}

/// The list of packs and its four buttons.
fn plugins(kit: &mut Kit, words: &Words, packs: &[Vec<u8>], chosen: &mut Option<usize>) -> Plugins {
    let page = words.page();
    let names: Vec<_> = packs.iter().map(|pack| page.decode(pack)).collect();
    if let Some(new) = kit.list(place(254, 39, 143, 78), &names, *chosen) {
        *chosen = Some(new);
    }
    let mut button = |at, key, ours| kit.button(at, &words.get(key, ours), Access::Open);
    let add = button(place(254, 120, 93, 15), "IDC_BTN_PACK_ADD", "Add");
    let remove = button(place(254, 135, 93, 15), "IDC_BTN_PACK_REMOVE", "Remove");
    let up = button(place(352, 120, 47, 15), "IDC_BTN_PACK_UP", "Up");
    let down = button(place(352, 135, 47, 15), "IDC_BTN_PACK_DOWN", "Down");
    if add {
        return Plugins::Add;
    }
    let Some(now) = chosen.filter(|now| *now < packs.len()) else {
        return Plugins::Leave;
    };
    let mut packs = packs.to_vec();
    if remove {
        packs.remove(now);
        *chosen = packs.len().checked_sub(1).map(|last| now.min(last));
    } else if up && now > 0 {
        packs.swap(now - 1, now);
        *chosen = Some(now - 1);
    } else if down && now + 1 < packs.len() {
        packs.swap(now, now + 1);
        *chosen = Some(now + 1);
    } else {
        return Plugins::Leave;
    }
    Plugins::Set(packs)
}

/// How a path is picked: a folder, or a file of a kind.
enum Pick {
    Folder,
    File(&'static str, &'static str),
}

/// What became of a path: there, not found, or why it will not do.
type State = Result<Option<PathBuf>, String>;

fn state(state: launch::State) -> State {
    state
        .map(|path| path.map(Path::to_path_buf))
        .map_err(str::to_owned)
}

/// ```text
/// name       [ path                        ] [Browse...]
///            what was found, or what is wrong
/// ```
struct Row<'a> {
    name: &'static str,
    pick: Pick,
    text: &'a mut String,
    state: State,
    missing: &'static str,
}

impl Row<'_> {
    /// Whether another path stands in the field now.
    fn show(self, kit: &mut Kit, y: i32) -> bool {
        const GOOD: egui::Color32 = egui::Color32::from_gray(110);
        kit.label(place(9, y, 90, 13), self.name);
        let field = kit.field(place(100, y, 244, 13), self.text, "found automatically");
        let mut done = field.lost_focus();
        if kit.button(place(348, y - 1, 52, 15), "Browse...", Access::Open) {
            let mut picker = rfd::FileDialog::new().set_title(self.name);
            let now = Path::new(self.text.as_str());
            if let Some(folder) = now.ancestors().find(|path| path.is_dir()) {
                picker = picker.set_directory(folder);
            }
            let picked = match self.pick {
                Pick::Folder => picker.pick_folder(),
                Pick::File(_, "") => picker.pick_file(),
                Pick::File(kind, ending) => picker.add_filter(kind, &[ending, "EXE"]).pick_file(),
            };
            if let Some(path) = picked {
                *self.text = path.display().to_string();
                done = true;
            }
        }
        let (words, color) = match self.state {
            Ok(Some(path)) if path == Path::new(self.text.trim()) => ("Found.".into(), GOOD),
            Ok(Some(path)) => (path.display().to_string(), GOOD),
            Ok(None) => (self.missing.to_owned(), kit::ALERT),
            Err(reason) => (reason, kit::ALERT),
        };
        kit.note(place(102, y + 14, 298, 22), &words, color);
        done
    }
}

/// The names of the programs, with a part of the path where two are the same.
fn program_names(programs: &[PathBuf]) -> Vec<String> {
    let name = |path: &PathBuf| {
        let name = path.file_name().unwrap_or_default();
        name.to_string_lossy().into_owned()
    };
    let same = |a: &PathBuf| programs.iter().filter(|b| name(a) == name(b)).count() > 1;
    programs
        .iter()
        .map(|program| {
            if !same(program) {
                return name(program);
            }
            let folder = program.parent().unwrap_or(Path::new(""));
            let parts: Vec<_> = folder.iter().map(|part| part.to_string_lossy()).collect();
            let from = parts.len().saturating_sub(3);
            format!("{} ({})", name(program), parts[from..].join("/"))
        })
        .collect()
}

fn save_as(name: &Path, folder: Option<&PathBuf>, kind: &str, ending: &str) -> Option<PathBuf> {
    let mut picker = rfd::FileDialog::new()
        .set_file_name(name.to_string_lossy())
        .add_filter(kind, &[ending]);
    if let Some(folder) = folder {
        picker = picker.set_directory(folder);
    }
    picker.save_file()
}

fn browse(ctx: &Context, address: &str) {
    ctx.open_url(egui::OpenUrl::new_tab(address));
}

/// The monitor's size in pixels.
fn monitor(ctx: &Context) -> Option<Monitor> {
    ctx.input(|i| {
        let size = i.viewport().monitor_size? * i.pixels_per_point;
        Monitor::new(size.x as i32, size.y as i32)
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn programs_of_one_name_are_told_apart() {
        let names = program_names(&[
            "/src/build/src/Game/HEROES3.EXE".into(),
            "/src/build/cxx17/src/Game/HEROES3.EXE".into(),
            "/game/Heroes3_HD.exe".into(),
        ]);
        assert_eq!(
            names,
            [
                "HEROES3.EXE (build/src/Game)",
                "HEROES3.EXE (cxx17/src/Game)",
                "Heroes3_HD.exe"
            ]
        );
    }

    #[test]
    fn an_edited_text_goes_back_to_its_bytes() {
        let mut tweaks = Tweaks::new();
        let page = CodePage::Cyrillic;
        tweaks.load(b"<A> = 1\r\n<B> = \"\xcf\"\r\n", page);
        assert_eq!(tweaks.edited(page), None);
        tweaks.text = tweaks.text.replace('1', "2");
        let bytes = b"<A> = 2\r\n<B> = \"\xcf\"\r\n";
        assert_eq!(tweaks.edited(page).as_deref(), Some(bytes.as_slice()));
        assert_eq!(tweaks.edited(page), None);
        tweaks.words = "b".into();
        tweaks.find();
        assert_eq!(tweaks.mark.found(), Some(kit::Found { from: 9, to: 10 }));
    }
}
