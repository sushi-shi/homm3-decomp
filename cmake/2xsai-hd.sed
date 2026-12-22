# Our edit of 2xSaI.cpp as VisualBoyAdvance-M 2.1.4 carries it (flake.nix
# fetches the file; nothing of it is kept in this tree). It gives
# _2xSaI32 the look of the game's "BSA" filters (scalers.h, Scale2xSaI):
#
# - the file takes its types and helpers from scale2xsai.h;
# - two colours count as one when SameColor says so, not only when they
#   are equal (every comparison of two colours, also inside GetResult1
#   and GetResult2);
# - in _2xSaI32 the averages of two and four colours are
#   Average2Colors and Average4Colors.
s|#include "../System.h"|#include "scale2xsai.h"|
s/\b(color[A-P]|[A-D]) == (color[A-P]|[A-D])\b/SameColor (\1, \2)/g
s/\b(color[A-P]|[A-D]) != (color[A-P]|[A-D])\b/!SameColor (\1, \2)/g
/^void _2xSaI32 /,/^}/ {
  s/\bQ_INTERPOLATE\b/Average4Colors/g
  s/\bINTERPOLATE\b/Average2Colors/g
}
