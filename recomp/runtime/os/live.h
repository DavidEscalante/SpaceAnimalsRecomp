// macOS : variables du moteur changées pendant que le jeu tourne (menu -> moteur), voir live.cpp.
#pragma once
struct CPUState;
namespace hos {
namespace live {
void set_float(const char* nom, float v);
void pump(CPUState* ctx);   // depuis un fil du jeu, une fois par tour de la pompe de fenêtre (vi_refresh_rate)
}  // namespace live
}  // namespace hos
