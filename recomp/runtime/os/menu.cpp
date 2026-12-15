// Menu en jeu : voir menu.h. Ce fichier tient les lignes du menu, ses entrées (clavier, manette, souris) et son dessin
// sur les listes de Dear ImGui ; il ne dépend ni de Windows ni de Vulkan (services de l'hôte : menu.h, espace hote).
//
// Haut et Bas choisissent une ligne, Gauche et Droite changent sa valeur, Q et E (L et R à la manette) changent
// d'onglet, Entrée (le bouton donné à A) valide ou ouvre une page, Échap (le bouton donné à B) revient ou ferme.
// Souris : la ligne sous le curseur est choisie ; un clic sur un onglet le montre, sur la moitié gauche ou droite d'une
// valeur la change, sur la piste d'un curseur le règle ; la molette fait défiler ; un clic droit revient. Le dessin
// note la place de chaque élément (g_zones) et la souris est essayée contre ces places.
//
// Les réglages qui valent tout de suite sont écrits dans les réglages en service (settings_vivants) ; ceux que le jeu
// ne lit qu'au démarrage sont marqués d'une mention discrète, qui passe à l'ambre tant que leur valeur n'est pas celle du départ. Tout
// ce que le joueur a changé est écrit dans recomp.ini à la fermeture du menu (settings_enregistrer).
#include "rumble_hd.h"
#include "menu.h"

