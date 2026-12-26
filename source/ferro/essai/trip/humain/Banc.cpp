// Banc « main humaine » : des robots qui jouent comme des personnes
// (PiloteHumain.hpp) dans la simulation d'origine (heritage/moteur), avec la
// règle de Trip.hpp. Aucune image, aucun son, aucune fenêtre.
//
// Construire et lancer : bash essai/trip/humain/banc.sh <dossier-de-sortie>
//   sans rien        : le rapport complet (moins d'une minute)
//   essai --temps 5 --vitre 250 --angle .7 …  : un réglage donné à la main
//   leviers          : aller-retour × vitre × angle, pour les huit profils
//
// Ce que le banc ajoute autour de la simulation, parce que le jeu des trips
// n'est pas encore écrit (à refaire pareil dans le jeu, ou les chiffres ne
// tiennent plus) :
//   - la vitesse de la boule en profondeur est imposée : vitesse × facteurBoule() ;
//     en Dub le temps ralentit, donc la vitesse de côté suit le même facteur ;
//   - « angle » multiplie la vitesse de côté que la vitre donne à la boule ;
//   - la taille de la vitre passe par PaddleBonusScale, comme les bonus du jeu ;
//   - un mur plein renvoie la boule à « fond » cm (règle des obstacles du jeu) ;
//   - les vitres jumelles de Prisme sont le miroir de la vraie, par rapport au
//     centre du couloir ; elles renvoient comme elle ;
//   - après un raté la boule reste collée, le joueur la relance ;
//   - pendant l'envol et l'atterrissage la boule est tenue : rien à perdre ;
//   - le chronomètre de section est coupé ; le joueur avance tout seul
//     (kAvance), et fonce (kAvanceVite) quand l'habitué tient « avancer »
//     pendant que la boule s'éloigne ;
//   - l'objet est pris dès qu'il arrive (le pilote ne sait pas aller le chercher) ;
//   - en plein vol, à 20 % du vol, il choisit l'un des deux autres trips et
//     se pose dedans au niveau 2 (trip::prendre, tel quel) ;
//   - la règle est Trip.hpp, tel quel : pas de gain, de perte ni de repos
//     réglable ici, ce sont kRenvois, kDureePalier et kPerte de Trip.hpp.
#include "RicocheySimulation.h"
#include "RicocheyOriginalArtSpec.h"
#include "../Trip.hpp"
#include "PiloteHumain.hpp"
#include "Reglages.hpp"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

namespace {

using humain::Commande;
using humain::Niveau;
constexpr float kRayon = FRicocheyOriginalArtSpec::BallGameplayRadius;          // 40
constexpr float kVitreOrigine = 2 * FRicocheyOriginalArtSpec::PaddleHalfExtent; // 210
constexpr float kDt = float(FRicocheySimulation::FixedDeltaSeconds);
constexpr float kTemps = humain::kTempsMusique; // un temps de la musique, à 140
constexpr float kAvance = 380.f, kAvanceVite = 950.f; // cm/s : JeuTrip (kAvance, kAvanceVite)
constexpr float kChoixVol = .20f; // part du vol où les deux autres trips paraissent

struct Reglage {
    std::string nom = "origine";
    float demiLargeur = 402, demiHauteur = 260; // un MacBook en plein écran : 2880 × 1864
    float vitesse = 1120; // cm/s, en profondeur, sobre
    float vitre = 210;    // côté, cm
    float angle = 1;      // part de la vitesse de côté donnée par la vitre
    float fond = 3400;    // cm : distance du mur qui renvoie la boule
    float parVoyage = .04f, plafondVoyage = 1.30f; // la boule accélère à chaque voyage fait (JeuTrip)
    bool coteSuit = true; // Dub : la vitesse de côté ralentit aussi
    bool fonce = false;   // avance toujours à kAvanceVite
    float premierObjet = 5, objetSuivant = 4;    // s : arrivée des objets [supposé]
    float allerRetour() const { return 2 * fond / vitesse; }
    Reglage& tour(float secondes) { fond = secondes * vitesse / 2; return *this; }
};

struct Joueur { humain::Profil p; std::string nom; };
Joueur joueur(Niveau n, Commande c) {
    return {humain::profil(n, c), std::string(humain::nom(c)) + ", " + humain::nom(n)};
}
// Le débutant, en plus lent : pour voir si un réglage tient quand le modèle se trompe.
Joueur lent(Commande c) {
    Joueur j = joueur(Niveau::Debutant, c);
    j.p.reaction += .10f; j.p.debit *= .75f; j.nom = std::string(humain::nom(c)) + ", débutant lent";
    return j;
}
std::vector<Joueur> joueurs(std::initializer_list<Commande> commandes) {
    std::vector<Joueur> v;
    for (Commande c : commandes) for (Niveau n : {Niveau::Debutant, Niveau::Habitue}) v.push_back(joueur(n, c));
    return v;
}

// Paliers mesurés : sobre, pénombre, Prisme 1 à 4, Dub 1 à 4.
constexpr int kPaliers = 10;
const char* const kNomPalier[kPaliers] = {"sobre", "pénom", "Pri 1", "Pri 2", "Pri 3", "Pri 4", "Dub 1", "Dub 2", "Dub 3", "Dub 4"};
int palier(const trip::Etat& e) {
    if (e.phase == trip::Phase::Penombre) return 1;
    if (e.phase != trip::Phase::Montee) return 0;
    const int cran = std::clamp(int(e.niveau), 1, 4);
    return (e.genre == trip::Genre::Dub ? 5 : 1) + cran;
}

// Boules arrivées au plan de la vitre. « Échange » : toutes sauf la première après un
// lancer, qui revient presque toujours sur la vitre et gonflerait les chiffres.
struct Compte {
    long arrivees[kPaliers] = {}, prises[kPaliers] = {}, jumelles[kPaliers] = {};
    long services = 0, servicesPris = 0;
    void ajouter(const Compte& c) {
        for (int i = 0; i < kPaliers; ++i) { arrivees[i] += c.arrivees[i]; prises[i] += c.prises[i]; jumelles[i] += c.jumelles[i]; }
        services += c.services; servicesPris += c.servicesPris;
    }
    double part(int i) const { return arrivees[i] ? 100. * prises[i] / arrivees[i] : -1; }
    double partJumelles(int i) const { return prises[i] ? 100. * jumelles[i] / prises[i] : -1; }
    double partService() const { return services ? 100. * servicesPris / services : -1; }
    double partTout() const {
        long a = 0, p = 0; for (int i = 0; i < kPaliers; ++i) { a += arrivees[i]; p += prises[i]; }
        return a ? 100. * p / a : -1;
    }
};

struct Contact { bool vu = false; FVector2D point; };
bool noterContact(const void* contexte, FVector2D, double, FVector2D point, double) {
    auto* c = static_cast<Contact*>(const_cast<void*>(contexte));
    if (!c->vu) { c->vu = true; c->point = point; }
    return true;
}

// Une partie : la simulation d'origine, la règle de Trip.hpp, un pilote.
struct Monde {
    Reglage r;
    FRicocheySimulation sim;
    trip::Etat e;
    humain::Pilote pilote;
    Compte compte;
    std::uint64_t alea = 1;
    double temps = 0, enVol = 0, prise = 0;
    float coteApplique = 1;   // facteur déjà appliqué à la vitesse de côté
    float objet = 0;          // heure d'arrivée du prochain objet
    bool service = true;      // la boule en vol vient d'être lancée
    long renvois = 0, rates = 0;
    double premierEnvol = -1;
    std::vector<float> montees; // s entre la prise de l'objet et l'envol
    std::vector<float> envols;  // instants des envols de cette partie
    double tempsNiveau[6]{};    // s : 0 sobre, 1 à 4 paliers, 5 envol
    bool choixVol = false, habitue = false;
    // Contrôle du pilote : délai avant le premier geste, écart au contact.
    std::vector<float> delais, ecarts; double repere = -1; float repereX = 0, repereY = 0; bool anticipe = false;
    bool palierFixe = false; trip::Genre genreFixe = trip::Genre::Aucun; float niveauFixe = 0; bool penombreFixe = false;

