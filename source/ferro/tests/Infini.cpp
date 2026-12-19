#include "Infini.hpp"
#include "Partie.hpp"
#include <cassert>
#include <cstdio>
#include <set>
#include <sstream>

static std::string geometrie(const FRicocheyStageData& s){
    std::ostringstream d; d<<s.Span<<";";
    for(const auto& g:s.Gates)
        for(const auto& h:g.Holes)
            d<<g.Z<<','<<g.Thickness<<','<<h.X<<','<<h.Y<<','<<h.Width<<','<<h.Height
             <<','<<h.Amplitude<<','<<h.Period<<','<<h.Mode.c_str()<<';';
    for(const auto& o:s.Obstacles)
        d<<o.Z<<','<<o.X<<','<<o.Y<<','<<o.Width<<','<<o.Depth<<','<<o.Amplitude<<';';
    return d.str();
}

int main(){
    using M=ERicocheyRunMode;
    std::set<std::string> variantes,couleurs,ouvertures,formes,murs,sols;
    constexpr uint64_t base=infini::Graine;
    const auto premier=geometrie(infini::secteur(0,base));
    assert(premier==geometrie(infini::secteur(0,base)));
    assert(premier!=geometrie(infini::secteur(0,base+1)));
    unsigned portes=0, obstacles=0;
    for(uint64_t seed=0;seed<8;++seed)for(uint64_t i=0;i<65;++i){
        const auto s=infini::secteur(i,seed);
        assert(variantes.insert(geometrie(s)).second);
        couleurs.insert(std::to_string(s.Theme.Hue)+","+std::to_string(s.Theme.Saturation));
        murs.insert(s.Theme.Wall.c_str());sols.insert(s.Theme.Floor.c_str());
        for(const auto& g:s.Gates)for(const auto& h:g.Holes)ouvertures.insert(h.Shape.c_str());
        for(const auto& o:s.Obstacles)formes.insert(o.Shape.c_str());
        for(const FVector2D w:{FVector2D{462,260},FVector2D{390,260},FVector2D{360,480}}){
            for(const auto& g:s.Gates){
                assert(!g.Holes.IsEmpty()&&g.Z>1100&&g.Z+g.Thickness<s.Span-700);
                for(const auto& h:g.Holes)for(int t=0;t<24;++t){
                    const auto e=FRicocheyLevelPack::EffectiveOpening(h,t*h.Period/24.f,w);
                    // Centre physiquement libre, même avec la marge de la bille.
                    assert(FRicocheyLevelPack::OpeningAdmits(e,FVector2D::ZeroVector,40.f));
                    ++portes;
                }
            }
            for(const auto& b:s.Obstacles){
                assert(b.Z>1100&&b.Z+b.Depth<s.Span-700);
                for(int t=0;t<16;++t){
                    assert(!FRicocheyLevelPack::ObstacleContainsBall(b,FVector2D::ZeroVector,float(t)*.43f,w,40.f));
                    ++obstacles;
                }
            }
        }
    }

    assert(couleurs.size()==variantes.size()&&murs.size()==3&&sols.size()==3&&ouvertures.size()==4&&formes.size()==5);
    printf("Décors : %zu couleurs uniques, %zu matières, %zu sols, %zu ouvertures et %zu silhouettes.\n",
           couleurs.size(),murs.size(),sols.size(),ouvertures.size(),formes.size());
    Partie a,b;
    assert(a.demarrerInfiniQA(base,0)&&b.demarrerInfiniQA(base,0));
    assert(premier==geometrie(a.stage())&&premier==geometrie(b.stage()));
    assert(geometrie(*a.suivant())==geometrie(*b.suivant()));
    for(int n=0;n<12;++n){
        const auto* futur=a.suivant();
        const auto preview=geometrie(*futur);
        bool passage=false;
        for(int p=0;p<22000;++p){
            const auto indice=a.etat().Stage;
            const auto score=a.etat().Score;
            const auto tick=a.etat().Tick;
            a.pas(a.pilote());b.pas(b.pilote());
            const auto& e=a.etat();const auto& f=b.etat();
            assert(e.Tick==f.Tick&&e.Stage==f.Stage&&e.Score==f.Score&&e.Travel==f.Travel&&e.Ball==f.Ball);
            if(e.Stage!=indice){
                assert(futur==&a.stage()&&geometrie(a.stage())==preview);
                assert(e.Tick==tick+1&&e.Score>=score&&e.Stage==indice+1);
                passage=true;break;
            }
        }
        assert(passage&&!a.perdu()&&!a.victoire());
    }
    assert(a.demarrer(M::Infinite)&&b.demarrer(M::Infinite));
    assert(geometrie(a.stage())!=geometrie(b.stage()));
    const auto avant=geometrie(a.stage());
    a.rejouer();
    assert(avant!=geometrie(a.stage())&&a.etat().Stage==0);
    printf("Infini : %zu géométries, %u ouvertures et %u poses cargo contrôlées ; douze raccords rejoués deux fois, graines système distinctes au départ et à la relance.\n",
           variantes.size(),portes,obstacles);
}
