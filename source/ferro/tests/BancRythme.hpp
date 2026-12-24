#pragma once
#include "RouteRythme.hpp"
#include "Pulsation.hpp"
#include <chrono>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace rythmeqa {
struct Pose {
    std::string nom;
    Partie jeu;
    fx::Effets effets;
    bool confort;
    scene::V rythme,pulsation;
};
struct Pas {
    uint64 trace,marqueur;
    scene::V rythme,pulsation;
};
struct Piste {
    std::vector<float> pcm;
    std::vector<Pas> pas;
    std::vector<son::detail::TransitionVoyage> ponts;
};
inline void verifier(bool oui,const char* motif){
    if(!oui)throw std::runtime_error(motif);
}
constexpr int trames=son::detail::frequence/120;
constexpr float dt=1.f/120;
// Fenêtres relatives au départ de la recette, jamais utilisées par le pilote.
// Retenir la crête de basse dans chacune. Sur le verrou fermé, prendre aussi
// le creux pour comparer deux moments à la même distance du sas.
struct Fenetre {int debut,fin;bool creux=false;};
inline constexpr Fenetre prises[]={{145,396},{546,665},{750,927},{1200,1460},
    {2223,2224},{2295,2430},{2780,2940},{3210,3295},{3490,3650,true},
    {3690,3866},{4010,4081},{4140,4300},{4820,5000}};

inline Piste jouer(bool active,std::vector<Pose>* images=nullptr,const Piste* avant=nullptr){
    using namespace std::chrono_literals;
    Piste r;
    son::volumes(0.f,1.f);
    son::detail::demarrer();
    struct Fin { ~Fin(){son::detail::arreter();} } fin;
    son::detail::couchesVoyageQA(active);
    musique::Pulsation lumiere,temoinConfort;
    float tempo=0,grave=0;
    std::size_t numero=0;
    rythmeroute::jouer([&](int k,const Partie& jeu,const FRicocheyInputFrame& in,const fx::Effets& fx){
        const auto& e=jeu.etat();
        const bool turbo=in.bBoost&&jeu.boost()>.02f&&jeu.chocCoque()<=.08f&&!e.bBallStuck;
        const auto trace=jeu.trajectoireQA();
        son::pas(jeu,turbo);
        son::filtreBonus(fx.deformationSon(false),fx.capsuleSon);
        son::voyage(jeu.arcade(),jeu.ciblesArcade(),jeu.chapitreVoyage(e.Stage),jeu.victoire(),
                    jeu.boost()>.38f,e.PierceTime>0,jeu.polariteVoyage());
        const auto limite=std::chrono::steady_clock::now()+10s;
        while(!son::detail::musiquePreteQA(trames)){
            verifier(std::chrono::steady_clock::now()<limite,"Synthese interrompue");
            std::this_thread::sleep_for(1ms);
        }
        r.pcm.resize((k+1)*2*trames);
        const auto q=son::detail::melanger(r.pcm.data()+k*2*trames,trames);
        son::detail::TransitionVoyage t{};
        while(son::detail::lireTransitionVoyageQA(t))r.ponts.push_back(t);
        // Lecture du bloc calculé sans le publier comme du son joué.
        const son::PhaseMusicale phase{float(q&65535u)/65536.f,float((q>>16)&65535u)/65536.f,
            float((q>>40)&255u)/255.f,bool(q&(uint64(1)<<32)),unsigned((q>>33)&15u)};
        verifier(phase.audible&&!son::phaseMusicale().audible,"Bloc musical absent ou publie");
        tempo=std::lerp(tempo,1.f,dt*8.f);
        grave=std::lerp(grave,phase.basses,dt*22.f);
        const auto signe=lumiere.suivre(phase,dt,jeu.voyageLong());
        const auto calme=temoinConfort.suivre(phase,dt,false);
        verifier(!calme.x&&!calme.y&&!calme.z&&!calme.w,"Relief en Confort");
        const scene::V rythme{phase.phaseTemps,phase.phaseMesure,tempo,grave};
        r.pas.push_back({trace,q,rythme,signe});
        if(avant){
            const auto& ref=avant->pas.at(k);
            verifier(ref.trace==trace&&((ref.marqueur^q)&0x1ffffffffULL)==0,"Pas ou phase musicale divergent");
        }
        if(images&&numero<std::size(prises)){
            const auto& f=prises[numero];
            if(k>=f.debut){
                auto& v=*images;
                const bool premiere=k==f.debut;
                if(premiere||((signe.x>v.at(4*numero+1).pulsation.x)!=f.creux)){
                    if(!premiere)v.resize(4*numero);
                    const auto nom=std::string("Rythme-")+(numero<10?"0":"")+std::to_string(numero)+"-";
                    auto ancien=avant->pas.at(k).rythme;
#ifdef _WIN32
                    ancien.w=0; // La version Windows Visions n'envoyait pas les basses.
#endif
                    v.push_back({nom+"avant",jeu,fx,false,ancien,{}});
                    v.push_back({nom+"apres",jeu,fx,false,rythme,signe});
                    v.push_back({nom+"confort",jeu,fx,true,{},calme});
                    v.push_back({nom+"neutre",jeu,fx,true,{},{}});
                }
                if(k+1==f.fin)++numero;
            }
        }
        verifier(trace==jeu.trajectoireQA(),"Le son a modifie la trajectoire");
    });
    verifier(!images||numero==std::size(prises),"Chronologie incomplete");
    verifier(!son::detail::pertesTransitionsVoyageQA(),"Journal de transitions incomplet");
    return r;
}
inline std::vector<Pose> serie(){
    std::vector<Pose> images;
    images.reserve(4*std::size(prises));
    const auto avant=jouer(false);
    jouer(true,&images,&avant);
    return images;
}
}
