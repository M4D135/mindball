// Chaque rencontre, jouée par une main simulée : elle se gagne, elle se perd, rien ne sort du couloir, tout est reproductible.
#include "MainSimulee.hpp"
#include "../RencontreTrip.hpp"
#include "../RencontresImage.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace rencontre;
static int echecs = 0;
#define VRAI(c, ...) do { if (!(c)) { ++echecs; std::printf("  ÉCHEC ligne %d : %s", __LINE__, #c); std::printf(" " __VA_ARGS__); std::printf("\n"); } } while (0)
static void controler(const Rencontre& r) {
    if (echecs > 20) return;
    const Monde m;
    for (const auto& c : r.cibles) if (c.vive()) {
        VRAI(std::isfinite(c.x + c.y + c.z + c.a + c.b + c.c + c.d), "genre %d", c.genre); if (echecs > 20) return;
        if (c.compte && r.phase == Rencontre::Joue) VRAI((std::abs(c.x) + .5f * c.lx < m.X + 1.f || std::abs(c.vx) > 1.f) && std::abs(c.y) + .5f * c.ly < m.Y + 30.f && c.z - c.lz > 180.f && c.z + c.lz < 986.f,
            "genre %d en (%.0f %.0f %.0f) taille (%.0f %.0f %.0f) à %.1f s", c.genre, double(c.x), double(c.y), double(c.z), double(c.lx), double(c.ly), double(c.lz), double(r.temps));
        if (echecs > 20) return;
    }
}
static Resultat partie(int q, int rang, float adresse, std::uint32_t graine) { return jouer(q, rang, adresse, graine, [](const Rencontre& r, const Boule&, const Vitre&) { controler(r); }); }
// Mesurer l'enveloppe visible pendant des échanges entiers, y compris le
// balancement, l'écrasement à l'impact, le lâcher et le renvoi de la vitre.
// La marge de dessin seule inclut beaucoup de vide autour des mains.
static void barilsEnJeu() {
    if (!fiche(12)) return;
    int tenus=0, roules=0, vol=0, renvois=0;
    float marge=1e6f;
    const Monde m;
    for (int rang : {1, 8, 15}) for (float adresse : {.6f, 1.f}) for (unsigned graine=1; graine<=12; ++graine) {
        jouer(12, rang, adresse, graine, [&](const Rencontre& r, const Boule&, const Vitre&) {
            if (r.phase!=Rencontre::Joue) return;
            for (const auto& c : r.cibles) {
                if (!c.vive()) continue;
                const bool tenu=c.genre==barils::Ours && c.a>.25f;
                if (!tenu && c.genre!=barils::Baril && c.genre!=barils::Vol) continue;
                // Le diamètre comprend les deux cercles de fer de Barils.metal.
                const float rebond=.085f*std::exp(-6.5f*c.choc)*std::sin(27.f*c.choc);
                const float angle=c.tour*.01745329f;
                const float bras=tenu ? (58.f-170.f*c.a)*.78f-21.f : 0.f;
                for(float onde : {0.f,rebond}) {
                    const float dy=bras*(1.f-onde);
                    const float rayon=39.f*(1.f+std::abs(onde));
                    // La face intérieure de l'échafaudage est à trois cm du mur.
                    const float libre=std::min(m.X-std::abs(c.x-dy*std::sin(angle)),
                                               m.Y-std::abs(c.y+dy*std::cos(angle)))-3.f-rayon;
                    marge=std::min(marge,libre);
                    if (echecs<20) VRAI(libre>0.f, "baril : %.2f cm, rang %d à %.3f s", double(libre), rang, double(r.temps));
                }
                if(tenu) ++tenus;
                else if(c.genre==barils::Baril) ++roules;
                else if(c.renvoyee) ++renvois;
                else ++vol;
            }
        });
    }
    VRAI(tenus && roules && vol && renvois);
    std::printf("Barils : %d en main, %d en course, %d en vol, %d au retour ; marge minimale %.2f cm\n",
                tenus,roules,vol,renvois,double(marge));
}
// La première prise peut changer la suite du pas. Le tir renvoyé traverse
// le bouclier, puis le rappel crée un cadeau à attraper immédiatement.
static void derniersInstants() {
    Fiche f{};
    f.blessures = 1;
    f.coup = [](Rencontre& r, const Monde&, Cible& c, Boule& b, bool morte) {
        VRAI(morte && c.mort == 0 && !c.dure);
        if (c.genre == 1) {
            VRAI(b.z == 420 && r.points == 10 && r.cibles[1].vive());
            auto* cadeau = r.creer(kCadeau, 0, 0, 0, 20, 20, 20);
            cadeau->cadeau = true;
        } else {
            VRAI(c.genre == kCadeau && r.cibles[0].dure && r.points == 20);
        }
    };
    Rencontre r;
    r.phase = Rencontre::Joue;
    r.fiche = &f;
    r.reste = 1.f / 120.f;
    auto* gardien = r.creer(1, 0, 0, 400, 50, 50, 50);
    gardien->compte = gardien->dure = true;
    r.creer(2, 0, 0, 420, 10, 10, 10)->renvoyee = true;
    r.creer(3, 300, 0, 0, 10, 10, 10)->danger = true;
    avancer(r, {}, {}, nullptr, 0, r.reste);
    VRAI(r.phase == Rencontre::Gagne && r.reste == 0 && r.blessures == 1 && r.points == 20);
    VRAI(r.dits.size() == 4 && r.dits[0].sorte == Dit::Casse && r.dits[0].suite == 1 &&
         r.dits[1].sorte == Dit::Blesse && r.dits[2].sorte == Dit::Prise &&
         r.dits[2].suite == 0 && r.dits[3].sorte == Dit::Gagne);
}
// L’hôte doit recevoir un signal par projectile créé, même si le second
// tir de la Fringale ne trouve plus de place dans la salle.
static void tirsDesGardiens() {
    for (int id : {0, 3}) {
        const auto* f = fiche(id);
        if (!f) continue;
        for (int places : {0, 1, 2}) {
            Rencontre r;
            // Le générateur historique isolé reste testable. La partie
            // active est contrôlée séparément, sans aucun de ces tirs.
            r.rang=4;r.tirage=17;
            detail::trip_gardien_monter(id,r.cibles.data(),r.p.data(),r.rang,&r.tirage);
            r.dits.clear();
            r.cibles[0].vies = 1;
            r.p[1] = 0;
            r.suite = 6;
            for (int i = 0; i < kCibles - places; ++i)
                if (!r.cibles[i].genre) r.cibles[i].genre = 42;
            f->pas(r, {}, {}, {}, 1.f / 120.f);
            const int n = std::min(places, id == 0 ? 2 : 1);
            VRAI(int(r.dits.size()) == n);
            for (int i = 0; i < n && i < int(r.dits.size()); ++i) {
                const auto& c = r.cibles[kCibles - places + i];
                const auto& d = r.dits[i];
                VRAI(c.vive() && c.danger && c.vz < 0 && d.sorte == Dit::Lance && d.suite == 6);
                VRAI(d.genre == c.genre && d.x == c.x && d.y == c.y && d.z == c.z);
            }
            Rencontre tirage;
            tirage.tirage = 17;
            for (int i = 0; i < (id == 0 ? 5 : 3); ++i) tirage.hasard();
            VRAI(r.tirage == tirage.tirage);
        }
    }
}
// Passer un cycle complet par l'interface native, y compris le retour
// d'une position par valeur (conventions d'appel ARM64 et x86-64).
static void programmeDesRencontres() {
    using namespace jeutrip;
    Programme p;
    std::uint32_t graine = 17;
    const Debut d{(1u << 18) | (1u << 8) | (1u << 17), int(trip::Produit::Datura), 1, 0, 0, false, false, false};
    trip_programmer(&p, &graine, &d);
    VRAI(p.quoi == 18 && p.dernier[4] == 18 && p.salle == -1 && p.trips == 1);
    trip_programmer(&p, &graine, &d);
    VRAI(p.salle == 17 && p.jeton >= 13.f && p.jeton <= 22.f && p.essais == 0);
    trip_jeton_secret(&p, &graine, d.fiches);
    VRAI(!trip_jeton_passe(&p, 1.2f, 4.f) && p.jeton == 1.5f);
    VRAI(trip_jeton_passe(&p, 2.f, 1.5f) && p.essais == 1 && p.jeton == 13.f);
    bonus::Etat temoin;
    temoin.tirage = graine;
    const float cote = temoin.hasard() < .5f ? -1.f : 1.f;
    const float x = cote * (60.f + 150.f * temoin.hasard());
    const float y = -60.f + 120.f * temoin.hasard();
    const auto pos = trip_position_jeton(&graine);
    VRAI(graine == temoin.tirage && pos.x == x && pos.y == y);
    trip_salle_ouverte(&p);
    VRAI(p.jouees == 128 && p.jeton == 1e9f);
    trip_programmer(&p, &graine, &d);
    VRAI(p.salle == 17 && p.jouees == 0 && p.essais == 0);
}
static void projectionEtButin() {
    using namespace jeutrip;
    std::array<Boule, kBoules> q{};
    ProjectionArene p{100, 200, 2, 10, 2};
    q[0] = {.5f, .25f, 1751, .5f, .25f, 3, true, true};
    q[1] = {0, 0, 1800, 0, 0, 20, true};
    trip_arene_entrer(&p, q.data());
    VRAI(q[0].x == 50 && q[0].y == -50 && q[0].vz == -4 && p.versVitre == 1);
    q[0].vz = 1; // le rebond inverse l'avance relative à l'arène
    VRAI(trip_arene_revenir(&p, q.data()) == 2);
    VRAI(q[0].vz == -3 && q[0].x == .5f && q[0].y == .25f && q[0].feu);
    float attente = .25f;
    VRAI(!trip_arene_jumelle(&attente, .25f, false) && attente == .25f);
    VRAI(trip_arene_jumelle(&attente, .25f, true) && attente == 4);

    Situation e{};
    e.phase = Rencontre::Joue;
    std::array<Cible, kCibles> c{};
    const PasButin b{{}, .5f, -1, 0, 100, 3, false, false, false};
    VRAI(trip_butin_pas(&e, c.data(), &b) == -1 && e.temps == .5f);
    c.back().genre = 1;
    c.back().mort = .2f;
    VRAI(trip_butin_pas(&e, c.data(), &b) == kCycleButin && e.temps == .5f);
}
// Une brique isolée permet de lire la position du choc sans dépendre
// du tirage du mur. À 120 Hz, son plan de frappe passe vers z=585.
static void ondesDesBriques() {
    const auto* f=fiche(10);
    if(!f) return;
    const float dt=1.f/120;
    for(int cas=0;cas<4;++cas){
        Rencontre r;
        commencer(r,10,*f,0,17,{});
        r.phase=Rencontre::Joue;
        r.cibles={};
        auto& c=*r.creer(1,120,0,655,53,29,30,cas==0?2:1);
        c.compte=true;
        const bool feu=cas==1;
        if(cas==3){
            c.b=2;
            auto& voisine=*r.creer(1,234,0,655,53,29,30);
            voisine.c=1;voisine.compte=true;
        }
        const float x=cas==2?190.f:144.f;
        r.avant[0]={x,-9,575,0,0,2400,true,feu};
        Boule b{x+16,-9,595,0,0,2400,true,feu};
        avancer(r,{}, {},&b,1,dt);
        const float t=(c.z-70.f-575.f)/20.f;
        const float u=std::min(c.lx,x+16.f*t-c.x);
        VRAI(t>0.f && t<1.f && c.choc==0.f);
        VRAI(std::abs(r.impacts[0].x-u)<.001f && r.impacts[0].y==-9.f);
        VRAI((b.vz>0)==feu && r.avant[0].vz==b.vz);
        VRAI(r.dits.size()==(cas==3?2u:1u));
        if(!r.dits.empty()) VRAI(r.dits.front().sorte==(cas==0?Dit::Touche:Dit::Casse));
        if(cas==3 && r.dits.size()==2) VRAI(r.dits[0].x==120 && r.dits[1].x==234);
    }
    Rencontre r;
    commencer(r,10,*f,0,17,{});
    r.phase=Rencontre::Joue;
    Boule balles[kBoules];
    for(int i=0;i<kBoules;++i) balles[i]={float(i),0,906,0,0,1200,true,false};
    avancer(r,{}, {},balles,kBoules,dt);
    VRAI(r.dits.size()==kBoules);
    for(int i=0;i<kBoules;++i){
        VRAI(balles[i].z==900 && r.avant[i].z==900 && balles[i].vz==-1200);
        if(i<int(r.dits.size())) VRAI(r.dits[i].sorte==Dit::Dur && r.dits[i].x==float(i));
    }
    avancer(r,{}, {},balles,kBoules,dt);
    VRAI(r.dits.empty());
}

