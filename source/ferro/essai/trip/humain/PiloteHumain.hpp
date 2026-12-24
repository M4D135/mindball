// Pilote « main humaine » : un robot qui joue comme une personne, pour régler
// la difficulté de Ricochey Trip. Bibliothèque standard seulement.
//
// AUCUN HUMAIN N'A ÉTÉ MESURÉ. Les valeurs viennent de la note
// « trips-main-humaine.md » (études lues, puis réglages supposés). Le pilote
// sert à classer des réglages, pas à promettre un pourcentage.
//
// Ce qu'il fait, à chaque pas de 1/120 s :
//   - il voit la boule en retard (retard de l'appareil et de l'écran) ;
//   - il met un temps de réaction, tiré au sort, avant de bouger ;
//   - il prévoit où la boule arrivera, avec une erreur de lecture ; le débutant
//     oublie les rebonds sur les parois et se fait surprendre ;
//   - sa main part de là où elle est, par gestes successifs ; un geste pressé
//     est imprécis (loi de Fitts, à l'envers), un geste posé est précis ;
//   - il vise un peu à côté du centre, hésite parfois, et rate parfois une
//     boule par inattention.
// Il ne lit jamais l'avenir du moteur : seulement ce qu'un joueur voit.
// Même graine, même partie.
//
// COMMENT LE BRANCHER (dans le jeu, ou dans un banc) :
//
//   #include "essai/trip/humain/PiloteHumain.hpp"
//   humain::Pilote pilote(humain::profil(humain::Niveau::Debutant,
//                                         humain::Commande::Souris), graine);
//   // à chaque pas fixe, avant StepFixed ; s = Simulation.GetState(),
//   // W,H = demi-monde, r = 40 (rayon de la boule), d = demi-côté de la vitre
//   humain::Vue v;
//   v.bouleX = s.Ball.X * (W - r);            v.bouleY = s.Ball.Y * (H - r);
//   v.profondeur = s.BallDepth;
//   const float k = .52f + s.Speed * .00022f; // échelle de côté du moteur
//   v.vitesseX = s.BallVelocity.X * (W - r) * k;
//   v.vitesseY = s.BallVelocity.Y * (H - r) * k;
//   v.vitesseProfondeur = s.BallDepthVelocity - s.Speed;
//   v.vitreX = s.Paddle.X * (W - d);          v.vitreY = s.Paddle.Y * (H - d);
//   v.murX = .92f * (W - r);                  v.murY = .78f * (H - r);
//   v.courseX = W - d;                        v.courseY = H - d;
//   v.portee = d + r;
//   v.collee = s.bBallStuck;                  v.enJeu = pas d'envol en cours;
//   const humain::Geste g = pilote.pas(v);
//   entree.bPaddleAbsolute = true;
//   entree.PaddleX = g.x / v.courseX;         entree.PaddleY = g.y / v.courseY;
//   entree.bLaunch = g.lancer;
//
// Repère : centimètres, centre du couloir en (0,0), x vers la droite, y vers
// le haut (celui de la simulation). Le pilote rend la place de la vitre, quelle
// que soit la commande : pour le stick « vitesse », il fait lui-même l'intégration.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace humain {

inline constexpr float kPas = 1.f / 120.f;

enum class Niveau : int { Debutant = 0, Habitue = 1 };
enum class Commande : int { Souris = 0, Pouce = 1, StickPosition = 2, StickVitesse = 3 };

inline const char* nom(Niveau n) { return n == Niveau::Debutant ? "débutant" : "habitué"; }
inline const char* nom(Commande c) {
    switch (c) {
        case Commande::Souris: return "souris";
        case Commande::Pouce: return "pouce";
        case Commande::StickPosition: return "stick position";
        default: return "stick vitesse";
    }
}

// Tout est en secondes et en centimètres du couloir.
struct Profil {
    Niveau niveau = Niveau::Debutant;
    Commande commande = Commande::Souris;
    // --- la tête ---
    float reaction = .40f, reactionEcart = .08f; // avant le premier geste
    float lectureBiais = .30f, lectureEcart = .30f; // part du trajet de côté restant mal lue (sous-estimée si > 0)
    bool compteMurs = false;   // prévoit les rebonds sur les parois
    bool anticipe = false;     // se replace dès que la boule repart, sans attendre qu'elle revienne
    float surprise = .6f;      // rebond non prévu : la visée gèle pendant surprise × réaction
    float visee = .35f;        // vise jusqu'à cette part de la portée, à côté du centre
    float inattention = .02f;  // part des boules qu'il ne suit pas du tout
    float hesitation = .12f;   // part des boules où il tarde
    float hesitationMin = .10f, hesitationMax = .35f;
    float reprise = 1.2f, repriseEcart = .4f; // avant de relancer une boule collée
    // --- la main ---
    float debit = 3.f;         // bit/s (Fitts) : vitesse et précision ensemble
    float precision = 8.f;     // cm : écart-type d'un geste posé
    float vitesseMain = 6000.f; // cm/s au plus
    float demiCourses = 0.f;   // stick « vitesse » : demi-courses par seconde au plus (0 = sans objet)
    float retard = .04f;       // appareil et écran
    float correction = .116f;  // temps pour corriger un geste en cours
    float gesteMin = .158f;    // geste le plus court
};

