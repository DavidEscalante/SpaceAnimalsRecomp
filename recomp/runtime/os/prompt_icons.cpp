// Icônes des invites : voir prompt_icons.h. Chaque icône est une silhouette blanche (l'invite la teinte), le symbole ou
// les lettres découpés dedans : formes décrites par leur distance au bord, dans un repère de 144 de haut, et calculées
// à la taille de chaque niveau de la texture. Comme dans les textures du jeu, couleur = alpha encodé en sRGB.
#include "prompt_icons.h"

#include "menu.h"   // hote::nom_touche
#include "settings.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace hos {
namespace prompt_icons {
namespace {

enum { PLAYSTATION = 1, XBOX = 2, CLAVIER = 4 };

std::atomic<int> g_manette{0};
std::atomic<int> g_appareil{-1};   // dernier appareil utilisé : 0 manette, 1 clavier et souris, -1 aucun encore

// textures des invites du jeu : empreinte de la source, taille, action de la Switch (Settings::K_*) montrée
struct Icone {
    uint64_t empreinte;
    uint16_t w, h;
    uint8_t action;
};
constexpr Icone kIcones[] = {
    {0xefff41c7496825fdull, 144, 144, Settings::K_A},   // a
    {0xa41d57429fed9b63ull, 144, 144, Settings::K_B},   // b
    {0xee93b7c64317e477ull, 144, 144, Settings::K_X},   // x
    {0x142bbafc418b6c4bull, 144, 144, Settings::K_Y},   // y
    {0xf0dfe8660781f300ull, 176, 144, Settings::K_L},   // l
    {0x80706ed3e8b00f5aull, 176, 144, Settings::K_R},   // r
    {0x7c7905ceb6f80c4bull, 176, 144, Settings::K_ZL},   // zl
    {0x2e8bdb79563f7cc4ull, 176, 144, Settings::K_ZR},   // zr
    {0x715d2b41094ecf3aull, 144, 144, Settings::K_PLUS},   // plus
    {0x630b4e6e83e017f9ull, 144, 144, Settings::K_MINUS},   // minus
    {0x7a917500c2169e05ull, 152, 152, Settings::K_UP},   // dpad_up
    {0xc34a491b2b656788ull, 152, 152, Settings::K_UP},   // dpad2_up
    {0x152147e52e268bbeull, 144, 144, Settings::K_UP},   // procon-dpad_up
    {0x1954b15a9a4494e2ull, 152, 152, Settings::K_DOWN},   // dpad_down
    {0x634c578256466c5bull, 152, 152, Settings::K_DOWN},   // dpad2_down
    {0x6f0ff74ece0852eaull, 144, 144, Settings::K_DOWN},   // procon-dpad_down
    {0x5662e32328b4b9ccull, 152, 152, Settings::K_LEFT},   // dpad_left
    {0x8dac12a6ab4e9744ull, 152, 152, Settings::K_LEFT},   // dpad2_left
    {0x705a6c3e9ec78ee5ull, 144, 144, Settings::K_LEFT},   // procon-dpad_left
    {0x87927c339732efdbull, 152, 152, Settings::K_RIGHT},   // dpad_right
    {0x34703af88a7f1616ull, 152, 152, Settings::K_RIGHT},   // dpad2_right
    {0x44c079c36b2b0740ull, 144, 144, Settings::K_RIGHT},   // procon-dpad_right
};

const Icone* trouver(uint64_t empreinte, uint32_t w, uint32_t h) {
    for (const Icone& i : kIcones)
        if (i.empreinte == empreinte && i.w == w && i.h == h) return &i;
    return nullptr;
}

int famille() {
    if (!settings().prompt_icons) return 0;
    // le clavier et la souris : après leur dernier usage, ou tant que rien n'a servi et qu'aucune manette n'est branchée
    const int appareil = g_appareil.load(std::memory_order_relaxed);
    if (appareil == 1 || (appareil < 0 && !g_manette.load(std::memory_order_relaxed))) return CLAVIER;
    const int choix = settings().controller_style;
    const int f = choix ? choix : g_manette.load(std::memory_order_relaxed);
    return f == PLAYSTATION || f == XBOX ? f : 0;
}

// ---------------------------------------------------------------- formes (distance signée, négative dedans)
struct P {
    float x, y;
};
float segment(P p, P a, P b) {
    const float vx = b.x - a.x, vy = b.y - a.y, wx = p.x - a.x, wy = p.y - a.y;
    const float l = vx * vx + vy * vy;
    const float t = l > 0 ? std::clamp((wx * vx + wy * vy) / l, 0.0f, 1.0f) : 0.0f;
    return std::hypot(wx - t * vx, wy - t * vy);
}
float disque(P p, P c, float r) { return std::hypot(p.x - c.x, p.y - c.y) - r; }
// rectangle de centre c, demi-côtés (dx, dy), coins arrondis : haut gauche, haut droit, bas droit, bas gauche
float rectangle(P p, P c, float dx, float dy, float hg, float hd, float bd, float bg) {
    const float x = p.x - c.x, y = p.y - c.y;
    const float r = x < 0 ? (y < 0 ? hg : bg) : (y < 0 ? hd : bd);
    const float qx = std::fabs(x) - dx + r, qy = std::fabs(y) - dy + r;
    return std::min(std::max(qx, qy), 0.0f) + std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f)) - r;
}