#include "audio_out.h"
#include "gfx.h"
#include "menu_controls.h"
#include "menu_raccourcis.h"
#include "stick_response.h"
#include "maj_mac.h"
#include "menu_ui.h"
#include "scanline.h"
#ifdef __APPLE__
#include "live.h"
#endif
#include "settings.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace hos {
namespace mfx {
bool en_service(uint32_t* rw, uint32_t* rh, uint32_t* ow, uint32_t* oh);   // metalfx.cpp (metalfx.h demande Vulkan)
}
namespace fsr {
bool en_service(uint32_t* rw, uint32_t* rh, uint32_t* ow, uint32_t* oh);   // fsr.cpp
}
namespace menu {
namespace {

// touches virtuelles de Windows que le menu lit (winuser.h, VK_*)
enum : unsigned {
    TV_RETOUR = 0x08, TV_TAB = 0x09, TV_ENTREE = 0x0D, TV_ECHAP = 0x1B, TV_ESPACE = 0x20, TV_PAGE_HAUT = 0x21,
    TV_PAGE_BAS = 0x22, TV_GAUCHE = 0x25, TV_HAUT = 0x26, TV_DROITE = 0x27, TV_BAS = 0x28, TV_INSER = 0x2D,
    TV_SUPPR = 0x2E, TV_E = 0x45, TV_Q = 0x51, TV_F1 = 0x70,
};
constexpr unsigned SC_INSER = 0xE052;   // scancode de la touche Inser

// ---------------------------------------------------------------- textes (français, anglais)
struct Texte {
    const char* cle;
    const char* fr;
    const char* en;
};
const Texte TEXTES[] = {
    {"titre", "RÉGLAGES", "SETTINGS"},
    {"jeu_nom", "STARFOX REMAKE  [RECOMPILED]", "STARFOX REMAKE  [RECOMPILED]"},
    {"o_graphismes", "GRAPHISMES", "GRAPHICS"},
    {"o_controles", "CONTRÔLES", "CONTROLS"},
    {"o_jeu", "JEU", "GAME"},
    {"p_clavier", "TOUCHES DU CLAVIER", "KEYBOARD KEYS"},
    {"p_courbe", "VOTRE COURBE", "YOUR CURVE"},
    {"dessiner_courbe", "Dessiner la courbe", "Draw the curve"},
    {"dessiner_courbe_aide",
     "Trois points à déplacer : ce que le jeu reçoit quand le stick est au quart, à la moitié et aux trois quarts.",
     "Three points to move: what the game gets with the stick a quarter, half and three quarters of the way."},
    // graphismes
    {"aff", "Affichage", "Display"},
    {"aff_plein", "Plein écran", "Full screen"},
    {"aff_fenetre", "Fenêtré", "Windowed"},
    {"aff_aide", "Plein écran sans bordure, image pixel pour pixel, ou fenêtre. Alt+Entrée et F11 basculent aussi.",
     "Borderless full screen, pixel for pixel, or a window. Alt+Enter and F11 toggle it too."},
    {"res", "Résolution", "Resolution"},
    {"res_auto", "Auto (écran)", "Auto (screen)"},
    {"res_aide", "Taille de l'image que le jeu dessine. Auto : celle de votre écran.",
     "Size of the picture the game draws. Auto: your screen's."},
    {"hz", "Limite d'images par seconde", "Frame rate limit"},
#ifdef __APPLE__
    {"hz_aide", "Le jeu ne dépasse pas ce nombre d'images par seconde. Illimitée (tout à gauche) : aussi vite que la machine le peut.",
     "The game runs at no more than this many frames per second. Unlimited (far left): as fast as the machine can."},
    {"hz_illimite", "Illimitée", "Unlimited"},
#else
    {"hz_aide", "Le jeu ne dépasse pas ce nombre d'images par seconde.", "The game runs at no more than this many frames per second."},
#endif
    {"vsync", "Synchro verticale", "VSync"},
    {"vsync_aide", "Balayage (expérimental) : cache la déchirure en inversant l'image à un point fixe du balayage de l'écran. "
                   "La cadence devient une fraction entière de celle de l'écran.",
     "Scanline (experimental): hides tearing by flipping each frame at a fixed point of the screen's refresh. "
     "The frame rate becomes the screen's refresh divided by a whole number."},
    {"vsync_balayage", "Balayage", "Scanline"},
    {"vsync_cadence", "En balayage : ", "With Scanline: "},
    {"vsync_cadence_2", " img/s sur un écran à ", " fps on a screen at "},
    {"position", "Position de la déchirure", "Tear line position"},
    {"position_aide", "Les bandes des bords changent de couleur à chaque image : une coupure en travers est la déchirure. "
                      "Poussez-la hors de l'écran. Aucune coupure à aucune valeur : macOS ne déchire pas l'image.",
     "The edge bars change colour every frame: a break across them is the tear line. Push it off the screen. "
     "No break at any value: macOS is not tearing the picture."},
    {"cadence", "Cadence régulière", "Frame pacing"},
    {"cadence_aide", "Chaque image est montrée à un instant fixe, pour un défilement régulier. À désactiver si l'image saccade.",
     "Each frame is shown at a fixed instant, for smooth scrolling. Turn it off if the picture stutters."},
    {"hdr", "HDR", "HDR"},
    {"hdr_aide", "Essayé sur un seul écran de 400 nits. Auto : activé quand l'écran est en HDR au lancement.",
     "Tested on one 400-nit screen. Auto: on when the screen is in HDR at start."},
    {"hdr_pic", "Luminosité max de l'écran", "Screen peak brightness"},
    {"hdr_pic_aide", "La luminosité maximale de votre écran en HDR, en nits. Auto : ce que l'écran annonce, sinon 400. Le jeu y ajuste ses hautes lumières.",
     "Your screen's maximum HDR brightness, in nits. Auto: what the screen reports, otherwise 400. The game fits its highlights to it."},
    {"hdr_pic_auto", "Auto", "Auto"},
#ifdef __APPLE__
    {"tons", "Courbe HDR", "HDR tone mapping"},
    {"tons_aide",
     "Comment les fortes lumières sont ramenées à votre écran. Jeu : l'original. PsychoV35 et Reinhard : même luminosité, "
     "couleurs vives traitées autrement. Hable : lumières plus éclatantes. HDR seulement.",
     "How strong light is fitted to your screen. Game: the original. PsychoV35 and Reinhard: same brightness, bright colours "
     "handled differently. Hable: punchier highlights. HDR only."},
    {"tons_jeu", "Jeu (original)", "Game (original)"},
    {"hdr_contraste", "Contraste HDR", "HDR contrast"},
    {"hdr_contraste_aide", "100 % : celui du jeu. HDR seulement.", "100 %: the game's own. HDR only."},
#endif
    {"brouillard", "Brouillard", "Fog"},
    {"brouillard_aide", "Brouillard volumétrique du jeu. Désactivé : bien plus rapide sur une petite carte graphique (Steam Deck).",
     "The game's volumetric fog. Off: much faster on a small graphics card (Steam Deck)."},
    {"souris_mode", "Souris", "Mouse"},
    {"souris_mode_aide",
     "Piloter : la souris pousse le stick gauche. Clic gauche tir, droit bombe, milieu vue, molette looping et demi-tour, "
     "Maj accélère, Espace freine. Viser : la visée à la souris du jeu (Joy-Con 2). Cliquez dans le jeu ; F9 rend le curseur.",
     "Steer: the mouse moves the left stick. Left click fires, right bombs, middle changes view, wheel somersaults and "
     "U-turns, Shift boosts, Space brakes. Aim: the game's own Joy-Con 2 mouse aiming. Click in the game; F9 frees the cursor."},
    {"souris_non", "Non", "Off"},
    {"souris_pilote", "Piloter", "Steer the ship"},
    {"souris_vise", "Viser (jeu)", "Game's aiming"},
    {"souris_vitesse", "Sensibilité de la souris", "Mouse sensitivity"},
    {"souris_vitesse_aide", "Plus haut : un petit mouvement suffit.", "Higher: a smaller movement goes further."},
    {"souris_centre", "Retour au centre", "Return to centre"},
    {"souris_centre_aide",
     "Piloter : comment le stick revient quand la souris s'arrête. Aucun : il reste où vous l'avez mis.",
     "Steering: how the stick comes back when the mouse stops. Off: it stays where you put it."},
    {"souris_inverse", "Inverser haut/bas", "Invert up/down"},
    {"souris_inverse_aide", "Oui : souris vers le haut, comme le stick vers le bas. Vaut aussi dans les menus du jeu.",
     "Yes: moving the mouse up pushes the stick down. This applies in the game's menus too."},
    {"centre_0", "Aucun", "Off"},
    {"centre_1", "Doux", "Gentle"},
    {"centre_2", "Vif", "Quick"},
#ifdef __APPLE__
    {"echelle", "Résolution de rendu", "Render resolution"},
#else
    {"echelle", "Rendu 3D", "3D rendering"},
#endif
#ifdef __APPLE__
    {"echelle_aide",
     "Taille à laquelle la 3D est dessinée, avant d'être agrandie à celle de l'écran. Plus bas : plus rapide, moins net. "
     "Avec un agrandisseur, la qualité ci-dessus la choisit ; prenez Perso pour la régler vous-même. Vaut dès que vous "
     "cessez de régler.",
     "Size the 3D is drawn at, before being enlarged to your screen. Lower: faster, softer. With an upscaler, the quality "
     "above picks it; choose Custom there to set it yourself. Applies when you stop adjusting."},
#else
    {"echelle_aide",
     "Échelle du rendu 3D. Sous 100 % (expérimental), la 3D est rendue plus petite puis agrandie : plus rapide, moins net. "
     "Sans effet quand le DLSS ou le FSR agrandit l'image.",
     "Scale of the 3D rendering. Below 100% (experimental), 3D is rendered smaller then enlarged: faster, less sharp. "
     "No effect when DLSS or FSR enlarges the picture."},
#endif
    {"dlss", "DLSS (NVIDIA)", "DLSS (NVIDIA)"},
#ifdef _WIN32
    {"dlss_aide",
     "Remplace l'anticrénelage du jeu. Cartes NVIDIA RTX seulement, avec nvngx_dlss.dll à côté du jeu. De Qualité à "
     "Ultra perf. : mise à l'échelle expérimentale, la 3D est rendue plus petite puis agrandie.",
     "Replaces the game's anti-aliasing. NVIDIA RTX cards only, with nvngx_dlss.dll next to the game. Quality to "
     "Ultra Perf.: experimental upscaling, 3D is rendered smaller then enlarged."},
#else   // (bibliothèque du paquet, outils/dlss : dlss.cpp, a_le_dlss)
    {"dlss_aide",
     "Remplace l'anticrénelage du jeu. Cartes NVIDIA RTX seulement, avec le pilote NVIDIA. De Qualité à "
     "Ultra perf. : mise à l'échelle expérimentale, la 3D est rendue plus petite puis agrandie.",
     "Replaces the game's anti-aliasing. NVIDIA RTX cards only, with the NVIDIA driver. Quality to "
     "Ultra Perf.: experimental upscaling, 3D is rendered smaller then enlarged."},
#endif
    {"non", "Désactivé", "Off"},
    {"oui", "Activé", "On"},
    {"dlss_dlaa", "DLAA (natif)", "DLAA (native)"},
    {"q_qualite", "Qualité (67 %)", "Quality (67%)"},
    {"dlss_equilibre", "Équilibré (58 %)", "Balanced (58%)"},
    {"q_perf", "Performances (50 %)", "Performance (50%)"},
    {"q_ultra", "Ultra perf. (33 %)", "Ultra Perf. (33%)"},
    {"dlss_modele", "Modèle DLSS", "DLSS model"},
    {"dlss_4", "DLSS 4 (modèle K)", "DLSS 4 (model K)"},
    {"dlss_45", "DLSS 4.5 (modèle M)", "DLSS 4.5 (model M)"},
    {"dlss_modele_aide", "Réseau du DLSS. 4.5 : plus fin, plus coûteux.", "The DLSS network. 4.5: sharper, costlier."},
    {"fsr", "FSR (AMD)", "FSR (AMD)"},
    {"fsr_natif", "Natif (100 %)", "Native (100%)"},
    {"fsr_equilibre", "Équilibré (59 %)", "Balanced (59%)"},
    {"fsr_aide",
     "Remplace l'anticrénelage du jeu, sur toute carte graphique. Sans effet quand le DLSS sert (carte NVIDIA RTX). De "
     "Qualité à Ultra perf. : mise à l'échelle expérimentale.",
     "Replaces the game's anti-aliasing, on any graphics card. No effect when DLSS is used (NVIDIA RTX card). Quality to "
     "Ultra Perf.: experimental upscaling."},
    {"fsr_version", "Version FSR", "FSR version"},
    {"auto", "Auto", "Auto"},
    {"fsr_version_aide", "Auto : FSR 4 sur les cartes AMD qui le proposent, sinon FSR 3.1.",
     "Auto: FSR 4 on the AMD cards that offer it, FSR 3.1 otherwise."},
    {"nettete", "Netteté du FSR", "FSR sharpening"},
    {"nettete_aide", "Netteté ajoutée par le FSR. Vaut tout de suite ; sans effet quand le FSR ne sert pas.",
     "Sharpening added by FSR. Applies at once; no effect when FSR is not in use."},
    {"sans_fsr", "Avec le FSR seulement", "With FSR only"},
    {"textures", "Détail des textures", "Texture detail"},
    {"textures_aide",
     "Textures plus nettes quand la 3D est rendue plus petite que l'écran. Trop net, les détails fins peuvent "
     "scintiller en mouvement. Vaut tout de suite.",
     "Sharper textures when 3D is rendered smaller than the screen. Pushed too far, fine detail may shimmer in "
     "motion. Applies at once."},
    {"textures_0", "Celui du jeu", "Game default"},
    {"textures_1", "Net", "Sharp"},
    {"textures_2", "Le plus net", "Sharpest"},
    {"sans_agrandissement", "Sous 100 % seulement", "Below 100% only"},
    {"agrandisseur", "Méthode de mise à l'échelle", "Resolution scaling method"},
    {"qualite", "Qualité d'agrandissement", "Upscaling quality"},
    {"qualite_aide",
     "Choisit la résolution de rendu : Natif 100 %, Qualité 67 %, Équilibré 59 %, Performances 50 %, ou Perso pour la "
     "régler vous-même. Vaut dès que vous cessez de régler.",
     "Picks the render resolution: Native 100%, Quality 67%, Balanced 59%, Performance 50%, or Custom to set it yourself. "
     "Applies when you stop adjusting."},
    {"q_natif", "Natif", "Native"},
    {"q_qual", "Qualité", "Quality"},
    {"q_equi", "Équilibré", "Balanced"},
    {"q_perfo", "Performances", "Performance"},
    {"q_perso", "Perso", "Custom"},
    {"sans_methode", "Avec un agrandisseur seulement", "With an upscaler only"},
    {"agrandisseur_aide",
     "Qui agrandit la 3D quand elle est dessinée plus petite que l'écran (« Résolution de rendu » ci-dessous). Aucun : le jeu seul. "
     "MetalFX (Apple) ou FSR (AMD) remplacent aussi son anticrénelage, y compris à 100 %.",
     "What enlarges the 3D when it is drawn smaller than your screen (render resolution below). None: the game on its own. "
     "MetalFX (Apple) or FSR (AMD) also replace its anti-aliasing, even at 100%."},
    {"sans_moteur", "Aucun", "None"},
    {"aucune", "Aucune", "Off"},
    {"carte", "Carte graphique", "Graphics card"},
    {"carte_auto", "Automatique", "Automatic"},
    {"carte_aide",
     "Automatique : la carte dédiée qui a le plus de mémoire vidéo. Changer de carte refait la préparation des shaders "
     "au lancement suivant.",
     "Automatic: the dedicated card with the most video memory. Changing the card redoes the shader preparation at the "
     "next launch."},
    {"en_service", "En service : ", "In use: "},
    {"carte_service", "Carte : ", "Card: "},
    // contrôles
    {"vib", "Vibrations", "Rumble"},
    {"vib_aide", "Intensité des vibrations de la manette (Xbox, PlayStation 4 et 5, Pro de la Switch).",
     "Strength of the controller's rumble (Xbox, PlayStation 4 and 5, Switch Pro)."},
    // contrôles : les sections de la page, la manette dessinée
    {"sec_0", "DISPOSITION", "LAYOUT"},
    {"sec_1", "STICKS", "STICKS"},
    {"sec_2", "GÂCHETTES", "TRIGGERS"},
    {"sec_3", "VIBRATIONS", "VIBRATION"},
    {"sec_4", "CLAVIER · SOURIS", "KEYS · MOUSE"},
    {"sec_0_aide", "La manette, et ce que chaque bouton fait dans le jeu.", "The controller, and what each button does in the game."},
    {"sec_1_aide", "Zones mortes et réponse des sticks.", "Stick deadzones and response."},
    {"sec_2_aide", "Point d'appui des gâchettes.", "Where the triggers register a press."},
    {"sec_3_aide", "Les vibrations de la manette.", "The controller's rumble."},
    {"sec_4_aide", "Le jeu au clavier et à la souris.", "Playing with the keyboard and mouse."},
    {"kb_titre", "Clavier", "Keyboard"},
    {"kb_souris", "Souris", "Mouse"},
    {"kb_m0", "Clic gauche", "Left click"},
    {"kb_m1", "Clic droit", "Right click"},
    {"kb_m2", "Clic molette", "Wheel click"},
    {"kb_m3", "Bouton arrière", "Back button"},
    {"kb_m4", "Bouton avant", "Forward button"},
    {"kb_m5", "Molette haut", "Wheel up"},
    {"kb_m6", "Molette bas", "Wheel down"},
    {"kb_pilote", "Le mouvement de la souris pousse le stick gauche : il pilote.", "Moving the mouse pushes the left stick: it steers."},
    {"kb_vise", "Le mouvement de la souris vise (souris du jeu).", "Moving the mouse aims (the game's own mouse)."},
    {"kb_non", "Souris désactivée : réglez « Souris » ci-dessous.", "Mouse off: change \u201cMouse\u201d below."},
    {"kb_autres", "Autres touches réglées :", "Other keys set:"},
    {"cote_g", "Gauche", "Left"},
    {"cote_d", "Droit", "Right"},
    {"stick_g", "STICK GAUCHE", "LEFT STICK"},
    {"stick_d", "STICK DROIT", "RIGHT STICK"},
    {"gachette_g", "GÂCHETTE GAUCHE", "LEFT TRIGGER"},
    {"gachette_d", "GÂCHETTE DROITE", "RIGHT TRIGGER"},
    {"reponse", "RÉPONSE", "RESPONSE"},
    {"appuyee", "APPUYÉE", "PRESSED"},
    {"entree_sortie", "stick → jeu", "stick → game"},
    {"stick_vu", "Stick à régler", "Stick to set up"},
    {"stick_vu_aide",
     "Le stick dont les réglages sont montrés ci-dessous. Les deux bougent à l'écran avec la manette.",
     "Which stick the settings below are for. Both move on screen with your controller."},
    {"courbe", "Réponse", "Response"},
    {"courbe_0", "D'origine", "Original"},
    {"courbe_1", "Précise", "Precise"},
    {"courbe_2", "Linéaire", "Linear"},
    {"courbe_3", "Vive", "Quick"},
    {"courbe_4", "Sur mesure", "Custom"},
    {"point_1", "Courbe à 25 %", "Curve at 25%"},
    {"point_2", "Courbe à 50 %", "Curve at 50%"},
    {"point_3", "Courbe à 75 %", "Curve at 75%"},
    {"point_1_aide",
     "Ce que le jeu reçoit quand le stick est au quart de sa course. Plus bas : plus fin pour les petites corrections.",
     "What the game gets with the stick a quarter of the way. Lower: finer for small corrections."},
    {"point_2_aide",
     "Ce que le jeu reçoit quand le stick est à mi-course.",
     "What the game gets with the stick halfway."},
    {"point_3_aide",
     "Ce que le jeu reçoit aux trois quarts de la course. Plus haut : le plein virage arrive plus tôt.",
     "What the game gets three quarters of the way. Higher: you reach a hard turn sooner."},
    {"courbe_aide",
     "D'origine : comme jusqu'ici. Précise : plus fine près du centre, pour viser. Linéaire : le jeu reçoit ce que fait le stick. "
     "Vive : plus forte dès le début. Sur mesure : vous dessinez la courbe.",
     "Original: as before. Precise: finer near the centre, for aiming. Linear: the game gets what the stick does. "
     "Quick: stronger from the start. Custom: you draw the curve."},
    {"zone", "Zone morte", "Deadzone"},
    {"zone_aide",
     "La course ignorée au centre (en ambre). Montez-la si le vaisseau dérive quand vous ne touchez pas au stick.",
     "Travel ignored around the centre (amber). Raise it if the ship drifts while you are not touching the stick."},
    {"bord", "Limite extérieure", "Outer limit"},
    {"bord_aide",
     "Au-delà, le jeu reçoit le stick à fond. Baissez-la si votre stick n'atteint pas le bord du cercle.",
     "Past this, the game gets the stick fully pushed. Lower it if your stick does not reach the edge of the circle."},
    {"fixe", "(fixe)", "(fixed)"},
    {"zones_fixes",
     "La réponse d'origine a sa zone morte fixe. Choisissez une autre réponse pour la régler.",
     "The original response has a fixed deadzone. Choose another response to adjust it."},
    {"sticks_essai", "Les sticks sont libres pour l'essai : choisissez avec la croix.",
     "The sticks are free to try out here: use the D-pad to move around the menu."},
    {"remettre_sticks", "Remettre les sticks", "Reset sticks"},
    {"remettre_sticks_aide", "Les deux sticks reprennent la réponse d'origine.", "Both sticks go back to the original response."},
    {"appui_g", "Appui de la gâchette gauche", "Left trigger press point"},
    {"appui_d", "Appui de la gâchette droite", "Right trigger press point"},
    {"appui_g_aide",
     "La course à partir de laquelle la gâchette compte comme appuyée. Plus bas : réagit plus tôt.",
     "How far the trigger has to travel to count as pressed. Lower: it reacts sooner."},
    {"appui_d_aide",
     "La course à partir de laquelle la gâchette compte comme appuyée. Plus bas : réagit plus tôt.",
     "How far the trigger has to travel to count as pressed. Lower: it reacts sooner."},
    {"remettre_gachettes", "Remettre les gâchettes", "Reset triggers"},
    {"remettre_gachettes_aide", "Les deux points d'appui d'origine.", "Both press points go back to the original."},
    {"style_nom", "Manette", "Controller"},
    {"style_aucune", "aucune détectée", "none detected"},
    {"style_aide",
     "La manette dessinée, ses symboles. Auto : celle détectée. Seul le dessin change, pas ce que font les boutons.",
     "The controller drawn here and its symbols. Auto: the one detected. Only the picture changes, not what the buttons do."},
    {"ps_1", "Croix", "Cross"},
    {"ps_2", "Rond", "Circle"},
    {"ps_3", "Carré", "Square"},
    {"ps_4", "Triangle", "Triangle"},
    {"envoie", " envoie Switch ", " sends Switch "},
    {"envoie_suite",
     " au jeu. Entrée : appuyez ensuite sur le bouton qui doit l'envoyer à sa place ; les deux échangent.",
     " to the game. Enter: then press the button that should send it instead; the two swap."},
    // ce que fait chaque bouton de la Switch (clé : Settings::K_*), repris de l'écran des commandes du jeu (Arwing)
    {"act_0", "Tir", "Shoot"},
    {"act_1", "Frein", "Brake"},
    {"act_2", "Accélérer", "Boost"},
    {"act_2_k", "Accél.", "Boost"},   // sur une touche du dessin du clavier (place comptée)
    {"act_3", "Bombe", "Bomb"},
    {"act_4", "Incliner G", "Tilt left"},
    {"act_5", "Incliner D", "Tilt right"},
    {"act_8", "Pause", "Pause"},
    {"act_9", "Vue", "Camera"},
    {"act_12", "Looping", "Somersault"},
    {"act_13", "Demi-tour", "U-turn"},
    {"act_15", "Répondre", "Answer"},
    {"act_0_aide", "Tir (maintenu : tir chargé)", "Shoot (hold: charge shot)"},
    {"act_1_aide", "Frein", "Brake"},
    {"act_2_aide", "Accélérer", "Boost"},
    {"act_3_aide", "Bombe", "Bomb"},
    {"act_4_aide", "Incliner à gauche (deux fois : tonneau)", "Tilt left (press twice: barrel roll)"},
    {"act_5_aide", "Incliner à droite (deux fois : tonneau)", "Tilt right (press twice: barrel roll)"},
    {"act_8_aide", "Pause", "Pause"},
    {"act_9_aide", "Changer de vue", "Change view"},
    {"act_12_aide", "Looping", "Somersault"},
    {"act_13_aide", "Demi-tour (en combat à 360°)", "U-turn (in All-Range Mode)"},
    {"act_15_aide", "Répondre à un message", "Answer a message"},
    {"envoie_action", ". Envoie Switch ", ". Sends Switch "},
    {"envoie_action_suite",
     ". Entrée : appuyez ensuite sur le bouton qui doit le faire à sa place ; les deux échangent.",
     ". Enter: then press the button that should do this instead; the two swap."},
    {"attend_action", "Appuyez sur le bouton de la manette pour : ", "Press the controller button for: "},
    {"envoie_rien",
     " n'envoie rien. Entrée : appuyez ensuite sur le bouton dont il doit prendre la place.",
     " sends nothing. Enter: then press the button whose job it should take."},
    {"attend", "Appuyez sur le bouton de la manette qui doit envoyer Switch ", "Press the controller button that should send Switch "},
    {"attend_rien", "Appuyez sur le bouton dont il doit prendre la place", "Press the button whose job it should take"},
    {"attend_fin", ". Échap : annuler.", ". Esc: cancel."},
    {"aussi", "Aussi : ", "Also: "},
    {"c_10", "stick G", "L stick"},
    {"c_11", "stick D", "R stick"},
    {"c_12", "croix ↑", "D-pad ↑"},
    {"c_13", "croix ↓", "D-pad ↓"},
    {"c_14", "croix ←", "D-pad ←"},
    {"c_15", "croix →", "D-pad →"},
    {"remettre_manette", "Remettre les boutons", "Reset buttons"},
    {"essayer", "Essayer la manette", "Test the controller"},
    {"essayer_aide",
     "Appuyez sur tout ce que vous voulez : la manette dessinée montre ce que chaque bouton fait, et rien ne bouge dans le "
     "menu. Raccourci : Back / Share.",
     "Press anything you like: the drawing shows what each button does, and nothing in the menu moves. Shortcut: Back / Share."},
    {"essai_aide",
     "Essai en cours : boutons, sticks et gâchettes s'allument sur le dessin. Rien d'autre ne réagit.",
     "Testing: buttons, sticks and triggers light up on the drawing. Nothing else reacts."},
    {"essai_sortie", "Maintenez Retour (ou Échap) pour sortir", "Hold Back (or press Esc) to leave"},
    {"i_essayer", "Essayer", "Test"},
    {"echange", "Échangé : ", "Swapped: "},
    {"echange_suite", " utilise maintenant ", " now uses "},
    {"disposition_croix", "Le stick ne dirige pas ici : utilisez la croix.", "The stick does not steer the menu here: use the D-pad."},
    {"clavier", "Touches du clavier", "Keyboard keys"},
    {"clavier_aide", "Quelle touche fait chaque bouton de la Switch et chaque direction des sticks. Vaut tout de suite.",
     "Which key presses each Switch button and each stick direction. Applies at once."},
    {"defaut", "Par défaut", "Default"},
    {"perso_f", "Personnalisées", "Custom"},
    {"remettre", "Remettre par défaut", "Reset to defaults"},
    {"remettre_aide", "Remet la disposition d'origine.", "Puts the original layout back."},
    {"ligne_clavier_aide",
     "Entrée, ou un clic sur la touche : appuyez ensuite sur la touche voulue ; si elle était prise, les deux échangent.",
     "Enter, or click the key: then press the key you want; if it was in use, the two swap."},
    {"attente_touche", "Appuyez sur une touche…", "Press a key…"},
    {"attente_touche_aide", "Appuyez sur la touche voulue. Échap : annuler. Suppr : aucune touche.",
     "Press the key you want. Esc: cancel. Delete: no key."},
    {"aucune_touche", "Aucune", "None"},
    // jeu
    {"volume", "Volume", "Volume"},
    {"volume_aide", "Volume du jeu.", "The game's volume."},
    {"volume_partie", "Gardé pour cette partie seulement : le jeu n'a pas été lancé par le launcher.",
     "Kept for this session only: the game was not started by the launcher."},
    {"muet", "Muet", "Mute"},
    {"langue", "Langue du jeu", "Game language"},
    {"langue_auto", "Auto (Windows)", "Auto (Windows)"},
    {"langue_aide", "Textes et voix du jeu. Auto : la langue de Windows.", "The game's text and voices. Auto: the Windows language."},
    {"invites", "Boutons à l'écran", "Button prompts"},
    {"invites_aide",
     "Automatique : les invites du jeu montrent ce que vous utilisez, touches et souris ou boutons de votre manette "
     "PlayStation ou Xbox, d'après vos réglages. Switch : les icônes d'origine.",
     "Automatic: the game's prompts show what you are using, keys and mouse or your PlayStation or Xbox buttons, "
     "following your settings. Switch: the original icons."},
    {"invites_manette", "Automatique", "Automatic"},
    {"fps", "Compteur d'images", "FPS counter"},
    {"fps_aide", "Images par seconde, dans le coin de l'image.", "Frames per second, in the corner of the picture."},
    {"taille", "Taille du menu", "Menu size"},
    {"taille_1", "Petit", "Small"},
    {"taille_2", "Moyen", "Medium"},
    {"taille_3", "Grand", "Large"},
    {"couleurs", "Couleurs du menu", "Menu colours"},
    {"couleurs_0", "Cockpit", "Cockpit"},
    {"couleurs_1", "Menthe", "Mint"},
    {"couleurs_aide", "Cockpit : orange sur graphite. Menthe : vert d'eau sur bleu nuit.",
     "Cockpit: orange on graphite. Mint: sea green on midnight blue."},
    {"taille_aide", "Taille de ce menu et du compteur d'images. Grand : pour un téléviseur, de loin.",
     "Size of this menu and of the FPS counter. Large: for a TV, from a distance."},
    {"quitter", "Quitter le jeu", "Quit the game"},
    {"quitter_aide", "Ferme le jeu. Ce que le jeu n'a pas sauvegardé est perdu.", "Closes the game. What the game has not saved is lost."},
    {"confirmer", "Confirmer ?", "Confirm?"},
    {"q_titre", "Quitter le jeu ?", "Quit the game?"},
    {"q_non", "Non", "No"},
    {"q_relancer", "Redémarrer", "Restart"},
    {"q_oui", "Oui", "Yes"},
    {"q_non_aide", "Revenir au menu.", "Back to the menu."},
    {"q_relancer_aide", "Ferme le jeu et le relance aussitôt : les changements en attente s'appliquent.",
     "Closes the game and starts it again: changes waiting for a restart apply."},
    {"q_oui_aide", "Ferme le jeu. Ce que le jeu n'a pas sauvegardé est perdu.", "Closes the game. What the game has not saved is lost."},
    {"ouvrir", "Changer", "Change"},
    // communs
    {"dem_titre", "STAR FOX RECOMP", "STAR FOX RECOMP"},
    {"dem_jouer", "Jouer", "Play"},
    {"dem_reglages", "Réglages", "Settings"},
    {"dem_montrer", "Montrer cet écran", "Show this screen"},
    {"dem_quitter", "Quitter", "Quit"},
    {"dem_jouer_aide", "Lance le jeu avec vos réglages.", "Starts the game with your settings."},
    {"dem_reglages_aide", "Les mêmes réglages qu'avec F1 en jeu, sans avoir à relancer.",
     "The same settings as F1 in the game, with no restart needed."},
    {"dem_montrer_aide", "Non : le jeu démarre directement. Se remet avec start_screen = true dans recomp.ini ou F1, onglet Jeu.",
     "Off: the game starts straight away. Turn it back on with F1, Game tab."},
    {"dem_quitter_aide", "Ferme sans lancer le jeu.", "Closes without starting the game."},
    {"dem_note", "Vos changements valent quand vous appuyez sur Jouer.", "Your changes take effect when you press Play."},
    {"hd_vib", "Vibration HD", "HD rumble"},
    {"hd_vib_aide", "Les vibrations refaites pour la manette en main (RenHDrum). Auto : DualSense et Pro de la Switch "
     "seulement. Non : les vibrations d'origine du portage.",
     "The rumble rebuilt for your controller (RenHDrum). Auto: DualSense and Switch Pro only. "
     "Off: the port's own rumble."},
    {"hd_non", "Non", "Off"},
    {"hd_auto", "Auto", "Auto"},
    {"hd_toutes", "Toutes", "All"},
    {"maj", "Signaler les nouveautés", "Check for new versions"},
    {"maj_aide", "Au lancement, demande à GitHub si une version plus récente est sortie, et le signale. Rien n'est téléchargé ni installé.",
     "At launch, asks GitHub whether a newer version is out, and tells you. Nothing is downloaded or installed."},
    {"nouveautes", "Voir la nouvelle version", "See the new version"},
    {"nouveautes_aide", "Ouvre sa page dans le navigateur. Pour mettre à jour : demandez-le à votre assistant IA, ou voyez le README.",
     "Opens its page in your browser. To update: ask your AI assistant to do it, or see the README."},
    {"dem_nouvelle", "NOUVELLE VERSION", "NEW VERSION"},
    {"dem_nouvelle_aide", "Ouvre sa page dans le navigateur. Pour mettre à jour : demandez-le à votre assistant IA, ou voyez le README.",
     "Opens its page in your browser. To update: ask your AI assistant to do it, or see the README."},
    {"maj_rappel", "Nouvelle version disponible", "New version available"},
    {"maj_autres", "de plus", "more"},
    {"demarrage", "Écran de démarrage", "Start screen"},
    {"demarrage_aide", "Montre Jouer et Réglages avant de lancer le jeu.", "Shows Play and Settings before the game starts."},
    {"relance", "redémarrer pour appliquer", "restart to apply"},
    {"demande", "demande un redémarrage", "needs restart"},
    {"demande_visee", "visée du jeu : redémarrage", "Game's aiming needs restart"},
    {"relance_note", "S'applique au prochain lancement du jeu.", "Applies the next time the game starts."},
    // allure HUD : groupes des listes, pastilles, compteur
    {"g_affichage", "AFFICHAGE", "DISPLAY"},
    {"g_mouvement", "FLUIDITÉ", "MOTION"},
    {"g_image", "IMAGE", "IMAGE"},
    {"g_systeme", "SYSTÈME", "SYSTEM"},
    {"g_son", "SON", "AUDIO"},
    {"g_interface", "INTERFACE", "INTERFACE"},
    {"g_lancement", "LANCEMENT", "LAUNCH"},
    {"g_session", "SESSION", "SESSION"},
    {"puce_vif", "DIRECT", "LIVE"},
    {"puce_relance", "REDÉMARRER", "RESTART"},
    {"puce_demande", "AU LANCEMENT", "ON LAUNCH"},
    {"vif_note", "S'applique tout de suite.", "Applies at once."},
    {"attente_1", "1 CHANGEMENT · REDÉMARRER POUR APPLIQUER", "1 CHANGE · RESTART TO APPLY"},
    {"attente_n", " CHANGEMENTS · REDÉMARRER POUR APPLIQUER", " CHANGES · RESTART TO APPLY"},
    {"tourne", "Le jeu continue pendant que ce menu est ouvert.", "The game keeps running while this menu is open."},
    {"i_choisir", "Choisir", "Select"},
    {"i_changer", "Changer", "Change"},
    {"i_onglet", "Onglet", "Tab"},
    {"i_valider", "Valider", "Confirm"},
    {"i_retour", "Retour", "Back"},
    {"i_fermer", "Fermer", "Close"},
    {"t_entree", "Entrée", "Enter"},
    {"t_echap", "Échap", "Esc"},
    // raccourcis à la manette
    {"i_raccourci", "Raccourci", "Shortcut"},
    {"i_retirer", "Retirer", "Remove"},
    {"rac_titre", "Raccourci", "Shortcut"},
    {"rac_maintenir", "Maintenir", "Hold"},
    {"rac_tenir", "Maintenez ", "Hold "},
    {"rac_tenir_suite", ", puis appuyez sur la croix.", ", then tap the D-pad."},
    {"rac_paire", "Haut ou bas : le raccourci prend haut et bas. Gauche ou droite : il prend gauche et droite.",
     "Tap up or down to use up and down. Tap left or right to use left and right."},
    {"rac_actuel", "Actuel : ", "Now: "},
    {"rac_aucun", "Aucun raccourci pour l'instant.", "No shortcut yet."},
    {"rac_refus", " sert à jouer et ne peut pas être tenu. Prenez ", " is used for flying and can't be held. Use "},
    {"rac_court", "En jeu, un appui court garde l'action habituelle du bouton.",
     "In the game, a quick tap still does the button's usual action."},
    {"rac_sans", "Maintenez d'abord ", "First hold "},
    {"rac_ou", " ou ", " or "},
    {"rac_haut_bas", "HAUT/BAS", "UP/DOWN"},
    {"rac_gauche_droite", "GAUCHE/DROITE", "LEFT/RIGHT"},
    {"rac_deplace", " servait à « ", " was on “"},
    {"rac_deplace_suite", " » : le raccourci est passé ici.", "”: moved here."},
    {"rappel", "Réglages", "Settings"},
    // boutons de la Switch (ordre de Settings::keys)
    {"b_10", "Clic du stick gauche", "Left stick click"},
    {"b_11", "Clic du stick droit", "Right stick click"},
    {"b_12", "Croix : haut", "D-pad up"},
    {"b_13", "Croix : bas", "D-pad down"},
    {"b_14", "Croix : gauche", "D-pad left"},
    {"b_15", "Croix : droite", "D-pad right"},
    {"b_16", "Stick gauche : haut", "Left stick up"},
    {"b_17", "Stick gauche : bas", "Left stick down"},
    {"b_18", "Stick gauche : gauche", "Left stick left"},
    {"b_19", "Stick gauche : droite", "Left stick right"},
    {"b_20", "Stick droit : haut", "Right stick up"},
    {"b_21", "Stick droit : bas", "Right stick down"},
    {"b_22", "Stick droit : gauche", "Right stick left"},
    {"b_23", "Stick droit : droite", "Right stick right"},
    // SL et SR de chaque Joy-Con : seulement en mode souris (nb_touches)
    {"b_24", "Joy-Con gauche : SL", "Left Joy-Con: SL"},
    {"b_25", "Joy-Con gauche : SR", "Left Joy-Con: SR"},
    {"b_26", "Joy-Con droit : SL", "Right Joy-Con: SL"},
    {"b_27", "Joy-Con droit : SR", "Right Joy-Con: SR"},
    // entrées d'une manette, par position (ordre de Settings::P_*)
    {"e_0", "Aucune", "None"},
    {"e_1", "Bouton du bas", "Bottom button"},
    {"e_2", "Bouton de droite", "Right button"},
    {"e_3", "Bouton de gauche", "Left button"},
    {"e_4", "Bouton du haut", "Top button"},
    {"e_5", "Back / Share / −", "Back / Share / −"},
    {"e_6", "Bouton central", "Centre button"},
    {"e_7", "Start / Options / +", "Start / Options / +"},
    {"e_8", "Clic du stick gauche", "Left stick click"},
    {"e_9", "Clic du stick droit", "Right stick click"},
    {"e_10", "LB / L1 / L", "LB / L1 / L"},
    {"e_11", "RB / R1 / R", "RB / R1 / R"},
    {"e_12", "Croix : haut", "D-pad up"},
    {"e_13", "Croix : bas", "D-pad down"},
    {"e_14", "Croix : gauche", "D-pad left"},
    {"e_15", "Croix : droite", "D-pad right"},
    {"e_16", "Capture / Micro", "Capture / Mic"},
    {"e_17", "Palette droite 1", "Right paddle 1"},
    {"e_18", "Palette gauche 1", "Left paddle 1"},
    {"e_19", "Palette droite 2", "Right paddle 2"},
    {"e_20", "Palette gauche 2", "Left paddle 2"},
    {"e_21", "Pavé tactile", "Touchpad"},
    {"e_22", "LT / L2 / ZL", "LT / L2 / ZL"},
    {"e_23", "RT / R2 / ZR", "RT / R2 / ZR"},
    // langues du jeu qui ne s'écrivent pas en lettres latines (les autres : leur propre nom)
    {"l_ja", "Japonais", "Japanese"},
    {"l_ru", "Russe", "Russian"},
    {"l_ko", "Coréen", "Korean"},
    {"l_zh-Hans", "Chinois simplifié", "Simplified Chinese"},
    {"l_zh-Hant", "Chinois traditionnel", "Traditional Chinese"},
};
bool g_fr = false;
const char* T(const char* cle) {
    static const std::unordered_map<std::string, const Texte*> table = [] {
        std::unordered_map<std::string, const Texte*> m;
        for (const Texte& t : TEXTES) m[t.cle] = &t;
        return m;
    }();
    const auto it = table.find(cle);
    if (it == table.end()) return cle;
    return g_fr ? it->second->fr : it->second->en;
}
std::string pourcent(int v) {
    char b[24];
    snprintf(b, sizeof b, g_fr ? "%d %%" : "%d%%", v);
    return b;
}

// ---------------------------------------------------------------- valeurs du menu
// Une valeur entière par ligne, telle que le menu la montre ; `vers` les rend aux réglages (Settings).
constexpr int kPicAuto = 350;   // curseur de luminosité : le cran sous 400 vaut « auto »
struct Choix {
    int plein_ecran = 1;   // 0 fenêtré, 1 plein écran sans bordure
    int resolution = 0;    // 0 auto, puis kResolutions
    int hz = 0;            // kCadences
    int echelle = 100;     // rendu 3D, en % (Settings::render_scale)
    int dlss = 0;          // Settings::dlss
    int dlss_modele = 0;   // 0 DLSS 4, 1 DLSS 4.5
    int agrandisseur = 0;  // macOS : 0 aucun, 1 MetalFX, 2 FSR 3.1 (Settings::metalfx et upscaler)
    int qualite = 4;       // macOS : rang dans kQualites, 4 = perso (pas un réglage : déduit de render_scale)
    int textures = 0;      // Settings::texture_detail (macOS)
    int fsr = 0;           // Settings::fsr
    int fsr_version = 0;   // 0 auto, 1 FSR 3.1, 2 FSR 4
    int nettete = 0;       // 0 à 100
    int carte = 0;         // 0 automatique, puis les cartes de g_cartes
    int vibration = 100;   // 0 à 100
    int hd_vib = 1;        // hd_rumble (macOS)
    int volume = 100;      // 0 à 100
    int langue = 0;        // 0 auto, puis kLanguages
    int fps = 0;           // compteur d'images
    int invites = 1;       // prompt_icons : 0 icônes de la Switch, 1 celles de ma manette
    int taille = 1;        // 0 petit, 1 moyen, 2 grand
    int couleurs = 1;      // menu_colors : 0 cockpit, 1 menthe (par défaut)
    int cadence = 1;       // cadence régulière (frame_pacing)
    int demarrage = 0;     // écran de démarrage (start_screen)
    int maj = 1;           // signaler les nouvelles versions (update_check, macOS)
    int vsync = 0;         // scanline_sync (macOS)
    int position = 0;      // scanline_position
    int brouillard = 1;    // brouillard volumétrique (volumetric_fog ; ligne montrée sous Linux, comme dans le launcher)
    int souris = 0;             // 0 non, 1 pilote (mouse_steer), 2 visée du jeu (mouse_keyboard) ; macOS
    int souris_vitesse = 100;   // vitesse en % (mouse_speed)
    int souris_centre = 1;      // mouse_steer_center
    int souris_inverse = 1;     // mouse_steer_invert_y
    int hdr = 0;           // Settings::hdr (ligne montrée sous macOS)
    int hdr_pic = kPicAuto;   // Settings::hdr_peak, kPicAuto pour « auto »
    int tons = 0;             // Settings::hdr_tone_mapping (macOS)
    int hdr_contraste = 100;  // Settings::hdr_contrast
    int stick_vu = 0;      // page des sticks : celui qu'on règle (0 gauche, 1 droit ; pas un réglage)
    int courbe_g = 0, courbe_d = 0;            // Settings::stick_response
    int zone_g = 10, zone_d = 10;              // Settings::stick_deadzone
    int bord_g = 95, bord_d = 95;              // Settings::stick_outer
    int p1_g = 25, p2_g = 50, p3_g = 75;       // Settings::stick_curve
    int p1_d = 25, p2_d = 50, p3_d = 75;
    int appui_g = 24, appui_d = 24;            // Settings::trigger_point
};
constexpr int kResolutions[] = {0, 720, 1080, 1440, 2160};
constexpr int kQualites[] = {100, 67, 59, 50};   // macOS : natif, qualité, équilibré, performances
Choix g_c, g_depart;
std::atomic<bool> g_demarrage{false};   // écran de démarrage (le jeu n'est pas lancé)
std::vector<std::string> g_cartes;

template <size_t N>
int plus_proche(const int (&t)[N], int v) {
    int m = 0;
    for (int i = 1; i < (int)N; i++)
        if (std::abs(t[i] - v) < std::abs(t[m] - v)) m = i;
    return m;
}
std::string minuscules(std::string s) {
    for (char& ch : s)
        if (ch >= 'A' && ch <= 'Z') ch = (char)(ch - 'A' + 'a');
    return s;
}
// curseur « limite d'images » : 30 à 360 images par seconde ; sur macOS un cran sous 30, « illimitée »
#ifdef __APPLE__
constexpr int kHzCurseur = 360, kHzIllimite = 29;
int hz_en_curseur(int hz) { return hz >= Settings::HZ_UNLIMITED ? kHzIllimite : std::clamp(hz, 30, kHzCurseur); }
int curseur_en_hz(int v) { return v <= kHzIllimite ? Settings::HZ_UNLIMITED : v; }
#else
int hz_en_curseur(int hz) { return std::clamp(hz, 30, 240); }
int curseur_en_hz(int v) { return v; }
#endif
Choix choix_de(const Settings& s) {
    Choix c;
    c.plein_ecran = s.borderless;
    c.resolution = plus_proche(kResolutions, s.resolution);
    c.hz = hz_en_curseur(s.refresh_rate);
    c.vsync = s.scanline_sync;
    c.demarrage = s.start_screen;
    c.maj = s.update_check;
    c.position = s.scanline_position;
    c.echelle = std::clamp(s.render_scale, kEchelleMin, 100);
    c.dlss = std::clamp(s.dlss, 0, 5);
    c.dlss_modele = s.dlss_modele == 2;
#ifdef __APPLE__
    c.agrandisseur = !s.metalfx ? 0 : s.upscaler == 1 && hote::fsr_mac() ? 2 : 1;
    for (int i = 0; i < 4; i++)
        if (c.echelle == kQualites[i]) c.qualite = i;
#endif
    c.textures = std::clamp(s.texture_detail, 0, 2);
    c.fsr = std::clamp(s.fsr, 0, 5);
    c.fsr_version = s.fsr_version == 3 ? 1 : s.fsr_version == 4 ? 2 : 0;
    c.nettete = std::clamp(s.fsr_sharpness, 0, 100);
    if (s.gpu != "auto")   // comme le jeu (vk_render.cpp, choisir_carte) : la première carte dont le nom le contient
        for (size_t i = 0; i < g_cartes.size() && !c.carte; i++)
            if (minuscules(g_cartes[i]).find(minuscules(s.gpu)) != std::string::npos) c.carte = (int)i + 1;
    c.vibration = std::clamp(s.vibration, 0, 100);
    c.hd_vib = std::clamp(s.hd_rumble, 0, 2);
    for (int i = 0; i < kNbLanguages; i++)
        if (s.language == kLanguages[i]) c.langue = i + 1;
    c.fps = s.show_fps;
    c.invites = s.prompt_icons;
    c.taille = std::clamp(s.menu_size, 1, 3) - 1;
    c.couleurs = s.menu_colors == 1 ? 1 : 0;
    c.cadence = s.frame_pacing;
    c.brouillard = s.volumetric_fog;
    c.souris = s.mouse_keyboard ? 2 : s.mouse_steer ? 1 : 0;
    c.souris_centre = std::clamp(s.mouse_steer_center, 0, 2);
    c.souris_inverse = s.mouse_steer_invert_y;
    c.souris_vitesse = std::clamp(s.mouse_speed, 10, 1000);
    c.hdr = std::clamp(s.hdr, 0, 2);
    c.hdr_pic = s.hdr_peak ? std::clamp(s.hdr_peak, 400, 10000) : kPicAuto;
    c.tons = std::clamp(s.hdr_tone_mapping, 0, 3);
    c.hdr_contraste = std::clamp(s.hdr_contrast, 50, 150);
    c.courbe_g = std::clamp(s.stick_response[0], 0, 4), c.courbe_d = std::clamp(s.stick_response[1], 0, 4);
    c.p1_g = s.stick_curve[0][0], c.p2_g = s.stick_curve[0][1], c.p3_g = s.stick_curve[0][2];
    c.p1_d = s.stick_curve[1][0], c.p2_d = s.stick_curve[1][1], c.p3_d = s.stick_curve[1][2];
    c.zone_g = s.stick_deadzone[0], c.zone_d = s.stick_deadzone[1];
    c.bord_g = s.stick_outer[0], c.bord_d = s.stick_outer[1];
    c.appui_g = s.trigger_point[0], c.appui_d = s.trigger_point[1];
    return c;
}
void vers(const Choix& c, Settings& s) {
    s.borderless = c.plein_ecran != 0;
    s.resolution = kResolutions[c.resolution];
    s.refresh_rate = curseur_en_hz(c.hz);
    s.scanline_sync = c.vsync != 0;
    s.start_screen = c.demarrage != 0;
    s.update_check = c.maj != 0;
    s.scanline_position = c.position;
    s.render_scale = c.echelle;
    s.dlss = c.dlss;
    s.dlss_modele = c.dlss_modele ? 2 : 1;
#ifdef __APPLE__
    s.metalfx = c.agrandisseur ? 1 : 0;   // « native » : la taille est celle de render_scale
    if (c.agrandisseur) s.upscaler = c.agrandisseur == 2;
#endif
    s.texture_detail = c.textures;
    s.fsr = c.fsr;
    s.fsr_version = c.fsr_version == 1 ? 3 : c.fsr_version == 2 ? 4 : 0;
    s.fsr_sharpness = c.nettete;
    s.gpu = c.carte >= 1 && c.carte <= (int)g_cartes.size() ? g_cartes[c.carte - 1] : "auto";
    s.vibration = c.vibration;
    s.hd_rumble = c.hd_vib;
    s.language = c.langue >= 1 && c.langue <= kNbLanguages ? kLanguages[c.langue - 1] : "auto";
    s.show_fps = c.fps != 0;
    s.prompt_icons = c.invites != 0;
    s.menu_size = c.taille + 1;
    s.menu_colors = c.couleurs;
    s.frame_pacing = c.cadence != 0;
    s.volumetric_fog = c.brouillard != 0;
    s.volume = c.volume;
    s.mouse_keyboard = c.souris == 2;
    s.mouse_steer = c.souris == 1;
    s.mouse_steer_center = c.souris_centre;
    s.mouse_steer_invert_y = c.souris_inverse != 0;
    s.mouse_speed = c.souris_vitesse;
    s.hdr = c.hdr;
    s.hdr_peak = c.hdr_pic < 400 ? 0 : c.hdr_pic;
    s.hdr_tone_mapping = c.tons;
    s.hdr_contrast = c.hdr_contraste;
    s.stick_response[0] = c.courbe_g, s.stick_response[1] = c.courbe_d;
    s.stick_deadzone[0] = c.zone_g, s.stick_deadzone[1] = c.zone_d;
    s.stick_outer[0] = c.bord_g, s.stick_outer[1] = c.bord_d;
    s.stick_curve[0][0] = c.p1_g, s.stick_curve[0][1] = c.p2_g, s.stick_curve[0][2] = c.p3_g;
    s.stick_curve[1][0] = c.p1_d, s.stick_curve[1][1] = c.p2_d, s.stick_curve[1][2] = c.p3_d;
    s.trigger_point[0] = c.appui_g, s.trigger_point[1] = c.appui_d;
}

// ---- textes des valeurs ----
std::string tx_aff(int v) { return T(v ? "aff_plein" : "aff_fenetre"); }
std::string tx_res(int v) {
    if (!v) return T("res_auto");
    return std::to_string(kResolutions[v]) + (kResolutions[v] == 2160 ? "p (4K)" : "p");
}
std::string tx_hz(int v) {
#ifdef __APPLE__
    if (v <= kHzIllimite) return T("hz_illimite");
#endif
    return std::to_string(v);
}
std::string tx_vsync(int v) { return T(v ? "vsync_balayage" : "non"); }
std::string tx_position(int v) { return std::to_string(v); }
// taille de la 3D à cette échelle (1 = 100 %) avec la résolution choisie dans le menu, arrondie comme le moteur
std::string taille_3d(double echelle) {
    int w = 0, h = 0;
    display_size_pour(kResolutions[g_c.resolution], &w, &h);
    const double e = std::lround(echelle * 10000.0) / 10000.0;   // la variable du moteur a 4 décimales (svc_fs.cpp)
    char t[32];
    snprintf(t, sizeof t, "%ld×%ld", std::lround(w * e), std::lround(h * e));
    return t;
}
#ifdef __APPLE__
std::string tx_agrandisseur(int v);
std::string tx_echelle(int v) {   // « 67 % · 2305×965 (FSR 3.1) »
    std::string t = pourcent(v) + " · " + taille_3d(v / 100.0);
    if (g_c.agrandisseur) t += " (" + tx_agrandisseur(g_c.agrandisseur) + ")";
    return t;
}
std::string tx_qualite(int v) {
    static const char* const t[] = {"q_natif", "q_qual", "q_equi", "q_perfo", "q_perso"};
    return T(t[std::clamp(v, 0, 4)]);
}
#else
std::string tx_echelle(int v) { return pourcent(v) + " · " + taille_3d(v / 100.0); }
#endif
std::string tx_dlss(int v) {
    static const char* const t[] = {"non", "dlss_dlaa", "q_qualite", "dlss_equilibre", "q_perf", "q_ultra"};
    return T(t[std::clamp(v, 0, 5)]);
}
std::string tx_dlss_modele(int v) { return T(v ? "dlss_45" : "dlss_4"); }
std::string tx_textures(int v) { return T(v == 2 ? "textures_2" : v == 1 ? "textures_1" : "textures_0"); }
std::string tx_agrandisseur(int v) { return v == 2 ? "FSR 3.1" : v == 1 ? "MetalFX" : T("sans_moteur"); }
std::string tx_fsr(int v) {
    static const char* const t[] = {"non", "fsr_natif", "q_qualite", "fsr_equilibre", "q_perf", "q_ultra"};
    return T(t[std::clamp(v, 0, 5)]);
}
std::string tx_fsr_version(int v) { return v == 1 ? "FSR 3.1" : v == 2 ? "FSR 4" : T("auto"); }
std::string tx_nettete(int v) { return v ? pourcent(v) : T("aucune"); }
std::string tx_carte(int v) { return v >= 1 && v <= (int)g_cartes.size() ? g_cartes[v - 1] : T("carte_auto"); }
std::string tx_vib(int v) { return v ? pourcent(v) : T("aucune"); }
std::string tx_volume(int v) { return v ? pourcent(v) : T("muet"); }
std::string tx_langue(int v) {
    static const char* const noms[] = {nullptr, "English (US)", "English (UK)", "Français", "Français (Canada)", "Deutsch",
                                       "Italiano", "Español", "Español (Latinoamérica)", "Nederlands", "Português",
                                       "Português (Brasil)", nullptr, nullptr, nullptr, nullptr};
    if (v < 1 || v > kNbLanguages) return T("langue_auto");
    if (noms[v - 1]) return noms[v - 1];
    return T((std::string("l_") + kLanguages[v - 1]).c_str());
}
std::string tx_oui_non(int v) { return T(v ? "oui" : "non"); }
std::string tx_souris(int v) { return T(v == 2 ? "souris_vise" : v == 1 ? "souris_pilote" : "souris_non"); }
std::string tx_centre(int v) { return T(v == 0 ? "centre_0" : v == 2 ? "centre_2" : "centre_1"); }
std::string tx_invites(int v) { return v ? T("invites_manette") : "Switch"; }
std::string tx_hdr(int v) { return T(v == Settings::HDR_OUI ? "oui" : v == Settings::HDR_NON ? "non" : "auto"); }
std::string tx_nits(int v) {
    if (v >= 400) return std::to_string(v) + " nits";
    const int p = hote::pic_ecran();   // « auto » : la valeur qui servira
    return std::string(T("hdr_pic_auto")) + " · " + std::to_string(p ? std::clamp(p, 400, 10000) : 400) + " nits";
}
std::string tx_couleurs(int v) { return T(v ? "couleurs_1" : "couleurs_0"); }
std::string tx_taille(int v) { return T(v == 0 ? "taille_1" : v == 2 ? "taille_3" : "taille_2"); }
std::string tx_cote(int v) { return T(v ? "cote_d" : "cote_g"); }
std::string tx_courbe(int v) { return T(("courbe_" + std::to_string(v)).c_str()); }

// ---- réglages qui valent tout de suite ----
void ap_aff(int v) { hote::plein_ecran(v != 0); }
void ap_nettete(int v) { settings_vivants().fsr_sharpness = v; }
void ap_textures(int v) { settings_vivants().texture_detail = v; }
void ap_vib(int v) { settings_vivants().vibration = v; }
std::string tx_hd_vib(int v) { return T(v == 2 ? "hd_toutes" : v ? "hd_auto" : "hd_non"); }
void ap_hd_vib(int v) { settings_vivants().hd_rumble = v; }
#ifdef __APPLE__
// Sans relancer (2026-12-05). La cadence est relue à chaque image ; le rendu 3D est une variable du moteur
// (live.cpp). Rendu 3D : appliqué une fois la valeur posée ou à la fermeture (le moteur refait ses images à chaque taille). Écran de
// démarrage : rien à faire, le jeu n'est pas lancé et relira recomp.ini.
void ap_hz(int v) {
    settings_vivants().refresh_rate = curseur_en_hz(v);
#ifdef __APPLE__
    // la cible du moteur suit : sans elle, passer au-delà de 240 en jeu restait plafonné à 250 jusqu'au lancement suivant
    hos::live::set_float("out.desired_frame_time", cible_moteur(curseur_en_hz(v)));
#endif
}
int g_echelle_a_faire = 0;
void ap_echelle(int v) {
    if (!g_demarrage) g_echelle_a_faire = v;
}
void ap_qualite(int v) {
    if (v >= 4) return;   // perso : la taille reste, le curseur s'allume
    g_c.echelle = kQualites[v];
    ap_echelle(g_c.echelle);
}
void appliquer_curseurs() {
    if (!g_echelle_a_faire) return;
    settings_vivants().render_scale = g_echelle_a_faire;
    const float e = g_echelle_a_faire / 100.f;
    hos::live::set_float("render.resolution_scale_console", e);
    hos::live::set_float("render.resolution_scale", e);
    g_echelle_a_faire = 0;
}
#endif
void ap_volume(int v) { audio_out::set_volume(v); }
void ap_fps(int v) { settings_vivants().show_fps = v != 0; }
void ap_taille(int v) { settings_vivants().menu_size = v + 1; }
void ap_couleurs(int v) { settings_vivants().menu_colors = v; }
void ap_invites(int v) { settings_vivants().prompt_icons = v != 0; }   // textures renvoyées à leur prochain usage
void ap_cadence(int v) { settings_vivants().frame_pacing = v != 0; }   // lu à chaque image (nvn_gpu.cpp)
#ifdef __APPLE__
std::string tx_tons(int v) { return v == 1 ? "PsychoV35" : v == 2 ? "Hable" : v == 3 ? "Reinhard" : T("tons_jeu"); }
std::string tx_contraste(int v) { return std::to_string(v) + " %"; }
void ap_tons(int v) { settings_vivants().hdr_tone_mapping = v; }   // lus à chaque image (vk_render.cpp : tm_rafraichir)
void ap_contraste(int v) { settings_vivants().hdr_contrast = v; }
#endif
void ap_vsync(int v) { settings_vivants().scanline_sync = v != 0; }     // lus à chaque image (nvn_gpu.cpp)
void ap_position(int v) { settings_vivants().scanline_position = v; }
void ap_demarrage(int v) { settings_vivants().start_screen = v != 0; }
void ap_maj(int v) {
    settings_vivants().update_check = v != 0;
    if (v) maj_mac::verifier();
}
// une version plus récente est connue, et le joueur veut le savoir
bool nouvelle(maj_mac::Nouvelle* n = nullptr) { return settings().update_check && maj_mac::disponible(n); }
void ap_souris(int v) { settings_vivants().mouse_speed = v; }           // lu à chaque état de la souris (hle_kbm.cpp)
// piloter ou non vaut tout de suite, sauf quand le jeu a démarré en visée à la souris (manette présentée en Joy-Con 2)
void ap_souris_mode(int v) {
    if (!settings().mouse_keyboard) settings_vivants().mouse_steer = v == 1;
}
void ap_centre(int v) { settings_vivants().mouse_steer_center = v; }
void ap_inverse(int v) { settings_vivants().mouse_steer_invert_y = v != 0; }
// sticks et gâchettes : lus à chaque lecture des manettes (input.cpp)
void ap_courbe_g(int v) { settings_vivants().stick_response[0] = v; }
void ap_courbe_d(int v) { settings_vivants().stick_response[1] = v; }
void ap_zone_g(int v) { settings_vivants().stick_deadzone[0] = v; }
void ap_zone_d(int v) { settings_vivants().stick_deadzone[1] = v; }
void ap_bord_g(int v) { settings_vivants().stick_outer[0] = v; }
void ap_bord_d(int v) { settings_vivants().stick_outer[1] = v; }
template <int COTE, int K>
void ap_point(int v) { settings_vivants().stick_curve[COTE][K] = v; }
void ap_appui_g(int v) { settings_vivants().trigger_point[0] = v; }
void ap_appui_d(int v) { settings_vivants().trigger_point[1] = v; }

// ---------------------------------------------------------------- lignes
enum Vue { V_GRAPHISMES, V_CONTROLES, V_JEU, V_NB_ONGLETS, V_CLAVIER = V_NB_ONGLETS, V_COURBE, V_NB };
// sections de la page Contrôles, dans la liste de gauche (la disposition : la manette dessinée, menu_controls.cpp)
enum Section { SEC_DISPOSITION, SEC_STICKS, SEC_GACHETTES, SEC_VIBRATION, SEC_CLAVIER, SEC_NB };
int g_section = SEC_DISPOSITION;
bool g_dans = false;   // la page de la section a la main (sinon la liste des sections)
enum Genre { G_CHOIX, G_CURSEUR, G_PAGE, G_ACTION };
enum Action { AC_AUCUNE, AC_QUITTER, AC_REMETTRE_STICKS, AC_REMETTRE_GACHETTES, AC_NOUVEAUTES };
struct Ligne {
    int vue;
    Genre genre;
    const char* nom;                   // clé de texte (son aide : la même, suivie de _aide)
    int Choix::* v = nullptr;
    int lo = 0, hi = 0, pas = 1;
    std::string (*texte)(int) = nullptr;
    bool relance = false;              // lu une fois au démarrage du jeu : vaut au prochain lancement
    const char* cle = nullptr;         // clé de recomp.ini écrite quand la ligne change
    void (*applique)(int) = nullptr;   // réglage qui vaut tout de suite
    int ouvre = -1;                    // G_PAGE : la page ouverte
    Action action = AC_AUCUNE;         // G_ACTION
    int section = -1;                  // page Contrôles : sa section
    int cote = -1;                     // page des sticks : le stick qu'elle règle
    int point = -1;                    // un point de sa courbe sur mesure
    bool sur_mesure = false;           // montrée seulement avec la courbe sur mesure
};
std::vector<Ligne> g_lignes;

int Choix::* points_de(int cote, int k) {
    static int Choix::* const t[2][3] = {{&Choix::p1_g, &Choix::p2_g, &Choix::p3_g}, {&Choix::p1_d, &Choix::p2_d, &Choix::p3_d}};
    return t[cote][k];
}
void lignes_init() {
    void (*const ap_g[3])(int) = {ap_point<0, 0>, ap_point<0, 1>, ap_point<0, 2>};
    void (*const ap_d[3])(int) = {ap_point<1, 0>, ap_point<1, 1>, ap_point<1, 2>};
    auto choix = [](int vue, const char* nom, int Choix::* v, int hi, std::string (*tx)(int), bool relance, const char* cle,
                    void (*ap)(int) = nullptr) {
        Ligne l{vue, G_CHOIX, nom, v, 0, hi, 1, tx, relance, cle, ap};
        g_lignes.push_back(l);
    };
    auto curseur = [](int vue, const char* nom, int Choix::* v, int pas, std::string (*tx)(int), const char* cle, void (*ap)(int)) {
        Ligne l{vue, G_CURSEUR, nom, v, 0, 100, pas, tx, false, cle, ap};
        g_lignes.push_back(l);
    };
    choix(V_GRAPHISMES, "aff", &Choix::plein_ecran, 1, tx_aff, false, "window_mode", ap_aff);
    choix(V_GRAPHISMES, "res", &Choix::resolution, 4, tx_res, true, "resolution");
    // allure HUD : groupe Affichage (affichage, résolution, HDR), puis Fluidité, Image, Système
#ifdef __APPLE__
    choix(V_GRAPHISMES, "hdr", &Choix::hdr, 2, tx_hdr, true, "hdr");
    // montrée sauf avec HDR = non ; une valeur plus haute écrite dans recomp.ini reste atteignable
    g_lignes.push_back({V_GRAPHISMES, G_CURSEUR, "hdr_pic", &Choix::hdr_pic, kPicAuto, std::max(2000, g_c.hdr_pic), 50, tx_nits, true,
                        "hdr_peak"});
    choix(V_GRAPHISMES, "tons", &Choix::tons, 3, tx_tons, false, "hdr_tone_mapping", ap_tons);
    g_lignes.push_back({V_GRAPHISMES, G_CURSEUR, "hdr_contraste", &Choix::hdr_contraste, 50, 150, 5, tx_contraste, false,
                        "hdr_contrast", ap_contraste});
#endif
    {   // limite d'images par seconde
#ifdef __APPLE__
        const int bas = kHzIllimite, haut = kHzCurseur;   // (le « 120 au plus » du 2026-12-04 : fenêtres cachées seulement)
#else
        const int haut = std::max(240, g_c.hz);
#endif
#ifdef __APPLE__
        Ligne l{V_GRAPHISMES, G_CURSEUR, "hz", &Choix::hz, bas, haut, 1, tx_hz, false, "refresh_rate", ap_hz};
#else
        Ligne l{V_GRAPHISMES, G_CURSEUR, "hz", &Choix::hz, 30, haut, 1, tx_hz, true, "refresh_rate"};
#endif
        g_lignes.push_back(l);
    }
#ifdef __APPLE__
    choix(V_GRAPHISMES, "vsync", &Choix::vsync, 1, tx_vsync, false, "vsync", ap_vsync);
    g_lignes.push_back({V_GRAPHISMES, G_CURSEUR, "position", &Choix::position, 0, 99, 1, tx_position, false, "scanline_position",
                        ap_position});
#endif
    choix(V_GRAPHISMES, "cadence", &Choix::cadence, 1, tx_oui_non, false, "frame_pacing", ap_cadence);
#ifdef __APPLE__   // ni DLSS (NVIDIA) ni FSR (bibliothèques de Windows) : qui agrandit, puis la taille du rendu 3D
    choix(V_GRAPHISMES, "agrandisseur", &Choix::agrandisseur, hote::fsr_mac() ? 2 : 1, tx_agrandisseur, true, "metalfx");
    choix(V_GRAPHISMES, "qualite", &Choix::qualite, 4, tx_qualite, false, "render_scale", ap_qualite);
#endif
#ifdef __APPLE__
    g_lignes.push_back({V_GRAPHISMES, G_CURSEUR, "echelle", &Choix::echelle, kEchelleMin, 100, 1, tx_echelle, false,
                        "render_scale", ap_echelle});
#else
    g_lignes.push_back({V_GRAPHISMES, G_CURSEUR, "echelle", &Choix::echelle, kEchelleMin, 100, 1, tx_echelle, true,
                        "render_scale"});
#endif
#ifdef __APPLE__
    if (hote::fsr_mac()) curseur(V_GRAPHISMES, "nettete", &Choix::nettete, 10, tx_nettete, "fsr_sharpness", ap_nettete);
    choix(V_GRAPHISMES, "textures", &Choix::textures, 2, tx_textures, false, "texture_detail", ap_textures);
#endif
#ifndef __APPLE__
    choix(V_GRAPHISMES, "dlss", &Choix::dlss, 5, tx_dlss, true, "dlss");
    choix(V_GRAPHISMES, "dlss_modele", &Choix::dlss_modele, 1, tx_dlss_modele, true, "dlss_model");
#endif
#if !defined(_WIN32) && !defined(__APPLE__)   // brouillard volumétrique : réglage de la page Graphismes du launcher sous Linux (Steam Deck) ; pas sous macOS (rien à y gagner, et Venom 2 y perd ciel et sol)
    choix(V_GRAPHISMES, "brouillard", &Choix::brouillard, 1, tx_oui_non, true, "volumetric_fog");
#endif
#ifndef __APPLE__
    choix(V_GRAPHISMES, "fsr", &Choix::fsr, 5, tx_fsr, true, "fsr");
    choix(V_GRAPHISMES, "fsr_version", &Choix::fsr_version, 2, tx_fsr_version, true, "fsr_version");
    curseur(V_GRAPHISMES, "nettete", &Choix::nettete, 10, tx_nettete, "fsr_sharpness", ap_nettete);
#endif
    choix(V_GRAPHISMES, "carte", &Choix::carte, (int)g_cartes.size(), tx_carte, true, "gpu");
    // sticks : le choix du stick, puis ses trois réglages (ceux de l'autre ne sont pas montrés)
    {
        choix(V_CONTROLES, "stick_vu", &Choix::stick_vu, 1, tx_cote, false, nullptr);
        g_lignes.back().section = SEC_STICKS;
        struct { int Choix::* courbe; int Choix::* zone; int Choix::* bord; const char* cles[3]; void (*ap[3])(int); } const cotes[2] = {
            {&Choix::courbe_g, &Choix::zone_g, &Choix::bord_g, {"left_stick_response", "left_stick_deadzone", "left_stick_outer"},
             {ap_courbe_g, ap_zone_g, ap_bord_g}},
            {&Choix::courbe_d, &Choix::zone_d, &Choix::bord_d, {"right_stick_response", "right_stick_deadzone", "right_stick_outer"},
             {ap_courbe_d, ap_zone_d, ap_bord_d}}};
        for (int i = 0; i < 2; i++) {
            const auto& k = cotes[i];
            Ligne r{V_CONTROLES, G_CHOIX, "courbe", k.courbe, 0, 4, 1, tx_courbe, false, k.cles[0], k.ap[0]};
            Ligne z{V_CONTROLES, G_CURSEUR, "zone", k.zone, 0, 40, 1, pourcent, false, k.cles[1], k.ap[1]};
            Ligne b{V_CONTROLES, G_CURSEUR, "bord", k.bord, 60, 100, 1, pourcent, false, k.cles[2], k.ap[2]};
            for (Ligne* l : {&r, &z, &b}) l->section = SEC_STICKS, l->cote = i, g_lignes.push_back(*l);
            // les trois points, montrés seulement avec la courbe sur mesure
            static const char* const noms[3] = {"point_1", "point_2", "point_3"};
            for (int n = 0; n < 3; n++) {
                Ligne p{V_COURBE, G_CURSEUR, noms[n], points_de(i, n), 0, 100, 5, pourcent, false,
                        i ? "right_stick_curve" : "left_stick_curve", i ? ap_d[n] : ap_g[n]};
                p.section = SEC_STICKS, p.cote = i, p.point = n;
                g_lignes.push_back(p);
            }
            Ligne page{V_CONTROLES, G_PAGE, "dessiner_courbe"};
            page.ouvre = V_COURBE, page.section = SEC_STICKS, page.cote = i, page.sur_mesure = true;
            g_lignes.insert(g_lignes.end() - 5, page);   // sous « Réponse » (avant zone, limite et les trois points)
        }
        Ligne d{V_CONTROLES, G_ACTION, "remettre_sticks"};
        d.action = AC_REMETTRE_STICKS, d.section = SEC_STICKS;
        g_lignes.push_back(d);
        Ligne g1{V_CONTROLES, G_CURSEUR, "appui_g", &Choix::appui_g, 5, 95, 1, pourcent, false, "left_trigger_point", ap_appui_g};
        Ligne g2{V_CONTROLES, G_CURSEUR, "appui_d", &Choix::appui_d, 5, 95, 1, pourcent, false, "right_trigger_point", ap_appui_d};
        Ligne g3{V_CONTROLES, G_ACTION, "remettre_gachettes"};
        g3.action = AC_REMETTRE_GACHETTES;
        for (Ligne* l : {&g1, &g2, &g3}) l->section = SEC_GACHETTES, g_lignes.push_back(*l);
    }
    curseur(V_CONTROLES, "vib", &Choix::vibration, 10, tx_vib, "vibration", ap_vib);
    g_lignes.back().section = SEC_VIBRATION;
    if (rumble_hd::available()) {   // macOS, avec librenhdrum.dylib seulement
        choix(V_CONTROLES, "hd_vib", &Choix::hd_vib, 2, tx_hd_vib, false, "hd_rumble", ap_hd_vib);
        g_lignes.back().section = SEC_VIBRATION;
    }
#ifdef __APPLE__
    choix(V_CONTROLES, "souris_mode", &Choix::souris, 2, tx_souris, true, "mouse_keyboard", ap_souris_mode);
    g_lignes.back().section = SEC_CLAVIER;
    {   // sensibilité et retour au centre : montrées quand la souris sert (lignes_de)
        Ligne l{V_CONTROLES, G_CURSEUR, "souris_vitesse", &Choix::souris_vitesse, 10, std::max(500, g_c.souris_vitesse), 10,
                pourcent, false, "mouse_speed", ap_souris};
        l.section = SEC_CLAVIER;
        g_lignes.push_back(l);
        choix(V_CONTROLES, "souris_centre", &Choix::souris_centre, 2, tx_centre, false, "mouse_steer_center", ap_centre);
        g_lignes.back().section = SEC_CLAVIER;
        choix(V_CONTROLES, "souris_inverse", &Choix::souris_inverse, 1, tx_oui_non, false, "mouse_steer_invert_y", ap_inverse);
        g_lignes.back().section = SEC_CLAVIER;
    }
#endif
    Ligne clavier{V_CONTROLES, G_PAGE, "clavier"};
    clavier.ouvre = V_CLAVIER;
    clavier.section = SEC_CLAVIER;
    g_lignes.push_back(clavier);
    curseur(V_JEU, "volume", &Choix::volume, 5, tx_volume, nullptr, ap_volume);
    choix(V_JEU, "langue", &Choix::langue, kNbLanguages, tx_langue, true, "language");
    choix(V_JEU, "invites", &Choix::invites, 1, tx_invites, false, "prompt_icons", ap_invites);
    choix(V_JEU, "taille", &Choix::taille, 2, tx_taille, false, "menu_size", ap_taille);
    choix(V_JEU, "couleurs", &Choix::couleurs, 1, tx_couleurs, false, "menu_colors", ap_couleurs);
    choix(V_JEU, "fps", &Choix::fps, 1, tx_oui_non, false, "show_fps", ap_fps);
#ifdef __APPLE__
    choix(V_JEU, "demarrage", &Choix::demarrage, 1, tx_oui_non, false, "start_screen", ap_demarrage);
    choix(V_JEU, "maj", &Choix::maj, 1, tx_oui_non, false, "update_check", ap_maj);
    Ligne nouveautes{V_JEU, G_ACTION, "nouveautes"};
    nouveautes.action = AC_NOUVEAUTES;
    g_lignes.push_back(nouveautes);   // montrée seulement quand il y a une version plus récente
#endif
    Ligne quitter{V_JEU, G_ACTION, "quitter"};
    quitter.action = AC_QUITTER;
    g_lignes.push_back(quitter);
}
std::vector<int> lignes_de(int vue) {
    std::vector<int> v;
    for (int i = 0; i < (int)g_lignes.size(); i++)
        if (g_lignes[i].vue == vue && (g_lignes[i].cote < 0 || g_lignes[i].cote == g_c.stick_vu) &&
            (vue != V_CONTROLES || g_lignes[i].section == g_section) &&
            (g_lignes[i].v != &Choix::souris_vitesse || g_c.souris) &&
            (g_lignes[i].v != &Choix::position || g_c.vsync) &&
            (g_lignes[i].action != AC_NOUVEAUTES || nouvelle()) &&
            (g_lignes[i].v != &Choix::souris_centre || g_c.souris == 1) &&
            (g_lignes[i].v != &Choix::souris_inverse || g_c.souris == 1) &&
            (g_lignes[i].v != &Choix::hdr_pic || g_c.hdr != Settings::HDR_NON) &&
            ((g_lignes[i].v != &Choix::tons && g_lignes[i].v != &Choix::hdr_contraste) || g_c.hdr != Settings::HDR_NON) &&
            (!g_lignes[i].sur_mesure || (g_c.stick_vu ? g_c.courbe_d : g_c.courbe_g) == stick::R_MESURE))
            v.push_back(i);
    return v;
}
// Allure HUD : le groupe d'une ligne de Graphismes ou de Jeu (clé de texte), d'après son nom ; nullptr ailleurs
const char* groupe_de(const Ligne& l) {
    if (l.vue != V_GRAPHISMES && l.vue != V_JEU) return nullptr;
    static const char* const t[][2] = {
        {"aff", "g_affichage"}, {"res", "g_affichage"}, {"hdr", "g_affichage"}, {"hdr_pic", "g_affichage"},
        {"tons", "g_affichage"}, {"hdr_contraste", "g_affichage"},
        {"hz", "g_mouvement"}, {"vsync", "g_mouvement"}, {"position", "g_mouvement"}, {"cadence", "g_mouvement"},
        {"carte", "g_systeme"},
        {"volume", "g_son"}, {"langue", "g_interface"}, {"invites", "g_interface"}, {"taille", "g_interface"}, {"couleurs", "g_interface"},
        {"fps", "g_interface"}, {"demarrage", "g_lancement"}, {"maj", "g_lancement"}, {"nouveautes", "g_lancement"}, {"quitter", "g_session"},
    };
    for (const auto& e : t)
        if (!strcmp(l.nom, e[0])) return e[1];
    return l.vue == V_GRAPHISMES ? "g_image" : "g_interface";   // agrandisseur, qualité, rendu, netteté, textures, DLSS, FSR
}
// Réglages changés qui attendent le prochain lancement (le compteur du bas)
int nb_en_attente() {
    if (g_demarrage) return 0;
    int n = 0;
    for (const Ligne& l : g_lignes) {
        if (!l.v || !l.relance) continue;
        if (l.v == &Choix::souris) n += (g_c.souris == 2) != (g_depart.souris == 2);
        else n += g_c.*l.v != g_depart.*l.v;
    }
    return n;
}
// Capitales, latin-1 compris (é → É), pour les noms de groupe et de ligne en HUD
std::string maj(const std::string& t) {
    std::string r = t;
    for (size_t i = 0; i < r.size(); i++) {
        const unsigned char ch = (unsigned char)r[i];
        if (ch >= 'a' && ch <= 'z') r[i] = (char)(ch - 32);
        else if (ch == 0xC3 && i + 1 < r.size()) {
            const unsigned char n = (unsigned char)r[i + 1];
            if (n >= 0xA0 && n <= 0xBE && n != 0xB7) r[i + 1] = (char)(n - 0x20);
            i++;
        }
    }
    return r;
}
// Touches du clavier montrées : SL et SR de chaque Joy-Con (les dernières actions) seulement en mode souris, comme la
// page Contrôles du launcher (la manette Pro, sinon, n'en a pas)
int nb_touches() { return settings().mouse_keyboard ? Settings::K_NB : Settings::K_LSL; }
int nb_lignes(int vue) {
    if (vue == V_CONTROLES && g_section == SEC_DISPOSITION) return controls::C_NB;
    if (vue == V_CLAVIER) return nb_touches() + 1;
    return (int)lignes_de(vue).size();
}

// ---------------------------------------------------------------- état
struct Ev {
    enum { TOUCHE, BASCULE, MOLETTE, CLIC } type;
    unsigned tv = 0, sc = 0;
    bool repetee = false;
    int n = 0;
};
std::mutex g_ev_mx;
std::vector<Ev> g_evs;   // évènements de la fenêtre, en attente du fil qui présente
std::atomic<bool> g_ouvert{false};
std::atomic<bool> g_relache{false};   // menu juste fermé : le jeu ne reçoit rien tant qu'un bouton reste appuyé
std::atomic<uint32_t> g_pad{0};
std::atomic<int32_t> g_pad_lx{0}, g_pad_ly{0};

bool g_pret = false;
int g_vue = V_GRAPHISMES;
int g_sel[V_NB] = {}, g_defil[V_NB] = {};
std::atomic<int> g_attente{0};   // 0 non, 1 le prochain bouton de la manette, 2 la prochaine touche : pour la ligne choisie
std::chrono::steady_clock::time_point g_attente_t;   // attente d'une touche : annulée après kAttente secondes
constexpr double kAttente = 6.0;
std::atomic<bool> g_essai{false};   // essai de la manette (page « disposition ») : elle ne dirige plus le menu
std::chrono::steady_clock::time_point g_essai_t;   // depuis quand Retour est tenu pendant l'essai
float g_essai_part = 0;   // part de la seconde de maintien qui en sort
int g_echange = -1, g_echange_pour = -1;   // dernier échange de touches : action déplacée, ligne qui l'a pris
bool g_confirme = false;   // une remise par défaut attend son deuxième appui
// « Quitter le jeu » : une fenêtre Non / Redémarrer / Oui par-dessus le menu, qui passe tout entier au rouge
bool g_alerte = false;
int g_alerte_sel = 0;   // 0 Non (choisi d'abord : le choix sûr), 1 Redémarrer, 2 Oui
constexpr int kAlerteBoutons = 3;
// Aperçu (demande de David, 2026-12-05) : dès qu'un réglage visible en jeu change, le menu s'efface et il ne reste que
// la ligne réglée, en bas de l'écran ; Retour ramène le menu
bool g_apercu = false;
std::chrono::steady_clock::time_point g_apercu_t;   // dernier changement de valeur
constexpr double kApercuPose = 0.5;   // sans changement depuis ce temps, la résolution de rendu est appliquée
bool g_pad_dernier = false;   // la dernière entrée venait d'une manette
uint32_t g_pad_avant = 0, g_pad_ignore = 0;
int g_dir = -1;            // direction tenue à la manette (0 haut, 1 bas, 2 gauche, 3 droite), -1 aucune
std::chrono::steady_clock::time_point g_dir_t, g_t0;
std::set<std::string> g_cles;   // clés de recomp.ini à écrire à la fermeture
bool g_volume_change = false;
bool g_volume_garde = true;     // le volume a pu être écrit pour le launcher
std::atomic<int> g_dem_reponse{0};
int g_dem_sel = 0;
uint32_t g_dem_avant = 0;
float g_souris_x = -1, g_souris_y = -1;
std::atomic<bool> g_tenu{false};   // bouton gauche enfoncé (clic et relache)
int g_tire = -1, g_tire_vue = -1;  // curseur tiré à la souris : sa ligne et sa page ; -1 aucun
Zone g_tire_zone{};                // sa piste au moment du clic : la ligne change de place quand l'aperçu s'ouvre

// raccourcis à la manette (menu_raccourcis.h)
std::mutex g_rac_mx;                       // le fil du jeu lit la manette, celui qui présente applique les pas
raccourci::Suivi g_rac_suivi;              // sous g_rac_mx
std::vector<raccourci::Pas> g_rac_pas;     // pas demandés pendant la partie, sous g_rac_mx
std::atomic<uint64_t> g_rac_actifs{0};     // raccourci::bit_du_code de chaque raccourci donné
std::atomic<uint32_t> g_rac_tenus{0};      // boutons de raccourci maintenus : leur liste se montre
int g_rac_montre = -1;                     // ligne montrée seule après un pas, -1 aucune
int g_rac_montre_code = 0;                 // et le raccourci qui l'a réglée
std::chrono::steady_clock::time_point g_rac_t;
constexpr double kRacDuree = 1.8;          // secondes à l'écran après le dernier pas
int g_capture = -1;                        // fenêtre « Raccourci » ouverte pour cette ligne
std::string g_capture_note;                // pourquoi le dernier essai n'a pas été pris
bool g_capture_croix = false;              // la croix a servi depuis que quelque chose est tenu
int g_rac_deplace = -1, g_rac_deplace_pour = -1;   // raccourci repris à une autre ligne, ligne qui l'a pris
float g_h = 720;   // hauteur de la fenêtre au dernier dessin

// places des éléments au dernier dessin, pour la souris
std::vector<Zone> g_zones;

uint32_t bit(int entree) { return 1u << entree; }
int entree_de(int action, int defaut) {   // entrée de la manette donnée à un bouton de la Switch
    const int e = settings().pad[action];
    return e > Settings::P_AUCUNE && e < Settings::P_NB ? e : defaut;
}
int entree_valider() { return entree_de(Settings::K_A, Settings::P_EST); }
int entree_retour() {
    const int e = entree_de(Settings::K_B, Settings::P_SUD);
    return e != entree_valider() ? e : e == Settings::P_SUD ? Settings::P_EST : Settings::P_SUD;
}

bool defaut_clavier() {
    const Settings d;
    return !memcmp(d.keys, settings().keys, sizeof d.keys);
}

void enregistrer() {
    if (g_volume_change) {
        g_volume_change = false;
        g_volume_garde = settings_volume_enregistrer(g_c.volume);
        // sans launcher (macOS, jeu lancé directement) : gardé dans recomp.ini (clé volume)
        if (!g_volume_garde) g_cles.insert("volume"), g_volume_garde = true;
    }
    if (g_cles.empty()) return;
    Settings s = settings();
    vers(g_c, s);
    std::vector<std::pair<std::string, std::string>> lignes;
    for (const auto& l : settings_lignes(s)) {
        const std::string groupe = l.first.compare(0, 4, "key_") == 0 ? "key_" : l.first.compare(0, 4, "pad_") == 0 ? "pad_" : l.first;
        if (g_cles.count(groupe)) lignes.push_back(l);
    }
    const bool ok = settings_enregistrer(lignes);
    std::string quoi;   // les valeurs écrites : un changement non voulu se retrouve dans le journal
    for (const auto& l : lignes) quoi += (quoi.empty() ? "" : ", ") + l.first + " = " + l.second;
    logf("menu", "%zu setting(s) %s %s: %s", lignes.size(), ok ? "written to" : "could NOT be written to", settings().file.c_str(),
         quoi.c_str());
    if (ok) g_cles.clear();
}

void ouvrir() {
    g_c.plein_ecran = hote::plein_ecran();   // Alt+Entrée et F11 l'ont peut-être changé
    g_c.volume = audio_out::volume();
    g_confirme = false;
    g_attente = 0;
    g_dans = false;
    g_pad_ignore = g_pad.load();   // les boutons qui l'ont ouvert ne comptent pas tant qu'ils restent appuyés
    g_pad_avant = 0;
    g_dir = -1;
    g_essai = false;
    g_echange = -1;
    g_alerte = false;
    g_apercu = false;
    g_capture = -1;
    g_rac_deplace = -1;
    g_rac_montre = -1;
    g_ouvert = true;
}
void fermer() {
#ifdef __APPLE__
    appliquer_curseurs();
#endif
    g_attente = 0;
    g_essai = false;
    g_confirme = false;
    g_alerte = false;
    g_apercu = false;
    g_capture = -1;
    enregistrer();
    g_relache = true;
    g_ouvert = false;
}

// zone morte et limite d'un stick à la réponse d'origine : fixes
bool bloquee(const Ligne& l) {
    return l.section == SEC_STICKS && l.genre == G_CURSEUR && !(l.cote ? g_c.courbe_d : g_c.courbe_g);
}
// macOS : la qualité d'agrandissement choisit la résolution de rendu (sauf perso) ; sans agrandisseur, pas de qualité
bool echelle_imposee(const Ligne& l) { return l.v == &Choix::echelle && g_c.agrandisseur && g_c.qualite < 4; }
bool sans_methode(const Ligne& l) { return l.v == &Choix::qualite && !g_c.agrandisseur; }
// netteté du FSR sous macOS : éteinte tant que le FSR ne sert pas
bool sans_fsr(const Ligne& l) {
#ifdef __APPLE__
    return l.v == &Choix::nettete && g_c.agrandisseur != 2;
#else
    (void)l;
    return false;
#endif
}
// netteté des textures : sans objet quand la 3D est rendue à la taille de l'écran
bool sans_agrandissement(const Ligne& l) { return l.v == &Choix::textures && g_c.echelle >= 100; }
// Ceux qu'on juge sur l'image du jeu et qui valent sans relancer : tous (demande de David, 2026-12-07). Une nouvelle
// ligne en direct qui change l'image est à ajouter ici ; la taille et les couleurs du menu n'y sont pas, elles se
// jugent sur le menu.
bool apercu_possible(const Ligne& l) {
    static int Choix::* const vus[] = {&Choix::plein_ecran, &Choix::tons,     &Choix::hdr_contraste, &Choix::hz,
                                       &Choix::vsync,       &Choix::position, &Choix::cadence,       &Choix::qualite,
                                       &Choix::echelle,     &Choix::nettete,  &Choix::textures,      &Choix::invites,
                                       &Choix::fps};
    if (l.relance || !l.applique) return false;
    for (auto m : vus)
        if (l.v == m) return true;
    return false;
}
void apercu_fin() {
    if (!g_apercu) return;
    g_apercu = false;
#ifdef __APPLE__
    appliquer_curseurs();
#endif
}
void changer(const Ligne& l, int v) {
    if (l.point >= 0) {   // courbe croissante : un point reste entre ses voisins
        const int bas = l.point ? g_c.*points_de(l.cote, l.point - 1) : 0;
        const int haut = l.point < 2 ? g_c.*points_de(l.cote, l.point + 1) : 100;
        v = std::clamp(v, bas, haut);
    }
    if (!l.v || g_c.*l.v == v || bloquee(l) || echelle_imposee(l) || sans_methode(l) || sans_fsr(l) || sans_agrandissement(l)) return;
    g_c.*l.v = v;
    if (l.applique) l.applique(v);
    if (g_ouvert && !g_demarrage && apercu_possible(l)) g_apercu = true, g_apercu_t = std::chrono::steady_clock::now();
    if (l.cle) g_cles.insert(l.cle);
    if (l.v == &Choix::souris) g_cles.insert("mouse_steer");   // les deux clés disent le choix
    if (l.v == &Choix::volume) g_volume_change = true;
#ifdef __APPLE__   // écrits ensemble : un « quality » resté dans recomp.ini reprendrait sinon la main sur la taille choisie
    if (l.v == &Choix::echelle) g_c.qualite = 4;   // taille choisie à la main (aussi sans agrandisseur) : perso
    if (l.v == &Choix::agrandisseur || l.v == &Choix::echelle || l.v == &Choix::qualite)
        g_cles.insert("metalfx"), g_cles.insert("render_scale");
    if (l.v == &Choix::agrandisseur) g_cles.insert("upscaler");
#endif
}

// ---- pages des contrôles : boutons de la manette, touches du clavier ----
void donner_bouton(int action, int entree) {   // une entrée déjà prise ailleurs : les deux échangent
    Settings& s = settings_vivants();
    const uint8_t avant = s.pad[action];
    if (entree != Settings::P_AUCUNE)
        for (int j = 0; j < Settings::PAD_NB; j++)
            if (j != action && s.pad[j] == entree) s.pad[j] = avant;
    s.pad[action] = (uint8_t)entree;
    g_cles.insert("pad_");
}
void donner_touche(int action, unsigned sc) {
    Settings& s = settings_vivants();
    const unsigned avant = s.keys[action];
    g_echange = -1;
    if (sc)
        for (int j = 0; j < Settings::K_NB; j++)
            if (j != action && s.keys[j] == sc) s.keys[j] = avant, g_echange = j, g_echange_pour = action;
    s.keys[action] = sc;
    g_cles.insert("key_");
}
void remettre_touches() {
    const Settings d;
    Settings& s = settings_vivants();
    memcpy(s.keys, d.keys, sizeof d.keys), g_cles.insert("key_");
}
void remettre_sticks() {
    const Settings d;
    const Choix defaut = choix_de(d);
    for (const Ligne& l : g_lignes)
        if (l.section == SEC_STICKS && l.cle) {
            g_c.*l.v = defaut.*l.v;
            l.applique(g_c.*l.v);
            g_cles.insert(l.cle);
        }
}
void remettre_gachettes() {
    const Settings d;
    const Choix defaut = choix_de(d);
    for (const Ligne& l : g_lignes)
        if (l.section == SEC_GACHETTES && l.cle) g_c.*l.v = defaut.*l.v, l.applique(g_c.*l.v), g_cles.insert(l.cle);
}
void remettre_boutons() {
    const Settings d;
    Settings& s = settings_vivants();
    memcpy(s.pad, d.pad, sizeof d.pad), g_cles.insert("pad_");
}

// ---- la manette dessinée ----
std::mutex g_brut_mx;
Brut g_brut;
Brut brut() {
    std::lock_guard<std::mutex> lk(g_brut_mx);
    return g_brut;
}
// famille dessinée : le choix du joueur, sinon celle détectée, sinon Xbox
int style_dessine() {
    const int choix = std::clamp(settings().controller_style, 0, 3);
    if (choix) return choix;
    const int f = brut().famille;
    return f ? f : controls::S_XBOX;
}
// bouton de la Switch que l'entrée e envoie, -1 : aucun
int action_de(int e) {
    for (int i = 0; i < Settings::PAD_NB; i++)
        if (settings().pad[i] == e) return i;
    return -1;
}
// l'entrée `choisie` à l'écran, puis le bouton q appuyé : q prend ce que choisie envoyait (les deux échangent) ; si elle
// n'envoyait rien, elle prend ce que q envoyait
void reassigner(int choisie, int q) {
    const int a = action_de(choisie);
    if (a >= 0) donner_bouton(a, q);
    else if (const int b = action_de(q); b >= 0) donner_bouton(b, choisie);
}
std::string nom_bouton(int action) {
    static const char* const lettres[] = {"A", "B", "X", "Y", "L", "R", "ZL", "ZR", "+", "−"};
    if (action < 10) return lettres[action];
    return T(("b_" + std::to_string(action)).c_str());
}
std::string nom_entree(int e) { return T(("e_" + std::to_string(e)).c_str()); }
// ce que le jeu fait du bouton de la Switch (texte « act_N », ou « act_N_aide ») ; vide : son écran des commandes
// n'en dit rien (ZL, ZR, clics des sticks, croix à gauche)
std::string nom_action(int action, const char* suite = "") {
    const std::string cle = "act_" + std::to_string(action) + suite;
    const char* t = T(cle.c_str());
    return t == cle.c_str() ? std::string() : std::string(t);   // T rend la clé quand il n'a pas de texte
}
// Touche d'une action avec ses modificateurs (mode souris, launcher : « Maj + W »), noms du clavier du joueur
std::string nom_combinaison(unsigned t) {
    std::string r;
    if (t & Settings::MODIF_CTRL) r += "Ctrl + ";
    if (t & Settings::MODIF_SHIFT) r += g_fr ? "Maj + " : "Shift + ";
    if (t & Settings::MODIF_ALT) r += "Alt + ";
    return r + hote::nom_touche(t & 0xFFFF);
}

// ---------------------------------------------------------------- raccourcis
// lignes qui peuvent en avoir un, dans l'ordre de kRaccourcis (settings.h)
const char* const kRacLignes[Settings::RA_NB] = {"aff",     "hz",       "vsync", "position", "cadence", "qualite",  "echelle", "nettete",
                                                 "textures", "vib",     "volume", "invites", "taille",  "couleurs", "fps"};
int rac_de(const Ligne& l) {
    if (!l.v || l.relance || !l.applique) return -1;   // seulement ce qui vaut tout de suite
    for (int i = 0; i < Settings::RA_NB; i++)
        if (!strcmp(l.nom, kRacLignes[i])) return i;
    return -1;
}
// bouton qui peut être tenu avec les réglages de la manette en cours : ce qu'il envoie ne se tient pas pour jouer (la
// bombe, Y ; la vue, − ; les clics des sticks)
bool tenable_ici(int e) {
    if (!raccourci::tenable(e)) return false;
    for (int i = 0; i < Settings::PAD_NB; i++)
        if (settings().pad[i] == e && i != Settings::K_Y && i != Settings::K_MINUS && i != Settings::K_LSTICK &&
            i != Settings::K_RSTICK)
            return false;
    return true;
}
void maj_raccourcis() {
    uint64_t actifs = 0;
    for (const Ligne& l : g_lignes)
        if (const int r = rac_de(l); r >= 0) actifs |= raccourci::bit_du_code(settings().shortcut[r]);
    g_rac_actifs = actifs;
}
// le raccourci r prend `code` (0 : retiré) ; celui qui l'avait le perd
void donner_raccourci(int r, int code) {
    Settings& s = settings_vivants();
    g_rac_deplace = -1;
    for (int j = 0; j < Settings::RA_NB; j++)
        if (j != r && code && s.shortcut[j] == code) {
            s.shortcut[j] = 0;
            g_cles.insert(std::string("shortcut_") + kRaccourcis[j]);
            g_rac_deplace = j, g_rac_deplace_pour = r;
        }
    s.shortcut[r] = (uint8_t)code;
    g_cles.insert(std::string("shortcut_") + kRaccourcis[r]);
    maj_raccourcis();
}
// la ligne choisie du menu, nullptr s'il n'y en a pas (clavier, courbe, liste des sections)
const Ligne* ligne_choisie() {
    if (g_vue == V_CLAVIER || g_vue == V_COURBE) return nullptr;
    if (g_vue == V_CONTROLES && (!g_dans || g_section == SEC_DISPOSITION)) return nullptr;
    const std::vector<int> lv = lignes_de(g_vue);
    const int sel = g_sel[g_vue];
    return sel >= 0 && sel < (int)lv.size() ? &g_lignes[lv[sel]] : nullptr;
}
bool raccourci_possible(const Ligne* l) {
    return l && rac_de(*l) >= 0 && !bloquee(*l) && !echelle_imposee(*l) && !sans_methode(*l) && !sans_fsr(*l) &&
           !sans_agrandissement(*l);
}
// le bouton qui ouvre la fenêtre « Raccourci » : le premier que le menu n'emploie pas
int entree_raccourci() {
    for (const int q : {(int)Settings::P_OUEST, (int)Settings::P_NORD})
        if (q != entree_valider() && q != entree_retour()) return q;
    return Settings::P_MISC1;
}
void ouvrir_capture() {
    const Ligne* l = ligne_choisie();
    if (!raccourci_possible(l)) return;
    apercu_fin();
    g_capture = (int)(l - g_lignes.data());
    g_capture_note.clear();
    g_capture_croix = true;   // le relâchement du bouton qui l'ouvre ne compte pas
    g_confirme = false;
    g_rac_deplace = -1;
}
void fermer_capture() {
    g_capture = -1;
    g_capture_note.clear();
    g_pad_ignore |= g_pad.load();   // ce qui est encore tenu n'agit pas sur le menu
    g_dir = -1;
}
std::string nom_sur_manette(int e);
// « X, VIEW, LS ou RS » : les boutons usuels que l'on peut tenir avec les réglages en cours
std::string noms_tenables() {
    std::vector<std::string> v;
    for (const int e : {(int)Settings::P_OUEST, (int)Settings::P_NORD, (int)Settings::P_EST, (int)Settings::P_SUD,
                        (int)Settings::P_BACK, (int)Settings::P_STICK_G, (int)Settings::P_STICK_D})
        if (tenable_ici(e)) v.push_back(nom_sur_manette(e));
    std::string t;
    for (size_t i = 0; i < v.size(); i++) t += (i == 0 ? "" : i + 1 == v.size() ? T("rac_ou") : ", ") + v[i];
    return t;
}
std::string texte_raccourci(int code) {
    return nom_sur_manette(raccourci::entree_du_code(code)) + " + " +
           T(raccourci::axe_du_code(code) ? "rac_gauche_droite" : "rac_haut_bas");
}
// la fenêtre « Raccourci » à la manette : un bouton tenu puis la croix ; Retirer et Retour agissent au relâchement,
// pour qu'un essai avec l'un d'eux tenu soit expliqué et non pris pour une sortie
void manette_capture(uint32_t e, uint32_t nouveaux, uint32_t relaches) {
    const int r = rac_de(g_lignes[g_capture]);
    if (const uint32_t croix = nouveaux & raccourci::kCroix) {
        g_capture_croix = true;
        const int axe = croix & (bit(Settings::P_HAUT) | bit(Settings::P_BAS)) ? raccourci::HAUT_BAS : raccourci::GAUCHE_DROITE;
        int autre = 0;
        for (int i = Settings::P_SUD; i < Settings::P_NB; i++) {
            if (!(e & bit(i)) || (raccourci::kCroix & bit(i))) continue;
            if (tenable_ici(i)) {
                donner_raccourci(r, raccourci::code(i, axe));
                fermer_capture();
                return;
            }
            autre = i;
        }
        g_capture_note = (autre ? nom_sur_manette(autre) + T("rac_refus") : std::string(T("rac_sans"))) + noms_tenables() + ".";
        return;
    }
    if (!g_capture_croix) {
        if (relaches & bit(entree_raccourci())) {
            if (settings().shortcut[r]) donner_raccourci(r, 0);
            fermer_capture();
        } else if (relaches & bit(entree_retour())) {
            fermer_capture();
        }
    }
    if (!(e & ~raccourci::kCroix)) g_capture_croix = false;
}
void pas_de_valeur(const Ligne& l, int sens);
// un pas demandé pendant la partie : la valeur change, et sa ligne se montre
void appliquer_pas(const raccourci::Pas& p) {
    for (const Ligne& l : g_lignes) {
        const int r = rac_de(l);
        if (r < 0 || settings().shortcut[r] != p.code) continue;
        g_c.plein_ecran = hote::plein_ecran();   // Alt+Entrée a pu le changer
        g_c.volume = audio_out::volume();
        if (!p.repete || l.genre == G_CURSEUR) pas_de_valeur(l, p.sens);   // croix tenue : les curseurs seulement
        g_rac_montre = (int)(&l - g_lignes.data());
        g_rac_montre_code = p.code;
        g_rac_t = std::chrono::steady_clock::now();
        return;
    }
}

// ---------------------------------------------------------------- actions
enum Act { A_HAUT, A_BAS, A_GAUCHE, A_DROITE, A_VALIDER, A_RETOUR, A_ONGLET_G, A_ONGLET_D };

void aller_onglet(int o) {
    g_vue = (o % V_NB_ONGLETS + V_NB_ONGLETS) % V_NB_ONGLETS;
    g_dans = false;
    g_confirme = false;
    g_attente = 0;
}
void pas_de_valeur(const Ligne& l, int sens) {
    if (!l.v) return;
    int v = g_c.*l.v + sens * l.pas;
    if (l.genre == G_CURSEUR) v = std::clamp(v, l.lo, l.hi);   // un curseur s'arrête à ses bouts
    else if (v > l.hi) v = l.lo;                              // un choix fait le tour
    else if (v < l.lo) v = l.hi;
    changer(l, v);
}
void choisir_style(int sens) {
    settings_vivants().controller_style = (std::clamp(settings().controller_style, 0, 3) + 4 + sens) % 4;
    g_cles.insert("controller_style");
}
// essai de la manette : la page « disposition », où rien ne dirige plus le menu jusqu'à Retour tenu, Échap ou un clic
void essayer() {
    g_vue = V_CONTROLES, g_section = SEC_DISPOSITION, g_dans = true;
    g_sel[V_CONTROLES] = controls::C_ESSAI;
    g_confirme = false, g_attente = 0;
    g_essai = true, g_essai_part = 0;
    g_essai_t = {};
}
// la page Contrôles : la liste des sections, ou la page de la section choisie
void agir_controles(Act a) {
    using namespace controls;
    int& sel = g_sel[V_CONTROLES];
    if (!g_dans) {
        if (a == A_HAUT) g_section = (g_section + SEC_NB - 1) % SEC_NB, sel = 0;
        else if (a == A_BAS) g_section = (g_section + 1) % SEC_NB, sel = 0;
        else if (a == A_DROITE || a == A_VALIDER) g_dans = true, sel = 0;
        else if (a == A_RETOUR) fermer();
        return;
    }
    if (a == A_RETOUR) {
        g_dans = false;
        return;
    }
    if (g_section != SEC_DISPOSITION) {   // des lignes à valeur
        const std::vector<int> lv = lignes_de(V_CONTROLES);
        const int n = (int)lv.size();
        if (!n) return;
        sel = std::clamp(sel, 0, n - 1);
        if (a == A_HAUT) sel = (sel + n - 1) % n;
        else if (a == A_BAS) sel = (sel + 1) % n;
        else if (g_lignes[lv[sel]].genre == G_PAGE) {
            if (a == A_VALIDER || a == A_DROITE) g_vue = g_lignes[lv[sel]].ouvre;
            else if (a == A_GAUCHE) g_dans = false;
        } else if (g_lignes[lv[sel]].genre == G_ACTION) {
            if (a == A_VALIDER) {   // remise par défaut : au deuxième appui
                if (!g_confirme) {
                    g_confirme = true;
                } else {
                    g_confirme = false;
                    if (g_lignes[lv[sel]].action == AC_REMETTRE_STICKS) remettre_sticks();
                    else remettre_gachettes();
                }
            } else if (a == A_GAUCHE) {
                g_dans = false;
            }
        } else if (a != A_VALIDER) pas_de_valeur(g_lignes[lv[sel]], a == A_GAUCHE ? -1 : 1);
        return;
    }
    if (sel == C_STYLE) {
        if (a == A_GAUCHE) choisir_style(-1);
        else if (a == A_DROITE || a == A_VALIDER) choisir_style(1);
        else if (a == A_BAS) sel = C_GAUCHE;
        else if (a == A_HAUT) sel = C_ESSAI;
        return;
    }
    if (sel == C_REMETTRE) {
        if (a == A_VALIDER) {
            if (!g_confirme) g_confirme = true;
            else g_confirme = false, remettre_boutons();
        } else if (a == A_HAUT) sel = C_DROITE + C_PAR_COTE - 1;
        else if (a == A_BAS) sel = C_STYLE;
        else if (a == A_GAUCHE) sel = C_ESSAI;
        return;
    }
    if (sel == C_ESSAI) {
        if (a == A_VALIDER) essayer();
        else if (a == A_HAUT) sel = C_GAUCHE + C_PAR_COTE - 1;
        else if (a == A_BAS) sel = C_STYLE;
        else if (a == A_DROITE) sel = C_REMETTRE;
        else if (a == A_GAUCHE) g_dans = false;
        return;
    }
    const bool droite = sel >= C_DROITE;
    const int rang = sel - (droite ? C_DROITE : C_GAUCHE);
    if (a == A_HAUT) sel = rang ? sel - 1 : C_STYLE;
    else if (a == A_BAS) sel = rang < C_PAR_COTE - 1 ? sel + 1 : droite ? C_REMETTRE : C_ESSAI;
    else if (a == A_GAUCHE) {
        if (droite) sel -= C_PAR_COTE;
        else g_dans = false;
    } else if (a == A_DROITE) {
        if (!droite) sel += C_PAR_COTE;
    } else if (a == A_VALIDER) {
        g_attente = 1;
        g_pad_ignore |= g_pad.load();   // le bouton qui valide n'est pas la réponse
    }
}

void alerte_valider() {
    const int choix = g_alerte_sel;
    g_alerte = false;
    if (choix == 0) return;
    enregistrer();
    if (choix == 1) {
        logf("menu", "restart asked from the in-game menu");
        hote::relancer();
    } else {
        logf("menu", "quit asked from the in-game menu");
        hote::quitter();
    }
}
void agir_alerte(Act a) {
    if (a == A_GAUCHE || a == A_HAUT) g_alerte_sel = (g_alerte_sel + kAlerteBoutons - 1) % kAlerteBoutons;
    else if (a == A_DROITE || a == A_BAS) g_alerte_sel = (g_alerte_sel + 1) % kAlerteBoutons;
    else if (a == A_VALIDER) alerte_valider();
    else if (a == A_RETOUR) g_alerte = false;
}

void agir(Act a) {
    if (g_capture >= 0) {   // clavier : seul Retour y agit
        if (a == A_RETOUR) fermer_capture();
        return;
    }
    if (g_alerte) {
        agir_alerte(a);
        return;
    }
    if (g_apercu) {   // gauche et droite règlent encore ; le reste ramène le menu (haut, bas et onglets agissent ensuite)
        if (a == A_GAUCHE || a == A_DROITE) {
            const std::vector<int> lv = lignes_de(g_vue);
            if (g_sel[g_vue] < (int)lv.size()) pas_de_valeur(g_lignes[lv[g_sel[g_vue]]], a == A_GAUCHE ? -1 : 1);
            return;
        }
        apercu_fin();
        if (a == A_RETOUR || a == A_VALIDER) return;
    }
    const int n = nb_lignes(g_vue);
    int& sel = g_sel[g_vue];
    if (a != A_VALIDER) g_confirme = false;
    if (g_vue == V_CONTROLES && a != A_ONGLET_G && a != A_ONGLET_D) {
        agir_controles(a);
        return;
    }
    switch (a) {
    case A_HAUT: sel = (sel + n - 1) % n; return;
    case A_BAS: sel = (sel + 1) % n; return;
    case A_ONGLET_G:
    case A_ONGLET_D: {
        const int o = g_vue < V_NB_ONGLETS ? g_vue : V_CONTROLES;
        aller_onglet(o + (a == A_ONGLET_D ? 1 : -1));
        return;
    }
    case A_RETOUR:
        if (g_vue >= V_NB_ONGLETS) g_vue = V_CONTROLES;   // d'une page à son onglet
        else fermer();
        return;
    default: break;
    }
    if (g_vue == V_CLAVIER) {
        if (sel >= nb_touches()) {   // « Remettre par défaut », au deuxième appui
            if (a != A_VALIDER) return;
            if (!g_confirme) g_confirme = true;
            else g_confirme = false, g_echange = -1, remettre_touches();
        } else if (a == A_VALIDER) {
            g_attente = 2;
            g_attente_t = std::chrono::steady_clock::now();
            g_echange = -1;
            g_pad_ignore |= g_pad.load();   // le bouton qui valide n'est pas la réponse
        }
        return;
    }
    const std::vector<int> lv = lignes_de(g_vue);
    const Ligne& l = g_lignes[lv[sel]];
    if (l.genre == G_PAGE) {
        if (a == A_VALIDER || a == A_DROITE) g_vue = l.ouvre;
    } else if (l.genre == G_ACTION) {
        if (a != A_VALIDER) return;
        if (l.action == AC_QUITTER) g_alerte = true, g_alerte_sel = 0, g_confirme = false;
        else if (l.action == AC_NOUVEAUTES) maj_mac::ouvrir_page();
    } else {
        pas_de_valeur(l, a == A_GAUCHE ? -1 : 1);
    }
}

// ---------------------------------------------------------------- entrées
void touche_menu(const Ev& e) {
    g_pad_dernier = false;
    if (g_essai) {   // essai de la manette : seul Échap (ou F1) agit
        if (!e.repetee && (e.tv == TV_ECHAP || e.tv == TV_RETOUR)) g_essai = false;
        return;
    }
    if (g_attente) {   // la touche attendue (page du clavier), ou Échap pour annuler
        if (e.repetee) return;
        if (e.tv == TV_ECHAP || e.tv == TV_F1) {
            g_attente = 0;
        } else if (g_attente == 2) {
            const int action = g_sel[V_CLAVIER];
            if (e.tv == TV_SUPPR) donner_touche(action, 0);
            else if (e.sc && (e.sc <= 0xFF || (e.sc >= 0xE000 && e.sc <= 0xE0FF))) donner_touche(action, e.sc);
            else return;
            g_attente = 0;
        }
        return;
    }
    if (g_capture >= 0 && e.tv == TV_SUPPR) {
        if (const int r = rac_de(g_lignes[g_capture]); settings().shortcut[r]) donner_raccourci(r, 0);
        fermer_capture();
        return;
    }
    switch (e.tv) {
    case TV_HAUT: agir(A_HAUT); break;
    case TV_BAS: agir(A_BAS); break;
    case TV_GAUCHE: agir(A_GAUCHE); break;
    case TV_DROITE: agir(A_DROITE); break;
    case TV_ENTREE:
        if (!e.repetee) agir(A_VALIDER);
        break;
    case TV_ESPACE:   // pas sur la page du clavier : on l'essaie, elle ne doit pas lancer un changement de touche
        if (!e.repetee && g_vue != V_CLAVIER) agir(A_VALIDER);
        break;
    case TV_ECHAP:
    case TV_RETOUR:
        if (!e.repetee) agir(A_RETOUR);
        break;
    case TV_Q:
    case TV_PAGE_HAUT:
        if (!e.repetee) agir(A_ONGLET_G);
        break;
    case TV_E:
    case TV_PAGE_BAS:
    case TV_TAB:
        if (!e.repetee) agir(A_ONGLET_D);
        break;
    default: break;
    }
}

const Zone* zone_sous(float x, float y, int genre_min) {
    for (auto it = g_zones.rbegin(); it != g_zones.rend(); ++it)   // les dernières dessinées sont au-dessus
        if (it->genre >= genre_min && x >= it->a.x && x < it->b.x && y >= it->a.y && y < it->b.y) return &*it;
    return nullptr;
}
// le curseur de la ligne i prend la valeur sous x ; au-delà d'un bout, ce bout
void curseur_vers(int i, float x) {
    const std::vector<int> lv = lignes_de(g_vue);
    if (i >= (int)lv.size()) return;
    const Ligne& l = g_lignes[lv[i]];
    const Zone& z = g_tire_zone;
    const float jeu = 8 * ui::unite(g_h, settings().menu_size);   // la zone déborde la piste de 8 points de chaque côté
    const float k = std::clamp((x - z.a.x - jeu) / std::max(1.0f, z.b.x - z.a.x - 2 * jeu), 0.0f, 1.0f);
    changer(l, std::clamp((int)std::lround(k * (l.hi - l.lo) / l.pas) * l.pas + l.lo, l.lo, l.hi));
}
void clic_menu(int bouton) {
    g_pad_dernier = false;
    if (g_essai) {   // un clic sort de l'essai
        g_essai = false;
        return;
    }
    if (g_capture >= 0) {   // un clic ferme la fenêtre « Raccourci »
        fermer_capture();
        return;
    }
    if (g_attente) {   // un clic annule l'attente
        g_attente = 0;
        return;
    }
    if (bouton == 1) {
        agir(A_RETOUR);
        return;
    }
    float x, y;
    if (!hote::souris(&x, &y)) return;
    const Zone* z = zone_sous(x, y, Z_LIGNE);
    if (g_alerte) {   // la fenêtre de sortie : seuls ses boutons répondent
        if (z && z->genre == Z_ALERTE) g_alerte_sel = z->i, alerte_valider();
        return;
    }
    if (!z) {
        apercu_fin();   // un clic sur le jeu ramène le menu
        return;
    }
    if (z->genre == Z_ONGLET) {
        aller_onglet(z->i);
        return;
    }
    if (z->genre == Z_SECTION) {
        g_vue = V_CONTROLES, g_section = z->i, g_dans = false, g_sel[V_CONTROLES] = 0;
        return;
    }
    if (z->genre == Z_STICK) {
        g_c.stick_vu = z->i;
        return;
    }
    if (z->genre == Z_COURBE) {   // courbe sur mesure : le point le plus proche prend la hauteur du clic
        const int cote = z->i;
        const float dz = settings().stick_deadzone[cote] / 100.0f, ext = settings().stick_outer[cote] / 100.0f;
        const float t = ((x - z->a.x) / std::max(1.0f, z->b.x - z->a.x) - dz) / std::max(0.01f, ext - dz);
        const int k = std::clamp((int)std::lround(t * 4) - 1, 0, stick::NB_POINTS - 1);
        g_c.stick_vu = cote;
        if (g_vue != V_COURBE) {   // l'aperçu de la page des sticks : il ouvre la page de la courbe
            g_vue = V_COURBE, g_dans = true;
            return;
        }
        const std::vector<int> lv = lignes_de(V_COURBE);
        for (int i = 0; i < (int)lv.size(); i++)
            if (g_lignes[lv[i]].point == k) {
                g_sel[V_COURBE] = i;
                changer(g_lignes[lv[i]], (int)std::lround(std::clamp((z->b.y - y) / (z->b.y - z->a.y), 0.0f, 1.0f) * 100));
            }
        return;
    }
    if (z->genre == Z_TOUCHE) {   // la touche elle-même : elle attend sa remplaçante
        g_sel[V_CLAVIER] = z->i;
        agir(A_VALIDER);
        return;
    }
    if (g_vue == V_CONTROLES) g_dans = true;
    if (z->genre >= Z_CASE) {
        if (g_sel[V_CONTROLES] != z->i) g_confirme = false;
        g_sel[V_CONTROLES] = z->i;
        if (z->genre == Z_CASE_GAUCHE) choisir_style(-1);
        else if (z->genre == Z_CASE_DROITE) choisir_style(1);
        else if (z->i != controls::C_STYLE) agir(A_VALIDER);
        return;
    }
    if (g_sel[g_vue] != z->i) g_confirme = false;
    g_sel[g_vue] = z->i;
    switch (z->genre) {
    case Z_GAUCHE: agir(A_GAUCHE); break;
    case Z_DROITE: agir(A_DROITE); break;
    case Z_CURSEUR:   // la valeur sous le clic, puis elle suit la souris tant que le bouton est tenu
        g_tire = z->i, g_tire_vue = g_vue;
        g_tire_zone = *z;
        curseur_vers(z->i, x);
        break;
    default: {   // la ligne elle-même : une page s'ouvre, une action se fait ; page du clavier, elle est seulement choisie
        bool valide = g_vue == V_CLAVIER && z->i >= nb_touches();   // (la touche se change en cliquant dessus)
        if (g_vue != V_CLAVIER) {
            const std::vector<int> lv = lignes_de(g_vue);
            valide = z->i < (int)lv.size() && g_lignes[lv[z->i]].genre >= G_PAGE;
        }
        if (valide) agir(A_VALIDER);
        break;
    }
    }
}

void manette_menu() {
    using namespace std::chrono;
    const uint32_t brut = g_pad.load();
    g_pad_ignore &= brut;   // un bouton ignoré compte de nouveau une fois relâché
    const uint32_t e = brut & ~g_pad_ignore;
    const uint32_t nouveaux = e & ~g_pad_avant;
    const uint32_t relaches = g_pad_avant & ~e;
    g_pad_avant = e;
    if (nouveaux) g_pad_dernier = true;
    if (g_capture >= 0) {
        manette_capture(e, nouveaux, relaches);
        return;
    }
    if (g_attente == 1) {   // le bouton attendu (la manette dessinée)
        for (int i = Settings::P_SUD; i < Settings::P_NB; i++)
            if (nouveaux & bit(i)) {
                reassigner(controls::entree_de_case(style_dessine(), g_sel[V_CONTROLES]), i);
                g_attente = 0;
                g_pad_ignore |= brut;   // ce bouton n'agit pas sur le menu tant qu'il reste appuyé
                break;
            }
        return;
    }
    if (g_attente) {   // attente d'une touche du clavier : Retour l'annule
        if (nouveaux & bit(entree_retour())) g_attente = 0, g_pad_ignore |= brut;
        return;
    }
    if (g_essai) {   // essai : rien ne dirige ; Retour tenu une seconde en sort
        const auto maintenant = steady_clock::now();
        if (!(e & bit(entree_retour()))) {
            g_essai_t = {}, g_essai_part = 0;
            return;
        }
        if (g_essai_t == steady_clock::time_point{}) g_essai_t = maintenant;
        g_essai_part = (float)duration<double>(maintenant - g_essai_t).count();
        if (g_essai_part >= 1.0f) {
            g_essai = false, g_essai_part = 0;
            g_pad_ignore |= brut;
            g_dir = -1;
        }
        return;
    }
    if (!g_alerte && (nouveaux & bit(entree_raccourci())) && raccourci_possible(ligne_choisie())) {
        ouvrir_capture();
        return;
    }
    if (g_vue == V_CONTROLES && (nouveaux & bit(Settings::P_BACK)) && !(e & bit(Settings::P_START))) {
        essayer();
        return;
    }
    // directions : la croix, ou le stick gauche au-delà de la mi-course ; tenues, elles se répètent
    constexpr int32_t T = 16384;
    // (pages des contrôles : on essaie les sticks, seule la croix dirige)
    const bool essai = g_vue == V_COURBE || g_vue == V_CONTROLES;
    const int32_t lx = essai ? 0 : g_pad_lx.load(), ly = essai ? 0 : g_pad_ly.load();
    int dir = -1;
    if (e & bit(Settings::P_HAUT) || ly > T) dir = 0;
    else if (e & bit(Settings::P_BAS) || ly < -T) dir = 1;
    else if (e & bit(Settings::P_GAUCHE) || lx < -T) dir = 2;
    else if (e & bit(Settings::P_DROITE) || lx > T) dir = 3;
    const auto t = steady_clock::now();
    if (dir != g_dir) {
        g_dir = dir;
        g_dir_t = t + milliseconds(380);
        if (dir >= 0) g_pad_dernier = true, agir((Act)dir);
    } else if (dir >= 0 && t >= g_dir_t) {
        g_dir_t = t + milliseconds(dir < 2 ? 90 : 70);
        agir((Act)dir);
    }
    if (nouveaux & bit(entree_valider())) agir(A_VALIDER);
    else if (nouveaux & bit(entree_retour())) agir(A_RETOUR);
    else if (nouveaux & bit(Settings::P_EPAULE_G)) agir(A_ONGLET_G);
    else if (nouveaux & bit(Settings::P_EPAULE_D)) agir(A_ONGLET_D);
}

// la manette ouvre et ferme le menu : bouton central, ou Back et Start ensemble
bool bascule_manette() {
    static uint32_t avant = 0;
    const uint32_t e = g_pad.load(), nouveaux = e & ~avant;
    avant = e;
    const uint32_t accord = bit(Settings::P_BACK) | bit(Settings::P_START);
    return (nouveaux & bit(Settings::P_GUIDE)) || ((e & accord) == accord && (nouveaux & accord));
}

void init() {
    g_pret = true;
    g_fr = language_code().compare(0, 2, "fr") == 0;
    g_cartes = hote::cartes();
    g_c = choix_de(settings());
    g_c.volume = audio_out::volume();
    g_depart = g_c;
    lignes_init();
    maj_raccourcis();
    g_t0 = std::chrono::steady_clock::now();
    if (settings().update_check) maj_mac::verifier();
    logf("menu", "in-game menu ready (F1, Insert, or the controller's centre button / Back + Start), %zu graphics card(s) listed",
         g_cartes.size());
}

// rappel de la touche du menu, les premières secondes de la partie (pas pendant le relevé des shaders, sans fenêtre)
constexpr double kRappelDuree = 9.0;
double rappel_age() { return std::chrono::duration<double>(std::chrono::steady_clock::now() - g_t0).count(); }
bool rappel_visible() {
    static const bool jamais = getenv("RECOMP_WINDOW_HIDDEN") != nullptr || getenv("RECOMP_NO_MENU_HINT") != nullptr;
    return !jamais && rappel_age() < kRappelDuree;
}

// ---------------------------------------------------------------- dessin
struct Vu {   // une ligne telle qu'elle se montre
    std::string nom, valeur, aide;
    Genre genre = G_CHOIX;
    float part = 0;         // curseur : part remplie
    bool relance = false;   // changée, vaut au prochain lancement
    const char* demande = nullptr;   // pas changée : prévient qu'il faudra relancer (clé de texte)
    bool attend = false;    // attend une touche ou un bouton
    bool alerte = false;    // valeur en ambre (« Confirmer ? »)
    bool eteinte = false;   // montrée, mais pas réglable pour le moment
    bool large = false;     // curseur à la valeur longue (rendu 3D : pourcentage et taille)
    bool vif = false;       // allure HUD : vaut tout de suite (pastille DIRECT)
    bool danger = false;    // allure HUD : quitter le jeu
    int options = 0, rang = 0;   // allure HUD : choix à peu d'options, sa position (les pastilles)
    const char* groupe = nullptr;
    std::string raccourci;       // son raccourci à la manette (« VIEW + HAUT/BAS »)
};
Vu voir_ligne(const Ligne& l, bool confirme);
Vu voir(int vue, int i) {
    Vu v;
    if (vue == V_CLAVIER) {
        v.genre = G_ACTION;
        if (i >= nb_touches()) {
            v.nom = T("remettre");
            v.aide = T("remettre_aide");
            if (g_confirme && g_sel[vue] == i) v.valeur = T("confirmer"), v.alerte = true;
            return v;
        }
        v.nom = nom_bouton(i);
        v.attend = g_attente && g_sel[vue] == i;
        if (v.attend) {
            const double reste = kAttente - std::chrono::duration<double>(std::chrono::steady_clock::now() - g_attente_t).count();
            v.valeur = std::string(T("attente_touche")) + "  " + std::to_string(std::max(1, (int)std::ceil(reste)));
        } else v.valeur = settings().keys[i] ? nom_combinaison(settings().keys[i]) : std::string(T("aucune_touche"));
        v.aide = T(v.attend ? "attente_touche_aide" : "ligne_clavier_aide");
        return v;
    }
    const std::vector<int> lv = lignes_de(vue);
    return voir_ligne(g_lignes[lv[i]], g_confirme && g_sel[vue] == i);
}
Vu voir_ligne(const Ligne& l, bool confirme) {
    Vu v;
    v.genre = l.genre;
    v.large = l.v == &Choix::echelle || l.v == &Choix::hdr_pic;
#ifdef __APPLE__
    v.large = v.large || l.v == &Choix::hz;   // « Unlimited » ne tient pas dans la place d'un nombre
#endif
    v.nom = T(l.nom);
    v.aide = T((std::string(l.nom) + "_aide").c_str());
    if (l.v) {
        const int val = g_c.*l.v;
        v.valeur = l.texte(val);
        v.part = l.hi > l.lo ? (float)(val - l.lo) / (float)(l.hi - l.lo) : 0;
        v.relance = l.relance && val != g_depart.*l.v;
        // souris : seul le passage à la visée du jeu, ou son abandon, attend le prochain lancement
        if (l.v == &Choix::souris) v.relance = (val == 2) != (g_depart.souris == 2);
        if (l.relance && !v.relance)
            v.demande = l.v == &Choix::souris && g_depart.souris != 2 ? "demande_visee" : "demande";
        if (g_demarrage) v.relance = false, v.demande = nullptr;   // tout vaut au lancement du jeu
        v.vif = !l.relance && l.applique != nullptr && !g_demarrage;
        if (l.genre == G_CHOIX && l.hi - l.lo >= 1 && l.hi - l.lo <= 5) v.options = l.hi - l.lo + 1, v.rang = val - l.lo;
    }
    v.groupe = groupe_de(l);
    v.danger = l.action == AC_QUITTER;
    if (l.action == AC_NOUVEAUTES) {
        maj_mac::Nouvelle n;
        if (nouvelle(&n)) v.valeur = n.version;
    }
    if (bloquee(l)) {   // réponse d'origine : zone morte de la manette Xbox (24 % à gauche, 27 % à droite), pas de limite
        v.eteinte = true;
        v.genre = G_CHOIX;
        v.valeur = pourcent(l.v == &Choix::zone_g ? 24 : l.v == &Choix::zone_d ? 27 : 100) + "  " + T("fixe");
        v.aide = T("zones_fixes");
    }
    if (sans_fsr(l)) {
        v.eteinte = true;
        v.genre = G_CHOIX;
        v.valeur = T("sans_fsr");
        v.relance = false;
        v.demande = nullptr;
    }
    if (sans_agrandissement(l)) {
        v.eteinte = true;
        v.genre = G_CHOIX;
        v.valeur = T("sans_agrandissement");
    }
#ifdef __APPLE__
    if (l.v == &Choix::qualite && g_c.agrandisseur) v.nom = tx_agrandisseur(g_c.agrandisseur);   // « FSR 3.1 » : Qualité
#endif
    if (echelle_imposee(l)) {
        v.eteinte = true;
        v.genre = G_CHOIX;
    }
    if (sans_methode(l)) {
        v.eteinte = true;
        v.genre = G_CHOIX;
        v.valeur = T("sans_methode");
    }
    // cadence réelle avec la synchronisation par balayage
    if ((l.v == &Choix::vsync || l.v == &Choix::hz) && g_c.vsync && scanline::refresh_hz() > 0) {
        const double ecran = scanline::refresh_hz();
        v.aide += std::string(" ") + T("vsync_cadence") + std::to_string((int)std::lround(ecran / scanline::divisor(curseur_en_hz(g_c.hz)))) +
                  T("vsync_cadence_2") + std::to_string((int)std::lround(ecran)) + " Hz.";
    }
    if (l.genre == G_PAGE && l.ouvre == V_CLAVIER) v.valeur = T(defaut_clavier() ? "defaut" : "perso_f");
    if (l.genre == G_ACTION && confirme) v.valeur = T("confirmer"), v.alerte = true;
    if (const int r = rac_de(l); r >= 0 && settings().shortcut[r]) v.raccourci = texte_raccourci(settings().shortcut[r]);
    if (l.v == &Choix::volume && !g_volume_garde) v.aide += std::string(" ") + T("volume_partie");
    return v;
}

// le bouton e, nommé comme la manette dessinée le nomme
std::string nom_sur_manette(int e) {
    const int style = style_dessine();
    if (style == controls::S_PLAYSTATION && e >= Settings::P_SUD && e <= Settings::P_NORD)
        return T(("ps_" + std::to_string(e)).c_str());
    const std::string t = controls::ecrit_sur_manette(style, e);
    return t.empty() ? nom_entree(e) : t;
}
// ce que montre la manette dessinée
controls::Sticks sticks_vus(int point_choisi) {
    controls::Sticks d;
    d.point_choisi = point_choisi;
    const Brut b = brut();
    auto part = [](int32_t v) { return std::clamp(v / 32767.0f, -1.0f, 1.0f); };
    d.x[0] = part(b.lx), d.y[0] = part(b.ly), d.x[1] = part(b.rx), d.y[1] = part(b.ry);
    const Settings& s = settings();
    for (int i = 0; i < 2; i++) {
        d.reponse[i] = std::clamp(s.stick_response[i], 0, 4);
        const bool origine = !d.reponse[i];
        d.interieure[i] = origine ? (i ? 27 : 24) : s.stick_deadzone[i];
        d.exterieure[i] = origine ? 100 : s.stick_outer[i];
        std::copy(s.stick_curve[i], s.stick_curve[i] + 3, d.points[i]);
    }
    d.vu = g_c.stick_vu;
    d.nom[0] = T("stick_g"), d.nom[1] = T("stick_d");
    d.titre_reponse = T("reponse");
    d.nom_reponse = tx_courbe(d.reponse[d.vu]);
    d.entree_sortie = T("entree_sortie");
    return d;
}
// Le clavier et la souris dessinés : chaque touche réglée avec ce que le jeu en fait. Les noms viennent du clavier du joueur.
std::string nom_court(int action) {
    static const char* const courts[] = {"A", "B", "X", "Y", "L", "R", "ZL", "ZR", "+", "−", "L3", "R3"};
    if (action < 12) return courts[action];
    if (action < 16) return "Pad";
    if (action < 20) return "LS";
    if (action < 24) return "RS";
    return action == 24 || action == 26 ? "SL" : "SR";
}
controls::ClavierSouris clavier_vu() {
    controls::ClavierSouris d;
    const Settings& s = settings();
    d.titre_clavier = T("kb_titre"), d.titre_souris = T("kb_souris");
    for (int code : controls::touches_du_dessin()) d.noms.push_back({code, hote::nom_touche(code)});
    auto dessinee = [&](int code) {
        for (const auto& n : d.noms)
            if (n.first == code) return true;
        return false;
    };
    auto entree = [&](int i) {
        controls::ClavierSouris::Entree e;
        e.action = nom_action(i, "_k");
        if (e.action.empty()) e.action = nom_action(i);
        e.pad = nom_court(i);
        if (i >= 12 && i < 24) {
            const int d4[4] = {2, 3, 0, 1};   // haut, bas, gauche, droite
            e.direction = d4[(i - 12) % 4];
            e.groupe = i < 16 ? 1 : i < 20 ? 2 : 3;
        }
        return e;
    };
    std::string autres;
    for (int i = 0; i < Settings::K_NB; i++) {
        const int code = s.keys[i] & 0xFFFF;
        if (!code) continue;
        if (!dessinee(code)) {
            autres += (autres.empty() ? "" : "  ·  ") + nom_combinaison(s.keys[i]) + " = " + nom_bouton(i);
            continue;
        }
        controls::ClavierSouris::Touche* t = nullptr;
        for (auto& x : d.touches)
            if (x.code == code) t = &x;
        if (!t) d.touches.push_back({code, {}}), t = &d.touches.back();
        t->fait.push_back(entree(i));
        if (s.keys[i] & Settings::MODIF_CTRL) t->fait.back().modif += "Ctrl+";
        if (s.keys[i] & Settings::MODIF_SHIFT) t->fait.back().modif += g_fr ? "Maj+" : "Shift+";
        if (s.keys[i] & Settings::MODIF_ALT) t->fait.back().modif += "Alt+";
    }
    if (!autres.empty()) d.autres = std::string(T("kb_autres")) + "  " + autres;
    const int mode = g_c.souris;
    d.souris_active = mode != 0;
    const int8_t* m = mode == 2 ? s.mouse_buttons : s.steer_buttons;
    for (int i = 0; i < Settings::M_NB; i++) {
        d.souris[i].nom = T(("kb_m" + std::to_string(i)).c_str());
        if (m[i] < 0) continue;
        d.souris[i].pad = nom_court(m[i]);
        const std::string act = nom_action(m[i]);
        d.souris[i].action = act.empty() ? d.souris[i].pad : act;
    }
    d.mouvement = T(mode == 1 ? "kb_pilote" : mode == 2 ? "kb_vise" : "kb_non");
    // piloter : Maj gauche et Espace accélèrent et freinent quand aucune action ne les a
    if (mode == 1) {
        auto libre = [&](int code) {
            for (int i = 0; i < Settings::K_NB; i++)
                if ((int)(s.keys[i] & 0xFFFF) == code) return false;
            return true;
        };
        const std::pair<int, int> imp[2] = {{0x2A, Settings::K_X}, {0x39, Settings::K_B}};
        for (const auto& p : imp) {
            if (!libre(p.first)) continue;
            auto e = entree(p.second);
            e.implicite = true;
            d.touches.push_back({p.first, {e}});
        }
    }
    return d;
}
controls::Gachettes gachettes_vues(int choisie) {
    controls::Gachettes d;
    const Brut b = brut();
    d.course[0] = std::clamp(b.lt / 32767.0f, 0.0f, 1.0f), d.course[1] = std::clamp(b.rt / 32767.0f, 0.0f, 1.0f);
    d.appui[0] = settings().trigger_point[0], d.appui[1] = settings().trigger_point[1];
    d.choisie = choisie;
    d.nom[0] = T("gachette_g"), d.nom[1] = T("gachette_d");
    d.appuyee = T("appuyee");
    return d;
}
controls::Disposition disposition() {
    using namespace controls;
    Disposition d;
    const int style = style_dessine(), choix = std::clamp(settings().controller_style, 0, 3);
    static const char* const noms[4] = {"Auto", "PlayStation", "Xbox", "Nintendo"};
    const Brut b = brut();
    d.style = style;
    d.nom_style = T("style_nom");
    d.choix_style = noms[choix];
    if (!choix) d.choix_style += std::string(" (") + (b.famille ? noms[b.famille] : T("style_aucune")) + ")";
    auto court = [](int a) { return a < 10 ? nom_bouton(a) : std::string(T(("c_" + std::to_string(a)).c_str())); };
    bool montre[Settings::PAD_NB] = {};
    for (int n = 0; n < 2 * C_PAR_COTE; n++)
        if (const int a = action_de(entree_de_case(style, C_GAUCHE + n)); a >= 0)
            d.envoie[n] = court(a), d.action[n] = nom_action(a), montre[a] = true;
    for (int a = 0; a < Settings::PAD_NB; a++)
        if (!montre[a] && settings().pad[a])
            d.aussi += (d.aussi.empty() ? std::string(T("aussi")) : std::string(", ")) + nom_entree(settings().pad[a]) + " → " + court(a);
    d.choix = g_dans ? std::clamp(g_sel[V_CONTROLES], 0, C_NB - 1) : -1;
    d.remettre = T(g_confirme && d.choix == C_REMETTRE ? "confirmer" : "remettre_manette");
    d.essayer = T("essayer");
    d.essai = g_essai;
    d.essai_sortie = T("essai_sortie");
    d.sortie = g_essai_part;
    d.attente = g_attente == 1;
    d.appuyes = g_pad.load();
    auto stick = [](int32_t v) { return std::clamp(v / 32767.0f, -1.0f, 1.0f); };
    d.lx = stick(b.lx), d.ly = stick(b.ly), d.rx = stick(b.rx), d.ry = stick(b.ry);
    d.lt = stick(b.lt), d.rt = stick(b.rt);
    return d;
}
// l'aide sous la page « disposition », et le genre de la case choisie (pour les invites)
Vu voir_case() {
    using namespace controls;
    Vu v;
    v.genre = G_PAGE;
    if (!g_dans) {
        v.genre = G_ACTION;
        v.aide = T("sec_0_aide");
        return v;
    }
    const int sel = std::clamp(g_sel[V_CONTROLES], 0, C_NB - 1);
    if (g_essai) {
        v.genre = G_ACTION;
        v.aide = T("essai_aide");
    } else if (sel == C_ESSAI) {
        v.genre = G_ACTION;
        v.aide = T("essayer_aide");
    } else if (sel == C_STYLE) {
        v.genre = G_CHOIX;
        v.aide = T("style_aide");
    } else if (sel == C_REMETTRE) {
        v.aide = T("remettre_aide");
    } else {
        const int e = entree_de_case(style_dessine(), sel), a = action_de(e);
        v.attend = g_attente == 1;
        const std::string fait = a >= 0 ? nom_action(a, "_aide") : std::string();
        if (v.attend && !fait.empty())
            v.aide = T("attend_action") + fait + " (Switch " + nom_bouton(a) + ")" + T("attend_fin");
        else if (v.attend)
            v.aide = (a >= 0 ? T("attend") + nom_bouton(a) : std::string(T("attend_rien"))) + T("attend_fin");
        else if (!fait.empty())
            v.aide = nom_sur_manette(e) + (g_fr ? " : " : ": ") + fait + T("envoie_action") + nom_bouton(a) + T("envoie_action_suite");
        else
            v.aide = nom_sur_manette(e) + (a >= 0 ? T("envoie") + nom_bouton(a) + T("envoie_suite") : std::string(T("envoie_rien")));
    }
    return v;
}

bool g_reglage_position = false;   // la position de la déchirure est choisie : mire sur les bords (dessiner)
void dessiner_menu(ui::Ctx& c) {
    using namespace ui;
    const float s = c.s, w = c.w, h = c.h;
    g_zones.clear();
    const int v0 = c.d->VtxBuffer.Size;   // fenêtre de sortie : tout le menu passe au rouge à partir d'ici
    // aperçu, et ligne montrée après un raccourci : ni voile ni panneau (ce qui est dessiné jusqu'à la ligne réglée est
    // découpé à rien)
    const bool apres_raccourci = !g_ouvert && g_rac_montre >= 0;
    const bool seule = g_apercu || apres_raccourci;
    if (seule) c.d->PushClipRect(ImVec2(0, 0), ImVec2(0, 0));
    c.d->AddRectFilled(ImVec2(0, 0), ImVec2(w, h), kVoile);
    const float marge = std::max(12 * s, h * 0.03f), bord = 26 * s;
    const float pw = std::min(w - 2 * marge, 1060 * s);
    const float h_entete = 58 * s, h_onglets = 42 * s, h_ligne = 38 * s, h_aide = 100 * s, h_invites = 46 * s;
    const int n = nb_lignes(g_vue);
    // la liste garde la hauteur de la vue la plus longue des onglets (le panneau ne change pas de taille d'un onglet à
    // l'autre), moins si la fenêtre est petite ; une page plus longue défile
    // (11 au moins : la place de la manette dessinée)
    int visibles = 11;
    for (int v : {(int)V_GRAPHISMES, (int)V_JEU}) visibles = std::max(visibles, nb_lignes(v));
    visibles = std::clamp(std::min(visibles, (int)((h - 2 * marge - h_entete - h_onglets - h_aide - h_invites) / h_ligne)), 3, 12);
    const float ph = h_entete + h_onglets + visibles * h_ligne + h_aide + h_invites;
    const ImVec2 a(std::floor((w - pw) * 0.5f), std::floor(std::max(marge * 0.5f, (h - ph) * 0.5f))), b(a.x + pw, a.y + ph);
    const float trait = std::max(1.0f, s);
    // allure HUD : coins coupés en haut à gauche et en bas à droite (ni ombre ni équerres, demande de David 2026-12-05)
    const float coupe = 18 * s;
    rect_coupe(c.d, a, b, coupe, 0b0101, kFond);
    rect_coupe(c.d, a, b, coupe, 0b0101, kTrait, false, trait);

    // ---- en-tête
    float y = a.y;
    {
        const float tx = a.x + bord + texte_milieu(c, c.f.code, 10.5f * s, a.x + bord, y + h_entete * 0.5f, kVert, "[ F1 ]") + 12 * s;
        texte_milieu(c, c.f.titre, 28 * s, tx, y + h_entete * 0.5f, kBlanc, T("titre"));
    }
    texte_milieu_droite(c, c.f.code, 10.5f * s, b.x - bord, y + h_entete * 0.5f, kEteint, T("jeu_nom"));
    y += h_entete;
    c.d->AddLine(ImVec2(a.x, y), ImVec2(b.x, y), kTrait, trait);

    // ---- onglets (et le titre de la page ouverte, à droite)
    const int onglet = g_vue < V_NB_ONGLETS ? g_vue : V_CONTROLES;
    static const char* const noms_onglets[V_NB_ONGLETS] = {"o_graphismes", "o_controles", "o_jeu"};
    float x = a.x + bord;
    for (int i = 0; i < V_NB_ONGLETS; i++) {
        const char* nom = T(noms_onglets[i]);
        char numero[4];
        snprintf(numero, sizeof numero, "%02d", i + 1);
        const float tw = taille_de(c.f.titre, 17 * s, nom).x, nw = taille_de(c.f.code, 10 * s, numero).x;
        const ImVec2 oa(x, y + 6 * s), ob(x + 12 * s + nw + 8 * s + tw + 16 * s, y + h_onglets - 6 * s);
        const bool ici = i == onglet;
        if (ici) rect_coupe(c.d, oa, ob, 8 * s, 0b0010, kVert);
        else rect_coupe(c.d, oa, ob, 8 * s, 0b0010, kRelief), rect_coupe(c.d, oa, ob, 8 * s, 0b0010, kContour, false, trait);
        texte_milieu(c, c.f.code, 10 * s, x + 12 * s, y + h_onglets * 0.5f, ici ? kEncre : kEteint, numero);
        texte_milieu(c, c.f.titre, 17 * s, x + 12 * s + nw + 8 * s, y + h_onglets * 0.5f, ici ? kEncre : kGris, nom);
        g_zones.push_back({oa, ob, Z_ONGLET, i});
        x = ob.x + 8 * s;
    }
    if (g_vue >= V_NB_ONGLETS)
        texte_milieu_droite(c, c.f.titre, 15 * s, b.x - bord, y + h_onglets * 0.5f, kTexte, T(g_vue == V_COURBE ? "p_courbe" : "p_clavier"));
    y += h_onglets;
    c.d->AddLine(ImVec2(a.x, y), ImVec2(b.x, y), kTrait, trait);

    // ---- lignes
    int& sel = g_sel[g_vue];
    int& defil = g_defil[g_vue];
    Vu choisie;
    const float px = 18 * s;
    // une ligne entre xa et xb
    // une pastille (DIRECT, REDÉMARRER, AU LANCEMENT) finissant en x ; rend sa largeur
    auto puce = [&](float xd, float ym, const char* t, int genre, bool sur_dalle) {   // genre : 0 vif, 1 relance, 2 demande
        const float cpx = 10 * s, tw = taille_de(c.f.code, cpx, t).x, hh = 16 * s;
        const ImVec2 pa(xd - tw - 12 * s, ym - hh * 0.5f), pb(xd, ym + hh * 0.5f);
        ImU32 fg = genre == 0 ? kSignal : genre == 1 ? kEncre : kEteint;
        if (genre == 1) c.d->AddRectFilled(pa, pb, kAmbre, 2 * s);
        else {
            if (sur_dalle) fg = kEncre;
            c.d->AddRect(pa, pb, genre == 0 ? fg : sur_dalle ? alpha(kEncre, 0.5f) : kContour, 2 * s, 0, trait);
        }
        texte_milieu(c, c.f.code, cpx, pa.x + 6 * s, ym + 0.5f * s, fg, t);
        return pb.x - pa.x;
    };
    // une ligne entre xa et xb (allure HUD : la ligne choisie est une dalle orange aux coins coupés)
    auto ligne = [&](const Vu& v, int i, float xa, float xb, float ya, bool choisi) {
        const float yb = ya + h_ligne, ym = (ya + yb) * 0.5f;
        g_zones.push_back({ImVec2(xa, ya), ImVec2(xb, yb), Z_LIGNE, i});
        const bool dalle = choisi && !v.eteinte;   // fond plein : textes en encre
        if (choisi) {
            const ImVec2 da(xa + trait, ya + 1 * s), db(xb - trait - 6 * s, yb - 2 * s);
            if (v.eteinte) {
                c.d->AddRectFilled(da, db, kRelief2);
                c.d->AddRectFilled(da, ImVec2(da.x + 3 * s, db.y), kVert);
            } else {
                const ImU32 fond = v.danger ? kDanger : kVert;
                // (sans lèvre sombre dessous : demande de David, 2026-12-05)
                rect_coupe(c.d, da, db, 10 * s, 0b0100, fond);
            }
        }
        const ImU32 col_nom = v.eteinte ? kEteint : dalle ? kEncre : v.danger ? kDanger : kTexte;
        texte_milieu(c, c.f.texte, px, xa + bord, ym, col_nom, v.nom.c_str());
        const float xr = xb - bord;
        const ImU32 col = v.eteinte ? kEteint : v.alerte || v.attend ? (dalle ? kEncre : kAmbre) : dalle ? kEncre : kVertPale;
        // la pastille de la ligne : redémarrer (changée), au lancement (pas changée), direct (vaut tout de suite)
        auto pastille = [&](float xd) {
            float lp = 0;
            if (v.relance) lp = puce(xd, ym, T("puce_relance"), 1, dalle);
            else if (v.demande && choisi) lp = puce(xd, ym, T("puce_demande"), 2, dalle);   // sur la ligne choisie seulement
            else if (v.vif && choisi) lp = puce(xd, ym, T("puce_vif"), 0, dalle);
            if (!v.raccourci.empty() && !seule) puce(lp > 0 ? xd - lp - 6 * s : xd, ym, v.raccourci.c_str(), 2, dalle);
        };
        if (v.genre == G_CURSEUR) {
            const float fl = 16 * s, piste = 190 * s, ep = 1 * s;
            // place de la valeur : fixe, pour que la piste ne bouge pas pendant qu'on la tire
#ifdef __APPLE__   // la résolution de rendu y ajoute le nom de l'agrandisseur
            const char* const long_max = "100% · 8888×8888 (MetalFX)";
#else
            const char* const long_max = "100% · 8888×8888";
#endif
            const float nombre = v.large ? std::max(64 * s, taille_de(c.f.gras, px, long_max).x + 16 * s) : 64 * s;
            const float x1 = xr - fl - nombre, x0 = x1 - piste;
            // piste fine graduée tous les 10 %, remplissage, curseur carré
            c.d->AddRectFilled(ImVec2(x0, ym - ep), ImVec2(x1, ym + ep), dalle ? alpha(kEncre, 0.3f) : kRelief2);
            if (!dalle)
                for (int k = 0; k <= 10; k++) {
                    const float tx = x0 + piste * k / 10.0f;
                    c.d->AddLine(ImVec2(tx, ym - (k % 5 ? 3 : 5) * s), ImVec2(tx, ym + (k % 5 ? 3 : 5) * s), kContour, trait);
                }
            const float xt = x0 + piste * v.part;
            c.d->AddRectFilled(ImVec2(x0, ym - ep), ImVec2(xt, ym + ep), dalle ? kEncre : choisi ? kVert : kVertFonce);
            c.d->AddRectFilled(ImVec2(xt - 4 * s, ym - 7 * s), ImVec2(xt + 4 * s, ym + 7 * s), dalle ? kEncre : kVertPale);
            texte_milieu_droite(c, c.f.gras, px, xr - fl, ym, col, v.valeur.c_str());   // aligné sur les valeurs des choix
            g_zones.push_back({ImVec2(x0 - 8 * s, ya), ImVec2(x1 + 8 * s, yb), Z_CURSEUR, i});
            pastille(x0 - 16 * s);
        } else {
            const bool choix = v.genre == G_CHOIX && !v.eteinte;
            const float fl = 16 * s;   // place d'une flèche
            const float place = (xb - xa) * 0.52f - 2 * fl;
            const float vpx = taille_qui_tient(c.f.gras, px, 11 * s, s, place, v.valeur.c_str());
            const float tw = taille_de(c.f.gras, vpx, v.valeur.c_str()).x;
            const float tx = xr - fl - tw;
            if (g_vue == V_CLAVIER && i < nb_touches()) {   // la touche dans sa case : c'est elle qu'on clique pour la changer
                const ImVec2 ka(tx - 12 * s, ya + 5 * s), kb(xr + 8 * s, yb - 5 * s);
                c.d->AddRectFilled(ka, kb, v.attend ? opacite(kAmbre, 36) : dalle ? alpha(kEncre, 0.12f) : kRelief, 2 * s);
                c.d->AddRect(ka, kb, v.attend ? kAmbre : dalle ? kEncre : kContour, 2 * s, 0, trait);
                g_zones.push_back({ka, kb, Z_TOUCHE, i});
            }
            texte_milieu(c, c.f.gras, vpx, tx, ym, col, v.valeur.c_str());
            float xg = tx - fl;   // bord gauche de ce qui est dessiné à droite
            if (choix) {   // flèches toujours là (éteintes hors de la ligne choisie)
                const ImU32 fc = dalle ? kEncre : kEteint;
                triangle(c, ImVec2(xr - 5 * s, ym), 9 * s, 1, fc);
                triangle(c, ImVec2(tx - fl + 5 * s, ym), 9 * s, 0, fc);
                if (v.options >= 2) {   // une pastille par option, celle en service pleine
                    const float pp = 5 * s, ecart = 4 * s, wp = v.options * pp + (v.options - 1) * ecart;
                    const float px0 = xg - 8 * s - wp;
                    for (int k = 0; k < v.options; k++) {
                        const ImVec2 qa(px0 + k * (pp + ecart), ym - pp * 0.5f);
                        const ImU32 qc = k == v.rang ? (dalle ? kEncre : kVertPale) : (dalle ? alpha(kEncre, 0.3f) : kContour);
                        c.d->AddRectFilled(qa, qa + ImVec2(pp, pp), qc);
                    }
                    xg = px0;
                }
            } else if (v.genre == G_PAGE) {
                triangle(c, ImVec2(xr - 5 * s, ym), 9 * s, 1, dalle ? kEncre : kGris);
            }
            if (v.genre == G_CHOIX) {   // moitié gauche : la valeur d'avant ; moitié droite : la suivante
                const float xm = tx + tw * 0.5f;
                g_zones.push_back({ImVec2(tx - fl - 8 * s, ya), ImVec2(xm, yb), Z_GAUCHE, i});
                g_zones.push_back({ImVec2(xm, ya), ImVec2(xb, yb), Z_DROITE, i});
            }
            pastille(xg - 14 * s);
        }
    };
    if (seule) {   // la ligne réglée seule, centrée en bas de l'écran, et comment revenir ou continuer
        c.d->PopClipRect();
        g_zones.clear();
        Vu vu;
        if (apres_raccourci) {
            vu = voir_ligne(g_lignes[g_rac_montre], false);
        } else {
            const std::vector<int> lv = lignes_de(g_vue);
            sel = std::clamp(sel, 0, std::max(0, (int)lv.size() - 1));
            g_reglage_position = g_vue == V_GRAPHISMES && g_lignes[lv[sel]].v == &Choix::position;
            vu = voir(g_vue, sel);
        }
        // plus large si le nom toucherait la pastille d'un curseur (« Résolution de rendu » et « DIRECT »)
        const float puce_x = 240 * s - taille_de(c.f.code, 10 * s, T("puce_vif")).x - 12 * s;
        const float manque = vu.genre == G_CURSEUR ? std::max(0.0f, bord + taille_de(c.f.texte, px, vu.nom.c_str()).x + 12 * s - puce_x) : 0;
        const float lg = std::min(733 * s + manque, w - 2 * marge);
        const float xa = std::floor((w - lg) * 0.5f), ya = std::floor(h - 53 * s - h_ligne);
        ligne(vu, 0, xa, xa + lg, ya, true);
        Invite v[] = {{kGaucheDroite, T("i_changer")}, {kRetour, T("i_retour"), T("t_echap")}};
        static std::string tenu;
        if (apres_raccourci) {
            tenu = nom_sur_manette(raccourci::entree_du_code(g_rac_montre_code));
            v[0] = {kTouche_, T("rac_maintenir"), tenu.c_str()};
            v[1] = {raccourci::axe_du_code(g_rac_montre_code) ? kGaucheDroite : kHautBas, T("i_changer")};
        }
        const float ipx = 12 * s, iw = invites(c, ImVec2(0, 0), v, 2, ipx, false), ih = ipx + 10 * s;
        const ImVec2 pa(std::floor((w - iw) * 0.5f), ya + h_ligne + 8 * s);
        c.d->AddRectFilled(pa - ImVec2(10 * s, 4 * s), pa + ImVec2(iw + 10 * s, ih + 4 * s), kFond, 3 * s);
        invites(c, pa, v, 2, ipx, true);
        return;
    }
    if (g_vue == V_CONTROLES) {   // la liste des sections à gauche, la page de la section à droite
        const float lg_liste = std::min(168 * s, pw * 0.18f), h_sec = 52 * s;
        const float x1 = a.x + lg_liste, y1 = y + visibles * h_ligne;
        static const char* const codes[SEC_NB] = {"CT.01", "LS.02", "TR.03", "VB.04", "KB.05"};
        for (int i = 0; i < SEC_NB; i++) {
            const ImVec2 sa(a.x + 10 * s, y + 10 * s + i * (h_sec + 6 * s)), sb(x1 - 10 * s, sa.y + h_sec);
            const bool ici = i == g_section, main_ = ici && !g_dans;
            if (main_) c.d->AddRectFilled(sa, sb, kVert, 2 * s);
            else if (ici) c.d->AddRectFilled(sa, sb, kFondLigne, 2 * s), c.d->AddRectFilled(sa, ImVec2(sa.x + 3 * s, sb.y), kVert);
            char cle[8];
            snprintf(cle, sizeof cle, "sec_%d", i);
            const float lw = sb.x - sa.x - 20 * s;
            const float npx = taille_qui_tient(c.f.titre, 16 * s, 9 * s, s, lw, T(cle));
            texte_milieu(c, c.f.code, 10 * s, sa.x + 12 * s, sa.y + 15 * s, main_ ? kEncre : kEteint, codes[i]);
            texte_milieu(c, c.f.titre, npx, sa.x + 12 * s, sa.y + 34 * s, main_ ? kEncre : ici ? kVert : kGris, T(cle));
            g_zones.push_back({sa, sb, Z_SECTION, i});
        }
        c.d->AddLine(ImVec2(x1, y), ImVec2(x1, y1), kTrait, trait);
        if (g_section == SEC_DISPOSITION) {
            controls::dessiner_disposition(c, ImVec2(x1 + trait, y), ImVec2(b.x - trait, y1), disposition(), g_zones);
            choisie = voir_case();
        } else {
            const std::vector<int> lv = lignes_de(V_CONTROLES);
            sel = std::clamp(sel, 0, std::max(0, (int)lv.size() - 1));
            // sticks et gâchettes : le tracé en haut, les lignes en bas
            const bool trace = g_section == SEC_STICKS || g_section == SEC_GACHETTES || g_section == SEC_CLAVIER;
            const float y_lignes = trace ? y1 - (int)lv.size() * h_ligne - 6 * s : y + 10 * s;
            if (g_section == SEC_STICKS)
                controls::dessiner_sticks(c, ImVec2(x1 + trait, y), ImVec2(b.x - trait, y_lignes), sticks_vus(-1), g_zones);
            if (g_section == SEC_CLAVIER)
                controls::dessiner_clavier_souris(c, ImVec2(x1 + trait, y), ImVec2(b.x - trait, y_lignes), clavier_vu());
            if (g_section == SEC_GACHETTES)
                controls::dessiner_gachettes(c, ImVec2(x1 + trait, y), ImVec2(b.x - trait, y_lignes),
                                             gachettes_vues(g_dans && sel < 2 ? sel : -1));
            for (int i = 0; i < (int)lv.size(); i++) {
                const Vu v = voir(V_CONTROLES, i);
                const bool choisi = g_dans && i == sel;
                if (choisi) choisie = v;
                ligne(v, i, x1, b.x, y_lignes + i * h_ligne, choisi);
            }
            if (!g_dans) {
                char cle[16];
                snprintf(cle, sizeof cle, "sec_%d_aide", g_section);
                choisie = Vu();
                choisie.genre = G_ACTION;
                choisie.aide = T(cle);
            }
        }
    } else if (g_vue == V_COURBE) {   // le stick et sa courbe en grand, les trois points en bas
        const std::vector<int> lv = lignes_de(V_COURBE);
        sel = std::clamp(sel, 0, std::max(0, n - 1));
        const float y_lignes = y + (visibles - (int)lv.size()) * h_ligne - 6 * s;
        controls::dessiner_courbe(c, ImVec2(a.x, y), ImVec2(b.x, y_lignes),
                                  sticks_vus(sel < (int)lv.size() ? g_lignes[lv[sel]].point : -1), g_zones);
        for (int i = 0; i < (int)lv.size(); i++) {
            const Vu v = voir(V_COURBE, i);
            if (i == sel) choisie = v;
            ligne(v, i, a.x, b.x, y_lignes + i * h_ligne, i == sel);
        }
    } else {
        sel = std::clamp(sel, 0, n - 1);
        if (sel < defil) defil = sel;
        if (sel >= defil + visibles) defil = sel - visibles + 1;
        defil = std::clamp(defil, 0, std::max(0, n - visibles));
        // allure HUD : un rail à gauche nomme les groupes (code, nom, crochet) ; les lignes commencent après lui
        const float rail = 128 * s, xl = a.x + rail - bord + 12 * s;
        const std::vector<int> lv = lignes_de(g_vue);
        std::vector<const char*> grp(n, nullptr);
        std::vector<int> rang(n, 0);
        for (int i = 0, r = 0; i < n && i < (int)lv.size(); i++) {
            grp[i] = groupe_de(g_lignes[lv[i]]);
            if (i > 0 && grp[i] != grp[i - 1]) r++;
            rang[i] = r;
        }
        for (int k = 0; k < visibles && defil + k < n; k++) {
            const int i = defil + k;
            const Vu v = voir(g_vue, i);
            const bool choisi = i == sel;
            if (choisi) choisie = v;
            const float ya = y + k * h_ligne;
            if (grp[i] && (k == 0 || grp[i] != grp[i - 1])) {   // début d'un groupe (ou du morceau visible)
                int fin = k;
                while (fin + 1 < visibles && defil + fin + 1 < n && grp[defil + fin + 1] == grp[i]) fin++;
                const float yf = y + (fin + 1) * h_ligne;
                bool dedans = false;
                for (int q = k; q <= fin; q++) dedans |= defil + q == sel;
                if (k > 0) c.d->AddLine(ImVec2(a.x + bord, ya), ImVec2(b.x - bord, ya), alpha(kTrait, 0.7f), trait);
                char code[12];
                snprintf(code, sizeof code, "%02d.%d", g_vue + 1, rang[i] + 1);
                texte_milieu(c, c.f.code, 10 * s, a.x + bord, ya + 12 * s, kVert, code);
                const std::string nom = T(grp[i]);
                const float gpx = taille_qui_tient(c.f.code, 10.5f * s, 9 * s, s, rail - bord - 20 * s, nom.c_str());
                texte_milieu(c, c.f.code, gpx, a.x + bord, ya + 27 * s, dedans ? kTexte : kGris, nom.c_str());
                const float xc = a.x + rail - 10 * s, ca = ya + 8 * s, cb = yf - 8 * s;
                const ImU32 cc = dedans ? kGris : kContour;
                c.d->AddLine(ImVec2(xc, ca), ImVec2(xc, cb), cc, trait);
                c.d->AddLine(ImVec2(xc - 5 * s, ca), ImVec2(xc, ca), cc, trait);
                c.d->AddLine(ImVec2(xc - 5 * s, cb), ImVec2(xc, cb), cc, trait);
            }
            ligne(v, i, grp[i] ? xl : a.x, b.x, ya, choisi);
        }
        if (n > visibles) {   // ascenseur
            const float piste = visibles * h_ligne, hb = piste * visibles / n, yb0 = y + piste * defil / n;
            c.d->AddRectFilled(ImVec2(b.x - 5 * s, yb0 + 2 * s), ImVec2(b.x - 2 * s, yb0 + hb - 2 * s), alpha(kVert, 0.55f), 2 * s);
        }
    }
    y += visibles * h_ligne;
    c.d->AddLine(ImVec2(a.x, y), ImVec2(b.x, y), kTrait, trait);

    {
        const std::vector<int> lv = lignes_de(V_GRAPHISMES);
        g_reglage_position = g_vue == V_GRAPHISMES && sel >= 0 && sel < (int)lv.size() && g_lignes[lv[sel]].v == &Choix::position;
    }

    // ---- aide de la ligne choisie, puis ce qui est en service ou ce qui attend le prochain lancement
    {
        float largeur = pw - 2 * bord;
        float apx = 15 * s;
        std::string note;
        ImU32 note_col = kGris;
        if (choisie.relance) {
            note = T("relance_note"), note_col = kAmbre;
        } else if (g_vue == V_CLAVIER && g_echange >= 0 && g_sel[V_CLAVIER] == g_echange_pour) {
            const unsigned t = settings().keys[g_echange];
            note = std::string(T("echange")) + nom_bouton(g_echange) + T("echange_suite") +
                   (t ? nom_combinaison(t) : std::string(T("aucune_touche"))) + ".";
            note_col = kAmbre;
        } else if (g_demarrage && g_vue < V_NB_ONGLETS && !(g_vue == V_CONTROLES && g_dans)) {
            note = T("dem_note");
        } else if (g_vue == V_CONTROLES && g_section == SEC_DISPOSITION && g_dans && g_pad_dernier && !g_essai) {
            note = T("disposition_croix");
        } else if (g_vue == V_GRAPHISMES) {
            const std::string t = hote::technique(), carte = hote::carte();
            if (choisie.vif) note = T("vif_note");
            if (!t.empty()) note += (note.empty() ? "" : "   ·   ") + std::string(T("en_service")) + t;
            if (!carte.empty()) note += (note.empty() ? "" : "   ·   ") + std::string(T("carte_service")) + carte;
            note_col = kSignal;
        } else if (g_vue == V_COURBE || (g_vue == V_CONTROLES && g_section == SEC_STICKS && g_dans)) {
            note = T("sticks_essai");
        } else if (g_vue == V_JEU) {
            note = choisie.vif ? std::string(T("vif_note")) + "   ·   " + T("tourne") : T("tourne");
            if (choisie.vif) note_col = kSignal;
        }
        if (const Ligne* l = g_rac_deplace >= 0 ? ligne_choisie() : nullptr; l && rac_de(*l) == g_rac_deplace_pour) {
            for (const Ligne& o : g_lignes)
                if (rac_de(o) == g_rac_deplace) {
                    note = texte_raccourci(settings().shortcut[g_rac_deplace_pour]) + T("rac_deplace") + voir_ligne(o, false).nom +
                           T("rac_deplace_suite");
                    note_col = kAmbre;
                    break;
                }
        }
        // allure HUD : dans Graphismes et Jeu, le nom de la ligne en capitales dans la colonne du rail, l'aide à côté
        const bool etiquette = (g_vue == V_GRAPHISMES || g_vue == V_JEU) && !choisie.nom.empty();
        const float decal = etiquette ? 128 * s - bord + 12 * s : 0;
        if (etiquette) {
            const std::string nom = maj(choisie.nom);
            // renvoyé à la ligne dans la colonne du rail
            paragraphe(c, c.f.code, 10 * s, ImVec2(a.x + bord, y + 10 * s), kEteint, nom.c_str(), decal - 16 * s);
        }
        const float dispo = h_aide - 20 * s;
        auto hauteur = [&](float p) {
            float t = paragraphe(c, c.f.texte, p, ImVec2(0, 0), 0, choisie.aide.c_str(), largeur, false);
            if (!note.empty()) t += p * 0.55f + paragraphe(c, c.f.texte, p * 0.9f, ImVec2(0, 0), 0, note.c_str(), largeur, false);
            return t;
        };
        largeur -= decal;
        while (apx > 10 * s && hauteur(apx) > dispo) apx -= s;
        float ya = y + 10 * s;
        ya += paragraphe(c, c.f.texte, apx, ImVec2(a.x + bord + decal, ya), choisie.attend ? kAmbre : kTexte, choisie.aide.c_str(), largeur);
        if (!note.empty()) paragraphe(c, c.f.texte, apx * 0.9f, ImVec2(a.x + bord + decal, ya + apx * 0.55f), note_col, note.c_str(), largeur);
    }
    y += h_aide;
    c.d->AddLine(ImVec2(a.x, y), ImVec2(b.x, y), kTrait, trait);

    // ---- invites
    {
        const char* entree = T("t_entree");
        const char* echap = T("t_echap");
        const bool page = g_vue >= V_NB_ONGLETS;
        const bool dans = g_vue == V_CONTROLES && g_dans;
        std::vector<Invite> v;
        static std::string partage;   // le nom du bouton d'essai sur la manette dessinée
        partage = controls::ecrit_sur_manette(style_dessine(), Settings::P_BACK);
        if (g_attente || g_essai) {
            v.push_back({kTouche_, T("i_retour"), echap});
        } else if (g_alerte) {
            v.push_back({kGaucheDroite, T("i_choisir")});
            v.push_back({kValider, T("i_valider"), entree});
            v.push_back({kRetour, T("i_retour"), echap});
        } else {
            if (g_pad_dernier && g_vue == V_CONTROLES && !partage.empty()) v.push_back({kTouche_, T("i_essayer"), partage.c_str()});
            v.push_back({kHautBas, T("i_choisir")});
            if ((choisie.genre == G_CHOIX || choisie.genre == G_CURSEUR) && !choisie.eteinte) v.push_back({kGaucheDroite, T("i_changer")});
            if (choisie.genre >= G_PAGE || g_vue == V_CLAVIER) v.push_back({kValider, T("i_valider"), entree});
            static std::string bouton_rac;
            if (g_pad_dernier && raccourci_possible(ligne_choisie())) {
                bouton_rac = nom_sur_manette(entree_raccourci());
                v.push_back({kTouche_, T("i_raccourci"), bouton_rac.c_str()});
            }
            if (!page) v.push_back({kOnglets, T("i_onglet")});
            v.push_back({kRetour, T(page || dans ? "i_retour" : "i_fermer"), echap});
        }
        float ipx = 15 * s;
        const float place = pw - 2 * bord;
        while (ipx > 9 * s && invites(c, ImVec2(0, 0), v.data(), (int)v.size(), ipx, false) > place) ipx -= s;
        const float iw = invites(c, ImVec2(0, 0), v.data(), (int)v.size(), ipx, false), ih = ipx + 10 * s;
        invites(c, ImVec2(b.x - bord - iw, y + (h_invites - ih) * 0.5f), v.data(), (int)v.size(), ipx, true);
        // allure HUD : à gauche, les changements qui attendent le prochain lancement
        if (const int na = nb_en_attente()) {
            const std::string t = na == 1 ? std::string(T("attente_1")) : std::to_string(na) + T("attente_n");
            const float cpx = 10.5f * s, ym = y + h_invites * 0.5f, xd = a.x + bord;
            if (xd + 15 * s + taille_de(c.f.code, cpx, t.c_str()).x + 24 * s < b.x - bord - iw) {
                c.d->AddRectFilled(ImVec2(xd, ym - 3.5f * s), ImVec2(xd + 7 * s, ym + 3.5f * s), kAmbre);
                texte_milieu(c, c.f.code, cpx, xd + 15 * s, ym, kAmbre, t.c_str());
            }
        }
    }

    // ---- « Quitter le jeu ? » : le menu entier passe au rouge, la fenêtre se pose au milieu du panneau
    if (g_alerte) {
        teinter_rouge(c.d, v0);
        c.d->AddRectFilled(a, b, rvb(0x000000, 110));
        const ImU32 rouge = kDanger, fond = rvb(0x170607, 250), texte_pale = rvb(0xF6D3D5);
        const char* noms[kAlerteBoutons] = {T("q_non"), T("q_relancer"), T("q_oui")};
        const char* aides[kAlerteBoutons] = {T("q_non_aide"), T("q_relancer_aide"), T("q_oui_aide")};
        const float pad = 26 * s, bh = 40 * s, gap = 10 * s, px_aide = 15 * s;
        float bw = 120 * s;
        for (const char* nm : noms) bw = std::max(bw, taille_de(c.f.gras, 17 * s, nm).x + 36 * s);
        float largeur = 3 * bw + 2 * gap;
        for (const char* t : aides) largeur = std::max(largeur, taille_de(c.f.texte, px_aide, t).x);
        largeur = std::min(largeur + 2 * pad, pw - 2 * bord);
        const std::string titre = maj(T("q_titre"));
        const float fh = 44 * s + 34 * s + bh + 2 * pad;
        const ImVec2 fa(std::floor((a.x + b.x - largeur) * 0.5f), std::floor((a.y + b.y - fh) * 0.5f)), fb(fa.x + largeur, fa.y + fh);
        rect_coupe(c.d, fa, fb, 14 * s, 0b0101, fond);
        rect_coupe(c.d, fa, fb, 14 * s, 0b0101, rouge, false, std::max(1.0f, 1.5f * s));
        float yy = fa.y + pad + 14 * s;
        const float tx = fa.x + pad + texte_milieu(c, c.f.code, 10.5f * s, fa.x + pad, yy, rouge, "[ ! ]") + 12 * s;
        texte_milieu(c, c.f.titre, 22 * s, tx, yy, kBlanc, titre.c_str());
        yy += 36 * s;
        // l'aide suit le bouton choisi ; trop longue pour la fenêtre, elle rapetisse
        float pa = px_aide;
        while (pa > 10 * s && taille_de(c.f.texte, pa, aides[g_alerte_sel]).x > largeur - 2 * pad) pa -= s;
        texte_milieu(c, c.f.texte, pa, fa.x + pad, yy, texte_pale, aides[g_alerte_sel]);
        yy += 30 * s;
        float bx = fb.x - pad - (3 * bw + 2 * gap);
        for (int i = 0; i < kAlerteBoutons; i++) {
            const ImVec2 ba(bx, yy), bb(bx + bw, yy + bh);
            const bool ici = i == g_alerte_sel;
            if (ici) rect_coupe(c.d, ba, bb, 8 * s, 0b0100, rouge);
            else rect_coupe(c.d, ba, bb, 8 * s, 0b0100, rvb(0x2A0C0F)), rect_coupe(c.d, ba, bb, 8 * s, 0b0100, rvb(0x7A2A2F), false, trait);
            texte_milieu_centre(c, c.f.gras, 17 * s, (ba.x + bb.x) * 0.5f, (ba.y + bb.y) * 0.5f, ici ? kEncre : texte_pale, noms[i]);
            g_zones.push_back({ba, bb, Z_ALERTE, i});
            bx += bw + gap;
        }
    }

    // ---- fenêtre « Raccourci » : ce qu'il faut faire, le raccourci en place, pourquoi un essai n'a pas été pris
    if (g_capture >= 0) {
        const Ligne& l = g_lignes[g_capture];
        const int code = settings().shortcut[rac_de(l)];
        c.d->AddRectFilled(a, b, rvb(0x000000, 140));
        const float pad = 26 * s, largeur = std::min(600 * s, pw - 2 * bord), dedans = largeur - 2 * pad;
        const std::string titre = maj(std::string(T("rac_titre")) + "  ·  " + voir_ligne(l, false).nom);
        const std::string quoi = T("rac_tenir") + noms_tenables() + T("rac_tenir_suite");
        const std::string etat = code ? T("rac_actuel") + texte_raccourci(code) : std::string(T("rac_aucun"));
        struct Bloc { const char* t; float px; ImU32 col; float apres; };
        const Bloc blocs[] = {{quoi.c_str(), 17 * s, kTexte, 6 * s},
                              {T("rac_paire"), 14 * s, kGris, 4 * s},
                              {T("rac_court"), 14 * s, kGris, 14 * s},
                              {etat.c_str(), 15 * s, kVertPale, 6 * s},
                              {g_capture_note.empty() ? nullptr : g_capture_note.c_str(), 15 * s, kAmbre, 0}};
        float haut = 0;
        for (const Bloc& bl : blocs)
            if (bl.t) haut += paragraphe(c, c.f.texte, bl.px, ImVec2(0, 0), 0, bl.t, dedans, false) + bl.apres;
        const float h_titre = 40 * s, h_pied = 40 * s, fh = pad + h_titre + haut + h_pied + pad;
        const ImVec2 fa(std::floor((a.x + b.x - largeur) * 0.5f), std::floor((a.y + b.y - fh) * 0.5f)), fb(fa.x + largeur, fa.y + fh);
        rect_coupe(c.d, fa, fb, 14 * s, 0b0101, kFond);
        rect_coupe(c.d, fa, fb, 14 * s, 0b0101, kVert, false, std::max(1.0f, 1.5f * s));
        const float tpx = taille_qui_tient(c.f.titre, 22 * s, 12 * s, s, dedans, titre.c_str());
        texte_milieu(c, c.f.titre, tpx, fa.x + pad, fa.y + pad + 12 * s, kBlanc, titre.c_str());
        float yy = fa.y + pad + h_titre;
        for (const Bloc& bl : blocs)
            if (bl.t) yy += paragraphe(c, c.f.texte, bl.px, ImVec2(fa.x + pad, yy), bl.col, bl.t, dedans) + bl.apres;
        static std::string bouton;
        bouton = nom_sur_manette(entree_raccourci());
        std::vector<Invite> v;
        if (code) v.push_back({kTouche_, T("i_retirer"), bouton.c_str()});
        v.push_back({kRetour, T("i_retour"), T("t_echap")});
        const float ipx = 14 * s, iw = invites(c, ImVec2(0, 0), v.data(), (int)v.size(), ipx, false);
        invites(c, ImVec2(fb.x - pad - iw, fb.y - pad - ipx - 10 * s), v.data(), (int)v.size(), ipx, true);
    }

    // ---- souris : la ligne sous le curseur est choisie quand il bouge (jamais pendant une attente)
    float mx, my;
    if (hote::souris(&mx, &my) && (std::fabs(mx - g_souris_x) > 1 || std::fabs(my - g_souris_y) > 1)) {
        const bool premier = g_souris_x < 0;
        g_souris_x = mx, g_souris_y = my;
        if (!premier && g_alerte) {
            for (const Zone& z : g_zones)
                if (z.genre == Z_ALERTE && mx >= z.a.x && mx < z.b.x && my >= z.a.y && my < z.b.y) g_alerte_sel = z.i;
        } else if (!premier && !g_attente && !g_essai && g_tire < 0 && g_capture < 0) {   // pendant qu'un curseur est tiré, la ligne ne change pas
            for (const Zone& z : g_zones)
                if ((z.genre == Z_LIGNE || z.genre == Z_CASE) && mx >= z.a.x && mx < z.b.x && my >= z.a.y && my < z.b.y &&
                    (sel != z.i || (g_vue == V_CONTROLES && !g_dans))) {
                    sel = z.i;
                    if (g_vue == V_CONTROLES) g_dans = true;
                    g_confirme = false;
                    g_pad_dernier = false;
                }
        }
    }
}

void dessiner_compteur(ui::Ctx& c) {
    using namespace ui;
    const float s = c.s, px = 17 * s;
    char t[32];
    snprintf(t, sizeof t, "%.0f FPS", hote::images_par_seconde());
    const ImVec2 tt = taille_de(c.f.gras, px, t);
    const float m = 12 * s, pad_x = 9 * s, hh = px + 10 * s;
    // en haut à droite ; HUD aux bords (hud_edges, écran large) : le compteur de mission y est, donc en bas à gauche,
    // au-dessus du rappel de la touche du menu quand il est affiché
    // seconde ligne, plus petite, quand MetalFX ou le FSR travaille : part de la taille de sortie et taille rendue
    char u[64] = "";
    uint32_t rw = 0, rh = 0, ow = 0, oh = 0;
    const char* qui = mfx::en_service(&rw, &rh, &ow, &oh) ? "MetalFX" : fsr::en_service(&rw, &rh, &ow, &oh) ? "FSR" : nullptr;
    if (qui && ow)
        snprintf(u, sizeof u, "%s %s · %u×%u", qui, pourcent((int)std::lround(rw * 100.0 / ow)).c_str(), rw, rh);
    const float px2 = 12 * s, h2 = u[0] ? px2 + 7 * s : 0;
    const float larg = std::max(tt.x, u[0] ? taille_de(c.f.texte, px2, u).x : 0.0f) + 2 * pad_x;
    ImVec2 b(c.w - m, m + hh + h2), a(b.x - larg, m);
    if (settings().hud_edges && c.w * 9 > c.h * 16 * 1.05f) {
        const float bas = c.h - m - (rappel_visible() ? 44 * s : 0);
        a = ImVec2(m, bas - hh - h2), b = ImVec2(m + larg, bas);
    }
    c.d->AddRectFilled(a, b, opacite(kFond, 200), 4 * s);
    texte_milieu(c, c.f.gras, px, a.x + pad_x, a.y + hh * 0.5f, kVert, t);
    if (u[0]) texte_milieu(c, c.f.texte, px2, a.x + pad_x, a.y + hh + h2 * 0.5f - 2 * s, kVertPale, u);
}

// bouton de raccourci maintenu (demande de David, 2026-12-05) : en bas au centre, ce que la croix règle avec lui, et la
// valeur en place
void dessiner_tenus(ui::Ctx& c, uint32_t tenus) {
    using namespace ui;
    const float s = c.s;
    std::vector<std::string> textes;   // gardés le temps du dessin : les invites n'en ont que les adresses
    textes.reserve(2 * Settings::RA_NB + Settings::P_NB);
    std::vector<Invite> v;
    for (int e = 1; e < Settings::P_NB; e++) {
        if (!(tenus >> e & 1)) continue;
        bool nomme = false;
        for (const int axe : {raccourci::HAUT_BAS, raccourci::GAUCHE_DROITE})
            for (const Ligne& l : g_lignes) {
                const int r = rac_de(l);
                if (r < 0 || settings().shortcut[r] != raccourci::code(e, axe)) continue;
                if (!nomme) {
                    textes.push_back(nom_sur_manette(e));
                    v.push_back({kTouche_, T("rac_maintenir"), textes.back().c_str()});
                    nomme = true;
                }
                const Vu vu = voir_ligne(l, false);
                textes.push_back(vu.nom + "  " + vu.valeur);
                v.push_back({axe == raccourci::HAUT_BAS ? kHautBas : kGaucheDroite, textes.back().c_str()});
            }
    }
    if (v.empty()) return;
    float px = 15 * s;
    while (px > 9 * s && invites(c, ImVec2(0, 0), v.data(), (int)v.size(), px, false) > c.w - 48 * s) px -= s;
    const float iw = invites(c, ImVec2(0, 0), v.data(), (int)v.size(), px, false), ih = px + 10 * s;
    const ImVec2 p(std::floor((c.w - iw) * 0.5f), std::floor(c.h - ih - 22 * s));
    const ImVec2 a = p - ImVec2(14 * s, 8 * s), b = p + ImVec2(iw + 14 * s, ih + 8 * s);
    rect_coupe(c.d, a, b, 10 * s, 0b0101, kFond);
    rect_coupe(c.d, a, b, 10 * s, 0b0101, kTrait, false, std::max(1.0f, s));
    invites(c, p, v.data(), (int)v.size(), px, true);
}

void dessiner_rappel(ui::Ctx& c) {
    using namespace ui;
    const float s = c.s, px = 15 * s, hh = px + 10 * s, m = 14 * s, pad_x = 10 * s;
    const Invite in{kTouche_, T("rappel"), "F1"};
    Ctx c2 = c;
    c2.pad = false;
    const float iw = invites(c2, ImVec2(0, 0), &in, 1, px, false);
    const ImVec2 a(m, c.h - m - hh - 2 * 6 * s), b(m + iw + 2 * pad_x, c.h - m);
    c.d->AddRectFilled(a, b, opacite(kFond, 210), 5 * s);
    invites(c2, ImVec2(a.x + pad_x, a.y + 6 * s), &in, 1, px, true);
    // sans écran de démarrage, la nouvelle version s'annonce ici, au-dessus
    maj_mac::Nouvelle n;
    if (settings().start_screen || !nouvelle(&n)) return;
    const std::string t = std::string(T("maj_rappel")) + "  " + n.version;
    const float lt = c.f.texte->CalcTextSizeA(px, FLT_MAX, 0, t.c_str()).x, haut = b.y - a.y;
    const ImVec2 na(a.x, a.y - haut - 6 * s), nb(a.x + lt + 2 * pad_x, a.y - 6 * s);
    c.d->AddRectFilled(na, nb, opacite(kFond, 210), 5 * s);
    texte_milieu(c, c.f.texte, px, na.x + pad_x, (na.y + nb.y) * 0.5f, kVert, t.c_str());
}

}  // namespace

// ---------------------------------------------------------------- interface (menu.h)
bool touche(unsigned tv, unsigned scancode, bool repetee) {
    // F1 ouvre et ferme toujours ; Inser aussi, sauf si le joueur l'a donnée à une action du jeu
    bool bascule = tv == TV_F1;
    if (tv == TV_INSER) {
        bascule = true;
        // (seule ou dans une combinaison)
        for (int i = 0; i < Settings::K_NB; i++) bascule = bascule && (settings().keys[i] & 0xFFFF) != SC_INSER;
    }
    const bool ouvert = g_ouvert.load();
    if (bascule && !(ouvert && g_attente)) {
        if (!repetee) {
            std::lock_guard<std::mutex> lk(g_ev_mx);
            g_evs.push_back({Ev::BASCULE});
        }
        return true;
    }
    if (!ouvert && !g_demarrage.load()) return false;
    std::lock_guard<std::mutex> lk(g_ev_mx);
    Ev e{Ev::TOUCHE};
    e.tv = tv, e.sc = scancode, e.repetee = repetee;
    g_evs.push_back(e);
    return true;
}
void molette(int crans) {
    if (!g_ouvert.load() || !crans) return;
    std::lock_guard<std::mutex> lk(g_ev_mx);
    Ev e{Ev::MOLETTE};
    e.n = crans;
    g_evs.push_back(e);
}
void relache() { g_tenu = false; }
void clic(int bouton) {
    if (!g_ouvert.load() && !g_demarrage.load()) return;
    if (bouton == 0) g_tenu = true;
    std::lock_guard<std::mutex> lk(g_ev_mx);
    Ev e{Ev::CLIC};
    e.n = bouton;
    g_evs.push_back(e);
}

void manette(uint32_t entrees, int32_t lx, int32_t ly) {
    g_pad.store(entrees, std::memory_order_relaxed);
    g_pad_lx.store(lx, std::memory_order_relaxed);
    g_pad_ly.store(ly, std::memory_order_relaxed);
}
void manette_brut(const Brut& b) {
    std::lock_guard<std::mutex> lk(g_brut_mx);
    g_brut = b;
}
uint32_t raccourcis(uint32_t entrees, bool lue) {
    std::lock_guard<std::mutex> lk(g_rac_mx);
    uint64_t actifs = g_rac_actifs.load(std::memory_order_relaxed);
    if (actifs)   // un bouton à qui le joueur a donné une action pressée du jeu ne se tient plus
        for (int e = 1; e < Settings::P_NB; e++)
            if (raccourci::tenable(e) && !tenable_ici(e))
                actifs &= ~(raccourci::bit_du_code(raccourci::code(e, 0)) | raccourci::bit_du_code(raccourci::code(e, 1)));
    const bool libre = lue && !ouvert() && !g_relache.load(std::memory_order_relaxed);
    const auto t = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch());
    const uint32_t vues = g_rac_suivi.lire(entrees, actifs, (uint64_t)t.count(), libre, g_rac_pas);
    g_rac_tenus.store(g_rac_suivi.maintenus((uint64_t)t.count()), std::memory_order_relaxed);
    return vues;
}
bool masquer(bool neutre) {
    if (g_ouvert.load(std::memory_order_relaxed) || g_demarrage.load(std::memory_order_relaxed)) return true;
    if (g_relache.load(std::memory_order_relaxed)) {
        if (!neutre) return true;
        g_relache = false;
    }
    return false;
}
bool ouvert() { return g_ouvert.load(std::memory_order_relaxed) || g_demarrage.load(std::memory_order_relaxed); }
void demarrage_ouvrir() {
    g_dem_sel = 0, g_dem_reponse = 0;
    g_dem_avant = g_pad.load();
    g_demarrage = true;
}
int demarrage_reponse() { return g_dem_reponse.load(); }