inline Profil profil(Niveau n, Commande c) {
    Profil p;
    p.niveau = n; p.commande = c;
    const bool d = n == Niveau::Debutant;
    p.reaction = d ? .40f : .28f;      p.reactionEcart = d ? .08f : .05f;
    p.lectureBiais = d ? .30f : 0.f;   p.lectureEcart = d ? .30f : .12f;
    p.compteMurs = !d;                 p.anticipe = !d;
    p.visee = d ? .35f : .60f;
    p.inattention = d ? .02f : .005f;
    p.hesitation = d ? .12f : .03f;
    p.reprise = d ? 1.2f : .6f;        p.repriseEcart = d ? .4f : .2f;
    switch (c) {
        case Commande::Souris:
            p.debit = d ? 3.0f : 4.5f; p.precision = d ? 8.f : 4.f; p.retard = .04f; p.vitesseMain = 6000.f; break;
        case Commande::Pouce:
            p.debit = d ? 2.0f : 3.5f; p.precision = d ? 18.f : 10.f; p.retard = .06f; p.vitesseMain = 3500.f; break;
        case Commande::StickPosition:
            p.debit = d ? 2.69f : 3.19f; p.precision = d ? 16.f : 10.f; p.retard = .05f; p.vitesseMain = 2400.f; break;
        case Commande::StickVitesse:
            p.debit = d ? 1.68f : 2.01f; p.precision = d ? 14.f : 9.f; p.retard = .05f; p.vitesseMain = 6000.f;
            p.demiCourses = 1.65f; break; // la vitre du jeu : 1,65 demi-course par seconde
    }
    return p;
}

// Ce qu'un joueur voit.
struct Vue {
    float bouleX = 0, bouleY = 0;     // centre de la boule
    float profondeur = 0;             // distance devant la vitre
    float vitesseX = 0, vitesseY = 0; // cm/s, de côté
    float vitesseProfondeur = 0;      // cm/s ; négative : elle revient
    float vitreX = 0, vitreY = 0;     // centre de la vitre
    float murX = 333, murY = 172;     // le centre de la boule rebondit à ±murX, ±murY
    float courseX = 297, courseY = 155; // le centre de la vitre va de −course à +course
    float portee = 145;               // demi-côté de la vitre + rayon de la boule
    bool collee = false;              // boule tenue sur la vitre : elle attend le lancer
    bool enJeu = true;                // faux pendant l'envol : rien à rattraper
};

struct Geste {
    float x = 0, y = 0;  // place de la vitre, cm
    bool lancer = false; // clic, ou doigt levé
};

class Pilote {
public:
    Pilote() = default;
    Pilote(const Profil& p, std::uint64_t graine) { reprendre(p, graine); }

    void reprendre(const Profil& p, std::uint64_t graine) {
        *this = Pilote();
        p_ = p; alea_ = graine * 0x9E3779B97F4A7C15ull + 0x1234567ull;
        retard_ = std::clamp(int(p.retard * 120.f + .5f), 0, kFile - 1);
    }

