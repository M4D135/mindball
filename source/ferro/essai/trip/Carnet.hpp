// Le journal de séance, branché sur le jeu (Journal.hpp dit ce qu'il retient). Inclus par Mac.mm.
// Seulement pour une vraie séance : LancementTrip.hpp l'ouvre, les photos, les poses et les mesures n'en ont pas. Le fil du jeu
// compte et copie ; la mise en forme et le disque sont sur un autre fil. TRIP_JOURNAL=0 : pas de journal.
//   ~/Library/Application Support/Ricochey Trip/journal/seance-AAAAMMJJ-HHMMSS.txt, les cinquante dernières.
#pragma once
#import <Cocoa/Cocoa.h>
#include "Journal.hpp"
#include "Solidite.hpp"
#include <atomic>
#include <memory>
#include <sys/sysctl.h>
#include <unistd.h>

extern const char* const kCommitTrip;

namespace journal {

inline std::string heure(const char* f) {
    const time_t t = time(nullptr); tm l{}; localtime_r(&t, &l);
    char b[64]; std::strftime(b, sizeof b, f, &l); return b;
}
inline std::string lireSysteme(const char* nom) {
    char b[256]{}; size_t n = sizeof b - 1;
    return sysctlbyname(nom, b, &n, nullptr, 0) == 0 ? std::string(b) : std::string();
}
inline double agePropre() { // s : depuis le départ de ce processus
    int m[4]{CTL_KERN, KERN_PROC, KERN_PROC_PID, getpid()}; kinfo_proc p{}; size_t n = sizeof p; timeval ici{};
    if (sysctl(m, 4, &p, &n, nullptr, 0) || gettimeofday(&ici, nullptr)) return 0.;
    const auto& d = p.kp_proc.p_starttime;
    return std::max(0., double(ici.tv_sec - d.tv_sec) + 1e-6 * double(ici.tv_usec - d.tv_usec));
}

class Carnet {
public:
    Seance s;
    std::shared_ptr<imagetrip::Suivi> suivi;                 // dès que la vue du jeu existe
    double pireFil = 0; std::string fermeture;               // s passées sur le fil du jeu par la pire écriture ; ce qui a demandé la fin
    std::atomic<double> pireDisque{0}; std::atomic<unsigned> ecritures{0}, refus{0};

