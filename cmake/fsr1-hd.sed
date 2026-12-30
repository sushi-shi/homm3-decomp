# Our edit of AMD's ffx_fsr1.h, version 1.0.2 (flake.nix fetches the file;
# nothing of it is kept in this tree). Run with sed -E. It gives the
# functions EASU and RCAS for 32-bit numbers the arithmetic of the HD
# edition's FSR, which was ported from an earlier version and rounds some
# colours the other way:
#
# - where the header multiplies by a reciprocal, the edition divides, also
#   by differences so small that only rounding made them; 0 by 0 is 0;
# - sums are taken in the edition's order;
# - both functions take the place they work on as a fraction, not as whole
#   numbers.
#
# RCAS sharpens a pixel only as far as the darkest and the brightest pixel
# round it allow. Since 1.0.2 the pixel itself counts among them; in the
# edition only the four beside it do:
#
#       b
#     d e f      e does not count
#       h
s/\*ARcpF1\((outputSizeInPixels[XY])\)/\/\1/

/^#if defined\(A_GPU\)&&defined\(FSR_EASU_F\)/,/^#endif/ {
  s/\bAU2 ip,/AF2 ip,/
  s/\b(len[XY])=APrxLoRcpF1\(\1\);/if(\1==AF1_(0.0))\1=AF1_(1.0);/
  s/abs\((dir[XY])\)\*(len[XY])\b/abs(\1)\/\2/
  s/=(\w+)B\*AF4_\(0\.5\)\+\(\1R\*AF4_\(0\.5\)\+\1G\)/=\1G+AF4_(0.5)*(\1R+\1B)/
  s/\*APrxLoRcpF1\((max\(abs\(dir\.x\),abs\(dir\.y\)\))\)/\/\1/
  s/AF1_\(\(1\.0\/4\.0-0\.04\)-0\.5\)/AF1_(-0.29)/
  s/aC\*AF3_\(ARcpF1\(aW\)\)/aC\/AF3_(aW)/
}

/^#if defined\(A_GPU\)&&defined\(FSR_RCAS_F\)/,/^#endif/ {
  s/\bAU2 ip,/AF2 ip,/
  s/\bASU2\b/AF2/g
  s/min\(mn4([RGB]),e\1\)/mn4\1/
  s/max\(mx4([RGB]),e\1\)/mx4\1/
  s/^( *AF1 hitM.*)\*ARcpF1\((.*)\);/\1\/(\2);/
  s/AF1 rcpL=APrxMedRcpF1/AF1 rcpL=/
  s/lobe\*b([RGB])\+lobe\*d\1\+lobe\*h\1\+lobe\*f\1\+e\1\)\*rcpL/lobe*(b\1+d\1+h\1+f\1)+e\1)\/rcpL/
}
