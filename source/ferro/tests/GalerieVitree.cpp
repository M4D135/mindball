#include "Scene.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using namespace galerievitree;
    unsigned sas=0;
    for(unsigned graine=0;graine<128;++graine)
        for(unsigned i=0;i<70;++i){
            if(i<8)assert(!bassin(i,graine));
            if(i<13)assert(!atelier(i,graine));
            if(i<16)assert(!fantome(i,graine));
            if(fantome(i,graine)){
                for(auto j:{i-1,i,i+1})assert(!atelier(j,graine)&&!bassin(j,graine));
                assert(!fantome(i+1,graine));
            }
            if(atelier(i,graine))assert(!bassin(i,graine)&&!bassin(i+1,graine)&&!bassin(i-1,graine));
            if(bassin(i,graine)){
                assert(!bassin(i+1,graine));
                ++sas;
            }
        }
    assert(sas>700 && sas<900);
    struct Sommet {scene::V p,n;};
    const auto mesh=meduse<Sommet>();
    assert(mesh.size()/3==516);
    for(const auto w:{390.f,462.f,624.f}){
        unsigned verr=0, b=0;
        bassin(w,260,0,9500,-100,7500,103,[&](const Objet& o){
            if(o.type==Vitres)++verr;
            if(o.type==Meduse){
                assert(std::abs(o.p.x)-o.t.x*.5f>w+16.f && std::abs(o.p.x)+o.t.x*.5f<w+retrait);
                ++b;
            }else assert(std::abs(o.p.x)-o.t.x*.5f>=w-.01f);
        });
        assert(verr==2&&b>2&&b<=24);
    }
    const auto fixe=ateliermagnetique::maillage<Sommet>(false);
    const auto mobile=ateliermagnetique::maillage<Sommet>(true);
    const auto loin=ateliermagnetique::maillage<Sommet>(false,true);
    assert(fixe.size()/3<3600 && mobile.size()/3<400);
    assert(loin.size()*2<fixe.size());
    assert(!ateliermagnetique::simplifie(1300.f,511.53f,690.f,260.f));
    assert(!ateliermagnetique::simplifie(3100.f,511.53f,690.f,260.f));
    assert(ateliermagnetique::simplifie(4000.f,511.53f,690.f,260.f));
    for(const auto w:{390.f,462.f,624.f}){
        unsigned compte=0;
        cellule(true,w,260,0,9500,-100,7500,103,[&](const Objet& o){
            if(o.type!=Bobine && o.type!=Masselotte)return;
            ++compte;
            auto verifier=[&](const auto& m){
                for(const auto& v:m){
                    const float x=o.p.x+o.t.x*v.p.x;
                    const float y=o.t.y*v.p.y,z=o.t.z*v.p.z;
                    assert(std::abs(x)>w+16.f && std::abs(x)<w+retrait-1.f);
                    const float rayon=o.type==Bobine?std::abs(y):std::hypot(y,z);
                    assert(std::abs(o.p.y)+rayon<260.f);
                }
            };
            if(o.type==Bobine){verifier(fixe);verifier(loin);}
            else verifier(mobile);
        });
        assert(compte>2 && compte<=32);
    }
    Partie a;
    assert(a.demarrerInfiniQA(27,7));
    a.fenetre(1100,690);
    scene::Scene cadre,temoin,confort,sansLOD;
    bool entre=false,sortie=false;
    for(int i=0;i<9500 && !a.perdu();++i){
        auto in=a.pilote();in.bBoost=false;
        a.pas(in);
        const int secteur=a.etat().Stage;
        if(!entre&&secteur==8){
            entre=true;
            cadre.construire(a,1100,690,false,false);
            temoin.construire(a,1100,690,false,false,nullptr,true,true,true,true,true,false);
            confort.construire(a,1100,690,false,true);
            assert(cadre.portes.size()==temoin.portes.size());
            for(size_t p=0;p<cadre.portes.size();++p){
                const auto& x=cadre.portes[p];const auto& y=temoin.portes[p];
                assert(x.cle==y.cle&&x.epaisseur==y.epaisseur&&x.trous.Num()==y.trous.Num());
                for(int j=0;j<x.trous.Num();++j)
                    assert(x.trous[j].Width==y.trous[j].Width && x.trous[j].X==y.trous[j].X);
            }
            unsigned formes=0,formesCalmes=0;
            for(const auto& o:cadre.objets)if(o.forme==scene::MeduseAbyssale)++formes;
            for(const auto& o:confort.objets)if(o.forme==scene::MeduseAbyssale)++formesCalmes;
            assert(formes && formes==formesCalmes);
        }
        if(entre&&secteur==9){sortie=true;break;}
    }
    assert(entre && sortie);
    Partie b;
    assert(b.demarrerInfiniQA(27,13));
    b.fenetre(1100,690);
    entre=sortie=false;
    for(int i=0;i<13000 && !b.perdu();++i){
        auto in=b.pilote();in.bBoost=false;b.pas(in);
        const int secteur=b.etat().Stage;
        if(!entre&&secteur==14){
            assert(b.stage().Theme.AtelierMagnetique);
            cadre.construire(b,1100,690,false,false);
            temoin.construire(b,1100,690,false,false,nullptr,true,true,true,true,true,false);
            confort.construire(b,1100,690,false,true);
            assert(cadre.portes.size()==temoin.portes.size());
            for(size_t p=0;p<cadre.portes.size();++p){
                const auto& x=cadre.portes[p];const auto& y=temoin.portes[p];
                assert(x.cle==y.cle && x.epaisseur==y.epaisseur && x.trous.Num()==y.trous.Num());
                for(int j=0;j<x.trous.Num();++j)
                    assert(x.trous[j].Width==y.trous[j].Width&&x.trous[j].X==y.trous[j].X);
            }
            unsigned formes=0,formesCalmes=0;
            for(const auto& o:cadre.objets)if(o.forme==scene::MasselotteAtelier)++formes;
            for(const auto& o:confort.objets)if(o.forme==scene::MasselotteAtelier)++formesCalmes;
            assert(formes && formes==formesCalmes);
            sansLOD.construire(b,1100,690,false,false,nullptr,true,true,true,true,true,true,false);
            assert(cadre.objets.size()==sansLOD.objets.size());
            unsigned simplifiees=0;
            for(size_t i=0;i<cadre.objets.size();++i){
                const auto& x=cadre.objets[i];
                const auto& y=sansLOD.objets[i];
                if(x.forme==scene::BobineAtelierLoin){
                    assert(y.forme==scene::BobineAtelier);
                    ++simplifiees;
                }else assert(x.forme==y.forme);
                assert(x.pose.centre.x==y.pose.centre.x&&x.pose.centre.y==y.pose.centre.y&&x.pose.centre.z==y.pose.centre.z);
            }
            assert(simplifiees>0);
            entre=true;
        }
        if(entre&&secteur==15){sortie=true;break;}
    }
    assert(entre && sortie);
    printf("Atelier : %zu triangles bobine près / %zu loin + %zu triangles mobile ; raccords 14 → 15 → 16, portes inchangées.\n",fixe.size()/3,loin.size()/3,mobile.size()/3);
    const auto borne=arcadefantome::vitrine<Sommet>();
    assert(borne.size()/3<480);
    for(const auto w:{390.f,462.f,624.f}){
        unsigned compte=0;
        cellule(false,w,260,0,9500,-100,7500,103,[&](const Objet& o){
            if(o.type!=BorneFantome)return;
            ++compte;
            const float a=(o.p.x>0?-24.f:204.f)*3.1415926535f/180.f;
            for(const auto& v:borne){
                const float x=o.p.x+std::cos(a)*v.p.x*o.t.x+std::sin(a)*v.p.z*o.t.z;
                const float y=o.p.y+v.p.y*o.t.y;
                assert(std::abs(x)>w+16.f && std::abs(x)<w+retrait-1.f);
                assert(std::abs(y)<260.f);
            }
        },true);
        assert(compte>2 && compte<=12);
    }
    Partie fantomeA,fantomeB;
    assert(fantomeA.demarrerInfiniQA(27,15) && fantomeB.demarrerInfiniQA(27,15));
    fantomeA.fenetre(1100,690);fantomeB.fenetre(1100,690);
    entre=sortie=false;
    for(int i=0;i<13000 && !fantomeA.perdu();++i){
        auto in=fantomeA.pilote();in.bBoost=false;
        fantomeA.pas(in);fantomeB.pas(in);
        const auto& x=fantomeA.etat();const auto& y=fantomeB.etat();
        assert(x.Stage==y.Stage&&x.Tick==y.Tick&&x.Travel==y.Travel&&x.BallDepth==y.BallDepth&&x.Lives==y.Lives&&x.Score==y.Score);
        if(!entre&&x.Stage==16){
            assert(fantomeA.stage().Theme.ArcadeFantome);
            cadre.construire(fantomeA,1100,690,false,false);
            temoin.construire(fantomeB,1100,690,false,false,nullptr,true,true,true,true,true,false);
            unsigned formes=0;
            for(const auto& o:cadre.objets)formes+=o.forme==scene::ArcadeVitrine;
            assert(formes && formes<=12);
            for(const auto& o:temoin.objets)assert(o.forme!=scene::ArcadeVitrine);
            assert(cadre.portes.size()==temoin.portes.size());
            for(size_t p=0;p<cadre.portes.size();++p){
                const auto& a=cadre.portes[p];const auto& b=temoin.portes[p];
                assert(a.cle==b.cle && a.epaisseur==b.epaisseur && a.trous.Num()==b.trous.Num());
                for(int j=0;j<a.trous.Num();++j)
                    assert(a.trous[j].Width==b.trous[j].Width&&a.trous[j].X==b.trous[j].X);
            }
            entre=true;
        }
        if(entre&&x.Stage==17){sortie=true;break;}
    }
    assert(entre && sortie);
    printf("Arcade fantôme : %zu triangles par borne, parcours identique 16 → 17 → 18, portes inchangées.\n",borne.size()/3);
    printf("Bassin : %u secteurs répartis ; %zu triangles par méduse ; véritables raccords 8 → 9 → 10, portes inchangées.\n",sas,mesh.size()/3);
}
