// . source/ferro/essai/trip/outils/env.sh && banc banc-rallyes
// Le même pilote que la démonstration. Pas de pose ni de renvoi injecté.
#include "Partie.hpp"
#include "Effets.hpp"
#include "OptiqueVirage.hpp"
#include <cstdio>
#include <set>
int main(){
    using namespace jeutrip;
    using R=rencontre::Rencontre;
    using D=rencontre::Dit;
    int murs=0,rebonds=0,prises=0,parades=0,touches=0,demis=0,petites=0,fois=0;
    int gagne=0,perd=0,decors=0,renvois=0,poses=0;
    std::set<int> axes,adversaires;
    for(int pilote:{RobotPrisme,RobotDub,RobotEnfer}){
        Partie jeu{ERicocheyBareme::Ferro};
        presenter(true);
        if(!jeu.demarrerTrip())return 2;
        jeu.fenetre(1440,900);
        jeu.passerSortieTrip();
        if(pilote!=RobotEnfer)jeu.appelerObjetTrip(pilote==RobotDub?trip::Genre::Dub:trip::Genre::Prisme);
        fx::Effets fx;
        scene::Scene rendu;
        for(int i=0;i<120*850&&!jeu.perdu();++i){
            const auto& t=jeu.jeuTrip();
            const auto& r=t.aventure.boss;
            const auto& e=jeu.etat();
            auto in=jeu.piloteTrip(pilote);
            secouer(in,jeu.temps());jeu.pas(in);
            fx.pas(jeu,{.27f,.85f,1,1},false);
            if(fx.vagueVitre.age==0.f)++prises;
            if(fx.fronts[0].age==0.f||fx.fronts[1].age==0.f)++rebonds;
            if(!(i%90)){
                rendu.construire(jeu,1440,900,false,false,&fx,true,true,true,true,true,false);
                const auto& c=rendu.vue;
                if(c.oeil.w>0.f&&c.monde.w>=10.f){
                    const auto projection=optiquevirage::relatif(c,0,0,c.oeil.w+1500.f);
                    if(!std::isfinite(projection.z+projection.x+projection.y))return 3;
                    ++poses;axes.insert(int(c.monde.w*.1f));
                }
            }
            if(!t.ouvrir&&!r.active()){
                for(auto cle:t.heurtes){
                    const auto ouvre=std::find_if(t.murs.begin(),t.murs.end(),[&](const auto& m){return m.cle==cle;});
                    if(ouvre==t.murs.end()){++murs;break;}
                }
            }
            if(!r.active())continue;
            if(r.quoi==10&&r.phase==R::Joue){
                ++petites;
                if(!e.bBallStuck&&!e.bServiceDiffere&&e.BallDepth>941.f)return 4;
            }
            if(!r.duel&&r.quoi!=10)continue;
            if(r.duel){
                adversaires.insert(r.quoi);
                for(const auto& c:r.cibles)if(c.danger||c.renvoyee)return 5;
                if(r.phase==R::Joue&&!e.bBallStuck&&!e.bServiceDiffere&&e.BallDepth>941.f)return 6;
            }
            for(const auto& d:r.dits){
                if(!r.duel){if(d.sorte==D::Touche||d.sorte==D::Casse)++decors;continue;}
                if(d.sorte==D::Lance)return 7;
                if(d.sorte==D::Dur){++parades;++demis;}
                if(d.sorte==D::Touche||d.sorte==D::Casse){++touches;++demis;}
                if(d.sorte==D::Gagne)++gagne;
                if(d.sorte==D::Perdu)++perd;
            }
            if(r.duel&&r.phase==R::Joue){
                ++fois;
                if(e.BallDepthVelocity<0&&!e.bBallStuck)++renvois;
            }
        }
        presenter(false);
    }
    std::printf("Duel, %zu profils rencontrés, %d pas actifs, %d pas de retour, %d renvois dont %d parades et %d touches, %d gagnés, %d perdus. Aucun tir adverse.\n",
        adversaires.size(),fois,renvois,demis,parades,touches,gagne,perd);
    std::printf("Casse-briques, %d pas, %d impacts. Virages, %zu axes, %d vues. Murs heurtés encore fermés pendant %d pas. Ondes, %d au décor, %d à la vitre.\n",
        petites,decors,axes.size(),poses,murs,rebonds,prises);
    return !(gagne&&parades&&touches&&decors&&axes.size()==4&&murs&&rebonds&&prises);
}