    float demiVitre() const { return sim.GetEffectivePaddleHalf({r.demiLargeur, r.demiHauteur}); }
    float hasard() {
        alea ^= alea << 13; alea ^= alea >> 7; alea ^= alea << 17;
        return float(alea >> 40) * (1.f / 16777216.f);
    }
    float vitesse() const { return r.vitesse * std::min(r.plafondVoyage, 1.f + r.parVoyage * float(e.voyages)); }

    void demarrer(const Reglage& reglage, const humain::Profil& p, std::uint64_t graine) {
        r = reglage; e = {}; compte = {}; temps = enVol = prise = 0; coteApplique = 1; service = true;
        renvois = rates = 0; premierEnvol = -1; montees.clear(); envols.clear();
        for (double& d : tempsNiveau) d = 0; choixVol = habitue = false; habitue = p.niveau == Niveau::Habitue;
        alea = graine * 0x9E3779B97F4A7C15ull + 77; hasard();
        char nom[32]; std::snprintf(nom, sizeof nom, "humain-%llu", static_cast<unsigned long long>(graine));
        sim = FRicocheySimulation();
        sim.Reset(nom, ERicocheyRunMode::Episode1, ERicocheyBareme::Ferro);
        sim.SetWorldHalfExtents({r.demiLargeur, r.demiHauteur});
        sim.etatEssai().PaddleBonusScale = r.vitre / kVitreOrigine;
        pilote.reprendre(p, graine); anticipe = p.anticipe; delais.clear(); ecarts.clear(); repere = -1;
        objet = r.premierObjet;
        // Comme dans le jeu : la boule attend sur la vitre que le joueur la lance.
        auto& s = sim.etatEssai(); s.bBallStuck = true; s.StuckHoldTime = 0;
    }

    void fixer() { // mesure d'un palier : la règle ne bouge plus
        e.genre = genreFixe; e.niveau = niveauFixe; e.base = niveauFixe;
        e.phase = penombreFixe ? trip::Phase::Penombre : niveauFixe > 0 ? trip::Phase::Montee : trip::Phase::Sobre;
    }

