// Recette du Voyage hors sortie. La capture est facultative et ne contient
// que la synthèse originale du jeu (aucune donnée d'un périphérique).
#include "BancRythme.hpp"
#include <fstream>
#include <cstring>

namespace {
using namespace rythmeqa;
void validerVue(){
    double decalage=0,dernier=0,variation=0;
    float longueur=0,focale=0;
    int section=104,prises=0,portes=0,pas=0;
    scene::Scene s;
    Partie::VueSasMobile memo;
    uint64 trace=0;
    rythmeroute::jouer([&](int k,const Partie& jeu,const FRicocheyInputFrame& in,const fx::Effets& effets){
        verifier(!in.bGodMode&&in.bPaddleAbsolute,"Commande speciale interdite");
        const auto& e=jeu.etat();
        if(section!=e.Stage){verifier(e.Stage==section+1,"Section sautee");decalage+=longueur;section=e.Stage;}
        longueur=jeu.stage().Span;
        const auto cle=jeu.trajectoireQA();
        s.construire(jeu,1100,690,false,false,&effets,true,true,true,true,true,false,true,&memo,true);
        const auto& v=s.vue.oeil;
        if(!k)focale=s.vue.projection.z;
        verifier(v.x==0&&v.y==0&&std::abs(s.vue.projection.z-focale)<.001f,"Deviation ou zoom");
        verifier(std::abs(v.z-(e.Travel-jeu.focale(true)))<.003,"Vue decollee de la raquette");
        const double z=decalage+v.z;
        if(k){
            verifier(z>=dernier-.003&&z<=dernier+1400./120.+.003,"Saut de vue");
            variation=std::max(variation,z-dernier);
        }
        dernier=z;
        for(const auto& evt:jeu.evenements()){
            portes+=evt.Type==ERicocheySimEvent::GatePass;
            if(evt.Type==ERicocheySimEvent::PowerUp)++prises;
        }
        verifier(cle==jeu.trajectoireQA(),"Simulation modifiee");
        trace=trace*1099511628211ULL+cle;
        ++pas;
    });
    verifier(section==106&&prises==1&&portes==12&&pas==5014,"Parcours incomplet");
    std::printf("PARCOURS S105-S107 pas=%d portes=%d prises=%d XY=0 avanceMax=%.6f trace=%016llx\n",pas,portes,prises,variation,(unsigned long long)trace);
}
void sauver(const std::string& nom,const Piste& p){
    std::ofstream f(nom,std::ios::binary);
    f.write(reinterpret_cast<const char*>(p.pcm.data()),p.pcm.size()*sizeof(float));
    f.close();
    verifier(bool(f),"Ecriture de la capture PCM");
}
}
int main(int argc,char** argv){
    validerVue();
    const auto avant=jouer(false);
    std::vector<Pose> images;
    const auto apres=jouer(true,&images,&avant);
    verifier(avant.ponts.empty()&&avant.pcm.size()==apres.pcm.size(),"Montage temoin");
    const auto& t=apres.ponts;
    verifier(t.size()>=7&&t[0].echantillon==0,"Trop peu de transitions");
    unsigned ancien=0,unionVoix=0;
    int basses=0;
    float pic=0,saut=0;
    for(size_t i=0;i<t.size();++i){
        const auto& d=t[i];
        verifier(d.depart==ancien&&d.arrivee&&d.longueur>0,"Ordre des transitions");
        ancien=d.arrivee;unionVoix|=ancien;
        const auto local=d.echantillon-uint64(d.mesure)*d.longueur;
        verifier(local==uint64(d.index)&&d.echantillon>=d.demande&&
            d.echantillon-d.demande<uint64((d.longueur+7)/8),"Attente musicale trop longue");
        int croche=0;
        while(croche<8&&uint64((croche*d.longueur+7)/8)!=local)++croche;
        verifier(croche<8,"Transition hors croche");
        const size_t fin=i+1<t.size()?t[i+1].echantillon:apres.pcm.size()/2;
        double delta=0;
        for(size_t j=2*d.echantillon;j<2*fin;++j){
            const double a=apres.pcm[j]-avant.pcm[j];delta+=a*a;
            pic=std::max(pic,std::abs(apres.pcm[j]));
        }
        const double rms=std::sqrt(delta/(2*(fin-d.echantillon)));
        verifier(rms>.00001,"Aucune modification du signal");
        std::printf("ACCORD %u>%u demande=%llu entree=%llu mesure=%d croche=%d attente_ms=%.3f rms=%.7f\n",
            d.depart,d.arrivee,(unsigned long long)d.demande,(unsigned long long)d.echantillon,d.mesure,croche,double(d.echantillon-d.demande)/48.,rms);
    }
    for(size_t i=1;i<apres.pas.size();++i){
        const auto& a=apres.pas[i];
        basses+=(a.marqueur>>40)!=(avant.pas[i].marqueur>>40);
        saut=std::max(saut,std::abs(a.pulsation.x-apres.pas[i-1].pulsation.x));
    }
    verifier(unionVoix==15&&basses>0&&saut<.11f&&pic<1.f,"Couches ou dynamique");
    for(size_t i=1;i<images.size();i+=4){
        auto& p=images[i];
        std::printf("VUE %s k=%d section=%d vitesse=%.2f noyaux=%d vies=%d dose=%.5f grave=%.6f\n",
            p.nom.c_str(),int(p.jeu.etat().Tick-98129),p.jeu.etat().Stage+1,p.jeu.etat().Speed,p.jeu.noyauxDetruits(),p.jeu.etat().Lives,p.effets.doseCapsule(false),p.pulsation.x);
    }
    std::printf("MIXAGE trames=%zu bassesDistinctes=%d variationMax=%.6f pic=%.6f sans sortie\n",apres.pcm.size()/2,basses,saut,pic);
    if(argc==2&&std::strcmp(argv[1],"--pcm")==0){sauver("avant.f32",avant);sauver("apres.f32",apres);}
}
