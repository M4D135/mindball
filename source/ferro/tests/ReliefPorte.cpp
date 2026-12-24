#include "ReliefPorte.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>

namespace {
using Maillage=std::vector<portes::Sommet>;
using Horloge=std::chrono::steady_clock;
bool couvre(const Maillage& m,float x,float y,bool arriere){
    for(size_t i=0;i<m.size();i+=3){
        if(m[i].t[3]!=0.f||(m[i].n[2]>0.f)!=arriere)continue;
        float bas=1.e10f,haut=-1.e10f;
        for(int j=0;j<3;++j){
            const auto& a=m[i+j].p;
            const auto& b=m[i+(j+1)%3].p;
            const float p=(b[0]-a[0])*(y-a[1])-(b[1]-a[1])*(x-a[0]);
            bas=std::min(bas,p);haut=std::max(haut,p);
        }
        if(bas>=0.f||haut<=0.f)return true;
    }
    return false;
}
void ouvertures(){
    FRicocheyHoleData a,b;
    a.Shape="rect";a.Width=290;a.Height=270;a.X=-132;a.Y=-10;a.Rotation=24;
    b.Shape="round";b.Width=262;b.Height=318;b.Y=24;
    for(float x:{182.f,65.f}){
        b.X=x;
        const auto initial=portes::maillage(462,260,184,{a,b});
        const auto dense=reliefporte::densifier(initial);
        for(bool arriere:{false,true}){
            for(float q=-438.125f;q<449.f;q+=23.f)for(float t=-234.375f;t<249.f;t+=17.f)
                assert(couvre(initial,q,t,arriere)==couvre(dense,q,t,arriere));
        }
        for(const auto& v:dense)if(std::abs(v.n[2])>1.f){
            // Tout nœud déplacé est strictement éloigné de la lèvre.
            for(size_t k=0;k<initial.size();k+=3){
                if(initial[k].t[3]==0.f)continue;
                const auto& u=initial[k].p;const auto& w=initial[k+1].p;
                const float dx=w[0]-u[0],dy=w[1]-u[1];
                const float rx=v.p[0]-u[0],ry=v.p[1]-u[1];
                const float t=std::clamp((rx*dx+ry*dy)/std::max(1.e-8f,dx*dx+dy*dy),0.f,1.f);
                assert(std::hypot(rx-dx*t,ry-dy*t)>1.e-3f);
            }
        }
    }
    puts("Porte double, séparée puis recouvrante. Faces sans perte de couverture sur la grille témoin, lèvre fixe.");
}
double surface(const Maillage& m, bool apres){
    double total=0.;
    for(size_t i=0;i<m.size();i+=3){
        if(m[i].t[3]!=0.f)continue;
        const auto& a=m[i].p;const auto& b=m[i+1].p;const auto& c=m[i+2].p;
        const double s=double(b[0]-a[0])*(c[1]-a[1])-double(b[1]-a[1])*(c[0]-a[0]);
        if(apres)assert(s*m[i].n[2]<=.0001);
        total+=std::abs(s)*.5;
    }
    return total;
}
std::vector<double> temps;
double deltaMax=0.;
size_t nbMax=0,nb=0;
void controler(const Maillage& avant,float w,float h){
    const auto debut=Horloge::now();
    const auto apres=reliefporte::densifier(avant);
    temps.push_back(std::chrono::duration<double,std::micro>(Horloge::now()-debut).count());
    assert(!avant.empty()&&!apres.empty()&&apres.size()%3==0);
    const auto a=surface(avant,false),b=surface(apres,true);
    const double delta=std::abs(a-b)/a;
    if(delta>1e-5)std::fprintf(stderr,"surface %.9g %.9g ecart %.9g\n",a,b,delta);
    assert(delta<1.e-5);
    deltaMax=std::max(deltaMax,delta);nbMax=std::max(nbMax,apres.size());nb+=apres.size();
    size_t curseur=0;
    bool mobile=false;
    for(size_t i=0;i<apres.size();++i){
        const auto& v=apres[i];
        if(v.t[3]!=0.f){
            while(curseur<avant.size()&&avant[curseur].t[3]==0.f)++curseur;
            assert(curseur<avant.size()&&!std::memcmp(&v,&avant[curseur++],sizeof v));
            continue;
        }
        const float poids=std::abs(v.n[2])-1.f;
        assert(poids>=0.f&&poids<=1.f&&v.n[0]==0.f&&v.n[1]==0.f);
        mobile|=poids>0.f;
        assert(std::abs(v.p[3]-(v.p[0]+w)*.01f)<1.e-5);
        assert(std::abs(v.n[3]-(v.p[1]+h)*.01f)<1.e-5);
        if(std::abs(v.p[0])>=w-.0001f||std::abs(v.p[1])>=h-.0001f)assert(poids==0.f);
        const auto& u=apres[i-i%3+(i+1)%3];
        assert(std::hypot(u.p[0]-v.p[0],u.p[1]-v.p[1])<42.f);
    }
    while(curseur<avant.size())assert(avant[curseur++].t[3]==0.f);
    assert(mobile);
}
}
int main(){
    ouvertures();
    for(const auto dims:{FVector2D(462.,260.),FVector2D(360.,480.)}){
        controler(portes::maillage(dims.X,dims.Y,130.f,{}),dims.X,dims.Y);
        for(int e=1;e<=3;++e){
            FRicocheyLevelPack pack;
            assert(pack.LoadBundledEpisode(e));
            for(int i=0;i<pack.Num();++i)for(const auto& g:pack.Stage(i).Gates){
                TArray<FRicocheyHoleData> trous;
                for(const auto& h:g.Holes)trous.Add(FRicocheyLevelPack::EffectiveOpening(h,1.35f,dims));
                controler(portes::maillage(dims.X,dims.Y,g.Thickness,trous),dims.X,dims.Y);
            }
        }
    }
    std::sort(temps.begin(),temps.end());
    printf("Dalles %zu maillages, dont 2 pleins. Ecart surface relatif maxi %.4g, %zu sommets moyens, %zu maxi. Densification CPU mediane %.0f us p95 %.0f us pic %.0f us.\n",
           temps.size(),deltaMax,nb/temps.size(),nbMax,temps[temps.size()/2],temps[temps.size()*95/100],temps.back());
}
