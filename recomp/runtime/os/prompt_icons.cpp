// Icônes des invites : voir prompt_icons.h. Chaque icône est une silhouette blanche (l'invite la teinte), le symbole ou
// les lettres découpés dedans : formes décrites par leur distance au bord, dans un repère de 144 de haut, et calculées
// à la taille de chaque niveau de la texture. Comme dans les textures du jeu, couleur = alpha encodé en sRGB.
#include "prompt_icons.h"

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

enum { PLAYSTATION = 1, XBOX = 2 };

std::atomic<int> g_manette{0};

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

uint32_t etat() {
    const int f = famille();
    if (!f) return 0;
    uint32_t h = 2166136261u ^ (uint32_t)f;
    for (int i = 0; i < Settings::PAD_NB; i++) h = (h ^ settings().pad[i]) * 16777619u;
    return h | 1;
}

bool est_icone(uint64_t empreinte, uint32_t w, uint32_t h) { return trouver(empreinte, w, h) != nullptr; }

bool dessiner(uint64_t empreinte, uint32_t w, uint32_t h, uint32_t niveaux, uint8_t* dst, const uint64_t* decalages) {
    const Icone* ic = trouver(empreinte, w, h);
    const int f = famille();
    if (!ic || !f) return false;
    const int entree = settings().pad[ic->action];
    if (entree <= Settings::P_AUCUNE || entree >= Settings::P_NB) return false;
    Dessin d;
    d.famille = f, d.entree = entree;
    d.H = 144, d.W = 144.0f * w / h;
    d.preparer();
    for (uint32_t l = 0; l < niveaux; l++) {
        const uint32_t pw = std::max(1u, w >> l), ph = std::max(1u, h >> l);
        const uint32_t bx = (pw + 3) / 4, by = (ph + 3) / 4;
        const float ex = d.W / pw, ey = d.H / ph;
        std::vector<uint8_t> a(pw * (size_t)ph), c(a.size());
        for (uint32_t y = 0; y < ph; y++)
            for (uint32_t x = 0; x < pw; x++) {
                const float v = d.couverture({(x + 0.5f) * ex, (y + 0.5f) * ey}, std::max(ex, ey));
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
