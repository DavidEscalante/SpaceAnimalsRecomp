// HD rumble (macOS): RenHDrum (third_party/renhdrum) rebuilds the game's HD vibration for the controller in hand,
// instead of the two-motor mix of input.cpp. It works only when librenhdrum.dylib is next to the game
// (python3 recomp/renhdrum_mac.py); without it, or on other systems, every call here does nothing and input.cpp
// keeps the rumble.
#pragma once

namespace rumble_hd {
#ifdef __APPLE__
bool available();                 // librenhdrum.dylib found
enum Mode { OFF, AUTO, ALL };     // hd_rumble (default ALL); AUTO: only true HD actuators (DualSense, Switch Pro…)
void set_mode(int mode);          // cheap when unchanged
void attach(void* gamepad);       // SDL_Gamepad*, after it is opened
void detach(void* gamepad);       // before it is closed
bool owns(void* gamepad);         // true: this pad is driven here, input.cpp must not send it anything
void vibration(int side, float amp_low, float freq_low, float amp_high, float freq_high);
void silence();                   // both sides to rest (menu open, window in the background)
void shutdown();                  // before the process ends: motors stop
#else
inline bool available() { return false; }
inline void set_mode(int) {}
inline void attach(void*) {}
inline void detach(void*) {}
inline bool owns(void*) { return false; }
inline void vibration(int, float, float, float, float) {}
inline void silence() {}
inline void shutdown() {}
#endif
}  // namespace rumble_hd
