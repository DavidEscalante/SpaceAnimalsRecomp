// Allure du menu en jeu (menu.cpp) : les couleurs et l'écriture du launcher (vert sur noir, Bahnschrift), pour que le
// menu aille avec lui. Dessin sur les listes de Dear ImGui, sans texture ni icône : les touches et les boutons des
// invites sont dessinés. Les tailles sont des points d'une fenêtre de 720 lignes, multipliés par l'unité (unite()).
// D'après gpu/vk/vk_ui.h de Longshot (MagicBeanDev, GPLv3), voir menu.h.
#pragma once

#define IMGUI_DEFINE_MATH_OPERATORS
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>

#include "imgui.h"

namespace hos {
namespace menu {
namespace ui {

// polices chargées par menu_vk.cpp (Bahnschrift comme le launcher, sinon Segoe UI, sinon celle de Dear ImGui)
struct Polices {
    ImFont* texte = nullptr;   // lignes, aide, invites
    ImFont* gras = nullptr;    // valeur choisie, boutons
    ImFont* titre = nullptr;   // titre, onglets
    ImFont* code = nullptr;    // allure HUD : codes, pastilles, groupes (écriture d'écran de drone) ; sinon titre
};
const Polices& polices();

constexpr ImU32 rvb(unsigned rgb, int a = 255) {
    return IM_COL32((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, a);
}
inline ImU32 alpha(ImU32 c, float k) {
    const int a = (int)((c >> IM_COL32_A_SHIFT & 0xFF) * k);
    return (c & ~IM_COL32_A_MASK) | ((ImU32)std::clamp(a, 0, 255) << IM_COL32_A_SHIFT);
}

// ---- couleurs : allure HUD (branche menu-hud ; le système de design « Star Fox HUD Menu », tokens.json) ----
// Les anciens noms sont gardés pour que menu.cpp et menu_controls.cpp suivent sans changement : kVert est l'accent
// (orange : « vous êtes ici »), kAmbre l'attente d'un redémarrage (jaune, plus clair que l'orange).
// Variables, pas constantes : la palette suit le réglage menu_colors (theme(), appelée à chaque image).
inline ImU32 kVert, kVertFonce, kVertPale, kTexte, kBlanc, kGris, kAmbre, kNoir, kFond, kFondLigne, kTrait, kVoile, kTouche,
    kEncre, kEteint, kSignal, kDanger, kRelief, kRelief2, kContour;
inline int g_theme = -1;
/// La même couleur avec une autre opacité (0-255)
inline ImU32 opacite(ImU32 c, int a) { return (c & ~IM_COL32_A_MASK) | ((ImU32)std::clamp(a, 0, 255) << IM_COL32_A_SHIFT); }
/// 0 Cockpit : orange sur graphite (tokens.json « dark »). 1 Menthe : vert d'eau sur bleu-vert nuit (tokens.json « mint »),
/// d'après les références de David du 2026-12-05 (écran OCO, traînées bleu-vert, HUD vert « test protocol ») :
/// l'accent est la menthe, « direct » passe au bleu électrique pour ne pas se confondre avec lui.
inline void theme(int t) {
    t = t == 1 ? 1 : 0;
    if (t == g_theme) return;
    g_theme = t;
    struct P { unsigned accent, fonce, encre2, texte, ambre, noir, fond, trait, voile, touche, encre, eteint, signal, danger,
               relief, relief2, contour; };
    static const P p[2] = {
        {0xF26B2A, 0x8A3A14, 0xA4ADB7, 0xE9EDF1, 0xFFC93C, 0x07080A, 0x0B0D10, 0x2A3139, 0x000000, 0xDFE4EA, 0x0B0C0E,
         0x7A838D, 0x3FE3D2, 0xE5484D, 0x14181D, 0x1D232A, 0x5D6874},
        {0x34E8A8, 0x0F6B52, 0x9BB9B6, 0xE4F4F1, 0xFFD24A, 0x020809, 0x061316, 0x183136, 0x01080B, 0xDAF0EB, 0x03130E,
         0x6C8C89, 0x4DA8FF, 0xFF5262, 0x0B1D21, 0x12292E, 0x3E656B},
    };
    const P& q = p[t];
    kVert = rvb(q.accent), kVertFonce = rvb(q.fonce), kVertPale = rvb(q.encre2), kTexte = rvb(q.texte);
    kBlanc = rvb(0xFFFFFF), kGris = rvb(q.encre2), kAmbre = rvb(q.ambre), kNoir = rvb(q.noir);
    kFond = rvb(q.fond, 248), kFondLigne = rvb(q.accent, 36), kTrait = rvb(q.trait), kVoile = rvb(q.voile, 168);
    kTouche = rvb(q.touche), kEncre = rvb(q.encre), kEteint = rvb(q.eteint);
    kSignal = rvb(q.signal), kDanger = rvb(q.danger), kRelief = rvb(q.relief), kRelief2 = rvb(q.relief2), kContour = rvb(q.contour);
}

/// Polygone plein d'un rectangle aux coins coupés à 45° : coins 0 haut gauche, 1 haut droit, 2 bas droit, 3 bas gauche
inline void rect_coupe(ImDrawList* d, ImVec2 a, ImVec2 b, float coupe, unsigned coins, ImU32 col, bool plein = true,
                       float ep = 1.0f) {
    ImVec2 p[8];
    int n = 0;
    auto c = [&](unsigned i) { return (coins >> i & 1) && coupe > 0; };
    if (c(0)) p[n++] = ImVec2(a.x, a.y + coupe), p[n++] = ImVec2(a.x + coupe, a.y);
    else p[n++] = a;
    if (c(1)) p[n++] = ImVec2(b.x - coupe, a.y), p[n++] = ImVec2(b.x, a.y + coupe);
    else p[n++] = ImVec2(b.x, a.y);
    if (c(2)) p[n++] = ImVec2(b.x, b.y - coupe), p[n++] = ImVec2(b.x - coupe, b.y);
    else p[n++] = b;
    if (c(3)) p[n++] = ImVec2(a.x + coupe, b.y), p[n++] = ImVec2(a.x, b.y - coupe);
    else p[n++] = ImVec2(a.x, b.y);
    if (plein) d->AddConvexPolyFilled(p, n, col);
    else d->AddPolyline(p, n, col, ImDrawFlags_Closed, ep);
}
/// Les équerres des coins du panneau (cadre de visée)
inline void equerres(ImDrawList* d, ImVec2 a, ImVec2 b, float l, float e, float ep, ImU32 col) {
    const ImVec2 A(a.x - e, a.y - e), B(b.x + e, b.y + e);
    d->AddLine(A, ImVec2(A.x + l, A.y), col, ep), d->AddLine(A, ImVec2(A.x, A.y + l), col, ep);
    d->AddLine(ImVec2(B.x, A.y), ImVec2(B.x - l, A.y), col, ep), d->AddLine(ImVec2(B.x, A.y), ImVec2(B.x, A.y + l), col, ep);
    d->AddLine(ImVec2(A.x, B.y), ImVec2(A.x + l, B.y), col, ep), d->AddLine(ImVec2(A.x, B.y), ImVec2(A.x, B.y - l), col, ep);
    d->AddLine(B, ImVec2(B.x - l, B.y), col, ep), d->AddLine(B, ImVec2(B.x, B.y - l), col, ep);
}

/// Tout ce qui est dessiné depuis le sommet v0 passe au rouge (fenêtre « Quitter le jeu ? ») : la luminance de chaque
/// couleur choisit sa place sur une rampe rouge sombre → rouge danger → rose pâle ; l'opacité ne change pas
inline void teinter_rouge(ImDrawList* d, int v0) {
    auto mix = [](float x, float y, float t) { return x + (y - x) * t; };
    for (int i = v0; i < d->VtxBuffer.Size; i++) {
        ImU32& col = d->VtxBuffer[i].col;
        const float r = (col >> IM_COL32_R_SHIFT & 0xFF) / 255.0f, g = (col >> IM_COL32_G_SHIFT & 0xFF) / 255.0f,
                    b = (col >> IM_COL32_B_SHIFT & 0xFF) / 255.0f;
        const unsigned al = col >> IM_COL32_A_SHIFT & 0xFF;
        const float l = 0.2126f * r + 0.7152f * g + 0.0722f * b;
        float o[3];
        static const float sombre[3] = {0x1C, 0x07, 0x09}, rouge[3] = {0xE5, 0x48, 0x4D}, pale[3] = {0xFF, 0xDD, 0xDE};
        for (int k = 0; k < 3; k++)
            o[k] = l < 0.5f ? mix(sombre[k], rouge[k], l / 0.5f) : mix(rouge[k], pale[k], (l - 0.5f) / 0.5f);
        col = IM_COL32((int)o[0], (int)o[1], (int)o[2], al);
    }
}

/// L'unité : pixels par point, d'après la hauteur de la fenêtre et la taille du menu (1 petit, 2 moyen, 3 grand)
inline float unite(float h, int taille) {
    const float k = taille == 1 ? 0.85f : taille == 3 ? 1.2f : 1.0f;
    return std::max(0.5f, h / 720.0f * k);
}

struct Ctx {
    ImDrawList* d;
    Polices f;
    float s;      // pixels par point
    float w, h;   // la fenêtre
    bool pad;     // la dernière entrée venait d'une manette : ses boutons dans les invites
    int point_valider = 1, point_retour = 3;   // boutons de façade qui valident et reviennent : 0 haut, 1 droite, 2 gauche, 3 bas
};

inline ImVec2 taille_de(ImFont* font, float px, const char* t, float retour = 0) {
    return font->CalcTextSizeA(px, FLT_MAX, retour, t);
}
inline float texte(Ctx& c, ImFont* font, float px, ImVec2 p, ImU32 col, const char* t) {
    c.d->AddText(font, px, p, col, t);
    return font->CalcTextSizeA(px, FLT_MAX, 0, t).x;
}
/// Plus grande taille, par pas, à laquelle le texte tient dans `place` (px s'il y tient ; jamais sous min_px)
inline float taille_qui_tient(ImFont* font, float px, float min_px, float pas, float place, const char* t) {
    while (px > min_px && taille_de(font, px, t).x > place) px -= pas;
    return std::max(px, min_px);
}
/// Texte renvoyé à la ligne à `largeur` pixels, lignes à 1,3 em (le renvoi de Dear ImGui les met à 1 em : trop serré
/// à lire) ; rend sa hauteur. Les sauts de ligne du texte sont gardés. dessine faux : mesure seulement
inline float paragraphe(Ctx& c, ImFont* font, float px, ImVec2 p, ImU32 col, const char* t, float largeur, bool dessine = true) {
    const char* fin = t + strlen(t);
    float y = 0;
    while (t < fin) {
        if (*t == '\n') {
            y += px * 1.3f;
            t++;
            continue;
        }
        const char* fin_ligne = strchr(t, '\n');
        if (!fin_ligne) fin_ligne = fin;
        const char* coupe = font->CalcWordWrapPosition(px, t, fin_ligne, largeur);
        if (coupe == t) {   // un mot plus large que la ligne : une lettre au moins, entière en UTF-8
            coupe = t + 1;
            while (coupe < fin_ligne && ((unsigned char)*coupe & 0xC0) == 0x80) coupe++;
        }
        if (dessine) c.d->AddText(font, px, ImVec2(p.x, p.y + y), col, t, coupe);
        y += px * 1.3f;
        t = coupe;
        while (t < fin_ligne && *t == ' ') t++;
        if (t == fin_ligne && t < fin) t++;
    }
    return y > 0 ? y - px * 0.3f : 0;
}
/// Haut du texte pour des capitales centrées sur y : d'après la montée de la police, capitales de 0,7 em
inline float haut_centre(ImFont* font, float px, float y) { return y - font->GetFontBaked(px)->Ascent + 0.35f * px; }
inline float texte_milieu(Ctx& c, ImFont* font, float px, float x, float y, ImU32 col, const char* t) {
    return texte(c, font, px, ImVec2(x, haut_centre(font, px, y)), col, t);
}
inline void texte_milieu_centre(Ctx& c, ImFont* font, float px, float cx, float y, ImU32 col, const char* t) {
    texte_milieu(c, font, px, cx - taille_de(font, px, t).x * 0.5f, y, col, t);
}
inline void texte_milieu_droite(Ctx& c, ImFont* font, float px, float x, float y, ImU32 col, const char* t) {
    texte_milieu(c, font, px, x - taille_de(font, px, t).x, y, col, t);
}
inline void triangle(Ctx& c, ImVec2 m, float taille, int dir, ImU32 col) {   // dir : 0 gauche, 1 droite, 2 haut, 3 bas
    const float a = taille * 0.5f, b = taille * 0.42f;
    switch (dir) {
    case 0: c.d->AddTriangleFilled(m + ImVec2(b, -a), m + ImVec2(-b, 0), m + ImVec2(b, a), col); break;
    case 1: c.d->AddTriangleFilled(m + ImVec2(-b, -a), m + ImVec2(b, 0), m + ImVec2(-b, a), col); break;
    case 2: c.d->AddTriangleFilled(m + ImVec2(-a, b), m + ImVec2(0, -b), m + ImVec2(a, b), col); break;
    default: c.d->AddTriangleFilled(m + ImVec2(-a, -b), m + ImVec2(a, -b), m + ImVec2(0, b), col); break;
    }
}
/// Ombre douce sous un rectangle : couches qui s'élargissent en s'effaçant
inline void ombre(Ctx& c, ImVec2 a, ImVec2 b, float etendue, float force) {
    const int n = 12;
    for (int i = n; i >= 1; i--) {
        const float k = (float)i / n, e = etendue * k;
        c.d->AddRectFilled(a - ImVec2(e, e), b + ImVec2(e, e), IM_COL32(0, 0, 0, (int)(255 * force * (1 - k) * (1 - k) / 3.5f)), e);
    }
}

// ---- les invites : les touches, ou les boutons d'une manette repérés par leur position (toute disposition) ----
enum Signe { kHautBas, kGaucheDroite, kOnglets, kValider, kRetour, kTouche_ };
struct Invite {
    Signe g;
    const char* quoi;
    const char* touche = nullptr;   // kTouche_ : le nom d'une touche, montré au clavier comme à la manette
};
/// Un signe en p (son coin haut gauche ; la ligne fait px + 10 points de haut) ; rend sa largeur. dessine faux : mesure
inline float signe(Ctx& c, float px, ImVec2 p, const Invite& in, bool dessine) {
    const float s = c.s, hh = px + 10 * s, my = p.y + hh * 0.5f, kpx = px * 0.92f;
    auto touche = [&](float x, const char* nom) {   // le capuchon d'une touche, son nom dedans
        const float w = nom ? std::max(hh, taille_de(c.f.gras, kpx, nom).x + 14 * s) : hh;
        if (dessine) {
            c.d->AddRectFilled(ImVec2(x, p.y), ImVec2(x + w, p.y + hh), kTouche, 4 * s);
            if (nom) texte_milieu_centre(c, c.f.gras, kpx, x + w * 0.5f, my, kEncre, nom);
        }
        return w;
    };
    if (in.g == kTouche_) return touche(p.x, in.touche);
    if (!c.pad) {
        switch (in.g) {
        case kHautBas:
        case kGaucheDroite: {
            const bool v = in.g == kHautBas;
            const float w = touche(p.x, nullptr);
            touche(p.x + w + 3 * s, nullptr);
            if (dessine) {
                triangle(c, ImVec2(p.x + w * 0.5f, my), 8 * s, v ? 2 : 0, kEncre);
                triangle(c, ImVec2(p.x + w * 1.5f + 3 * s, my), 8 * s, v ? 3 : 1, kEncre);
            }
            return 2 * w + 3 * s;
        }
        case kOnglets: {
            const float w = touche(p.x, "Q");
            return w + 3 * s + touche(p.x + w + 3 * s, "E");
        }
        case kValider: return touche(p.x, in.touche ? in.touche : "Enter");
        default: return touche(p.x, in.touche ? in.touche : "Esc");
        }
    }
    const float r = hh * 0.5f;
    const ImVec2 m(p.x + r, my);
    if (in.g == kOnglets) {   // les boutons d'épaule
        float x = p.x;
        for (const char* l : {"L", "R"}) {
            const float w = hh * 1.25f;
            if (dessine) {
                c.d->AddRectFilled(ImVec2(x, p.y + 2 * s), ImVec2(x + w, p.y + hh - 2 * s), kTouche, (hh - 4 * s) * 0.5f);
                texte_milieu_centre(c, c.f.gras, px * 0.8f, x + w * 0.5f, my, kEncre, l);
            }
            x += w + 3 * s;
        }
        return x - p.x - 3 * s;
    }
    if (!dessine) return 2 * r;
    c.d->AddCircleFilled(m, r, kTouche);
    if (in.g == kHautBas || in.g == kGaucheDroite) {   // la croix : les branches utiles en sombre
        const float bras = r * 0.26f, lg = r * 0.68f;
        const bool v = in.g == kHautBas;
        c.d->AddRectFilled(m - ImVec2(bras, lg), m + ImVec2(bras, lg), v ? kEncre : kEteint, bras * 0.5f);
        c.d->AddRectFilled(m - ImVec2(lg, bras), m + ImVec2(lg, bras), v ? kEteint : kEncre, bras * 0.5f);
        c.d->AddRectFilled(m - ImVec2(bras, bras), m + ImVec2(bras, bras), kEncre);
    } else {   // les boutons de façade, quatre points : celui qui valide ou qui revient est plein
        const int plein = in.g == kValider ? c.point_valider : c.point_retour;
        const ImVec2 en[4] = {m + ImVec2(0, -r * 0.5f), m + ImVec2(r * 0.5f, 0), m + ImVec2(-r * 0.5f, 0), m + ImVec2(0, r * 0.5f)};
        for (int i = 0; i < 4; i++) {
            if (i == plein) c.d->AddCircleFilled(en[i], r * 0.27f, kEncre);
            else c.d->AddCircle(en[i], r * 0.22f, kEteint, 0, std::max(1.0f, s));
        }
    }
    return 2 * r;
}
/// Les invites, le mot avant son bouton ; rend leur largeur (dessine faux : mesure seulement)
inline float invites(Ctx& c, ImVec2 p, const Invite* liste, int n, float px, bool dessine) {
    const float s = c.s, hh = px + 10 * s, x0 = p.x;
    for (int i = 0; i < n; i++) {
        if (dessine) texte_milieu(c, c.f.texte, px, p.x, p.y + hh * 0.5f, kTexte, liste[i].quoi);
        p.x += taille_de(c.f.texte, px, liste[i].quoi).x + 7 * s;
        p.x += signe(c, px, p, liste[i], dessine) + 22 * s;
    }
    return n ? p.x - x0 - 22 * s : 0;
}

}  // namespace ui
}  // namespace menu
}  // namespace hos
