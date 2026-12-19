#include "VolumeCouloir.hpp"
#include <cassert>
#include <cstdio>
using namespace volumecouloir;

static Point p(const std::array<float,4>& a){return {a[0],a[1],a[2]};}

int main(){
    constexpr float w=450,h=260,ep=108;
    const PoseBanc trajet(w,h);
    constexpr double raccord=1600,fin=raccord+ep;
    const auto gauche=peau(trajet,w,h,{0,49,800,1597,raccord});
    const auto droite=peau(trajet,w,h,{raccord,1640,fin,1850,2600});
    for(int f=0;f<4;++f){
        // Les anneaux ont exactement les mêmes coordonnées malgré le
        // découpage différent de chaque tronçon.
        assert(gauche[f][gauche[f].size()-2].p==droite[f][0].p);
        assert(gauche[f][gauche[f].size()-1].p==droite[f][2].p);
        assert(gauche[f][gauche[f].size()-2].n==droite[f][0].n);
        for(const auto* tube:{&gauche[f],&droite[f]})
            for(std::size_t n=0;n<tube->size();n+=3){
                const auto a=p((*tube)[n].p),b=p((*tube)[n+1].p),c=p((*tube)[n+2].p);
                const auto normaleTriangle=croix(b-a,c-a);
                assert(dot(normaleTriangle,normaleTriangle)>1.);
                assert(dot(normaleTriangle,p((*tube)[n].n))>0.);
            }
    }
    const auto bas=gauche[3][gauche[3].size()-2].p;
    const auto cote=gauche[1][gauche[1].size()-1].p;
    for(int k=0;k<3;++k)assert(bas[k]==cote[k]);
    assert(bas[3]==w&&gauche[3][gauche[3].size()-2].n[3]==raccord);
    assert(bas==droite[3][0].p&&droite[3][0].n[3]==raccord);
    const auto nouveau=peau(trajet,w,h,coupesBanc());
    int uvCourbe=0,uvMontee=0;
    for(const auto& v:nouveau[3]){
        const double x=v.p[3],s=v.n[3];
        const auto cible=placer(trajet,{x,h,s});
        assert(std::sqrt(dot(cible-p(v.p),cible-p(v.p)))<.001);
        assert(std::abs(x)==w&&std::isfinite(s));
        uvCourbe+=s>1800&&s<2300&&std::abs(v.p[0]-x)>5.;
        uvMontee+=s>3850&&s<4500&&v.p[1]<h-8.;
    }
    assert(uvCourbe>30&&uvMontee>50);
    FRicocheyHoleData ouverture;
    ouverture.Shape="rect";ouverture.Width=405;ouverture.Height=330;
    const auto mur=porte(trajet,w,h,ep,raccord,{ouverture});
    const auto source=portes::maillage(w,h,ep,{ouverture});
    assert(mur.size()==source.size()&&!mur.empty());
    bool devant=false,derriere=false;
    for(std::size_t i=0;i<mur.size();++i){
        const auto a=source[i].p;
        const auto cible=versGPU(placer(trajet,{a[0],a[1],raccord+a[2]}),a[3]);
        assert(mur[i].p==cible);
        const auto k=p(mur[i].n),t=p(mur[i].t);
        assert(std::abs(dot(k,k)-1.)<2e-6&&std::abs(dot(k,t))<2e-5);
        if(mur[i].p==std::array<float,4>{bas[0],bas[1],bas[2],a[3]})devant=true;
        const auto finP=versGPU(placer(trajet,{w,h,fin}),a[3]);
        if(mur[i].p==finP)derriere=true;
    }
    assert(devant&&derriere);
    // Caméra fixe, parois non planes, et déplacements sur les deux axes.
    assert(trajet(0).origine.z==0.);
    const auto on=trajet(4550).origine,off=PoseBanc(w,h,DirectionBanc::ligne)(4550).origine;
    assert(on.x-off.x< -200&&on.y-off.y< -150);
    for(const auto d:{DirectionBanc::gauche,DirectionBanc::droite,DirectionBanc::monte,DirectionBanc::descend}){
        const auto v=PoseBanc(w,h,d)(4550).origine;
        const double signe=d==DirectionBanc::gauche||d==DirectionBanc::monte?-1.:1.;
        if(d==DirectionBanc::gauche||d==DirectionBanc::droite)assert(v.x*signe>180.&&v.y==0.);
        else assert(v.y*signe>180.&&v.x==0.);
    }
    // À 500 cm/s on qualifie le raccord aux vrais pas 120 Hz, sans saut
    // de caméra ni zoom, puis le gabarit d'annonce à 480–930 cm du sas.
    double debitMin=1e6,debitMax=0.;
    const double pas=vitesseBanc/120.;
    int annonces=0;
    for(const auto format:{FVector2D{1376,774},FVector2D{440,680}}){
        const auto aspect=format.X/format.Y;
        const double demiH=aspect<1.?480.:260.;
        const double demiW=aspect<1.?360.:std::round(260.*aspect);
        const PoseBanc vol(demiW,demiH);
        for(double s=0;s<5600;s+=pas){
            const auto cam=vol(s);
            const auto prochaine=vol(s+pas);
            const double vitesse=std::sqrt(dot(prochaine.origine-cam.origine,prochaine.origine-cam.origine))/pas*vitesseBanc;
            debitMin=std::min(debitMin,vitesse);debitMax=std::max(debitMax,vitesse);
            assert(dot(avant(cam),avant(prochaine))>.99999);
            const auto raquette=vol(s+382);
            const auto bille=vol(s+912);
            assert(enVue(cam,raquette.origine).z>=375.&&enVue(cam,bille.origine).z>=850.);
            for(const auto z:portesBanc){
                if(z-s<480.||z-s>930.)continue;
                const auto f=vol(z);
                const auto centre=enVue(cam,f.origine);
                const double focale=(aspect<1.?489.15:511.5362)/demiH;
                const double u=centre.x/centre.z*focale/aspect;
                const double v=centre.y/centre.z*focale;
                assert(std::abs(u)<.55&&std::abs(v)<.55);
                const auto bordG=enVue(cam,f.placer(-85.,0)),bordD=enVue(cam,f.placer(85.,0));
                assert((bordD.x/bordD.z-bordG.x/bordG.z)*focale/aspect>.09);
                assert(centre.z>465.);++annonces;
            }
        }
    }
    assert(debitMin>499.9&&debitMax<500.1&&annonces>=850);
    printf("Trajet commun : vitesse %.3f–%.3f cm/s, %d annonces de sas lisibles aux deux gabarits.\n",debitMin,debitMax,annonces);
    printf("Volume FERRO : 4 faces, raccord exact; %zu sommets de porte liés au même repère.\n",mur.size());
}
