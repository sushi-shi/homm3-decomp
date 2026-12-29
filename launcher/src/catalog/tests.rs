use super::*;
use std::fs;
use std::process::Command;

const ASSETS: [Asset; Asset::ALL.len()] = Asset::ALL;
const HEADER: &str = "ERA-LUAU-2 2147483648\nlib _encounters 1 10\n--!strict\n";

fn module(id: &str, body: &str) -> String {
    format!("mod {id} 1 {}\n{body}", body.len())
}

fn source() -> &'static str {
    "--!strict\r\n--@feature {\"group\":\"Heroes\",\"description\":\"Château\",\"presets\":[\"Era\"]}\r\nmod impostor 1 9\n--!strict"
}

#[test]
fn byte_counted_pack_hides_libraries_and_canonicalizes_selection() {
    let pack = format!(
        "{HEADER}lib support 1 10\n--!strict\n{}{}",
        module("third_party", source()),
        module("hero_limit", source())
    );
    let c = pack::parse(pack.as_bytes()).unwrap();
    assert_eq!(c.schema, 2147483648);
    assert_eq!(c.scripts.len(), 2);
    assert_eq!(c.scripts[0].id, "hero_limit");
    assert_eq!(c.scripts[1].description, "Château");
    let mut profile = Selection::new();
    c.enable(&mut profile, "third_party").unwrap();
    c.enable(&mut profile, "hero_limit").unwrap();
    assert!(c.enable(&mut profile, "support").is_err());
    assert!(c.enable(&mut profile, "missing").is_err());
    assert_eq!(c.preset(Preset::Era).unwrap(), profile);
    assert_eq!(
        c.config(&profile, &[]).unwrap(),
        "hero_limit 1\nthird_party 1\n"
    );
    profile.insert("unknown".into());
    assert!(c.config(&profile, &[]).is_err());
}

#[test]
fn malformed_rules_and_disallowed_preset_names_are_rejected() {
    for body in [
        source().replace("--!strict", "--!strictly"),
        source().replace("Era", "Vanilla"),
        source().replace("Era", "Released"),
        source().replace("Era", "Era\",\"Era"),
        source().replace("Heroes", ""),
        source().replace("Heroes", "broken\0"),
        source().replace("Heroes", &"G".repeat(49)),
        source().replace("Heroes", " Heroes"),
    ] {
        let bytes = format!("{HEADER}{}", module("first", &body));
        assert!(pack::parse(bytes.as_bytes()).is_err(), "{body:?}");
    }
}

#[test]
fn invalid_index_and_truncations_are_rejected() {
    let valid = format!("{HEADER}{}", module("first", source()));
    for n in 0..valid.len() {
        assert!(
            pack::parse(&valid.as_bytes()[..n]).is_err(),
            "truncation at {n}"
        );
    }
    for bad in [
        "lib first 1 10\n--!strict\n",
        "mod x 1 0\n",
        "mod x 1 1048577\n",
        "mod x 2147483648 10\n--!strict\n",
        "mod x -2147483649 10\n--!strict\n",
        "mod x 1 10 extra\n--!strict\n",
        "script x 1 10\n--!strict\n",
        "mod ../x 1 10\n--!strict\n",
        "mod X 1 10\n--!strict\n",
        "mod 2x 1 10\n--!strict\n",
        "mod contracts 1 10\n--!strict\n",
        "mod x 1 11\n--!strict\n",
        "mod x 1 9\nreturn {}",
    ] {
        assert!(
            pack::parse(format!("{valid}{bad}").as_bytes()).is_err(),
            "{bad}"
        );
    }
    let records = valid.split_once('\n').unwrap().1;
    for header in [
        "",
        "ERA-LUAU-1 42\n",
        "ERA-LUAU-2 -1\n",
        "ERA-LUAU-2 042\n",
        "ERA-LUAU-2 4294967296\n",
        "ERA-LUAU-2 42\r\n",
    ] {
        assert!(
            pack::parse(format!("{header}{records}").as_bytes()).is_err(),
            "{header:?}"
        );
    }
}