// un tracé : des segments d'une même épaisseur, aux bouts ronds
struct Trace {
    std::vector<std::pair<P, P>> s;
    float ep = 0;
    void ligne(const std::vector<P>& pts) {
        for (size_t i = 1; i < pts.size(); i++) s.push_back({pts[i - 1], pts[i]});
    }
    float d(P p) const {
        float m = 1e9f;
        for (const auto& [a, b] : s) m = std::min(m, segment(p, a, b));
        return m - ep * 0.5f;
    }
};

// lettres en traits, dans une case de hauteur 1 (largeur donnée)
struct Lettre {
    float w;
    std::vector<std::vector<P>> traits;
};
Lettre lettre(char c) {
    switch (c) {
    case 'A': return {0.76f, {{{0, 1}, {0.38f, 0}, {0.76f, 1}}, {{0.15f, 0.65f}, {0.61f, 0.65f}}}};
    case 'B': return {0.66f, {{{0, 0}, {0, 1}}, {{0, 0}, {0.38f, 0}, {0.54f, 0.07f}, {0.6f, 0.23f}, {0.54f, 0.39f}, {0.38f, 0.47f}, {0, 0.47f}},
                              {{0.38f, 0.47f}, {0.57f, 0.55f}, {0.66f, 0.73f}, {0.58f, 0.92f}, {0.4f, 1}, {0, 1}}}};
    case 'D': return {0.68f, {{{0, 0}, {0, 1}, {0.28f, 1}, {0.5f, 0.92f}, {0.64f, 0.74f}, {0.68f, 0.5f}, {0.64f, 0.26f}, {0.5f, 0.08f}, {0.28f, 0}, {0, 0}}}};
    case 'L': return {0.55f, {{{0, 0}, {0, 1}, {0.55f, 1}}}};
    case 'M': return {0.8f, {{{0, 1}, {0, 0}, {0.4f, 0.62f}, {0.8f, 0}, {0.8f, 1}}}};
    case 'P': return {0.64f, {{{0, 1}, {0, 0}, {0.38f, 0}, {0.56f, 0.08f}, {0.64f, 0.27f}, {0.56f, 0.46f}, {0.38f, 0.54f}, {0, 0.54f}}}};
    case 'R': return {0.66f, {{{0, 1}, {0, 0}, {0.38f, 0}, {0.56f, 0.08f}, {0.64f, 0.26f}, {0.56f, 0.44f}, {0.38f, 0.52f}, {0, 0.52f}},
                              {{0.34f, 0.52f}, {0.66f, 1}}}};
    case 'S': return {0.62f, {{{0.58f, 0.14f}, {0.46f, 0.03f}, {0.31f, 0}, {0.15f, 0.03f}, {0.04f, 0.15f}, {0.04f, 0.32f},
                               {0.15f, 0.43f}, {0.47f, 0.55f}, {0.59f, 0.67f}, {0.59f, 0.85f}, {0.47f, 0.97f}, {0.3f, 1},
                               {0.14f, 0.97f}, {0.02f, 0.86f}}}};
    case 'T': return {0.68f, {{{0, 0}, {0.68f, 0}}, {{0.34f, 0}, {0.34f, 1}}}};
    case 'X': return {0.7f, {{{0, 0}, {0.7f, 1}}, {{0.7f, 0}, {0, 1}}}};
    case 'Y': return {0.72f, {{{0, 0}, {0.36f, 0.5f}, {0.72f, 0}}, {{0.36f, 0.5f}, {0.36f, 1}}}};
    case '1': return {0.34f, {{{0, 0.22f}, {0.3f, 0}, {0.3f, 1}}}};
    case '2': return {0.62f, {{{0.03f, 0.21f}, {0.13f, 0.05f}, {0.31f, 0}, {0.49f, 0.05f}, {0.59f, 0.2f}, {0.57f, 0.38f}, {0.02f, 1}, {0.62f, 1}}}};
    case '3': return {0.6f, {{{0.04f, 0.1f}, {0.19f, 0}, {0.41f, 0}, {0.55f, 0.11f}, {0.55f, 0.33f}, {0.43f, 0.46f}, {0.2f, 0.47f}},
                              {{0.43f, 0.46f}, {0.59f, 0.61f}, {0.6f, 0.85f}, {0.44f, 1}, {0.18f, 1}, {0.02f, 0.9f}}}};
    case '4': return {0.64f, {{{0.48f, 1}, {0.48f, 0}, {0, 0.69f}, {0.64f, 0.69f}}}};
    case 'C': return {0.66f, {{{0.64f, 0.14f}, {0.5f, 0.02f}, {0.34f, 0}, {0.16f, 0.05f}, {0.04f, 0.22f}, {0, 0.5f}, {0.04f, 0.78f}, {0.16f, 0.95f}, {0.34f, 1}, {0.5f, 0.98f}, {0.64f, 0.86f}}}};
    case 'E': return {0.56f, {{{0.56f, 0}, {0, 0}, {0, 1}, {0.56f, 1}}, {{0, 0.49f}, {0.46f, 0.49f}}}};
    case 'F': return {0.54f, {{{0.54f, 0}, {0, 0}, {0, 1}}, {{0, 0.49f}, {0.44f, 0.49f}}}};
    case 'G': return {0.68f, {{{0.66f, 0.14f}, {0.52f, 0.02f}, {0.35f, 0}, {0.16f, 0.06f}, {0.04f, 0.23f}, {0, 0.5f}, {0.04f, 0.78f}, {0.17f, 0.95f}, {0.36f, 1}, {0.55f, 0.96f}, {0.68f, 0.86f}, {0.68f, 0.56f}, {0.4f, 0.56f}}}};
    case 'H': return {0.64f, {{{0, 0}, {0, 1}}, {{0.64f, 0}, {0.64f, 1}}, {{0, 0.5f}, {0.64f, 0.5f}}}};
    case 'I': return {0.04f, {{{0.02f, 0}, {0.02f, 1}}}};
    case 'J': return {0.5f, {{{0.5f, 0}, {0.5f, 0.78f}, {0.42f, 0.95f}, {0.26f, 1}, {0.1f, 0.95f}, {0, 0.8f}}}};
    case 'K': return {0.62f, {{{0, 0}, {0, 1}}, {{0.6f, 0}, {0, 0.62f}}, {{0.22f, 0.42f}, {0.62f, 1}}}};
    case 'N': return {0.66f, {{{0, 1}, {0, 0}, {0.66f, 1}, {0.66f, 0}}}};
    case 'O': return {0.74f, {{{0.37f, 0}, {0.56f, 0.05f}, {0.69f, 0.22f}, {0.74f, 0.5f}, {0.69f, 0.78f}, {0.56f, 0.95f}, {0.37f, 1}, {0.18f, 0.95f}, {0.05f, 0.78f}, {0, 0.5f}, {0.05f, 0.22f}, {0.18f, 0.05f}, {0.37f, 0}}}};
    case 'Q': return {0.76f, {{{0.37f, 0}, {0.56f, 0.05f}, {0.69f, 0.22f}, {0.74f, 0.5f}, {0.69f, 0.78f}, {0.56f, 0.95f}, {0.37f, 1}, {0.18f, 0.95f}, {0.05f, 0.78f}, {0, 0.5f}, {0.05f, 0.22f}, {0.18f, 0.05f}, {0.37f, 0}}, {{0.45f, 0.7f}, {0.76f, 1.02f}}}};
    case 'U': return {0.66f, {{{0, 0}, {0, 0.7f}, {0.08f, 0.9f}, {0.22f, 0.99f}, {0.33f, 1}, {0.44f, 0.99f}, {0.58f, 0.9f}, {0.66f, 0.7f}, {0.66f, 0}}}};
    case 'V': return {0.72f, {{{0, 0}, {0.36f, 1}, {0.72f, 0}}}};
    case 'W': return {0.96f, {{{0, 0}, {0.23f, 1}, {0.48f, 0.25f}, {0.73f, 1}, {0.96f, 0}}}};
    case 'Z': return {0.64f, {{{0.02f, 0}, {0.62f, 0}, {0, 1}, {0.64f, 1}}}};
    case '0': return {0.58f, {{{0.29f, 0}, {0.46f, 0.07f}, {0.56f, 0.28f}, {0.58f, 0.5f}, {0.56f, 0.72f}, {0.46f, 0.93f}, {0.29f, 1}, {0.12f, 0.93f}, {0.02f, 0.72f}, {0, 0.5f}, {0.02f, 0.28f}, {0.12f, 0.07f}, {0.29f, 0}}}};
    case '5': return {0.6f, {{{0.56f, 0}, {0.08f, 0}, {0.05f, 0.46f}, {0.2f, 0.39f}, {0.38f, 0.39f}, {0.54f, 0.49f}, {0.6f, 0.69f}, {0.54f, 0.89f}, {0.38f, 1}, {0.18f, 1}, {0.02f, 0.9f}}}};
    case '6': return {0.61f, {{{0.52f, 0.05f}, {0.36f, 0}, {0.18f, 0.08f}, {0.05f, 0.3f}, {0, 0.62f}, {0.07f, 0.88f}, {0.24f, 1}, {0.42f, 0.99f}, {0.56f, 0.87f}, {0.61f, 0.69f}, {0.55f, 0.52f}, {0.4f, 0.43f}, {0.22f, 0.43f}, {0.07f, 0.53f}, {0.01f, 0.66f}}}};
    case '7': return {0.6f, {{{0, 0}, {0.6f, 0}, {0.2f, 1}}}};
    case '8': return {0.6f, {{{0.3f, 0}, {0.5f, 0.06f}, {0.55f, 0.23f}, {0.47f, 0.4f}, {0.3f, 0.47f}, {0.13f, 0.4f}, {0.05f, 0.23f}, {0.1f, 0.06f}, {0.3f, 0}}, {{0.3f, 0.47f}, {0.52f, 0.55f}, {0.6f, 0.73f}, {0.52f, 0.93f}, {0.3f, 1}, {0.08f, 0.93f}, {0, 0.73f}, {0.08f, 0.55f}, {0.3f, 0.47f}}}};
    case '9': return {0.61f, {{{0.6f, 0.34f}, {0.54f, 0.47f}, {0.39f, 0.57f}, {0.21f, 0.57f}, {0.06f, 0.48f}, {0, 0.31f}, {0.05f, 0.13f}, {0.19f, 0.01f}, {0.37f, 0}, {0.54f, 0.12f}, {0.61f, 0.38f}, {0.56f, 0.7f}, {0.43f, 0.92f}, {0.25f, 1}, {0.09f, 0.95f}}}};
    case '-': return {0.42f, {{{0, 0.52f}, {0.42f, 0.52f}}}};
    case '=': return {0.5f, {{{0, 0.37f}, {0.5f, 0.37f}}, {{0, 0.66f}, {0.5f, 0.66f}}}};
    case '[': return {0.26f, {{{0.26f, 0}, {0, 0}, {0, 1}, {0.26f, 1}}}};
    case ']': return {0.26f, {{{0, 0}, {0.26f, 0}, {0.26f, 1}, {0, 1}}}};
    case ';': return {0.1f, {{{0.06f, 0.36f}, {0.06f, 0.38f}}, {{0.07f, 0.84f}, {0.01f, 1.06f}}}};
    case '\'': return {0.08f, {{{0.04f, 0}, {0.04f, 0.28f}}}};
    case ',': return {0.1f, {{{0.08f, 0.86f}, {0.01f, 1.08f}}}};
    case '.': return {0.08f, {{{0.04f, 0.97f}, {0.04f, 0.99f}}}};
    case '/': return {0.46f, {{{0, 1}, {0.46f, 0}}}};
    case '\\': return {0.46f, {{{0, 0}, {0.46f, 1}}}};
    case '`': return {0.22f, {{{0, 0}, {0.2f, 0.24f}}}};
    case '?': return {0.56f, {{{0.02f, 0.2f}, {0.12f, 0.04f}, {0.29f, 0}, {0.46f, 0.05f}, {0.54f, 0.21f}, {0.48f, 0.38f}, {0.28f, 0.52f}, {0.28f, 0.72f}}, {{0.28f, 0.97f}, {0.28f, 0.99f}}}};
    // modificateurs d'une combinaison de touches : Maj (flèche creuse), Ctrl (^), Alt (⌥)
    case '\x01': return {0.74f, {{{0.37f, 0}, {0.74f, 0.45f}, {0.55f, 0.45f}, {0.55f, 1}, {0.19f, 1}, {0.19f, 0.45f}, {0, 0.45f}, {0.37f, 0}}}};
    case '^': return {0.56f, {{{0, 0.45f}, {0.28f, 0.1f}, {0.56f, 0.45f}}}};
    case '\x02': return {0.8f, {{{0, 0.15f}, {0.25f, 0.15f}, {0.54f, 0.85f}, {0.8f, 0.85f}}, {{0.5f, 0.15f}, {0.8f, 0.15f}}}};
    default: return {0.4f, {}};
    }
}

