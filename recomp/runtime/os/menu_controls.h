// Écran des contrôles du menu en jeu (menu_controls.cpp) : la manette dessinée, et sur chaque bouton ce qu'il envoie à
// la Switch. Dessin seulement : menu.cpp garde l'état, les entrées et les réglages, et lui donne ce qu'il montre.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "menu_ui.h"

namespace hos {
namespace menu {

// places des éléments au dernier dessin, pour la souris (menu.cpp)
enum GenreZone { Z_LIGNE, Z_ONGLET, Z_GAUCHE, Z_DROITE, Z_CURSEUR, Z_SECTION, Z_STICK, Z_CASE, Z_CASE_GAUCHE, Z_CASE_DROITE, Z_COURBE,
                 Z_TOUCHE, Z_ALERTE };   // Z_ALERTE : un bouton de la fenêtre « Quitter le jeu ? »   // la touche d'une ligne de la page du clavier : un clic la change
struct Zone {
    ImVec2 a, b;
    int genre, i;
};

namespace controls {

// famille de la manette dessinée (aussi la valeur de la clé controller_style ; 0 : auto)
enum Style { S_AUTO, S_PLAYSTATION, S_XBOX, S_NINTENDO };

// Cases de la page « disposition » : le choix de la manette, huit boutons à gauche, huit à droite, la remise par défaut,
// l'essai de la manette
enum { C_STYLE = 0, C_GAUCHE = 1, C_DROITE = 9, C_REMETTRE = 17, C_ESSAI = 18, C_NB = 19, C_PAR_COTE = 8 };

// Entrée de la manette (Settings::P_*) montrée par la case k de C_GAUCHE ou C_DROITE ; la place du stick et de la croix
// n'est pas la même d'une famille à l'autre
int entree_de_case(int style, int k);
// Ce qui est écrit sur la manette pour l'entrée e (« L2 », « LB », « Y »…), vide pour la croix et les boutons de
// façade PlayStation (des formes)
std::string ecrit_sur_manette(int style, int e);

struct Disposition {
    int style = S_XBOX;            // famille dessinée (jamais S_AUTO)
    std::string choix_style;       // « Auto (PlayStation) »
    std::string nom_style;         // « Manette »
    std::string envoie[16];        // par case (C_GAUCHE + n) : nom court du bouton de la Switch, vide : aucun
    std::string action[16];        // par case : ce que le jeu fait de ce bouton, vide : il n'en annonce rien
    std::string aussi;             // boutons de la Switch donnés à d'autres entrées (palettes…), vide sinon
    std::string remettre;          // « Remettre par défaut »
    std::string essayer;           // « Essayer la manette »
    bool essai = false;            // essai en cours : rien ne dirige le menu
    std::string essai_sortie;      // comment sortir de l'essai
    float sortie = 0;              // part du maintien qui en sort (0 à 1)
    int choix = -1;                // case choisie, -1 : aucune (la liste de gauche a la main)
    bool attente = false;          // la case choisie attend un bouton
    uint32_t appuyes = 0;          // entrées appuyées (un bit par Settings::P_*)
    float lx = 0, ly = 0, rx = 0, ry = 0;   // sticks, -1 à 1, haut = +y
    float lt = 0, rt = 0;          // gâchettes, 0 à 1
};

// Dessine la page « disposition » dans le rectangle a-b ; ajoute les places cliquables
void dessiner_disposition(ui::Ctx& c, ImVec2 a, ImVec2 b, const Disposition& d, std::vector<Zone>& zones);

// Page « sticks » : les deux sticks en direct (zones en ambre) et la courbe de réponse de celui qu'on règle
struct Sticks {
    float x[2] = {0, 0}, y[2] = {0, 0};   // sans zone morte, -1 à 1, haut = +y
    int reponse[2] = {0, 0};              // stick::Reponse
    int interieure[2] = {10, 10}, exterieure[2] = {95, 95};   // en % (réponse d'origine : fixes, données quand même)
    int points[2][3] = {{25, 50, 75}, {25, 50, 75}};          // courbe sur mesure
    int point_choisi = -1;   // celui de la ligne choisie
    int vu = 0;                           // celui qu'on règle
    std::string nom[2], titre_reponse, nom_reponse, entree_sortie;
};
void dessiner_sticks(ui::Ctx& c, ImVec2 a, ImVec2 b, const Sticks& d, std::vector<Zone>& zones);

// Page de la courbe sur mesure : le stick qu'on règle à gauche, sa courbe en grand (cliquable) à droite
void dessiner_courbe(ui::Ctx& c, ImVec2 a, ImVec2 b, const Sticks& d, std::vector<Zone>& zones);

// Page « gâchettes » : la course de chacune en direct, et son point d'appui
struct Gachettes {
    float course[2] = {0, 0};   // 0 à 1
    int appui[2] = {24, 24};    // en %
    int choisie = -1;           // celle de la ligne choisie
    std::string nom[2], appuyee;
};
void dessiner_gachettes(ui::Ctx& c, ImVec2 a, ImVec2 b, const Gachettes& d);


// Page « clavier · souris » : un clavier dessiné avec, sur chaque touche réglée, ce qu'elle fait dans le jeu, et une
// souris dessinée avec ce que fait chacune de ses entrées
struct ClavierSouris {
    struct Entree {              // ce qu'une touche fait
        std::string action;      // ce que le jeu en fait (« Tir »), vide : il n'en annonce rien
        std::string pad;         // nom court du bouton de la Switch (« A », « ZL », « SL »)
        int direction = -1;      // pour une croix ou un stick : 0 gauche, 1 droite, 2 haut, 3 bas ; -1 : un bouton
        int groupe = 0;          // 0 bouton, 1 croix, 2 stick gauche, 3 stick droit
        std::string modif;       // modificateurs demandés (« Maj+ »), vide : aucun
        bool implicite = false;  // faite sans être réglée (mode piloter : Maj gauche et Espace)
    };
    struct Touche {
        int code = 0;            // scancode (0xE0xx : touche étendue)
        std::vector<Entree> fait;
    };
    struct Souris {
        std::string nom;         // « Clic gauche »
        std::string action;      // ce que le jeu en fait, ou le bouton de la Switch s'il n'en annonce rien ; vide : rien
        std::string pad;         // nom court du bouton de la Switch, vide : aucun
    };
    std::vector<Touche> touches;         // les touches réglées (une par code)
    std::vector<std::pair<int, std::string>> noms;   // nom de chaque touche du dessin, dans le clavier du joueur
    Souris souris[7];            // gauche, droit, milieu, arrière, avant, molette haut, molette bas
    bool souris_active = false;
    std::string titre_clavier, titre_souris, mouvement, autres;
};
// les touches du dessin (pour que menu.cpp en donne les noms)
std::vector<int> touches_du_dessin();
void dessiner_clavier_souris(ui::Ctx& c, ImVec2 a, ImVec2 b, const ClavierSouris& d);

}  // namespace controls
}  // namespace menu
}  // namespace hos