#[test]
fn rule_metadata_comes_only_from_the_counted_rows() {
    let feature = |id, preset, media: &str| {
        let header = format!(
            "--!strict\n--@feature {{\"group\":\"Treasury\",\"description\":\"Prêt\",\"presets\":[\"{preset}\"],\"exclusive\":\"lender\"{media}}}\n"
        );
        module(id, &(header + "return { /* never evaluated here */ }"))
    };
    let head = "ERA-LUAU-2 245\nlib _encounters 1 10\n--!strict\n";
    let market = feature("market_loans", "Era", "");
    let project = feature("project_credit", "WoG", ",\"media\":\"wog\"");
    let pack = format!("{head}{project}{market}");
    let c = pack::parse(pack.as_bytes()).unwrap();
    assert_eq!(c.scripts.len(), 2);
    assert_eq!(c.scripts[0].title, "Market Loans");
    assert_eq!(c.scripts[0].description, "Prêt");
    let mut profile = c.preset(Preset::Era).unwrap();
    assert_eq!(c.config(&profile, &[]).unwrap(), "market_loans 1\n");
    let before = profile.clone();
    assert!(
        c.enable(&mut profile, "project_credit")
            .unwrap_err()
            .contains("lender")
    );
    assert_eq!(profile, before);
    let alternative = c.preset(Preset::WoG).unwrap();
    assert!(c.config(&alternative, &[]).is_err());
    assert_eq!(
        c.config(&alternative, &ASSETS).unwrap(),
        "project_credit 1\n"
    );
    assert!(c.config(&(&before | &alternative), &ASSETS).is_err());
    assert!(c.preset(Preset::AdvancedClasses).is_err());
    assert!(
        pack::parse(
            pack.replace("mod market_loans 1", "mod market_loans 0")
                .as_bytes()
        )
        .is_err()
    );
    assert!(pack::parse(pack.replace("_encounters", "other").as_bytes()).is_err());
    assert!(pack::parse(pack.replace("--@feature", "--@unknown").as_bytes()).is_err());
    assert!(pack::parse(&pack.as_bytes()[..pack.len() - 1]).is_err());
}

#[test]
#[ignore = "Requires era.pack generated from the current Luau sources"]
fn installed_pack_matches_checked_in_catalog() {
    let pack = Path::new(env!("CARGO_MANIFEST_DIR")).join("../build/src/Game/era.pack");
    let installed = Catalog::read(&pack).unwrap();
    let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("../era/rules");
    let mut contents = BTreeMap::new();
    for folder in fs::read_dir(&root).unwrap() {
        let folder = folder.unwrap().path();
        if !folder.is_dir() || folder.ends_with("api") {
            continue;
        }
        for entry in fs::read_dir(folder).unwrap() {
            let path = entry.unwrap().path();
            if path.extension().is_some_and(|ext| ext == "json") {
                let rows: BTreeMap<String, serde_json::Value> =
                    serde_json::from_slice(&fs::read(path).unwrap()).unwrap();
                contents.extend(rows);
            }
        }
    }
    assert_eq!(contents.len(), installed.scripts.len());
    for script in &installed.scripts {
        assert_eq!(script.description, contents[&script.id]["description"]);
        let mut selected = Selection::new();
        installed.enable(&mut selected, &script.id).unwrap();
        assert!(installed.check(&selected, &ASSETS).is_empty());
    }
    let selections: BTreeMap<Preset, Vec<String>> =
        serde_json::from_slice(&fs::read(root.join("profiles.json")).unwrap()).unwrap();
    for (preset, ids) in selections {
        let from_pack = installed.preset(preset).unwrap();
        assert_eq!(from_pack, ids.into_iter().collect());
    }
}

#[test]
#[ignore = "Requires a pack and the matching EraLink build"]
fn runtime_accepts_profiles_from_the_installed_pack() {
    let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("../build");
    let pack = root.join("src/Game/era.pack");
    let c = Catalog::read(&pack).unwrap();
    let linker = root
        .join("runtime")
        .join(format!("EraLink{}", std::env::consts::EXE_SUFFIX));
    let presets = Preset::ALL.into_iter().map(|p| c.preset(p).unwrap());
    let singles = c.scripts.iter().map(|s| Selection::from([s.id.clone()]));
    for entries in presets.chain(singles) {
        let config = c.config(&entries, &ASSETS).unwrap();
        let status = Command::new(&linker)
            .arg(&pack)
            .arg(&config)
            .status()
            .unwrap();
        assert!(status.success(), "Rejected profile {config}");
    }
}