static void fondsDeSalle(){
    for(int id=kPremiereSalle;id<kPremiereSalle+kSalles;++id){
        const auto* f=fiche(id);
        if(!f)continue;
        // Aucun tir ne doit retrouver la vitre sans contact, même au feu
        // et sur un pas qui achève le chrono. Même face que le décor.
        for(float rayon:{30.f,40.f,54.f})for(bool dernier:{false,true}){
            Rencontre r;
            Monde m{462,260,rayon};
            commencer(r,id,*f,0,17,m);
            r.phase=Rencontre::Joue;
            if(dernier)r.reste=.001f;
            SceneVue s{};CiblesVue t{};
            if(id==kSalleAutomate){
                // L’automate conserve son plastron et sa garde dans le lieu.
                s.reglages[3]=.66f;
                const int n=preparerCibles(r,s,0,0,0,t);
                bool plastron=false,parade=false;
                for(int i=0;i<n;++i){
                    VRAI(t[i].centre[3]<98.f);
                    plastron|=t[i].centre[3]==96.f;
                    parade|=t[i].centre[3]==97.f;
                }
                VRAI(r.duel&&plastron&&parade);
                const auto& garde=r.cibles.back();
                const float contact=garde.z-garde.lz-rayon;
                Boule b{0,0,contact-4,0,0,1200,true,true};
                avancer(r,m,{},&b,1,1.f/120.f);
                b.z=contact+4;
                avancer(r,m,{},&b,1,1.f/120.f);
                VRAI(b.z<=contact&&b.vz==-1200&&r.avant[0].vz==-1200);
                VRAI(r.phase==Rencontre::Joue&&r.cibles[kCibles-2].vies==5);
                continue;
            }
            VRAI(preparerCibles(r,s,0,0,0,t)>0&&t[0].centre[3]==98.f);
            const float contact=t[0].centre[2]+t[0].taille[2]-rayon;
            Boule b[kBoules];
            for(int i=0;i<kBoules;++i)b[i]={float(i),0,contact+4,0,0,1200,true,bool(i%2)};
            avancer(r,m,{},b,kBoules,1.f/120.f);
            VRAI(std::count_if(r.dits.begin(),r.dits.end(),[](auto& d){return d.sorte==Dit::Dur;})==kBoules);
            for(int i=0;i<kBoules;++i)VRAI(b[i].z==contact&&b[i].vz==-1200&&r.avant[i].vz==-1200);
        }
    }
}

