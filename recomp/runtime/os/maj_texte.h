// Annonce d'une nouvelle version (maj_mac.mm) : lecture des numéros et des notes d'une release. Sans macOS ni réseau,
// pour s'essayer seul (recomp/verif/test_maj_texte.cpp). Les textes viennent du réseau : rien n'en est exécuté, et seuls
// des caractères que le menu sait écrire en sortent.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace maj {

// « 2026.12.08 » ou « 2026.12.08.2 » -> {année, mois, jour, rang} ; faux si autre chose
inline bool lire_version(const std::string& t, std::array<int, 4>* v) {
    *v = {0, 0, 0, 0};
    size_t i = 0;
    for (int n = 0; n < 4; n++) {
        int chiffres = 0, x = 0;
        while (i < t.size() && t[i] >= '0' && t[i] <= '9' && chiffres < 6) x = x * 10 + (t[i++] - '0'), chiffres++;
        if (!chiffres) return false;
        (*v)[n] = x;
        if (i == t.size()) return n >= 2;
        if (t[i++] != '.') return false;
    }
    return false;
}

// Étiquette d'une release du portage, « macos-2026.12.09 » : son numéro si elle est plus récente que `ici`, sinon vide.
// Toute autre étiquette (celles du projet d'origine, « v1.2.0 ») est ignorée.
inline std::string plus_recente(const std::string& etiquette, const std::string& ici) {
    static const char debut[] = "macos-";
    if (etiquette.compare(0, sizeof debut - 1, debut) != 0) return "";
    const std::string n = etiquette.substr(sizeof debut - 1);
    std::array<int, 4> a, b;
    if (!lire_version(n, &a) || !lire_version(ici, &b)) return "";
    return a > b ? n : "";
}

// Une ligne de notes en texte simple : sans gras ni code Markdown, « [texte](adresse) » réduit à son texte, et les
// caractères hors Latin-1 remplacés ou ôtés (la police du menu n'a pas tous les signes).
inline std::string en_clair(const std::string& l) {
    std::string r;
    for (size_t i = 0; i < l.size();) {
        const unsigned char c = l[i];
        if (c == '*' || c == '`') {
            i++;
        } else if (c == '[') {
            const size_t f = l.find("](", i), p = f == std::string::npos ? f : l.find(')', f);
            if (p == std::string::npos) r += '[', i++;
            else r += en_clair(l.substr(i + 1, f - i - 1)), i = p + 1;
        } else if (c < 0x80) {
            if (c >= 0x20) r += (char)c;
            else if (c == '\t') r += ' ';
            i++;
        } else {
            const int n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
            if (i + n > l.size()) break;
            uint32_t u = n == 1 ? 0 : c & (0x7F >> n);
            for (int k = 1; k < n; k++) u = u << 6 | (l[i + k] & 0x3F);
            if (u >= 0xA0 && u <= 0xFF) r.append(l, i, n);
            else if (u == 0x2013 || u == 0x2014) r += '-';
            else if (u == 0x2018 || u == 0x2019) r += '\'';
            else if (u == 0x201C || u == 0x201D) r += '"';
            else if (u == 0x2192) r += '>';
            else if (u == 0x2026) r += "...";
            i += n;
        }
    }
    return r;
}

// Les premiers points (« - … » ou « * … ») des notes d'une release, au plus `max`. Un point écrit sur plusieurs lignes
// est recollé. `reste` reçoit le nombre de points non montrés.
inline std::vector<std::string> points(const std::string& notes, size_t max, int* reste) {
    std::vector<std::string> tous;
    bool suite = false;   // la ligne précédente était un point : une ligne en retrait le continue
    for (size_t d = 0; d < notes.size() && d < 20000;) {
        size_t f = notes.find('\n', d);
        if (f == std::string::npos) f = notes.size();
        std::string l = notes.substr(d, f - d);
        d = f + 1;
        if (!l.empty() && l.back() == '\r') l.pop_back();
        const size_t p = l.find_first_not_of(" \t");
        if (p == std::string::npos) {
            suite = false;
            continue;
        }
        if ((l[p] == '-' || l[p] == '*') && p + 1 < l.size() && l[p + 1] == ' ') {
            const std::string t = en_clair(l.substr(p + 2));
            suite = !t.empty();
            if (suite) tous.push_back(t);
        } else if (suite && p > 0) {
            tous.back() += " " + en_clair(l.substr(p));
        } else {
            suite = false;
        }
    }
    *reste = tous.size() > max ? (int)(tous.size() - max) : 0;
    if (tous.size() > max) tous.resize(max);
    for (std::string& t : tous)
        if (t.size() > 200) {
            size_t n = 200;
            while (n && (t[n] & 0xC0) == 0x80) n--;   // pas au milieu d'un caractère
            t.resize(n);
        }
    return tous;
}

}  // namespace maj
