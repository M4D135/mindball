#include "HorlogeMusique.hpp"
#include "PartitionArcade.hpp"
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

    // Infini a six motifs distincts, sans transport supplémentaire. Les
    // changements sont demandés par l'atelier, pas par l'image ni le hasard audio.
    assert(intentionInfini(-1)==Cue::Silence&&intentionInfini(6)==Cue::Silence);
    Transport derive;
    Cue precedent=Cue::Silence;
    std::array<double,6> empreintes{};
    for(int k=0;k<6;++k){
        const auto cue=intentionInfini(k);
        const auto pont=derive.mesure(cue);
        assert(pont.pont&&pont.depart==precedent&&pont.arrivee==cue);
        assert(!derive.mesure(cue).pont);
        assert(mixe(pont,0,frames,48000,hz,0)==0&&mixe(pont,frames-1,frames,48000,hz,0)==0);
        for(int i=0;i<frames;++i){
            const auto son=mixe({cue,cue,false},i,frames,48000,hz,0);
            assert(std::isfinite(son)&&std::abs(son)<=.065f);
            empreintes[k]+=std::abs(son)*(1.+double(i)/frames);
        }
        assert(empreintes[k]>100);
        for(int j=0;j<k;++j){
            const auto autre=intentionInfini(j);
            double distance=0;
            for(int i=0;i<frames;i+=8)
                distance+=std::abs(mixe({cue,cue,false},i,frames,48000,hz,0)
                                  -mixe({autre,autre,false},i,frames,48000,hz,0));
            assert(distance>25.);
        }
        precedent=cue;
    }
    TransmissionRelais transmission;
    assert(transmission.lire(true,3,true,false,120)==Cue::Silence);
    assert(transmission.lire(true,3,false,true,250)==Cue::RelaisTransmission);
    assert(transmission.lire(true,3,false,true,750)==Cue::RelaisTransmission);
    assert(transmission.lire(true,3,false,true,820)==Cue::Silence);
    assert(transmission.lire(true,2,true,true,821)==Cue::Silence);
    assert(transmission.lire(true,3,true,true,822)==Cue::RelaisTransmission);
    assert(transmission.lire(false,3,false,true,823)==Cue::Silence);
    assert(morceau(Cue::SalleRelais)!=morceau(Cue::RelaisTransmission));
    const auto retourMenu=derive.mesure(intentionInfini(-1));
    assert(retourMenu.pont&&retourMenu.depart==Cue::Halo&&retourMenu.arrivee==Cue::Silence);
    puts("Infini : six signatures distinctes, ponts à la mesure et retour au titre sans coupure.");
    static_assert(morceau(Cue::QuaiNeon)==Morceau::Bande);
    static_assert(morceau(Cue::CanalCRT)==Morceau::Cathode);
    static_assert(morceau(Cue::Halo)==Morceau::Orbite);
    for(int k=1;k<=partitions;++k){
        double energie=0., changements=0., separation=0.;
        for(int i=0;i<frames;i+=4){
            const auto v=synthese(Morceau(k),1,i,frames,48000,hz);
            const auto suite=synthese(Morceau(k),2,i,frames,48000,hz);
            const auto autre=synthese(Morceau(1+k%partitions),1,i,frames,48000,hz);
            assert(std::isfinite(v.l)&&std::isfinite(v.r)&&std::abs(v.l)<.8f&&std::abs(v.r)<.8f);
            energie+=std::abs(v.l)+std::abs(v.r);
            changements+=std::abs(v.l-suite.l)+std::abs(v.r-suite.r);
            separation+=std::abs(v.l-autre.l)+std::abs(v.r-autre.r);
        }
        const auto debut=synthese(Morceau(k),1,0,frames,48000,hz);
        const auto fin=synthese(Morceau(k),1,frames-1,frames,48000,hz);
        assert(debut.l==0&&debut.r==0&&fin.l==0&&fin.r==0);
        assert(energie>500&&changements>120&&separation>500);
    }
    puts("Partitions 80s : trois mixes complets, phrases contrastées, jonctions à zéro sans écrêtage.");
    BassesJouees graves,aigus;
    constexpr float tau=6.28318530718f;
    float maxiGrave=0.f,maxiAigu=0.f,reste=0.f;
    for(int i=0;i<9600;++i){
        maxiGrave=std::max(maxiGrave,graves.pas(.32f*std::sin(tau*59.f*i/48000.f)));
        maxiAigu=std::max(maxiAigu,aigus.pas(.32f*std::sin(tau*2800.f*i/48000.f)));
    }
    for(int i=0;i<48000;++i)reste=graves.pas(0.f);
    assert(maxiGrave>.4f&&maxiAigu<.03f&&reste<.01f);
    puts("Pulsation du décor : graves mesurés, aigus ignorés, sortie douce dans le silence.");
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
