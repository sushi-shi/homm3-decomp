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
        let mut pack = "ERA-LUAU-2 0\nlib _encounters 1 10\n--!strict\n".to_owned();
        for (id, group, presets, options) in [
            ("hero_limit", "Scenario", r#""Era""#, ""),
            ("quick_savings", "Controls", r#""Era""#, ""),
            ("spell_bar", "GEM", "", ""),
            ("gem_fixes", "GEM", "", ""),
            (
                "advanced_classes",
                "Classes",
                r#""AdvancedClasses""#,
                r#","media":"wog""#,
            ),
            (
                "stack_experience",
                "WoG Rules",
                r#""WoG""#,
                r#","media":"wog""#,
            ),
            ("market_loans", "Treasury", "", r#","exclusive":"lender""#),
            ("project_credit", "Treasury", "", r#","exclusive":"lender""#),
        ] {
            let source = format!(
                "--!strict\n--@feature {{\"group\":\"{group}\",\"description\":\"An installed rule for {id}.\",\"presets\":[{presets}]{options}}}\nreturn {{}}"
            );
            pack.push_str(&format!("mod {id} 1 {}\n{source}", source.len()));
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
fn wide_panels_explain_the_queue_archive_and_spell_bar() {
    use catalog::Asset;
    let mut window = Window::new(vec2(1104.0, 734.0));
    let mut profile = window.app.settings.current().clone();
    profile.entries = Selection::from(["quick_savings".into()]);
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
    profile.entries = Selection::from(["gem_fixes".into()]);
    assert_eq!(app.setup.advice(&profile).len(), 1);
    profile.entries.insert("spell_bar".into());
    assert!(app.setup.advice(&profile).is_empty());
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
            ("Rules", play::Topic::Rules),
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
fn presets_do_not_overwrite_an_edited_profile() {
    let mut window = Window::new(vec2(1104.0, 734.0));
    window.click("ERA");
    let original = window.app.settings.current().clone();
    window.click("Scripts");
    window.key(Key::F, Modifiers::COMMAND);
    window.frame(vec![Event::Text("hero limit".into())]);
    window.click("Disable");
    let edited = window.app.settings.current().clone();
    assert_eq!(edited.entries, Selection::from(["quick_savings".into()]));
    window.click("ERA");
    let stored = window.app.store.load().unwrap();
    assert_eq!(stored.current().entries, original.entries);
    assert_ne!(
        window.app.store.profile_dir(stored.current()),
        window.app.store.profile_dir(&edited)
    );
    assert!(stored.profiles().contains(&edited));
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
        .replace_entries(Selection::from(["hero_limit".into()]))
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
    let script = |id: &str| Selection::from([id.into()]);
    app.replace_entries(script("hero_limit")).unwrap();
    let profile = app.settings.current();
    app.store.prepare(profile, "hero_limit 1\n").unwrap();
    let dir = app.store.profile_dir(profile);
    let path = dir.join("era.cfg");
    let changed = std::fs::read_to_string(&path)
        .unwrap()
        .replace("hero_limit 1", "quick_savings 1");
    std::fs::write(dir.join("playing.lock"), []).unwrap();
    assert!(app.replace_entries(script("gem_fixes")).is_err());
    std::fs::write(&path, &changed).unwrap();
    std::fs::remove_file(dir.join("playing.lock")).unwrap();
    assert!(app.replace_entries(script("gem_fixes")).is_err());
    assert_eq!(app.settings.current().entries, script("hero_limit"));
    app.play().unwrap();
    assert!(matches!(app.dialog, Some(Dialog::Notice(_))));
    assert!(app.game.is_none());
    assert_eq!(app.settings.current().entries, script("quick_savings"));
    assert_eq!(app.settings, app.store.load().unwrap());
    assert_eq!(std::fs::read_to_string(path).unwrap(), changed);
}

#[test]
fn scripts_can_import_a_late_game_edit_even_when_play_is_unavailable() {
    let mut window = Window::new(vec2(1024.0, 640.0));
    let app = &mut window.app;
    let script = |id: &str| Selection::from([id.into()]);
    app.replace_entries(script("hero_limit")).unwrap();
    let profile = app.settings.current();
    app.store.prepare(profile, "hero_limit 1\n").unwrap();
    let file = app.store.profile_dir(profile).join("era.cfg");
    let changed = std::fs::read_to_string(&file)
        .unwrap()
        .replace("hero_limit 1", "quick_savings 1");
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
        script("quick_savings")
    );

    // Duplicating the profile must not copy a stale selection either.
    window.app.dialog = None;
    let changed = std::fs::read_to_string(&file)
        .unwrap()
        .replace("quick_savings 1", "gem_fixes 1");
    std::fs::write(&file, changed).unwrap();
    window.app.command(Action::Copy).unwrap();
    assert!(matches!(window.app.dialog, Some(Dialog::Notice(_))));
    assert_eq!(window.app.settings.current().entries, script("gem_fixes"));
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
        assert_eq!(
            saved.current().entries,
            Selection::from(["hero_limit".into()])
        );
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
fn group_edits_review_missing_media_and_conflicts_without_replacing_active_rules() {
    use editor::{Change, Edit, Review};
    let window = Window::new(vec2(1104.0, 734.0));
    let c = &window.app.setup.catalog;
    let selected = Selection::from(["project_credit".to_string()]);
    for (group, reason) in [("WoG Rules", "hmm35wog.pac"), ("Treasury", "lender")] {
        let Change::Confirm(Review::Enable { next, skipped, .. }) = Edit::EnableGroup(group.into())
            .apply(c, &selected, &[])
            .unwrap()
        else {
            panic!("Missing preview")
        };
        assert_eq!(next, selected);
        assert_eq!(skipped.len(), 1);
        assert!(skipped[0].contains(reason));
    }
    let Change::Confirm(Review::Enable { next, skipped, .. }) =
        Edit::EnableGroup("WoG Rules".into())
            .apply(c, &selected, &[catalog::Asset::Wog])
            .unwrap()
    else {
        panic!("Missing preview")
    };
    assert!(skipped.is_empty());
    assert_eq!(next.len(), 2);
    let Change::Confirm(Review::Disable(remaining)) = Edit::DisableGroup("WoG Rules".into())
        .apply(c, &next, &[])
        .unwrap()
    else {
        panic!("Missing preview")
    };
    assert_eq!(remaining, selected);
}

#[test]
fn removed_addon_can_be_disabled_from_the_enabled_view() {
    let mut window = Window::new(vec2(1024.0, 640.0));
    window
        .app
        .replace_entries(Selection::from(["retired_rule".into()]))
        .unwrap();
    window.click("Scripts");
    window.click("Enabled (1)");
    window.click("Remove from profile");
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
fn the_last_script_group_is_visible_at_minimum_size() {
    let mut window = Window::new(vec2(830.0, 560.0));
    window.click("Scripts");
    // Hide the library's group labels so the click can only hit the menu.
    window.key(Key::F, Modifiers::COMMAND);
    window.frame(vec![Event::Text("missing script".into())]);
    window.click("All groups");
    window.click("WoG Rules");
    window.click("Clear");
    let frame = window.frame(vec![]);
    assert!(Window::visible_center(&frame, "Stack Experience").is_some());
}

#[test]
fn profile_menu_fits_four_profiles_and_all_commands() {
    let mut window = Window::new(vec2(830.0, 560.0));
    for name in ["ERA", "WoG", "Fourth profile"] {
        window.app.settings.add(name, Selection::new()).unwrap();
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
    window
        .app
        .settings
        .add("Campaign", Selection::new())
        .unwrap();
    window
        .app
        .settings
        .add("Practice", Selection::new())
        .unwrap();
    window.click("Menu  ≡");
    window.click("Campaign");
    assert_eq!(window.app.store.load().unwrap().current().name, "Campaign");
    window.click("Saves");
    assert_eq!(window.app.topic, play::Topic::Saves);
    let frame = window.frame(vec![]);
    assert!(Window::visible_center(&frame, "Copy save path").is_some());
}

#[test]
fn script_labels_align_with_their_checkbox() {
    // The checkbox and label have distinct actions.
    //  [x]  Advanced Classes  | Advanced Classes
    for size in [vec2(830.0, 560.0), vec2(1024.0, 640.0), vec2(1280.0, 800.0)] {
        let mut window = Window::new(size);
        window.click("Advanced Classes");
        window.click("Mod Manager");
        window.frame(vec![]);
        let frame = window.frame(vec![]);
        let style = window.ctx.style();
        let check_size = Vec2::splat(style.spacing.icon_width);
        for prefix in ["Advanced Classes", "Hero Limit"] {
            let label = frame
                .shapes
                .iter()
                .find_map(|s| {
                    let Shape::Text(text) = &s.shape else {
                        return None;
                    };
                    let bounds = text.galley.rect.translate(text.pos.to_vec2());
                    let row = text.galley.text() == prefix && bounds.center().x < size.x * 0.5;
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
    assert_eq!(window.app.topic, play::Topic::Rules);
    window.click("Mod Manager");
    let frame = window.frame(vec![]);
    for label in ["Earlier", "Later"] {
        assert!(Window::visible_center(&frame, label).is_none());
    }
    assert!(Window::visible_center(&frame, "An installed rule.").is_some());
    window.click("Disable");
    assert_eq!(window.app.settings.current().entries.len(), 1);
}