    Geste pas(const Vue& v) {
        if (!pret_) {
            pret_ = true; file_.fill(v);
            baseX_ = finX_ = mainX_ = v.vitreX; baseY_ = finY_ = mainY_ = v.vitreY;
        }
        tete_ = (tete_ + 1) % kFile; file_[tete_] = v;
        const Vue& vu = file_[(tete_ - retard_ + kFile) % kFile]; // ce qu'il a sous les yeux
        const float t = float(++n_) * kPas;
        bool lancer = false;

        if (!vu.enJeu) {                 // envol : il regarde
            suit_ = false; decision_ = kJamais; sens_ = 0; colleeVue_ = false; aEch_ = false;
        } else if (vu.collee) {          // boule tenue : il la relance après un temps
            if (!colleeVue_) { colleeVue_ = true; lancer_ = t + std::max(.25f, gauss(p_.reprise, p_.repriseEcart)); }
            suit_ = false; decision_ = kJamais; sens_ = 0; aEch_ = false;
            lancer = t >= lancer_;
        } else {
            colleeVue_ = false;
            const int sens = vu.vitesseProfondeur > 0 ? 1 : -1;
            if (sens != sens_) {
                if (sens > 0 || sens_ == 0) nouvelleBoule(t);
                if (sens < 0 && !p_.anticipe && !distrait_) decision_ = t + reaction() + hesite_;
                sens_ = sens; sx_ = signe(vu.vitesseX); sy_ = signe(vu.vitesseY);
            }
            // Rebond de côté qu'il n'avait pas prévu : il lui faut le temps de comprendre.
            const int sx = signe(vu.vitesseX), sy = signe(vu.vitesseY);
            if ((sx != sx_ || sy != sy_) && sens < 0 && !p_.compteMurs) {
                gel_ = t + p_.surprise * reaction(); aEch_ = false;
            }
            sx_ = sx; sy_ = sy;

            if (!suit_ && t >= decision_) {  // premier geste
                suit_ = true; decision_ = kJamais;
                float cx, cy; cible(vu, cx, cy);
                planifier(t, cx, cy, tempsLibre(vu), vu);
                echX_ = cx; echY_ = cy; aEch_ = true; correction_ = t + p_.correction;
            } else if (suit_ && t >= correction_) { // corrections : l'œil a toujours 116 ms d'avance sur la main
                correction_ = t + p_.correction;
                if (aEch_) planifier(t, echX_, echY_, tempsLibre(vu), vu);
                if (t >= gel_) { cible(vu, echX_, echY_); aEch_ = true; }
            }
        }
        bouger(t, v);
        return {mainX_, mainY_, lancer};
    }

    // Pour les mesures : où il croit que la boule arrivera (sans la visée de côté).
    bool suit() const { return suit_; }

private:
    static constexpr int kFile = 32, kGestes = 16;
    static constexpr float kJamais = 1e30f;
    struct Sous { float dx = 0, dy = 0, debut = 0, duree = 1; };

