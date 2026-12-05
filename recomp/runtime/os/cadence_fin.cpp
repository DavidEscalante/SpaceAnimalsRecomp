// macOS : cadence du générique de fin (vol au couchant).
//
// Pendant cette séquence le moteur verrouille les étages « sim » et « out » (un pas de jeu par image, 30 par seconde)
// pour rester calé sur la musique, et compte sur le rafraîchissement de l'écran de la console pour les tenir. Ici rien
// ne le faisait : avec le sommeil imprécis de macOS, 27,7 pas par seconde (jeu à 92 % de sa vitesse, ~25 s de retard) ;
// avec le sommeil précis seul (plat_linux.h), 34 par seconde. Cette accroche ajoute l'attente manquante : au plus un
// pas par durée de pas tant que les deux étages sont verrouillés. Mesuré : 30,00 par seconde, vitesse 1,0000.
#include "hos.h"
#include "cadence_fin.h"

#ifdef __APPLE__
#include "plat_linux.h"
#include <chrono>

namespace hos {
namespace {
RecompFn g_sim = nullptr;
template <class T> T& champ(uint64_t b, uint64_t o) { return *(T*)(b + o); }

// pas de l'étage sim ; x0 = objet application du moteur
void sim_tenu(CPUState* ctx) {
    using horloge = std::chrono::steady_clock;
    static horloge::time_point suivant{};
    const uint64_t app = ctx->x[0];
    if (app && mem_valid(app, 0x1560) && champ<uint8_t>(app, 0x1550) && champ<uint8_t>(app, 0x1551)) {
        const float pas = champ<float>(app, 0x147c);   // durée d'un pas, secondes
        if (pas > 0.002f && pas < 0.1f) {
            const auto p = std::chrono::duration_cast<horloge::duration>(std::chrono::duration<double>(pas));
            const auto now = horloge::now();
            suivant += p;
            // premier pas verrouillé, ou retard de plus d'un pas : on repart de maintenant (pas de rattrapage en rafale)
            if (suivant < now - p || suivant > now + p) suivant = now;
            if (suivant > now)
                plat_sleep_ns(std::chrono::duration_cast<std::chrono::nanoseconds>(suivant - now).count());
        }
    }
    g_sim(ctx);
}
}  // namespace

void cadence_fin_register(uint64_t base) {
    uint64_t a = base + 0xb545b40;   // pas de l'étage sim (jeu v1.1 « 131072 »)
    for (const auto& e : rt_dispatch_table())
        if (e.first == a) g_sim = e.second;
    if (!g_sim) {
        HLOG("hle", "end-credits pacing: sim tick not found, not installed");
        return;
    }
    RecompFn f = sim_tenu;
    rt_register_functions(&a, &f, 1);
}
}  // namespace hos
#else
namespace hos {
void cadence_fin_register(uint64_t) {}
}  // namespace hos
#endif