    explicit Carnet(double t) : s(t) {
        file_ = dispatch_queue_create("ricochey.trip.journal", dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL, QOS_CLASS_UTILITY, 0));
        if (NSURL* u = [NSFileManager.defaultManager URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask].firstObject)
            dossier_ = std::filesystem::path(u.fileSystemRepresentation) / "Ricochey Trip" / "journal";
        nom_ = "seance-" + heure("%Y%m%d-%H%M%S") + ".txt";
        auto& h = s.tete;
        h.version = [[NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleShortVersionString"] description].UTF8String ?: "";
        h.commit = kCommitTrip; h.date = heure("%d/%m/%Y %H:%M:%S"); h.avant = agePropre();
        const auto v = NSProcessInfo.processInfo.operatingSystemVersion;
        h.systeme = std::to_string(v.majorVersion) + "." + std::to_string(v.minorVersion) + "." + std::to_string(v.patchVersion) + " (" + lireSysteme("kern.osversion") + ")";
        h.modele = lireSysteme("hw.model") + ", " + lireSysteme("machdep.cpu.brand_string") + ", " + std::to_string(NSProcessInfo.processInfo.physicalMemory >> 30) + " Go" +
            (NSProcessInfo.processInfo.lowPowerModeEnabled ? ", mode économie d'énergie" : "");
        h.souple = imagetrip::marcheImposee() < 0 ? "oui" : "non, marche imposée par une variable d'essai";
        const auto dossier = dossier_; const auto nom = nom_;
        ecrire(false);
        dispatch_async(file_, ^{ ranger(dossier, nom); });
        // Aussi pendant une alerte ou quand on tire la fenêtre (modes communs), et même si plus rien ne se dessine.
        montre_ = [NSTimer timerWithTimeInterval:10. repeats:YES block:^(NSTimer*) { if (auto& c = ici()) c->tic(); }];
        [NSRunLoop.mainRunLoop addTimer:montre_ forMode:NSRunLoopCommonModes];
    }
    static std::shared_ptr<Carnet>& ici() { static std::shared_ptr<Carnet> c; return c; }

    void decrire(NSWindow* f, NSView* vue, bool confort) { // au début du jeu, le plein écran installé
        auto& h = s.tete;
        if (NSScreen* e = f.screen ?: NSScreen.mainScreen) {
            const auto t = e.frame.size; const double k = e.backingScaleFactor;
            const auto id = CGDirectDisplayID([e.deviceDescription[@"NSScreenNumber"] unsignedIntValue]);
            h.ecran = fr("%.0f x %.0f pixels, %ld images par seconde, %s", t.width * k, t.height * k, long(e.maximumFramesPerSecond), CGDisplayIsBuiltin(id) ? "écran du Mac" : "écran externe");
        }
        const auto v = vue.bounds.size, x = [vue convertSizeToBacking:v];
        h.vue = fr("%.0f x %.0f points, %.0f x %.0f pixels", v.width, v.height, x.width, x.height);
        h.pleinEcran = f.styleMask & NSWindowStyleMaskFullScreen ? "oui" : "non";
        h.confort = confort ? "oui" : "non";
    }
    void tic() { const double t = CACurrentMediaTime(); relever(t); s.ligne(t, int(NSProcessInfo.processInfo.thermalState)); ecrire(false, t); }
    void ecrire(bool attendre, double debut = CACurrentMediaTime()) {
        if (fini_) return;
        s.avancer(debut); s.dateFin = heure("%d/%m/%Y %H:%M:%S");
        relever(debut);
        if (suivi) {
            const std::lock_guard g(suivi->verrou);
            s.montrees = suivi->montrees; s.suiteErreurs = suivi->pireSuite; s.erreursTextures = suivi->erreursTextures;
            s.sansHeure = suivi->cachee ? 0 : suivi->sansHeure;
            if (suivi->premiere > 0.) s.tete.premiere = suivi->premiere - s.t0;
            s.tete.horloge = suivi->cachee ? "calculée (fenêtre cachée d'un essai, macOS ne la donne pas)" : suivi->battement > 0. ? "calculée, l'écran ne la donne pas" : "donnée par l'écran";
        }
        const auto copie = std::make_shared<const Seance>(s);
        const auto dossier = dossier_; const auto nom = nom_;
        const auto ecriture = ^{
            const double d = CACurrentMediaTime();
            bool ok = false;
            try { ok = journal::ecrire(dossier, nom, copie->texte()); } catch (const std::exception&) {} // sans journal, le jeu continue
            ++(ok ? ecritures : refus);
            pireDisque = std::max(pireDisque.load(), CACurrentMediaTime() - d);
        };
        if (attendre) dispatch_sync(file_, ecriture); else dispatch_async(file_, ecriture);
        if (!attendre) pireFil = std::max(pireFil, CACurrentMediaTime() - debut);
    }
    void finir(const std::string& raison) { // une seule fois : la première raison reste
        if (fini_) return;
        const double t = CACurrentMediaTime();
        relever(t); s.ligne(t, int(NSProcessInfo.processInfo.thermalState)); s.fermee = raison;
        ecrire(true, t); fini_ = true; [montre_ invalidate];
    }

private:
    void relever(double t) { // les dernières erreurs de la carte, même si plus aucune image ne vient les dire
        if (!suivi) return;
        { const std::lock_guard g(suivi->verrou); s.erreurs = suivi->pannes.total(); }
        s.perdues(t, s.erreurs);
    }
    std::filesystem::path dossier_; std::string nom_;
    dispatch_queue_t file_; NSTimer* montre_ = nil;
    bool fini_ = false;
};
inline Carnet* carnet() { return Carnet::ici().get(); }

} // namespace journal