    static int signe(float x) { return x > 0 ? 1 : x < 0 ? -1 : 0; }
    static float replier(float x, float l) { // rebonds parfaits entre −l et +l
        if (l <= 0) return 0;
        float y = std::fmod(x + l, 4 * l); if (y < 0) y += 4 * l;
        return y <= 2 * l ? y - l : 3 * l - y;
    }
    float hasard() { // [0,1)
        std::uint64_t z = (alea_ += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; z ^= z >> 31;
        return float(z >> 40) * (1.f / 16777216.f);
    }
    float gauss(float moyenne, float ecart) {
        if (reserve_) { reserve_ = false; return moyenne + ecart * gardee_; }
        const float u = std::max(hasard(), 1e-7f), w = hasard() * 6.2831853f, r = std::sqrt(-2.f * std::log(u));
        gardee_ = r * std::sin(w); reserve_ = true;
        return moyenne + ecart * r * std::cos(w);
    }
    float reaction() { return std::max(.12f, gauss(p_.reaction, p_.reactionEcart)); }

    void nouvelleBoule(float t) { // elle vient de partir : ce qu'il fera de celle-ci
        errX_ = std::clamp(gauss(p_.lectureBiais, p_.lectureEcart), -1.f, 1.f);
        errY_ = std::clamp(gauss(p_.lectureBiais, p_.lectureEcart), -1.f, 1.f);
        viseX_ = (hasard() * 2 - 1) * p_.visee; viseY_ = (hasard() * 2 - 1) * p_.visee;
        distrait_ = hasard() < p_.inattention;
        hesite_ = hasard() < p_.hesitation ? p_.hesitationMin + hasard() * (p_.hesitationMax - p_.hesitationMin) : 0.f;
        suit_ = false; aEch_ = false; gel_ = 0;
        decision_ = p_.anticipe && !distrait_ ? t + reaction() + hesite_ : kJamais;
    }

    // Temps qu'il reste à la main, vu d'ici.
    float tempsLibre(const Vue& vu) const {
        if (vu.vitesseProfondeur >= 0) return 1e9f;
        return vu.profondeur / -vu.vitesseProfondeur - float(retard_) * kPas - .02f;
    }

    // Où il veut mettre la vitre.
    void cible(const Vue& vu, float& cx, float& cy) const {
        float px = vu.bouleX, py = vu.bouleY;
        if (vu.vitesseProfondeur < 0) {           // elle revient : il prévoit l'arrivée
            const float reste = vu.profondeur / -vu.vitesseProfondeur;
            px += vu.vitesseX * reste * (1 - errX_); py += vu.vitesseY * reste * (1 - errY_);
            if (p_.compteMurs) { px = replier(px, vu.murX); py = replier(py, vu.murY); }
        }                                           // elle s'éloigne : il la suit des yeux et de la main
        px = std::clamp(px, -vu.murX, vu.murX); py = std::clamp(py, -vu.murY, vu.murY);
        cx = std::clamp(px - viseX_ * vu.portee, -vu.courseX, vu.courseX);
        cy = std::clamp(py - viseY_ * vu.portee, -vu.courseY, vu.courseY);
    }

    void vitesses(const Vue& vu, float& vx, float& vy) const {
        vx = vy = p_.vitesseMain;
        if (p_.demiCourses > 0) { vx = p_.demiCourses * vu.courseX; vy = p_.demiCourses * vu.courseY; }
        vx = std::max(vx, 1.f); vy = std::max(vy, 1.f);
    }

    // Un nouveau geste vers (cx,cy), ajouté à ceux en cours.
    void planifier(float t, float cx, float cy, float libre, const Vue& vu) {
        int garde = 0;                            // ranger les gestes finis
        for (int i = 0; i < nGestes_; ++i) {
            const Sous& g = gestes_[i];
            if (t >= g.debut + g.duree) { baseX_ += g.dx; baseY_ += g.dy; } else gestes_[garde++] = g;
        }
        nGestes_ = garde;
        const float dx0 = cx - finX_, dy0 = cy - finY_, dist = std::hypot(dx0, dy0);
        const bool cibleBouge = !aBut_ || std::hypot(cx - butX_, cy - butY_) > p_.precision;
        const bool retouche = nGestes_ == 0 && dist > 1.5f * p_.precision; // il voit qu'il s'est posé à côté
        if (!cibleBouge && !retouche) return;
        butX_ = cx; butY_ = cy; aBut_ = true;
        if (dist < 1.f) return;
        float vx, vy; vitesses(vu, vx, vy);
        // Durée : le temps d'être précis, sauf si la boule arrive avant.
        float duree = std::log2(dist / (4.133f * p_.precision) + 1.f) / p_.debit;
        duree = std::max({std::min(duree, libre), p_.gesteMin, std::fabs(dx0) / vx, std::fabs(dy0) / vy});
        // Fitts à l'envers : moins de temps, plus d'écart.
        const float fitts = dist / (std::pow(2.f, p_.debit * duree) - 1.f) / 4.133f;
        const float ecart = std::min(dist * .5f, std::max(p_.precision, fitts));
        if (nGestes_ == kGestes) { baseX_ += gestes_[0].dx; baseY_ += gestes_[0].dy; // ne devrait pas arriver
            for (int i = 1; i < kGestes; ++i) gestes_[i - 1] = gestes_[i]; --nGestes_; }
        Sous g; g.dx = dx0 + gauss(0, ecart); g.dy = dy0 + gauss(0, ecart); g.debut = t; g.duree = duree;
        gestes_[nGestes_++] = g; finX_ += g.dx; finY_ += g.dy;
    }

    // La main suit ses gestes (profil « à secousse minimale »), sans dépasser sa vitesse ni la course.
    void bouger(float t, const Vue& v) {
        float qx = baseX_, qy = baseY_;
        for (int i = 0; i < nGestes_; ++i) {
            const Sous& g = gestes_[i];
            const float u = std::clamp((t - g.debut) / g.duree, 0.f, 1.f), s = u * u * u * (10 - 15 * u + 6 * u * u);
            qx += g.dx * s; qy += g.dy * s;
        }
        float vx, vy; vitesses(v, vx, vy);
        mainX_ += std::clamp(qx - mainX_, -vx * kPas, vx * kPas);
        mainY_ += std::clamp(qy - mainY_, -vy * kPas, vy * kPas);
        mainX_ = std::clamp(mainX_, -v.courseX, v.courseX); mainY_ = std::clamp(mainY_, -v.courseY, v.courseY);
    }

    Profil p_{};
    std::uint64_t alea_ = 1; bool reserve_ = false; float gardee_ = 0;
    std::array<Vue, kFile> file_{}; int tete_ = 0, retard_ = 0; long n_ = 0; bool pret_ = false;
    // la boule en cours
    int sens_ = 0, sx_ = 0, sy_ = 0;
    float errX_ = 0, errY_ = 0, viseX_ = 0, viseY_ = 0, hesite_ = 0; bool distrait_ = false;
    float decision_ = kJamais, gel_ = 0, correction_ = 0; bool suit_ = false;
    float echX_ = 0, echY_ = 0; bool aEch_ = false;
    bool colleeVue_ = false; float lancer_ = kJamais;
    // la main
    float baseX_ = 0, baseY_ = 0, finX_ = 0, finY_ = 0, butX_ = 0, butY_ = 0, mainX_ = 0, mainY_ = 0; bool aBut_ = false;
    std::array<Sous, kGestes> gestes_{}; int nGestes_ = 0;
};

} // namespace humain
