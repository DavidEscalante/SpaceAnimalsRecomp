// Icônes des boutons dans les invites du jeu (« (B) Retour (A) Choisir ») : remplacées, au moment où la texture est
// envoyée à la carte (vk_render.cpp, upload_packaged), par le bouton de la manette du joueur qui fait cette action
// (✕ ○ □ △, L1, LT…), d'après sa famille (celle détectée, ou controller_style) et ses pad_…. Manette Nintendo ou
// : les icônes du jeu. Quand le clavier ou la souris ont servi en dernier (ou qu'aucune manette n'est branchée) : la
// touche ou l'entrée de la souris qui fait l'action. Les nouvelles icônes sont dessinées ici, par le calcul ; rien ne
// vient du jeu hors l'empreinte qui reconnaît chacune de ses textures.
#pragma once
#include <cstdint>

namespace hos {
namespace prompt_icons {

// première manette branchée (input.cpp, à chaque lecture) : 0 aucune, 1 PlayStation, 2 Xbox, 3 Nintendo
void manette(int famille);
// dernier appareil dont le joueur s'est servi (input.cpp) : clavier et souris, ou manette
void appareil(bool clavier);
// change quand les icônes à montrer changent (réglage, manette, boutons) ; 0 : celles du jeu
uint32_t etat();
// la texture d'empreinte `empreinte` (hash_mem de sa source) est-elle une des icônes ?
bool est_icone(uint64_t empreinte, uint32_t w, uint32_t h);
// Écrit la nouvelle icône en blocs BC7 rangés ligne par ligne, niveau l à dst + decalages[l]. Faux : rien d'écrit,
// l'icône du jeu reste.
bool dessiner(uint64_t empreinte, uint32_t w, uint32_t h, uint32_t niveaux, uint8_t* dst, const uint64_t* decalages);

}  // namespace prompt_icons
}  // namespace hos