// ---- écran de démarrage ----
constexpr int kDemLignes = 4;   // Jouer, Réglages, Montrer cet écran, Quitter
// et sous le panneau, quand il y en a une, l'annonce d'une version plus récente (choix numéro kDemLignes) : à part pour
// que les lignes ne bougent pas quand la réponse arrive
void demarrage_valider() {
    if (g_dem_sel == 0) g_dem_reponse = 1;
    else if (g_dem_sel == 1) ouvrir();
    else if (g_dem_sel == 2) {
        g_c.demarrage = !g_c.demarrage;
        ap_demarrage(g_c.demarrage);
        g_cles.insert("start_screen");
        enregistrer();
    } else if (g_dem_sel == 3) g_dem_reponse = 2;
    else maj_mac::ouvrir_page();
}
void demarrage_entrees(const std::vector<Ev>& evs) {
    const int choix = kDemLignes + (nouvelle() ? 1 : 0);
    if (g_dem_sel >= choix) g_dem_sel = 0;
    auto aller = [choix](int d) { g_dem_sel = (g_dem_sel + d + choix) % choix; };
    for (const Ev& e : evs) {
        if (e.type == Ev::TOUCHE) {
            g_pad_dernier = false;
            if (e.tv == TV_HAUT) aller(-1);
            else if (e.tv == TV_BAS || e.tv == TV_TAB) aller(1);
            else if ((e.tv == TV_ENTREE || e.tv == TV_ESPACE) && !e.repetee) demarrage_valider();
            else if ((e.tv == TV_GAUCHE || e.tv == TV_DROITE) && g_dem_sel == 2 && !e.repetee) demarrage_valider();
        } else if (e.type == Ev::CLIC && e.n == 0) {
            float x, y;
            if (!hote::souris(&x, &y)) continue;
            for (const Zone& z : g_zones)
                if (x >= z.a.x && x < z.b.x && y >= z.a.y && y < z.b.y) {
                    g_dem_sel = z.i;
                    demarrage_valider();
                    break;
                }
        }
        if (g_ouvert || g_dem_reponse) return;
    }
    const uint32_t brut = g_pad.load(), nouveaux = brut & ~g_dem_avant;
    g_dem_avant = brut;
    static int dir_avant = 0;
    const int32_t ly = g_pad_ly.load();
    const int dir = brut & bit(Settings::P_HAUT) || ly > 16384 ? -1 : brut & bit(Settings::P_BAS) || ly < -16384 ? 1 : 0;
    if (dir && dir != dir_avant) aller(dir), g_pad_dernier = true;
    dir_avant = dir;
    if (nouveaux & bit(Settings::P_START)) g_pad_dernier = true, g_dem_reponse = 1;
    else if (nouveaux & bit(entree_valider())) g_pad_dernier = true, demarrage_valider();
}
void dessiner_demarrage(ui::Ctx& c) {
    using namespace ui;
    const float s = c.s, bord = 26 * s, h_entete = 72 * s, h_ligne = 52 * s, h_aide = 108 * s;
    const float pw = std::min(c.w - 24 * s, 560 * s), ph = h_entete + kDemLignes * h_ligne + h_aide;
    // une version plus récente : son annonce, sous le panneau, qui remonte juste assez pour qu'elle tienne
    maj_mac::Nouvelle n;
    const bool annonce = nouvelle(&n);
    const float pas = 21 * s, ha = annonce ? 62 * s + ((int)n.points.size() + (n.reste ? 1 : 0)) * pas : 0;
    float haut = std::floor((c.h - ph) * 0.5f);
    if (annonce) haut = std::min(haut, std::max(12 * s, std::floor(c.h - 24 * s - ph - 12 * s - ha)));
    const ImVec2 a(std::floor((c.w - pw) * 0.5f), haut), b(a.x + pw, a.y + ph);
    const float trait = std::max(1.0f, s);
    // la souris choisit la ligne quand elle bouge
    float mx, my;
    if (hote::souris(&mx, &my) && (std::fabs(mx - g_souris_x) > 1 || std::fabs(my - g_souris_y) > 1)) {
        const bool premier = g_souris_x < 0;
        g_souris_x = mx, g_souris_y = my;
        for (const Zone& z : g_zones)
            if (!premier && mx >= z.a.x && mx < z.b.x && my >= z.a.y && my < z.b.y) g_dem_sel = z.i;
    }
    g_zones.clear();
    c.d->AddRectFilled(a, b, kFond, 5 * s);
    c.d->AddRect(a, b, kTrait, 5 * s, 0, trait);
    texte_milieu(c, c.f.titre, 32 * s, a.x + bord, a.y + h_entete * 0.5f, kVert, T("dem_titre"));
    float y = a.y + h_entete;
    c.d->AddLine(ImVec2(a.x, y), ImVec2(b.x, y), kTrait, trait);
    static const char* const noms[kDemLignes + 1] = {"dem_jouer", "dem_reglages", "dem_montrer", "dem_quitter", "dem_nouvelle"};
    for (int i = 0; i < kDemLignes; i++, y += h_ligne) {
        const bool ici = i == g_dem_sel;
        if (ici) {
            c.d->AddRectFilled(ImVec2(a.x + trait, y), ImVec2(b.x - trait, y + h_ligne), kFondLigne);
            c.d->AddRectFilled(ImVec2(a.x + trait, y), ImVec2(a.x + trait + 3 * s, y + h_ligne), kVert);
        }
        texte_milieu(c, c.f.titre, (i ? 20 : 26) * s, a.x + bord, y + h_ligne * 0.5f, ici ? kBlanc : kTexte, T(noms[i]));
        if (i == 2)
            texte_milieu_droite(c, c.f.gras, 18 * s, b.x - bord, y + h_ligne * 0.5f, ici ? kVert : kVertPale,
                                tx_oui_non(g_c.demarrage).c_str());
        g_zones.push_back({ImVec2(a.x, y), ImVec2(b.x, y + h_ligne), Z_LIGNE, i});
    }
    c.d->AddLine(ImVec2(a.x, y), ImVec2(b.x, y), kTrait, trait);
    paragraphe(c, c.f.texte, 15 * s, ImVec2(a.x + bord, y + 14 * s), kGris, T((std::string(noms[g_dem_sel]) + "_aide").c_str()),
               pw - 2 * bord);
    // les boutons : choisir, valider, et à la manette Start qui lance le jeu tout de suite
    static std::string start;
    start = controls::ecrit_sur_manette(style_dessine(), Settings::P_START);
    std::vector<Invite> v = {{kHautBas, T("i_choisir")}, {kValider, T("i_valider"), T("t_entree")}};
    if (c.pad && !start.empty()) v.insert(v.begin(), {kTouche_, T("dem_jouer"), start.c_str()});
    const float ipx = 15 * s, iw = invites(c, ImVec2(0, 0), v.data(), (int)v.size(), ipx, false);
    invites(c, ImVec2(b.x - bord - iw, b.y - ipx - 24 * s), v.data(), (int)v.size(), ipx, true);

    if (!annonce) return;
    const float px = 15 * s;
    const ImVec2 na(a.x, b.y + 12 * s), nb(b.x, b.y + 12 * s + ha);
    const bool ici = g_dem_sel == kDemLignes;
    c.d->AddRectFilled(na, nb, kFond, 5 * s);
    if (ici) {
        c.d->AddRectFilled(ImVec2(na.x + trait, na.y + trait), ImVec2(nb.x - trait, nb.y - trait), kFondLigne, 5 * s);
        c.d->AddRectFilled(ImVec2(na.x + trait, na.y + trait), ImVec2(na.x + trait + 3 * s, nb.y - trait), kVert);
    }
    c.d->AddRect(na, nb, ici ? kVert : kTrait, 5 * s, 0, trait);
    texte_milieu(c, c.f.titre, 20 * s, na.x + bord, na.y + 26 * s, ici ? kBlanc : kVert, (std::string(T("dem_nouvelle")) + "  " + n.version).c_str());
    float ty = na.y + 48 * s;
    const float large = pw - 2 * bord;
    auto longueur = [&](const std::string& t) { return c.f.texte->CalcTextSizeA(px, FLT_MAX, 0, t.c_str()).x; };
    for (std::string t : n.points) {   // un point par ligne, coupé à la largeur du panneau
        t = "- " + t;
        if (longueur(t) > large) {
            while (t.size() > 2 && longueur(t + "...") > large) {
                while (t.size() > 2 && (t.back() & 0xC0) == 0x80) t.pop_back();
                t.pop_back();
            }
            t += "...";
        }
        texte(c, c.f.texte, px, ImVec2(na.x + bord, ty), kTexte, t.c_str());
        ty += pas;
    }
    if (n.reste) texte(c, c.f.texte, px, ImVec2(na.x + bord, ty), kGris, ("+ " + std::to_string(n.reste) + " " + T("maj_autres")).c_str());
    g_zones.push_back({na, nb, Z_LIGNE, kDemLignes});
}

