# Our edit of 2xSaI.cpp as VisualBoyAdvance-M 2.1.4 carries it (flake.nix
# fetches the file; nothing of it is kept in this tree) for the "BSA"
# filters. Run with sed -n -E. Out of the file it takes the decisions of
# _2xSaI32 about one pixel and the two functions they call, writes them in
# GLSL and prints them as lines of a C array (ProgramTexts.cpp includes
# the result):
#
#     void DecideBlock(vec3 colorA, ... vec3 colorP,
#                      out vec3 product, out vec3 product1, out vec3 product2)
#
# - a colour is a vec3, and two colours count as one when SameColor says
#   so, not only when they are equal;
# - INTERPOLATE and Q_INTERPOLATE, the averages of two and four colours,
#   are the program's own;
# - the parameter without a name gets one, which drivers ask for;
# - of the four tests that decide a crossing of two diagonals only the
#   first counts, as in the HD edition's OpenGL modes.
/^static inline int GetResult[12] /,/^\}/ {
  s/^static inline //
  b glsl
}
/^void _2xSaI32 /,/^\}/ {
  /if \(\(colorA == colorD\) && \(colorB != colorC\)\)/,/^ *\*\(dP\) = colorA;/ {
    /if \(\(colorA == colorD\) && \(colorB != colorC\)\)/ i\
    "void DecideBlock(vec3 colorA, vec3 colorB, vec3 colorC, vec3 colorD,",\
    "                 vec3 colorE, vec3 colorF, vec3 colorG, vec3 colorH,",\
    "                 vec3 colorI, vec3 colorJ, vec3 colorK, vec3 colorL,",\
    "                 vec3 colorM, vec3 colorN, vec3 colorO, vec3 colorP,",\
    "                 out vec3 product, out vec3 product1, out vec3 product2)",\
    "{",
    s/^ *\*\(dP\) = colorA;.*/}/
    s/int r = 0;/int r = GetResult1 (colorA, colorB, colorG, colorE, colorI), others = 0;/
    s/^( *)r \+=$/\1others +=/
    b glsl
  }
}
b
:glsl
s|/\*[^*]*\*/||g
s/\buint32_t\b/vec3/g
s/\bvec3 *\)/vec3 unused)/
s/\b(color[A-P]|[A-D]) == (color[A-P]|[A-D])\b/SameColor (\1, \2)/g
s/\b(color[A-P]|[A-D]) != (color[A-P]|[A-D])\b/!SameColor (\1, \2)/g
s/.*/    "&",/
p
