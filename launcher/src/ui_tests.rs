//! Drive egui itself with keyboard and mouse events on an isolated profile.
//! Find controls by rendered text so the same test works at different sizes.
use super::*;
use egui::{Event, Key, Modifiers, PointerButton, Pos2, RawInput, Rect, Shape, Vec2, vec2};

struct Window {
    app: Launcher,
    ctx: Context,
    size: Vec2,
    _tmp: tempfile::TempDir,
}

impl Window {
    fn new(size: Vec2) -> Self {
        Self::with_pack(
            size,
            &[
                ("es_hero_limit", 5),
                ("es_battle_experience", 1),
                ("wog_banner_orders", 1),
                ("advanced_classes", 1),
                ("es_custom_primary", 1),
                ("es_third_class", 20),
            ],
        )
    }

    fn with_pack(size: Vec2, scripts: &[(&str, i32)]) -> Self {
        let tmp = tempfile::tempdir().unwrap();
        let root = tmp.path();
        let mut pack = "ERA-LUAU-1 0\n".to_owned();
        let source = "--!strict\nreturn {}\n";
        for (script, value) in scripts {
            pack.push_str(&format!("mod {script} {value} {}\n{source}", source.len()));
        }
        std::fs::write(root.join("era.pack"), pack).unwrap();
        let store = Storage::at(root.join("settings")).unwrap();
        let discovery = launch::Discovery {
            games: vec![root.into()],
            assets: vec![],
        };
        let app = Launcher::load(store, discovery).unwrap();
        let ctx = Context::default();
        theme::set_up(&ctx);
        Self {
            app,
            ctx,
            size,
            _tmp: tmp,
        }
    }

    fn frame(&mut self, events: Vec<Event>) -> egui::FullOutput {
        let input = RawInput {
            screen_rect: Some(Rect::from_min_size(Pos2::ZERO, self.size)),
            events,
            ..Default::default()
        };
        self.ctx.run(input, |ctx| {
            let opening = self.app.dialog.is_none();
            self.app.show(ctx).unwrap();
            self.app.modal(ctx, opening);
        })
    }

    fn click(&mut self, label: &str) {
        self.frame(vec![]);
        let frame = self.frame(vec![]);
        let pos = frame
            .shapes
            .iter()
            .find_map(|s| {
                let Shape::Text(text) = &s.shape else {
                    return None;
                };
                let center = text.pos + text.galley.size() * 0.5;
                (text.galley.text() == label && s.clip_rect.contains(center)).then_some(center)
            })
            .unwrap_or_else(|| panic!("Missing visible control {label:?}"));
        for pressed in [true, false] {
            self.frame(vec![
                Event::PointerMoved(pos),
                Event::PointerButton {
                    pos,
                    button: PointerButton::Primary,
                    pressed,
                    modifiers: Modifiers::NONE,
                },
            ]);
        }
    }

    fn key(&mut self, key: Key, modifiers: Modifiers) {
        for pressed in [true, false] {
            self.frame(vec![Event::Key {
                key,
                physical_key: None,
                pressed,
                repeat: false,
                modifiers,
            }]);
        }
    }
}

#[test]
fn duplicate_focus_enter_and_script_edits_persist() {
    for size in [vec2(830.0, 560.0), vec2(1104.0, 734.0)] {
        let mut window = Window::new(size);
        window.click("Duplicate");
        window.frame(vec![Event::Text("Practice".into())]);
        window.key(Key::Enter, Modifiers::NONE);
        assert_eq!(window.app.settings.current().name, "Practice");
        window.click("Scripts");
        window.key(Key::F, Modifiers::COMMAND);
        window.frame(vec![Event::Text("hero limit".into())]);
        window.click("Enable");
        let saved = window.app.store.load().unwrap();
        assert_eq!(saved.current().entries, [("es_hero_limit".to_owned(), 5)]);
        assert!(saved.profiles()[0].entries.is_empty());
        window.click("Disable");
        assert!(
            window
                .app
                .store
                .load()
                .unwrap()
                .current()
                .entries
                .is_empty()
        );
    }
}

#[test]
fn cancel_leaves_dependent_load_order_and_settings_intact() {
    let mut window = Window::new(vec2(1104.0, 734.0));
    let parent = "es_battle_experience";
    let addon = "wog_banner_orders";
    let catalog = &window.app.setup.catalog;
    let mut entries = vec![];
    catalog.enable(&mut entries, addon).unwrap();
    assert_eq!(entries.first().unwrap().0, parent);
    assert!(editor::Edit::Swap(0).apply(catalog, &entries, &[]).is_err());
    let title = catalog.get(parent).unwrap().title.clone();
    window.app.replace_entries(entries.clone()).unwrap();
    window.click("Scripts");
    window.click(&title);
    window.click("Disable");
    assert!(matches!(
        window.app.dialog,
        Some(Dialog::Review(editor::Review::Disable(_)))
    ));
    window.click("Cancel");
    assert_eq!(window.app.store.load().unwrap().current().entries, entries);
    window.click("Disable");
    window.click("Disable all listed");
    assert!(
        window
            .app
            .store
            .load()
            .unwrap()
            .current()
            .entries
            .is_empty()
    );
}

