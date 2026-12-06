// Écran des contrôles : voir menu_controls.h. La manette est dessinée en traits sur les listes de Dear ImGui, sans
// image : trois dispositions (PlayStation : croix en haut à gauche, sticks en bas ; Xbox et Nintendo : stick gauche en
// haut, croix en bas), les symboles de la famille choisie, et à côté de chaque bouton ce qu'il fait
// dans le jeu et le bouton de la Switch envoyé.
// Les boutons appuyés s'allument et les sticks bougent avec la manette.
#include "menu_controls.h"

#include "settings.h"
#include "stick_response.h"

#include <cstdio>

namespace hos {
namespace menu {
namespace controls {
namespace {

using namespace ui;
constexpr float kPi = 3.14159265f;

constexpr int kGauche[2][C_PAR_COTE] = {
    // PlayStation
    {Settings::P_GACHETTE_G, Settings::P_EPAULE_G, Settings::P_BACK, Settings::P_HAUT, Settings::P_GAUCHE,
     Settings::P_DROITE, Settings::P_BAS, Settings::P_STICK_G},
    // Xbox, Nintendo : le stick est au-dessus de la croix
    {Settings::P_GACHETTE_G, Settings::P_EPAULE_G, Settings::P_BACK, Settings::P_STICK_G, Settings::P_HAUT,
     Settings::P_GAUCHE, Settings::P_DROITE, Settings::P_BAS}};
constexpr int kDroite[C_PAR_COTE] = {Settings::P_GACHETTE_D, Settings::P_EPAULE_D, Settings::P_START, Settings::P_NORD,
                                     Settings::P_OUEST, Settings::P_EST, Settings::P_SUD, Settings::P_STICK_D};

// le dessin de la manette : unités locales, centre en (0, 0), environ 400 sur 270
struct Plan {
    ImVec2 o;      // le centre, en pixels
    float k;       // pixels par unité
    ImVec2 p(float x, float y) const { return ImVec2(o.x + x * k, o.y + y * k); }
};
struct Places {
    ImVec2 croix, facade, stick_g, stick_d, back, start;
};
Places places(int style) {
    if (style == S_PLAYSTATION) return {{-112, -38}, {112, -38}, {-52, 14}, {52, 14}, {-70, -68}, {70, -68}};
    if (style == S_NINTENDO) return {{-56, 14}, {112, -38}, {-110, -38}, {56, 14}, {-48, -64}, {48, -64}};
    return {{-56, 14}, {112, -38}, {-110, -38}, {56, 14}, {-26, -38}, {26, -38}};
}
constexpr float kRayonStick = 26, kEcartFacade = 23, kRayonFacade = 12, kBras = 9, kLong = 25;

// point où part le trait vers l'étiquette
ImVec2 ancre(int style, int e) {
    const Places q = places(style);
    switch (e) {
    case Settings::P_GACHETTE_G: return {-132, -118};
    case Settings::P_GACHETTE_D: return {132, -118};
    case Settings::P_EPAULE_G: return {-128, -98};
    case Settings::P_EPAULE_D: return {128, -98};
    case Settings::P_BACK: return q.back;
    case Settings::P_START: return q.start;
    case Settings::P_HAUT: return {q.croix.x, q.croix.y - kLong + 5};
    case Settings::P_BAS: return {q.croix.x, q.croix.y + kLong - 5};
    case Settings::P_GAUCHE: return {q.croix.x - kLong + 5, q.croix.y};
    case Settings::P_DROITE: return {q.croix.x + kLong - 5, q.croix.y};
    case Settings::P_NORD: return {q.facade.x, q.facade.y - kEcartFacade};
    case Settings::P_SUD: return {q.facade.x, q.facade.y + kEcartFacade};
    case Settings::P_OUEST: return {q.facade.x - kEcartFacade, q.facade.y};
    case Settings::P_EST: return {q.facade.x + kEcartFacade, q.facade.y};
    case Settings::P_STICK_G: return {q.stick_g.x - kRayonStick + 4, q.stick_g.y};
    case Settings::P_STICK_D: return {q.stick_d.x + kRayonStick - 4, q.stick_d.y};
    default: return {0, 0};
    }
}

// symbole d'un bouton de façade, centré en m, rayon r (formes PlayStation ou lettre)
void symbole(Ctx& c, int style, int e, ImVec2 m, float r, ImU32 col) {
    const float ep = std::max(1.0f, r * 0.14f);
    if (style == S_PLAYSTATION) {
        const float k = r * 0.52f;
        switch (e) {
        case Settings::P_NORD:
            c.d->AddTriangle(ImVec2(m.x, m.y - k * 1.15f), ImVec2(m.x + k * 1.05f, m.y + k * 0.7f), ImVec2(m.x - k * 1.05f, m.y + k * 0.7f), col, ep);
            break;
        case Settings::P_EST: c.d->AddCircle(m, k, col, 0, ep); break;
        case Settings::P_SUD:
            c.d->AddLine(ImVec2(m.x - k, m.y - k), ImVec2(m.x + k, m.y + k), col, ep);
            c.d->AddLine(ImVec2(m.x - k, m.y + k), ImVec2(m.x + k, m.y - k), col, ep);
            break;
        default: c.d->AddRect(ImVec2(m.x - k * 0.85f, m.y - k * 0.85f), ImVec2(m.x + k * 0.85f, m.y + k * 0.85f), col, 0, 0, ep); break;
        }
        return;
    }
    const bool n = style == S_NINTENDO;
    const char* l = e == Settings::P_NORD ? (n ? "X" : "Y") : e == Settings::P_EST ? (n ? "A" : "B") :
                    e == Settings::P_OUEST ? (n ? "Y" : "X") : (n ? "B" : "A");
    texte_milieu_centre(c, c.f.gras, r * 1.35f, m.x, m.y, col, l);
}

const char* nom_physique(int style, int e) {
    const int k = style == S_PLAYSTATION ? 0 : style == S_XBOX ? 1 : 2;
    switch (e) {
    case Settings::P_GACHETTE_G: return k == 0 ? "L2" : k == 1 ? "LT" : "ZL";
    case Settings::P_GACHETTE_D: return k == 0 ? "R2" : k == 1 ? "RT" : "ZR";
    case Settings::P_EPAULE_G: return k == 0 ? "L1" : k == 1 ? "LB" : "L";
    case Settings::P_EPAULE_D: return k == 0 ? "R1" : k == 1 ? "RB" : "R";
    case Settings::P_BACK: return k == 0 ? "SHARE" : k == 1 ? "VIEW" : "−";
    case Settings::P_START: return k == 0 ? "OPTIONS" : k == 1 ? "MENU" : "+";
    case Settings::P_STICK_G: return k == 0 ? "L3" : "LS";
    case Settings::P_STICK_D: return k == 0 ? "R3" : "RS";
    default: return "";
    }
}

// la pastille d'une étiquette : le bouton de la manette, tel qu'il est écrit dessus
void pastille(Ctx& c, int style, int e, ImVec2 m, float w, float h, ImU32 trait, ImU32 col, ImU32 fond) {
    const float s = c.s;
    if (e >= Settings::P_SUD && e <= Settings::P_NORD) {
        c.d->AddCircleFilled(m, h * 0.5f, fond);
        c.d->AddCircle(m, h * 0.5f, trait, 0, std::max(1.0f, s));
        symbole(c, style, e, m, h * 0.5f, col);
        return;
    }
    const ImVec2 a(m.x - w * 0.5f, m.y - h * 0.5f), b(m.x + w * 0.5f, m.y + h * 0.5f);
    const bool gachette = e == Settings::P_GACHETTE_G || e == Settings::P_GACHETTE_D;
    c.d->AddRectFilled(a, b, fond, (gachette ? 7 : 4) * s);
    c.d->AddRect(a, b, trait, (gachette ? 7 : 4) * s, 0, std::max(1.0f, s));
    if (e >= Settings::P_HAUT && e <= Settings::P_DROITE) {
        const int dir = e == Settings::P_HAUT ? 2 : e == Settings::P_BAS ? 3 : e == Settings::P_GAUCHE ? 0 : 1;
        triangle(c, m, h * 0.55f, dir, col);
        return;
    }
    const char* t = nom_physique(style, e);
    const float px = taille_qui_tient(c.f.gras, 13 * s, 7 * s, s * 0.5f, w - 5 * s, t);
    texte_milieu_centre(c, c.f.gras, px, m.x, m.y, col, t);
}

void corps(Ctx& c, const Plan& g, float ep) {
    // moitié droite, de haut en bas ; la gauche est son miroir
    static const float seg[][6] = {
        {40, -78, 58, -90, 92, -90},    {128, -90, 150, -78, 162, -50}, {180, -6, 200, 60, 197, 98},
        {194, 128, 172, 142, 154, 133}, {132, 122, 118, 92, 96, 68},    {84, 54, 70, 49, 50, 49}};
    constexpr int n = (int)(sizeof seg / sizeof *seg);
    auto trace = [&] {
        c.d->PathLineTo(g.p(0, -78));
        for (int i = 0; i < n; i++)
            c.d->PathBezierCubicCurveTo(g.p(seg[i][0], seg[i][1]), g.p(seg[i][2], seg[i][3]), g.p(seg[i][4], seg[i][5]), 24);
        c.d->PathLineTo(g.p(-seg[n - 1][4], seg[n - 1][5]));
        for (int i = n - 1; i >= 0; i--) {
            const float x0 = i ? seg[i - 1][4] : 0, y0 = i ? seg[i - 1][5] : -78;
            c.d->PathBezierCubicCurveTo(g.p(-seg[i][2], seg[i][3]), g.p(-seg[i][0], seg[i][1]), g.p(-x0, y0), 24);
        }
    };
    trace();
    c.d->PathFillConcave(opacite(kRelief2, 200));
    trace();
    c.d->PathStroke(kVertFonce, ImDrawFlags_Closed, ep);
}

void manette_dessinee(Ctx& c, const Plan& g, const Disposition& d, int choisie) {
    const float k = g.k, ep = std::max(1.0f, 1.4f * c.s);
    const Places q = places(d.style);
    auto appuye = [&](int e) { return (d.appuyes >> e & 1) != 0; };
    // remplissage d'un élément : choisi (case), appuyé, ou au repos
    auto fond = [&](int e) { return e == choisie ? (d.attente ? kAmbre : kVert) : appuye(e) ? alpha(kVert, 0.55f) : opacite(kFond, 230); };
    auto encre = [&](int e) { return e == choisie ? kEncre : appuye(e) ? kBlanc : kVertPale; };
    auto bord = [&](int e) { return e == choisie ? (d.attente ? kAmbre : kVert) : kVertFonce; };

    corps(c, g, ep);
    // gâchettes (remplies selon leur course) et boutons d'épaule
    for (int cote = -1; cote <= 1; cote += 2) {
        const int zt = cote < 0 ? Settings::P_GACHETTE_G : Settings::P_GACHETTE_D;
        const int ep_ = cote < 0 ? Settings::P_EPAULE_G : Settings::P_EPAULE_D;
        const float course = cote < 0 ? d.lt : d.rt;
        const ImVec2 ta = g.p(cote < 0 ? -138.f : 84.f, -134), tb = g.p(cote < 0 ? -84.f : 138.f, -108);
        c.d->AddRectFilled(ta, tb, zt == choisie ? fond(zt) : opacite(kFond, 230), 10 * k, ImDrawFlags_RoundCornersTop);
        if (zt != choisie && course > 0.01f)
            c.d->AddRectFilled(ImVec2(ta.x, tb.y - (tb.y - ta.y) * course), tb, alpha(kVert, 0.55f));
        c.d->AddRect(ta, tb, bord(zt), 10 * k, ImDrawFlags_RoundCornersTop, ep);
        const ImVec2 ea = g.p(cote < 0 ? -134.f : 70.f, -103), eb = g.p(cote < 0 ? -70.f : 134.f, -93);
        c.d->AddRectFilled(ea, eb, fond(ep_), 5 * k);
        c.d->AddRect(ea, eb, bord(ep_), 5 * k, 0, ep);
    }
    // boutons du milieu
    if (d.style == S_PLAYSTATION) {
        c.d->AddRect(g.p(-48, -72), g.p(48, -32), kVertFonce, 6 * k, 0, ep);   // pavé tactile
        c.d->AddCircle(g.p(0, 16), 7 * k, kVertFonce, 0, ep);
        for (int e : {(int)Settings::P_BACK, (int)Settings::P_START}) {
            const ImVec2 m = g.p(e == Settings::P_BACK ? q.back.x : q.start.x, q.back.y);
            c.d->AddRectFilled(m - ImVec2(5 * k, 10 * k), m + ImVec2(5 * k, 10 * k), fond(e), 5 * k);
            c.d->AddRect(m - ImVec2(5 * k, 10 * k), m + ImVec2(5 * k, 10 * k), bord(e), 5 * k, 0, ep);
        }
    } else {
        c.d->AddCircle(g.p(0, d.style == S_XBOX ? -62.f : -38.f), d.style == S_XBOX ? 13 * k : 0.1f, kVertFonce, 0, ep);
        if (d.style == S_NINTENDO) {
            c.d->AddCircle(g.p(24, -38), 7 * k, kVertFonce, 0, ep);
            c.d->AddRect(g.p(-31, -45), g.p(-17, -31), kVertFonce, 2 * k, 0, ep);
        }
        for (int e : {(int)Settings::P_BACK, (int)Settings::P_START}) {
            const ImVec2 m = g.p(e == Settings::P_BACK ? q.back.x : q.start.x, q.back.y);
            c.d->AddCircleFilled(m, 8 * k, fond(e));
            c.d->AddCircle(m, 8 * k, bord(e), 0, ep);
        }
    }
    // croix
    {
        const ImVec2 m = g.p(q.croix.x, q.croix.y);
        const float br = kBras * k, lg = kLong * k;
        const ImVec2 pts[12] = {m + ImVec2(-br, -lg), m + ImVec2(br, -lg), m + ImVec2(br, -br), m + ImVec2(lg, -br),
                                m + ImVec2(lg, br),   m + ImVec2(br, br),  m + ImVec2(br, lg),  m + ImVec2(-br, lg),
                                m + ImVec2(-br, br),  m + ImVec2(-lg, br), m + ImVec2(-lg, -br), m + ImVec2(-br, -br)};
        c.d->AddConcavePolyFilled(pts, 12, opacite(kFond, 230));
        const struct { int e; ImVec2 a, b; } bras[4] = {
            {Settings::P_HAUT, m + ImVec2(-br, -lg), m + ImVec2(br, -br)}, {Settings::P_BAS, m + ImVec2(-br, br), m + ImVec2(br, lg)},
            {Settings::P_GAUCHE, m + ImVec2(-lg, -br), m + ImVec2(-br, br)}, {Settings::P_DROITE, m + ImVec2(br, -br), m + ImVec2(lg, br)}};
        for (const auto& x : bras)
            if (x.e == choisie || appuye(x.e)) c.d->AddRectFilled(x.a, x.b, fond(x.e));
        c.d->AddPolyline(pts, 12, kVertFonce, ImDrawFlags_Closed, ep);
    }
    // boutons de façade
    for (int e : {(int)Settings::P_NORD, (int)Settings::P_EST, (int)Settings::P_SUD, (int)Settings::P_OUEST}) {
        const ImVec2 a = ancre(d.style, e), m = g.p(a.x, a.y);
        c.d->AddCircleFilled(m, kRayonFacade * k, fond(e));
        c.d->AddCircle(m, kRayonFacade * k, bord(e), 0, ep);
        symbole(c, d.style, e, m, kRayonFacade * k, encre(e));
    }
    // sticks : le chapeau suit le stick
    for (int cote = 0; cote < 2; cote++) {
        const int e = cote ? Settings::P_STICK_D : Settings::P_STICK_G;
        const ImVec2 q0 = cote ? q.stick_d : q.stick_g, m = g.p(q0.x, q0.y);
        const float x = cote ? d.rx : d.lx, y = cote ? d.ry : d.ly;
        c.d->AddCircleFilled(m, kRayonStick * k, opacite(kFond, 230));
        c.d->AddCircle(m, kRayonStick * k, bord(e), 0, ep);
        const ImVec2 t(m.x + x * 9 * k, m.y - y * 9 * k);
        c.d->AddCircleFilled(t, 17 * k, fond(e));
        c.d->AddCircle(t, 17 * k, e == choisie ? bord(e) : kVertPale, 0, ep);
    }
}

// hachures en biais dans le rectangle a-b, là où `dedans` est vrai
template <class F>
void hachures(Ctx& c, ImVec2 a, ImVec2 b, ImU32 col, F dedans) {
    const float s = c.s, ecart = 6 * s, pas = std::max(1.0f, 1.2f * s);
    for (float k = a.x + a.y; k < b.x + b.y; k += ecart) {
        float debut = 0;
        bool en = false;
        const float x0 = std::max(a.x, k - b.y), x1 = std::min(b.x, k - a.y);
        for (float x = x0;; x += pas) {
            const bool fin = x >= x1;
            const float xx = fin ? x1 : x;
            const bool d = !fin && dedans(ImVec2(xx, k - xx));
            if (d && !en) debut = xx, en = true;
            else if (!d && en) c.d->AddLine(ImVec2(debut, k - debut), ImVec2(xx, k - xx), col, std::max(1.0f, s * 0.8f)), en = false;
            if (fin) break;
        }
    }
}

// un cadre de tracé : ses coins marqués, son code et son nom au-dessus
void cadre(Ctx& c, ImVec2 a, ImVec2 b, const char* code, const std::string& nom, bool vif) {
    const float s = c.s, t = std::max(1.0f, s), lg = 12 * s;
    const ImU32 col = vif ? kVert : alpha(kVertFonce, 0.55f);
    c.d->AddRectFilled(a, b, opacite(kVert, vif ? 20 : 8));
    for (int i = 0; i < 4; i++) {
        const ImVec2 p(i & 1 ? b.x : a.x, i & 2 ? b.y : a.y);
        const float dx = i & 1 ? -lg : lg, dy = i & 2 ? -lg : lg;
        c.d->AddLine(p, ImVec2(p.x + dx, p.y), col, vif ? 2 * t : t);
        c.d->AddLine(p, ImVec2(p.x, p.y + dy), col, vif ? 2 * t : t);
    }
    texte_milieu(c, c.f.texte, 10 * s, a.x + 10 * s, a.y + 15 * s, vif ? kVertPale : kEteint, code);
    const float lg_code = taille_de(c.f.texte, 10 * s, code).x;
    const float place = b.x - a.x - lg_code - 28 * s;
    const float px = taille_qui_tient(c.f.gras, 14 * s, 8 * s, s, place, nom.c_str());
    texte_milieu(c, c.f.gras, px, a.x + 18 * s + lg_code, a.y + 15 * s, vif ? kBlanc : kGris, nom.c_str());
}

int pour_cent(float v) { return (int)std::lround(std::min(1.0f, std::fabs(v)) * 100); }

// ce que le jeu reçoit du stick (comme input.cpp)
ImVec2 recu(const Sticks& d, int i) {
    if (d.reponse[i] == stick::R_ORIGINE) {
        const float dz = d.interieure[i] / 100.0f;
        return ImVec2(std::fabs(d.x[i]) < dz ? 0 : d.x[i], std::fabs(d.y[i]) < dz ? 0 : d.y[i]);
    }
    int32_t x = (int32_t)(d.x[i] * 32767), y = (int32_t)(d.y[i] * 32767);
    stick::appliquer(d.reponse[i], d.interieure[i], d.exterieure[i], d.points[i], x, y);
    return ImVec2(x / 32767.0f, y / 32767.0f);
}

void rond_du_stick(Ctx& c, ImVec2 m, float r, const Sticks& d, int i) {
    const float s = c.s, t = std::max(1.0f, s), dz = d.interieure[i] / 100.0f * r;
    const bool origine = d.reponse[i] == stick::R_ORIGINE;
    // zone ignorée : un disque, ou, d'origine, une croix (chaque axe a la sienne)
    auto dans = [&](ImVec2 p) {
        const float x = p.x - m.x, y = p.y - m.y;
        if (x * x + y * y > r * r) return false;
        return origine ? std::fabs(x) < dz || std::fabs(y) < dz : x * x + y * y < dz * dz;
    };
    hachures(c, m - ImVec2(r, r), m + ImVec2(r, r), alpha(kAmbre, 0.55f), dans);
    if (!origine) {
        c.d->AddCircle(m, dz, kAmbre, 0, t);
        const float re = d.exterieure[i] / 100.0f * r;
        for (int k = 0; k < 48; k += 2) {   // limite extérieure, en tirets
            c.d->PathArcTo(m, re, k * kPi / 24, (k + 1) * kPi / 24, 4);
            c.d->PathStroke(alpha(kAmbre, 0.8f), 0, t);
        }
    }
    c.d->AddCircle(m, r, kVertFonce, 0, 1.5f * t);
    c.d->AddLine(m - ImVec2(r, 0), m + ImVec2(r, 0), alpha(kVertFonce, 0.35f), t);
    c.d->AddLine(m - ImVec2(0, r), m + ImVec2(0, r), alpha(kVertFonce, 0.35f), t);
    for (int k = 0; k < 40; k++) {   // graduations
        const float a = k * kPi / 20, lg = (k % 5 ? 3 : 7) * s;
        const ImVec2 u(std::cos(a), std::sin(a));
        c.d->AddLine(m + u * (r + 3 * s), m + u * (r + 3 * s + lg), alpha(kVertFonce, 0.7f), t);
    }
    const ImVec2 cru(m.x + d.x[i] * r, m.y - d.y[i] * r), v = recu(d, i), jeu(m.x + v.x * r, m.y - v.y * r);
    c.d->AddLine(cru, jeu, alpha(kVert, 0.5f), t);
    c.d->AddCircleFilled(jeu, 6 * s, kVert);
    c.d->AddCircle(cru, 8 * s, kBlanc, 0, 1.5f * t);
}

void courbe(Ctx& c, ImVec2 a, ImVec2 b, const Sticks& d) {
    const int i = d.vu;
    const float s = c.s, t = std::max(1.0f, s), w = b.x - a.x, h = b.y - a.y;
    const float dz = d.interieure[i] / 100.0f, ext = d.exterieure[i] / 100.0f;
    const bool origine = d.reponse[i] == stick::R_ORIGINE;
    auto f = [&](float m) { return origine ? (m < dz ? 0.0f : m) : stick::sortie(d.reponse[i], m, dz, ext, d.points[i]); };
    auto point = [&](float m, float v) { return ImVec2(a.x + m * w, b.y - v * h); };
    hachures(c, a, ImVec2(a.x + dz * w, b.y), alpha(kAmbre, 0.55f), [](ImVec2) { return true; });
    c.d->AddLine(point(dz, 0), point(dz, 1), kAmbre, t);
    if (!origine && ext < 1) {
        hachures(c, point(ext, 1), b, alpha(kAmbre, 0.28f), [](ImVec2) { return true; });
        c.d->AddLine(point(ext, 0), point(ext, 1), alpha(kAmbre, 0.8f), t);
    }
    for (int k = 0; k <= 4; k++) {
        c.d->AddLine(point(k / 4.0f, 0), point(k / 4.0f, 1), alpha(kVertFonce, 0.22f), t);
        c.d->AddLine(point(0, k / 4.0f), point(1, k / 4.0f), alpha(kVertFonce, 0.22f), t);
    }
    for (float x = a.x + dz * w + 5 * s; x < b.x; x += 5 * s)   // sous la courbe
        c.d->AddLine(ImVec2(x, b.y), ImVec2(x, b.y - f((x - a.x) / w) * h), alpha(kVert, 0.2f), t);
    c.d->PathLineTo(point(0, 0));
    c.d->PathLineTo(point(dz, 0));
    for (int k = 0; k <= 64; k++) {
        const float m = dz + (1 - dz) * k / 64.0f;
        c.d->PathLineTo(point(m, f(std::max(m, dz + 0.0001f))));
    }
    c.d->PathStroke(kVert, 0, 2 * t);
    c.d->AddRect(a, b, kVertFonce, 0, 0, t);
    if (d.reponse[i] == stick::R_MESURE)   // les trois points du joueur
        for (int k = 0; k < stick::NB_POINTS; k++) {
            const ImVec2 p = point(dz + (ext - dz) * (k + 1) * 0.25f, d.points[i][k] / 100.0f);
            const float r = (d.point_choisi == k ? 7 : 5) * s;
            const ImVec2 coin(r, r);
            c.d->AddRectFilled(p - coin, p + coin, d.point_choisi == k ? kAmbre : kEncre);
            c.d->AddRect(p - coin, p + coin, kAmbre, 0, 0, 1.5f * t);
        }
    for (int k = 0; k <= 20; k++)   // règle
        c.d->AddLine(ImVec2(a.x + w * k / 20.0f, b.y + 3 * s), ImVec2(a.x + w * k / 20.0f, b.y + (k % 5 ? 6 : 9) * s), alpha(kVertFonce, 0.7f), t);
    const float m = std::min(1.0f, std::hypot(d.x[i], d.y[i]));
    if (m > 0.01f) {
        c.d->AddLine(point(m, 0), point(m, 1), alpha(kBlanc, 0.35f), t);
        c.d->AddCircleFilled(point(m, f(m)), 5 * s, kBlanc);
    }
}

}  // namespace

void dessiner_sticks(Ctx& c, ImVec2 a, ImVec2 b, const Sticks& d, std::vector<Zone>& zones) {
    const float s = c.s, marge = 12 * s, w = (b.x - a.x - 4 * marge) / 3;
    const float ya = a.y + 10 * s, yb = b.y - 4 * s;
    const float cote = std::max(20 * s, std::min(w - 32 * s, yb - ya - 68 * s));
    for (int k = 0; k < 3; k++) {
        const ImVec2 pa(a.x + marge + k * (w + marge), ya), pb(pa.x + w, yb);
        const float cx = (pa.x + pb.x) * 0.5f, haut = pa.y + 30 * s + (yb - pa.y - 60 * s - cote) * 0.5f;
        const float ybas = pb.y - 14 * s;
        char t[96];
        if (k < 2) {
            cadre(c, pa, pb, k ? "RS.02" : "LS.01", d.nom[k], d.vu == k);
            rond_du_stick(c, ImVec2(cx, haut + cote * 0.5f), cote * 0.5f - 10 * s, d, k);
            const ImVec2 v = recu(d, k);
            snprintf(t, sizeof t, "%d%%  →  %d%%", pour_cent(std::hypot(d.x[k], d.y[k])), pour_cent(std::hypot(v.x, v.y)));
            const float lg = taille_de(c.f.gras, 15 * s, t).x, lg2 = taille_de(c.f.texte, 11 * s, d.entree_sortie.c_str()).x;
            const float x = cx - (lg + 10 * s + lg2) * 0.5f;
            texte_milieu(c, c.f.gras, 15 * s, x, ybas, kTexte, t);
            texte_milieu(c, c.f.texte, 11 * s, x + lg + 10 * s, ybas, kEteint, d.entree_sortie.c_str());
            zones.push_back({pa, pb, Z_STICK, k});
        } else {
            cadre(c, pa, pb, "RC.03", d.titre_reponse + "  ·  " + d.nom_reponse, false);
            const float g = cote - 14 * s;
            const ImVec2 ca(cx - g * 0.5f, haut + 4 * s), cb(cx + g * 0.5f, haut + 4 * s + g);
            courbe(c, ca, cb, d);
            if (d.reponse[d.vu] == stick::R_MESURE) zones.push_back({ca, cb, Z_COURBE, d.vu});
            snprintf(t, sizeof t, "%s", d.nom[d.vu].c_str());
            texte_milieu_centre(c, c.f.texte, 11 * s, cx, ybas, kEteint, t);
        }
    }
}

void dessiner_courbe(Ctx& c, ImVec2 a, ImVec2 b, const Sticks& d, std::vector<Zone>& zones) {
    const float s = c.s, marge = 12 * s, lg = (b.x - a.x - 3 * marge) / 3;
    const float ya = a.y + 10 * s, yb = b.y - 4 * s;
    const int i = d.vu;
    const ImVec2 sa(a.x + marge, ya), sb(sa.x + lg, yb), ca(sb.x + marge, ya), cb(b.x - marge, yb);
    char t[96];
    cadre(c, sa, sb, i ? "RS.02" : "LS.01", d.nom[i], false);
    const float cote = std::max(20 * s, std::min(lg - 32 * s, yb - ya - 68 * s));
    rond_du_stick(c, ImVec2((sa.x + sb.x) * 0.5f, (ya + yb) * 0.5f), cote * 0.5f - 10 * s, d, i);
    const ImVec2 v = recu(d, i);
    snprintf(t, sizeof t, "%d%%  →  %d%%   %s", pour_cent(std::hypot(d.x[i], d.y[i])), pour_cent(std::hypot(v.x, v.y)),
             d.entree_sortie.c_str());
    texte_milieu_centre(c, c.f.gras, 14 * s, (sa.x + sb.x) * 0.5f, yb - 14 * s, kTexte, t);
    cadre(c, ca, cb, "RC.03", d.titre_reponse + "  ·  " + d.nom_reponse, true);
    const float h = yb - ya - 56 * s, w = std::min(cb.x - ca.x - 48 * s, h * 1.7f), cx = (ca.x + cb.x) * 0.5f;
    const ImVec2 ga(cx - w * 0.5f, ya + 34 * s), gb(cx + w * 0.5f, ya + 34 * s + h);
    courbe(c, ga, gb, d);
    zones.push_back({ga, gb, Z_COURBE, i});
}

void dessiner_gachettes(Ctx& c, ImVec2 a, ImVec2 b, const Gachettes& d) {
    const float s = c.s, t = std::max(1.0f, s);
    const float w = std::min(260 * s, (b.x - a.x) * 0.36f), ecart = 40 * s;
    const float ya = a.y + 10 * s, yb = b.y - 6 * s;
    for (int i = 0; i < 2; i++) {
        const float x = (a.x + b.x) * 0.5f + (i ? ecart * 0.5f : -ecart * 0.5f - w);
        const ImVec2 pa(x, ya), pb(x + w, yb);
        const bool appuyee = d.course[i] * 100 > d.appui[i];
        cadre(c, pa, pb, i ? "TR.02" : "TL.01", d.nom[i], d.choisie == i);
        // la course, en segments : vide en haut, plein en bas
        const float hb = yb - ya - 70 * s, lb = 84 * s, y0 = ya + 32 * s;
        const ImVec2 ba((pa.x + pb.x - lb) * 0.5f, y0), bb(ba.x + lb, y0 + hb);
        constexpr int N = 25;
        for (int k = 0; k < N; k++) {
            const float v = (k + 0.5f) / N, y = bb.y - hb * (k + 1) / N;
            const bool plein = v <= d.course[i];
            c.d->AddRectFilled(ImVec2(ba.x, y + t), ImVec2(bb.x, y + hb / N - t),
                               plein ? (appuyee ? kVert : kVertFonce) : alpha(kVertFonce, 0.14f));
        }
        for (int k = 0; k <= 20; k++) {   // règle
            const float y = bb.y - hb * k / 20.0f;
            c.d->AddLine(ImVec2(ba.x - (k % 5 ? 7 : 11) * s, y), ImVec2(ba.x - 4 * s, y), alpha(kVertFonce, 0.7f), t);
        }
        // le point d'appui
        const float yp = bb.y - hb * d.appui[i] / 100.0f;
        c.d->AddLine(ImVec2(ba.x - 14 * s, yp), ImVec2(bb.x + 14 * s, yp), kAmbre, 2 * t);
        char txt[32];
        snprintf(txt, sizeof txt, "%d%%", d.appui[i]);
        texte_milieu(c, c.f.gras, 14 * s, bb.x + 20 * s, yp, kAmbre, txt);
        snprintf(txt, sizeof txt, "%d%%", pour_cent(d.course[i]));
        texte_milieu_droite(c, c.f.gras, 20 * s, ba.x - 18 * s, bb.y - 10 * s, kTexte, txt);
        // appuyée ?
        const float yv = pb.y - 18 * s;
        const float lv = taille_de(c.f.gras, 13 * s, d.appuyee.c_str()).x + 24 * s;
        const ImVec2 va((pa.x + pb.x - lv) * 0.5f, yv - 11 * s), vb(va.x + lv, yv + 11 * s);
        if (appuyee) c.d->AddRectFilled(va, vb, kVert, 2 * s);
        else c.d->AddRect(va, vb, alpha(kVertFonce, 0.45f), 2 * s, 0, t);
        texte_milieu_centre(c, c.f.gras, 13 * s, (va.x + vb.x) * 0.5f, yv, appuyee ? kEncre : kEteint, d.appuyee.c_str());
    }
}

std::string ecrit_sur_manette(int style, int e) {
    if (e >= Settings::P_SUD && e <= Settings::P_OUEST) {
        if (style == S_PLAYSTATION) return {};
        const bool n = style == S_NINTENDO;
        return e == Settings::P_NORD ? (n ? "X" : "Y") : e == Settings::P_EST ? (n ? "A" : "B") :
               e == Settings::P_OUEST ? (n ? "Y" : "X") : (n ? "B" : "A");
    }
    return nom_physique(style, e);
}

int entree_de_case(int style, int k) {
    if (k >= C_DROITE && k < C_DROITE + C_PAR_COTE) return kDroite[k - C_DROITE];
    if (k >= C_GAUCHE && k < C_GAUCHE + C_PAR_COTE) return kGauche[style == S_PLAYSTATION ? 0 : 1][k - C_GAUCHE];
    return Settings::P_AUCUNE;
}

void dessiner_disposition(Ctx& c, ImVec2 a, ImVec2 b, const Disposition& d, std::vector<Zone>& zones) {
    const float s = c.s, w = b.x - a.x, trait = std::max(1.0f, s);
    const float h_haut = 44 * s, h_bas = 40 * s;

    // ---- en haut : la manette dessinée (Auto, PlayStation, Xbox, Nintendo)
    {
        const bool choisi = d.choix == C_STYLE;
        const float ym = a.y + h_haut * 0.5f, px = 17 * s, fl = 16 * s;
        const float lg_nom = taille_de(c.f.texte, px, d.nom_style.c_str()).x;
        const float lg_val = taille_de(c.f.gras, px, d.choix_style.c_str()).x;
        const float total = lg_nom + 24 * s + fl + 8 * s + lg_val + 8 * s + fl;
        const float x = a.x + (w - total) * 0.5f;
        const ImVec2 za(x - 16 * s, a.y + 5 * s), zb(x + total + 16 * s, a.y + h_haut - 5 * s);
        c.d->AddRectFilled(za, zb, choisi ? kFondLigne : kRelief, 3 * s);
        c.d->AddRect(za, zb, choisi ? kVert : kTrait, 3 * s, 0, trait);
        texte_milieu(c, c.f.texte, px, x, ym, kGris, d.nom_style.c_str());
        const float xf = x + lg_nom + 24 * s;
        triangle(c, ImVec2(xf + fl * 0.5f, ym), 9 * s, 0, choisi ? kVert : kGris);
        texte_milieu(c, c.f.gras, px, xf + fl + 8 * s, ym, choisi ? kVert : kBlanc, d.choix_style.c_str());
        triangle(c, ImVec2(xf + fl + 8 * s + lg_val + 8 * s + fl * 0.5f, ym), 9 * s, 1, choisi ? kVert : kGris);
        zones.push_back({za, zb, Z_CASE, C_STYLE});
        zones.push_back({ImVec2(za.x, za.y), ImVec2(xf + fl + 8 * s + lg_val * 0.5f, zb.y), Z_CASE_GAUCHE, C_STYLE});
        zones.push_back({ImVec2(xf + fl + 8 * s + lg_val * 0.5f, za.y), zb, Z_CASE_DROITE, C_STYLE});
    }

    // ---- la manette et ses étiquettes
    const float y0 = a.y + h_haut, y1 = b.y - h_bas, rangee = (y1 - y0) / C_PAR_COTE;
    const float lg_etiq = std::min(206 * s, w * 0.235f), marge = 14 * s;
    const float libre = w - 2 * (lg_etiq + marge) - 44 * s;
    const float k = std::max(0.2f, std::min({libre / 404.0f, (y1 - y0) / 296.0f, 1.2f * s}));
    const Plan g{ImVec2(a.x + w * 0.5f, (y0 + y1) * 0.5f - 3 * k), k};
    const int choisie = !d.essai && d.choix >= C_GAUCHE && d.choix < C_REMETTRE ? entree_de_case(d.style, d.choix) : -1;
    manette_dessinee(c, g, d, choisie);

    for (int cote = 0; cote < 2; cote++) {
        for (int n = 0; n < C_PAR_COTE; n++) {
            const int cs = (cote ? C_DROITE : C_GAUCHE) + n;
            const int e = entree_de_case(d.style, cs);
            const bool choisi = d.choix == cs, appuye = (d.appuyes >> e & 1) != 0;
            const float ym = y0 + rangee * (n + 0.5f), hh = std::min(rangee - 6 * s, 34 * s);
            const float x0 = cote ? b.x - marge - lg_etiq : a.x + marge, x1 = x0 + lg_etiq;
            const ImVec2 za(x0, ym - hh * 0.5f), zb(x1, ym + hh * 0.5f);
            const ImU32 vif = d.attente && choisi ? kAmbre : kVert;
            if (choisi) c.d->AddRectFilled(za, zb, d.attente ? opacite(kAmbre, 30) : opacite(kVert, 40), 3 * s);
            c.d->AddRectFilled(ImVec2(x0, zb.y - trait), zb, choisi ? vif : alpha(kVertFonce, 0.4f));

            // trait vers le bouton : de l'étiquette, tout droit puis en biais
            ImVec2 an = ancre(d.style, e);
            if (e >= Settings::P_SUD && e <= Settings::P_NORD) an.x += kRayonFacade;
            const ImVec2 p = g.p(an.x, an.y);
            const ImVec2 dep(cote ? x0 - 2 * s : x1 + 2 * s, ym);
            const ImVec2 coude(dep.x + (cote ? -14 * s : 14 * s), ym);
            const ImU32 col_trait = choisi ? vif : appuye ? alpha(kVert, 0.8f) : alpha(kVert, 0.26f);
            const float ep = choisi || appuye ? 1.6f * trait : trait;
            c.d->AddLine(dep, coude, col_trait, ep);
            c.d->AddLine(coude, p, col_trait, ep);
            c.d->AddCircleFilled(p, (choisi ? 3.2f : 2.2f) * s, choisi ? kBlanc : alpha(kVert, 0.75f));

            // la pastille côté manette, ce qu'elle envoie côté bord
            const float lg_p = 54 * s, h_p = std::min(24 * s, hh - 6 * s);
            const ImVec2 mp(cote ? x0 + 6 * s + lg_p * 0.5f : x1 - 6 * s - lg_p * 0.5f, ym);
            pastille(c, d.style, e, mp, lg_p, h_p, choisi ? vif : appuye ? kVert : kVertFonce, appuye || choisi ? kBlanc : kVertPale,
                     appuye ? alpha(kVert, 0.4f) : opacite(kFond, 240));

            const std::string& v = d.envoie[cs - C_GAUCHE];
            // en grand ce que fait le bouton, et le bouton de la Switch en petit ; sans action connue, le bouton en grand
            const std::string& ac = d.action[cs - C_GAUCHE];
            // (croix : « D-pad ↑ » se suffit, et l'action garde sa taille)
            const std::string sw = ac.empty() ? std::string("SWITCH") : v.size() > 3 ? v : "SWITCH " + v;
            const char* t = d.attente && choisi ? "…" : v.empty() ? "—" : ac.empty() ? v.c_str() : ac.c_str();
            const float petit = 11 * s;
            const float lg_sw = taille_de(c.f.texte, petit, sw.c_str()).x;
            const float place = lg_etiq - lg_p - 24 * s - lg_sw;
            const float gros = taille_qui_tient(c.f.gras, 18 * s, 9 * s, s, place, t);
            const float lg_t = taille_de(c.f.gras, gros, t).x;
            const float xt = cote ? mp.x + lg_p * 0.5f + 10 * s : mp.x - lg_p * 0.5f - 10 * s - lg_sw - 6 * s - lg_t;
            // à droite, l'action touche la pastille comme à gauche : le bouton de la Switch passe après elle
            const bool apres = cote && !ac.empty();
            const float x_sw = apres ? xt + lg_t + 7 * s : xt;
            const float x_t = v.empty() ? (cote ? xt : mp.x - lg_p * 0.5f - 10 * s - lg_t) : apres ? xt : xt + lg_sw + 6 * s;
            if (!v.empty()) texte_milieu(c, c.f.texte, petit, x_sw, ym + 1.5f * s, choisi ? kVertPale : kEteint, sw.c_str());
            texte_milieu(c, c.f.gras, gros, x_t, ym, d.attente && choisi ? kAmbre : v.empty() ? kEteint : choisi ? kBlanc : kTexte, t);
            zones.push_back({za, zb, Z_CASE, cs});
        }
    }

    // ---- en bas : les autres entrées, l'essai de la manette, la remise par défaut
    if (d.essai) {   // pendant l'essai : comment en sortir, et la part du maintien déjà faite
        const float ym = b.y - h_bas * 0.5f, px = 15 * s;
        const float lg = taille_de(c.f.gras, px, d.essai_sortie.c_str()).x + 40 * s;
        const ImVec2 za(a.x + (w - lg) * 0.5f, ym - 14 * s), zb(za.x + lg, ym + 14 * s);
        c.d->AddRectFilled(za, zb, opacite(kAmbre, 30), 3 * s);
        if (d.sortie > 0) c.d->AddRectFilled(za, ImVec2(za.x + lg * std::min(1.0f, d.sortie), zb.y), opacite(kAmbre, 110), 3 * s);
        c.d->AddRect(za, zb, kAmbre, 3 * s, 0, trait);
        texte_milieu_centre(c, c.f.gras, px, (za.x + zb.x) * 0.5f, ym, kBlanc, d.essai_sortie.c_str());
    } else {
        const float ym = b.y - h_bas * 0.5f, px = 15 * s, entre = 10 * s;
        const float lg_e = taille_de(c.f.gras, px, d.essayer.c_str()).x + 32 * s;
        const float lg_r = taille_de(c.f.gras, px, d.remettre.c_str()).x + 32 * s;
        float x = a.x + (w - lg_e - entre - lg_r) * 0.5f;
        const float gauche = x;
        for (int k : {C_ESSAI, C_REMETTRE}) {
            const bool choisi = d.choix == k;
            const float lg = k == C_ESSAI ? lg_e : lg_r;
            const ImVec2 za(x, ym - 14 * s), zb(x + lg, ym + 14 * s);
            c.d->AddRectFilled(za, zb, choisi ? kVert : kRelief, 3 * s);
            c.d->AddRect(za, zb, choisi ? kVert : kTrait, 3 * s, 0, trait);
            texte_milieu_centre(c, c.f.gras, px, (za.x + zb.x) * 0.5f, ym, choisi ? kEncre : kVertPale,
                                (k == C_ESSAI ? d.essayer : d.remettre).c_str());
            zones.push_back({za, zb, Z_CASE, k});
            x += lg + entre;
        }
        if (!d.aussi.empty()) {
            const float place = gauche - a.x - 2 * marge;
            const float apx = taille_qui_tient(c.f.texte, 13 * s, 8 * s, s, place, d.aussi.c_str());
            texte_milieu(c, c.f.texte, apx, a.x + marge, ym, kAmbre, d.aussi.c_str());
        }
    }
}


// ---------------------------------------------------------------- clavier · souris
namespace {

struct Cap {
    int code;
    float w;
};
// le clavier par rangées, en largeurs de touche (QWERTY par position : les noms viennent du clavier du joueur)
constexpr Cap kRangee0[] = {{0x29, 1}, {0x02, 1}, {0x03, 1}, {0x04, 1}, {0x05, 1}, {0x06, 1}, {0x07, 1}, {0x08, 1},
                            {0x09, 1}, {0x0A, 1}, {0x0B, 1}, {0x0C, 1}, {0x0D, 1}, {0x0E, 2}};
constexpr Cap kRangee1[] = {{0x0F, 1.5f}, {0x10, 1}, {0x11, 1}, {0x12, 1}, {0x13, 1}, {0x14, 1}, {0x15, 1}, {0x16, 1},
                            {0x17, 1},    {0x18, 1}, {0x19, 1}, {0x1A, 1}, {0x1B, 1}, {0x2B, 1.5f}};
constexpr Cap kRangee2[] = {{0x3A, 1.75f}, {0x1E, 1}, {0x1F, 1}, {0x20, 1}, {0x21, 1}, {0x22, 1}, {0x23, 1},
                            {0x24, 1},     {0x25, 1}, {0x26, 1}, {0x27, 1}, {0x28, 1}, {0x1C, 2.25f}};
constexpr Cap kRangee3[] = {{0x2A, 2.25f}, {0x2C, 1}, {0x2D, 1}, {0x2E, 1}, {0x2F, 1}, {0x30, 1}, {0x31, 1},
                            {0x32, 1},     {0x33, 1}, {0x34, 1}, {0x35, 1}, {0x36, 2.75f}};
constexpr Cap kRangee4[] = {{0x1D, 1.5f}, {0x38, 1.5f}, {0x39, 9}, {0xE038, 1.5f}, {0xE01D, 1.5f}};
// flèches : x en largeurs de touche depuis la gauche, rangée
struct Fleche {
    int code;
    float x;
    int rangee;
};
constexpr Fleche kFleches[] = {{0xE048, 16.5f, 3}, {0xE04B, 15.5f, 4}, {0xE050, 16.5f, 4}, {0xE04D, 17.5f, 4}};
constexpr float kLargeur = 18.5f, kRangees = 5;

void chaque_touche(void (*f)(void*, int, ImVec2, ImVec2, float), void* ctx, ImVec2 o, float u) {
    const Cap* const rangs[5] = {kRangee0, kRangee1, kRangee2, kRangee3, kRangee4};
    const int nb[5] = {(int)(sizeof kRangee0 / sizeof(Cap)), (int)(sizeof kRangee1 / sizeof(Cap)),
                       (int)(sizeof kRangee2 / sizeof(Cap)), (int)(sizeof kRangee3 / sizeof(Cap)),
                       (int)(sizeof kRangee4 / sizeof(Cap))};
    for (int r = 0; r < 5; r++) {
        float x = 0;
        for (int i = 0; i < nb[r]; i++) {
            const Cap& k = rangs[r][i];
            f(ctx, k.code, ImVec2(o.x + x * u, o.y + r * u), ImVec2(o.x + (x + k.w) * u, o.y + (r + 1) * u), k.w);
            x += k.w;
        }
    }
    for (const Fleche& k : kFleches)
        f(ctx, k.code, ImVec2(o.x + k.x * u, o.y + k.rangee * u), ImVec2(o.x + (k.x + 1) * u, o.y + (k.rangee + 1) * u), 1);
}

// un texte sur une ou deux lignes (coupé au premier espace) centré dans une touche
void texte_de_touche(Ctx& c, ImFont* font, float px, float min_px, ImVec2 a, ImVec2 b, float y_haut, ImU32 col, const std::string& t) {
    const float s = c.s, place = b.x - a.x - 6 * s, cx = (a.x + b.x) * 0.5f;
    const size_t sp = t.find(' ');
    const float h = b.y - y_haut;
    if (taille_de(font, px, t.c_str()).x <= place || sp == std::string::npos) {
        const float p = taille_qui_tient(font, px, min_px, 0.5f * s, place, t.c_str());
        texte_milieu_centre(c, font, p, cx, y_haut + h * 0.5f, col, t.c_str());
        return;
    }
    const std::string l1 = t.substr(0, sp), l2 = t.substr(sp + 1);
    const float p = std::min({taille_qui_tient(font, px, min_px, 0.5f * s, place, l1.c_str()),
                              taille_qui_tient(font, px, min_px, 0.5f * s, place, l2.c_str()), h / 2.5f});
    texte_milieu_centre(c, font, p, cx, y_haut + h * 0.5f - p * 0.58f, col, l1.c_str());
    texte_milieu_centre(c, font, p, cx, y_haut + h * 0.5f + p * 0.58f, col, l2.c_str());
}

struct DessinTouche {
    Ctx* c;
    const ClavierSouris* d;
    float u;
    std::vector<int> vues;   // codes dessinés
};

void une_touche(void* p, int code, ImVec2 a, ImVec2 b, float) {
    DessinTouche& t = *(DessinTouche*)p;
    Ctx& c = *t.c;
    const float s = c.s, th = std::max(1.0f, s), g = t.u * 0.05f;
    a += ImVec2(g, g), b -= ImVec2(g, g);
    t.vues.push_back(code);
    const ClavierSouris::Touche* k = nullptr;
    for (const auto& x : t.d->touches)
        if (x.code == code) k = &x;
    std::string nom;
    for (const auto& n : t.d->noms)
        if (n.first == code) nom = n.second;
    const float r = t.u * 0.12f;
    if (!k || k->fait.empty()) {
        c.d->AddRectFilled(a, b, alpha(kVertFonce, 0.10f), r);
        c.d->AddRect(a, b, alpha(kVertFonce, 0.45f), r, 0, th);
        const float place = b.x - a.x - 6 * s;
        const float px = taille_qui_tient(c.f.texte, t.u * 0.36f, 7 * s, 0.5f * s, place, nom.c_str());
        texte_milieu_centre(c, c.f.texte, px, (a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, kEteint, nom.c_str());
        return;
    }
    bool bouton = false;
    for (const auto& e : k->fait) bouton |= e.groupe == 0;
    // les touches qui font un bouton de la Switch sont pleines, celles qui dirigent (stick, croix) sont cernées
    if (bouton) c.d->AddRectFilled(a, b, kVert, r);
    else {
        c.d->AddRectFilled(a, b, opacite(kVert, 46), r);
        c.d->AddRect(a, b, kVert, r, 0, 2 * th);
    }
    const ImU32 encre = bouton ? kEncre : kVertPale;
    // son nom en petit, en haut à gauche
    const float npx = std::min(t.u * 0.26f, 9 * s);
    const std::string pre = k->fait[0].modif + nom;
    const float npx2 = taille_qui_tient(c.f.code, npx, 5 * s, 0.5f * s, b.x - a.x - 6 * s, pre.c_str());
    texte(c, c.f.code, npx2, ImVec2(a.x + 4 * s, a.y + 2 * s), alpha(encre, 0.75f), pre.c_str());
    const float y0 = a.y + npx + 2 * s;
    const auto& e = k->fait[0];
    std::string txt;
    if (e.groupe == 0) txt = e.action.empty() ? e.pad : e.action;
    else txt = e.pad;
    if (k->fait.size() > 1) txt += " +";
    if (e.groupe != 0 && e.direction >= 0) {   // une flèche et le stick ou la croix
        const float tri = t.u * 0.30f, place = b.x - a.x - tri - 10 * s;
        const float px = taille_qui_tient(c.f.gras, std::min(t.u * 0.34f, 13 * s), 6 * s, 0.5f * s, place, txt.c_str());
        const float lg = tri + 3 * s + taille_de(c.f.gras, px, txt.c_str()).x, x0 = (a.x + b.x - lg) * 0.5f;
        const float ym = y0 + (b.y - y0) * 0.5f;
        triangle(c, ImVec2(x0 + tri * 0.5f, ym), tri, e.direction, encre);
        texte_milieu(c, c.f.gras, px, x0 + tri + 3 * s, ym, encre, txt.c_str());
    } else {
        texte_de_touche(c, c.f.gras, std::min(t.u * 0.40f, 15 * s), 7 * s, a, b, y0, encre, txt);
    }
    if (e.implicite) c.d->AddRect(a + ImVec2(2 * s, 2 * s), b - ImVec2(2 * s, 2 * s), alpha(encre, 0.5f), r, 0, th);
}

// la souris : son corps, ses parties allumées, des repères à gauche et à droite
void dessiner_souris(Ctx& c, ImVec2 a, ImVec2 b, const ClavierSouris& d) {
    const float s = c.s, t = std::max(1.0f, s);
    const float w = b.x - a.x, haut = b.y - a.y;
    const float hm = std::min(haut - 96 * s, 128 * s);
    const float wm = hm * 0.62f;
    const ImVec2 m((a.x + b.x) * 0.5f, a.y + 36 * s + (haut - 70 * s - hm) * 0.5f);
    const ImVec2 ma(m.x - wm * 0.5f, m.y), mb(m.x + wm * 0.5f, m.y + hm);
    const float r = wm * 0.45f;
    auto allume = [&](int i) { return d.souris_active && !d.souris[i].pad.empty(); };
    const ImU32 trait = alpha(kVertFonce, 0.8f);
    // corps
    c.d->AddRectFilled(ma, mb, alpha(kVertFonce, 0.12f), r, ImDrawFlags_RoundCornersTop | ImDrawFlags_RoundCornersBottom);
    // gauche et droit : la moitié haute, de part et d'autre de la fente
    const float yb = ma.y + hm * 0.42f;
    const ImVec2 gl_a(ma.x, ma.y), gl_b(m.x - 3 * s, yb), dr_a(m.x + 3 * s, ma.y), dr_b(mb.x, yb);
    c.d->AddRectFilled(gl_a, gl_b, allume(0) ? kVert : alpha(kVertFonce, 0.18f), r, ImDrawFlags_RoundCornersTopLeft);
    c.d->AddRectFilled(dr_a, dr_b, allume(1) ? kVert : alpha(kVertFonce, 0.18f), r, ImDrawFlags_RoundCornersTopRight);
    c.d->AddRect(ma, mb, trait, r, 0, 2 * t);
    c.d->AddLine(ImVec2(ma.x, yb), ImVec2(mb.x, yb), trait, t);
    // molette : trois zones superposées (haut, clic, bas)
    const float mw = wm * 0.13f, mh = hm * 0.23f, my = ma.y + hm * 0.07f;
    const float hz = mh / 3;
    for (int k = 0; k < 3; k++) {
        const int i = k == 0 ? 5 : k == 1 ? 2 : 6;
        const ImVec2 za(m.x - mw, my + k * hz), zb(m.x + mw, my + (k + 1) * hz);
        c.d->AddRectFilled(za, zb, allume(i) ? kVert : alpha(kVertFonce, 0.35f), mw * 0.5f);
    }
    c.d->AddRect(ImVec2(m.x - mw, my), ImVec2(m.x + mw, my + mh), trait, mw * 0.5f, 0, t);
    // boutons du côté : arrière (en bas) et avant (en haut), sur le bord gauche
    const float sw = wm * 0.10f, sh = hm * 0.11f;
    const ImVec2 av_a(ma.x - sw * 0.6f, ma.y + hm * 0.50f), av_b(ma.x + sw * 0.5f, av_a.y + sh);
    const ImVec2 ar_a(ma.x - sw * 0.6f, ma.y + hm * 0.65f), ar_b(ma.x + sw * 0.5f, ar_a.y + sh);
    c.d->AddRectFilled(av_a, av_b, allume(4) ? kVert : alpha(kVertFonce, 0.35f), 2 * s);
    c.d->AddRectFilled(ar_a, ar_b, allume(3) ? kVert : alpha(kVertFonce, 0.35f), 2 * s);
    c.d->AddRect(av_a, av_b, trait, 2 * s, 0, t);
    c.d->AddRect(ar_a, ar_b, trait, 2 * s, 0, t);

    // les repères : à gauche gauche, avant, arrière ; à droite droit, molette haut, clic, molette bas
    struct Rep {
        int i;
        ImVec2 de;
        bool gauche;
    };
    const Rep reps[7] = {{0, ImVec2(gl_a.x + wm * 0.12f, ma.y + hm * 0.14f), true},
                         {4, ImVec2(av_a.x, (av_a.y + av_b.y) * 0.5f), true},
                         {3, ImVec2(ar_a.x, (ar_a.y + ar_b.y) * 0.5f), true},
                         {1, ImVec2(dr_b.x - wm * 0.12f, ma.y + hm * 0.14f), false},
                         {5, ImVec2(m.x + mw, my + hz * 0.5f), false},
                         {2, ImVec2(m.x + mw, my + hz * 1.5f), false},
                         {6, ImVec2(m.x + mw, my + hz * 2.5f), false}};
    const float lh = 40 * s, bas = b.y - 34 * s;
    int ng = 0, nd = 0;
    for (const Rep& p : reps) (p.gauche ? ng : nd)++;
    int kg = 0, kd = 0;
    const float h_g = std::min(lh, (bas - (a.y + 36 * s)) / std::max(1, ng)), h_d = std::min(lh, (bas - (a.y + 36 * s)) / std::max(1, nd));
    const float y_g = a.y + 36 * s + (bas - (a.y + 36 * s) - h_g * ng) * 0.5f;
    const float y_d = a.y + 36 * s + (bas - (a.y + 36 * s) - h_d * nd) * 0.5f;
    for (const Rep& p : reps) {
        const auto& so = d.souris[p.i];
        const bool g = p.gauche;
        const float hh = g ? h_g : h_d;
        const float y = (g ? y_g + kg++ * hh : y_d + kd++ * hh) + hh * 0.5f;
        const float xl = g ? a.x + 10 * s : b.x - 10 * s;           // bord du texte
        const float xc = g ? ma.x - wm * 0.16f : mb.x + wm * 0.16f;     // où le trait finit côté texte
        const ImU32 col = allume(p.i) ? kVert : alpha(kVertFonce, 0.5f);
        // trait : de la partie au coude, puis au texte
        const ImVec2 coude(xc, y);
        c.d->AddLine(p.de, coude, col, t);
        c.d->AddLine(coude, ImVec2(g ? xc - 10 * s : xc + 10 * s, y), col, t);
        c.d->AddCircleFilled(p.de, 2.5f * s, col);
        const float xt = g ? xc - 14 * s : xc + 14 * s;
        const float place = g ? xt - xl : xl - xt;
        const std::string tx = so.action.empty() ? (d.souris_active ? "—" : "") : so.action;
        const float p1 = taille_qui_tient(c.f.gras, 14 * s, 8 * s, 0.5f * s, place, tx.c_str());
        const float p2 = taille_qui_tient(c.f.texte, 10 * s, 7 * s, 0.5f * s, place, so.nom.c_str());
        const ImU32 c1 = allume(p.i) ? kBlanc : kEteint, c2 = kGris;
        if (g) {
            texte_milieu_droite(c, c.f.gras, p1, xt, y - 7 * s, c1, tx.c_str());
            texte_milieu_droite(c, c.f.texte, p2, xt, y + 8 * s, c2, so.nom.c_str());
        } else {
            texte_milieu(c, c.f.gras, p1, xt, y - 7 * s, c1, tx.c_str());
            texte_milieu(c, c.f.texte, p2, xt, y + 8 * s, c2, so.nom.c_str());
        }
    }
}

}  // namespace

std::vector<int> touches_du_dessin() {
    DessinTouche t{nullptr, nullptr, 1, {}};
    std::vector<int> v;
    const Cap* const rangs[5] = {kRangee0, kRangee1, kRangee2, kRangee3, kRangee4};
    const int nb[5] = {(int)(sizeof kRangee0 / sizeof(Cap)), (int)(sizeof kRangee1 / sizeof(Cap)),
                       (int)(sizeof kRangee2 / sizeof(Cap)), (int)(sizeof kRangee3 / sizeof(Cap)),
                       (int)(sizeof kRangee4 / sizeof(Cap))};
    for (int r = 0; r < 5; r++)
        for (int i = 0; i < nb[r]; i++) v.push_back(rangs[r][i].code);
    for (const Fleche& f : kFleches) v.push_back(f.code);
    return v;
}

void dessiner_clavier_souris(Ctx& c, ImVec2 a, ImVec2 b, const ClavierSouris& d) {
    const float s = c.s;
    const float marge = 10 * s, w = b.x - a.x;
    // le clavier à gauche, la souris à droite quand la page est assez large ; sinon la souris seule sous le clavier est
    // trop haute : on garde la rangée
    const float part = std::clamp(w * 0.34f, 260 * s, 440 * s);
    const ImVec2 ka(a.x + marge, a.y + 10 * s), kb(b.x - part - marge * 0.5f, b.y - 6 * s);
    const ImVec2 sa(kb.x + marge, ka.y), sb(b.x - marge, kb.y);
    cadre(c, ka, kb, "KB.05", d.titre_clavier, true);
    cadre(c, sa, sb, "MS.05", d.titre_souris, true);
    // le clavier
    const float ix = 16 * s, haut_titre = 34 * s, bas_notes = d.autres.empty() ? 12 * s : 30 * s;
    const float lw = kb.x - ka.x - 2 * ix, lh = kb.y - ka.y - haut_titre - bas_notes;
    const float u = std::floor(std::min(lw / kLargeur, lh / kRangees));
    const ImVec2 o(ka.x + ix + std::floor((lw - u * kLargeur) * 0.5f), ka.y + haut_titre + std::floor((lh - u * kRangees) * 0.5f));
    DessinTouche t{&c, &d, u, {}};
    chaque_touche(une_touche, &t, o, u);
    // les touches réglées qui ne sont pas sur le dessin
    if (!d.autres.empty())
        texte_milieu(c, c.f.texte, 12 * s, ka.x + ix, kb.y - 16 * s, kAmbre, d.autres.c_str());
    // la souris
    dessiner_souris(c, sa, sb, d);
    if (!d.mouvement.empty()) {
        const float place = sb.x - sa.x - 24 * s;
        const float px = taille_qui_tient(c.f.texte, 12 * s, 7 * s, 0.5f * s, place, d.mouvement.c_str());
        texte_milieu_centre(c, c.f.texte, px, (sa.x + sb.x) * 0.5f, sb.y - 18 * s, kGris, d.mouvement.c_str());
    }
}

}  // namespace controls
}  // namespace menu
}  // namespace hos
