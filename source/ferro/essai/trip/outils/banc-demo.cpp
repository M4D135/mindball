// . source/ferro/essai/trip/outils/env.sh && banc banc-demo
// Le même parcours que la démo du menu. Aucune avance rapide et aucun tir injecté.
#include "Partie.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include <set>
#include <utility>
int main(int argc,char** argv){
    using namespace jeutrip;
    using R=rencontre::Rencontre;
    using D=rencontre::Dit;
    Partie jeu{ERicocheyBareme::Ferro};
    if(!jeu.demarrerTripParcoursDemo())return 2;
    jeu.fenetre(argc>=3?std::atoi(argv[1]):1440,argc>=3?std::atoi(argv[2]):900);
    std::set<std::pair<int,int>> lieux;
    std::set<int> salles, duels;
    // Reproduire une carte froide : ne fournir que les lieux que le jeu
    // demande réellement à Metal, y compris au retour d'un vol.
    for(auto& masque:trip::lieuxPrets())masque=0;
    int prevVoyages=-1, prevGenre=0, prevVariante=-1;
    float finEnfer[2]={};
    int introTick=-1;
    bool introA5=false;
    int echanges=0, parades=0, touches=0, pas=0;
    for(pas=0; pas<120*6000; ++pas){
        const auto& e0=trip::courant();
        if(pas%120==0)for(auto g:{trip::Genre::Prisme,trip::Genre::Dub,trip::Genre::Enfer})
            trip::lieuxPrets()[size_t(g)]|=1u<<trip::lieuVoulu(e0,g);
        if(pas==60)introA5=!e0.passee&&e0.sortie>0.f&&e0.sortie<.1f;
        if(introTick<0&&e0.sortie>=1.f)introTick=pas;
        auto in=jeu.piloteTrip(RobotPrisme);
        jeutrip::secouer(in, jeu.temps());
        jeu.pas(in);
        const auto& e=trip::courant();
        const auto& t=jeu.jeuTrip();
        if(e.genre!=trip::Genre::Aucun&&(e.voyages!=prevVoyages||int(e.genre)!=prevGenre||e.variante!=prevVariante)){
            std::printf("%.2f s voyage %d lieu %d.%d\n",pas/120.,e.voyages,int(e.genre),e.variante);
            lieux.insert({int(e.genre), e.variante});
            prevVoyages=e.voyages; prevGenre=int(e.genre); prevVariante=e.variante;
        }
        if(e.phase==trip::Phase::Envol&&e.genre==trip::Genre::Enfer&&e.variante>=0&&e.variante<2)
            finEnfer[e.variante]=std::max(finEnfer[e.variante],e.envol);
        const auto& r=t.aventure.boss;
        if(t.bilan.sortiesArene||e.passee)return 3;
        if(r.active()&&r.phase==R::Joue){
            if(r.depuis==0.f)std::printf("%.2f s rencontre %d\n",pas/120.,r.quoi);
            const auto& b=jeu.etat();
            if(!b.bBallStuck&&!b.bServiceDiffere&&b.BallDepth>941.f)return 4;
            if(!b.bBallStuck&&!b.bServiceDiffere&&r.depuis>1.f)
                {
                    if(r.duel)duels.insert(r.quoi);
                    if(r.fiche->salle)salles.insert(r.quoi);
                }
            if(r.duel){
                if(!b.ExtraBalls.IsEmpty())return 5;
                for(const auto& d:r.dits){
                    if(d.sorte==D::Lance)return 6;
                    if(d.sorte==D::Dur)++parades;
                    if(d.sorte==D::Touche||d.sorte==D::Casse)++touches;
                }
                if(b.BallDepthVelocity<0&&!b.bBallStuck&&!b.bServiceDiffere)++echanges;
            }
        }
        if(jeu.perdu())break;
    }
    const auto& e=trip::courant();
    const auto& t=jeu.jeuTrip();
    // Une bifurcation trop tôt cachait le trône dans le dernier quart du vol.
    std::printf("Vol Enfer avant transition %.3f et %.3f\n",finEnfer[0],finEnfer[1]);
    if(finEnfer[0]<.95f||finEnfer[1]<.95f)return 7;
    std::printf("Démo, intro %.3f s (normale %s), durée %.1f s, lieux %zu/11, salles %zu/8, duels %zu/12, pas en retour %d, parades %d, touches %d, renvois %u, ratés %u, aube %s.\n",
        introTick>=0?introTick/120.0:-1.0, introA5?"oui":"non", pas/120.0,
        lieux.size(), salles.size(), duels.size(), echanges, parades, touches,
        t.bilan.renvois, t.bilan.rates, e.matin&&trip::finie(e)?"oui":"non");
    return !(introTick>=851&&introTick<=854&&introA5&&echanges>0&&parades>0&&touches>0
        &&lieux.size()==11&&salles.size()==8&&duels.size()==12&&trip::finie(e)&&e.matin);
}
