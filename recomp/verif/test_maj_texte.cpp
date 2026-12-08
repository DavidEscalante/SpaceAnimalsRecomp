// Essais de runtime/os/maj_texte.h : clang++ -std=c++17 -I recomp/runtime/os recomp/verif/test_maj_texte.cpp -o /tmp/t && /tmp/t
#include "maj_texte.h"
#include <cstdio>

static int rates = 0;
#define VERIFIE(c) \
    do { if (!(c)) printf("FAIL line %d: %s\n", __LINE__, #c), rates++; } while (0)

int main() {
    using namespace maj;
    VERIFIE(plus_recente("macos-2026.12.09", "2026.12.08") == "2026.12.09");
    VERIFIE(plus_recente("macos-2027.01.01", "2026.12.31") == "2027.01.01");
    VERIFIE(plus_recente("macos-2026.12.08.2", "2026.12.08") == "2026.12.08.2");
    VERIFIE(plus_recente("macos-2026.12.08.10", "2026.12.08.9") == "2026.12.08.10");
    VERIFIE(plus_recente("macos-2026.12.08", "2026.12.08").empty());      // la même
    VERIFIE(plus_recente("macos-2026.12.07", "2026.12.08").empty());      // plus ancienne
    VERIFIE(plus_recente("v1.3.0", "2026.12.08").empty());                // celles du projet d'origine
    VERIFIE(plus_recente("2027.01.01", "2026.12.08").empty());
    VERIFIE(plus_recente("macos-", "2026.12.08").empty());
    VERIFIE(plus_recente("macos-2027", "2026.12.08").empty());
    VERIFIE(plus_recente("macos-2027.01.01/../x", "2026.12.08").empty());
    VERIFIE(plus_recente("macos-2027.01.01?a=b", "2026.12.08").empty());
    VERIFIE(plus_recente("macos-2027.01.01.", "2026.12.08").empty());
    VERIFIE(plus_recente("macos-99999999999.1.1", "2026.12.08").empty());

    VERIFIE(en_clair("**HDR** with `hdr_contrast`") == "HDR with hdr_contrast");
    VERIFIE(en_clair("adapted from [#52](https://example.org/52) by x") == "adapted from #52 by x");
    VERIFIE(en_clair("3440×1440 – F1 → Game…") == "3440×1440 - F1 > Game...");
    VERIFIE(en_clair("ok \xF0\x9F\x98\x80!") == "ok !");
    VERIFIE(en_clair("[open") == "[open");

    int reste = -1;
    auto p = points("## 2026-12-09\r\n\r\n**Added**\r\n- one thing that\r\n  goes on\r\n- two\r\n\r\ntext\r\n- three\n* four\n- five\n- six\n", 4, &reste);
    VERIFIE(p.size() == 4 && reste == 2);
    VERIFIE(p.size() == 4 && p[0] == "one thing that goes on" && p[1] == "two" && p[2] == "three" && p[3] == "four");
    VERIFIE(points("", 4, &reste).empty() && reste == 0);
    VERIFIE(points("no list here\n", 4, &reste).empty());
    std::string long_ = "- ";
    for (int i = 0; i < 300; i++) long_ += "é";
    p = points(long_, 4, &reste);
    VERIFIE(p.size() == 1 && p[0].size() <= 200 && p[0].size() % 2 == 0);

    printf(rates ? "%d FAILED\n" : "all passed\n", rates);
    return rates != 0;
}
