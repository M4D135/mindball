#include "Partie.hpp"
#include "RicocheyOriginalArtSpec.h"
#include "VolumeSphereMobile.hpp"
#include "VolumeBriqueMobile.hpp"
#include "VolumeBumper.hpp"
#include <cassert>
#include <cstdio>

static void traverser(char mode){
    using namespace volume_obstacle;
    using E=ERicocheySimEvent;
    constexpr double dt=1./120.;
    const bool vertical=mode=='Y'||mode=='V'||mode=='R',ab=mode=='A'||mode=='D',bumper=mode=='R'||mode=='P',brique=mode=='B'||mode=='V'||mode=='D'||bumper;
    FRicocheyObstacleData sph;
    sph.Id="sphere-mobile-qa";sph.Kind=bumper?"bumper":"block";sph.Shape=brique?"box":"sphere";sph.Mode=ab?"move_ab":vertical?"move_y":"move_x";
    sph.Width=sph.Height=sph.Depth=12.f;sph.Z=796.f;
    sph.RotationX=17;sph.RotationY=8;sph.Angle=13;
    // Cas contrôlé : toute la traversée a lieu entre les anciens
    // échantillons 0 et 1/4. Plus rapide que les obstacles livrés.
    sph.Amplitude=100.f;sph.Speed=180.f;sph.Phase=-float(sph.Speed*dt*.125);
    if(ab){
        sph.X=-320; sph.X2=320; sph.Y=-180; sph.Y2=180;
        sph.TravelTime=.10f; sph.PauseTime=.035f;
        sph.Phase=.5f*sph.TravelTime-float(dt*.125);
    }
    Partie mouvement;
    mouvement.fenetre(1100,690);assert(mouvement.demarrer(ERicocheyRunMode::Episode1,0,1));
    const auto m=mouvement.monde();
    for(const double f:{0.,.25,.5,.75,1.}){
        const auto c=FRicocheyLevelPack::EffectiveObstacleCenter(sph,float(dt*f),m);
        const auto v=local(sph,c,802.,{0.,0.,std::lerp(804.,801.,f)});
        volume_bumper::Compte compte;
        assert(bumper?!volume_bumper::dedans(v,compte):brique?!volume_brique::dedans(v):!coupe(Forme::sphere,v,v));
    }
    const auto tester=[&](const auto& resultat){
        assert(resultat.contact&&resultat.contact->fraction>0.&&resultat.contact->fraction<.25);
        return *resultat.contact;
    };
    const auto balayerBrique=[&](const auto& obstacle,P a,P b){
        if(!bumper)return brique_mobile::balayer(obstacle,m,802.,a,b,0.,dt);
        volume_bumper::Compte compte;
        const auto dedans=[&](P p){return volume_bumper::dedans(p,compte);};
        return brique_mobile::rechercher(obstacle,m,802.,a,b,0.,dt,0.,1.,true,volume_bumper::peutContenir,dedans);
    };
    const auto bNoir=brique?balayerBrique(sph,{0.,0.,804.},{0.,0.,801.}):brique_mobile::Resultat{};
    const auto noir=!brique?sphere_mobile::balayer(sph,m,802.,{0.,0.,804.},{0.,0.,801.},0.,dt):sphere_mobile::Resultat{};
    const auto bc=brique?tester(bNoir):brique_mobile::Contact{};
    const auto c=brique?sphere_mobile::Contact{bc.fraction,bc.temps,bc.point,bc.centre}:tester(noir);
    const double x=vertical?(brique?9.:6.05):ab?-4.:0.,y=vertical?0.:ab?(brique?9.:6.4):brique?9.:6.05;
    const auto verifierVide=[&](const FRicocheyObstacleData& o,P a,P b){
        if(brique){
            const auto vide=balayerBrique(o,a,b);
            assert(!vide.contact&&!vide.bordIncertain&&vide.parites<=24);
        }else{
            const auto vide=sphere_mobile::balayer(o,m,802.,a,b,0.,dt);
            assert(!vide.contact&&!vide.bordIncertain&&vide.intervalles<=192);
        }
    };
    verifierVide(sph,{x,y,804.},{x,y,801.});
    auto dephase=sph;
    const double amp=sph.Amplitude*(vertical?1.:m.X/360.);
    dephase.Phase=float(std::asin((brique?7.8:5.8)/amp));
    if(ab)dephase.Phase=.075f;
    verifierVide(dephase,{0.,0.,804.},{0.,0.,801.});
    printf("Balayage %c : fraction %.6f, t=%.9f s, point candidat=(%.4f,%.4f,%.4f) cm ; centre mobile=(%.5f,%.5f) ; %u intervalles.\n",
           mode,c.fraction,c.temps,c.point.x,c.point.y,c.point.z,c.centre.X,c.centre.Y,brique?bNoir.intervalles:noir.intervalles);

    constexpr float rayon=FRicocheyOriginalArtSpec::BallGameplayRadius;
    for(int cas=0;cas<3;++cas){
        const bool croise=cas==1;
        FRicocheyStageData section;section.Span=8000.f;section.Obstacles.Add(cas==2?dephase:sph);
        auto p=mouvement;
        p.poseQA(800.,4.f,1000,30);
        p.sectionCoqueQA(section);
        const FVector2D n(cas==0?x/std::max(40.,m.X-rayon):0.,cas==0?-y/std::max(40.,m.Y-rayon):0.);
        p.approcheRaquetteQA(n,{},4.f,-1120.f);
        FRicocheyInputFrame in{};in.bPaddleAbsolute=true;
        const auto avant=p.etat();
        p.pas(in);
        const auto e=p.etat();
        int catches=0,misses=0,impacts=0;
        for(const auto& evt:p.evenements()){
            catches+=evt.Type==E::PaddleCatch;misses+=evt.Type==E::PaddleMiss;
            impacts+=evt.Type==E::ObstacleHit||evt.Type==E::BumperHit;
        }
        assert(!impacts);
        if(croise){
            // Le vrai rebond est refusé une seule fois ; le service a
            // lieu après le mouvement du bloc, à sa vitesse légitime.
            assert(!catches&&misses==1&&e.Volleys==avant.Volleys&&!e.bServiceDiffere);
        }else{
            assert(catches==1&&misses==0&&e.Volleys==avant.Volleys+1);
            auto temoin=mouvement;
            temoin.poseQA(800.,4.,1000,30);
            section.Obstacles.Reset();temoin.sectionCoqueQA(section);
            temoin.approcheRaquetteQA(n,{},4.f,-1120.f);
            temoin.pas(in);
            assert(temoin.trajectoireQA()==p.trajectoireQA());
        }
        printf("Partie %c : trajectoire %s, catches=%d, misses=%d, vZ=%.2f ; aucun retour licite changé.\n",
               mode,croise?"occupée":cas==2?"déphasée":"au bord libre",catches,misses,e.BallDepthVelocity);
    }
}