// mot centré en c, hauteur h au plus, largeur `large` au plus
Trace mot(const std::string& t, P c, float h, float large) {
    constexpr float kEntre = 0.27f;
    float w = 0;
    for (char l : t) w += lettre(l).w + kEntre;
    w -= kEntre;
    h = std::min(h, large / (w + 0.18f));
    Trace r;
    r.ep = h * 0.18f;
    float x = c.x - w * h * 0.5f;
    for (char l : t) {
        const Lettre g = lettre(l);
        for (const auto& tr : g.traits) {
            std::vector<P> pts;
            for (P p : tr) pts.push_back({x + p.x * h, c.y - h * 0.5f + p.y * h});
            r.ligne(pts);
        }
        x += (g.w + kEntre) * h;
    }
    return r;
}

// ---------------------------------------------------------------- l'icône d'une entrée de la manette
// couverture (0 à 1) en un point du repère (largeur W, hauteur H = 144), `e` unités par pixel
struct Dessin {
    int famille = 0, entree = 0;
    float W = 144, H = 144;
    Trace t;      // lettres ou symbole découpé
    int genre = 0;
    enum { FACE, EPAULE, GACHETTE, CROIX };

    void preparer() {
        const P c{W * 0.5f, H * 0.5f};
        const bool ps = famille == PLAYSTATION;
        genre = FACE;
        auto texte = [&](const char* s, float h, float large) { t = mot(s, c, h, large); };
        t.ep = 13;
        switch (entree) {
        case Settings::P_SUD:
            if (ps) t.ligne({{c.x - 27, c.y - 27}, {c.x + 27, c.y + 27}}), t.ligne({{c.x - 27, c.y + 27}, {c.x + 27, c.y - 27}});
            else texte("A", 68, 80);
            break;
        case Settings::P_EST:
            if (ps) {
                constexpr int N = 48;
                std::vector<P> pts;
                for (int i = 0; i <= N; i++) {
                    const float a = i * 6.2831853f / N;
                    pts.push_back({c.x + 31 * std::cos(a), c.y + 31 * std::sin(a)});
                }
                t.ligne(pts);
            } else texte("B", 68, 80);
            break;
        case Settings::P_OUEST:
            if (ps) t.ligne({{c.x - 27, c.y - 27}, {c.x + 27, c.y - 27}, {c.x + 27, c.y + 27}, {c.x - 27, c.y + 27}, {c.x - 27, c.y - 27}});
            else texte("X", 68, 80);
            break;
        case Settings::P_NORD:
            if (ps) t.ligne({{c.x, c.y - 36}, {c.x + 33, c.y + 22}, {c.x - 33, c.y + 22}, {c.x, c.y - 36}});
            else texte("Y", 68, 80);
            break;
        case Settings::P_START:   // OPTIONS, MENU : trois barres
            for (int i = -1; i <= 1; i++) t.ligne({{c.x - 29, c.y + 23.0f * i}, {c.x + 29, c.y + 23.0f * i}});
            t.ep = 11;
            break;
        case Settings::P_BACK:
            t.ep = 10;
            if (ps) {   // SHARE : trois points reliés
                t.ligne({{c.x + 22, c.y - 26}, {c.x - 22, c.y}, {c.x + 22, c.y + 26}});
                for (P p : {P{c.x + 22, c.y - 26}, P{c.x - 22, c.y}, P{c.x + 22, c.y + 26}})
                    t.ligne({{p.x - 4, p.y}, {p.x + 4, p.y}}), t.ligne({{p.x - 3, p.y - 3}, {p.x + 3, p.y + 3}}),
                        t.ligne({{p.x - 3, p.y + 3}, {p.x + 3, p.y - 3}}), t.ligne({{p.x, p.y - 4}, {p.x, p.y + 4}});
            } else {   // VIEW : deux fenêtres
                t.ligne({{c.x - 30, c.y - 26}, {c.x + 12, c.y - 26}, {c.x + 12, c.y - 12}});
                t.ligne({{c.x - 12, c.y + 12}, {c.x - 30, c.y + 12}, {c.x - 30, c.y - 26}});
                t.ligne({{c.x - 12, c.y - 12}, {c.x + 30, c.y - 12}, {c.x + 30, c.y + 28}, {c.x - 12, c.y + 28}, {c.x - 12, c.y - 12}});
            }
            break;
        case Settings::P_EPAULE_G: genre = EPAULE, texte(ps ? "L1" : "LB", 66, W - 44); break;
        case Settings::P_EPAULE_D: genre = EPAULE, texte(ps ? "R1" : "RB", 66, W - 44); break;
        case Settings::P_GACHETTE_G: genre = GACHETTE, texte(ps ? "L2" : "LT", 66, W - 44); break;
        case Settings::P_GACHETTE_D: genre = GACHETTE, texte(ps ? "R2" : "RT", 66, W - 44); break;
        case Settings::P_HAUT: case Settings::P_BAS: case Settings::P_GAUCHE: case Settings::P_DROITE: genre = CROIX; break;
        case Settings::P_STICK_G: texte(ps ? "L3" : "LS", 62, 96); break;
        case Settings::P_STICK_D: texte(ps ? "R3" : "RS", 62, 96); break;
        case Settings::P_GUIDE: texte(ps ? "PS" : "XB", 60, 96); break;
        case Settings::P_PAVE: texte("PAD", 52, 108); break;
        case Settings::P_MISC1: texte("M1", 62, 96); break;
        case Settings::P_PALETTE_D1: texte("P1", 62, 96); break;
        case Settings::P_PALETTE_G1: texte("P2", 62, 96); break;
        case Settings::P_PALETTE_D2: texte("P3", 62, 96); break;
        case Settings::P_PALETTE_G2: texte("P4", 62, 96); break;
        default: break;
        }
    }

