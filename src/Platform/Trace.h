// HOMM3_FEEL_LOG: a log of what the player sees and hears, for the
// comparison with the original game (tests/feel). C++17, platform only.
//
// Each line is the host's monotonic time in microseconds, the game's clock
// in milliseconds, a name and its arguments:
//
//     in left-down 640 75        a message as the game reads it
//     draw 0 0 800 600 0         the game changed this part of its screen
//     shown 1500                 the screen went to the window in so many us
//     sound 3 18244-9b1c03aa     a sample starts: slot, file length, checksum
//     mixed 3 512                the device takes a voice's first block, of so many frames
//     heard 123456               when that block's first audible sample is due
//
// tests/feel/probe/feelprobe.c writes the same lines inside the original.
#ifndef HOMM3_PLATFORM_TRACE_H
#define HOMM3_PLATFORM_TRACE_H

#include <cstdint>

namespace platform::trace {

// Opens the log if HOMM3_FEEL_LOG names one; close writes the rest of it.
void open();
void close();
bool on();

// The host's monotonic clock in microseconds.
std::int64_t now();

// Writes a line; does nothing without a log. Any thread may call it.
void event(const char* format, ...);

// With HOMM3_FEEL_RANDOM, a line for each draw of the game's random numbers:
// the state after it and the addresses that called for it.
void random(const char* what, std::uint32_t state);

}

#endif
