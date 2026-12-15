// Réglages de l'exécutable, prévus pour être écrits par le futur launcher.
//
// Sources, par priorité croissante :
//   1. valeurs par défaut ;
//   2. recomp.ini à côté de l'exécutable (ou --config <fichier>) ; créé avec les valeurs par défaut
//      s'il n'existe pas ;
//   3. variables d'environnement RECOMP_REFRESH, RECOMP_RESOLUTION, RECOMP_NATIVE_RES, RECOMP_WINDOW,
//      RECOMP_LANGUAGE (développement) ;
//   4. options --refresh <Hz>, --resolution <auto|720|1080|1440|2160>, --native-res <0|1>, --window, --language.
// Les réglages sont lus une fois au lancement : un changement s'applique au lancement suivant. Sauf ceux que le menu en
// jeu (menu.cpp, F1) change pendant la partie : fenêtre, vibrations, touches du clavier, boutons de la manette, netteté
// du FSR, compteur d'images, taille du menu (settings_vivants) ; il écrit aussi les autres dans recomp.ini, pour le
// lancement suivant (settings_enregistrer).
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace hos {

// Plus petite échelle du rendu 3D (render_scale), en %. macOS : 50 (les chemins DLSS et NDSR de la console sont coupés
// par les variables du moteur, svc_fs.cpp ; 50 % = 2 fois, la limite de MetalFX). Ailleurs : 67.
#ifdef __APPLE__
constexpr int kEchelleMin = 50;
#else
constexpr int kEchelleMin = 67;
#endif

struct Settings {
    static constexpr int HZ_UNLIMITED = 1000;   // refresh_rate = unlimited (macOS)
    int refresh_rate = 60;           // Hz de l'écran virtuel : 60, 90 ou 120 (30 à 240 acceptés)
    int resolution = 0;              // 0 = auto (d'après l'écran de l'hôte), sinon 720 / 1080 / 1440 / 2160
    bool native_resolution = true;   // rendu interne à la résolution de sortie (sinon 50 % + agrandissement)
    // Format d'image (aspect_ratio) : 16:9 comme la console (défaut), 0:0 = auto (celui de l'écran principal), ou
    // imposé (21:9, 32:9, 43:18…). Plus large que 16:9 : le jeu reçoit un écran de cette largeur à la hauteur de
    // `resolution` et rend une vue plus large (hle_gfx.cpp, display_size ; 2026-11-29, Meteo vérifié en 3440×1440 :
    // scène sur toute la largeur, HUD dans la zone 16:9 du centre). Plus étroit que 16:9 : ignoré (16:9).
    int aspect_w = 16, aspect_h = 9;
    // Bandes noires des cinématiques (cutscene_bars) : true comme la console ; false = image entière (vk_render.cpp,
    // bande_cinematique : les deux rectangles d'interface pleine largeur collés au bord haut et bas, et leur masque de
    // profondeur, ne sont pas dessinés ; la scène est rendue sur toute la hauteur, elle apparaît dessous).
    bool cutscene_bars = true;
    // HUD de vol aux bords de l'écran (hud_edges, écran plus large que 16:9) : les pièces des coins de la zone 16:9
    // sont décalées jusqu'aux bords (vk_render.cpp, decalage_hud) et le compteur d'images passe en bas à gauche.
    bool hud_edges = false;
    // Shaders compilés en arrière-plan (async_shaders, sans bibliothèques de pipelines) : le jeu ne se fige plus au premier
    // dessin d'un matériau nouveau ; l'objet apparaît quand son pipeline est prêt (vk_render.cpp, pipeline_differer).
    // Actif d'office sous macOS, où chaque pipeline nouveau fige sinon l'image (MoltenVK sans bibliothèques).
#ifdef __APPLE__
    bool async_shaders = true;
#else
    bool async_shaders = false;
#endif
    // Volume du jeu (0 à 100) gardé dans recomp.ini quand aucun launcher ne le tient (macOS, ou jeu lancé directement) ;
    // RECOMP_VOLUME (donné par le launcher) passe devant. Le menu en jeu (F1) l'y écrit.
    int volume = 100;
    // Échelle du rendu 3D en % de la résolution de sortie (67 à 100) : le moteur rend plus petit, fait son
    // anticrénelage temporel à cette taille, puis agrandit l'image (upsample.frag, bilinéaire). native_resolution =
    // false (ancien « Comme la console », scène 3D noire jusqu'au 2026-11-12 : à 50 %, réseaux DLSS et NDSR de la
    // console, intraduisibles, désormais coupés dans recomp_cvars) vaut 67 si render_scale n'est pas donné.
    int render_scale = 100;
    // DLSS de NVIDIA à la place de l'anticrénelage temporel du jeu (dlss.cpp) : 0 non, 1 DLAA (rendu natif), 2 qualité
    // (67 %), 3 équilibré (58 %), 4 performances (50 %), 5 ultra performances (33 %). En super résolution (2 à 5),
    // l'échelle du rendu 3D suit le mode au lieu de render_scale. Cartes NVIDIA RTX seulement, avec nvngx_dlss.dll à
    // côté de l'exécutable ; sinon le jeu garde son anticrénelage (à render_scale).
    int dlss = 0;
    int dlss_modele = 1;   // 1 : DLSS 4 (modèle K), 2 : DLSS 4.5 (modèle M)
    // FSR d'AMD à la place de l'anticrénelage temporel du jeu (fsr.cpp), sur toute carte : 0 non, 1 natif, 2 qualité
    // (67 %), 3 équilibré (59 %), 4 performances (50 %), 5 ultra performances (33 %). Le DLSS passe devant s'il est
    // demandé aussi et que la carte est une NVIDIA RTX. fsr_version : 0 auto (la plus récente que la carte accepte :
    // FSR 4 sur les cartes AMD qui le proposent, sinon FSR 3.1), 3 ou 4 imposé.
    int fsr = 0;
    int fsr_version = 0;
    int fsr_sharpness = 0;   // netteté ajoutée par le FSR (passe RCAS), en % : 0 aucune (par défaut) à 100
    // MetalFX de macOS à la place de l'anticrénelage temporel du jeu (metalfx.cpp) : 0 non, 1 natif, 2 qualité (67 %),
    // 3 équilibré (59 %), 4 performances (50 %). De 2 à 4, l'échelle du rendu 3D suit le mode au lieu de render_scale.
    int metalfx = 0;
    // macOS (clé upscaler) : qui fait le travail demandé par metalfx : 0 MetalFX, 1 le FSR 3.1 d'AMD (fsr.cpp, il faut
    // fsr/libffx_fsr3_mac.dylib à côté du jeu ; sinon MetalFX). fsr_sharpness vaut alors pour lui.
    int upscaler = 0;
    // Netteté des textures quand la 3D est rendue plus petite que l'écran (clé texture_detail) : 0 celle du jeu (la
    // moitié du biais de mipmap usuel), 1 nette (le biais entier), 2 la plus nette (un niveau de plus). Vaut tout de suite.
    int texture_detail = 0;
    // Carte graphique (clé gpu, écrite par la page Graphismes du launcher ; RECOMP_GPU pour les essais) : « auto », ou
    // un texte contenu dans le nom de la carte voulue (le launcher écrit le nom complet). Choix dans vk_render.cpp
    // (choisir_carte) : la première carte dont le nom le contient ; sinon la carte dédiée qui a le plus de mémoire vidéo.
    // Le DLSS ne sert que sur une carte NVIDIA RTX (dlss.cpp, carte_dlss).
    std::string gpu = "auto";
    bool borderless = true;         // plein écran sans bordure (image pixel pour pixel) ; sinon fenêtré (Alt+Entrée bascule)
    std::string language = "auto";  // langue du jeu (code Switch : fr, en-US, ja…), auto = celle de Windows
    int vibration = 100;             // intensité des vibrations de la manette, en % (0 : aucune)
    // Touches du clavier, une par action de la manette (recomp.ini, clés key_a, key_ls_up… écrites par la page
    // Contrôles du launcher) : scancodes, c'est-à-dire la position physique de la touche (0xE0xx : touche étendue, les
    // flèches par exemple) ; 0 = aucune touche. Valeurs par défaut : celles du jeu depuis la 1.0.0, par position
    // (W A S D sur un clavier QWERTY, Z Q S D sur un AZERTY). Même ordre que TOUCHES_CLES (launcher/lanceur.cpp).
    // Puis SL et SR de chaque Joy-Con (K_LSL … K_RSR, aucune touche par défaut). Une touche peut demander des
    // modificateurs (MODIF_CTRL, MODIF_SHIFT, MODIF_ALT, bits 16 à 18 ; « shift+0x11 » dans recomp.ini) : Maj+W et W peuvent
    // faire deux actions, la combinaison la plus précise l'emporte (input.cpp, touches_actives).
    enum { K_A, K_B, K_X, K_Y, K_L, K_R, K_ZL, K_ZR, K_PLUS, K_MINUS, K_LSTICK, K_RSTICK, K_UP, K_DOWN, K_LEFT, K_RIGHT,
           K_LS_UP, K_LS_DOWN, K_LS_LEFT, K_LS_RIGHT, K_RS_UP, K_RS_DOWN, K_RS_LEFT, K_RS_RIGHT, K_LSL, K_LSR, K_RSL,
           K_RSR, K_NB };
    static constexpr unsigned MODIF_CTRL = 1u << 16, MODIF_SHIFT = 1u << 17, MODIF_ALT = 1u << 18,
                              MODIF_MASK = MODIF_CTRL | MODIF_SHIFT | MODIF_ALT;
    unsigned keys[K_NB] = {0x2E, 0x2D, 0x2F, 0x2C, 0x10, 0x12, 0x13, 0x14, 0x32, 0x31, 0x21, 0x23,
                           0xE048, 0xE050, 0xE04B, 0xE04D, 0x11, 0x1F, 0x1E, 0x20, 0x17, 0x25, 0x24, 0x26, 0, 0, 0, 0};
    // Boutons de la manette (recomp.ini, clés pad_a… écrites par la page Contrôles du launcher, onglet Manette) : pour
    // chaque bouton de la Switch, dans l'ordre K_A … K_RIGHT, l'entrée de la manette qui le fait (input.cpp), repérée
    // par sa position comme SDL le fait : P_SUD est le bouton du bas (A d'une manette Xbox, ✕ d'une PlayStation, B
    // d'une Nintendo). Valeurs de recomp.ini : PAD_ENTREES (settings.cpp), même ordre que ENTREES_PAD du launcher.
    // Par défaut, la disposition par position de toujours : le bouton de droite fait A, celui du bas B…
    enum { P_AUCUNE, P_SUD, P_EST, P_OUEST, P_NORD, P_BACK, P_GUIDE, P_START, P_STICK_G, P_STICK_D, P_EPAULE_G,
           P_EPAULE_D, P_HAUT, P_BAS, P_GAUCHE, P_DROITE, P_MISC1, P_PALETTE_D1, P_PALETTE_G1, P_PALETTE_D2,
           P_PALETTE_G2, P_PAVE, P_GACHETTE_G, P_GACHETTE_D, P_NB };
    static constexpr int PAD_NB = 16;   // boutons K_A … K_RIGHT (les sticks restent les sticks)
    uint8_t pad[PAD_NB] = {P_EST, P_SUD, P_NORD, P_OUEST, P_EPAULE_G, P_EPAULE_D, P_GACHETTE_G, P_GACHETTE_D,
                           P_START, P_BACK, P_STICK_G, P_STICK_D, P_HAUT, P_BAS, P_GAUCHE, P_DROITE};
    // Raccourcis à la manette (recomp.ini, clés shortcut_… écrites par le menu en jeu) : un par réglage de
    // kRaccourcis. 0 : aucun ; sinon entrée tenue (P_*) et paire de la croix, codées par menu_raccourcis.h
    // (entrée * 2 + axe + 1, axe 0 haut et bas, 1 gauche et droite).
    static constexpr int RA_NB = 15;
    uint8_t shortcut[RA_NB] = {};
    // Économie de mémoire (depuis la 1.0.3) : mémoire du jeu engagée à la demande (memory.cpp) et pools du jeu importés
    // par fenêtres (vk_render.cpp). false : comportement des versions 1.0.0 à 1.0.2 (tout engagé à la réservation,
    // pools importés en entier, tous au premier calcul à mémoire globale) : recours si un joueur a un problème.
    bool memory_saver = true;
    // Depuis la 1.0.3 aussi, et sans effet si memory_saver est faux (settings_init les met alors à faux) :
    // données des textures rendues à Windows après leur envoi au GPU, gardées dans un fichier temporaire (memory.cpp,
    // mem_release) ;
    bool texture_release = true;
    // bibliothèques de shaders créées au premier dessin quand pipelines.cache est complet, au lieu de toutes au
    // démarrage (vk_render.cpp, ensure_init).
    bool shaders_on_demand = true;
    // pages de la mémoire du jeu qui ne contiennent que des zéros, rendues à Windows pendant la partie (memory.cpp,
    // vides_balayer) ; le jeu les retrouve à zéro s'il y revient.
    bool zero_page_release = true;
    // pages pleines de la mémoire du jeu que le jeu n'a pas touchées depuis 4 minutes, rangées dans le fichier
    // temporaire des textures (memory.cpp, vides_balayer) ; le jeu les retrouve telles quelles s'il y revient. Faux
    // aussi sans texture_release ou zero_page_release (settings_init).
    bool cold_page_release = true;
    // Transit des textures et mémoire vidéo (section [performance] de recomp.ini, 2026-11-20 ; avant : variables
    // d'environnement seulement, qui passent toujours devant) :
    int staging_arena_mb = -1;          // arène de transit préchauffée (vk_render.cpp) : -1 auto (512 Mo), 0 aucune, n Mo
    int staging_pool_mb = 512;          // réserve des tampons de transit au-delà de 5 Go validables libres
    bool vertex_buffers_vram = false;   // sommets et index lus en mémoire vidéo (essai ; ignoré sous Linux)
    int vertex_buffers_vram_mb = 2048;  // plafond de mémoire vidéo de vertex_buffers_vram
    int deswizzle_threads = 0;          // fils du désentrelacement des textures : 0 auto (moitié des processeurs, 8 au plus)
    // Optimisations du 2026-11-12 (jeux de descripteurs repris d'un dessin à l'autre, état dynamique gardé, étages de
    // textures sautés, caches d'enregistrement et d'appels indirects, attente active entre fils du jeu) : false les
    // coupe toutes d'un coup (comme la 1.0.3), à essayer si un défaut d'image ou un plantage apparaît.
    bool fast_rendering = true;
    // Cadence régulière (2026-11-19, issue n° 41) : chaque image est montrée à l'instant de son vblank virtuel, comme
    // dans la file d'affichage de la console, au lieu de l'être dès qu'elle est prête (nvn_gpu.cpp, Item::Present).
    bool frame_pacing = true;
    // macOS, expérimental (scanline.h) : vsync = scanline cale l'inversion d'image sur un point du balayage de l'écran,
    // réglé par scanline_position (0 à 99 % d'un balayage) ; la cadence devient une fraction entière de celle de l'écran.
    bool scanline_sync = false;
    // macOS : écran « Jouer / Réglages » avant de lancer le jeu (host_main.cpp)
    bool start_screen = true;
    // macOS : demander à GitHub au lancement si une version plus récente du portage est sortie (maj_mac.mm)
    bool update_check = true;
    // macOS : vibration HD refaite pour la manette (rumble_hd.cpp ; demande librenhdrum.dylib à côté du jeu)
    int hd_rumble = 2;   // 0 off, 1 auto (manettes à moteurs HD seulement), 2 all (rumble_hd::Mode)
    int scanline_position = 0;
    // Brouillard volumétrique du moteur (volumetric_fog, 2026-11-15) : false coupe render.volumetric_fog_enabled et sa
    // variante portable (recomp_cvars, svc_fs.cpp). Son calcul (volumetric_fog_light.comp) prend 25 ms par image sur
    // le Steam Deck, 82 % du GPU dans la cinématique du prologue ; coupé, celle-ci passe de 13-22 à 55-60 img/s.
#ifdef __APPLE__
    // macOS : actif depuis que son calcul lit la mémoire du jeu par tampons (glsl.py, GLOB_TAMPONS, 2026-11-29) ;
    // coupé, le jeu prend un brouillard de secours qui blanchit Meteo. Meteo à 110–120 img/s sur RX 6950 XT avec le
    // MoltenVK du jeu (launcher/mac/moltenvk)
    bool volumetric_fog = true;
#else
    bool volumetric_fog = true;
#endif
    // HDR (hle_gfx.cpp, vk_render.cpp), adapté de la PR n° 52 (sKuhLight) : la sortie HDR10 du jeu quand l'écran la
    // propose ; luminosité maximale de l'écran et blanc papier, en nits, donnés au jeu.
    // « auto » (défaut) : sous macOS, quand l'écran est en HDR au lancement ; ailleurs, comme « false ».
    enum { HDR_AUTO, HDR_OUI, HDR_NON };
    int hdr = HDR_AUTO;
    int hdr_peak = 0;             // 400 à 10000 ; 0 = « auto » : ce qu'annonce l'écran (macOS), sinon 400
    int hdr_paper_white = 203;    // 80 à 500
    int hdr_tone_mapping = 0;     // courbe HDR : 0 = le jeu, 1 PsychoV35, 2 Hable, 3 Reinhard (tonemap.comp)
    int hdr_contrast = 100;       // contraste HDR en %, 50 à 150
    // Mode souris du jeu (hle_kbm.cpp) : la manette émulée devient une paire de Joy-Con 2 (svc_hid.cpp) et la souris
    // du PC devient le capteur souris du Joy-Con 2 droit, que le jeu suit dans son mode souris. Le clavier pilote
    // toujours la manette (keys) ; les boutons de la souris appuient sur des boutons de la manette (mouse_buttons).
    bool mouse_keyboard = false;
    int mouse_speed = 100;   // déplacements de la souris envoyés au jeu, en % (10 à 1000)
    // action de la manette (indice K_A … K_RSR : bouton, direction d'un stick, SL ou SR ; -1 : aucune) de chaque entrée
    // de la souris : boutons gauche, droit, milieu, arrière (X1), avant (X2), molette vers le haut et vers le bas (un
    // appui bref par cran). Par défaut R et ZR, les deux boutons sous les doigts du Joy-Con 2 tenu en souris.
    enum { M_GAUCHE, M_DROIT, M_MILIEU, M_ARRIERE, M_AVANT, M_MOLETTE_HAUT, M_MOLETTE_BAS, M_NB };
    int8_t mouse_buttons[M_NB] = {K_R, K_ZR, K_RSTICK, -1, -1, -1, -1};
    // Souris qui pilote (mouse_steer, macOS) : la manette reste une manette Pro, et les mouvements de la souris poussent
    // un stick gauche virtuel (hle_kbm.cpp, kbm_stick). Sans effet avec mouse_keyboard (visée à la souris du jeu).
    // mouse_steer_center : retour du stick au centre, 0 aucun, 1 doux, 2 vif. steer_left… : action de chaque entrée de
    // la souris dans ce mode (comme mouse_buttons) ; par défaut A (tir), Y (bombe), − (vue), B (frein), X (accélération),
    // croix haut (looping) et bas (demi-tour). Maj gauche et Espace, si aucune action ne les a : accélération et frein.
#ifdef __APPLE__
    bool mouse_steer = true;
#else
    bool mouse_steer = false;   // écrit pour macOS seulement
#endif
    int mouse_steer_center = 2;
    // mouse_steer_invert_y : souris vers le haut, stick vers le bas (menus compris : la souris y est aussi le stick)
    bool mouse_steer_invert_y = true;
    int8_t steer_buttons[M_NB] = {K_A, K_Y, K_MINUS, K_B, K_X, K_UP, K_DOWN};
    // touche qui rend le curseur de Windows (scancode et modificateurs, comme keys ; 0 : aucune) ; un clic dans l'image
    // le reprend. F9 par défaut.
    unsigned mouse_release = 0x43;
    // Menu en jeu (menu.cpp) : compteur d'images par seconde dans le coin de l'image, et taille du menu (1 petit,
    // 2 moyen, 3 grand : sur un téléviseur, de loin).
    bool show_fps = false;
    int menu_size = 2;
    int menu_colors = 1;   // couleurs du menu : 0 cockpit (orange), 1 menthe (vert d'eau, par défaut)
    // Manette dessinée à l'écran des contrôles du menu : 0 auto (celle détectée), 1 PlayStation, 2 Xbox, 3 Nintendo
    // (controller_style). Ne change que le dessin : ce que font les boutons reste donné par pad_….
    int controller_style = 0;
    // Icônes des boutons dans les invites du jeu (prompt_icons) : true = celles de la manette du joueur (PlayStation ou
    // Xbox, d'après controller_style ou la manette détectée) et de ses pad_… (prompt_icons.cpp) ; false = celles du jeu.
#ifdef __APPLE__
    bool prompt_icons = true;
#else
    bool prompt_icons = false;
#endif
    // Sticks (left_stick_… et right_stick_…, indice 0 gauche, 1 droit) : réponse (stick_response.h : 0 d'origine, 1 précise,
    // 2 linéaire, 3 vive, 4 sur mesure), zone morte et limite extérieure en % de la course (sans effet avec la réponse d'origine).
    int stick_response[2] = {0, 0};
    int stick_deadzone[2] = {10, 10};   // 0 à 40
    int stick_outer[2] = {95, 95};      // 60 à 100
    // courbe sur mesure (left_stick_curve, right_stick_curve) : sortie en % à 25, 50 et 75 % de la course, croissante
    int stick_curve[2][3] = {{25, 50, 75}, {25, 50, 75}};
    // Point d'appui des gâchettes en % de la course (left_trigger_point, right_trigger_point), 5 à 95 : au-delà, ZL ou ZR
    int trigger_point[2] = {24, 24};
    std::string file;                // fichier de réglages utilisé
};

// Écriture de recomp.ini, la même dans le jeu (settings.cpp, settings_ecrire.cpp) et dans le launcher (lanceur.cpp, qui
// a ses propres copies : TOUCHES_CLES, PAD_CLES, ENTREES_PAD, DLSS_MODES, FSR_MODES).
// noms des actions dans les clés key_… et pad_… (ordre de Settings::keys ; les 16 premières sont les boutons, puis les
// directions des sticks, puis SL et SR de chaque Joy-Con)
inline const char* const kNomsActions[Settings::K_NB] = {
    "a", "b", "x", "y", "l", "r", "zl", "zr", "plus", "minus", "lstick", "rstick", "up", "down", "left", "right",
    "ls_up", "ls_down", "ls_left", "ls_right", "rs_up", "rs_down", "rs_left", "rs_right", "left_sl", "left_sr",
    "right_sl", "right_sr"};
// entrées des manettes (Settings::P_*), valeurs des clés pad_… ; même ordre que ENTREES_PAD (launcher/lanceur.cpp)
inline const char* const PAD_ENTREES[Settings::P_NB] = {
    "none", "south", "east", "west", "north", "back", "guide", "start", "leftstick", "rightstick", "leftshoulder",
    "rightshoulder", "dpad_up", "dpad_down", "dpad_left", "dpad_right", "misc1", "right_paddle1", "left_paddle1",
    "right_paddle2", "left_paddle2", "touchpad", "lefttrigger", "righttrigger"};
// réglages qui peuvent avoir un raccourci (clés shortcut_…), dans l'ordre de Settings::shortcut
inline const char* const kRaccourcis[Settings::RA_NB] = {
    "window_mode", "refresh_rate", "vsync", "scanline_position", "frame_pacing", "render_quality", "render_scale",
    "fsr_sharpness", "texture_detail", "vibration", "volume", "prompt_icons", "menu_size", "menu_colors", "show_fps"};
// valeur d'une clé shortcut_… : « none », ou bouton tenu et paire de la croix, « back+updown », « leftstick+leftright »
inline std::string raccourci_texte(int code) {
    if (code <= 0 || (code - 1) / 2 >= Settings::P_NB) return "none";
    return std::string(PAD_ENTREES[(code - 1) / 2]) + ((code - 1) % 2 ? "+leftright" : "+updown");
}
// codes de langue de la console (nn::settings::LanguageCode), écriture canonique
inline const char* const kLanguages[] = {"ja", "en-US", "en-GB", "fr", "fr-CA", "de", "it", "es", "es-419", "nl",
                                         "pt", "pt-BR", "ru", "ko", "zh-Hans", "zh-Hant"};
constexpr int kNbLanguages = (int)(sizeof kLanguages / sizeof kLanguages[0]);
// valeurs de la clé controller_style, dans l'ordre de Settings::controller_style
inline const char* const kStylesManette[4] = {"auto", "playstation", "xbox", "nintendo"};
// valeurs des clés left_stick_response et right_stick_response, dans l'ordre de stick::Reponse
inline const char* const kReponsesStick[5] = {"original", "precise", "linear", "quick", "custom"};
// valeurs des clés dlss et fsr, dans l'ordre de Settings::dlss et Settings::fsr
inline const char* const kCourbesHdr[4] = {"game", "psychov", "hable", "reinhard"};   // Settings::hdr_tone_mapping
inline const char* const kModesDlss[6] = {"off", "dlaa", "quality", "balanced", "performance", "ultra_performance"};
inline const char* const kModesFsr[6] = {"off", "native", "quality", "balanced", "performance", "ultra_performance"};
inline const char* const kModesMetalfx[5] = {"off", "native", "quality", "balanced", "performance"};
// « out.desired_frame_time » donné au moteur : la durée d'image que son régulateur vise. 4 ms (250 images par seconde)
// laisse l'écran virtuel fixer le rythme jusqu'à 240 Hz ; au-delà cette cible plafonnait le jeu à 250,0 images par seconde
// (mesuré le 2026-12-07), donc une cible bien plus courte.
inline float cible_moteur(int refresh_rate) { return refresh_rate > 240 ? 0.0005f : 0.004f; }

const Settings& settings();
void settings_init(int argc, char** argv);   // à appeler tôt dans main(), après l'ouverture du journal
// Code de langue rendu au jeu (nn::oe::GetDesiredLanguage) : réglage, ou langue de Windows si « auto »
std::string language_code();
// ---- menu en jeu (menu.cpp) ----
// Les réglages en service, modifiables : le menu y écrit ceux qui s'appliquent tout de suite (des entiers et des
// booléens lus à chaque usage par les autres fils ; jamais les chaînes gpu et language, lues au démarrage seulement).
Settings& settings_vivants();
// Lignes « clé = valeur » de recomp.ini pour ces réglages (settings_ecrire.cpp) : toutes celles que le menu et le
// launcher changent, touches (key_…) et boutons (pad_…) compris.
std::vector<std::pair<std::string, std::string>> settings_lignes(const Settings& s);
// `contenu` (le texte de recomp.ini) avec ces clés : chaque ligne « clé = … » est remplacée, une clé absente est
// ajoutée à la fin (touches et boutons sous leur section, comme le launcher) ; commentaires, ordre et fins de ligne
// gardés.
std::string ini_remplacer(const std::string& contenu, const std::vector<std::pair<std::string, std::string>>& cles);
// Écrit ces clés dans le fichier de réglages utilisé (settings().file), d'un seul coup (fichier à côté, puis mis en
// place). Faux si le fichier n'a pas pu être écrit (il reste alors tel qu'il était).
bool settings_enregistrer(const std::vector<std::pair<std::string, std::string>>& cles);
// Volume du jeu (0 à 100), réglage du launcher (lanceur.ini, RECOMP_VOLUME) : écrit dans le fichier du launcher quand
// c'est lui qui a lancé le jeu (RECOMP_LANCEUR_INI). Faux sinon : le volume ne vaut alors que pour cette partie.
bool settings_volume_enregistrer(int volume);


}  // namespace hos
