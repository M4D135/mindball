#include "RamureSas.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using B=ERicocheyPowerUpKind;
    using E=ERicocheySimEvent;
    for(const bool compact:{false,true})for(const int choix:{-1,1}){
        Partie p;
        assert(p.reprendreVoyage({.section=74,.vies=5,.bareme=2}));
        const int w=compact?440:1100,h=690;
        p.fenetre(w,h);
        const auto z=p.stage().PowerUps[3].Z;
        const auto portePassee=p.stage().Gates[1].Z+p.stage().Gates[1].Thickness;
        const auto demi=p.monde();
        p.poseQA(z+1,60,1000,25);
        fx::Effets effet;
        unsigned prises=0,vues=0,billeSas=0;
        for(int i=0;i<2400&&p.etat().Travel<portePassee+140.f&&!p.perdu();++i){
            auto cmd=FRicocheyInputFrame{};
            if(i<60){
                cmd.bPaddleAbsolute=true;
                cmd.PaddleX=choix*208.f/demi.X;
                cmd.PaddleY=34.f/demi.Y;
            }else{
                cmd=p.pilote();cmd.bBoost=false;
                if(p.etat().bBallStuck){cmd.bAdvance=false;cmd.bLaunch=true;}
            }
            p.pas(cmd);
            for(const auto& evt:p.evenements()){
                if(evt.Type==E::PowerUp&&(evt.Aux==int(B::RealiteBleue)||evt.Aux==int(B::RealiteRouge)))++prises;
                billeSas+=(evt.Type==E::GatePass);
            }
            effet.pas(p,{.4f,.8f,1,1},false);
            if(i%4)continue;
            scene::Scene s;
            s.construire(p,w,h,false,false);
            const auto m=ramuresas::construire(s,effet,false);
            assert(ramuresas::construire(s,effet,true).nombre==0);
            if(choix==1||effet.capsuleSon!=B::RealiteRouge)assert(m.nombre==0);
            if(!m.nombre)continue;
            assert(m.nombre==15);
            ++vues;
            for(size_t j=0;j<m.nombre;++j){
                const auto& t=m.poses[j];
                assert(t.teinte.w>.001f&&t.teinte.w<=.235f&&t.centre.w==float(scene::Ligne));
                bool entre=false;
                for(const auto& o:s.objets)
                    if(o.porte>=0&&t.centre.z>o.pose.centre.z&&
                        t.centre.z<o.pose.centre.z+s.portes[o.porte].epaisseur){
                        const auto& gate=s.portes[o.porte];
                        if(gate.trous.Num()!=1||gate.cle%1000!=1)continue;
                        entre|=FRicocheyLevelPack::OpeningAdmits(gate.trous[0],{t.centre.x,-t.centre.y},6.f);
                    }
                assert(entre);
            }
        }
        printf("Ramure du deuxième sas: choix %+d format %dx%d prises=%u images-signe=%u passages-bille=%u z=%.2f limite=%.2f\n",
               choix,w,h,prises,vues,billeSas,p.etat().Travel,portePassee);
        assert(!p.perdu()&&p.etat().Travel>=portePassee+140.f&&billeSas>0);
        if(choix==-1)assert(prises==1&&vues>0);
        if(choix==1)assert(prises==1&&vues==0);
    }
}