#[test]
fn group_edits_review_missing_archives_conflicts_and_outside_dependencies() {
    use editor::{Change, Edit, Review};
    let window = Window::new(vec2(1104.0, 734.0));
    let c = &window.app.setup.catalog;
    let group = Edit::EnableGroup("WoG Scripts".into());
    let Change::Confirm(Review::Enable { next, skipped, .. }) =
        group.apply(c, &vec![], &[]).unwrap()
    else {
        panic!("Missing preview")
    };
    assert!(next.is_empty());
    assert_eq!(skipped.len(), 1);
    let group = Edit::EnableGroup("WoG Scripts".into());
    let Change::Confirm(Review::Enable { next, skipped, .. }) =
        group.apply(c, &vec![], &[catalog::Asset::Wog]).unwrap()
    else {
        panic!("Missing preview")
    };
    assert_eq!(next.len(), 2);
    assert!(skipped.is_empty());
    let selected = vec![("es_third_class".into(), 33)];
    let Change::Confirm(Review::Enable { next, skipped, .. }) =
        Edit::EnableGroup("ERA Scripts".into())
            .apply(c, &selected, &[])
            .unwrap()
    else {
        panic!("Missing preview")
    };
    assert_eq!(skipped.len(), 1);
    assert_eq!(next[0], selected[0]);
    assert!(c.check(&next, &[]).is_empty());
}

#[test]
fn group_edits_preserve_imported_entries_when_a_prerequisite_is_inserted() {
    use catalog::Asset;
    use editor::{Change, Edit, Review};
    let window = Window::with_pack(
        vec2(1104.0, 734.0),
        &[
            ("es_hero_limit", 5),
            ("wog_commander_class", 1),
            ("wog_commanders", 1),
            ("wog_henchmen", 1),
            ("wog_rampart_dragons", 1),
        ],
    );
    let catalog = &window.app.setup.catalog;
    // The profile predates a prerequisite. Its last script also needs
    // the missing archive, so a positional rollback would silently drop it.
    let imported = vec![
        ("es_hero_limit".to_owned(), 7),
        ("wog_commander_class".to_owned(), 1),
        ("wog_rampart_dragons".to_owned(), 1),
    ];
    let preview = |assets: &[Asset]| {
        let Change::Confirm(Review::Enable { next, skipped, .. }) =
            Edit::EnableGroup("WoG Scripts".into())
                .apply(catalog, &imported, assets)
                .unwrap()
        else {
            panic!("Missing preview")
        };
        (next, skipped)
    };
    let (next, skipped) = preview(&[]);
    let mut expected = imported.clone();
    expected.push(("wog_henchmen".to_owned(), 1));
    assert_eq!(next, expected);
    assert_eq!(skipped.len(), 2);
    assert!(
        skipped
            .iter()
            .all(|message| message.contains(Asset::Wog.title()))
    );

    let (repaired, skipped) = preview(&[Asset::Wog]);
    expected.insert(1, ("wog_commanders".to_owned(), 1));
    assert_eq!(repaired, expected);
    assert!(skipped.is_empty());
    assert!(catalog.check(&repaired, &[Asset::Wog]).is_empty());
}

#[test]
fn inspecting_an_outdated_setting_requires_an_explicit_reset() {
    let mut window = Window::new(vec2(1104.0, 734.0));
    let stale = vec![("es_hero_limit".to_owned(), 42)];
    window.app.replace_entries(stale.clone()).unwrap();
    window.click("Scripts");
    window.key(Key::F, Modifiers::COMMAND);
    window.frame(vec![Event::Text("hero limit".into())]);
    window.frame(vec![]);
    assert_eq!(window.app.store.load().unwrap().current().entries, stale);
    window.click("Reset to default");
    assert_eq!(window.app.store.load().unwrap().current().entries[0].1, 5);
}

#[test]
fn advanced_classes_tracks_the_loaded_pack() {
    let mut window = Window::new(vec2(1104.0, 734.0));
    window.click("Advanced Classes");
    assert_eq!(
        window.app.settings.current().entries[0].0,
        "advanced_classes"
    );
    let file = window.app.setup.report.pack.clone();
    std::fs::remove_file(file).unwrap();
    window.app.setup.refresh(&window.app.settings);
    assert!(
        window
            .app
            .setup
            .catalog
            .preset(catalog::Preset::AdvancedClasses)
            .is_err()
    );
    assert_eq!(window.app.store.load().unwrap(), window.app.settings);
}