    float couverture(P p, float e) const {
        auto plein = [&](float d) { return std::clamp(0.5f - d / e, 0.0f, 1.0f); };
        const P c{W * 0.5f, H * 0.5f};
        if (genre == CROIX) {   // la croix entière en retrait, la branche demandée pleine
            constexpr float bras = 23, bout = 68;
            const float croix = std::min(rectangle(p, c, bras, bout, 11, 11, 11, 11), rectangle(p, c, bout, bras, 11, 11, 11, 11));
            const float dx = p.x - c.x, dy = p.y - c.y;
            const float cote = entree == Settings::P_HAUT ? -dy : entree == Settings::P_BAS ? dy : entree == Settings::P_GAUCHE ? -dx : dx;
            const float travers = entree == Settings::P_HAUT || entree == Settings::P_BAS ? std::fabs(dx) : std::fabs(dy);
            const float branche = std::max(std::max(croix, (bras - 5) - cote), travers - bras);
            return plein(croix) * (0.34f + 0.66f * plein(branche));
        }
        float fond;
        if (genre == FACE) {
            fond = disque(p, c, std::min(69.0f, W * 0.48f));
        } else {
            const float dx = std::min(86.0f, W * 0.5f - 2), dy = W >= 170 ? 66.0f : 52.0f;
            const bool gauche = entree == Settings::P_EPAULE_G || entree == Settings::P_GACHETTE_G;
            if (genre == EPAULE)
                fond = rectangle(p, c, dx, dy, gauche ? 54.0f : 20.0f, gauche ? 20.0f : 54.0f, 20, 20);
            else
                fond = rectangle(p, c, dx, dy, 50, 50, 18, 18);
        }
        return plein(fond) * (1.0f - plein(t.d(p)));
    }
};

