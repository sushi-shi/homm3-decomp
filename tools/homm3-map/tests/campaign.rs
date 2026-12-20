//! Generated H3C header fixtures.

use homm3_map::campaign::{Campaign, StartOptions, Version};

fn push_string(bytes: &mut Vec<u8>, value: &[u8]) {
    bytes.extend_from_slice(&i32::try_from(value.len()).unwrap().to_le_bytes());
    bytes.extend_from_slice(value);
}

fn push_scenario(
    bytes: &mut Vec<u8>,
    version: Version,
    name: &[u8],
    size: u32,
    start: StartOptions,
) {
    push_string(bytes, name);
    bytes.extend_from_slice(&size.to_le_bytes());
    bytes.extend_from_slice(&[1, 2, 3]);
    push_string(bytes, b"Region");
    bytes.extend_from_slice(&[0, 0, 0x1f]);
    bytes.extend_from_slice(&[0xaa; 19]);
    bytes.extend_from_slice(&[0xbb; 17]);
    if version == Version::ShadowOfDeath {
        bytes.push(0xbb);
    }
    bytes.push(start as u8);
    if start == StartOptions::Bonus {
        bytes.extend_from_slice(&[4, 1, 2, 7]);
    }
}

fn fixture(version: Version, settings: &[u8]) -> Vec<u8> {
    let mut bytes = Vec::new();
    bytes.extend_from_slice(&(version as u32).to_le_bytes());
    bytes.push(1); // retail region map 1 has three regions
    push_string(&mut bytes, b"Campaign");
    push_string(&mut bytes, b"Description");
    bytes.extend_from_slice(settings);
    push_scenario(&mut bytes, version, b"ONE.H3M", 123, StartOptions::None);
    push_scenario(&mut bytes, version, b"", 234, StartOptions::Bonus);
    push_scenario(&mut bytes, version, b"THREE.H3M", 0, StartOptions::None);
    bytes
}

fn legacy_fixture() -> Vec<u8> {
    let mut bytes = Vec::new();
    bytes.extend_from_slice(&(Version::LegacyRestoration as u32).to_le_bytes());
    bytes.push(4); // seven regions, four of them void
    push_string(&mut bytes, b"Campaign");
    push_string(&mut bytes, b"Description");
    for (name, size, prerequisites) in [
        (&b"ONE.H3M"[..], 100u32, 0u8),
        (&b"TWO.H3M"[..], 200, 1),
        (&b"THREE.H3M"[..], 300, 3),
    ] {
        push_string(&mut bytes, name);
        bytes.extend_from_slice(&size.to_le_bytes());
        bytes.push(prerequisites);
    }
    for _ in 0..4 {
        push_string(&mut bytes, b"");
        bytes.extend_from_slice(&0u32.to_le_bytes());
        bytes.push(0);
    }
    bytes.extend_from_slice(b"TAIL");
    bytes
}

#[test]
fn parses_scenario_records_and_typed_bonus_extents() {
    let bytes = fixture(Version::ShadowOfDeath, &[1, 34]);
    let campaign = Campaign::parse(&bytes).unwrap();
    assert_eq!(campaign.scenario_count(), 3);
    assert_eq!(campaign.embedded_map_count(), 2);
    assert_eq!(campaign.scenario(0).unwrap().map_name.bytes(), b"ONE.H3M");
    assert_eq!(campaign.scenario(1).unwrap().bonus_count, 1);
    assert!(campaign.trailing().is_empty());
}

#[test]
fn region_membership_uses_the_positive_signed_size() {
    let bytes = fixture(Version::ShadowOfDeath, &[1, 34]);
    let campaign = Campaign::parse(&bytes).unwrap();
    // The unnamed second region has data. The named third region has none.
    assert!(campaign.scenario(1).unwrap().is_not_void());
    assert!(!campaign.scenario(2).unwrap().is_not_void());
    let mut region = campaign.scenario(0).unwrap();
    region.packed_map_size = 0x7fff_ffff;
    assert!(region.is_not_void());
    region.packed_map_size = 0x8000_0000;
    assert!(!region.is_not_void());
}

#[test]
fn restoration_stores_difficulty_and_uses_the_default_music() {
    for flag in [0, 1] {
        let bytes = fixture(Version::Restoration, &[flag]);
        let campaign = Campaign::parse(&bytes).unwrap();
        assert_eq!(campaign.variable_difficulty, flag != 0);
        assert_eq!(campaign.music, 37);
        assert_eq!(campaign.scenario(0).unwrap().map_name.bytes(), b"ONE.H3M");
        assert!(campaign.trailing().is_empty());
    }
}

#[test]
fn expansions_store_both_settings() {
    for version in [Version::ArmageddonsBlade, Version::ShadowOfDeath] {
        let bytes = fixture(version, &[1, 34]);
        let campaign = Campaign::parse(&bytes).unwrap();
        assert!(campaign.variable_difficulty);
        assert_eq!(campaign.music, 34);
        assert!(campaign.trailing().is_empty());
    }
}

#[test]
fn rejects_every_truncated_campaign_prefix() {
    for (version, settings) in [
        (Version::Restoration, &[1][..]),
        (Version::ArmageddonsBlade, &[1, 34]),
        (Version::ShadowOfDeath, &[1, 34]),
    ] {
        let bytes = fixture(version, settings);
        for end in 0..bytes.len() {
            assert!(
                Campaign::parse(&bytes[..end]).is_err(),
                "accepted {version:?} at {end:#x}"
            );
        }
    }
}

#[test]
fn parses_original_restoration_compact_scenarios() {
    let bytes = legacy_fixture();
    let campaign = Campaign::parse(&bytes).unwrap();
    assert_eq!(campaign.version, Version::LegacyRestoration);
    assert!(!campaign.variable_difficulty);
    assert_eq!(campaign.music, 0);
    assert_eq!(campaign.scenario_count(), 7);
    assert_eq!(campaign.embedded_map_count(), 3);
    assert_eq!(campaign.scenario(2).unwrap().prerequisites, 3);
    assert_eq!(campaign.scenario(2).unwrap().packed_map_size, 300);
    assert_eq!(campaign.scenario(3).unwrap().packed_map_size, 0);
    assert_eq!(campaign.trailing(), b"TAIL");
}

#[test]
fn rejects_every_truncated_original_restoration_header() {
    let bytes = legacy_fixture();
    let header_len = bytes.len() - b"TAIL".len();
    for end in 0..header_len {
        assert!(Campaign::parse(&bytes[..end]).is_err(), "accepted {end:#x}");
    }
}
