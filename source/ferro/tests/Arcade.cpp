#include "Scene.hpp"
#include "ChampRaquetteAudit.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iomanip>

static FRicocheyInputFrame viser(const Partie& jeu,float dx,float dy) {
    const auto& e=jeu.etat();
    const auto d=jeu.monde();
    const auto p=jeu.demiRaquette();
    constexpr float dt=1.f/120.f;
    FRicocheyInputFrame in{};
    in.bAdvance=in.bPaddleAbsolute=true;
    const auto x=(e.Ball.X+e.BallVelocity.X*dt)*std::max(40.,d.X-40.);
    const auto y=(e.Ball.Y+e.BallVelocity.Y*dt)*std::max(40.,d.Y-40.);
    in.PaddleX=std::clamp(float((x-dx)/std::max(40.,d.X-p)),-1.f,1.f);
    in.PaddleY=std::clamp(float((y-dy)/std::max(40.,d.Y-p)),-1.f,1.f);
    return in;
}

static int touchesEssaim(const Partie& jeu){
    if(jeu.etat().Stage!=2)return 0;
    int compte=0;
    for(int i=0;i<jeu.stage().Obstacles.Num();++i)compte+=jeu.casse(i)?1:0;
    return compte;
}
static FRicocheyInputFrame jouer(const Partie& jeu,unsigned volley){
    const auto& e=jeu.etat();
    auto choix=viser(jeu,0,0);
    const bool perce=e.Stage==2&&e.PierceTime>0&&touchesEssaim(jeu)==0;
    if((jeu.sortieArcade()&&!perce)||e.BallDepthVelocity>=0||e.BallDepth>38)return choix;
    const int avant=perce?touchesEssaim(jeu):jeu.ciblesArcade(),vies=e.Lives;
    float optimum=-1e9;
    // Essaie de véritables coordonnées souris, jamais un téléport de bille.
    for(int i=0;i<37;++i)for(int j=0;j<9;++j){
        float dx=(i-18)*7.0f,dy=(j-4)*12.f;
        auto in=viser(jeu,dx,dy);
        if(perce)in.bAdvance=false;
        auto essai=jeu;
        float score=-10000;
        bool reparti=false;
        for(int k=0;k<230;++k){
            auto commande=k<6?in:viser(essai,0,0);
            if(perce)commande.bAdvance=false;
            essai.pas(commande);
            if(essai.etat().Lives<vies||essai.perdu())break;
            if((perce?touchesEssaim(essai):essai.ciblesArcade())>avant){score=1000.f-k;break;}
            if(essai.etat().BallDepthVelocity>0)reparti=true;
            if(reparti&&essai.etat().BallDepthVelocity<0){score=-80.f;break;}
            if(reparti)score=-88.f;
        }
        score-=.0002f*(std::abs(dy)+std::abs(dx));
        // Quand aucun des tirs directs ne marche, varier le rebond
        // suivant plutôt que boucler sur le même point de retour.
        if(score<0)score+=.009f*float((i*47+j*97+volley*11)%67);
        if(score>optimum){optimum=score;choix=in;}
    }
    return choix;
}