// ---------------------------------------------------------------- l'icône d'une touche ou d'une entrée de la souris
// Ce qui fait une action au clavier ou à la souris : une entrée de la souris (Settings::M_*), sinon une touche (scancode
// et modificateurs). Rien : l'icône du jeu reste.
struct Commande {
    int souris = -1;
    unsigned touche = 0;
};
Commande commande(int action) {
    const Settings& s = settings();
    const bool pilote = s.mouse_steer && !s.mouse_keyboard;
    Commande c;
    if (pilote || s.mouse_keyboard) {
        const int8_t* des = pilote ? s.steer_buttons : s.mouse_buttons;
        // boutons sous les doigts et molette ; les boutons de côté, que toutes les souris n'ont pas, après les touches
        for (int m : {(int)Settings::M_GAUCHE, (int)Settings::M_DROIT, (int)Settings::M_MILIEU,
                      (int)Settings::M_MOLETTE_HAUT, (int)Settings::M_MOLETTE_BAS})
            if (des[m] == action) {
                c.souris = m;
                return c;
            }
    }
    if (pilote) {   // Maj gauche accélère (X), Espace freine (B), si aucune action n'a ces touches (input.cpp)
        const unsigned sc = action == Settings::K_X ? 0x2Au : action == Settings::K_B ? 0x39u : 0u;
        bool libre = sc != 0;
        for (int i = 0; i < Settings::K_NB; i++)
            if ((s.keys[i] & 0xFFFF) == sc) libre = false;
        if (libre) {
            c.touche = sc;
            return c;
        }
    }
    c.touche = s.keys[action];
    if (!c.touche && (pilote || s.mouse_keyboard)) {
        const int8_t* des = pilote ? s.steer_buttons : s.mouse_buttons;
        for (int m : {(int)Settings::M_ARRIERE, (int)Settings::M_AVANT})
            if (des[m] == action) c.souris = m;
    }
    return c;
}

