#include "VitrailVortex.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using namespace vitrailvortex;
    using B=ERicocheyPowerUpKind;
    struct Sommet {scene::V p,n;};
    assert(maillage<Sommet>(Aucune).empty());
    size_t maxTriangles=0;
    for(const auto famille:{Oeil,Pyramide,Piliers,Frequence}){
        const auto mesh=maillage<Sommet>(famille);
        assert(!mesh.empty()&&mesh.size()%3==0);
        maxTriangles=std::max(maxTriangles,mesh.size()/3);
        for(size_t i=0;i<mesh.size();i+=3){
            const auto a=mesh[i].p,b=mesh[i+1].p,c=mesh[i+2].p;
            for(const auto& p:{a,b,c})assert(int(p.w)/10==famille&&p.z>=-120.f&&p.z<0.f);
            for(unsigned j=0;j<=16;++j)for(unsigned k=0;k<=16-j;++k){
                const float u=j/16.f,v=k/16.f,t=1.f-u-v;
                assert(std::hypot(a.x*u+b.x*v+c.x*t,a.y*u+b.y*v+c.y*t)>1.050f);
            }
        }
    }
    assert(maxTriangles<=100);
    Partie vortex;
    assert(vortex.demarrerVoyage(5));
    vortex.fenetre(1100,690);
    vortex.poseQA(308.,1090,2500,25.83);
    scene::Scene s;
    s.vue.oeil.z=float(vortex.vueSecurisee().z);
    for(const auto& gate:vortex.stage().Gates){
        const int i=int(s.portes.size());
        s.objets.emplace_back().porte=i;
        s.objets.back().pose.centre.z=gate.Z;
        s.objets.back().pose.ouvertures[0].rotation.w=i==0?1.f:0.f;
        auto& g=s.portes.emplace_back();
        for(const auto& h:gate.Holes)
            g.trous.Add(FRicocheyLevelPack::EffectiveOpening(h,vortex.temps(),vortex.monde()));
    }
    const auto cible=appui(s,0.f);
    assert(cible.porte&&cible.porte->trous.Num()==1);
    const auto& ouverture=cible.porte->trous[0];
    const auto copie=montage(cible,Oeil,1.f);
    assert(copie.centre.x==float(ouverture.X)&&copie.centre.y==-float(ouverture.Y));
    assert(copie.taille.x==float(ouverture.Width)*.5f&&copie.taille.y==float(ouverture.Height)*.5f);
    assert(copie.angles.z==-float(ouverture.Rotation));
    for(const auto dims:{FVector2D(1100,690),FVector2D(440,680)}){
        Partie p;
        assert(p.demarrerVoyage(5));
        p.fenetre(dims.X,dims.Y);
        unsigned contacts=0,poses=0;
        uint64 trace=0;
        for(int i=0;i<1300&&p.etat().Travel<1350.&&p.ancreVoyage(5);++i){
            auto in=p.pilote();in.bAdvance=true;in.bBoost=true;
            if(p.etat().bBallStuck){in.bLaunch=true;in.bBoost=false;in.bAdvance=false;}
            p.pas(in);
            trace=trace*1315423911ULL+p.trajectoireQA();
            for(const auto& e:p.evenements())contacts+=e.Type==ERicocheySimEvent::GateHit||
                e.Type==ERicocheySimEvent::GatePass||e.Type==ERicocheySimEvent::WallBounce;
            for(bool confort:{false,true}){
                const auto oeil=p.vueSecurisee(confort);
                const auto& g=p.stage().Gates[0];
                if(oeil.z>=g.Z&&oeil.z<=g.Z+g.Thickness){
                    const auto h=FRicocheyLevelPack::EffectiveOpening(g.Holes[0],p.temps(),p.monde());
                    assert(FRicocheyLevelPack::OpeningAdmits(h,{oeil.x,oeil.y},16.f));
                    ++poses;
                }
            }
        }
        assert(contacts&&poses);
        printf("Vol sas %gx%g : %u contacts/passages, %u vues dans le vrai sas, trace %016llx.\n",dims.X,dims.Y,contacts,poses,(unsigned long long)trace);
    }
    assert(vision(B::Shield)==Oeil&&vision(B::Pierce)==Pyramide&&vision(B::Multi)==Piliers&&vision(B::Slow)==Frequence);
    // Deux vraies collectes dans le Voyage livré (balises de
    // l'Observatoire), sans changer la composition de la section.
    for(const bool droite:{false,true}){
        Partie p;
        assert(p.demarrerVoyage(3));
        p.fenetre(1100,690);
        p.poseQA(967,42,1000,25);
        fx::Effets effets;
        Collecte recu;
        effets.accentArcade(B::Shield);effets.avancer(.36f,false);
        assert(recu.dose(effets,false)==0);
        FRicocheyInputFrame in{};
        in.bPaddleAbsolute=true;in.PaddleX=droite?.82f:-.82f;
        for(int i=0;i<15&&!recu.active;++i){
            p.pas(in);recu.avancer(p);
            effets.pas(p,{.15f,.46f,1.f,1.f},false);
        }
        assert(recu.active&&recu.genre==(droite?B::X2:B::Shield));
        effets.avancer(.45f,false);
        assert(recu.dose(effets,false)>.95f&&recu.dose(effets,true)==0.f);
        assert(vision(recu.genre)==(droite?Pyramide:Oeil));
    }
    printf("Sas : max %zu triangles translucides dans l'enveloppe extérieure, aucune couverture de l'ouverture ; deux vraies collectes, aucune dose Confort.\n",maxTriangles);
}
