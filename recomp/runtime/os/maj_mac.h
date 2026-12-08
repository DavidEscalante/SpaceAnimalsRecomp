// macOS : une version plus récente du portage a-t-elle été publiée ? (maj_mac.mm). Le jeu le demande une fois à GitHub
// au démarrage (réglage update_check) et le signale ; il ne télécharge ni n'installe rien.
#pragma once
#include <string>
#include <vector>

namespace hos {
namespace maj_mac {

struct Nouvelle {
    std::string version;               // « 2026.12.09 »
    std::vector<std::string> points;   // les premiers points des notes de la release
    int reste = 0;                     // et le nombre de ceux qui ne sont pas là
};

#ifdef __APPLE__
void verifier();               // pose la question, une seule fois par lancement, sans attendre la réponse
bool disponible(Nouvelle* n);  // vrai quand une version plus récente est connue
void ouvrir_page();            // la page de cette release dans le navigateur ; sans effet s'il n'y en a pas
#else   // ailleurs, le launcher du projet d'origine s'occupe des mises à jour
inline void verifier() {}
inline bool disponible(Nouvelle*) { return false; }
inline void ouvrir_page() {}
#endif

}  // namespace maj_mac
}  // namespace hos
