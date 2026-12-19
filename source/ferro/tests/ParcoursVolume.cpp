#include "ParcoursVolumeQA.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <string_view>

namespace {
using namespace parcoursvolume;
using V=billemonde::V;
double norme(V p){return sasmobilemonde::norme(p);}
struct Passe {
    using Position=navetteascenseur::Position;
    // Un test de bord indépendant du rayon conservateur du pilote :
    // vrais triangles des portes et tube, vraie plaque et coque,
    // majorant du mouvement continu entre deux commandes.
    const Defi& d;
    std::vector<billemonde::Triangle> matiere;
    unsigned certificats=0;
    explicit Passe(const Defi& jeu):d(jeu){
        using namespace volumecouloir;
        const auto& p=d.piste();
        for(const auto& f:peau(p,414,260,coupesBanc()))billemonde::ajouter(matiere,f);
        for(unsigned j=0;j<std::size(portesBanc);++j)
            billemonde::ajouter(matiere,porte(p,414,260,epaisseurBanc,portesBanc[j],ouvertureBanc(j,414,260)));
        billemonde::ajouter(matiere,porte(p,414,260,epaisseurBanc,finBanc-epaisseurBanc,{}));
    }
    bool verifier(const challenger::Etat& a,const challenger::Etat& b){
        const auto k=d.piste().trajet.courbureMax();
        const auto decalage=std::max(std::abs(a.x),std::abs(b.x))+std::max(std::abs(a.y),std::abs(b.y));
        const auto vitesse=std::abs(a.arc-b.arc)*(1.+k*(decalage+214.))+
            std::hypot(a.x-b.x,a.y-b.y);
        auto verifier=[&](auto&& self,double lo,double hi,unsigned profondeur)->bool{
            const auto t=(lo+hi)*.5;
            const Position p{std::lerp(a.arc,b.arc,t),std::lerp(a.x,b.x,t),std::lerp(a.y,b.y,t)};
            const auto marge=navetteascenseur::marge(navetteascenseur::poser(d.piste(),p),matiere).marge;
            if(marge>vitesse*(hi-lo)*.5+.001){++certificats;return true;}
            if(profondeur>=16||marge<0.)return false;
            return self(self,lo,t,profondeur+1)&&self(self,t,hi,profondeur+1);
        };
        return verifier(verifier,0.,1.,0);
    }
};
struct Image {
    challenger::Etat e;
    std::vector<challenger::Contact> contacts;
};
void comparer(const Defi& d,const Image& ref){
    const auto a=d.etat(),b=ref.e;
    assert(a.arc==b.arc&&a.x==b.x&&a.y==b.y&&a.bille==b.bille&&a.vitesse==b.vitesse&&
           a.oeil.origine==b.oeil.origine&&a.raquette.origine==b.raquette.origine&&
           a.tick==b.tick&&a.tenue==b.tenue&&a.termine==b.termine);
    assert(d.contacts().size()==ref.contacts.size());
    for(unsigned i=0;i<ref.contacts.size();++i){
        const auto& u=d.contacts()[i];const auto& v=ref.contacts[i];
        assert(u.genre==v.genre&&u.t==v.t&&u.position==v.position&&u.normale==v.normale);
    }
}
}
int lireCommandes(const char* chemin){
    std::ifstream f(chemin);
    if(!f)return 2;
    Parcours p;
    unsigned ticks=0;
    for(;;){
        FRicocheyInputFrame in;
        int avance=0,service=0;
        if(!(f>>in.PaddleX)){if(f.eof())break;return 2;}
        if(!(f>>in.PaddleY>>avance>>service)||!std::isfinite(in.PaddleX)||!std::isfinite(in.PaddleY)||
           std::abs(in.PaddleX)>1.f||std::abs(in.PaddleY)>1.f||
           (avance!=0&&avance!=1)||(service!=0&&service!=1)||ticks>=2000||p.resultat()!=Issue::EnCours)return 2;
        in.bPaddleAbsolute=true;in.bAdvance=avance;in.bLaunch=service;
        p.pas(in);++ticks;
    }
    const auto& e=p.defi().etat();
    std::printf("Trace externe sans pilote : %u pas ; arc %.9f ; XYZ=(%.9f %.9f %.9f) ; issue %d.\n",
                  ticks,e.arc,e.bille.x,e.bille.y,e.bille.z,int(p.resultat()));
    return p.resultat()==Issue::Arrivee&&ticks==e.tick?0:3;
}
int main(int argc,char** argv){
    if(argc==3&&std::string_view(argv[1])=="--rejouer")return lireCommandes(argv[2]);
    if(argc!=1)return 2;

    Parcours p;
    const auto initial=p.defi().etat();
    assert(initial.tenue&&!p.reprendre());
    unsigned pertes=0;
    for(unsigned t=0;p.resultat()==Issue::EnCours&&t<700;++t){
        FRicocheyInputFrame in;
        in.bPaddleAbsolute=true;in.bLaunch=t==0;
        in.PaddleX=t==0?0.f:.75f;in.PaddleY=t==0?0.f:.85f;
        p.pas(in);
        for(const auto& evt:p.defi().contacts())pertes+=evt.genre==Event::Sortie;
    }
    assert(pertes==1&&p.resultat()==Issue::Rate&&p.defi().etat().tick==521);
    p.pas({});assert(p.defi().etat().tick==521); // pas de réapparition automatique
    assert(p.reprendre()&&p.reprises()==1);
    comparer(p.defi(),{initial,{}});
    assert(!p.reprendre()); // un seul nouveau départ demandé par le pilote
    std::printf("Vrai raté t521, un seul signal, et nouveau départ au point sûr d’origine sur demande.\n");

    Pilote pilote;
    Passe passe(p.defi());
    std::vector<FRicocheyInputFrame> ordres;
    std::vector<Image> preuve;
    std::ofstream fichier;
    if(const auto* chemin=std::getenv("RICOCHEY_QA_TRACE_PARCOURS_VOLUME")){
        fichier.open(chemin);assert(fichier);fichier<<std::setprecision(9);
    }
    unsigned prises=0,services=0,chocs=0,raccords=0,portes=0,pasLibres=0;
    for(unsigned t=0;p.resultat()==Issue::EnCours&&t<2000;++t){
        const auto avant=p.defi().etat();
        const auto in=pilote.lire(p.defi());
        assert(in.bPaddleAbsolute&&!in.bGodMode&&in.TravelLimit<0.);
        ordres.push_back(in);
        if(fichier)fichier<<in.PaddleX<<' '<<in.PaddleY<<' '<<in.bAdvance<<' '<<in.bLaunch<<'\n';
        p.pas(in);pilote.observer(p.defi());
        const auto& d=p.defi();
        const auto apres=d.etat();
        assert(apres.tick==t+1&&apres.arc>=avant.arc-1e-8&&apres.arc-avant.arc<=500.*challenger::dt+1e-8);
        const bool verifie=passe.verifier(avant,apres);
        if(!verifie)fprintf(stderr,"Pose non certifiée t%u : s %.6f→%.6f x/y %.3f/%.3f→%.3f/%.3f.\n",
                             t+1,avant.arc,apres.arc,avant.x,avant.y,apres.x,apres.y);
        assert(verifie);
        if(!avant.tenue&&!apres.tenue&&d.contacts().empty()){
            assert(apres.vitesse==avant.vitesse);
            assert(norme(apres.bille-(avant.bille+avant.vitesse*challenger::dt))<1e-8);++pasLibres;
        }
        for(const auto& e:d.contacts()){
            services+=e.genre==Event::Service;prises+=e.genre==Event::Prise;chocs+=e.genre==Event::MurOuSas;
            assert(e.genre!=Event::Budget&&e.genre!=Event::Sortie);
        }
        for(auto s:volumecouloir::raccordsBanc)if(avant.arc<s&&apres.arc>=s){
            ++raccords;
            std::printf("Raccord %.0f cm au pas %u ; bille mondiale (%.4f, %.4f, %.4f), tenue=%d.\n",
                        s,apres.tick,apres.bille.x,apres.bille.y,apres.bille.z,int(apres.tenue));
        }
        for(auto s:volumecouloir::portesBanc)if(avant.arc<s+volumecouloir::epaisseurBanc&&apres.arc>=s+volumecouloir::epaisseurBanc)
            ++portes;
        preuve.push_back({apres,d.contacts()});
    }
    assert(p.resultat()==Issue::Arrivee&&!p.reprendre()&&p.reprises()==1&&p.defi().etat().tick==1500);
    assert(services==3&&prises==3&&chocs==16&&raccords==4&&portes==5&&pasLibres>500);
    Parcours rejeu;
    for(unsigned i=0;i<ordres.size();++i){
        rejeu.pas(ordres[i]);comparer(rejeu.defi(),preuve[i]);
    }
    assert(rejeu.resultat()==Issue::Arrivee);
    std::printf("Arrivée : %.6f cm, %zu commandes, %u sas franchis, %u raccords, %u services, %u prises, %u chocs, %u pas libres, %u certificats. Rejeu sans pilote exact.\n",
                p.defi().etat().arc,ordres.size(),portes,raccords,services,prises,chocs,pasLibres,passe.certificats);
}