    trip::Genre prochainGenre() {
        if (e.voyages == 0) return trip::Genre::Prisme; // le premier arrive seul
        if (e.voyages == 1) return trip::Genre::Dub;    // puis le Dub, seul
        return hasard() < .5f ? trip::Genre::Dub : trip::Genre::Prisme; // ensuite on choisit
    }
    // En plein vol : l'un des deux autres trips, le moins visité ; jamais Enfer au premier vol.
    trip::Genre prochainEnVol() {
        trip::Genre choix = trip::Genre::Aucun;
        for (trip::Genre g : {trip::Genre::Prisme, trip::Genre::Dub, trip::Genre::Enfer}) {
            if (g == e.genre || (g == trip::Genre::Enfer && e.voyages < 2)) continue;
            if (choix == trip::Genre::Aucun || e.visites[size_t(g)] < e.visites[size_t(choix)]) choix = g;
        }
        return choix;
    }

    humain::Vue vue() const {
        const auto& s = sim.GetState();
        const float w = r.demiLargeur - kRayon, h = r.demiHauteur - kRayon, d = demiVitre();
        const float k = .52f + s.Speed * .00022f;
        humain::Vue v;
        v.bouleX = float(s.Ball.X) * w; v.bouleY = float(s.Ball.Y) * h; v.profondeur = s.BallDepth;
        v.vitesseX = float(s.BallVelocity.X) * w * k; v.vitesseY = float(s.BallVelocity.Y) * h * k;
        v.vitesseProfondeur = s.BallDepthVelocity - s.Speed;
        v.vitreX = float(s.Paddle.X) * (r.demiLargeur - d); v.vitreY = float(s.Paddle.Y) * (r.demiHauteur - d);
        v.murX = .92f * w; v.murY = .78f * h;
        v.courseX = r.demiLargeur - d; v.courseY = r.demiHauteur - d;
        v.portee = d + kRayon; v.collee = s.bBallStuck;
        v.enJeu = e.phase != trip::Phase::Envol && e.phase != trip::Phase::Retour;
        return v;
    }

