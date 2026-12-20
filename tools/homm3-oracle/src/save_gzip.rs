//! Complete's save writer can reset the running CRC mid-member.

use flate2::{Crc, Decompress, FlushDecompress, Status};
use homm3_archive::gzip::Member;
use homm3_save::SaveGame;

use super::{invalid_data, Result};

fn crc32(bytes: &[u8]) -> u32 {
    let mut crc = Crc::new();
    crc.update(bytes);
    crc.sum()
}

// Require one complete deflate stream. A Read adapter can return EOF for
// truncated input even when the last block never set the end marker.
pub(super) fn inflate(member: Member<'_>) -> Result<Vec<u8>> {
    if let Some((header, stored)) = member.header_crc16() {
        if crc32(header) & 0xffff != u32::from(stored) {
            return Err(invalid_data("save gzip header CRC mismatch"));
        }
    }

    let mut decoder = Decompress::new(false);
    let mut input = member.deflate();
    let mut output = Vec::new();
    loop {
        // Grow with actual output. The trailer's ISIZE is untrusted.
        output.reserve(16 * 1024);
        let before = decoder.total_in();
        let size = output.len();
        let status = decoder.decompress_vec(input, &mut output, FlushDecompress::None)?;
        let consumed = usize::try_from(decoder.total_in() - before)?;
        input = &input[consumed..];
        if decoder.total_out() > u64::from(member.uncompressed_size()) {
            return Err(invalid_data("inflated save exceeds gzip trailer size"));
        }
        if status == Status::StreamEnd {
            break;
        }
        if consumed == 0 && size == output.len() {
            return Err(invalid_data("incomplete save deflate stream"));
        }
    }
    if !input.is_empty() {
        return Err(invalid_data("extra bytes after save deflate stream"));
    }
    if decoder.total_out() != u64::from(member.uncompressed_size()) {
        return Err(invalid_data(
            "inflated save is shorter than gzip trailer size",
        ));
    }
    Ok(output)
}

#[derive(Debug, PartialEq, Eq)]
pub(super) enum Coverage {
    Full,
    RetailTail(usize),
}

pub(super) fn verify(member: Member<'_>, save: &SaveGame<'_>) -> Result<Coverage> {
    if crc32(save.bytes()) == member.crc32() {
        return Ok(Coverage::Full);
    }

    // Only the Win32 save writer's fixed gzip header and the boundaries
    // established by a complete parse qualify for the shorter CRC.
    if member.flags() == 0
        && member.modified_time() == 0
        && member.extra_flags() == 0
        && member.operating_system() == 11
    {
        for tail in save.retail_crc_tails() {
            if crc32(tail) == member.crc32() {
                return Ok(Coverage::RetailTail(tail.len()));
            }
        }
    }
    Err(invalid_data("save gzip CRC mismatch"))
}

#[cfg(test)]
mod tests {
    use super::*;
    use flate2::{write::GzEncoder, Compression, GzBuilder};
    use homm3_save::{HERO_COUNT, HERO_FIXED_SIZE, PLAYER_COUNT, PLAYER_SIZE};
    use std::io::Write;

    // A one-cell map, no starting heroes or custom victory/loss, all
    // variable counts zero. The 20 empty map vectors precede the final
    // short bank count and dword replay count.
    fn save_bytes() -> Vec<u8> {
        const HEADER_AND_WORLD: usize = 1_651; // through the object pools and calendar
        const PLAYERS_AND_TOWNS: usize = PLAYER_COUNT * PLAYER_SIZE + 1;
        const HEROES_AND_FLAGS: usize = HERO_COUNT * (HERO_FIXED_SIZE + 2);
        const GLOBALS_AND_CELL: usize = 17 + 109 + 4 + 2;
        const LIST_COUNTS: usize = 20 * 2 + 2 + 4;
        let length = HEADER_AND_WORLD
            + PLAYERS_AND_TOWNS
            + HEROES_AND_FLAGS
            + GLOBALS_AND_CELL
            + LIST_COUNTS;
        let mut bytes = vec![0; length];
        bytes[..8].copy_from_slice(b"H3SVG\0\0\0");
        bytes[8] = 42;
        bytes[48] = 28;
        bytes[53] = 1;
        for player in bytes[64..128].chunks_exact_mut(8) {
            player[7] = 0xff;
        }
        bytes[128..130].fill(0xff);
        bytes
    }