bool a_dessiner() {
    if (!g_pret) init();
    {   // Alt+Entrée et F11 pendant que le menu est ouvert : la ligne Affichage suit (elle n'était relue qu'à l'ouverture)
        static bool vu = false;
        const bool pe = hote::plein_ecran();
        if (pe != vu) {
            vu = pe;
            if (g_ouvert) g_c.plein_ecran = pe;
        }
    }
    std::vector<Ev> evs;
    {
        std::lock_guard<std::mutex> lk(g_ev_mx);
        evs.swap(g_evs);
    }
    // (pendant l'attente d'un bouton, le bouton central et Back + Start sont des réponses, pas la fermeture)
    bool bascule = bascule_manette() && !(g_ouvert && g_attente);
    if (bascule) g_pad_dernier = true;
    if (g_demarrage && !g_ouvert) {   // écran de démarrage : F1 ouvre les réglages comme « Réglages »
        for (const Ev& e : evs)
            if (e.type == Ev::BASCULE) bascule = true;
        if (bascule) ouvrir();
        else demarrage_entrees(evs);
        return true;
    }
    if (g_demarrage) g_dem_avant = g_pad.load();
    for (const Ev& e : evs) {
        if (e.type == Ev::BASCULE) {
            bascule = true;
            g_pad_dernier = false;
        } else if (!g_ouvert) {
            continue;
        } else if (e.type == Ev::TOUCHE) {
            touche_menu(e);
        } else if (e.type == Ev::CLIC) {
            clic_menu(e.n);
        } else if (e.type == Ev::MOLETTE && !g_attente && !g_essai && g_capture < 0) {   // la molette fait défiler les lignes
            apercu_fin();
            const int n = nb_lignes(g_vue);
            if (g_vue == V_CONTROLES && !g_dans) g_section = std::clamp(g_section - e.n, 0, SEC_NB - 1);
            else if (n) g_sel[g_vue] = std::clamp(g_sel[g_vue] - e.n, 0, n - 1);
            g_confirme = false;
        }
    }
    if (g_attente == 2 && std::chrono::duration<double>(std::chrono::steady_clock::now() - g_attente_t).count() > kAttente)
        g_attente = 0;   // personne n'a répondu : la touche reste
    if (bascule) {
        if (g_ouvert) fermer();
        else ouvrir();
    } else if (g_ouvert) {
        manette_menu();
    }
    if (g_tire >= 0) {   // curseur tiré : lâché avec le bouton, ou quand la page change
        float x, y;
        if (!g_ouvert || g_vue != g_tire_vue || !g_tenu) g_tire = -1;
        else if (hote::souris(&x, &y)) curseur_vers(g_tire, x);
    }
#ifdef __APPLE__   // aperçu : le moteur refait ses images à chaque taille, donc seulement quand la valeur ne bouge plus
    if (g_apercu && g_echelle_a_faire && !g_tenu &&
        std::chrono::duration<double>(std::chrono::steady_clock::now() - g_apercu_t).count() > kApercuPose)
        appliquer_curseurs();
#endif
    {   // raccourcis : les pas demandés pendant la partie
        std::vector<raccourci::Pas> pas;
        {
            std::lock_guard<std::mutex> lk(g_rac_mx);
            pas.swap(g_rac_pas);
        }
        if (!g_ouvert && !g_demarrage)
            for (const raccourci::Pas& p : pas) appliquer_pas(p);
    }
    if (g_rac_montre >= 0) {   // la ligne reste un moment, puis le réglage est écrit
        const double age = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_rac_t).count();
#ifdef __APPLE__
        if (age > kApercuPose) appliquer_curseurs();
#endif
        if (age > kRacDuree) {
            g_rac_montre = -1;
            enregistrer();
        }
    }
    const bool liste = !g_ouvert && !g_demarrage && g_rac_tenus.load(std::memory_order_relaxed);
    if (liste && g_rac_montre < 0) g_c.plein_ecran = hote::plein_ecran(), g_c.volume = audio_out::volume();
    return g_ouvert || g_rac_montre >= 0 || liste || settings().show_fps || rappel_visible();
}