int main(int argc,char** argv){
    Partie jeu;
    assert(jeu.demarrerArcade());
    jeu.fenetre(1100,690);
    assert(jeu.arcade()&&jeu.suivant()&&jeu.nbStages()==7);
    assert(jeu.ciblesArcade()==0&&!jeu.sortieArcade()&&jeu.stage().Gates[0].Holes.Num()==0);
    std::ofstream trace;
    if(argc>=2)trace.open(argv[1],std::ios::trunc);
    unsigned entrees=0;int precedent=0;bool tenu=false,animation=false;int raccords=0;
    int dronesBrises=0;
    bool contourner=argc>=3&&std::string(argv[2])=="sans-charge";
    int attenteVortex=contourner?0:100;
    champraquette::Resultat audit;
    for(;entrees<13000&&!jeu.victoire()&&!jeu.perdu();++entrees){
        auto in=jouer(jeu,jeu.etat().Volleys);
        if(jeu.etat().Stage==2&&jeu.etat().Travel>=605.f&&jeu.etat().Travel<(contourner?843.f:674.f)){
            in.PaddleX=contourner?.78f:0.f;in.PaddleY=0.f;
        }
        if(jeu.etat().Stage==3&&jeu.etat().Travel>=835.f&&jeu.etat().Travel<1080.f){
            in.PaddleX=contourner?.80f:-.80f;in.PaddleY=0.f;
        }
        if(!contourner&&jeu.etat().Stage==2&&jeu.chargePrise()&&jeu.etat().PierceTime>0.0f&&touchesEssaim(jeu)==0&&jeu.etat().Travel<900.f)
            in.bAdvance=false;
        // L'entrée QA avec capsule ne force pas un renvoi dans le sas
        // mobile de Vortex. Le joueur peut tout autant relâcher Avancer.
        if(attenteVortex&&jeu.etat().Stage==5&&jeu.etat().Travel>=2440.f){
            --attenteVortex;in.bAdvance=false;
        }
        assert(!in.bGodMode);
        if(trace)trace<<std::setprecision(9)<<in.PaddleX<<' '<<in.PaddleY<<' '<<in.bAdvance<<'\n';
        const auto avant=jeu.etat();
        const auto section=jeu.stage();
        jeu.pas(in);
        champraquette::lire(audit,jeu,avant,section,"Arcade réel");
        if(jeu.etat().Stage==2)dronesBrises=std::max(dronesBrises,touchesEssaim(jeu));
        if(jeu.etat().Stage!=avant.Stage){
            assert(jeu.etat().Stage==avant.Stage+1&&jeu.etat().Tick==avant.Tick+1);
            assert(jeu.etat().Lives==avant.Lives&&std::abs(jeu.etat().BallDepth-avant.BallDepth)<250);
            assert(jeu.etat().Travel>=0&&jeu.etat().Travel<18);
            ++raccords;
        }
        if(!jeu.sortieArcade()&&jeu.etat().Travel>1570&&jeu.etat().Speed<.1)tenu=true;
        if(jeu.ciblesArcade()!=precedent){
            precedent=jeu.ciblesArcade();
            printf("Cibles %d/6, pas %u, à %.2f, vies %d.\n",precedent,entrees+1,jeu.etat().Travel,jeu.etat().Lives);
        }
        if(jeu.sortieArcade())assert(jeu.ciblesArcade()==6);
        if(jeu.ciblesArcade()<6)assert(!jeu.sortieArcade()&&jeu.stage().Gates[0].Holes.Num()==0);
        if(jeu.ciblesArcade()==6&&!jeu.sortieArcade()&&jeu.stage().Gates[0].Holes.Num()){
            const auto& p=jeu.stage().Gates[0].Holes[0];
            assert(p.Width>0&&p.Width<jeu.monde().X*2+4);
            animation=true;
        }
        if(!jeu.sortieArcade())assert(jeu.etat().Travel<2100);
    }
    printf("Arcade : %u entrées normales, victoire %d, vies %d, retenue du plateau %d.\n",
        entrees,int(jeu.victoire()),jeu.etat().Lives,int(tenu));
    champraquette::resume(audit,"Arcade réel");
    assert(!audit.opaque&&!audit.ligneOpaque);
    assert(tenu&&animation&&raccords==6&&jeu.polariteVoyage()==(contourner?1:-1)&&jeu.victoire()&&jeu.sortieArcade());
    assert(contourner?jeu.chargeExpiree()&&!jeu.chargePrise():jeu.chargePrise()&&!jeu.chargeExpiree()&&dronesBrises>0);
    printf("Voyage : %s, %d drone(s) brisé(s), %d raccords sans remise à zéro ; polarité %d.\n",
        contourner?"voie sans capsule validée":"capsule prise naturellement",dronesBrises,raccords,jeu.polariteVoyage());
    jeu.rejouer();
    assert(jeu.arcade()&&jeu.ciblesArcade()==0&&!jeu.sortieArcade()&&!jeu.perdu());
    assert(jeu.demarrer(ERicocheyRunMode::Episode1)&&!jeu.arcade()&&jeu.nbStages()==50);
}
