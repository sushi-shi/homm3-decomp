# Our edit of AMD's ffx_fsr1.h, version 1.0.2 (flake.nix fetches the file;
# nothing of it is kept in this tree). Run with sed -E.
#
# RCAS sharpens a pixel only as far as the darkest and the brightest pixel
# round it allow. Since 1.0.2 the pixel itself counts among them; in the HD
# edition's FSR, made from an earlier version, only the four beside it do:
#
#       b
#     d e f      e does not count
#       h
s/min\(mn4([RGB]),e\1\)/mn4\1/
s/max\(mx4([RGB]),e\1\)/mx4\1/
