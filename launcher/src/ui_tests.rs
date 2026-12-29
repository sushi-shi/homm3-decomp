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
                ("advanced_classes", 0),
                ("es_custom_primary", 1),
                ("es_third_class", 20),
            ],
        )
    }

    fn with_pack(size: Vec2, scripts: &[(&str, i32)]) -> Self {
        let mut pack = "ERA-LUAU-1 0\n".to_owned();
        let source = "--!strict\nreturn {}\n";
        for (script, value) in scripts {
            pack.push_str(&format!("mod {script} {value} {}\n{source}", source.len()));
        }
        Self::from_pack(size, &pack)
    }

    fn from_pack(size: Vec2, pack: &str) -> Self {
        let tmp = tempfile::tempdir().unwrap();
        let root = tmp.path();
        std::fs::write(root.join("era.pack"), pack).unwrap();
        let store = Storage::at(root.join("settings")).unwrap();
        let discovery = launch::Discovery {
            games: vec![root.into()],
            assets: vec![],
        };
        let app = Launcher::load(store, discovery).unwrap();
        let ctx = Context::default();
        theme::set_up(&ctx, None);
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

    fn visible_center(frame: &egui::FullOutput, label: &str) -> Option<Pos2> {
        frame.shapes.iter().find_map(|s| {
            let Shape::Text(text) = &s.shape else {
                return None;
            };
            // Centered labels use the center of the line as their origin.
            let bounds = text.galley.rect.translate(text.pos.to_vec2());
            (text.galley.text() == label && s.clip_rect.contains_rect(bounds))
                .then_some(bounds.center())
        })
    }

    fn scroll_settings(&mut self, mut unseen: Vec<&str>) {
        // +---------+---------+
        // | library | options |
        // |         |    @    |  Wheel events go to the right pane.
        // +---------+---------+
        let pointer = Pos2::new(self.size.x * 0.75, self.size.y * 0.6);
        for _ in 0..20 {
            let frame = self.frame(vec![
                Event::PointerMoved(pointer),
                Event::MouseWheel {
                    unit: egui::MouseWheelUnit::Point,
                    delta: vec2(0.0, -80.0),
                    modifiers: Modifiers::NONE,
                },
            ]);
            unseen.retain(|label| Window::visible_center(&frame, label).is_none());
        }
        assert!(unseen.is_empty(), "Unreachable controls: {unseen:?}");
    }

    fn click(&mut self, label: &str) {
        self.frame(vec![]);
        let frame = self.frame(vec![]);
        let pos = Self::visible_center(&frame, label)
            .unwrap_or_else(|| panic!("Missing visible control {label:?}"));
        self.click_at(pos);
    }

    fn click_at(&mut self, pos: Pos2) {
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

#[cfg(not(windows))]
#[test]
fn installation_applies_and_undoes_wine_display_changes() {
    use profiles::WineDisplay;
    let mut window = Window::new(vec2(1024.0, 640.0));
    window.click("Installation");
    window.click("System / fullscreen");
    assert!(window.app.setup.dirty(&window.app.settings));
    window.click("Undo");
    assert!(!window.app.setup.dirty(&window.app.settings));
    assert_eq!(window.app.settings.wine_display, WineDisplay::Desktop);

    window
        .ctx
        .memory_mut(|m| m.request_focus("wine-runner".into()));
    window.frame(vec![Event::Text("/opt/wine wrapper".into())]);
    window.click("Apply changes");
    let stored = window.app.store.load().unwrap();
    assert_eq!(stored.wine, std::path::Path::new("/opt/wine wrapper"));
    assert_eq!(stored.wine_display, WineDisplay::System);

    window.click("800 × 600 window");
    window.click("Apply changes");
    assert_eq!(
        window.app.store.load().unwrap().wine_display,
        WineDisplay::Desktop
    );
    assert!(!window.app.setup.dirty(&window.app.settings));
}

#[test]
fn installation_applies_and_undoes_wide_battle_panels() {
    use profiles::BattleView;
    let mut window = Window::new(vec2(1104.0, 734.0));
    window.click("Installation");
    window.click("Wide panels (1280 × 720)");
    assert!(window.app.setup.dirty(&window.app.settings));
    window.click("Undo");
    assert!(!window.app.setup.dirty(&window.app.settings));
    assert_eq!(window.app.settings.battle_view, BattleView::Classic);
    window.click("Wide panels (1280 × 720)");
    window.click("Apply changes");
    assert_eq!(
        window.app.store.load().unwrap().battle_view,
        BattleView::Wide
    );
}

#[test]
fn wide_panels_explain_the_queue_archive_and_either_spell_panel_script() {
    use catalog::Asset;
    let mut window = Window::with_pack(
        vec2(1104.0, 734.0),
        &[
            ("quick_savings", 1),
            ("gem_settings", 511),
            ("gem_fixes", 1),
        ],
    );
    let mut profile = window.app.settings.current().clone();
    profile.entries = vec![("quick_savings".into(), 1)];
    assert!(window.app.setup.advice(&profile).is_empty());
    window.click("Installation");
    window.click("Wide panels (1280 × 720)");
    window.click("Apply changes");
    let app = &mut window.app;
    assert!(app.setup.advice(app.settings.current()).is_empty());
    let tips = app.setup.advice(&profile);
    assert_eq!(tips.len(), 2);
    assert!(tips[0].contains("BattleQueue.pac"));
    assert!(tips[1].contains("marked spells"));
    app.setup
        .report
        .installed
        .extend([Asset::BattleQueue, Asset::GemInterface]);
    for id in ["gem_settings", "gem_fixes"] {
        let script = app.setup.catalog.get(id).unwrap();
        profile.entries = vec![(id.into(), script.default)];
        assert!(app.setup.advice(&profile).is_empty());
    }
}

#[test]
fn profile_information_shortcut_respects_modal_focus() {
    let mut window = Window::new(vec2(830.0, 560.0));
    window.frame(vec![]);
    window.key(Key::I, Modifiers::ALT);
    assert_eq!(window.app.topic, play::Topic::Hidden);
    window.key(Key::I, Modifiers::ALT);
    assert_eq!(window.app.topic, play::Topic::Overview);
    window.click("Duplicate");
    window.key(Key::I, Modifiers::ALT);
    assert_eq!(window.app.topic, play::Topic::Overview);
    window.key(Key::Escape, Modifiers::NONE);
    assert!(window.app.dialog.is_none());
}

#[test]
fn game_screen_tabs_keep_the_selected_profile_and_report_missing_files() {
    for size in [vec2(830.0, 560.0), vec2(1104.0, 734.0)] {
        let mut window = Window::new(size);
        assert_eq!(window.app.page, Page::Game);
        window.click("Advanced Classes");
        let profile = window.app.settings.clone();
        for (button, topic) in [
            ("Load order", play::Topic::Order),
            ("Save games", play::Topic::Saves),
            ("File check", play::Topic::Files),
        ] {
            window.click(button);
            assert_eq!(window.app.topic, topic);
        }
        // The icon-only toggle is centered 77.5 points from the right edge.
        for topic in [play::Topic::Hidden, play::Topic::Overview] {
            window.click_at(Pos2::new(size.x - 77.5, 134.0));
            assert_eq!(window.app.topic, topic);
        }
        window.click("Mod Manager");
        assert_eq!(window.app.page, Page::Scripts);
        window.click("Home");
        window.click("Profiles");
        assert_eq!(window.app.page, Page::Profiles);
        window.click("Home");
        window.click("Play");
        assert!(window.app.game.is_none());
        window.click("Choose game folders");
        assert_eq!(window.app.page, Page::Installation);
        assert_eq!(window.app.store.load().unwrap(), profile);
    }
}

#[test]
fn released_card_restores_defaults_without_replacing_a_game_edited_profile() {
    use catalog::{Asset, Preset};
    let mut window = Window::new(vec2(1104.0, 734.0));
    window.app.setup.catalog = catalog::source_catalog();
    let released = window.app.setup.catalog.preset(Preset::Released).unwrap();
    window.app.command(Action::Open(Page::Profiles)).unwrap();
    window.click("As released");
    let profile = window.app.settings.current();
    assert_eq!(profile.entries, released);
    let config = window
        .app
        .setup
        .catalog
        .config(&released, &Asset::ALL)
        .unwrap();
    window.app.store.prepare(profile, &config).unwrap();
    let original = window.app.store.profile_dir(profile);
    let file = original.join("era.cfg");

    // Change only the arrow tower experience flag and retain all other
    // profile values, including zero and the hero window cups flag.
    let text = std::fs::read_to_string(&file)
        .unwrap()
        .replace("wog_options 3638", "wog_options 3636");
    std::fs::write(&file, &text).unwrap();
    window.click("Scripts");
    assert!(matches!(window.app.dialog, Some(Dialog::Notice(_))));
    window.key(Key::Escape, Modifiers::NONE);
    let edited = window.app.settings.current().clone();
    assert!(edited.entries.contains(&("wog_options".into(), 3636)));
    assert!(edited.entries.contains(&("es_battle_experience".into(), 0)));

    window.app.command(Action::Open(Page::Profiles)).unwrap();
    window.click("As released");
    let saved = window.app.store.load().unwrap();
    assert_eq!(saved.current().entries, released);
    assert_ne!(window.app.store.profile_dir(saved.current()), original);
    assert!(saved.profiles().contains(&edited));
    assert_eq!(std::fs::read_to_string(file).unwrap(), text);
}

#[test]
fn clicking_the_current_preset_keeps_the_copied_save_folder() {
    let mut window = Window::new(vec2(830.0, 560.0));
    window.click("Advanced Classes");
    window.click("Duplicate");
    window.frame(vec![Event::Text("Practice".into())]);
    window.key(Key::Enter, Modifiers::NONE);
    let copy = window.app.settings.current().clone();
    assert_eq!(copy.name, "Practice");
    window.click("Scripts");
    window.click("Advanced Classes");
    assert_eq!(window.app.page, Page::Game);
    assert_eq!(window.app.store.load().unwrap().current(), &copy);
    window.click("Rename");
    window.key(Key::Escape, Modifiers::NONE);
    assert!(window.app.dialog.is_none());
    assert_eq!(window.app.settings.current(), &copy);
}

#[test]
fn game_screen_menu_switches_pages_and_preserves_a_custom_selection() {
    let mut window = Window::new(vec2(1104.0, 734.0));
    window
        .app
        .replace_entries(vec![("es_hero_limit".to_owned(), 5)])
        .unwrap();
    let profile = window.app.settings.clone();
    assert_eq!(
        home::active_preset(&window.app.setup.catalog, profile.current()),
        None
    );
    window.click("Menu  ≡");
    window.click("Script options");
    assert_eq!(window.app.page, Page::Scripts);
    window.click("Home");
    assert_eq!(window.app.page, Page::Game);
    assert_eq!(window.app.settings, profile);
}

#[test]
fn play_reports_new_game_settings_before_launching_or_overwriting_them() {
    let mut window = Window::new(vec2(1024.0, 640.0));
    let app = &mut window.app;
    let script = |n| vec![("es_hero_limit".to_owned(), n)];
    app.replace_entries(script(5)).unwrap();
    let profile = app.settings.current();
    app.store.prepare(profile, "es_hero_limit 5\n").unwrap();
    let dir = app.store.profile_dir(profile);
    let path = dir.join("era.cfg");
    let changed = std::fs::read_to_string(&path)
        .unwrap()
        .replace("es_hero_limit 5", "es_hero_limit 6");
    std::fs::write(dir.join("playing.lock"), []).unwrap();
    assert!(app.replace_entries(script(7)).is_err());
    std::fs::write(&path, &changed).unwrap();
    std::fs::remove_file(dir.join("playing.lock")).unwrap();
    assert!(app.replace_entries(script(7)).is_err());
    assert_eq!(app.settings.current().entries, script(5));
    app.play().unwrap();
    assert!(matches!(app.dialog, Some(Dialog::Notice(_))));
    assert!(app.game.is_none());
    assert_eq!(app.settings.current().entries, script(6));
    assert_eq!(app.settings, app.store.load().unwrap());
    assert_eq!(std::fs::read_to_string(path).unwrap(), changed);
}

#[test]
fn scripts_can_import_a_late_game_edit_even_when_play_is_unavailable() {
    let mut window = Window::new(vec2(1024.0, 640.0));
    let app = &mut window.app;
    let script = |n| vec![("es_hero_limit".to_owned(), n)];
    app.replace_entries(script(5)).unwrap();
    let profile = app.settings.current();
    app.store.prepare(profile, "es_hero_limit 5\n").unwrap();
    let file = app.store.profile_dir(profile).join("era.cfg");
    let changed = std::fs::read_to_string(&file)
        .unwrap()
        .replace("es_hero_limit 5", "es_hero_limit 6");
    std::fs::write(&file, changed).unwrap();
    assert!(matches!(
        chrome::Launch::check(&app.settings, &app.setup, None),
        chrome::Launch::Review { .. }
    ));
    window.click("Scripts");
    assert_eq!(window.app.page, Page::Scripts);
    assert!(matches!(window.app.dialog, Some(Dialog::Notice(_))));
    assert_eq!(
        window.app.store.load().unwrap().current().entries,
        script(6)
    );

    // Duplicating the profile must not copy a stale selection either.
    window.app.dialog = None;
    let changed = std::fs::read_to_string(&file)
        .unwrap()
        .replace("es_hero_limit 6", "es_hero_limit 7");
    std::fs::write(&file, changed).unwrap();
    window.app.command(Action::Copy).unwrap();
    assert!(matches!(window.app.dialog, Some(Dialog::Notice(_))));
    assert_eq!(window.app.settings.current().entries, script(7));
    assert_eq!(window.app.settings.profiles().len(), 1);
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
fn banner_orders_can_move_ahead_of_stack_experience() {
    let window = Window::new(vec2(1104.0, 734.0));
    let catalog = &window.app.setup.catalog;
    let entries = catalog.with_enabled(&vec![], "wog_banner_orders").unwrap();
    let editor::Change::Save(next) = editor::Edit::Swap(0).apply(catalog, &entries, &[]).unwrap()
    else {
        panic!("Expected an editable profile order");
    };
    assert_eq!(next[0].0, "wog_banner_orders");
    assert_eq!(next[1].0, "es_battle_experience");
    assert!(catalog.check(&next, &[catalog::Asset::Wog]).is_empty());
}

#[test]
fn cancel_leaves_dependent_load_order_and_settings_intact() {
    let parent = "trainer_tile_hint";
    let addon = "trainer";
    let mut window = Window::with_pack(vec2(1104.0, 734.0), &[(parent, 0), (addon, 1)]);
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
fn load_order_shows_priorities_and_group_edits_ignore_excluded_assets() {
    use editor::{Change, Edit, Review};
    let mut window = Window::with_pack(
        vec2(1104.0, 734.0),
        &[("later", 1), ("early", 1), ("es_buckler", 1)],
    );
    let catalog = &mut window.app.setup.catalog;
    let first = catalog
        .scripts
        .iter_mut()
        .find(|s| s.id == "early")
        .unwrap();
    first.number = 3;
    first.disables.push("es_buckler".into());
    let selected = vec![("later".into(), 1), ("early".into(), 1)];
    let Change::Confirm(Review::Enable { next, skipped, .. }) =
        Edit::EnableGroup("ERA Scripts".into())
            .apply(catalog, &selected, &[])
            .unwrap()
    else {
        panic!("Missing preview");
    };
    assert!(skipped.is_empty());
    assert_eq!(next.len(), 3);
    window.app.replace_entries(next.clone()).unwrap();
    window.click("Load order");
    let frame = window.frame(vec![]);
    for label in ["01   Early", "02   Later", "2 of 3 selected scripts active"] {
        assert!(Window::visible_center(&frame, label).is_some(), "{label}");
    }
    assert_eq!(window.app.settings.current().entries, next);
}

#[test]
fn group_edits_review_missing_archives_and_outside_dependencies() {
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
    assert!(skipped.is_empty());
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
fn map_rule_edits_preserve_unrelated_bits_and_profile_entries() {
    let mut window = Window::with_pack(
        vec2(1104.0, 734.0),
        &[("wog_map_rules", 1 << 22), ("quick_savings", 1)],
    );
    let both = (1 << 21) | (1 << 22);
    let announce = 1 << 23;
    let profile = |value| {
        vec![
            ("quick_savings".to_owned(), 1),
            ("wog_map_rules".to_owned(), value),
        ]
    };
    window.app.replace_entries(profile(both | 5)).unwrap();
    window.click("Scripts");
    window.click("Map rules");
    let stored = |w: &Window| w.app.store.load().unwrap().current().entries.clone();
    assert_eq!(stored(&window), profile(both | 5));
    for (label, expected) in [
        ("Announce rules at map start", both | announce | 5),
        ("Fixed", announce | 5),
        ("Prompt", (1 << 21) | announce | 5),
        ("Select all", ((1 << 22) - 1) | announce),
        ("Clear list", (1 << 21) | announce),
        ("Random pair", (1 << 22) | announce),
    ] {
        window.click(label);
        assert_eq!(stored(&window), profile(expected), "{label}");
    }
}

#[test]
fn map_rules_scroll_to_every_option_in_a_small_window() {
    let mut window = Window::with_pack(vec2(830.0, 560.0), &[("wog_map_rules", 1 << 22)]);
    window.click("Scripts");
    window.key(Key::F, Modifiers::COMMAND);
    window.frame(vec![Event::Text("town gates".into())]);
    window.click("Enable");
    let mut unseen = catalog::map_rules::RULES.to_vec();
    unseen.extend([
        "Fixed",
        "Prompt",
        "Random pair",
        "Announce rules at map start",
        "Select all",
        "Clear list",
        "Reset to default",
    ]);
    window.scroll_settings(unseen);
    window.click("Warlord’s Banners at town gates");
    let stored = window.app.store.load().unwrap();
    assert_eq!(stored.current().entries[0].1, (1 << 22) | (1 << 20));
    window.click("Reset to default");
    assert_eq!(
        window.app.store.load().unwrap().current().entries[0].1,
        1 << 22
    );
}

#[test]
fn artifact_and_spell_bans_scroll_to_the_highest_bit() {
    for (id, default, last, mask) in [
        (
            "wog_artifact_bans",
            0,
            "Disable combination artifact assembly",
            1 << 25,
        ),
        ("wog_spell_bans", 63488, "Heroes’ starting spells", 1 << 15),
    ] {
        let mut window = Window::with_pack(vec2(830.0, 560.0), &[(id, default)]);
        window.click("Scripts");
        window.click("Enable");
        let catalog::Setting::Flags { groups, .. } =
            window.app.setup.catalog.get(id).unwrap().setting
        else {
            panic!("No checkboxes for {id}");
        };
        let labels = groups
            .iter()
            .flat_map(|group| group.values.iter().map(|(_, label)| *label))
            .collect();
        window.scroll_settings(labels);
        window.click(last);
        let saved = window.app.store.load().unwrap();
        assert_eq!(saved.current().entries[0].1, default ^ mask);
    }
}

#[test]
fn spell_selections_leave_sources_alone() {
    let mut window = Window::with_pack(vec2(1104.0, 734.0), &[("wog_spell_bans", 63488)]);
    window.click("Scripts");
    window.click("Enable");
    for (label, expected) in [
        ("Select all", 65535),
        ("Clear list", 63488),
        ("Summon Boat", 63489),
    ] {
        window.click(label);
        assert_eq!(
            window.app.store.load().unwrap().current().entries[0].1,
            expected,
            "{label}"
        );
    }
}

#[test]
fn neutral_towns_allow_repair_and_keep_the_last_faction_checked() {
    let mut window = Window::with_pack(vec2(1104.0, 734.0), &[("wog_neutral_towns", 511)]);
    let imported = vec![("wog_neutral_towns".to_owned(), 0)];
    window.app.replace_entries(imported.clone()).unwrap();
    window.click("Scripts");
    assert_eq!(window.app.store.load().unwrap().current().entries, imported);
    for (label, expected) in [
        ("Castle", 1),
        ("Castle", 1),
        ("Rampart", 3),
        ("Castle", 2),
        ("Select all", 511),
    ] {
        window.click(label);
        assert_eq!(
            window.app.store.load().unwrap().current().entries[0].1,
            expected,
            "{label}"
        );
    }
}

#[test]
fn searching_for_a_setting_finds_its_script_and_preserves_zero() {
    let mut window = Window::with_pack(
        vec2(830.0, 560.0),
        &[("wog_skill_text", 0), ("wog_map_rules", 1 << 22)],
    );
    window.click("Scripts");
    window.key(Key::F, Modifiers::COMMAND);
    window.frame(vec![Event::Text("normal".into())]);
    window.click("Enable");
    for (label, expected) in [("Compact", 1), ("Normal", 0)] {
        window.click(label);
        let saved = window.app.store.load().unwrap();
        assert_eq!(
            saved.current().entries,
            [("wog_skill_text".to_owned(), expected)]
        );
    }
}

#[test]
fn trainer_exposes_tile_settings_and_the_optional_battlefield_editor() {
    let mut window = Window::with_pack(
        vec2(830.0, 560.0),
        &[
            ("trainer", 1),
            ("trainer_tile_hint", 1),
            ("trainer_battlefield", 1),
        ],
    );
    window.click("Scripts");
    window.key(Key::F, Modifiers::COMMAND);
    window.frame(vec![Event::Text("Alt+F2".into())]);
    window.click("Enable");
    window.scroll_settings(vec!["Start on", "Start off", "Battlefield selector"]);
    window.click("Start off");
    let mut profile = vec![
        ("trainer_tile_hint".to_owned(), 0),
        ("trainer".to_owned(), 1),
    ];
    assert_eq!(window.app.store.load().unwrap().current().entries, profile);
    window.click("Battlefield selector");
    profile.push(("trainer_battlefield".to_owned(), 1));
    assert_eq!(window.app.store.load().unwrap().current().entries, profile);
    window.click("Start on");
    profile[0].1 = 1;
    assert_eq!(window.app.store.load().unwrap().current().entries, profile);
}

#[test]
fn custom_training_rates_can_be_enabled_inline_and_preserved_between_levels() {
    let mut window = Window::with_pack(
        vec2(830.0, 560.0),
        &[
            ("es_battle_experience", 1),
            ("wog_ai_experience", 2),
            ("wog_ai_multiplier", 100),
            ("wog_ai_garrison", 10),
            ("wog_ai_base", 50),
            ("wog_human_multiplier", 100),
        ],
    );
    window.click("Scripts");
    window.key(Key::F, Modifiers::COMMAND);
    window.frame(vec![Event::Text("wog_ai_experience".into())]);
    window.click("Enable");
    window.scroll_settings(vec!["Custom"]);
    window.click("Custom");
    window.scroll_settings(vec![
        "AI army rate",
        "AI garrison share",
        "AI base experience",
        "Human army rate",
    ]);
    window.click("Human army rate");
    let stored = window.app.store.load().unwrap();
    assert_eq!(
        stored.current().entries,
        [
            ("es_battle_experience".to_owned(), 1),
            ("wog_ai_experience".to_owned(), 7),
            ("wog_human_multiplier".to_owned(), 100),
        ]
    );

    let mut imported = stored.current().entries.clone();
    imported[1].1 = 3;
    imported[2].1 = 0;
    window.app.replace_entries(imported.clone()).unwrap();
    window.key(Key::F, Modifiers::COMMAND);
    window.key(Key::A, Modifiers::COMMAND);
    window.frame(vec![Event::Text("wog_human_multiplier".into())]);
    assert_eq!(window.app.store.load().unwrap().current().entries, imported);
    window.scroll_settings(vec!["Use Custom training"]);
    window.click("Use Custom training");
    imported[1].1 = 7;
    assert_eq!(window.app.store.load().unwrap().current().entries, imported);
}

#[test]
fn world_settings_share_the_existing_wogify_entry() {
    let mut window = Window::with_pack(vec2(830.0, 560.0), &[("wog_world", 127), ("wogify", 100)]);
    let mut profile = vec![("wogify".to_owned(), 350), ("wog_world".to_owned(), 127)];
    window.app.replace_entries(profile.clone()).unwrap();
    window.click("Scripts");
    window.key(Key::F, Modifiers::COMMAND);
    window.frame(vec![Event::Text("wog_world".into())]);
    window.scroll_settings(vec![
        "Announce map changes",
        "WoGify",
        "Replacement rate (%)",
    ]);
    assert_eq!(window.app.store.load().unwrap().current().entries, profile);
    window.click("WoGify");
    profile.remove(0);
    assert_eq!(window.app.store.load().unwrap().current().entries, profile);
    window.click("WoGify");
    profile.push(("wogify".to_owned(), 100));
    assert_eq!(window.app.store.load().unwrap().current().entries, profile);
}

#[test]
fn script_search_accepts_upstream_names_and_luau_filenames() {
    let ids = [
        ("gem_hints", 1),
        ("gem_town", 1),
        ("gem_fixes", 1),
        ("es_hero_limit", 5),
    ];
    for (query, expected) in [
        ("GEM_EXTRA_HINTS.erm", ids[0]),
        ("gem_town_menu.erm", ids[1]),
        ("gem_fixes.luau", ids[2]),
        ("option 732", ids[3]),
    ] {
        let mut window = Window::with_pack(vec2(830.0, 560.0), &ids);
        window.click("Scripts");
        window.key(Key::F, Modifiers::COMMAND);
        window.frame(vec![Event::Text(query.into())]);
        window.click("Enable");
        let saved = window.app.store.load().unwrap();
        assert_eq!(
            saved.current().entries,
            [(expected.0.to_owned(), expected.1)],
            "{query}"
        );
    }
}

#[test]
fn enhancement_settings_link_only_to_scripts_in_the_pack() {
    let mut window = Window::with_pack(
        vec2(830.0, 560.0),
        &[
            ("gem_settings", 511),
            ("gem_scripts", 1),
            ("gem_spell_research", 1),
            ("gem_hints", 1),
            ("gem_orders", 1),
        ],
    );
    window.click("Scripts");
    window.key(Key::F, Modifiers::COMMAND);
    window.frame(vec![Event::Text("gem_settings.luau".into())]);
    window.click("Enable");
    window.scroll_settings(vec![
        "Map, town and battle shortcuts",
        "Spell research",
        "Group orders",
        "Map and artifact hints",
    ]);
    window.click("Map and artifact hints");
    assert_eq!(
        window.app.store.load().unwrap().current().entries,
        [
            ("gem_settings".to_owned(), 511),
            ("gem_hints".to_owned(), 1)
        ]
    );
}

#[test]
fn game_enhancement_group_preserves_pack_order_and_edits_darkness_radius() {
    let ids = [
        ("gem_darkness", 2),
        ("gem_monoliths", 1),
        ("gem_orders", 1),
        ("gem_settings", 511),
        ("difficulty_ai", 138),
    ];
    let mut window = Window::with_pack(vec2(830.0, 560.0), &ids);
    window.click("Scripts");
    // Filter out script rows with the same label as the group menu item.
    window.key(Key::F, Modifiers::COMMAND);
    window.frame(vec![Event::Text("difficulty_ai".into())]);
    window.click("All groups");
    window.click("Game Enhancement Mod");
    window.click("Clear");
    window.click("Enable group");
    window.click("Enable listed scripts");
    let mut expected = ids[..4]
        .iter()
        .map(|(id, n)| (id.to_string(), *n))
        .collect::<Vec<_>>();
    assert_eq!(window.app.store.load().unwrap().current().entries, expected);
    for value in [255, 0] {
        window.click(&expected[0].1.to_string());
        window.key(Key::A, Modifiers::COMMAND);
        window.frame(vec![Event::Text(value.to_string())]);
        window.key(Key::Enter, Modifiers::NONE);
        expected[0].1 = value;
        assert_eq!(window.app.store.load().unwrap().current().entries, expected);
    }
}

#[test]
fn enhancement_options_scroll_and_link_to_group_orders_in_the_installed_pack() {
    let id = "gem_settings";
    let mut window = Window::with_pack(vec2(830.0, 560.0), &[(id, 511), ("gem_orders", 1)]);
    window.click("Scripts");
    window.key(Key::F, Modifiers::COMMAND);
    window.frame(vec![Event::Text("GEM-Settings".into())]);
    window.click("Enable");
    let catalog::Setting::Flags { groups, .. } = window.app.setup.catalog.get(id).unwrap().setting
    else {
        panic!("Expected enhancement options");
    };
    let labels = groups
        .iter()
        .flat_map(|g| g.values)
        .map(|(_, label)| *label)
        .collect();
    window.scroll_settings(labels);
    window.click("Map object hints · stored but ignored by GEM");
    let mut expected = vec![(id.into(), 255)];
    assert_eq!(window.app.store.load().unwrap().current().entries, expected);
    window.click("Group orders");
    expected.push(("gem_orders".into(), 1));
    assert_eq!(window.app.store.load().unwrap().current().entries, expected);
    window.scroll_settings(vec!["Reset to default"]);
    window.click("Reset to default");
    expected[0].1 = 511;
    assert_eq!(window.app.store.load().unwrap().current().entries, expected);
}

#[test]
fn difficulty_mod_controls_are_searchable_and_reachable_at_minimum_size() {
    let pack = [("difficulty_ai", 138), ("difficulty_guards", 20_979_712)];
    for (id, query, choice, delta, last_bit) in [
        ("difficulty_ai", "payday", "Hard", 1, 1 << 10),
        ("difficulty_guards", "stage 4", "Stage 4", 2 << 13, 1 << 26),
    ] {
        let mut window = Window::with_pack(vec2(830.0, 560.0), &pack);
        let script = window.app.setup.catalog.get(id).unwrap();
        let default = script.default;
        let catalog::Setting::Difficulty { fields, groups } = script.setting else {
            panic!("Expected Difficulty Mod controls");
        };
        let mut labels: Vec<_> = fields.iter().map(|field| field.label).collect();
        labels.extend(
            groups
                .iter()
                .flat_map(|g| g.values)
                .map(|(_, label)| *label),
        );
        let last = *labels.last().unwrap();
        let check = |w: &Window, value| {
            assert_eq!(
                w.app.store.load().unwrap().current().entries,
                [(id.to_owned(), value)]
            );
        };
        window.click("Scripts");
        window.key(Key::F, Modifiers::COMMAND);
        window.frame(vec![Event::Text(query.into())]);
        window.click("Enable");
        check(&window, default);
        window.click(choice);
        check(&window, default + delta);
        window.scroll_settings(labels);
        window.click(last);
        let mut edited = (default + delta) | last_bit;
        check(&window, edited);
        if id == "difficulty_ai" {
            for (label, bit) in [
                ("Increase starting armies and town recruits", 4),
                ("Scale neutral Commanders to the attacking Commander", 9),
            ] {
                window.click(label);
                edited |= 1 << bit;
                check(&window, edited);
            }
            window.scroll_settings(vec!["Reset to default"]);
        }
        window.click("Reset to default");
        check(&window, default);
    }
}

#[test]
fn difficulty_mod_sliders_edit_display_units_and_preserve_the_other_fields() {
    for (id, initial, display, input, expected) in [
        (
            "difficulty_ai",
            138 | (311 << 11) | (257 << 20),
            "311",
            "511",
            138 | (511 << 11) | (257 << 20),
        ),
        (
            "difficulty_guards",
            20_979_712 | 8,
            "100%",
            "170",
            (17 << 21) | (1 << 13) | 8,
        ),
    ] {
        let mut window = Window::with_pack(vec2(1104.0, 890.0), &[(id, initial)]);
        window.click("Scripts");
        window.click("Enable");
        window.click(display);
        window.key(Key::A, Modifiers::COMMAND);
        window.frame(vec![Event::Text(input.into())]);
        window.key(Key::Enter, Modifiers::NONE);
        assert_eq!(
            window.app.store.load().unwrap().current().entries[0].1,
            expected,
            "{id}"
        );
    }
}

#[test]
fn inspecting_invalid_imported_difficulty_values_keeps_them_until_reset() {
    // Invalid random effects, zero XP and an unknown high bit from another pack.
    let imported = (7 << 15) | (6 << 18) | (1 << 29);
    let id = "difficulty_guards";
    let mut window = Window::with_pack(vec2(830.0, 560.0), &[(id, 20_979_712)]);
    let profile = vec![(id.to_owned(), imported)];
    window.app.replace_entries(profile.clone()).unwrap();
    window.click("Scripts");
    window.scroll_settings(vec![
        "Random buffs per neutral stack",
        "Final battle experience",
    ]);
    assert_eq!(window.app.store.load().unwrap().current().entries, profile);
    window.click("Reset to default");
    assert_eq!(
        window.app.store.load().unwrap().current().entries[0].1,
        20_979_712
    );
}

#[test]
fn difficulty_neutral_controls_round_trip_a_packed_profile() {
    let mut window = Window::with_pack(vec2(830.0, 560.0), &[("difficulty_neutrals", 2)]);
    let options = (10 << 7) | 8 | 32;
    window
        .app
        .replace_entries(vec![("difficulty_neutrals".to_owned(), options | 2)])
        .unwrap();
    window.click("Scripts");
    window.click("Hard");
    window.scroll_settings(vec![
        "Starting Attack and Defense bonus",
        "Apply combat scaling to AI armies",
    ]);
    window.click("Apply combat scaling to AI armies");
    let saved = window.app.store.load().unwrap();
    assert_eq!(saved.current().entries[0].1, options | 3 | 64);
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
fn the_last_script_group_is_visible_at_minimum_size() {
    let mut window = Window::with_pack(
        vec2(830.0, 560.0),
        &[
            ("advanced_classes", 0),
            ("chronicles", 1),
            ("difficulty_ai", 138),
            ("es_hero_limit", 5),
            ("enhanced_henchmen", 1),
            ("gem_darkness", 2),
            ("human_ai", 1),
            ("mixed_neutrals", 1),
            ("trainer", 1),
            ("quick_savings", 1),
            ("wog_banner_orders", 1),
        ],
    );
    window.click("Scripts");
    // Hide the library's group labels so the click can only hit the menu.
    window.key(Key::F, Modifiers::COMMAND);
    window.frame(vec![Event::Text("missing script".into())]);
    window.click("All groups");
    window.click("WoG Scripts");
    window.click("Clear");
    let frame = window.frame(vec![]);
    assert!(Window::visible_center(&frame, "Banner orders").is_some());
}

#[test]
fn profile_menu_fits_four_profiles_and_all_commands() {
    let mut window = Window::new(vec2(830.0, 560.0));
    for name in ["ERA", "WoG", "Fourth profile"] {
        window.app.settings.add(name, Vec::new()).unwrap();
    }
    window.click("Menu  ≡");
    window.frame(vec![]);
    let frame = window.frame(vec![]);
    for label in ["Fourth profile", "Script options", "Exit"] {
        assert!(
            Window::visible_center(&frame, label).is_some(),
            "Clipped {label}"
        );
    }
}

#[test]
fn menu_switches_active_profile_and_saves_opens_its_folder_details() {
    let mut window = Window::new(vec2(1024.0, 640.0));
    window.app.settings.add("Campaign", Vec::new()).unwrap();
    window.app.settings.add("Practice", Vec::new()).unwrap();
    window.click("Menu  ≡");
    window.click("Campaign");
    assert_eq!(window.app.store.load().unwrap().current().name, "Campaign");
    window.click("Saves");
    assert_eq!(window.app.topic, play::Topic::Saves);
    let frame = window.frame(vec![]);
    assert!(Window::visible_center(&frame, "Copy save path").is_some());
}

#[test]
fn script_and_option_labels_share_the_checkbox_gap() {
    // Match the visible square, not the larger hit area. In the library,
    // the square and text have distinct actions. A flag is one control.
    //  [x]  Advanced Classes  | [ ]  Spell Trainer ...
    for size in [vec2(830.0, 560.0), vec2(1024.0, 640.0), vec2(1280.0, 800.0)] {
        let mut window = Window::with_pack(size, &[("advanced_classes", 0)]);
        window.click("Advanced Classes");
        window.click("Mod Manager");
        window.frame(vec![]);
        let frame = window.frame(vec![]);
        let style = window.ctx.style();
        let check_size = Vec2::splat(style.spacing.icon_width);
        for prefix in ["Advanced Classes", "Spell Trainer"] {
            let label = frame
                .shapes
                .iter()
                .find_map(|s| {
                    let Shape::Text(text) = &s.shape else {
                        return None;
                    };
                    let bounds = text.galley.rect.translate(text.pos.to_vec2());
                    let row = if prefix == "Advanced Classes" {
                        text.galley.text() == prefix && bounds.center().x < size.x * 0.5
                    } else {
                        text.galley.text().starts_with(prefix)
                    };
                    (row && bounds.top() > 100.0 && s.clip_rect.contains_rect(bounds))
                        .then_some(bounds)
                })
                .unwrap_or_else(|| panic!("Missing {prefix} at {size:?}"));
            let square = frame
                .shapes
                .iter()
                .find_map(|s| {
                    let Shape::Rect(check) = &s.shape else {
                        return None;
                    };
                    let rect = check.rect;
                    (rect.size() == check_size
                        && rect.right() < label.left()
                        && (rect.center().y - label.center().y).abs() <= 1.0
                        && s.clip_rect.contains_rect(rect))
                    .then_some(rect)
                })
                .unwrap_or_else(|| panic!("No aligned checkbox for {prefix} at {size:?}"));
            let gap = label.left() - square.right();
            assert!((gap - 12.0).abs() <= 1.0, "{prefix} gap {gap} at {size:?}");
        }
    }
}

#[test]
fn installation_actions_stay_visible_at_minimum_size() {
    let mut window = Window::new(vec2(830.0, 560.0));
    window.click("Installation");
    let frame = window.frame(vec![]);
    let centers = ["Apply changes", "Undo", "Scan again"].map(|label| {
        Window::visible_center(&frame, label).unwrap_or_else(|| panic!("Missing {label}"))
    });
    assert!(
        centers
            .windows(2)
            .all(|pair| pair[0].x < pair[1].x && (pair[0].y - pair[1].y).abs() <= 1.0)
    );
}

#[test]
fn advanced_class_options_wrap_and_persist_at_minimum_size() {
    let mut window = Window::with_pack(vec2(830.0, 560.0), &[("advanced_classes", 0)]);
    window.click("Advanced Classes");
    window.click("Mod Manager");
    let stored = |w: &Window| w.app.store.load().unwrap().current().entries[0].1;
    assert_eq!(stored(&window), 0);
    for (label, expected) in [("Select all", 1023), ("Clear list", 0)] {
        window.click(label);
        assert_eq!(stored(&window), expected);
    }
    let script = window.app.setup.catalog.get("advanced_classes").unwrap();
    let catalog::Setting::Flags { groups, .. } = script.setting else {
        panic!("Expected class flags");
    };
    let labels: Vec<_> = groups[0].values.iter().map(|(_, text)| *text).collect();
    let last = *labels.last().unwrap();
    window.scroll_settings(labels);
    window.click(last);
    assert_eq!(stored(&window), 512);
    window.click("Reset to default");
    assert_eq!(stored(&window), 0);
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
    window
        .app
        .setup
        .refresh(&window.app.store, &window.app.settings);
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
#[test]
fn rule_profile_shows_the_new_catalogue_and_omits_order_controls() {
    let header = "ERA-LUAU-2 120\nlib _encounters 1 10\n--!strict\n";
    let mut pack = header.to_string();
    for id in ["project_credit", "careers"] {
        let source = "--!strict\n--@feature {\"description\":\"An installed rule.\",\"group\":\"Heroes\",\"presets\":[\"Era\"]}\nreturn {}";
        pack.push_str(&format!("mod {id} 1 {}\n{source}", source.len()));
    }
    let mut window = Window::from_pack(vec2(940.0, 620.0), &pack);
    window.click("ERA");
    assert_eq!(window.app.settings.current().entries.len(), 2);
    window.click("Rules");
    assert_eq!(window.app.topic, play::Topic::Order);
    window.click("Mod Manager");
    let frame = window.frame(vec![]);
    for label in ["Earlier", "Later"] {
        assert!(Window::visible_center(&frame, label).is_none());
    }
    assert!(Window::visible_center(&frame, "An installed rule.").is_some());
    window.click("Disable");
    assert_eq!(window.app.settings.current().entries.len(), 1);
}
