// Luminosité maximale qu'un écran annonce dans son EDID : bloc CTA-861 « HDR static metadata », « desired content max
// luminance » (nits = 50 · 2^(code / 32)). 0 : l'EDID ne le dit pas.
#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace hos {
inline int edid_pic_nits(const uint8_t* e, size_t n) {
    static const uint8_t entete[8] = {0, 255, 255, 255, 255, 255, 255, 0};
    if (!e || n < 128) return 0;
    for (int i = 0; i < 8; i++)
        if (e[i] != entete[i]) return 0;
    for (size_t bloc = 128; bloc + 128 <= n; bloc += 128) {
        const uint8_t* b = e + bloc;
        if (b[0] != 2) continue;   // extension CTA-861
        const size_t fin = b[2] <= 127 ? b[2] : 127;   // début des descripteurs : les blocs de données sont avant
        for (size_t i = 4; i < fin;) {
            const int genre = b[i] >> 5;
            const size_t lg = b[i] & 31;
            if (i + 1 + lg > fin) break;
            // genre 7 (étendu), étiquette 6 : EOTF, descripteurs, puis la luminance maximale (facultative)
            if (genre == 7 && lg >= 4 && b[i + 1] == 6 && b[i + 4])
                return (int)std::lround(50.0 * std::pow(2.0, b[i + 4] / 32.0));
            i += 1 + lg;
        }
    }
    return 0;
}
}  // namespace hos