    // Un pas de 1/120 s. Rend faux quand la partie est finie.
    bool pas() {
        auto& s = sim.etatEssai();
        if (palierFixe) fixer();
        s.StageTime = 140.f; // chronomètre de section coupé
        s.PaddleBonusScale = r.vitre / kVitreOrigine;
        const bool vol = e.phase == trip::Phase::Envol || e.phase == trip::Phase::Retour;
        if (vol) { s.bBallStuck = true; s.StuckHoldTime = 0; enVol += kDt; }
        // L'avance : tout seul à kAvance, l'habitué fonce quand la boule s'éloigne.
        s.Speed = r.fonce || (habitue && !vol && s.BallDepthVelocity > 0) ? kAvanceVite : kAvance;

        const humain::Vue v = vue();
        const humain::Geste g = pilote.pas(v);
        FRicocheyInputFrame in; in.bPaddleAbsolute = true;
        in.PaddleX = g.x / std::max(1.f, v.courseX); in.PaddleY = g.y / std::max(1.f, v.courseY);
        in.bLaunch = g.lancer && s.bBallStuck && !vol;
        Contact contact; in.ContactRaquette = noterContact; in.ContexteRaquette = &contact;
        const bool collee = s.bBallStuck;
        const float vzAvant = s.BallDepthVelocity;
        if (repere >= 0 && std::hypot(g.x - repereX, g.y - repereY) > 2.f) { delais.push_back(float(temps - repere)); repere = -1; }
        const int p = palier(e);
        const auto phaseAvant = e.phase;

        // Vitres jumelles de Prisme : si la vraie rate et qu'un miroir couvre, c'est le miroir qui renvoie.
        const int vitres = trip::vitres(e);
        float mx = 1, my = 1; bool jumelle = false;
        if (vitres > 1 && !collee && s.BallDepthVelocity < 0 && s.BallDepth + (s.BallDepthVelocity - s.Speed) * kDt <= 0) {
            FRicocheySimulation essai = sim; Contact c; FRicocheyInputFrame in2 = in; in2.ContexteRaquette = &c;
            essai.StepFixed(in2);
            bool rate = false;
            for (const auto& ev : essai.PendingEvents()) rate |= ev.Type == ERicocheySimEvent::PaddleMiss;
            if (rate && c.vu) {
                const float bx = float(c.point.X) * (r.demiLargeur - kRayon), by = float(c.point.Y) * (r.demiHauteur - kRayon);
                const float px = float(essai.GetState().Paddle.X) * v.courseX, py = float(essai.GetState().Paddle.Y) * v.courseY;
                const float miroirs[3][2] = {{-1, 1}, {1, -1}, {-1, -1}};
                for (int i = 0; i < vitres - 1 && i < 3 && !jumelle; ++i)
                    if (std::fabs(bx - miroirs[i][0] * px) <= v.portee && std::fabs(by - miroirs[i][1] * py) <= v.portee) {
                        mx = miroirs[i][0]; my = miroirs[i][1]; jumelle = true;
                    }
            }
        }
        if (jumelle) { // le même pas, vu du miroir : même renvoi, même effet de la main
            s.Paddle.X *= mx; s.Paddle.Y *= my; s.SmoothedPaddleDelta.X *= mx; s.SmoothedPaddleDelta.Y *= my;
            in.PaddleX *= mx; in.PaddleY *= my;
            sim.StepFixed(in);
            s.Paddle.X *= mx; s.Paddle.Y *= my; s.SmoothedPaddleDelta.X *= mx; s.SmoothedPaddleDelta.Y *= my;
        } else sim.StepFixed(in);
        s.Speed = r.fonce || (habitue && !vol && s.BallDepthVelocity > 0) ? kAvanceVite : kAvance;

        const float cx = float(contact.point.X) * (r.demiLargeur - kRayon), cy = float(contact.point.Y) * (r.demiHauteur - kRayon);
        bool pris = false, rate = false;
        for (const auto& ev : sim.PendingEvents()) {
            if (ev.Type == ERicocheySimEvent::PaddleCatch && !collee && contact.vu) pris = true;
            if (ev.Type == ERicocheySimEvent::PaddleMiss) rate = true;
        }
        sim.ClearEvents();
        if (pris || rate) {
            if (service) { ++compte.services; compte.servicesPris += pris; }
            else { ++compte.arrivees[p]; compte.prises[p] += pris; compte.jumelles[p] += pris && jumelle; }
            if (!service && !jumelle && ecarts.size() < 20000) ecarts.push_back(std::fabs(cx - g.x));
            repere = -1;
        }
        if (pris) {
            ++renvois; service = false;
            if (!palierFixe) trip::renvoi(e, cx, cy, 0);
            const float f = r.coteSuit ? trip::facteurBoule(e) : 1.f;
            s.BallVelocity *= r.angle * f; s.BallSpin *= r.angle * f; coteApplique = f;
        } else if (rate) {
            ++rates;
            if (!palierFixe) trip::rate(e, cx, cy, 0);
            s.bBallStuck = true; s.StuckHoldTime = 0; // elle attend sur la vitre
        } else if (collee && !s.bBallStuck) {         // lancer
            const float f = r.coteSuit ? trip::facteurBoule(e) : 1.f;
            s.BallVelocity *= f; coteApplique = f; service = true;
        }
        if (!s.bBallStuck) {
            if (r.fond < 3400.f && s.BallDepth >= r.fond && s.BallDepthVelocity > 0) {
                sim.ResolveObstacleLongitudinalHit(s.Travel + r.fond, false, false); sim.ClearEvents();
            }
            const float f = trip::facteurBoule(e);
            s.BallDepthVelocity = std::copysign(vitesse() * f, s.BallDepthVelocity);
            const float cote = r.coteSuit ? f : 1.f;
            if (cote != coteApplique) { s.BallVelocity *= cote / coteApplique; coteApplique = cote; }
        }

        // Le repère du premier geste : le départ de la boule pour qui anticipe, son rebond au fond sinon.
        if (!s.bBallStuck && !service && ((anticipe && pris) || (!anticipe && vzAvant > 0 && s.BallDepthVelocity < 0))) {
            repere = temps; repereX = g.x; repereY = g.y;
        }

        // Les objets : pris à l'arrivée.
        if (!palierFixe && (e.phase == trip::Phase::Sobre || e.phase == trip::Phase::Penombre) && temps >= objet) {
            if (trip::prendre(e, prochainGenre(), v.vitreX, v.vitreY, 0)) { objet = 1e30f; prise = temps; }
        }
        if (!palierFixe && e.phase == trip::Phase::Envol && !choixVol && e.envol >= kChoixVol) {
            choixVol = true;
            if (const auto g = prochainEnVol(); g != trip::Genre::Aucun) trip::prendre(e, g, v.vitreX, v.vitreY, 0);
        }
        trip::pas(e, kDt);
        if (!palierFixe) {
            if (e.phase == trip::Phase::Envol && phaseAvant == trip::Phase::Montee) {
                if (premierEnvol < 0) premierEnvol = temps;
                montees.push_back(float(temps - prise));
                envols.push_back(float(temps));
                choixVol = false;
            }
            // Trip défait, ou atterrissage : un autre objet viendra.
            if ((phaseAvant == trip::Phase::Montee || phaseAvant == trip::Phase::Retour) && e.phase == trip::Phase::Sobre)
                objet = float(temps) + r.objetSuivant;
        }
        tempsNiveau[e.phase == trip::Phase::Envol ? 5 : e.phase == trip::Phase::Montee ? std::clamp(int(e.palier), 0, 4) : 0] += kDt;
        temps += kDt;
        return e.phase != trip::Phase::Fin;
    }
};

struct Resultat {
    Compte compte;
    int parties = 0, envols = 0, envolsMinute = 0, finies = 0;
    std::vector<float> tempsEnvol, montees, ecarts; // écarts entre deux envols, dans une même partie
    double tempsNiveau[6]{}; // s : 0 sobre, 1 à 4 paliers, 5 envol
    double voyages = 0, renvois = 0, secondes = 0, enVol = 0;
};
float mediane(std::vector<float> v) {
    if (v.empty()) return -1;
    std::sort(v.begin(), v.end()); return v[v.size() / 2];
}

// Parties entières, avec la règle : envol, durée.
Resultat jouerParties(const Reglage& r, const humain::Profil& p, int parties, float plafond, std::uint64_t graine) {
    Resultat res; Monde m;
    for (int i = 0; i < parties; ++i) {
        m.demarrer(r, p, graine + 1000003ull * std::uint64_t(i + 1));
        bool vivant = true;
        while (vivant && m.temps < plafond) vivant = m.pas();
        ++res.parties; res.compte.ajouter(m.compte);
        if (m.premierEnvol >= 0) { ++res.envols; res.envolsMinute += m.premierEnvol <= 60.; res.tempsEnvol.push_back(float(m.premierEnvol)); }
        for (size_t i = 1; i < m.envols.size(); ++i) res.ecarts.push_back(m.envols[i] - m.envols[i - 1]);
        for (int i = 0; i < 6; ++i) res.tempsNiveau[i] += m.tempsNiveau[i];
        res.montees.insert(res.montees.end(), m.montees.begin(), m.montees.end());
        res.finies += !vivant;
        res.voyages += m.e.voyages + (m.e.phase == trip::Phase::Envol || m.e.phase == trip::Phase::Retour);
        res.renvois += m.renvois; res.secondes += m.temps; res.enVol += m.enVol;
    }
    return res;
}

// Des paliers tenus fixes : part de boules rattrapées à ce niveau (seul >= 0 : un seul palier).
Compte jouerPaliers(const Reglage& r, const humain::Profil& p, float secondes, std::uint64_t graine, int seul = -1) {
    Compte total;
    for (int i = 0; i < kPaliers; ++i) {
        if (seul >= 0 && i != seul) continue;
        Monde m; m.demarrer(r, p, graine + 7919ull * std::uint64_t(i + 1));
        m.palierFixe = true; m.penombreFixe = i == 1;
        m.genreFixe = i < 2 ? trip::Genre::Aucun : i < 6 ? trip::Genre::Prisme : trip::Genre::Dub;
        m.niveauFixe = i < 2 ? 0.f : float((i - 2) % 4 + 1);
        while (m.temps < secondes) m.pas();
        total.ajouter(m.compte);
    }
    return total;
}

// --- Travail en parallèle : quatre fils au plus, le Mac sert aussi à autre chose. ---
template <class F> void enParallele(int n, F&& f) {
    std::atomic<int> suivant{0};
    const int fils = std::min(4, std::max(1, int(std::thread::hardware_concurrency())));
    std::vector<std::thread> t;
    for (int k = 0; k < fils; ++k) t.emplace_back([&] { for (int i; (i = suivant++) < n;) f(i); });
    for (auto& x : t) x.join();
}

// printf compte les octets : un accent en prend deux.
int large(const std::string& nom, int largeur) {
    for (unsigned char ch : nom) largeur += (ch & 0xC0) == 0x80;
    return largeur;
}
void colonne(const std::string& nom, int largeur) { std::printf("  %-*s", large(nom, largeur), nom.c_str()); }

void ligneReglage(const Reglage& r) {
    std::printf("  « %s » : couloir %.0f × %.0f cm, boule %.0f cm/s, vitre %.0f cm, angle %.0f %%, mur à %.1f m, aller-retour %.2f s (%.1f temps)\n",
        r.nom.c_str(), 2 * r.demiLargeur, 2 * r.demiHauteur, r.vitesse, r.vitre, 100 * r.angle, r.fond / 100, r.allerRetour(), r.allerRetour() / kTemps);
}

void tableauPaliers(const Reglage& r, const std::vector<Joueur>& js, float secondes, std::uint64_t graine) {
    std::vector<Compte> c(js.size());
    enParallele(int(js.size()), [&](int i) { c[i] = jouerPaliers(r, js[i].p, secondes, graine); });
    std::printf("\nBoules rattrapées en échange, en %%, palier tenu fixe [mesuré dans le banc, %.0f s de jeu par case]\n", secondes);
    ligneReglage(r);
    colonne("profil", 24);
    for (int i = 0; i < kPaliers; ++i) std::printf(" %5s", kNomPalier[i]);
    std::printf("  lancer\n");
    for (size_t k = 0; k < js.size(); ++k) {
        colonne(js[k].nom, 24);
        for (int i = 0; i < kPaliers; ++i) std::printf(" %5.0f", c[k].part(i));
        std::printf("  %6.0f\n", c[k].partService());
    }
}

// Sobre, réglage d'origine : ce que coûte un mur proche (ou un joueur qui avance).
void tableauDistances(const Reglage& base, const std::vector<Joueur>& js, float secondes, std::uint64_t graine) {
    const float murs[] = {300, 450, 600, 750, 900, 1200, 1800, 3400};
    const int n = int(sizeof murs / sizeof *murs);
    std::vector<double> part(js.size() * n);
    enParallele(int(part.size()), [&](int i) {
        Reglage r = base; r.fond = murs[i % n];
        part[i] = jouerPaliers(r, js[i / n].p, secondes, graine, 0).part(0);
    });
    std::printf("\nBoules rattrapées en échange, sans trip, en %%, selon la distance du mur qui renvoie [mesuré dans le banc, %.0f s par case]\n", secondes);
    std::printf("  réglage d'origine : boule %.0f cm/s, vitre %.0f cm, angle %.0f %%, couloir %.0f × %.0f cm\n", base.vitesse, base.vitre, 100 * base.angle, 2 * base.demiLargeur, 2 * base.demiHauteur);
    colonne("mur à", 24);
    for (float m : murs) std::printf(" %5.1fm", m / 100);
    std::printf("\n"); colonne("aller-retour", 24);
    for (float m : murs) std::printf(" %5.2fs", 2 * m / base.vitesse);
    std::printf("\n");
    for (size_t k = 0; k < js.size(); ++k) {
        colonne(js[k].nom, 24);
        for (int i = 0; i < n; ++i) std::printf(" %6.0f", part[k * n + i]);
        std::printf("\n");
    }
}

// Sobre : aller-retour × taille de vitre × angle, pour un profil.
void tableauLeviers(const Reglage& base, const Joueur& j, float secondes, std::uint64_t graine) {
    const float tours[] = {2, 3, 4, 5, 6, 7, 8}, vitres[] = {210, 250, 300}, angles[] = {1.f, .7f, .4f}; // tours en temps de la musique
    const int nt = 7, nv = 3, na = 3;
    std::vector<double> part(nt * nv * na);
    enParallele(int(part.size()), [&](int i) {
        Reglage r = base; r.vitre = vitres[i / (nt * na)]; r.angle = angles[i / nt % na]; r.tour(tours[i % nt] * kTemps);
        part[i] = jouerPaliers(r, j.p, secondes, graine, 0).part(0);
    });
    std::printf("\nBoules rattrapées en échange, sans trip, en %%, %s, couloir %.0f × %.0f cm [mesuré dans le banc, %.0f s par case]\n",
        j.nom.c_str(), 2 * base.demiLargeur, 2 * base.demiHauteur, secondes);
    colonne("aller-retour, en temps", 22);
    for (float t : tours) std::printf(" %6.0f", t);
    std::printf("\n"); colonne("en secondes", 22);
    for (float t : tours) std::printf(" %5.2fs", t * kTemps);
    std::printf("\n");
    for (int v = 0; v < nv; ++v) for (int a = 0; a < na; ++a) {
        std::printf("  vitre %3.0f, angle %3.0f %%", vitres[v], 100 * angles[a]);
        for (int t = 0; t < nt; ++t) std::printf(" %6.0f", part[(v * na + a) * nt + t]);
        std::printf("\n");
    }
}

// Le pilote fait-il ce qu'il annonce ? Délai avant le premier geste, écart de côté au contact.
void tableauPilote(const Reglage& r, const std::vector<Joueur>& js, float secondes, std::uint64_t graine) {
    struct M { float delai, ecart, ecart90; };
    std::vector<M> m(js.size());
    enParallele(int(js.size()), [&](int i) {
        Monde w; w.demarrer(r, js[i].p, graine + 31); w.palierFixe = true;
        while (w.temps < secondes) w.pas();
        std::sort(w.ecarts.begin(), w.ecarts.end());
        m[i] = {mediane(w.delais), mediane(w.ecarts), w.ecarts.empty() ? -1 : w.ecarts[w.ecarts.size() * 9 / 10]};
    });
    std::printf("\nContrôle du pilote, sans trip [mesuré dans le banc, %.0f s par ligne]\n", secondes);
    ligneReglage(r);
    colonne("profil", 24); std::printf(" %9s %9s %10s %10s %10s\n", "réaction", "retard", "1er geste", "écart au", "écart, 9");
    colonne("", 24); std::printf(" %9s %9s %10s %10s %10s\n", "réglée s", "réglé s", "mesuré s", "contact cm", "sur 10 cm");
    for (size_t k = 0; k < js.size(); ++k) {
        colonne(js[k].nom, 24);
        std::printf(" %9.2f %9.2f %10.2f %10.0f %10.0f\n", js[k].p.reaction, js[k].p.retard, m[k].delai, m[k].ecart, m[k].ecart90);
    }
    std::printf("  1er geste : après le rebond du fond pour le débutant, après son propre renvoi pour l'habitué. Portée de la vitre : %.0f cm.\n",
        r.vitre / 2 + kRayon);
}

struct Tache { Reglage r; humain::Profil p; std::string nom; Resultat res; };
void tableauParties(const char* titre, std::vector<Tache>& taches, int parties, float plafond, std::uint64_t graine) {
    enParallele(int(taches.size()), [&](int i) { taches[i].res = jouerParties(taches[i].r, taches[i].p, parties, plafond, graine); });
    std::printf("\n%s [mesuré dans le banc, %d parties de %.0f s par ligne]\n", titre, parties, plafond);
    const int l = 42;
    colonne("", l); std::printf(" %7s %7s %7s %7s %7s %7s %7s %7s %7s %7s\n", "envol", "envol", "1er", "montée", "écart", "voyages", "en vol", "renvois", "pris", "perdues");
    colonne("", l); std::printf(" %7s %7s %7s %7s %7s %7s %7s %7s %7s %7s\n", "% part.", "< 60 s", "méd. s", "méd. s", "méd. s", "/partie", "% temps", "/min", "% éch.", "% part.");
    for (auto& t : taches) {
        const Resultat& x = t.res;
        colonne(t.nom, l);
        std::printf(" %7.0f %7.0f %7.0f %7.0f %7.0f %7.1f %7.0f %7.1f %7.1f %7.1f\n",
            100. * x.envols / x.parties, 100. * x.envolsMinute / x.parties, mediane(x.tempsEnvol), mediane(x.montees), mediane(x.ecarts),
            x.voyages / x.parties, 100. * x.enVol / x.secondes, 60. * x.renvois / std::max(1., x.secondes - x.enVol), x.compte.partTout(), 100. * x.finies / x.parties);
        std::printf("    part du temps : sobre %.0f %%, niv. 1 %.0f %%, niv. 2 %.0f %%, niv. 3 %.0f %%, niv. 4 %.0f %%, envol %.0f %%\n",
            100. * x.tempsNiveau[0] / std::max(1., x.secondes), 100. * x.tempsNiveau[1] / std::max(1., x.secondes),
            100. * x.tempsNiveau[2] / std::max(1., x.secondes), 100. * x.tempsNiveau[3] / std::max(1., x.secondes),
            100. * x.tempsNiveau[4] / std::max(1., x.secondes), 100. * x.tempsNiveau[5] / std::max(1., x.secondes));
    }
}

// --- Les réglages comparés ---
Reglage origine() { Reglage r; r.nom = "origine"; return r; }
Reglage conseilSouris() { // Mac, souris : départ
    Reglage r; r.nom = "conseil souris";
    const auto d = humain::kDepartSouris;
    r.vitesse = d.vitesse; r.vitre = d.vitre; r.angle = d.angle; r.fond = humain::mur(d);
    return r;
}
Reglage conseilPouce() { // téléphone couché, 19,5:9 : départ
    Reglage r; r.nom = "conseil pouce";
    r.demiLargeur = 563;
    const auto d = humain::kDepartPouce;
    r.vitesse = d.vitesse; r.vitre = d.vitre; r.angle = d.angle; r.fond = humain::mur(d);
    return r;
}

bool option(int argc, char** argv, const char* nom, float& valeur) {
    for (int i = 1; i + 1 < argc; ++i) if (!std::strcmp(argv[i], nom)) { valeur = float(std::atof(argv[i + 1])); return true; }
    return false;
}
bool drapeau(int argc, char** argv, const char* nom) {
    for (int i = 1; i < argc; ++i) if (!std::strcmp(argv[i], nom)) return true;
    return false;
}

// Même graine, même partie : deux fois la même partie, pas à pas ; et une autre graine donne une autre partie.
bool memePartie() {
    Monde a, b; const auto p = humain::profil(Niveau::Debutant, Commande::Souris);
    a.demarrer(conseilSouris(), p, 42); b.demarrer(conseilSouris(), p, 42);
    for (int i = 0; i < 120 * 90; ++i) {
        const bool va = a.pas(), vb = b.pas();
        if (va != vb || a.sim.Fingerprint() != b.sim.Fingerprint() || a.e.niveau != b.e.niveau || a.renvois != b.renvois) return false;
        if (!va) break;
    }
    Monde c; c.demarrer(conseilSouris(), p, 43);
    for (int i = 0; i < 120 * 90 && c.pas(); ++i) {}
    return a.renvois > 0 && c.sim.Fingerprint() != a.sim.Fingerprint();
}

// Le banc appelle Trip.hpp tel quel : deux états, la même suite de coups, deux fois pareil.
bool memeRegle() {
    trip::Etat a, b;
    trip::prendre(a, trip::Genre::Prisme, 0, 0, 0); trip::prendre(b, trip::Genre::Prisme, 0, 0, 0);
    for (int i = 0; i < 2000; ++i) {
        for (int k = 0; k < 90; ++k) { trip::pas(a, kDt); trip::pas(b, kDt); }
        if (i % 20 == 19) { trip::rate(a, 1, 2, 0); trip::rate(b, 1, 2, 0); }
        else { trip::renvoi(a, 1, 2, 0); trip::renvoi(b, 1, 2, 0); }
        if (a.niveau != b.niveau || a.phase != b.phase || a.voyages != b.voyages || a.base != b.base || a.elan != b.elan || a.palier != b.palier) return false;
        if (a.phase == trip::Phase::Envol && i % 11 == 5) { trip::prendre(a, trip::Genre::Dub, 0, 0, 0); trip::prendre(b, trip::Genre::Dub, 0, 0, 0); }
        if (a.phase == trip::Phase::Sobre && a.genre == trip::Genre::Aucun) {
            trip::prendre(a, trip::Genre::Dub, 0, 0, 0); trip::prendre(b, trip::Genre::Dub, 0, 0, 0);
        }
    }
    return a.voyages > 0;
}

} // namespace

