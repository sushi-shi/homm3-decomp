//! Raw definitions extracted from the canonical C++ sources.
//!
//! Values in this module have not been parsed into Rust generation domains.
//! In particular, integer aliases for C enums may contain invalid values.

#![forbid(unsafe_code)]
#![allow(non_camel_case_types, non_snake_case, non_upper_case_globals)]
#![allow(missing_docs, clippy::all, clippy::pedantic)]

include!(concat!(env!("OUT_DIR"), "/bindings.rs"));
include!(concat!(env!("OUT_DIR"), "/tables.rs"));

// The first town omitted in Restoration of Erathia is Conflux.
// Keep the generator API aliases on the Rust side.
pub use {eTownConflux as TOWN_TYPE_ROE_COUNT, kNumTownTypes as TOWN_TYPE_COUNT};

// Keep the generator API names for the counts now shared with the game.
pub use {
    ECreatureGenerator1TypeCount as ERmgDwellingSubtypeCounts,
    CREATURE_GENERATOR_1_TYPE_COUNT as RMG_DWELLING_SUBTYPE_COUNT,
    ROE_CREATURE_GENERATOR_1_TYPE_COUNT as RMG_ROE_DWELLING_SUBTYPE_COUNT,
};

// Public names used before the native line-shape spellings were recovered.
pub use {
    eLS_e as LINE_END_E, kNumLineShapes as LINE_PATTERN_COUNT, TLineShape as ERmgLinePattern,
};

#[cfg(test)]
mod tests {
    #[test]
    fn dwelling_counts_select_the_whole_table_or_its_original_prefix() {
        let all: super::ERmgDwellingSubtypeCounts = super::RMG_DWELLING_SUBTYPE_COUNT;
        assert_eq!(
            usize::try_from(all).unwrap(),
            super::DWELLING_CREATURES.len()
        );
        assert_eq!(super::RMG_ROE_DWELLING_SUBTYPE_COUNT, 58);
    }

    #[test]
    fn request_matches_the_oracle_wire_record() {
        assert_eq!(std::mem::size_of::<super::type_map_generator>(), 80);
        assert_eq!(std::mem::align_of::<super::type_map_generator>(), 4);
        assert_eq!(
            std::mem::offset_of!(super::type_map_generator, m_townChoices),
            8
        );
        assert_eq!(std::mem::offset_of!(super::type_map_generator, m_width), 40);
        assert_eq!(
            std::mem::offset_of!(super::type_map_generator, m_mapVersion),
            76
        );
    }
}
