// macOS : réglages appliqués sans relancer (2026-12-05). La taille du rendu 3D est faite de variables du moteur : il a
// une fonction pour les changer en marche (celle de son menu de réglage graphique). Le menu met les demandes dans une
// file ; un fil du jeu les passe ici, depuis nn::vi (hle_gfx.cpp, vi_refresh_rate). La fonction du moteur est reconnue à
// ses premières instructions avant d'être appelée.
#include "hos.h"
#include "live.h"

#include <cstdio>
#include <cstring>
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace hos {
namespace live {
namespace {
struct Demande { std::string nom; float f; };
std::mutex g_lk;
std::vector<Demande> g_file;
std::set<std::string> g_noms;   // gardés : le moteur pourrait conserver le pointeur du nom

constexpr uint64_t kSetFloat = 0xb6ad600, kSysteme = 0xf0e67c0;
// pacibsp ; sub sp, sp, #0x40 : début de la fonction
constexpr uint8_t kDebut[8] = {0x7f, 0x23, 0x03, 0xd5, 0xff, 0x03, 0x01, 0xd1};

uint64_t base_main() {
    for (const auto& m : g_modules)
        if (m.name == "main") return m.base;
    return 0;
}
bool lire(uint64_t a, uint64_t* v) {
    if (!a || !mem_valid(a, 8)) return false;
    memcpy(v, (const void*)a, 8);
    return true;
}
uint64_t systeme(uint64_t base) {
    uint64_t p = 0, a = 0, b = 0, s = 0;
    if (!lire(base + kSysteme, &p) || !lire(p, &a) || !lire(a + 8, &b) || !lire(b + 0xa20, &s)) return 0;
    return s;
}
}  // namespace

void set_float(const char* nom, float v) {
    std::lock_guard<std::mutex> lk(g_lk);
    g_file.push_back({nom, v});
}

void pump(CPUState* ctx) {
    thread_local bool dedans = false;   // le changement d'affichage du moteur repasse par la même pompe
    if (dedans || !ctx) return;
    std::vector<Demande> file;
    {
        std::lock_guard<std::mutex> lk(g_lk);
        if (g_file.empty()) return;
        file.swap(g_file);
    }
    const uint64_t base = base_main(), sys = base ? systeme(base) : 0;
    if (!sys || !mem_valid(base + kSetFloat, 8) || memcmp((const void*)(base + kSetFloat), kDebut, 8)) {
        HLOG("live", "engine variables cannot be changed in this version of the game (%s): applies at the next start",
             sys ? "function not recognised" : "engine not ready");
        return;
    }
    dedans = true;
    for (const Demande& d : file) {
        const std::string* nom;
        {
            std::lock_guard<std::mutex> lk(g_lk);
            nom = &*g_noms.insert(d.nom).first;
        }
        const CPUState avant = *ctx;
        ctx->x[0] = sys;
        ctx->x[1] = (uint64_t)nom->c_str();
        ctx->v[0] = V128{};
        ctx->v[0].f32[0] = d.f;
        call_guest(ctx, base + kSetFloat);
        *ctx = avant;
        HLOG("live", "%s = %.4f", nom->c_str(), d.f);
    }
    dedans = false;
}
}  // namespace live
}  // namespace hos
