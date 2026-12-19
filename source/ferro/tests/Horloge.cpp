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
    assert(t.mesure(Cue::Pression).depart==Cue::Pression); // Demande plus récente pendant le raccord.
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
        if(passage.arrivee==Cue::Silence&&passage.depart==Cue::Silence)assert(mesure==0&&rapide==0);
        else assert(mesure>100&&rapide>100);
    }
    printf("Transport musical : cinq réactions, ponts aux limites de mesure, boost local et jonctions PCM sans saut.\n");
}
