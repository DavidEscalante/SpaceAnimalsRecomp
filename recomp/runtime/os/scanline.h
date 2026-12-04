// "Scanline sync" (experimental, macOS): vertical sync stays off and each finished frame is flipped at a fixed point of
// the screen's refresh, so that the tear line falls where it cannot be seen. The method is the one of RTSS Scanline
// Sync; macOS does not report the line being drawn, so the instant is worked out from the display link's refresh times
// and the player moves it with `scanline_position` until the tear line is gone.
#pragma once
#include <cstdint>

namespace hos::scanline {

bool supported();            // true on macOS
double refresh_hz();         // measured refresh of the main screen; 0 if unknown (starts the display link on first use)
bool active();               // vsync = scanline, and the screen's refresh is known
int divisor(int cap);        // refreshes per frame: the fewest whose frame rate does not exceed `cap`
uint64_t period_ns();        // one refresh of the screen
uint64_t now_ns();           // host clock of the functions below
// first flip instant at or after `after`: a refresh time shifted by `position` percent of a refresh
uint64_t next_flip_ns(uint64_t after, int position);
void wait_until_ns(uint64_t t);

}  // namespace hos::scanline
