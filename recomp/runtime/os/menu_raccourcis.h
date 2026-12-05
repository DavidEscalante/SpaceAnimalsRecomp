// Raccourcis à la manette (demande de David, 2026-12-05) : un bouton tenu et la croix règlent un réglage pendant la
// partie, sans ouvrir le menu. Ici, seulement ce que le jeu voit et les pas demandés ; menu.cpp applique les pas.
//
// Seuls des boutons que l'on ne tient pas pour jouer peuvent servir (celui de la bombe, View/Back, clics des sticks,
// palettes, capture, pavé ; menu.cpp écarte les autres d'après ce que chacun envoie). Un appui court garde l'action du
// bouton, rendue au relâchement ; tenu plus de kAppuiCourt, il n'est que le bouton du raccourci. Le jeu ne le voit pas
// tant qu'il est enfoncé : à l'enfoncement, un appui court et un maintien se ressemblent. Un bouton sans raccourci
// n'est pas touché.
#pragma once
#include "settings.h"

#include <cstdint>
#include <vector>

namespace hos {
namespace menu {
namespace raccourci {

enum { HAUT_BAS = 0, GAUCHE_DROITE = 1 };

inline bool tenable(int e) {
    return (e >= Settings::P_SUD && e <= Settings::P_NORD) || e == Settings::P_BACK || e == Settings::P_STICK_G || e == Settings::P_STICK_D || e == Settings::P_MISC1 ||
           (e >= Settings::P_PALETTE_D1 && e <= Settings::P_PAVE);
}
// valeur gardée dans Settings::shortcut : 0 aucun
inline int code(int entree, int axe) { return entree * 2 + axe + 1; }
inline int entree_du_code(int c) { return (c - 1) / 2; }
inline int axe_du_code(int c) { return (c - 1) % 2; }
inline uint64_t bit_du_code(int c) { return c > 0 ? uint64_t(1) << (c - 1) : 0; }

struct Pas {
    int code;       // le raccourci
    int sens;       // +1 haut ou droite, -1 bas ou gauche
    bool repete;    // croix tenue
};

constexpr uint32_t kCroix = 1u << Settings::P_HAUT | 1u << Settings::P_BAS | 1u << Settings::P_GAUCHE | 1u << Settings::P_DROITE;
constexpr uint64_t kDureeAppui = 120;   // ms : l'appui bref rendu au jeu
constexpr uint64_t kAppuiCourt = 300;   // ms : relâché avant, c'est un appui court ; après, un maintien
constexpr uint64_t kAvantRepetition = 380, kRepetition = 90;

struct Suivi {
    uint32_t avant = 0;     // entrées à la lecture précédente
    uint32_t pris = 0;      // boutons tenus que le jeu ne voit pas
    uint32_t servi = 0;     // parmi eux, ceux avec qui la croix a servi : rien à rendre au relâchement
    uint32_t cachees = 0;   // directions cachées au jeu jusqu'à leur relâchement
    uint32_t tape = 0;      // appuis brefs en cours de restitution
    uint64_t tape_fin = 0;
    uint64_t depuis[Settings::P_NB] = {};   // quand chaque bouton pris a été enfoncé
    int dir = -1, dir_code = 0;
    uint64_t dir_t = 0;

    // brut : un bit par Settings::P_* ; actifs : bit_du_code de chaque raccourci utilisable ; libre : faux quand le
    // menu est ouvert ou la manette pas lue (rien n'est retenu, rien n'est rendu). Rend les entrées que le jeu voit.
    uint32_t lire(uint32_t brut, uint64_t actifs, uint64_t t, bool libre, std::vector<Pas>& pas) {
        const uint32_t nouveaux = brut & ~avant;
        avant = brut;
        if (!libre) {
            pris = servi = cachees = tape = 0;
            dir = -1;
            return brut;
        }
        for (int e = 1; e < Settings::P_NB; e++)
            if ((nouveaux >> e & 1) && tenable(e) && (actifs & (bit_du_code(code(e, 0)) | bit_du_code(code(e, 1)))))
                // rappuyé pendant que son appui court est encore rendu : celui-ci s'arrête, pour que deux appuis rapides
                // restent deux pour le jeu
                pris |= 1u << e, servi &= ~(1u << e), tape &= ~(1u << e), depuis[e] = t;
        for (int e = 1; e < Settings::P_NB; e++)
            if (((pris & ~brut & ~servi) >> e & 1) && t - depuis[e] <= kAppuiCourt)
                tape |= 1u << e, tape_fin = t + kDureeAppui;
        pris &= brut;
        servi &= pris;
        const uint32_t croix = nouveaux & kCroix;
        if (pris && croix) {
            cachees |= croix;
            servi |= pris;
            for (int d = Settings::P_HAUT; d <= Settings::P_DROITE; d++) {
                if (!(croix >> d & 1)) continue;
                const int axe = d == Settings::P_HAUT || d == Settings::P_BAS ? HAUT_BAS : GAUCHE_DROITE;
                for (int e = 1; e < Settings::P_NB; e++) {
                    if (!(pris >> e & 1) || !(actifs & bit_du_code(code(e, axe)))) continue;
                    dir = d, dir_code = code(e, axe), dir_t = t + kAvantRepetition;
                    pas.push_back({dir_code, sens(d), false});
                    break;
                }
            }
        }
        cachees &= brut;
        if (dir >= 0) {
            if (!(brut >> dir & 1) || !(pris >> entree_du_code(dir_code) & 1)) dir = -1;
            else if (t >= dir_t) dir_t = t + kRepetition, pas.push_back({dir_code, sens(dir), true});
        }
        if (t >= tape_fin) tape = 0;
        return (brut & ~pris & ~cachees) | tape;
    }

    // boutons pris tenus assez longtemps pour n'être plus un appui court : le menu montre alors leurs raccourcis
    uint32_t maintenus(uint64_t t) const {
        uint32_t m = 0;
        for (int e = 1; e < Settings::P_NB; e++)
            if ((pris >> e & 1) && t - depuis[e] > kAppuiCourt) m |= 1u << e;
        return m;
    }

    static int sens(int d) { return d == Settings::P_HAUT || d == Settings::P_DROITE ? 1 : -1; }
};

}  // namespace raccourci
}  // namespace menu
}  // namespace hos
