// Banc sans GPU. Après la construction de Mindball, sourcer env.sh puis « banc banc-libre ».
// Chaque cas prépare son couloir, son tir ou une transition précise.
// Pas de simulation de remplacement : Partie::pas traite les vrais contacts.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>
#define private public
#include "Partie.hpp"
#undef private
#include "Son.hpp"
#include "essai/trip/DessinTrip.hpp"
#include "essai/trip/Geometrie.hpp"
#include "essai/trip/rencontres/Plateformes.hpp"

namespace {
constexpr float rayon = FRicocheyOriginalArtSpec::BallGameplayRadius;
bool proche(double a, double b) { return std::abs(a - b) < .001; }
#define VERIFIER(test) do { if (!(test)) { std::fprintf(stderr, "%s, ligne %d : %s\n", __func__, __LINE__, #test); return false; } } while (false)

// L'ouverture à x = 200 ne laisse pas passer un tir dans l'axe.
void mur(FRicocheyStageData& section, float z, float x) {
    FRicocheyGateData g;
    g.Id = "banc-libre"; g.Z = z; g.Thickness = 80;
    FRicocheyHoleData h;
    h.X = x; h.Width = h.Height = 180;
    g.Holes.Add(h);
    section.Gates.Add(g);
}

// Comparer le plan de contact avec les objets effectivement envoyés au rendu.
bool faceDessinee(Partie& jeu, float z, scene::Surface matiere) {
    scene::Scene sc;
    sc.construire(jeu, 1710, 1107, false, false);
    jeutrip::dessiner(sc, jeu);
    for (const auto& o : sc.objets) {
        const auto& p = o.pose;
        if (int(p.centre.w) != matiere || p.teinte.w <= 0.f) continue;
        if (matiere == scene::Porte && proche(p.centre.z, z)) {
            const auto& g = sc.portes.at(size_t(o.porte));
            for (const auto& h : g.trous)
                VERIFIER(!FRicocheyLevelPack::OpeningAdmits(h, FVector2D::ZeroVector, rayon));
            return true;
        }
        if (matiere == scene::Obstacle && proche(p.centre.z - p.taille.z * .5f, z)
            && proche(p.centre.x, 0) && proche(p.centre.y, 0)) return true;
    }
    return false;
}

// Balayer les deux sens, y compris derrière le douzième solide du tampon
// de relief. Les parois sont délibérément insérées dans le désordre.
bool obstacleChose(){
    scene::Scene sc;
    sc.vue.monde={462,260,0,0};
    for(int i=14;i>=0;--i){
        auto& p=sc.poser(scene::Bloc,scene::Obstacle,{0,0,800.f+i*820.f},{180,160,160},{1,1,1,1});
        p.angles={0,0,25};
    }
    sc.poser(scene::Bloc,scene::Porte,{0,0,2080},{1,1,1},{1,1,1,1});
    sc.objets.back().porte=0;
    sc.portes.push_back({0,462,260,110,{}});
    int poses=0;
    for(int z=0;z<=4800;z+=10)for(int n=1;n<=100;++n){
        const auto place=imagetrip::placeChose(sc,float(z),n*.01f);
        VERIFIER(place.visible>=0.f && place.visible<=1.f);
        if(place.visible==0.f)continue;
        ++poses;
        VERIFIER(place.avant>=50.f && place.arriere-place.avant>=430.f);
        for(int i=0;i<15;++i){
            const float milieu=800.f+i*820.f-z;
            VERIFIER(place.arriere<=milieu-80.f || place.avant>=milieu+80.f);
        }
        VERIFIER(place.arriere<=2080.f-z || place.avant>=2190.f-z);
    }
    VERIFIER(poses>45000);
    std::printf("Créature, %d intervalles libres contrôlés entre 15 blocs et une cloison\n",poses);
    // Les dimensions d'une porte sont des demi-étendues, contrairement au bloc.
    // À 90° sur Y, c'est la largeur qui devient la profondeur, même après Z.
    sc.objets.erase(sc.objets.begin(),sc.objets.end()-1);
    sc.objets.back().pose.angles={0,90,14};
    const auto pres=imagetrip::calculerLoge(sc,0,1);
    const auto loin=imagetrip::calculerLoge(sc,0,.01f);
    VERIFIER(proche(pres.arriere,2080-462-36) && proche(loin.avant,2080+462+36));
    VERIFIER(pres.actif && pres.visible>0 && loin.actif && loin.visible>0);
    FRicocheyHoleData trou;
    trou.Width=3.1f*sc.vue.monde.x;trou.Height=3.1f*sc.vue.monde.y;
    sc.portes.back().trous.Add(trou);
    const auto libre=imagetrip::calculerLoge(sc,0,1);
    VERIFIER(proche(libre.avant,50) && proche(libre.arriere,5300));
    imagetrip::Tampon t{};
    t.u.chose=1;
    imagetrip::placerChose(t,sc);
    VERIFIER(proche(t.loge[2],1) && proche(t.loge[3],480));
    t.u.chose=.004f;
    imagetrip::placerChose(t,sc);
    VERIFIER(t.loge[2]==0);
    return true;
}

// Accélération tenue, mur plein face à la balle. Rater plusieurs fois
// ne déplace ni le mur ni la limite de la vitre. Une traversée les libère.
bool verrou(bool multiple){
    Partie jeu{ERicocheyBareme::Ferro};
    VERIFIER(jeu.demarrerTrip());
    trip::recommencer(trip::courant());
    jeu.fenetre(1440,900);
    jeu.viderCouloirTrip();
    jeu.Trip.attente=jeu.Trip.prochainAnneau=60.f;
    auto& section=jeu.LevelPack.Stage(jeu.CurrentStageIndex);
    section.Span=12000;
    mur(section,1500,200);
    jeu.ResetGateTraversalState();
    auto& s=jeu.Simulation.etatEssai();
    s.bBallStuck=s.bServiceDiffere=false;
    s.Ball=s.BallVelocity=s.BallSpin=FVector2D::ZeroVector;
    s.BallDepth=1;s.BallDepthVelocity=jeutrip::kDepart.vitesse;
    FRicocheyInputFrame in{};
    in.bAdvance=in.bBoost=in.bPaddleAbsolute=true;
    int rebonds=0;
    for(int i=0;i<720;++i){
        jeu.pas(in);
        for(auto& c:jeu.contactsVisuels())if(c.genre==ContactVisuel::Porte)++rebonds;
        VERIFIER(jeu.Trip.murs.empty()&&section.Gates[0].Holes[0].Width==180);
        VERIFIER(s.Travel<=830.001);
    }
    const auto halte=s.Travel;
    VERIFIER(rebonds>=2&&proche(halte,830.)&&s.Speed==0.f);
    const FVector2D axe{200./(jeu.monde().X-rayon),0};
    s.Ball=multiple?FVector2D::ZeroVector:axe;
    s.BallDepth=1;s.BallDepthVelocity=jeutrip::kDepart.vitesse;
    s.BallVelocity=s.BallSpin=FVector2D::ZeroVector;
    jeu.ResetGateTraversalState();
    if(multiple){
        FRicocheySimExtraBall extra;
        extra.Ball=axe;extra.BallDepth=1;extra.BallDepthVelocity=jeutrip::kDepart.vitesse;
        s.ExtraBalls.Add(extra);s.ExtraBalls.Add(extra);
    }
    int paiements=0;
    for(int i=0;i<130;++i){
        jeu.pas(in);
        for(auto& e:jeu.evenements())if(e.Type==ERicocheySimEvent::GatePass)++paiements;
        if(!paiements)VERIFIER(proche(s.Travel,halte));
        if(jeu.Trip.passage==0.f){
            const auto profondeur=multiple?s.ExtraBalls[0].BallDepth:s.BallDepth;
            VERIFIER(profondeur+halte>=1500+80+rayon);
        }
    }
    VERIFIER(paiements==1&&jeu.Trip.murs.size()==1&&s.Travel>halte+30.);
    std::printf("Mur, %d rebonds à vide, arrêt à %.1f, %d passage payé, reprise à %.1f%s\n",
        rebonds,halte,paiements,s.Travel,multiple?" (deux autres billes simultanées)":"");
    return true;
}

// Même avec une baie élargie au maximum, un tir contre le bord plein ne
// libère pas la route. Seul le placement de départ est imposé à chaque tir.
bool insister() {
    Partie jeu{ERicocheyBareme::Ferro};
    VERIFIER(jeu.demarrerTrip());
    trip::recommencer(trip::courant());
    jeu.fenetre(1440,900);
    jeu.viderCouloirTrip();
    jeu.Trip.attente=jeu.Trip.prochainAnneau=60.f;
    auto& section=jeu.LevelPack.Stage(jeu.CurrentStageIndex);
    section.Span=12000;
    mur(section,1500,200);
    auto& trou=section.Gates[0].Holes[0];
    auto& s=jeu.Simulation.etatEssai();
    s.Travel=830.;
    s.Speed=0;
    s.bBallStuck=s.bServiceDiffere=false;
    FRicocheyInputFrame in{};
    in.bAdvance=in.bBoost=in.bPaddleAbsolute=true;
    const auto tirer=[&](double x){
        s.Ball={x,0};s.BallVelocity=s.BallSpin=FVector2D::ZeroVector;
        s.BallDepth=1;s.BallDepthVelocity=jeutrip::kDepart.vitesse;
        jeu.ResetGateTraversalState();
    };
    for(unsigned k=1;k<=15;++k){
        tirer(-.76);
        int chocs=0,apres=0;
        for(int i=0;i<160 && apres<36;++i){
            const float largeur=trou.Width;
            jeu.pas(in);
            for(const auto& c:jeu.contactsVisuels())if(c.genre==ContactVisuel::Porte)++chocs;
            for(const auto& e:jeu.evenements())VERIFIER(e.Type!=ERicocheySimEvent::GatePass);
            VERIFIER(jeu.Trip.murs.empty()&&jeu.Trip.passage<0&&jeu.Trip.verrou);
            VERIFIER(proche(s.Travel,830.)&&proche(section.Gates[0].Z,1500.));
            VERIFIER(trou.Width>=largeur&&trou.Width-largeur<2.f);
            if(k<=6)VERIFIER(trou.Width==180&&trou.Height==180);
            if(chocs)++apres;
        }
        VERIFIER(chocs==1&&apres==36&&s.BallDepthVelocity<0&&s.BallDepth>1);
        VERIFIER(jeu.Trip.patience.impacts==k);
        if(k==7)VERIFIER(trou.Width>180&&jeu.Trip.patience.fraction<.125f);
        const auto h=FRicocheyLevelPack::EffectiveOpening(trou,jeu.temps(),jeu.monde());
        scene::Scene sc;
        sc.construire(jeu,1440,900,false,false);
        jeutrip::dessiner(sc,jeu);
        VERIFIER(!sc.portes.empty()&&sc.portes.front().trous.Num()==1);
        const auto& vue=sc.portes.front().trous[0];
        VERIFIER(proche(h.Width,vue.Width)&&proche(h.Height,vue.Height));
        VERIFIER(proche(h.X,vue.X)&&proche(h.Y,vue.Y));
        VERIFIER(!FRicocheyLevelPack::OpeningAdmits(vue,{-.76*(jeu.monde().X-rayon),0},rayon));
    }
    VERIFIER(jeu.Trip.patience.fraction==1.f);
    const auto h=FRicocheyLevelPack::EffectiveOpening(trou,jeu.temps(),jeu.monde());
    tirer(h.X/(jeu.monde().X-rayon));
    int paiements=0,signaux=0;
    for(int i=0;i<130;++i){
        jeu.pas(in);
        for(const auto& e:jeu.evenements())if(e.Type==ERicocheySimEvent::GatePass)++paiements;
        if(jeu.Trip.passage==0.f){
            ++signaux;
            VERIFIER(paiements==1&&s.BallDepth+s.Travel>=1580+rayon);
        }
        if(!paiements)VERIFIER(jeu.Trip.murs.empty()&&proche(s.Travel,830.));
    }
    VERIFIER(paiements==1&&signaux==1&&jeu.Trip.murs.size()==1&&s.Travel>860.);
    VERIFIER(!jeu.Trip.patience.impacts&&!jeu.Trip.verrou);
    std::printf("15 tirs excentrés sans passage, baie de 180 à %.1f cm, 1 traversée, 1 signal et 1 paiement\n",h.Width);
    return true;
}

enum class Trajet { Vide, Mur, Percee, Aide };
bool tir(Trajet trajet, bool avance) {
    Partie jeu{ERicocheyBareme::Ferro};
    VERIFIER(jeu.demarrerTrip());
    trip::recommencer(trip::courant());
    jeu.fenetre(1710, 1107);
    jeu.viderCouloirTrip();
    jeu.Trip.attente = jeu.Trip.prochainAnneau = 60.f;
    auto& section = jeu.LevelPack.Stage(jeu.CurrentStageIndex);
    section.Span = 12000;
    const bool vide = trajet == Trajet::Vide, percee = trajet == Trajet::Percee;
    const float face = vide ? 8000.f : percee ? 3500.f : 2200.f;
    if (trajet == Trajet::Mur) mur(section, face, 200);
    if (trajet == Trajet::Aide) {
        mur(section, face, 0);
        // Une ouverture déjà engagée ne compte pas comme un tir.
        jeu.Trip.murs.push_back({jeu.PositionInfini*64ULL+1ULL,.45f,1.f,1.f,false});
    }
    if (percee) {
        for (float z : {1250.f, 1950.f, 2650.f}) mur(section, z, 0);
        FRicocheyObstacleData bloc;
        bloc.Id = "banc-bloc"; bloc.Z = face; bloc.bBreakable = false;
        section.Obstacles.Add(bloc);
    }
    jeu.ResetGateTraversalState();
    auto& s = jeu.Simulation.etatEssai();
    s.Ball = s.BallVelocity = s.BallSpin = FVector2D::ZeroVector;
    s.bBallStuck = s.bServiceDiffere = false;
    s.BallDepth = 1.f; s.BallDepthVelocity = jeutrip::kDepart.vitesse;
    FRicocheyInputFrame commande{};
    commande.bAdvance = avance;
    int passages = 0;
    for (int i = 0; i < 12 * 120; ++i) {
        const double avant = s.Travel + s.BallDepth;
        const float profondeur = s.BallDepth;
        jeu.pas(commande);
        const double z = s.Travel + s.BallDepth;
        VERIFIER(!s.bBallStuck && !s.bServiceDiffere && !jeu.Trip.abri);
        for (const auto& e : jeu.evenements()) {
            using E = ERicocheySimEvent;
            VERIFIER(e.Type != E::FarBounce && e.Type != E::PaddleCatch && e.Type != E::PaddleMiss);
            if (e.Type == E::GatePass) {
                VERIFIER(percee && passages < 3);
                const auto& g = section.Gates[passages++];
                const float sortie = g.Z + g.Thickness + rayon;
                VERIFIER(avant < sortie && z >= sortie);
            }
        }
        VERIFIER(jeu.Trip.percees == passages);
        if(trajet==Trajet::Aide && z>face+180.){
            VERIFIER(passages==0 && jeu.Trip.aventure.bonus.gagnes==0 && jeu.Trip.aventure.laches==0);
            std::puts("Aucune récompense sur une ouverture automatique");
            return true;
        }
        if(percee){
            const auto& a=jeu.Trip.aventure;
            VERIFIER(a.bonus.gagnes == 3*passages*(passages+1)/2);
            VERIFIER(a.percee.serie == unsigned(passages) && a.percee.gain == 3*passages);
            if(passages==3)VERIFIER(a.laches>=1 && a.percee.objet);
        }
        if (!jeu.contactsVisuels().IsEmpty()) {
            VERIFIER(!vide && jeu.contactsVisuels().Num() == 1);
            const auto& choc = jeu.contactsVisuels()[0];
            VERIFIER(choc.genre == (percee ? ContactVisuel::Obstacle : ContactVisuel::Porte));
            VERIFIER(proche(choc.surface, face) && proche(z, face - rayon - .5));
            VERIFIER(faceDessinee(jeu, face, percee ? scene::Obstacle : scene::Porte));
            VERIFIER(s.BallDepthVelocity < 0 && s.BallDepth > 986 && passages == (percee ? 3 : 0));
            std::printf("%s à %.0f cm, retour à %.1f cm de la raquette, %d passages, %d trouvaille(s)\n",
                        percee ? "Bloc" : "Mur", face, s.BallDepth, passages, int(jeu.Trip.aventure.laches));
            return true;
        }
        VERIFIER(s.BallDepthVelocity > 0 && z > avant);
        if (vide) VERIFIER(s.BallDepth > profondeur);
        if (vide && z >= face) {
            VERIFIER(s.BallDepth > 2060);
            std::printf("Vide, avance %d, %.1f cm parcourus, %.1f cm devant la raquette, aucun retour\n", avance, z, s.BallDepth);
            return true;
        }
    }
    std::fprintf(stderr, "Délai dépassé avant %.0f cm\n", face);
    return false;
}

// Perdre une balle ne doit ni fabriquer un trajet entre deux boules, ni
// dispenser les survivantes de heurter les vraies faces, même après 34 m.
bool multiballe(bool releve) {
    Partie jeu{ERicocheyBareme::Ferro};
    VERIFIER(jeu.demarrerTrip());
    trip::recommencer(trip::courant());
    jeu.fenetre(1710, 1107);
    jeu.viderCouloirTrip();
    auto& section = jeu.LevelPack.Stage(jeu.CurrentStageIndex);
    section.Span = 12000;
    const float face = releve ? 650.f : 3800.f;
    mur(section, face, 200);
    jeu.ResetGateTraversalState();
    auto& s = jeu.Simulation.etatEssai();
    s.bBallStuck = s.bServiceDiffere = false;
    s.BallVelocity = s.BallSpin = FVector2D::ZeroVector;
    const float vitesse = jeutrip::kDepart.vitesse;
    const FVector2D horsVitre{.88, .72};
    s.Ball = releve ? horsVitre : FVector2D::ZeroVector;
    s.BallDepth = releve ? 1.f : 300.f;
    s.BallDepthVelocity = releve ? -vitesse : vitesse;
    if (!releve) {
        FRicocheySimExtraBall perdue;
        perdue.Ball = horsVitre; perdue.BallDepth = 1; perdue.BallDepthVelocity = -vitesse;
        s.ExtraBalls.Add(perdue);
    }
    FRicocheySimExtraBall autre;
    autre.BallDepth = releve ? 1100.f : face - rayon - .25f;
    autre.BallDepthVelocity = vitesse;
    s.ExtraBalls.Add(autre);
    FRicocheyInputFrame commande{};
    commande.bPaddleAbsolute = true;
    jeu.pas(commande);
    for (const auto& e : jeu.evenements()) VERIFIER(e.Type != ERicocheySimEvent::FarBounce);
    if (releve) {
        VERIFIER(s.ExtraBalls.IsEmpty() && jeu.contactsVisuels().IsEmpty());
        VERIFIER(s.BallDepthVelocity > 0 && s.BallDepth > 1100);
        std::puts("Relève sans collision fictive entre la boule manquée et sa remplaçante");
    } else {
        VERIFIER(s.ExtraBalls.Num() == 1 && s.ExtraBalls[0].BallDepthVelocity < 0);
        VERIFIER(proche(s.Travel + s.ExtraBalls[0].BallDepth, face - rayon - .5));
        VERIFIER(faceDessinee(jeu, face, scene::Porte));
        std::puts("Seconde boule au contact exact du mur à 38 m après la perte de la première");
    }
    return true;
}

bool atterrissage(bool prise) {
    using P = trip::Phase;
    Partie jeu{ERicocheyBareme::Ferro};
    VERIFIER(jeu.demarrerTrip());
    auto& e = trip::courant();
    trip::recommencer(e);
    jeu.fenetre(1710, 1107);
    jeu.viderCouloirTrip();
    auto& s = jeu.Simulation.etatEssai();
    s.bBallStuck = s.bServiceDiffere = false;
    s.BallDepth = 200; s.BallDepthVelocity = jeutrip::kDepart.vitesse;
    e.aube = 0; e.phase = P::Envol; e.genre = trip::Genre::Prisme;
    jeu.Trip.phase = P::Montee;
    FRicocheyInputFrame commande{};
    commande.bLaunch = commande.bAdvance = true;
    for (int i = 0; i < 120; ++i) {
        jeu.pas(commande);
        VERIFIER(e.phase == P::Envol && jeu.Trip.abri && s.bServiceDiffere && s.BallDepthVelocity == 0);
    }
    if (prise) { VERIFIER(trip::prendre(e, trip::Genre::Dub, 0, 0, 0)); }
    else e.envol = .99999f;
    int retour = 0;
    for (int i = 0; jeu.Trip.abri && i < 600; ++i) {
        jeu.pas(commande);
        VERIFIER(s.BallDepthVelocity == 0 && jeu.contactsVisuels().IsEmpty());
        if (e.phase == P::Retour) {
            VERIFIER(jeu.Trip.abri && s.bServiceDiffere && !s.bBallStuck);
            ++retour;
        }
    }
    VERIFIER(prise ? e.phase == P::Montee && retour == 0 : e.phase == P::Sobre && retour >= int(trip::kRetour * 120));
    VERIFIER(!jeu.Trip.abri && !s.bServiceDiffere && s.bBallStuck && proche(s.BallDepth, 1));
    jeu.pas(commande);
    VERIFIER(!s.bBallStuck && s.BallDepthVelocity > 0);
    std::printf("Sommet avec prise %d, %d pas de retour sans tir, prochain service sur la vitre\n", prise, retour);
    return true;
}

// Les six tirs franchissent le fond dans toutes les combinaisons possibles.
// Après la relève, la boule reprend aussi l'effet et la trajectoire de la dernière survivante.
bool sortiesSimultanees() {
    Partie jeu{ERicocheyBareme::Ferro};
    VERIFIER(jeu.demarrerTrip());
    trip::recommencer(trip::courant());
    jeu.fenetre(1710, 1107);
    auto& t = jeu.Trip;
    t.aventure.robot = true;
    auto& r = t.aventure.boss;
    auto& s = jeu.Simulation.etatEssai();
    for (unsigned masque = 0; masque < 64; ++masque) {
        rencontre::commencer(r, rencontre::kButin, rencontre::butin::fiche, 0, 17, {});
        r.phase = rencontre::Rencontre::Joue; // arène sans cibles, sans action de fiche
        s.ExtraBalls.Reset();
        s.bBallStuck = s.bServiceDiffere = false;
        const auto placer = [&](auto& b, int i) {
            b.Ball = {.05 * i, -.02 * i};
            b.BallVelocity = {0, 0};
            b.BallSpin = {double(i), -double(i)};
            b.BallDepth = (masque & (1u << i)) ? 1751.f : 1750.f - i;
            b.BallDepthVelocity = 950.f;
        };
        placer(s, 0);
        std::vector<int> gardees;
        for (int i = 1; i < 6; ++i) {
            FRicocheySimExtraBall extra;
            placer(extra, i);
            s.ExtraBalls.Add(extra);
            if (!(masque & (1u << i))) gardees.push_back(i);
        }
        const int sorties = t.bilan.sortiesArene;
        jeu.apresRencontreTrip();
        VERIFIER(t.bilan.sortiesArene == sorties + int(masque & 1u));
        VERIFIER(s.bServiceDiffere == (masque == 63));
        if (masque == 63) {
            VERIFIER(proche(jeu.Simulation.loisTrip().attente, .18));
            VERIFIER(s.ExtraBalls.IsEmpty());
            continue;
        }
        const int principale = (masque & 1u) ? gardees.back() : 0;
        if (masque & 1u) gardees.pop_back();
        VERIFIER(s.BallSpin.X == principale && s.BallSpin.Y == -principale);
        VERIFIER(s.BallDepth == 1750.f - principale && r.avant[0].z == s.BallDepth);
        VERIFIER(s.ExtraBalls.Num() == int(gardees.size()));
        for (int i = 0; i < s.ExtraBalls.Num(); ++i) {
            const auto& b = s.ExtraBalls[i];
            VERIFIER(b.BallSpin.X == gardees[size_t(i)]);
            VERIFIER(r.avant[size_t(i+1)].z == b.BallDepth && b.BallDepth == 1750.f - b.BallSpin.X);
        }
    }
    std::puts("64 sorties simultanées, relève, effet et trajectoires intacts");
    return true;
}

bool coffre() {
    rencontre::Rencontre salle;
    rencontre::Monde monde;
    rencontre::commencer(salle, 0, rencontre::plateformes::fiche, 0, 12, monde);
    auto* c = salle.premiere(rencontre::plateformes::Cache);
    VERIFIER(c && c->cachee && !c->solide);
    salle.phase = rencontre::Rencontre::Joue;
    rencontre::Boule b{c->x, c->y, c->z - c->lz - monde.rayon - 3, 0, 0, 1150, true};
    salle.avant[0] = b;
    b.z += 8;
    rencontre::avancer(salle, monde, {}, &b, 1, 1.f / 120);
    VERIFIER(b.vz > 0 && c->genre == rencontre::plateformes::Coffret && !c->cachee && c->solide);
    std::puts("Coffre secret révélé sans renvoi invisible");
    return true;
}

bool bloc() {
    using Point = std::array<float, 3>;
    struct Sommet { Point p, n; };
    const auto m = jeutrip::blocBiseaute<Sommet>();
    VERIFIER(m.size() == 300 * 3);
    std::map<Point, Point> normales;
    std::map<std::pair<Point, Point>, int> aretes;
    for (size_t i = 0; i < m.size(); i += 3) {
        const auto& a = m[i].p; const auto& b = m[i + 1].p; const auto& c = m[i + 2].p;
        double orientation = 0;
        for (int j = 0; j < 3; ++j) {
            const int k = (j + 1) % 3, l = (j + 2) % 3;
            orientation += a[j] * ((b[k] - a[k]) * (c[l] - a[l]) - (c[k] - a[k]) * (b[l] - a[l]));
            const auto& v = m[i + j];
            double norme = 0, sens = 0;
            for (int d = 0; d < 3; ++d) {
                VERIFIER(std::abs(v.p[d]) <= .500001f);
                norme += v.n[d] * v.n[d]; sens += v.n[d] * v.p[d];
            }
            VERIFIER(proche(norme, 1.) && sens > 0.);
            const auto [it, nouveau] = normales.emplace(v.p, v.n);
            VERIFIER(nouveau || it->second == v.n);
            VERIFIER(++aretes[std::make_pair(v.p, m[i + k].p)] == 1);
        }
        VERIFIER(orientation > 0.); // triangle ni inversé ni dégénéré
    }
    for (const auto& [e, n] : aretes) VERIFIER(aretes.contains({e.second, e.first}));
    VERIFIER(normales.size() == 152 && aretes.size() == 900);
    std::puts("Bloc fermé, 300 triangles orientés, 450 arêtes partagées, normales unitaires et continues");
    return true;
}

bool cadre(bool confort) {
    Partie jeu{ERicocheyBareme::Ferro};
    VERIFIER(jeu.demarrerTrip());
    trip::recommencer(trip::courant());
    jeu.fenetre(1710, 1107);
    jeu.viderCouloirTrip();
    jeu.Simulation.etatEssai().Paddle = {.42, -.33};
    jeutrip::enConfort() = confort;
    scene::Scene original;
    original.construire(jeu, 1710, 1107, false, confort);
    jeutrip::dessiner(original, jeu);
    const auto centre = original.reflet.raquette;
    const auto main = jeu.Simulation.PaddleWorldPosition();
    const float demi = jeu.demiRaquette();
    VERIFIER(proche(centre.x, main.X) && proche(centre.y, -main.Y));
    for (float basse : {0.f, .5f, 1.f}) for (float phase : {0.f, .1666667f}) {
        auto sc = original;
        jeutrip::accorderCadre(sc, basse, phase, !confort);
        VERIFIER(proche(sc.reflet.raquette.x, centre.x) && proche(sc.reflet.raquette.y, centre.y));
        int montants = 0, vitres = 0;
        for (size_t i = 0; i < sc.objets.size(); ++i) {
            const auto& p = sc.objets[i].pose; const auto& q = original.objets[i].pose;
            if (int(p.centre.w) == scene::Verre) {
                ++vitres;
                VERIFIER(proche(p.centre.x, centre.x) && proche(p.centre.y, centre.y) && proche(p.centre.z, q.centre.z));
                VERIFIER(proche(p.taille.x, q.taille.x) && proche(p.taille.y, q.taille.y) && proche(p.taille.z, q.taille.z));
            }
            if (int(p.centre.w) != scene::Cadre) continue;
            ++montants;
            const bool vertical = q.taille.y > q.taille.x;
            const auto interieur = [&](const scene::Pose& v) {
                return vertical ? std::abs(v.centre.x - centre.x) - .5f * v.taille.x :
                                  std::abs(v.centre.y - centre.y) - .5f * v.taille.y;
            };
            VERIFIER(proche(interieur(p), interieur(q)));
            if (confort || basse == 0.f) {
                VERIFIER(p.teinte.x == q.teinte.x && p.teinte.y == q.teinte.y && p.teinte.z == q.teinte.z);
                VERIFIER(p.matiere.z == q.matiere.z && p.matiere.w == q.matiere.w);
                VERIFIER(proche(p.centre.x, q.centre.x) && proche(p.centre.y, q.centre.y));
                VERIFIER(proche(p.taille.x, q.taille.x) && proche(p.taille.y, q.taille.y));
            } else VERIFIER(p.taille.x > q.taille.x && p.taille.y > q.taille.y);
        }
        VERIFIER(montants == 4 && vitres == 1);
        VERIFIER(jeu.demiRaquette() == demi);
        const auto pad = jeu.Simulation.PaddleWorldPosition();
        VERIFIER(proche(pad.X, main.X) && proche(pad.Y, main.Y));
        for (FVector2D axe : {FVector2D{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
            VERIFIER(jeu.Simulation.PaddleCoversPoint(pad, main + axe * (demi + rayon - .1f)));
            VERIFIER(!jeu.Simulation.PaddleCoversPoint(pad, main + axe * (demi + rayon + .1f)));
        }
    }
    std::printf("Cadre %s, verre, centre et limites de collision intacts\n", confort ? "fixe en Confort" : "pulsé");
    return true;
}

// Sondes de la même scène que les deux cartes. Une trouvaille doit parvenir
// à la bille principale et aux autres billes pendant toute sa durée.
bool effetsBille(bool confort) {
    Partie jeu{ERicocheyBareme::Ferro};
    VERIFIER(jeu.demarrerTrip());
    trip::recommencer(trip::courant());
    jeu.fenetre(1280,720);
    jeu.viderCouloirTrip();
    jeutrip::enConfort()=confort;
    auto& a=jeu.Trip.aventure;
    auto& s=jeu.Simulation.etatEssai();
    s.bBallStuck=s.bServiceDiffere=false;
    s.BallDepth=300.f;
    s.BallDepthVelocity=1150.f;
    s.Ball=FVector2D::ZeroVector;
    static_assert(bonus::kLoots==16);
    int controles=0;
    for(int k=0;k<bonus::kLoots;++k){
        s.ExtraBalls.Reset();
        a.bonus={};
        bonus::ramasser(a.bonus,k);
        a.dire(jeutrip::Aventure::Trouve,k);
        if(k==bonus::Triple){
            jeu.bouleEnPlusTrip(2);
            VERIFIER(s.ExtraBalls.Num()==2);
        }
        const float duree=k==bonus::Pluie?1.8f:bonus::kFichesLoots[k].duree;
        for(float reste : {duree,.25f,0.f}){
            const bool multiple=k==bonus::Triple;
            if(multiple&&reste==0.f)continue;
            if(!multiple&&k!=bonus::Pluie)a.bonus.loots[k]=reste;
            a.message.age=duree-reste;
            a.reglages=bonus::reglages(a.bonus);
            scene::Scene sc;
            sc.construire(jeu,1280,720,false,confort);
            jeutrip::dessiner(sc,jeu);
            int noyaux=0,couronnes=0;
            for(const auto& o:sc.objets){
                const auto& p=o.pose;
                const int mat=int(p.centre.w);
                if(mat!=scene::Chrome&&mat!=scene::CouronneTrip)continue;
                const bool couronne=mat==scene::CouronneTrip;
                if(couronne)++couronnes;else ++noyaux;
                VERIFIER(couronne==scene::apresRencontres(mat));
                const float diametre=2.f*rayon*a.reglages.boule*(couronne?1.62f:1.f);
                VERIFIER(proche(p.taille.x,diametre)&&proche(p.taille.y,diametre)&&proche(p.taille.z,diametre));
                if(!multiple&&reste==0.f)continue;
                int indice=0;
                for(const auto& passage:p.ouvertures)for(const auto v:{passage.cadre,passage.rotation})
                    for(float force:{v.x,v.y,v.z,v.w}){
                        const float attendu=indice==k?(multiple?1.f:std::min(1.f,2.f*reste)):0.f;
                        VERIFIER(proche(force,attendu));
                        ++indice;
                    }
            }
            VERIFIER(noyaux==1+s.ExtraBalls.Num());
            VERIFIER(couronnes==(multiple||reste>0.f?noyaux:0));
            ++controles;
        }
    }
    std::printf("16 effets, %d états de bille, transmission et extinction des couronnes%s\n",
                controles,confort?" en Confort":"");
    return true;
}
}

int main() {
    bool bon = true;
    for (bool avance : {false, true}) bon &= tir(Trajet::Vide, avance);
    bon &= tir(Trajet::Mur, false);
    bon &= tir(Trajet::Percee, false);
    bon &= tir(Trajet::Aide, false);
    bon &= obstacleChose();
    bon &= verrou(false);
    bon &= verrou(true);
    bon &= insister();
    for (bool oui : {false, true}) { bon &= multiballe(oui); bon &= atterrissage(oui); }
    bon &= sortiesSimultanees();
    bon &= coffre();
    bon &= bloc();
    for (bool confort : {false, true}) { bon &= cadre(confort); bon &= effetsBille(confort); }
    return bon ? 0 : 1;
}
