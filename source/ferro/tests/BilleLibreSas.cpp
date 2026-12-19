#include "Partie.hpp"
#include "RicocheyOriginalArtSpec.h"
#include <cassert>
#include <cstdio>

namespace {
using E=ERicocheySimEvent;
constexpr double rayon=FRicocheyOriginalArtSpec::BallGameplayRadius;
int events(const Partie& p,E type){
    int n=0; for(const auto& evt:p.evenements())n+=evt.Type==type; return n;
}
bool intrusionSas(const Partie& p,const FRicocheyGateData& g){
    const auto& v=p.etat();
    if(v.bServiceDiffere)return false;   // La sphère n'existe pas à l'écran.
    const auto m=p.monde();
    const double z=v.Travel+v.BallDepth;
    const auto dz=std::max({0.,g.Z-z,z-(g.Z+std::clamp(g.Thickness,40.f,700.f))});
    if(dz>=rayon-.05)return false;
    const auto rayonCoupe=float(std::sqrt(rayon*rayon-dz*dz));
    const FVector2D xy{v.Ball.X*(m.X-rayon),-v.Ball.Y*(m.Y-rayon)};
    for(const auto& h:g.Holes)
        if(FRicocheyLevelPack::OpeningAdmits(
           FRicocheyLevelPack::EffectiveOpening(h,p.temps(),m),xy,rayonCoupe))return false;
    return true;
}
void borneBoutPortant(bool mobile,bool portrait=false){
    // Graine et commandes du signal utilisateur. Aucun poseQA ni rebond injecté.
    Partie p;
    p.fenetre(portrait?440:1100,portrait?680:690);
    assert(p.demarrerInfiniQA(0x90b8742cf3ae619dULL,mobile?1:0));
    const auto porte=p.stage().Gates[portrait?1:0];
    assert(porte.Holes[0].Mode==(mobile?"slider":"fixed"));
    const int choc=portrait?284:mobile?152:181;
    const double contact=porte.Z-rayon-.5;
    FRicocheyInputFrame in{};
    in.bPaddleAbsolute=in.bAdvance=in.bBoost=true;
    in.PaddleX=mobile&&!portrait?-.95f:.95f; in.PaddleY=portrait?.75f:mobile?-.75f:0.f;
    for(int tick=1;tick<=choc+1;++tick){
        p.pas(in);
        const auto v=p.etat();
        assert(!v.bBallStuck);
        if(tick==choc){
            assert(events(p,E::GateHit)==1&&p.contactsVisuels().Num()==1);
            assert(std::abs(v.Travel+v.BallDepth-contact)<.002);
            assert(std::abs(p.contactsVisuels()[0].surface-porte.Z)<.002);
            assert(v.BallDepthVelocity==(mobile?-1160.f:-1120.f));
            assert(!intrusionSas(p,porte));
        }
        if(tick==choc+1) {
            assert(!events(p,E::PaddleCatch)&&events(p,E::PaddleMiss)==1);
            assert(v.bServiceDiffere&&v.BallDepthVelocity==0.);
        }
    }
    const auto pertes=p.etat().Lives;
    bool reprise=false, sort=false;
    in.bBoost=false;

    for(int tick=0;tick<140;++tick){
        const auto m=p.monde();
        auto h=FRicocheyLevelPack::EffectiveOpening(porte.Holes[0],p.temps()+1.f/120.f,m);
        const double r=p.demiRaquette();
        in.PaddleX=float(h.X/std::max(40.,m.X-r));
        in.PaddleY=float(-h.Y/std::max(40.,m.Y-r));
        p.pas(in);
        assert(!intrusionSas(p,porte));
        assert(p.etat().Lives>=pertes&&!events(p,E::PaddleMiss));
        reprise|=!p.etat().bServiceDiffere;
        if(reprise&&p.etat().Travel+p.etat().BallDepth>porte.Z+porte.Thickness+rayon){sort=true;break;}
    }
    assert(reprise&&sort);
    printf("Dérive %s %s : impact exact t%d centre %.5f, aucun renvoi dans la dalle, repositionnement et vrai service.\n",
           mobile?"slider":"fixe",portrait?"portrait":"paysage",choc,contact);
}

Partie departRaccord(bool portrait,bool mur){
    Partie p;
    p.fenetre(portrait?440:1100,portrait?680:690);
    assert(p.demarrer(ERicocheyRunMode::Episode1,0,1));
    FRicocheyStageData amont,aval;
    amont.Span=2000.f;aval.Span=8000.f;
    FRicocheyPowerUpData taille;taille.Kind="bigger";taille.Id="vrai-bigger";taille.Z=1972.f;
    amont.PowerUps.Add(taille);
    if(mur){
        FRicocheyGateData g;g.Id="qa-raccord-vraie-ouverture";g.Z=20.f;g.Thickness=105.f;
        FRicocheyHoleData h;h.Shape="rect";h.Width=h.Height=138.f;g.Holes.Add(h);
        aval.Gates.Add(g);
    }
    p.poseQA(1980.,67.,0,30);
    p.sectionCoqueQA(amont);
    assert(p.sectionSuivanteCoqueQA(aval));
    p.approcheRaquetteQA({},{},67.f,-1120.f);
    return p;
}
void tirLicite(bool portrait){
    // Bonus pris par le vrai moteur ; seule la construction du raccord est QA.
    // L'ouverture est bien plus étroite que la raquette agrandie, mais laisse
    // toute la sphère, même quand son rayon mord sur la profondeur du mur.
    auto p=departRaccord(portrait,true), reference=departRaccord(portrait,false);
    FRicocheyInputFrame in{};in.bPaddleAbsolute=true;
    int catches=0;
    for(int t=0;t<10;++t){
        p.pas(in);reference.pas(in);
        const auto& a=p.etat(); const auto& b=reference.etat();
        assert(a.Ball==b.Ball&&a.BallVelocity==b.BallVelocity&&a.Travel==b.Travel);
        assert(a.BallDepth==b.BallDepth&&a.BallDepthVelocity==b.BallDepthVelocity);
        assert(a.Lives==b.Lives&&!a.bServiceDiffere&&p.demiRaquette()>130.f);
        catches+=events(p,E::PaddleCatch);
        assert(!events(p,E::GateHit));
    }
    assert(catches==1);
    printf("Raccord %s : vrai Bigger, ouverture 138 cm, renvoi licite identique au témoin sans dalle.\n",portrait?"portrait":"paysage");
}
}
int main(){borneBoutPortant(false);borneBoutPortant(true);borneBoutPortant(true,true);tirLicite(false);tirLicite(true);}
