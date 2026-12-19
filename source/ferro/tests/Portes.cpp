#include "Portes.hpp"
#include <cassert>
#include <cstdio>

using portes::Sommet;
static FVector2D p(const Sommet& v){return {v.p[0],v.p[1]};}
static double cross(FVector2D a,FVector2D b){return a.X*b.Y-a.Y*b.X;}
static bool couvre(const std::vector<Sommet>& m,FVector2D q){
    for(size_t i=0;i+2<m.size();i+=3){
        if(std::max({std::abs(m[i].p[2]),std::abs(m[i+1].p[2]),std::abs(m[i+2].p[2])})>.01f)continue;
        const auto a=p(m[i]),b=p(m[i+1]),c=p(m[i+2]);
        const double x=cross(b-a,q-a),y=cross(c-b,q-b),z=cross(a-c,q-c);
        if(std::min({x,y,z})>=-.001||std::max({x,y,z})<=.001)return true;
    }
    return false;
}
static float verifieProfondeur(const std::vector<Sommet>& m){
    assert(!m.empty()&&m.size()%3==0);
    float max=0;bool manche=false,face=false;
    for(const auto& v:m){
        for(float x:v.p)assert(std::isfinite(x));
        for(float x:v.n)assert(std::isfinite(x));
        for(float x:v.t)assert(std::isfinite(x));
        const auto produit=v.t[0]*v.n[0]+v.t[1]*v.n[1]+v.t[2]*v.n[2];
        assert(std::abs(produit)<1e-5);
        assert(std::abs(v.t[0]*v.t[0]+v.t[1]*v.t[1]+v.t[2]*v.t[2]-1)<1e-5);
        assert(v.t[3]==(std::abs(v.n[2])<.5f?1.f:0.f));
        if(v.t[3]>0)assert(std::abs(v.t[2])<1e-5);
        else {
            assert(v.t[0]==1&&v.t[1]==0&&v.t[2]==0);
            face=true;
        }
        max=std::max(max,v.p[2]);
        if(v.p[2]>0&&std::abs(v.n[2])<.01f)manche=true;
    }
    assert(manche&&face);
    return max;
}
int main(){
    assert(couvre(portes::maillage(360,480,180,{}),{0,0}));
    FRicocheyHoleData rect;
    rect.Shape="rect";rect.Width=300;rect.Height=280;
    auto une=portes::maillage(360,480,650,{rect});
    assert(!couvre(une,{0,0})&&couvre(une,{260,0})&&verifieProfondeur(une)==650);
    FRicocheyHoleData tri,rond;
    tri.Shape="triangle";tri.X=-120;tri.Y=80;tri.Width=420;tri.Height=380;tri.Rotation=17;
    rond.Shape="round";rond.X=170;rond.Y=-120;rond.Width=260;rond.Height=300;
    auto deux=portes::maillage(360,480,900,{tri,rond});
    assert(!couvre(deux,FRicocheyLevelPack::OpeningPassCenter(tri)));
    assert(!couvre(deux,FRicocheyLevelPack::OpeningPassCenter(rond)));
    assert(verifieProfondeur(deux)==700);
    assert(portes::maillage(-1,480,300,{}).empty());
    int total=0;
    for(int ep=1;ep<=3;++ep){
        FRicocheyLevelPack pack;
        assert(pack.LoadBundledEpisode(ep));
        assert(pack.Num()==50);
        for(int i=0;i<pack.Num();++i)
            for(const auto& gate:pack.Stage(i).Gates){
                TArray<FRicocheyHoleData> trous;
                for(const auto& h:gate.Holes)trous.Add(FRicocheyLevelPack::EffectiveOpening(h,0,{462,260}));
                auto m=portes::maillage(462,260,gate.Thickness,trous);
                assert(!m.empty());
                for(const auto& v:m){
                    assert(std::abs(v.t[0]*v.n[0]+v.t[1]*v.n[1]+v.t[2]*v.n[2])<1e-5);
                }
                ++total;
            }
    }
    printf("%d portes des 150 stages reconstruisibles au format paysage.\n",total);
    printf("Portes Unreal : plein, rectangle, triangle + cercle et traversées 650/700 vérifiées ; %zu triangles.\n",deux.size()/3);
}