static void frontsDuVerre(){
    const auto* f=fiche(10);
    if(!f) return;
    Rencontre r;
    commencer(r,10,*f,0,17,{});
    r.phase=Rencontre::Joue;
    // Trois frappes décentrées sur des rangées différentes. La face
    // avant du verre reste la référence quand l'œil est décalé.
    r.cibles[0].choc=.2f;r.cibles[7].choc=.125f;r.cibles[14].choc=.4f;
    r.impacts[0]={22,-7};r.impacts[7]={-12,9};
    SceneVue s{};CiblesVue t{};
    auto projeter=[&]{return preparerCibles(r,s,51,13,1423,t);};
    VRAI(projeter()==36);
    VRAI(s.ondeA[0]==51+r.cibles[7].x-12 && s.ondeA[1]==13+r.cibles[7].y+9);
    VRAI(s.ondeA[2]==1423+r.cibles[7].z-r.cibles[7].lz && s.ondeA[3]==.125f);
    VRAI(s.ondeB[0]==51+r.cibles[0].x+22 && s.ondeB[1]==13+r.cibles[0].y-7 && s.ondeB[3]==.2f);
    VRAI(t[0].centre[3]==98 && t[0].suite[3]==0);
    s.reglages[0]=1;VRAI(projeter()==36 && s.ondeA[3]>=.55f && s.ondeB[3]>=.55f);
    s.reglages[0]=0;r.cibles[0].choc=r.cibles[7].choc=.56f;
    VRAI(projeter()==36 && s.ondeA[3]==.4f && s.ondeB[3]>=.55f);
}