// texte court d'une touche écrite en lettres (celle du clavier du joueur)
std::string texte_touche(unsigned sc) {
    std::string n = menu::hote::nom_touche(sc);
    for (char& l : n)
        if (l >= 'a' && l <= 'z') l = (char)(l - 'a' + 'A');
    if (n.rfind("KEYPAD ", 0) == 0) n = "K" + n.substr(7);
    if (n == "DELETE") return "DEL";
    if (n == "INSERT") return "INS";
    if (n == "PAGEUP") return "PGU";
    if (n == "PAGEDOWN") return "PGD";
    if (n == "CAPSLOCK") return "CAP";
    std::string r;
    for (char l : n)
        if (r.size() < 3 && !lettre(l).traits.empty()) r += l;
    return r.empty() ? "?" : r;
}

struct DessinClavier {
    Commande c;
    float W = 144, H = 144;
    Trace t;   // ce qui est découpé dans la touche

    void preparer() {
        if (c.souris >= 0) return;
        const P m{W * 0.5f, H * 0.5f};
        const float x = m.x, y = m.y;
        const unsigned sc = c.touche & 0xFFFF, mod = c.touche & Settings::MODIF_MASK;
        t.ep = 11;
        switch (sc) {
        case 0x01: t = mot("ESC", m, 50, 108); return;
        case 0x39: t.ligne({{x - 42, y - 8}, {x - 42, y + 20}, {x + 42, y + 20}, {x + 42, y - 8}}); break;   // Espace
        case 0x2A: case 0x36:   // Maj
            t.ligne({{x, y - 40}, {x + 38, y - 2}, {x + 18, y - 2}, {x + 18, y + 36}, {x - 18, y + 36}, {x - 18, y - 2},
                     {x - 38, y - 2}, {x, y - 40}});
            break;
        case 0x1C: case 0xE01C:   // Entrée
            t.ligne({{x + 34, y - 30}, {x + 34, y + 8}, {x - 32, y + 8}});
            t.ligne({{x - 12, y - 12}, {x - 34, y + 8}, {x - 12, y + 28}});
            break;
        case 0x0E:   // Retour arrière
            t.ligne({{x - 44, y}, {x - 20, y - 30}, {x + 42, y - 30}, {x + 42, y + 30}, {x - 20, y + 30}, {x - 44, y}});
            t.ligne({{x - 2, y - 12}, {x + 22, y + 12}});
            t.ligne({{x - 2, y + 12}, {x + 22, y - 12}});
            break;
        case 0x0F:   // Tab
            t.ligne({{x - 40, y}, {x + 22, y}});
            t.ligne({{x + 4, y - 20}, {x + 24, y}, {x + 4, y + 20}});
            t.ligne({{x + 38, y - 26}, {x + 38, y + 26}});
            break;
        case 0x1D: case 0xE01D: t.ligne({{x - 30, y + 8}, {x, y - 26}, {x + 30, y + 8}}); break;   // Ctrl
        case 0x38: case 0xE038:   // Alt
            t.ligne({{x - 40, y - 22}, {x - 14, y - 22}, {x + 14, y + 22}, {x + 40, y + 22}});
            t.ligne({{x + 10, y - 22}, {x + 40, y - 22}});
            break;
        case 0xE048: case 0xE050: case 0xE04B: case 0xE04D: {   // flèches
            const float dx = sc == 0xE04B ? -1.0f : sc == 0xE04D ? 1.0f : 0.0f;
            const float dy = sc == 0xE048 ? -1.0f : sc == 0xE050 ? 1.0f : 0.0f;
            auto q = [&](float le, float de_cote) { return P{x + dx * le - dy * de_cote, y + dy * le + dx * de_cote}; };
            t.ep = 13;
            t.ligne({q(-36, 0), q(36, 0)});
            t.ligne({q(6, -30), q(38, 0), q(6, 30)});
            break;
        }
        default: {
            std::string s = texte_touche(sc);
            if (mod & Settings::MODIF_ALT) s.insert(s.begin(), '\x02');
            if (mod & Settings::MODIF_SHIFT) s.insert(s.begin(), '\x01');
            if (mod & Settings::MODIF_CTRL) s.insert(s.begin(), '^');
            t = mot(s, m, s.size() == 1 ? 72.0f : 54.0f, s.size() == 1 ? 90.0f : 112.0f);
            break;
        }
        }
    }

