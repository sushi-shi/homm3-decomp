// The game's zlib 1.1.3 under names of its own. FFmpeg's libraries on the
// Switch bring a current zlib into the same static program, and the two
// define the same functions; on Linux the linker hides the game's instead
// (--exclude-libs in cmake/posix.cmake). Every source of the build includes
// this file ahead of zlib.h, so all of them agree.
#ifndef HOMM3_PLATFORM_SWITCH_ZLIBNAMES_H
#define HOMM3_PLATFORM_SWITCH_ZLIBNAMES_H

#define _dist_code homm3_z__dist_code
#define _length_code homm3_z__length_code
#define _tr_align homm3_z__tr_align
#define _tr_flush_block homm3_z__tr_flush_block
#define _tr_init homm3_z__tr_init
#define _tr_stored_block homm3_z__tr_stored_block
#define _tr_tally homm3_z__tr_tally
#define adler32 homm3_z_adler32
#define compress homm3_z_compress
#define compress2 homm3_z_compress2
#define crc32 homm3_z_crc32
#define deflate homm3_z_deflate
#define deflateCopy homm3_z_deflateCopy
#define deflateEnd homm3_z_deflateEnd
#define deflateInit2_ homm3_z_deflateInit2_
#define deflateInit_ homm3_z_deflateInit_
#define deflateParams homm3_z_deflateParams
#define deflateReset homm3_z_deflateReset
#define deflateSetDictionary homm3_z_deflateSetDictionary
#define deflate_copyright homm3_z_deflate_copyright
#define get_crc_table homm3_z_get_crc_table
#define gzclose homm3_z_gzclose
#define gzdopen homm3_z_gzdopen
#define gzeof homm3_z_gzeof
#define gzerror homm3_z_gzerror
#define gzflush homm3_z_gzflush
#define gzgetc homm3_z_gzgetc
#define gzgets homm3_z_gzgets
#define gzopen homm3_z_gzopen
#define gzprintf homm3_z_gzprintf
#define gzputc homm3_z_gzputc
#define gzputs homm3_z_gzputs
#define gzread homm3_z_gzread
#define gzrewind homm3_z_gzrewind
#define gzseek homm3_z_gzseek
#define gzsetparams homm3_z_gzsetparams
#define gztell homm3_z_gztell
#define gzwrite homm3_z_gzwrite
#define inflate homm3_z_inflate
#define inflateEnd homm3_z_inflateEnd
#define inflateInit2_ homm3_z_inflateInit2_
#define inflateInit_ homm3_z_inflateInit_
#define inflateReset homm3_z_inflateReset
#define inflateSetDictionary homm3_z_inflateSetDictionary
#define inflateSync homm3_z_inflateSync
#define inflateSyncPoint homm3_z_inflateSyncPoint
#define inflate_blocks homm3_z_inflate_blocks
#define inflate_blocks_free homm3_z_inflate_blocks_free
#define inflate_blocks_new homm3_z_inflate_blocks_new
#define inflate_blocks_reset homm3_z_inflate_blocks_reset
#define inflate_blocks_sync_point homm3_z_inflate_blocks_sync_point
#define inflate_codes homm3_z_inflate_codes
#define inflate_codes_free homm3_z_inflate_codes_free
#define inflate_codes_new homm3_z_inflate_codes_new
#define inflate_copyright homm3_z_inflate_copyright
#define inflate_fast homm3_z_inflate_fast
#define inflate_flush homm3_z_inflate_flush
#define inflate_mask homm3_z_inflate_mask
#define inflate_set_dictionary homm3_z_inflate_set_dictionary
#define inflate_trees_bits homm3_z_inflate_trees_bits
#define inflate_trees_dynamic homm3_z_inflate_trees_dynamic
#define inflate_trees_fixed homm3_z_inflate_trees_fixed
#define uncompress homm3_z_uncompress
#define zError homm3_z_zError
#define z_errmsg homm3_z_z_errmsg
#define zcalloc homm3_z_zcalloc
#define zcfree homm3_z_zcfree
#define zlibVersion homm3_z_zlibVersion
#define zlib_errno homm3_z_zlib_errno

#endif
