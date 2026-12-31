// Ce que l'essai « Trip » ajoute à la scène du jeu, avec les formes et
// les matières existantes : les deux objets qui viennent à la vitre, et les
// vitres jumelles de Prisme. Appelé après scene::Scene::construire.
#pragma once
#include "Scene.hpp"
#include "Son.hpp"
#include "OptiqueVirage.hpp"
#include "ImageTrip.hpp"
#include "Objets.hpp"
#include <array>

namespace jeutrip {
// Les hôtes fournissent leurs données de partie. Ferro compose la même
// suite de dessins pour les deux cartes, sans conserver de pointeur.
struct VueAnneaux {
    float temps,basse,oeil,trajet,span;
    int genre; bool confort,suivant;
};
struct ParametresDecor {
    double trajet;
    VueAnneaux vue;
    float largeur,hauteur,demi,allure,nuit,vive,reste,boule;
    float lumiere[4],motif[4];
    std::array<float,16> forces;
    float force,diametre;
    unsigned malus;
    bool abri;
    float jumelles[3][3]{};
};
static_assert(sizeof(ParametresDecor)==216 && sizeof(VueAnneaux)==28);
static_assert(sizeof(scene::Dessin)==160 && alignof(scene::Dessin)==16 && offsetof(scene::Dessin,forme)==144);
static_assert(sizeof(Etat::Eclat)==40 && sizeof(Etat::Fantome)==28 && sizeof(Anneau)==24);
static_assert(scene::Bille==0 && scene::Bloc==1 && scene::Pyramide==4 && scene::Brique==5);
static_assert(scene::Obstacle==3 && scene::Chrome==4 && scene::Cadre==5 && scene::Verre==6 && scene::CouronneTrip==26);
extern "C" {
    size_t ferro_decor_capacite(size_t);
    size_t ferro_decor_trip(scene::Dessin*,size_t,const ParametresDecor&,const Etat::Eclat*,const Etat::Fantome&,const Anneau*);
    void ferro_accorder_cadre(scene::Dessin*,size_t,float,float,float,float);
}
inline void accorderCadre(scene::Scene& sc,float basses,float phase,bool actif){
    const auto& v=sc.reflet.raquette;
    if(actif)ferro_accorder_cadre(sc.objets.data(),sc.objets.size(),v.x,v.y,basses,phase);
}
inline void dessiner(scene::Scene& sc,const Partie& jeu){
    if(!jeu.enTrip())return;
    ob_poserTous(sc,jeu);
    const auto& t=jeu.jeuTrip();
    const auto& e=jeu.etat();
    const auto& tr=trip::courant();
    const auto& a=t.aventure;
    const auto& c=sc.reflet.glow;
    const bool confort=enConfort();
    const auto sonAnneau=tr.genre==trip::Genre::Dub&&!confort?son::phaseMusicale():son::PhaseMusicale{};
    const float basse=sonAnneau.audible?std::clamp(sonAnneau.basses,0.f,1.f):0.f;
    const bool pluie=a.message.sorte==Aventure::Trouve&&a.message.quoi==bonus::Pluie;
    const auto parure=bonus::trip_parure_decor(a.bonus,!e.ExtraBalls.IsEmpty(),a.reglages.feu,pluie,a.message.age,int(tr.genre));
    const float intensite=a.alliage.intensite(a.bonus);
    static constexpr unsigned malus=[]{
        unsigned masque=0;
        for(int i=0;i<bonus::kLoots;++i)if(bonus::kFichesLoots[i].malus)masque|=1u<<i;
        return masque;
    }();
    ParametresDecor p{e.Travel,
        {jeu.temps(),basse,sc.vue.oeil.z,float(e.Travel),float(jeu.stage().Span),int(tr.genre),confort,jeu.suivant()!=nullptr},
        sc.vue.monde.x,sc.vue.monde.y,jeu.demiRaquette(),t.allure,tr.nuit,t.vive,imagetrip::resteVitre(tr),a.reglages.boule,
        {c.x,c.y,c.z,c.w},{float(a.alliage.objet),float(a.alliage.indice),intensite<0.f?-1.f:1.f,std::abs(intensite)},
        parure.forces,parure.maximum,parure.diametre,malus,t.abri};
    for(int i=0;i<3;++i)if(t.jumelles[i]>.02f){
        const auto q=jeu.vitreJumelleTrip(i+1);
        p.jumelles[i][0]=float(q.X);p.jumelles[i][1]=float(q.Y);p.jumelles[i][2]=t.jumelles[i];
    }
    const auto n=sc.objets.size();
    sc.objets.resize(ferro_decor_capacite(n));
    sc.objets.resize(ferro_decor_trip(sc.objets.data(),n,p,t.eclats.data(),t.fantome,t.anneaux.data()));
}
}


namespace imagetrip {
struct LimitesChose { float avant,arriere,visible; };
struct PorteDecor {
    float largeur,hauteur,epaisseur;
    bool ouverte;
    float x=0,y=0,w=0,h=0;
    int forme=-1;
};
struct PassageDecor { float allure,verrouZ,appelZ,age;bool verrou; };
struct SceneDecor { const scene::Dessin* objets; size_t n; const PorteDecor* portes; size_t m; };
static_assert(sizeof(PorteDecor)==36 && sizeof(PassageDecor)==20 && sizeof(ResultatLoge)==20);
extern "C" ResultatLoge ferro_loge_scene(const SceneDecor&,float,float);
extern "C" void ferro_cloisons(const SceneDecor&,const optiquevirage::Vue&,Tampon&,const PassageDecor*);

// Les vecteurs restent valides jusqu'à l'appel suivant sur ce fil.
inline SceneDecor decor(const scene::Scene& sc){
    thread_local std::vector<PorteDecor> portes;
    portes.clear();
    for(const auto& g:sc.portes){
        PorteDecor p{g.largeur,g.hauteur,g.epaisseur,false};
        for(const auto& h:g.trous)p.ouverte|=h.Width>3.f*sc.vue.monde.x&&h.Height>3.f*sc.vue.monde.y;
        if(g.trous.Num()){
            const auto& h=g.trous[0];
            p.x=h.X;p.y=h.Y;p.w=h.Width;p.h=h.Height;
            p.forme=h.Shape=="round"?1:(h.Shape=="losange"||h.Shape=="diamond"?2:0);
        }
        portes.push_back(p);
    }
    return {sc.objets.data(),sc.objets.size(),portes.data(),portes.size()};
}
inline ResultatLoge calculerLoge(const scene::Scene& sc,float vitre,float envie){
    return ferro_loge_scene(decor(sc),vitre,envie);
}
inline LimitesChose placeChose(const scene::Scene& sc,float vitre,float envie){
    const auto l=calculerLoge(sc,vitre,envie);
    return {l.avant,l.arriere,l.visible};
}
inline void placerChose(Tampon& t,const scene::Scene& sc){
    ferro_cloisons(decor(sc),optiquevirage::vue(sc.vue),t,nullptr);
}
inline void cloisons(Tampon& t,const scene::Scene& sc,const jeutrip::Etat& jeu){
    const PassageDecor p{jeu.allure,jeu.verrouZ,jeu.appelZ,jeu.passage,jeu.verrou};
    ferro_cloisons(decor(sc),optiquevirage::vue(sc.vue),t,&p);
}
}