static void duels() {
    for(int id=0;id<kNombre;++id){
        const auto* f=fiche(id);
        if(!f)continue;
        Rencontre r;
        commencer(r,id,*f,0,17,{});
        r.phase=Rencontre::Joue;
        if(f->salle&&id!=kSalleAutomate){VRAI(!r.duel && r.arcade==(id==kButin?-1:id));continue;}
        VRAI(r.duel && r.vie()==1.f);
        Boule b{0,0,775,0,0,1150,true,false};
        auto pas=[&]{
            avancer(r,{}, {},&b,1,1.f/120.f);
            for(const auto& d:r.dits)VRAI(d.sorte!=Dit::Lance);
            for(const auto& c:r.cibles)VRAI(!c.danger&&!c.renvoyee);
        };
        pas();
        b.z=785;pas();
        VRAI(b.vz<0.f&&b.z<=780.f&&r.vie()==1.f);
        VRAI(r.dits.size()==1&&r.dits[0].sorte==Dit::Dur);
        VRAI(std::abs(b.vx)>180.f);
        for(int i=0;i<6;++i) {
            b={320,120,775,0,0,1150,true,false};pas();
            b.z=785;pas();VRAI(b.vz>0);
            b.z=905;pas();VRAI(b.vz<0 && b.z<=900.f);
            const float vie=r.vie();
            b.z-=10.f;pas();VRAI(r.vie()==vie);
        }
        VRAI(r.phase==Rencontre::Gagne&&r.vie()==0.f);
    }
}
int main(int n, char** a) {
    barilsEnJeu();
    fondsDeSalle();
    frontsDuVerre();
    ondesDesBriques();
    duels();
    projectionEtButin();
    programmeDesRencontres();
    tirsDesGardiens();
    derniersInstants();
    // Le pilote et le moteur des rencontres doivent partager les mêmes limites.
    {
        Rencontre r;
        Boule b;
        b.vx = 900.f; b.vy = -900.f;
        detail::trip_cibles_guider(r.cibles.data(), &b, 0, 1.f / 120.f);
        VRAI(b.vx == kCoteX && b.vy == -kCoteY, "limites latérales");
    }
    if (n > 3) { const char* quoi[] = {"paraît", "touchée", "dure", "cassée", "prise", "parée", "BLESSÉ", "lance", "GAGNÉ", "PERDU", "fini"};
        jouer(std::atoi(a[1]), std::atoi(a[2]), float(std::atof(a[3])), n > 4 ? unsigned(std::atoi(a[4])) : 1u, [&](const Rencontre& r, const Boule&, const Vitre&) {
            for (const auto& d : r.dits) std::printf("%6.2f s  %-8s genre %d en (%.0f %.0f %.0f)\n", double(r.temps), quoi[d.sorte], d.genre, double(d.x), double(d.y), double(d.z)); }); return 0; }
    for (int q = 0; q < kNombre; ++q) {
        if (q == kButin || !fiche(q) || (std::getenv("SEUL") && std::strcmp(std::getenv("SEUL"), nomFichier(q)))) continue;
        const Fiche& f = *fiche(q); int gagne[3]{}; float duree[3]{}; int blesse = 0, dangers = 0, coups = 0, parades=0;
        for (unsigned g = 1; g <= 12; ++g) {
            const auto p0 = partie(q, 0, 1.f, g), p7 = partie(q, 7, 1.f, g), o = partie(q, 1, .6f, g); if (echecs > 20) return 1;
            gagne[0] += p0.gagne; gagne[1] += p7.gagne; gagne[2] += o.gagne; duree[0] += p0.duree / 12; duree[1] += p7.duree / 12; duree[2] += o.duree / 12;
            blesse += o.blessures; dangers += p0.dangers; coups += p0.coups; parades+=p0.parades+p7.parades+o.parades; VRAI(p0.fini && p7.fini && o.fini);
        }
        const auto x = partie(q, 3, .6f, 5), y = partie(q, 3, .6f, 5), rien = partie(q, 0, 0.f, 3);
        std::printf("%-14s main sûre : %2d/12 gagnées en %4.1f s, à l'aube %2d/12 en %4.1f s ; main ordinaire : %2d/12 en %4.1f s, %.1f blessures ; %.1f coups, %.1f projectiles ; personne : %s en %.1f s\n", nomFichier(q),
            gagne[0], double(duree[0]), gagne[1], double(duree[1]), gagne[2], double(duree[2]), blesse / 12., coups / 12., dangers / 12., rien.gagne ? "GAGNÉ" : "perdu", double(rien.duree));
        if(!f.salle||q==kSalleAutomate){VRAI(dangers==0);VRAI(parades>0);std::printf("  %d parades en 36 duels\n",parades);}
        VRAI(x.somme == y.somme && x.duree == y.duree, "deux parties pareilles donnent deux résultats"); VRAI(!rien.gagne, "gagné sans jouer");
        VRAI(gagne[0] >= 10, "une main sûre doit gagner au début de la nuit"); VRAI(gagne[2] >= 4, "une main ordinaire doit gagner au moins une fois sur trois");
        if (!f.salle||q==kSalleAutomate) VRAI(duree[0] > 11.f && duree[0] < 34.f, "un gardien dure de 12 à 32 s"); else VRAI(duree[0] > 18.f && duree[0] < 60.f, "une salle dure de 20 à 55 s");
        VRAI(f.nom[0] && f.nom[1] && f.nom[2] && f.duree >= 30.f && f.duree <= 60.f);
    }
    std::printf(echecs ? "ÉCHECS : %d\n" : "Rencontres : bon\n", echecs); return echecs != 0;
}
