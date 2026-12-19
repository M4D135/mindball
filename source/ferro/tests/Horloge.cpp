#include "HorlogeMusique.hpp"
#include <cassert>
#include <cstdio>
using namespace musique;
int main(){
    assert(intention(-1,0,false)==Cue::Silence);
    assert(intention(0,0,false)==Cue::Approche&&intention(2,0,false)==Cue::Travail);
    assert(intention(4,0,false)==Cue::Pression&&intention(6,0,false)==Cue::Passage);
    assert(intention(6,1,false)==Cue::Resonance&&intention(6,1,true)==Cue::Arrivee);
    assert(intention(6,2,false)==Cue::Essaim&&intention(6,2,false,true)==Cue::Inversion);
    Transport t;
    auto p=t.mesure(Cue::Approche);
    assert(p.pont&&p.depart==Cue::Silence&&p.arrivee==Cue::Approche);
    auto a=t.mesure(Cue::Approche);
    assert(!a.pont&&a.depart==Cue::Approche);
    auto l=t.mesure(Cue::Travail);
    assert(l.pont&&l.depart==Cue::Approche&&l.arrivee==Cue::Travail);
    const auto interruption=t.mesure(Cue::Pression);
    assert(interruption.pont&&interruption.depart==Cue::Travail&&interruption.arrivee==Cue::Pression);
    // Le raccord de Travail finit vraiment, sans saut vers la nouvelle demande.
    auto s=t.mesure(Cue::Passage);
    assert(s.pont&&s.depart==Cue::Pression&&s.arrivee==Cue::Passage);
    assert(t.mesure(Cue::Passage).depart==Cue::Passage);
    auto r=t.mesure(Cue::Resonance);
    assert(r.pont&&r.depart==Cue::Passage&&r.arrivee==Cue::Resonance);
    assert(t.mesure(Cue::Resonance).depart==Cue::Resonance);
    auto f=t.mesure(Cue::Arrivee);
    assert(f.pont&&f.depart==Cue::Resonance&&f.arrivee==Cue::Arrivee);
    assert(t.mesure(Cue::Arrivee).depart==Cue::Arrivee);
    const std::array<float,4> hz{440,523.25f,659.25f,493.88f};
    constexpr int frames=82286;
    for(auto passage:{Plan{},p,a,l,s,r,f}){
        assert(mixe(passage,0,frames,48000,hz,false)==0);
        assert(mixe(passage,frames-1,frames,48000,hz,true)==0);
        float mesure=0,rapide=0;
        for(int i=0;i<frames;++i){
            const float x=mixe(passage,i,frames,48000,hz,false),y=mixe(passage,i,frames,48000,hz,true);
            assert(std::isfinite(x)&&std::isfinite(y)&&std::abs(x)<.1f&&std::abs(y)<.14f);
            mesure+=std::abs(x);rapide+=std::abs(x-y);
        }
        if(passage.arrivee==Cue::Silence&&passage.depart==Cue::Silence)assert(mesure==0&&rapide>100);
        else assert(mesure>100&&rapide>100);
    }

    assert(choisir(0)==Action::Rien);
    assert(choisir(bit(Action::Capsule)|bit(Action::Poussee)|bit(Action::Impact))==Action::Capsule);
    assert(choisir(bit(Action::Noyau)|bit(Action::Ouverture)|bit(Action::Duel))==Action::Ouverture);
    EcouteDuJeu jeu;
    Capteurs enJeu;
    assert(jeu.pas(enJeu).gestes==0); // menu
    enJeu.actif=true;enJeu.poussee=true;enJeu.vitesse=0;
    assert(jeu.pas(enJeu).gestes==0); // touche maintenue face à un mur
    enJeu.vitesse=300;
    assert(choisir(jeu.pas(enJeu).gestes)==Action::Poussee);
    assert(jeu.pas(enJeu).gestes==0);
    enJeu.vitesse=720;
    assert(choisir(jeu.pas(enJeu).gestes)==Action::Poussee);
    assert(jeu.pas(enJeu).gestes==0);
    enJeu.impact=enJeu.capsule=true;
    assert(choisir(jeu.pas(enJeu).gestes)==Action::Capsule);
    enJeu.impact=enJeu.capsule=false;enJeu.boss=true;
    assert(choisir(jeu.pas(enJeu).gestes)==Action::Duel);
    assert(jeu.pas(enJeu).surcouche==Cue::Duel);
    enJeu.noyaux=1;
    assert(choisir(jeu.pas(enJeu).gestes)==Action::Noyau);
    enJeu.noyaux=2;enJeu.ouvert=true;
    const auto libere=jeu.pas(enJeu);
    assert(choisir(libere.gestes)==Action::Ouverture&&libere.surcouche==Cue::Delivrance);
    assert(jeu.pas(enJeu).gestes==0);
    enJeu.boss=enJeu.ouvert=false;enJeu.franchi=true;
    const auto sortie=jeu.pas(enJeu);
    assert(choisir(sortie.gestes)==Action::Franchir&&sortie.surcouche==Cue::Silence);

    int vues=0,maxCase=0;
    std::array<double,9> energies{};
    for(int i=0;i<frames;++i){
        const auto grille=subdivision(i,frames);
        assert(grille.index>=0&&grille.index<16&&grille.local>=0&&grille.local<grille.longueur);
        if(grille.local==0){++vues;maxCase=std::max(maxCase,grille.longueur);}
        for(int k=1;k<=8;++k){
            const auto son=accent(Action(k),grille,48000,hz);
            assert(std::isfinite(son)&&std::abs(son)<=.062f);
            if(grille.local==0||grille.local==grille.longueur-1)assert(son==0);
            energies[k]+=std::abs(son);
        }
    }
    for(int k=1;k<=8;++k)assert(energies[k]>100);
    assert(vues==16&&maxCase<=5143);
    printf("Transport iMUSE : ponts ordonnés, huit accents, grille à 16 divisions (attente max %d ms), pas de saut PCM.\n",maxCase*1000/48000);
}