void dessiner(float w, float h) {
    g_h = h;
    ui::Ctx c{ImGui::GetBackgroundDrawList(), ui::polices(), ui::unite(h, settings().menu_size), w, h, g_pad_dernier};
    // points des boutons de façade dans les invites : 0 haut, 1 droite, 2 gauche, 3 bas
    auto point = [](int e) { return e == Settings::P_NORD ? 0 : e == Settings::P_EST ? 1 : e == Settings::P_OUEST ? 2 : 3; };
    c.point_valider = point(entree_valider());
    c.point_retour = point(entree_retour());
    ui::theme(settings().menu_colors);
    if (settings().show_fps) dessiner_compteur(c);
    if (g_ouvert) dessiner_menu(c);
    else if (g_demarrage) dessiner_demarrage(c);
    else if (g_rac_montre >= 0) {
        c.pad = true;
        dessiner_menu(c);   // la ligne réglée seule
    } else if (const uint32_t tenus = g_rac_tenus.load(std::memory_order_relaxed)) {
        c.pad = true;
        dessiner_tenus(c, tenus);
    } else if (rappel_visible()) dessiner_rappel(c);
    if (g_ouvert && g_reglage_position) {   // mire de la position de la déchirure : une couleur par image
        static unsigned n = 0;
        const ImU32 col = ++n & 1 ? ui::rvb(0x3DFF86) : ui::rvb(0x0A5A2C);
        const float l = std::floor(26 * c.s);
        c.d->AddRectFilled(ImVec2(0, 0), ImVec2(l, h), col);
        c.d->AddRectFilled(ImVec2(w - l, 0), ImVec2(w, h), col);
    }
}

}  // namespace menu
}  // namespace hos
