// Voir maj_mac.h. Une seule requête, vers l'API publique de GitHub : la dernière release du dépôt du portage. Rien n'est
// envoyé sur le joueur ni sur sa machine (session sans cookie ni cache, agent générique). Sans réseau, sans release ou
// avec une réponse inattendue, le jeu ne dit rien.
#import <AppKit/AppKit.h>

#include <cstdlib>
#include <mutex>

#include "maj_mac.h"
#include "maj_texte.h"
#include "version_mac.h"

namespace hos {
void logf(const char* tag, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
namespace maj_mac {
namespace {

NSString* const kDerniere = @"https://api.github.com/repos/DavidEscalante/SpaceAnimalsRecomp/releases/latest";
NSString* const kPages = @"https://github.com/DavidEscalante/SpaceAnimalsRecomp/releases/tag/macos-";
constexpr size_t kPoints = 4;

std::mutex g_mx;
bool g_connue = false;
Nouvelle g_nouvelle;

void lire(NSData* d) {
    if (!d || d.length > 1 << 20) return;
    id j = [NSJSONSerialization JSONObjectWithData:d options:0 error:nil];
    if (![j isKindOfClass:[NSDictionary class]]) return;
    id etiquette = j[@"tag_name"], notes = j[@"body"];
    if (![etiquette isKindOfClass:[NSString class]] || ![etiquette UTF8String]) return;
    const std::string v = maj::plus_recente([etiquette UTF8String], VERSION_MAC);
    if (v.empty()) {
        logf("maj", "no newer version (this one: %s)", VERSION_MAC);
        return;
    }
    Nouvelle n;
    n.version = v;
    if ([notes isKindOfClass:[NSString class]] && [notes UTF8String]) n.points = maj::points([notes UTF8String], kPoints, &n.reste);
    logf("maj", "newer version available: %s (this one: %s)", v.c_str(), VERSION_MAC);
    std::lock_guard<std::mutex> lk(g_mx);
    g_nouvelle = n;
    g_connue = true;
}

}  // namespace

void verifier() {
    static bool demandee = false;
    if (demandee) return;
    demandee = true;
    @autoreleasepool {
        const char* essai = getenv("RECOMP_UPDATE_URL");   // essais : un fichier « file:// » à la place de GitHub
        // les lancements sans joueur (relevé des shaders, essais) ne vont pas sur le réseau
        if (!essai && (getenv("RECOMP_WINDOW_HIDDEN") || getenv("RECOMP_KEY_SCRIPT") || getenv("RECOMP_AUTOPRESS"))) return;
        NSURL* url = [NSURL URLWithString:essai ? [NSString stringWithUTF8String:essai] : kDerniere];
        if (!url) return;
        NSURLSessionConfiguration* c = [NSURLSessionConfiguration ephemeralSessionConfiguration];
        c.timeoutIntervalForRequest = 10;
        c.timeoutIntervalForResource = 15;
        c.HTTPAdditionalHeaders = @{@"User-Agent" : @"SpaceAnimalsRecomp-macOS", @"Accept" : @"application/vnd.github+json"};
        NSURLSession* s = [NSURLSession sessionWithConfiguration:c];
        [[s dataTaskWithURL:url
            completionHandler:^(NSData* d, NSURLResponse* r, NSError* e) {
              const long code = [r isKindOfClass:[NSHTTPURLResponse class]] ? ((NSHTTPURLResponse*)r).statusCode : 200;
              if (e || code != 200) logf("maj", "new version check: no answer (%s %ld)", e ? "error" : "code", e ? (long)e.code : code);
              else lire(d);
            }] resume];
        [s finishTasksAndInvalidate];
    }
}

bool disponible(Nouvelle* n) {
    std::lock_guard<std::mutex> lk(g_mx);
    if (g_connue && n) *n = g_nouvelle;
    return g_connue;
}

void ouvrir_page() {
    Nouvelle n;
    if (!disponible(&n)) return;
    @autoreleasepool {
        // l'adresse est faite ici, d'un numéro vérifié (chiffres et points) : jamais celle que la réponse propose
        NSURL* url = [NSURL URLWithString:[kPages stringByAppendingString:[NSString stringWithUTF8String:n.version.c_str()]]];
        logf("maj", "opening the release page of %s", n.version.c_str());
        if (getenv("RECOMP_UPDATE_URL")) return;   // essais : pas de navigateur
        [[NSWorkspace sharedWorkspace] openURL:url];
    }
}

}  // namespace maj_mac
}  // namespace hos
