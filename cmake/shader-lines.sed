# Write a GLSL file as the lines of a C array of strings, for
# openglshaders.cpp. Run in the C locale: a byte that is not ASCII, which
# only comments have, becomes a star.
s/\r$//
s/[^[:print:][:space:]]/*/g
s/\\/\\\\/g
s/"/\\"/g
s/.*/    "&",/