int main(int argc, char** argv) {
    const auto debut = std::chrono::steady_clock::now();
    float f = 0;
    const std::uint64_t graine = option(argc, argv, "--graine", f) ? std::uint64_t(f) : 20261222ull;
    const int parties = option(argc, argv, "--parties", f) ? int(f) : 120;
    const float plafond = option(argc, argv, "--plafond", f) ? f : 240.f;
    const float secondes = option(argc, argv, "--secondes", f) ? f : 900.f;

    std::printf("Banc « main humaine » de Ricochey Trip. Aucun humain n'a joué : ce sont des robots qui imitent une main.\n");
    std::printf("Simulation d'origine (heritage/moteur), règle de Trip.hpp, pilotes de PiloteHumain.hpp. Graine %llu.\n",
        static_cast<unsigned long long>(graine));
    if (!memePartie()) { std::printf("ÉCHEC : même graine, parties différentes (ou graines différentes, même partie)\n"); return 1; }
    if (!memeRegle()) { std::printf("ÉCHEC : la règle du banc s'écarte de Trip.hpp\n"); return 1; }
    std::printf("Même graine, même partie, pas à pas sur 90 s ; règle du banc égale à Trip.hpp sur 2 000 coups : vérifié [mesuré dans le banc].\n");
    std::printf("« En échange » : sans la première boule après un lancer, qui revient presque toujours sur la vitre (colonne « lancer »).\n");

    Reglage lu = conseilSouris(); lu.nom = "essai";
    option(argc, argv, "--vitesse", lu.vitesse); option(argc, argv, "--vitre", lu.vitre); option(argc, argv, "--angle", lu.angle);
    lu.tour(5 * kTemps);
    option(argc, argv, "--fond", lu.fond); option(argc, argv, "--par-voyage", lu.parVoyage); option(argc, argv, "--plafond-voyage", lu.plafondVoyage);
    option(argc, argv, "--demi-largeur", lu.demiLargeur); option(argc, argv, "--demi-hauteur", lu.demiHauteur);
    option(argc, argv, "--premier-objet", lu.premierObjet); option(argc, argv, "--objet-suivant", lu.objetSuivant);
    if (option(argc, argv, "--tour", f)) lu.tour(f);          // aller-retour en secondes
    if (option(argc, argv, "--temps", f)) lu.tour(f * kTemps); // aller-retour en temps de la musique
    if (drapeau(argc, argv, "--cote-libre")) lu.coteSuit = false;
    if (drapeau(argc, argv, "--fonce")) lu.fonce = true;
    auto tous = joueurs({Commande::Souris, Commande::Pouce, Commande::StickPosition, Commande::StickVitesse});

    if (drapeau(argc, argv, "essai")) {          // un seul réglage, donné à la main
        tous.push_back(lent(Commande::Souris)); tous.push_back(lent(Commande::Pouce));
        tableauPaliers(lu, tous, secondes, graine);
        std::vector<Tache> t; for (const auto& j : tous) t.push_back({lu, j.p, j.nom, {}});
        tableauParties("Parties entières", t, parties, plafond, graine);
    } else if (drapeau(argc, argv, "leviers")) { // aller-retour × vitre × angle, pour les huit profils
        for (const auto& j : tous) tableauLeviers(lu, j, secondes, graine);
    } else {
        const Joueur sd = joueur(Niveau::Debutant, Commande::Souris), sh = joueur(Niveau::Habitue, Commande::Souris);
        const Joueur pd = joueur(Niveau::Debutant, Commande::Pouce), ph = joueur(Niveau::Habitue, Commande::Pouce);
        // 0. Le pilote fait ce qu'il annonce.
        tableauPilote(conseilSouris(), joueurs({Commande::Souris, Commande::Pouce, Commande::StickPosition}), 300, graine);
        // 1. Le jeu tel qu'il est : pourquoi c'est dur.
        tableauDistances(origine(), tous, secondes, graine);
        // 2. Les trois leviers, pour celui qu'il faut accueillir.
        tableauLeviers(conseilSouris(), sd, secondes, graine);
        tableauLeviers(conseilPouce(), pd, secondes, graine);
        // 3. Les réglages conseillés, palier par palier.
        auto mac = tous; mac.push_back(lent(Commande::Souris));
        tableauPaliers(conseilSouris(), mac, secondes, graine);
        tableauPaliers(conseilPouce(), {pd, ph, lent(Commande::Pouce), joueur(Niveau::Debutant, Commande::StickPosition), joueur(Niveau::Habitue, Commande::StickPosition)}, secondes, graine);
        Reglage debout = conseilPouce(); debout.nom = "conseil pouce, téléphone debout"; debout.demiLargeur = 360; debout.demiHauteur = 480;
        tableauPaliers(debout, {pd, ph, lent(Commande::Pouce)}, secondes, graine);
        // 4. Parties entières.
        std::vector<Tache> t;
        for (const auto& j : {sd, sh}) t.push_back({origine(), j.p, "origine, mur à 34 m / " + j.nom, {}});
        for (const auto& j : {sd, sh}) { Reglage r = origine(); r.fond = 600; t.push_back({r, j.p, "origine, mur à 6 m / " + j.nom, {}}); }
        for (const auto& j : mac) t.push_back({conseilSouris(), j.p, "conseil souris / " + j.nom, {}});
        for (const auto& j : {pd, ph, lent(Commande::Pouce)}) t.push_back({conseilPouce(), j.p, "conseil pouce / " + j.nom, {}});
        tableauParties("Parties entières", t, parties, plafond, graine);
        // 5. Le joueur qui s'est avancé : même réglage, mur plus près.
        std::vector<Tache> h;
        for (float temps : {4.f, 3.f, 2.f, 1.5f}) for (const auto& j : {sd, sh}) {
            Reglage r = conseilSouris(); r.tour(temps * kTemps);
            char nom[96]; std::snprintf(nom, sizeof nom, "aller-retour %.2f s / %s", r.allerRetour(), j.nom.c_str());
            h.push_back({r, j.p, nom, {}});
        }
        tableauParties("Conseil souris, joueur qui s'est avancé", h, parties, plafond, graine);
        // 6. L'avance : tout seul, ou toujours foncé (règle de Trip.hpp inchangée).
        std::vector<Tache> g;
        for (const auto& j : {sd, sh}) {
            Reglage r = conseilSouris();
            char nom[96]; std::snprintf(nom, sizeof nom, "avance tout seul, %.2f s / %s", r.allerRetour(), humain::nom(j.p.niveau));
            g.push_back({r, j.p, nom, {}});
            r.fonce = true;
            std::snprintf(nom, sizeof nom, "toujours foncé, %.2f s / %s", r.allerRetour(), humain::nom(j.p.niveau));
            g.push_back({r, j.p, nom, {}});
        }
        tableauParties("L'avance, à la souris", g, parties, plafond, graine);
    }
    const double duree = std::chrono::duration<double>(std::chrono::steady_clock::now() - debut).count();
    std::printf("\nDurée du banc : %.1f s.\n", duree);
    return 0;
}
