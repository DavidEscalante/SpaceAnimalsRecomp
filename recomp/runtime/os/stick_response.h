// Réponse des sticks : la même pour la lecture des manettes (input.cpp) et pour la courbe dessinée dans le menu
// (menu_controls.cpp). « Origine » est celle de toujours (input.cpp, dead() : zone morte fixe, axe par axe, sans
// remise à l'échelle) ; les autres prennent le stick entier : rien sous la zone morte, plein à la limite
// extérieure, et entre les deux la distance au centre élevée à un exposant ou, « sur mesure », une courbe lisse par
// les trois points du joueur (sortie voulue à 25, 50 et 75 % de la course).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace hos {
namespace stick {

enum Reponse { R_ORIGINE, R_PRECISE, R_LINEAIRE, R_VIVE, R_MESURE, R_NB };
constexpr float kExposants[R_NB] = {1.0f, 1.8f, 1.0f, 0.6f, 1.0f};
constexpr int NB_POINTS = 3;   // points de la courbe sur mesure, à 25, 50 et 75 % de la course

// courbe sur mesure : cubique monotone (Fritsch et Carlson) par (0, 0), les trois points et (1, 1) ; elle ne redescend
// ni ne dépasse jamais entre deux points. `points` : en %, croissants
inline float sur_mesure(const int* points, float t) {
    constexpr int N = NB_POINTS + 2;
    constexpr float h = 1.0f / (N - 1);
    float y[N] = {0, 0, 0, 0, 1}, d[N - 1], m[N];
    for (int i = 1; i <= NB_POINTS; i++) y[i] = std::clamp(points[i - 1] / 100.0f, y[i - 1], 1.0f);
    for (int i = 0; i < N - 1; i++) d[i] = (y[i + 1] - y[i]) / h;
    m[0] = d[0], m[N - 1] = d[N - 2];
    for (int i = 1; i < N - 1; i++) m[i] = d[i - 1] * d[i] > 0 ? 2 * d[i - 1] * d[i] / (d[i - 1] + d[i]) : 0;
    const int k = std::min(N - 2, (int)(t / h));
    const float u = t / h - k, u2 = u * u, u3 = u2 * u;
    return std::clamp((2 * u3 - 3 * u2 + 1) * y[k] + (u3 - 2 * u2 + u) * h * m[k] + (-2 * u3 + 3 * u2) * y[k + 1] +
                          (u3 - u2) * h * m[k + 1],
                      0.0f, 1.0f);
}

// part de sortie (0 à 1) d'un stick à la distance m du centre (0 à 1) ; zones données de 0 à 1
inline float sortie(int reponse, float m, float interieure, float exterieure, const int* points) {
    if (m <= interieure) return 0;
    const float t = std::min(1.0f, (m - interieure) / std::max(0.01f, exterieure - interieure));
    if (reponse == R_MESURE) return sur_mesure(points, t);
    return std::pow(t, kExposants[std::clamp(reponse, 0, R_NB - 1)]);
}

// la même sur les deux axes (±32767) : la direction est gardée, seule la distance change ; zones en %
inline void appliquer(int reponse, int interieure, int exterieure, const int* points, int32_t& x, int32_t& y) {
    constexpr float M = 32767.0f;
    const float m = std::sqrt((float)x * x + (float)y * y) / M;
    if (m <= 0) return;
    const float k = sortie(reponse, std::min(1.0f, m), interieure / 100.0f, exterieure / 100.0f, points) / m;
    x = std::clamp((int32_t)std::lround(x * k), -32767, 32767);
    y = std::clamp((int32_t)std::lround(y * k), -32767, 32767);
}

}  // namespace stick
}  // namespace hos