    fn gzip(bytes: &[u8]) -> Vec<u8> {
        let mut encoder: GzEncoder<Vec<u8>> = GzBuilder::new()
            .operating_system(11)
            .write(Vec::new(), Compression::default());
        encoder.write_all(bytes).unwrap();
        encoder.finish().unwrap()
    }

    fn set_crc(member: &mut [u8], covered: &[u8]) {
        let trailer = member.len() - 8;
        member[trailer..trailer + 4].copy_from_slice(&crc32(covered).to_le_bytes());
    }

    fn check(compressed: &[u8]) -> Result<Coverage> {
        let member = Member::parse(compressed)?;
        let bytes = inflate(member)?;
        verify(member, &SaveGame::parse(&bytes)?)
    }

    #[test]
    fn checks_whole_crc_and_only_attested_empty_vector_boundaries() {
        let save = save_bytes();
        let mut compressed = gzip(&save);
        assert_eq!(check(&compressed).unwrap(), Coverage::Full);
        // A fresh game and a game that retained vector storage.
        for len in [6, 14] {
            set_crc(&mut compressed, &save[save.len() - len..]);
            assert_eq!(check(&compressed).unwrap(), Coverage::RetailTail(len));
        }
        // Empty bank and event counts, a byte inside a count, and a
        // zero word before the map vectors cannot reset the checksum.
        for len in [0, 4, 7, 46] {
            set_crc(&mut compressed, &save[save.len() - len..]);
            assert!(check(&compressed).is_err());
        }
    }

    #[test]
    fn populated_vectors_and_bank_rewards_cannot_start_a_tail() {
        let mut bytes = save_bytes();
        bytes.truncate(bytes.len() - 8);
        bytes.extend_from_slice(&1_i16.to_le_bytes()); // one university
        bytes.extend_from_slice(&[0; 16]);
        bytes.extend_from_slice(&1_i16.to_le_bytes()); // one bank
        bytes.extend_from_slice(&[0; 56 + 28 + 4 + 1]);
        bytes.extend_from_slice(&0_i16.to_le_bytes()); // no artifacts
        bytes.extend_from_slice(&0_i32.to_le_bytes()); // no recorded events
        let mut member = gzip(&bytes);
        let bank_and_events = 2 + 89 + 2 + 4;
        for len in [4, bank_and_events, bank_and_events + 16] {
            set_crc(&mut member, &bytes[bytes.len() - len..]);
            assert!(check(&member).is_err());
        }
        let covered = bank_and_events + 16 + 2;
        set_crc(&mut member, &bytes[bytes.len() - covered..]);
        assert_eq!(check(&member).unwrap(), Coverage::RetailTail(covered));
    }

    #[test]
    fn a_partial_crc_needs_the_complete_writer_and_a_complete_parse() {
        let mut save = save_bytes();
        let mut member = gzip(&save);
        set_crc(&mut member, &save[save.len() - 6..]);
        // Flags, modification time, extra flags, OS.
        for field in [3, 4, 8, 9] {
            let mut other = member.clone();
            other[field] ^= 1;
            assert!(check(&other).is_err());
        }

        save[8] = 41;
        let mut member = gzip(&save);
        assert_eq!(check(&member).unwrap(), Coverage::Full);
        set_crc(&mut member, &save[save.len() - 6..]);
        assert!(check(&member).is_err());

        save[8] = 42;
        save[0] = 0;
        let mut member = gzip(&save);
        set_crc(&mut member, &save[save.len() - 6..]);
        assert!(check(&member).is_err());
    }

    #[test]
    fn rejects_bad_checksums_sizes_extra_members_and_truncated_blocks() {
        let save = save_bytes();
        let good = gzip(&save);
        let trailer = good.len() - 8;
        for index in [trailer, trailer + 4] {
            let mut damaged = good.clone();
            damaged[index] ^= 1;
            assert!(check(&damaged).is_err());
        }
        let mut extra = good.clone();
        extra.insert(trailer, 0);
        assert!(check(&extra).is_err());
        assert!(check(&[good.as_slice(), good.as_slice()].concat()).is_err());
        let mut short = good;
        short.remove(trailer - 1);
        assert!(check(&short).is_err());
    }

    #[test]
    fn optional_header_crc_is_verified() {
        let mut member = gzip(&save_bytes());
        member[3] = 2;
        let checksum = crc32(&member[..10]).to_le_bytes();
        member.splice(10..10, checksum[..2].iter().copied());
        assert_eq!(check(&member).unwrap(), Coverage::Full);
        member[10] ^= 1;
        assert!(check(&member).is_err());
    }
}
