// Écriture de recomp.ini par le menu en jeu (settings.h) : les lignes « clé = valeur » des réglages changés sont
// remplacées dans le fichier, le reste (commentaires, sections, ordre, fins de ligne) est gardé tel quel, comme le
// fait le launcher (lanceur.cpp, reglages_ecrire). Sans Windows ni journal : vérifié hors du jeu.
#include "settings.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace hos {
namespace {

std::string rogner(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

// la ligne (sans sa fin de ligne) donne-t-elle une valeur à cette clé ?
bool ligne_de(const std::string& ligne, const std::string& cle) {
    const std::string t = rogner(ligne);
    if (t.size() <= cle.size() || t.compare(0, cle.size(), cle) != 0) return false;
    const size_t i = t.find_first_not_of(" \t", cle.size());
    return i != std::string::npos && t[i] == '=';
}

}  // namespace

std::vector<std::pair<std::string, std::string>> settings_lignes(const Settings& s) {
    std::vector<std::pair<std::string, std::string>> v = {
        {"refresh_rate", s.refresh_rate >= Settings::HZ_UNLIMITED ? std::string("unlimited") : std::to_string(s.refresh_rate)},
        {"resolution", s.resolution ? std::to_string(s.resolution) : "auto"},
        {"aspect_ratio", s.aspect_w <= 0 || s.aspect_h <= 0 ? std::string("auto")
                                                            : std::to_string(s.aspect_w) + ":" + std::to_string(s.aspect_h)},
        {"cutscene_bars", s.cutscene_bars ? "true" : "false"},
        {"hdr", s.hdr == Settings::HDR_OUI ? "true" : s.hdr == Settings::HDR_NON ? "false" : "auto"},
        {"hdr_peak", s.hdr_peak ? std::to_string(s.hdr_peak) : "auto"},
        {"hdr_tone_mapping", kCourbesHdr[std::clamp(s.hdr_tone_mapping, 0, 3)]},
        {"hdr_contrast", std::to_string(s.hdr_contrast)},
        {"volume", std::to_string(s.volume)},
        {"render_scale", std::to_string(s.render_scale)},
        {"dlss", kModesDlss[std::clamp(s.dlss, 0, 5)]},
        {"dlss_model", s.dlss_modele == 2 ? "dlss45" : "dlss4"},
        {"fsr", kModesFsr[std::clamp(s.fsr, 0, 5)]},
        {"fsr_version", s.fsr_version == 4 ? "fsr4" : s.fsr_version == 3 ? "fsr3" : "auto"},
        {"fsr_sharpness", std::to_string(s.fsr_sharpness)},
        {"metalfx", kModesMetalfx[std::clamp(s.metalfx, 0, 4)]},
        {"upscaler", s.upscaler ? "fsr" : "metalfx"},
        {"texture_detail", s.texture_detail == 2 ? "sharpest" : s.texture_detail == 1 ? "sharp" : "game"},
        {"gpu", s.gpu.empty() ? "auto" : s.gpu},
        {"window_mode", s.borderless ? "borderless" : "windowed"},
        {"language", s.language.empty() ? "auto" : s.language},
        {"vibration", std::to_string(s.vibration)},
        {"controller_style", kStylesManette[std::clamp(s.controller_style, 0, 3)]},
        {"left_stick_response", kReponsesStick[std::clamp(s.stick_response[0], 0, 4)]},
        {"left_stick_deadzone", std::to_string(s.stick_deadzone[0])},
        {"left_stick_outer", std::to_string(s.stick_outer[0])},
        {"left_stick_curve", std::to_string(s.stick_curve[0][0]) + "," + std::to_string(s.stick_curve[0][1]) + "," +
                              std::to_string(s.stick_curve[0][2])},
        {"right_stick_response", kReponsesStick[std::clamp(s.stick_response[1], 0, 4)]},
        {"right_stick_deadzone", std::to_string(s.stick_deadzone[1])},
        {"right_stick_outer", std::to_string(s.stick_outer[1])},
        {"right_stick_curve", std::to_string(s.stick_curve[1][0]) + "," + std::to_string(s.stick_curve[1][1]) + "," +
                              std::to_string(s.stick_curve[1][2])},
        {"left_trigger_point", std::to_string(s.trigger_point[0])},
        {"right_trigger_point", std::to_string(s.trigger_point[1])},
        {"prompt_icons", s.prompt_icons ? "true" : "false"},
        {"show_fps", s.show_fps ? "true" : "false"},
        {"frame_pacing", s.frame_pacing ? "true" : "false"},
        {"vsync", s.scanline_sync ? "scanline" : "off"},
        {"scanline_position", std::to_string(s.scanline_position)},
        {"start_screen", s.start_screen ? "true" : "false"},
        {"update_check", s.update_check ? "true" : "false"},
        {"hd_rumble", s.hd_rumble == 2 ? "all" : s.hd_rumble ? "auto" : "off"},
        {"volumetric_fog", s.volumetric_fog ? "true" : "false"},
        {"mouse_keyboard", s.mouse_keyboard ? "true" : "false"},
        {"mouse_speed", std::to_string(s.mouse_speed)},
        {"mouse_steer", s.mouse_steer ? "true" : "false"},
        {"mouse_steer_invert_y", s.mouse_steer_invert_y ? "true" : "false"},
        {"mouse_steer_center", s.mouse_steer_center == 0 ? "off" : s.mouse_steer_center == 2 ? "quick" : "slow"},
        {"menu_size", s.menu_size == 1 ? "small" : s.menu_size == 3 ? "large" : "medium"},
        {"menu_colors", s.menu_colors == 1 ? "mint" : "cockpit"},
    };
    for (int i = 0; i < Settings::K_NB; i++) {
        char b[48];
        const unsigned t = s.keys[i];
        snprintf(b, sizeof b, "%s%s%s0x%X", t & Settings::MODIF_CTRL ? "ctrl+" : "", t & Settings::MODIF_SHIFT ? "shift+" : "",
                 t & Settings::MODIF_ALT ? "alt+" : "", t & 0xFFFF);
        v.push_back({std::string("key_") + kNomsActions[i], b});
    }
    for (int i = 0; i < Settings::PAD_NB; i++)
        v.push_back({std::string("pad_") + kNomsActions[i], PAD_ENTREES[std::min<int>(s.pad[i], Settings::P_NB - 1)]});
    for (int i = 0; i < Settings::RA_NB; i++)
        v.push_back({std::string("shortcut_") + kRaccourcis[i], raccourci_texte(s.shortcut[i])});
    return v;
}

std::string ini_remplacer(const std::string& contenu, const std::vector<std::pair<std::string, std::string>>& cles) {
    // lignes sans leur fin ; la fin de ligne du fichier est celle de sa première ligne (CRLF du launcher, LF du modèle)
    const std::string fin = contenu.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    std::vector<std::string> v;
    for (size_t i = 0; i < contenu.size();) {
        size_t j = contenu.find('\n', i);
        if (j == std::string::npos) j = contenu.size();
        std::string l = contenu.substr(i, j - i);
        if (!l.empty() && l.back() == '\r') l.pop_back();
        v.push_back(l);
        i = j + 1;
    }
    while (!v.empty() && rogner(v.back()).empty()) v.pop_back();
    bool section_clavier = false, section_manette = false;
    for (const std::string& l : v) {
        section_clavier = section_clavier || rogner(l) == "[keyboard]";
        section_manette = section_manette || rogner(l) == "[controller]";
    }
    for (const auto& [k, val] : cles) {
        bool fait = false;
        for (std::string& l : v)
            if (ligne_de(l, k)) l = k + " = " + val, fait = true;
        if (fait) continue;
        // clé absente : à la fin ; les touches et les boutons sous leur section, expliquée comme le launcher le fait
        if (k.rfind("key_", 0) == 0 && !section_clavier) {
            section_clavier = true;
            v.insert(v.end(), {"", "[keyboard]",
                               "; Touches du clavier, une par bouton de la manette : réglées depuis le menu en jeu (F1) ou la page",
                               "; Contrôles du launcher. Valeur : position de la touche (scancode ; 0xE0.. : touche étendue ; 0 : aucune).",
                               "; Keyboard keys, one per controller button: set from the in-game menu (F1) or the launcher's Controls",
                               "; page. Value: position of the key (scancode; 0xE0..: extended key; 0: no key)."});
        }
        if (k.rfind("pad_", 0) == 0 && !section_manette) {
            section_manette = true;
            v.insert(v.end(), {"", "[controller]",
                               "; Boutons de la manette, un par bouton de la Switch : réglés depuis le menu en jeu (F1) ou la page",
                               "; Contrôles du launcher. Valeur : entrée repérée par sa position (south : bouton du bas, A d'une manette",
                               "; Xbox, ✕ d'une PlayStation, B d'une Nintendo ; east, west, north, leftshoulder, lefttrigger, start, back,",
                               "; dpad_up… ; none).",
                               "; Controller buttons, one per Switch button: set from the in-game menu (F1) or the launcher's Controls",
                               "; page. Value: input by position (south: bottom button, A on Xbox, ✕ on PlayStation, B on Nintendo; east,",
                               "; west, north, leftshoulder, lefttrigger, start, back, dpad_up…; none)."});
        }
        v.push_back(k + " = " + val);
    }
    std::string r;
    for (const std::string& l : v) r += l + fin;
    return r;
}

bool settings_enregistrer(const std::vector<std::pair<std::string, std::string>>& cles) {
    const std::string chemin = settings().file;
    if (chemin.empty() || cles.empty()) return false;
    std::string contenu;
    if (FILE* f = fopen(chemin.c_str(), "rb")) {
        char b[4096];
        size_t n;
        while ((n = fread(b, 1, sizeof b, f)) > 0) contenu.append(b, n);
        fclose(f);
    }
    const std::string nouveau = ini_remplacer(contenu, cles);
    if (nouveau == contenu) return true;
    // écrit à côté puis mis en place d'un seul coup : un arrêt du jeu au mauvais moment ne laisse pas un fichier tronqué
    const std::string part = chemin + ".part";
    FILE* w = fopen(part.c_str(), "wb");
    if (!w) return false;
    const bool ecrit = fwrite(nouveau.data(), 1, nouveau.size(), w) == nouveau.size();
    if (fclose(w) != 0 || !ecrit) {
        remove(part.c_str());
        return false;
    }
#ifdef _WIN32
    const bool ok = MoveFileExA(part.c_str(), chemin.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
#else
    const bool ok = rename(part.c_str(), chemin.c_str()) == 0;
#endif
    if (!ok) remove(part.c_str());
    return ok;
}

}  // namespace hos
