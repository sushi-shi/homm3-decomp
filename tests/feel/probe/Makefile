# The probe for the original game; CC is a 32-bit MinGW compiler.
CC = i686-w64-mingw32-gcc
OUT = .
CFLAGS = -O2 -Wall -Wno-unused-parameter -static

all: $(OUT)/feelprobe.dll $(OUT)/launch.exe

$(OUT)/feelprobe.dll: feelprobe.c
	$(CC) $(CFLAGS) -shared -o $@ $< -lddraw -lwinmm -luser32

$(OUT)/launch.exe: launch.c
	$(CC) $(CFLAGS) -o $@ $<

install: all
	install -Dt $(PREFIX)/bin $(OUT)/feelprobe.dll $(OUT)/launch.exe

.PHONY: all install
