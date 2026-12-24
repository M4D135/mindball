#include "Partie.hpp"
#include "RicocheyOriginalArtSpec.h"
#include <cassert>
#include <cmath>
#include <cstdio>

namespace {
using Pack=FRicocheyLevelPack;
constexpr double r=FRicocheyOriginalArtSpec::BallGameplayRadius;
int echecs=0,total=0;
enum class Action {relance,front,maintien};
FRicocheyInputFrame viser(const Partie& p,FVector2D q){
    const auto m=p.monde();
    FRicocheyInputFrame in{};
    in.bPaddleAbsolute=true;
    in.PaddleX=float(q.X/(m.X-p.demiRaquette()));
    in.PaddleY=float(-q.Y/(m.Y-p.demiRaquette()));
    assert(std::abs(in.PaddleX)<=1.&&std::abs(in.PaddleY)<=1.);
    return in;
}
FVector2D position(const Partie& p){
    const auto m=p.monde(),b=p.etat().Ball;
    return {b.X*(m.X-r),-b.Y*(m.Y-r)};
}
int renvois(const Partie& p){
    int n=0;
    for(const auto& evt:p.evenements())n+=evt.Type==ERicocheySimEvent::PaddleCatch;
    return n;
}
Partie secteur(int largeur,int numero){
    Partie p{ERicocheyBareme::Ferro};
    p.fenetre(largeur,largeur==440?680:690);
    assert(p.reprendreVoyage({.section=numero-1,.vies=8,.tick=98061,.bareme=2}));
    return p;
}
// La pose et la Colle seules sont placées. Même décor, commandes et collisions
// que dans le Voyage. Le vrai ramassage est couvert séparément par ColleSolide.
void placer(Partie& p,double z,FVector2D a){
    p.poseQA(z-1.,1.f,1000,139.f);
    const auto m=p.monde();
    const auto i=viser(p,a);
    p.approcheRaquetteQA({a.X/(m.X-r),-a.Y/(m.Y-r)},{i.PaddleX,i.PaddleY},1.f,0.f);
    p.collerBilleQA();
}
void resultat(const Partie& p,const char* nom,int n,int tirs,FVector2D arrivee,bool ok){
    ++total;echecs+=!ok;
    std::printf("%s S%d %s %s pas=%d x=%.4f y=%.4f tirs=%d\n",
        p.monde().X<400?"portrait":"paysage",p.etat().Stage+1,nom,ok?"OK":"ECHEC",n,arrivee.X,arrivee.Y,tirs);
}
void essayer(Partie p,const char* nom,double z,FVector2D a,FVector2D b,Action action,bool libre=false){
    placer(p,z,a);
    if(action==Action::front)p.pas(viser(p,a)); // relâcher avant le front de boost
    const auto depart=p.etat();
    assert(depart.bBallStuck&&depart.Travel==z-1.&& (position(p)-a).Size()<.001);
    auto in=viser(p,b);
    in.bBoost=action!=Action::relance;
    in.bLaunch=action==Action::relance;
    const int duree=action==Action::maintien?260:1;
    int tirs=0,n=0;
    bool ok=true;
    for(;n<duree;){
        p.pas(in);++n;
        tirs+=renvois(p);
        const auto& e=p.etat();
        ok&=e.Travel==depart.Travel&&e.Speed==0.&&e.Lives==depart.Lives&&e.Score==depart.Score&&
            e.Tick==depart.Tick+n&&e.Paddle.X==in.PaddleX&&e.Paddle.Y==in.PaddleY;
        if(libre)ok&=!e.bBallStuck&&tirs==1&&e.BallDepthVelocity>0.&&(position(p)-b).Size()<.001;
        else ok&=e.bBallStuck&&tirs==0&&e.Ball==depart.Ball&&e.BallDepthVelocity==0.;
        if(!ok)break;
    }
    const auto arrivee=position(p);
    if(ok&&!libre){
        auto retour=viser(p,a);retour.bLaunch=true;
        p.pas(retour);
        ok=!p.etat().bBallStuck&&renvois(p)==1&&p.etat().BallDepthVelocity>0.&&
           p.etat().Travel==depart.Travel&&(position(p)-a).Size()<.001;
    }
    resultat(p,nom,n,tirs,arrivee,ok);
}
void depuisLeDepart(int w){
    Partie p{ERicocheyBareme::Ferro};
    p.fenetre(w,w==440?680:690);
    assert(p.demarrerVoyageLoot(true,false,0x5ba9df300001ULL));
    for(int n=0;n<6000&&!p.perdu();++n){
        auto in=p.pilote();
        in.bAdvance=!p.etat().bBallStuck;
        in.bLaunch=p.etat().bBallStuck;
        p.pas(in);
        if(p.etat().Stage!=1)continue;
        const auto& g=p.stage().Gates[0];
        const double z=p.etat().Travel+1.;
        if(z<g.Z+10.)continue;
        assert(g.Id=="l01_g00"&&z<g.Z+g.Thickness);
        const auto h=Pack::EffectiveOpening(g.Holes[0],p.temps(),p.monde());
        const auto point=p.pointVoyageLoot();
        assert(point&&point->reprise.section==1);
        // Le trajet jusqu'au sas et l'horloge viennent du jeu. Seules la
        // position de capture dans l'ouverture et la retenue sont injectées.
        const auto m=p.monde();
        auto centre=viser(p,{h.X,h.Y});
        p.approcheRaquetteQA({h.X/(m.X-r),-h.Y/(m.Y-r)},{centre.PaddleX,centre.PaddleY},1.f,0.f);
        p.collerBilleQA();
        auto bord=viser(p,{h.X+h.Width*.5-10.,h.Y});
        bord.bBoost=true;
        const auto debut=p.etat();
        int tirs=0,k=0;
        bool ok=true;
        for(;k<260;){
            p.pas(bord);++k;
            const auto& e=p.etat();
            tirs+=renvois(p);
            for(const auto& evt:p.evenements())ok&=evt.Type!=ERicocheySimEvent::GatePass;
            ok&=e.bBallStuck&&e.Travel==debut.Travel&&e.Speed==0.&&e.Ball==debut.Ball&&
                e.Score==debut.Score&&e.Lives==debut.Lives&&point==p.pointVoyageLoot()&&!tirs;
            if(!ok)break;
        }
        const auto arrivee=position(p);
        if(ok){
            centre.bLaunch=true;
            p.pas(centre);
            ok=!p.etat().bBallStuck&&renvois(p)==1&&p.pointVoyageLoot()==point;
        }
        std::printf("Voyage depuis S1, tick=%lld z=%.4f ",static_cast<long long>(debut.Tick),z);
        resultat(p,"sas-depuis-S1",k,tirs,arrivee,ok);
        return;
    }
    assert(false&&"Premier sas du Voyage non atteint");
}
void priseAuBord(int w){
    auto p=secteur(w,2);
    auto s=p.stage();
    const auto& o=s.Obstacles[0];
    const double z=o.Z+o.Depth*.5;
    const auto m=p.monde();
    const FVector2D depart{-75.,0.};
    // Retour à bout portant déjà en recouvrement. Le décor est intact,
    // une capsule QA est ajoutée pour armer la capture par le moteur.
    FRicocheyPowerUpData glue;
    glue.Kind="glue";glue.Id="qa-colle";glue.Z=float(z-2.);glue.X=float(depart.X);
    s.PowerUps.Add(glue);
    p.poseQA(z-1.,24.f,1000,139.f);
    p.sectionCoqueQA(s);
    const auto in=viser(p,depart);
    p.approcheRaquetteQA({depart.X/(m.X-r),0.},{in.PaddleX,in.PaddleY},24.f,-1440.f);
    bool recu=false;
    for(int k=0;k<2;++k){
        p.pas(in);
        for(const auto& evt:p.evenements())recu|=evt.Type==ERicocheySimEvent::PowerUp&&
            evt.Aux==int(ERicocheyPowerUpKind::Glue);
    }
    assert(recu);
    if(!p.etat().bBallStuck){
        const bool ok=p.etat().GlueArmTime>0.f&&p.etat().BallDepthVelocity>0.&&
                      p.etat().Lives==8&&renvois(p)==1;
        resultat(p,"prise-sans-appui",2,renvois(p),position(p),ok);
        return;
    }
    auto tir=viser(p,{170.,0.});
    tir.bLaunch=true;
    p.pas(tir);
    bool ok=p.etat().bBallStuck&&!renvois(p)&&(position(p)-depart).Size()<.001;
    tir=viser(p,{-170.,0.});
    tir.bLaunch=true;
    p.pas(tir);
    ok&=!p.etat().bBallStuck&&renvois(p)==1&&p.etat().BallDepthVelocity>0.&&
        std::abs(position(p).X+170.)<.001&&p.etat().Travel==z-1.&&p.etat().Lives==8;
    resultat(p,"retrait-apres-prise",4,renvois(p),position(p),ok);
}
void priseReelle(int w){
    Partie p{ERicocheyBareme::Ferro};
    p.fenetre(w,w==440?680:690);
    assert(p.reprendreVoyageLoot({{1,0,1000,8,98061,false,2},0x5ba9df300001ULL}));
    auto s=p.stage();
    const auto m=p.monde();
    const auto& o=s.Obstacles[0];
    const double z=o.Z+o.Depth*.5;
    // Départ libre et capsule QA collectée en vol, dans le vrai décor.
    FRicocheyPowerUpData glue;
    glue.Kind="glue";glue.Id="qa-colle";glue.Z=float(z+196.);glue.X=105.f;
    s.PowerUps.Add(glue);
    p.poseQA(z-1.,10.f,1000,139.f);
    p.sectionCoqueQA(s);
    const auto i=viser(p,{167.5,0.});
    p.approcheRaquetteQA({150./(m.X-r),0.},{i.PaddleX,i.PaddleY},10.f,-1900.f);
    int bonus=0,chocs=0;
    for(int k=1;k<=57;++k){
        p.pas(k==1?i:viser(p,{125.,0.}));
        for(const auto& evt:p.evenements()){
            if(evt.Type==ERicocheySimEvent::PowerUp&&evt.Aux==int(ERicocheyPowerUpKind::Glue)){
                ++bonus;assert(k==15);
            }
            if(evt.Type==ERicocheySimEvent::ObstacleHit){++chocs;assert(k==29);}
        }
        if(k<57)assert(!p.etat().bBallStuck);
    }
    const auto prise=position(p);
    assert(bonus==1&&chocs==1&&p.etat().bBallStuck&&renvois(p)==1);
    bool ok=prise.X>=o.Width*.5+r&&prise.X<o.Width*.5+r+1.;
    auto tir=viser(p,{-170.,0.});tir.bLaunch=true;
    p.pas(tir);
    ok&=p.etat().bBallStuck&&!renvois(p)&&position(p)==prise;
    tir=viser(p,{170.,0.});tir.bLaunch=true;
    p.pas(tir);
    ok&=!p.etat().bBallStuck&&renvois(p)==1&&p.etat().BallDepthVelocity>0.&&
        std::abs(position(p).X-170.)<.001&&p.etat().Travel==z-1.&&p.etat().Lives==8;
    resultat(p,"capture-vol-V3",59,renvois(p),prise,ok);
}
void captureVoyage(int w){
    Partie p{ERicocheyBareme::Ferro};
    p.fenetre(w,w==440?680:690);
    assert(p.reprendreVoyageLoot({{101,0,1000,8,98061,false,2},0x5ba9df300001ULL}));
    // Seule la pose initiale est imposée. Capsule du Voyage, rebond au sas puis retour au bord de la caisse.
    const auto& s=p.stage();
    const auto& o=s.Obstacles[1];
    assert(o.Id=="l47_o06"&&s.PowerUps[3].Id=="l47_p03"&&s.PowerUps[3].Kind=="glue");
    const auto m=p.monde();
    const double bord=Pack::EffectiveObstacleCenter(o,p.temps(),m).X-o.Width*.5-r;
    p.poseQA(1720.,10.f,1000,139.f);
    const auto i=viser(p,{w==440?-51.5:-60.5,30.});
    p.approcheRaquetteQA({-23./(m.X-r),-30./(m.Y-r)},{i.PaddleX,i.PaddleY},10.f,-2950.f);
    FVector2D libre{};
    int bonus=0,chocs=0;
    for(int k=1;k<=60;++k){
        auto in=k==1?i:viser(p,{bord-15.,30.});
        in.bAdvance=in.bBoost=k>1;
        p.pas(in);
        for(const auto& evt:p.evenements()){
            if(evt.Type==ERicocheySimEvent::PowerUp&&evt.Aux==int(ERicocheyPowerUpKind::Glue)){
                ++bonus;assert(k==1);
            }
            if(evt.Type==ERicocheySimEvent::GateHit){++chocs;assert(k==36);}
        }
        if(k==59)libre=position(p);
        if(k<60)assert(!p.etat().bBallStuck&&position(p).X<bord);
    }
    const auto prise=position(p);
    const auto z=p.etat().Travel;
    assert(bonus==1&&chocs==1&&p.etat().bBallStuck&&renvois(p)==1&&z>o.Z&&z<o.Z+o.Depth);
    bool ok=prise.X<bord&&prise==libre;
    auto tir=viser(p,{bord+90.,30.});tir.bLaunch=true;
    p.pas(tir);
    ok&=p.etat().bBallStuck&&!renvois(p)&&position(p)==prise;
    tir=viser(p,{-20.,30.});tir.bLaunch=true;
    p.pas(tir);
    ok&=!p.etat().bBallStuck&&renvois(p)==1&&p.etat().BallDepthVelocity>0.&&
        std::abs(position(p).X+20.)<.001&&p.etat().Travel==z&&p.etat().Lives==8;
    resultat(p,"capture-Voyage-Colle",62,renvois(p),prise,ok);
}
void fixes(int w){
    const auto p=secteur(w,2);
    const auto& g=p.stage().Gates[0];
    const auto h=Pack::EffectiveOpening(g.Holes[0],p.temps(),p.monde());
    assert(g.Id=="l01_g00"&&h.Shape=="rect");
    const double z=g.Z+g.Thickness*.5;
    const FVector2D a{h.X,h.Y},b{h.X+h.Width*.5-10.,h.Y};
    assert(Pack::OpeningAdmits(h,b,0)&&!Pack::OpeningAdmits(h,b,r));
    essayer(p,"sas-tir",z,a,b,Action::relance);
    essayer(p,"sas-front",z,a,b,Action::front);
    essayer(p,"sas-maintien",z,a,b,Action::maintien);
    essayer(p,"sas-libre",z,a,{h.X+h.Width*.5-r-1,h.Y},Action::front,true);
    for(double face:{g.Z-2.,g.Z+g.Thickness+2.})
        essayer(p,"hors-dalle",face,a,b,Action::relance,true);
    const auto& o=p.stage().Obstacles[0];
    assert(o.Id=="l01_o00"&&o.Mode=="fixed");
    const double zo=o.Z+o.Depth*.5;
    essayer(p,"caisse-centre",zo,{-170.,0.},{170.,0.},Action::relance);
    essayer(p,"caisse-bord",zo,{-170.,0.},{-75.,0.},Action::front);
    essayer(p,"caisse-maintien",zo,{-170.,0.},{-75.,0.},Action::maintien);
    const auto& q=p.stage().Obstacles[1];
    assert(q.Id=="l01_o01"&&q.Mode=="fixed");
    const auto c=Pack::EffectiveObstacleCenter(q,p.temps(),p.monde());
    // Les extrémités sont libres, seule la périphérie de la bille
    // rencontre le dessus de la caisse pendant le saut de souris.
    for(double y:{95.,116.}){
        const bool libre=y>q.Height*.5+r;
        essayer(p,libre?"corde-libre":"corde-rasante",q.Z+q.Depth*.5,
            {c.X-185.,c.Y+y},{c.X+160.,c.Y+y},Action::relance,libre);
    }
}
void mobiles(int w){
    const auto p=secteur(w,38);
    const auto& o=p.stage().Obstacles[1];
    assert(o.Id=="l36_o01"&&o.Mode=="move_ab");
    const auto m=p.monde();
    const double angle=o.Angle*3.141592653589793/180.;
    const FVector2D axe{std::cos(angle),std::sin(angle)};
    const auto c=Pack::EffectiveObstacleCenter(o,p.temps(),m);
    const float t=float((p.etat().Tick+1)/120.);
    const auto d=Pack::EffectiveObstacleCenter(o,t,m);
    const auto a=c+axe*205.,b=d+axe*(o.Width*.5+15.);
    assert((c-d).Size()>.5&&!Pack::ObstacleContainsBall(o,b,t,m,0)&&Pack::ObstacleContainsBall(o,b,t,m,r));
    constexpr double z=2352.93048;
    essayer(p,"mobile-rotation",z,a,b,Action::relance);
    essayer(p,"mobile-boost",z,a,b,Action::front);
    essayer(p,"mobile-libre",z,a,d+axe*(o.Width*.5+r+5.),Action::relance,true);
    // La caisse vient vers la bille immobile. Ni traversée passive, ni
    // relance à la place du joueur. Conserver la liberté de la raquette.
    auto tenue=p;
    const auto ancre=c-axe*(o.Width*.5+r+.6);
    placer(tenue,z,ancre);
    const auto immobile=viser(tenue,ancre);
    bool sain=true;
    int tirs=0;
    for(int k=0;k<18;++k){
        tenue.pas(immobile);
        const auto& e=tenue.etat();
        const auto ecart=Pack::EffectiveObstacleCenter(o,tenue.temps(),m)-position(tenue);
        const double marge=ecart.X*axe.X+ecart.Y*axe.Y-o.Width*.5;
        tirs+=renvois(tenue);
        sain&=marge>=r-.001&&marge<r+1.&&e.bBallStuck&&e.Travel==z-1.&&
              e.Paddle.X==immobile.PaddleX&&e.Paddle.Y==immobile.PaddleY&&tirs==0&&e.Lives==8;
    }
    auto retour=tenue;
    bool allerRetour=sain;
    int pas=18;
    double mini=1.e6;
    for(;pas<260&&retour.etat().bBallStuck;){
        retour.pas(immobile);
        ++pas;
        const auto ecart=Pack::EffectiveObstacleCenter(o,retour.temps(),m)-position(retour);
        mini=std::min(mini,ecart.X*axe.X+ecart.Y*axe.Y-o.Width*.5);
        allerRetour&=retour.etat().Travel==z-1.&&retour.etat().Lives==8&&
                     renvois(retour)==int(!retour.etat().bBallStuck);
    }
    allerRetour&=mini>=r-.001&&pas>=240&&!retour.etat().bBallStuck&&retour.etat().BallDepthVelocity>0.&&
                 (position(retour)-ancre).Size()<.001;
    std::printf("Distance minimale a la face %.5f cm ",mini);
    resultat(retour,"mobile-aller-retour",pas,renvois(retour),position(retour),allerRetour);
    // Décaler le même essai vers le bout de la face oblique. En portrait
    // le repli rigide rencontrerait la paroi avant l'inversion du mobile.
    auto mur=p;
    const auto cote=ancre+FVector2D(-axe.Y,axe.X)*100.;
    placer(mur,z,cote);
    const auto bord=viser(mur,cote);
    int duree=0;
    bool protege=true,paroi=false;
    double distance=1.e6;
    for(;duree<260&&mur.etat().bBallStuck;){
        mur.pas(bord);++duree;
        const auto& e=mur.etat();
        const auto ecart=Pack::EffectiveObstacleCenter(o,mur.temps(),m)-position(mur);
        distance=std::min(distance,ecart.X*axe.X+ecart.Y*axe.Y-o.Width*.5);
        paroi|=std::abs(e.Ball.X)>.919;
        protege&=std::abs(e.Ball.X)<=.92&&std::abs(e.Ball.Y)<=.78&&e.Speed==0.&&
                 e.Travel==z-1.&&e.Lives==8&&renvois(mur)==int(!e.bBallStuck)&&
                 e.Paddle.X==bord.PaddleX&&e.Paddle.Y==bord.PaddleY;
    }
    protege&=distance>=r-.001&&paroi==(w==440)&&duree>=240&&!mur.etat().bBallStuck&&
             mur.etat().BallDepthVelocity>0.&&(position(mur)-cote).Size()<.001;
    std::printf("Distance minimale au pincement %.5f cm ",distance);
    resultat(mur,"mobile-paroi",duree,renvois(mur),position(mur),protege);
    const auto poussee=position(tenue);
    auto recul=viser(tenue,c-axe*220.);
    recul.bLaunch=true;
    tenue.pas(recul);
    sain&=!tenue.etat().bBallStuck&&renvois(tenue)==1&&tenue.etat().BallDepthVelocity>0.;
    resultat(tenue,"mobile-sans-commande",18,tirs,poussee,sain);
    const auto& fixe=p.stage().Obstacles[0];
    assert(fixe.Id=="l36_o00"&&fixe.RotationX&&fixe.RotationY);
    essayer(p,"inclinee",fixe.Z+fixe.Depth*.5,{-180.,0.},{-100.,0.},Action::front);
    const auto v=secteur(w,36);
    const auto& q=v.stage().Obstacles[3];
    assert(q.Id=="l34_o03"&&q.Mode=="move_ab"&&q.RotationX);
    const auto milieu=Pack::EffectiveObstacleCenter(q,v.temps(),v.monde());
    const double theta=q.Angle*3.141592653589793/180.;
    const FVector2D bas{std::sin(theta),-std::cos(theta)};
    essayer(v,"mobile-inclinee",q.Z+q.Depth*.5,milieu+bas*190.,milieu+bas*115.,Action::front);
}
}
int main(){
    for(int w:{440,1100}){fixes(w);mobiles(w);depuisLeDepart(w);priseAuBord(w);priseReelle(w);captureVoyage(w);}
    std::printf("ColleContours %d/%d conformes\n",total-echecs,total);
    return echecs!=0;
}