    float couverture(P p, float e) const {
        auto plein = [&](float d) { return std::clamp(0.5f - d / e, 0.0f, 1.0f); };
        const P m{W * 0.5f, H * 0.5f};
        if (c.souris < 0) {   // une touche : carré aux coins ronds, son nom découpé
            const float fond = rectangle(p, m, std::min(66.0f, W * 0.5f - 3), 64, 24, 24, 24, 24);
            return plein(fond) * (1.0f - plein(t.d(p)));
        }
        // la souris en retrait (couleur et opacité suivent la couverture : à 0,34 elle ressortait à moitié), l'entrée pleine
        constexpr float kRetrait = 0.16f;
        const float corps = rectangle(p, m, 47, 68, 46, 46, 46, 46);
        const float molette = rectangle(p, {m.x, m.y - 30}, 9, 21, 9, 9, 9, 9);
        const float fente = rectangle(p, {m.x, m.y - 30}, 15, 27, 15, 15, 15, 15);
        const bool dans_haut = p.y < m.y - 6;
        const float separation = std::min(segment(p, {m.x - 50, m.y - 3}, {m.x + 50, m.y - 3}),
                                          segment(p, {m.x, m.y - 70}, {m.x, m.y - 3})) - 4.0f;
        const float base = plein(corps) * (1.0f - plein(separation)) * (1.0f - plein(fente));
        float actif = 0;
        switch (c.souris) {
        case Settings::M_GAUCHE: actif = dans_haut && p.x < m.x ? base : 0; break;
        case Settings::M_DROIT: actif = dans_haut && p.x > m.x ? base : 0; break;
        case Settings::M_ARRIERE:
        case Settings::M_AVANT: {   // boutons de côté, au pouce
            const float yb = c.souris == Settings::M_AVANT ? m.y - 4 : m.y + 28;
            actif = plein(rectangle(p, {m.x - 50, yb}, 11, 13, 6, 6, 6, 6));
            break;
        }
        default: {   // molette : son clic, ou un cran vers le haut ou le bas (la flèche à côté)
            actif = plein(molette);
            if (c.souris != Settings::M_MILIEU) {
                const float sens = c.souris == Settings::M_MOLETTE_HAUT ? -1.0f : 1.0f;
                const float y0 = m.y + 32;
                const float fleche = std::min({segment(p, {m.x, y0 - 22}, {m.x, y0 + 22}),
                                               segment(p, {m.x, y0 + 22 * sens}, {m.x - 17, y0 + 4 * sens}),
                                               segment(p, {m.x, y0 + 22 * sens}, {m.x + 17, y0 + 4 * sens})}) - 6.5f;
                actif = std::max(actif, plein(fleche));
                return std::max(base * kRetrait * (1.0f - plein(fleche - 4.0f)), actif);
            }
            break;
        }
        }
        return std::max(base * kRetrait, actif);
    }
};