static void borneVerticale(){
    FRicocheyObstacleData o;
    o.Id="sphere-qa-clamp";o.Shape="sphere";o.Mode="move_y";
    o.Width=o.Height=o.Depth=12.f;o.Y=150.f;
    o.Speed=1.5f;o.Amplitude=250.f;o.Phase=float(PI*.5);
    o.RotationX=-13.f;o.RotationY=11.f;
    constexpr double dt=1./120.;
    for(const double h:{260.,480.}){
        const FVector2D monde{360.,h};
        const double maximum=h-6.;
        const auto b=FRicocheyLevelPack::EffectiveObstacleCenter(o,0.f,monde);
        const auto f=FRicocheyLevelPack::EffectiveObstacleCenter(o,float(dt),monde);
        // En paysage, le cosinus vertical est plaqué au plafond ;
        // en portrait, identique mouvement mais sa valeur n'est pas clampée.
        if(h==260.){
            assert(b.Y==maximum&&f.Y==maximum);
            const auto ok=sphere_mobile::balayer(o,monde,802.,{0.,b.Y,804.},{0.,b.Y,801.},0.,dt);
            assert(ok.contact&&ok.contact->centre.Y==maximum);
            const auto vide=sphere_mobile::balayer(o,monde,802.,{0.,b.Y+6.05,804.},{0.,b.Y+6.05,801.},0.,dt);
            assert(!vide.contact&&!vide.bordIncertain);
        }else{
            assert(b.Y==400.&&f.Y<b.Y&&f.Y>399.);
            const auto ok=sphere_mobile::balayer(o,monde,802.,{0.,400.,804.},{0.,400.,801.},0.,dt);
            assert(ok.contact&&ok.contact->centre.Y==400.);
        }
    }
    auto neg=o;
    neg.Amplitude=-o.Amplitude;neg.Phase=-float(PI*.5);
    const FVector2D m{360.,480.};
    for(float t:{0.f,float(dt)}){
        const auto a=FRicocheyLevelPack::EffectiveObstacleCenter(o,t,m);
        const auto b=FRicocheyLevelPack::EffectiveObstacleCenter(neg,t,m);
        assert(a==b);
    }
    puts("Axe Y : phase cosinus, inversion amplitude/phase, plateau réellement clampé en paysage et libre en portrait.");
}
static void allerRetour(bool brique){
    using namespace volume_obstacle;
    FRicocheyObstacleData o;
    o.Id="sphere-qa-aller-retour";o.Shape="sphere";o.Mode="move_ab";
    o.Width=o.Height=o.Depth=12.f;o.X=-700.f;o.X2=700.f;o.Y=-430.f;o.Y2=430.f;
    o.RotationX=17.f;o.RotationY=8.f;o.TravelTime=.025f;o.PauseTime=.125f;
    // TravelTime est en réalité clampé à .1 s. La phase négative
    // fait traverser le retour du cycle à la première position.
    o.Phase=-.25f;
    const FVector2D m{360.,260.};
    auto centre=[&](double t){return FRicocheyLevelPack::EffectiveObstacleCenter(o,float(t),m);};
    for(double t:{.249,.250,.251,.349,.350,.351,.474,.475,.476,.574,.575,.576,.650,.699,.700,.701}){
        const bool depart=t<.30||t>.50;
        const auto c=centre(t);
        const auto c2=centre(t+1.e-5);
        assert(std::hypot(c.X-c2.X,c.Y-c2.Y)<.12);
        if(depart)assert(c.X<-353.&&c.Y<-253.);
        else assert(c.X>353.&&c.Y>253.);
        if(brique)assert(brique_mobile::balayer(o,m,800.,{c.X,c.Y,801.},{c.X,c.Y,799.},t,t+1.e-5).contact);
        else assert(sphere_mobile::balayer(o,m,800.,{c.X,c.Y,801.},{c.X,c.Y,799.},t,t+1.e-5).contact);
    }
    const auto avant=centre(.30),retour=centre(.525);
    assert(std::hypot(avant.X,avant.Y)<.01&&std::hypot(retour.X,retour.Y)<.01);
    assert(centre(.30-1.e-4).X<avant.X&&centre(.30+1.e-4).X>avant.X);
    assert(centre(.525-1.e-4).X>retour.X&&centre(.525+1.e-4).X<retour.X);
    const auto vide=sphere_mobile::balayer(o,m,800.,{345.,254.,801.},{345.,254.,799.},.390,.398);
    assert(!vide.contact&&!vide.bordIncertain);
    const auto tropLong=sphere_mobile::balayer(o,m,800.,{345.,254.,801.},{345.,254.,799.},.35,.475);
    assert(!tropLong.contact&&tropLong.intervalles<=192);
    auto immobile=o;immobile.X2=immobile.X;immobile.Y2=immobile.Y;
    const auto c=FRicocheyLevelPack::EffectiveObstacleCenter(immobile,.30f,m);
    const auto station=sphere_mobile::balayer(immobile,m,800.,{c.X,c.Y,807.},{c.X,c.Y,793.},.29,.31);
    assert(station.contact);
    puts("A/B : phase négative et cycle, départ/arrêt/inversion, durée basse clampée, extrémités clampées, course nulle.");
}
static void chanfreinBrique(char mode){
    const bool vertical=mode=='Y',ab=mode=='A';
    using namespace volume_obstacle;
    FRicocheyObstacleData o;
    o.Kind="block";o.Shape="box";o.Mode=ab?"move_ab":vertical?"move_y":"move_x";
    o.Width=200;o.Height=160;o.Depth=240;
    o.Angle=41;o.RotationX=27;o.RotationY=-19;
    o.Amplitude=1.5;o.Speed=15.;
    if(ab){o.X=-.375f;o.X2=.375f;o.Y=-.5f;o.Y2=.5f;o.TravelTime=.25f;o.PauseTime=.10f;o.Phase=.125f;}
    const FVector2D m{520.,260.};
    const double z=1250.,dt=1./120.;
    const auto centre=FRicocheyLevelPack::EffectiveObstacleCenter(o,float(dt*.5),m);
    const auto monde=[&](P p){
        constexpr double rad=3.14159265358979323846/180.;
        const double a=o.RotationX*rad,b=o.RotationY*rad,c=o.Angle*rad;
        p={p.x*o.Width,p.y*o.Height,p.z*o.Depth};
        p={p.x,std::cos(a)*p.y-std::sin(a)*p.z,std::sin(a)*p.y+std::cos(a)*p.z};
        p={std::cos(b)*p.x+std::sin(b)*p.z,p.y,-std::sin(b)*p.x+std::cos(b)*p.z};
        return P{std::cos(c)*p.x-std::sin(c)*p.y+centre.X,std::sin(c)*p.x+std::cos(c)*p.y,p.z+z};
    };
    constexpr P a{.49,.49,.13},b{.49,.49,.19};
    assert(coupe(Forme::boite,a,b)&&!volume_brique::coupe(a,b));
    const auto libre=brique_mobile::balayer(o,m,z,monde(a),monde(b),0.,dt);
    assert(!libre.contact);
    // Même bras, même segment, mais déphasé : aucun refus de la zone
    // évidée. Une borne incapable de conclure garde la permission.
    auto dephase=o;dephase.Phase=ab?.150f:.21f;
    const auto vide=brique_mobile::balayer(dephase,m,z,monde(a),monde(b),0.,dt);
    assert(!vide.contact);
    constexpr P c{.39,.39,.13},d{.39,.39,.19};
    assert(volume_brique::coupe(c,d));
    const auto plein=brique_mobile::balayer(o,m,z,monde(c),monde(d),0.,dt);
    assert(plein.contact&&plein.parites<=24);
    const auto localContact=local(o,plein.contact->centre,z,plein.contact->point);
    assert(volume_brique::dedans(localContact));
    printf("Brique %c : coin traversable et déphasé (%u/%u parités), matière voisine (%u), aucune boîte restrictive.\n",mode,libre.parites,vide.parites,plein.parites);
}

