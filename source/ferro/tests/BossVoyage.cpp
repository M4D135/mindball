#include "BossVoyage.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
#include <set>

int main(){
    using namespace bossvoyage;
    constexpr float r=21.f;
    for(int id=0;id<variantes;++id){
        auto s=fabriquer(id);
        const int n=requis(s);
        assert(estBoss(s)&&n==(id==0?3:4)&&s.Span==longueurSecteur);
        const auto& g=s.Gates[0];
        assert(g.Z==positionPorte&&g.Thickness==epaisseurPorte&&g.Z+g.Thickness<s.Span-350);
        assert(g.Holes.IsEmpty()&&g.bOpaque&&!g.bBreakable);
        std::set<std::string> ids;
        int noyaux=0;
        for(const auto& b:s.Obstacles){
            assert(ids.insert(b.Id.c_str()).second);
            assert(b.bBreakable&&b.HitPoints>=1&&b.HitPoints<=3);
            assert(b.Z>butVol+650.f&&b.Z+b.Depth<g.Z-600);
            assert(b.Width>=110.f&&b.Height>=120.f);
            assert(b.Amplitude<=80&&b.Speed<=1.35f&&b.Mode!="fixed");
            noyaux+=b.Kind=="boss";
        }
        assert(noyaux==(id==2?2:1));
        for(const auto& w:{FVector2D{360,480},FVector2D{397,260},FVector2D{624,260}}){
            for(int j=0;j<n;++j){
                const auto& b=s.Obstacles[j];
                int visible=0;
                for(int phase=0;phase<160;++phase){
                    const float t=phase*.08f;
                    auto p=FRicocheyLevelPack::EffectiveObstacleCenter(b,t,w);
                    auto ap=FRicocheyLevelPack::EffectiveObstacleCenter(b,t+1.f/120.f,w);
                    assert(std::abs(ap.X-p.X)<2.1&&std::abs(ap.Y-p.Y)<1.5);
                    assert(std::abs(p.X)+.5*b.Width<=w.X+0.001&&std::abs(p.Y)+.5*b.Height<=w.Y+0.001);
                    assert(FRicocheyLevelPack::ObstacleContainsBall(b,p,t,w,r));
                    // Une cible doit présenter régulièrement au moins un point
                    // frappable depuis la raquette : ici chaque rayonnement est
                    // vérifié contre tous les autres modules encore vivants.
                    bool ouvert=false;
                    for(float x:{-.26f,0.f,.26f})for(float y:{-.26f,0.f,.26f}){
                        const auto rayon=p+FVector2D(x*b.Width,y*b.Height);
                        if(!FRicocheyLevelPack::ObstacleContainsBall(b,rayon,t,w,r))continue;
                        bool masque=false;
                        for(int k=0;k<n;++k)if(k!=j&&s.Obstacles[k].Z<=b.Z)
                            masque|=FRicocheyLevelPack::ObstacleContainsBall(s.Obstacles[k],rayon,t,w,r);
                        ouvert|=!masque;
                    }
                    visible+=ouvert;
                }
                assert(visible>=112);
            }

            assert(!progression(s,n-1,1,w)&&g.Holes.IsEmpty());
            assert(!progression(s,n,0,w)&&g.Holes.IsEmpty());
            assert(!progression(s,n,std::numeric_limits<float>::quiet_NaN(),w)&&g.Holes.IsEmpty());
            float dernier=0;
            for(int i=1;i<=dureeOuverture;++i){
                assert(progression(s,n,float(i)/dureeOuverture,w)==(i==dureeOuverture));
                assert(g.Holes.Num()==1&&g.Holes[0].Width>=dernier);
                dernier=g.Holes[0].Width;
                if(i==1)assert(!FRicocheyLevelPack::OpeningAdmits(g.Holes[0],{0,0},r));
            }
            const auto o=FRicocheyLevelPack::EffectiveOpening(g.Holes[0],17.f,w);
            for(double x:{-w.X+r,0.0,w.X-r})for(double y:{-w.Y+r,0.0,w.Y-r})
                assert(FRicocheyLevelPack::OpeningAdmits(o,{x,y},r));
            assert(!progression(s,0,.2f,w)&&g.Holes.IsEmpty());
        }
        printf("%s : %d modules, %d noyaux, trajectoires continues et fenêtre d'attaque sur 3 gabarits ; sas 90 pas.\n",
               nom(id),n,noyaux);
    }
    FRicocheyStageData autre;
    assert(!estBoss(autre)&&!progression(autre,1,1)&&autre.Gates.IsEmpty());
}