// ---------------------------------------------------------------- BC7, mode 5 (couleur et alpha séparés, 2 bits)
struct Bits {
    uint8_t* d;
    int n = 0;
    void met(uint32_t v, int k) {
        for (int i = 0; i < k; i++, n++) d[n >> 3] |= (uint8_t)(((v >> i) & 1) << (n & 7));
    }
};
void bloc_bc7(const uint8_t* couleur, const uint8_t* alpha, uint8_t* out) {   // 16 valeurs 0 à 255 chacun
    static const int poids[4] = {0, 21, 43, 64};
    auto indices = [](const uint8_t* v, int lo, int hi, int* idx) {
        for (int i = 0; i < 16; i++) {
            int meilleur = 0, ecart = 1 << 30;
            for (int k = 0; k < 4; k++) {
                const int x = (lo * (64 - poids[k]) + hi * poids[k] + 32) >> 6, e = std::abs(x - v[i]);
                if (e < ecart) ecart = e, meilleur = k;
            }
            idx[i] = meilleur;
        }
    };
    int clo = 255, chi = 0, alo = 255, ahi = 0;
    for (int i = 0; i < 16; i++) {
        clo = std::min<int>(clo, couleur[i]), chi = std::max<int>(chi, couleur[i]);
        alo = std::min<int>(alo, alpha[i]), ahi = std::max<int>(ahi, alpha[i]);
    }
    // couleur sur 7 bits (étendue à 8 comme le fait le décodeur), alpha sur 8
    int c0 = clo >> 1, c1 = chi >> 1;
    auto huit = [](int v) { return (v << 1) | (v >> 6); };
    int ci[16], ai[16];
    indices(couleur, huit(c0), huit(c1), ci);
    indices(alpha, alo, ahi, ai);
    // le premier texel n'a qu'un bit : son indice doit rester sous 2, sinon bornes échangées et indices retournés
    if (ci[0] > 1) {
        std::swap(c0, c1);
        for (int& i : ci) i = 3 - i;
    }
    if (ai[0] > 1) {
        std::swap(alo, ahi);
        for (int& i : ai) i = 3 - i;
    }
    std::memset(out, 0, 16);
    uint8_t b[16] = {};
    Bits w{b};
    w.met(1u << 5, 6);   // mode 5
    w.met(0, 2);         // pas de rotation
    for (int canal = 0; canal < 3; canal++) w.met(c0, 7), w.met(c1, 7);
    w.met(alo, 8), w.met(ahi, 8);
    for (int i = 0; i < 16; i++) w.met(ci[i], i ? 2 : 1);
    for (int i = 0; i < 16; i++) w.met(ai[i], i ? 2 : 1);
    std::memcpy(out, b, 16);   // la destination peut être une mémoire à écriture combinée : écrite d'un coup, jamais lue
}

uint8_t srgb(float v) {
    const float s = v <= 0.0031308f ? v * 12.92f : 1.055f * std::pow(v, 1 / 2.4f) - 0.055f;
    return (uint8_t)std::lround(std::clamp(s, 0.0f, 1.0f) * 255);
}

}  // namespace

void manette(int famille_vue) { g_manette.store(famille_vue, std::memory_order_relaxed); }
void appareil(bool clavier) { g_appareil.store(clavier ? 1 : 0, std::memory_order_relaxed); }

uint32_t etat() {
    const int f = famille();
    if (!f) return 0;
    uint32_t h = 2166136261u ^ (uint32_t)f;
    auto mele = [&](uint32_t v) { h = (h ^ v) * 16777619u; };
    if (f == CLAVIER) {
        mele((uint32_t)settings().mouse_steer | (uint32_t)settings().mouse_keyboard << 1);
        for (int i = 0; i <= Settings::K_RIGHT; i++) mele(settings().keys[i]);
        for (int i = 0; i < Settings::M_NB; i++)
            mele((uint8_t)settings().steer_buttons[i] | (uint32_t)(uint8_t)settings().mouse_buttons[i] << 8);
    } else {
        for (int i = 0; i < Settings::PAD_NB; i++) mele(settings().pad[i]);
    }
    return h | 1;
}

bool est_icone(uint64_t empreinte, uint32_t w, uint32_t h) { return trouver(empreinte, w, h) != nullptr; }

bool dessiner(uint64_t empreinte, uint32_t w, uint32_t h, uint32_t niveaux, uint8_t* dst, const uint64_t* decalages) {
    const Icone* ic = trouver(empreinte, w, h);
    const int f = famille();
    if (!ic || !f) return false;
    Dessin d;
    DessinClavier k;
    if (f == CLAVIER) {
        k.c = commande(ic->action);
        if (k.c.souris < 0 && !k.c.touche) return false;
        k.H = 144, k.W = 144.0f * w / h;
        k.preparer();
    } else {
        const int entree = settings().pad[ic->action];
        if (entree <= Settings::P_AUCUNE || entree >= Settings::P_NB) return false;
        d.famille = f, d.entree = entree;
        d.H = 144, d.W = 144.0f * w / h;
        d.preparer();
    }
    const float W = 144.0f * w / h, H = 144;
    for (uint32_t l = 0; l < niveaux; l++) {
        const uint32_t pw = std::max(1u, w >> l), ph = std::max(1u, h >> l);
        const uint32_t bx = (pw + 3) / 4, by = (ph + 3) / 4;
        const float ex = W / pw, ey = H / ph;
        std::vector<uint8_t> a(pw * (size_t)ph), c(a.size());
        for (uint32_t y = 0; y < ph; y++)
            for (uint32_t x = 0; x < pw; x++) {
                const P q{(x + 0.5f) * ex, (y + 0.5f) * ey};
                const float v = f == CLAVIER ? k.couverture(q, std::max(ex, ey)) : d.couverture(q, std::max(ex, ey));
                a[y * pw + x] = (uint8_t)std::lround(v * 255);
                c[y * pw + x] = srgb(v);
            }
        for (uint32_t j = 0; j < by; j++)
            for (uint32_t i = 0; i < bx; i++) {
                uint8_t cb[16], ab[16];
                for (uint32_t k = 0; k < 16; k++) {
                    const uint32_t x = std::min(pw - 1, i * 4 + k % 4), y = std::min(ph - 1, j * 4 + k / 4);
                    cb[k] = c[y * pw + x], ab[k] = a[y * pw + x];
                }
                bloc_bc7(cb, ab, dst + decalages[l] + (j * (size_t)bx + i) * 16);
            }
    }
    return true;
}

}  // namespace prompt_icons
}  // namespace hos