static void clampBriqueVerticale(){
    FRicocheyObstacleData o;
    o.Kind="block";o.Shape="box";o.Mode="move_y";
    o.Width=54.;o.Height=20.;o.Depth=34.;o.Y=150.;
    o.RotationX=10.;o.RotationY=17.;
    o.Amplitude=210.;o.Speed=1.5;o.Phase=float(PI*.5);
    const double t=1./120.;
    for(double h:{260.,480.}){
        const FVector2D m{520.,h};
        const auto c=FRicocheyLevelPack::EffectiveObstacleCenter(o,float(t),m);
        assert(h==260.?c.Y==250.:c.Y>359.&&c.Y<360.);
        const auto hit=brique_mobile::balayer(o,m,800.,{0.,c.Y,804.},{0.,c.Y,801.},0.,t);
        assert(hit.contact&&hit.contact->centre.Y>=c.Y);
        const auto vide=brique_mobile::balayer(o,m,800.,{0.,c.Y+60.,804.},{0.,c.Y+60.,801.},0.,t);
        assert(!vide.contact&&!vide.bordIncertain&&vide.parites==0&&vide.intervalles==1);
    }
    puts("Brique verticale : amplitude non redimensionnée, clamp largeur/hauteur vérifié ; chemin lointain 1 intervalle, 0 parité.");
}
static void unionBumper(){
    using namespace volume_obstacle;
    for(const auto &[point,attendu]:std::array<std::pair<P,bool>,5>{
        std::pair{P{.007,.013,-.273},true}, // chevauche deux coquilles
        std::pair{P{.333,.014,-.203},true},
        std::pair{P{.38,.15,-.201},true},   // matériel de la troisième seule
        std::pair{P{.44,.44,-.195},false}, // dans la boîte, hors du vrai volume
        std::pair{P{.46,.104,.207},false}}){
        volume_bumper::Compte compte;
        assert(volume_bumper::dedans(point,compte)==attendu&&!compte.incomplet);
        printf("Bumper local (%.3f,%.3f,%.3f) %s : %u nœuds, %u triangles.\n",
               point.x,point.y,point.z,attendu?"occupé":"libre",compte.noeuds,compte.triangles);
    }
    FRicocheyObstacleData bumper;
    bumper.Kind="bumper";bumper.Mode="fixed";
    bumper.Width=bumper.Height=bumper.Depth=100.f;
    bumper.RotationX=10.f;bumper.RotationY=15.f;
    const FVector2D m{520.,260.};
    volume_bumper::Compte c;
    auto dedans=[&](P p){return volume_bumper::dedans(p,c);};
    auto cherche=[&](P a,P b){return brique_mobile::rechercher(bumper,m,800.,a,b,0.,1./120.,0.,1.,true,
                                                volume_bumper::peutContenir,dedans);};
    assert(cherche({0.,0.,801.},{0.,0.,799.}).contact);
    const auto libre=cherche({78.,78.,801.},{78.,78.,799.});
    assert(!libre.contact&&!libre.bordIncertain&&libre.parites==0&&libre.intervalles==1);
    // Budget déjà épuisé : pas de nouvelle décision opaque.
    c.noeuds=volume_bumper::budgetNoeuds;
    assert(!cherche({0.,0.,801.},{0.,0.,799.}).contact&&c.incomplet);
}
int main(){
    traverser('X');
    traverser('Y');
    traverser('A');
    traverser('B');
    traverser('V');
    traverser('D');
    traverser('P');
    traverser('R');
    unionBumper();
    borneVerticale();
    allerRetour(false);
    allerRetour(true);
    chanfreinBrique('X');
    chanfreinBrique('Y');
    chanfreinBrique('A');
    clampBriqueVerticale();
}
