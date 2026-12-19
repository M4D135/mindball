#pragma once
#include "Partie.hpp"
#include "RicocheyOriginalArtSpec.h"
#include <array>

namespace fx {
struct alignas(16) V {
    float x=0,y=0,z=0,w=0;
    V operator+(V b)const{return {x+b.x,y+b.y,z+b.z,w+b.w};}
    V operator*(float a)const{return {x*a,y*a,z*a,w*a};}
};
struct Lumiere { V position,teinte; };
struct Fente { FVector2D a,b;float largeur=0,relief=0; };
struct Fissure { FVector2D bille;uint32 graine;float flash=1; };
struct Etincelle {V p,v,c;float reste=0,duree=1,taille=0;};
struct Effets {
    static constexpr unsigned Max=96;
    std::array<Etincelle,Max> elements{};
    Lumiere impact{};
    struct Front {V origine{};float age=1.f;};
    std::array<Front,2> fronts{};
    std::vector<Fissure> fissures;
    FVector2D dernierePerte{};
    int vies=-1;
    // La lumière locale a un fondu et un intervalle entre deux départs.
    static constexpr float dureeImpact=.42f, attenteImpact=.56f, monteeImpact=.075f;
    float ageImpact=attenteImpact,danger=0,passage=0,victoire=0,prise=0,force=0;
    int qualite=0,ancien=-1;
    float spanAncien=0;
    unsigned curseur=0;
    unsigned generation=0;
    enum Motif { Prisme=0, Rangee=1, Orbites=2, Courant=3 };
    struct Capsule {V couleur,vision;float radio;int motif;bool capsule;};
    static ERicocheyPowerUpKind typeCapsule(const FString& k){
        using B=ERicocheyPowerUpKind;
        if(k.Equals("life",ESearchCase::IgnoreCase))return B::Life;if(k.Equals("bigger",ESearchCase::IgnoreCase))return B::Bigger;if(k.Equals("smaller",ESearchCase::IgnoreCase))return B::Smaller;
        if(k.Equals("x2",ESearchCase::IgnoreCase))return B::X2;if(k.Equals("shield",ESearchCase::IgnoreCase))return B::Shield;if(k.Equals("fog",ESearchCase::IgnoreCase))return B::Fog;
        if(k.Equals("glue",ESearchCase::IgnoreCase))return B::Glue;if(k.Equals("slow",ESearchCase::IgnoreCase))return B::Slow;if(k.Equals("fast",ESearchCase::IgnoreCase))return B::Fast;
        if(k.Equals("pierce",ESearchCase::IgnoreCase))return B::Pierce;if(k.Equals("multi",ESearchCase::IgnoreCase))return B::Multi;if(k.Equals("twin",ESearchCase::IgnoreCase))return B::Twin;
        if(k.Equals("ganja",ESearchCase::IgnoreCase))return B::Ganja;
        if(k.Equals("realite-rouge",ESearchCase::IgnoreCase))return B::RealiteRouge;
        if(k.Equals("realite-bleue",ESearchCase::IgnoreCase))return B::RealiteBleue;
        return B::Other;
    }
    static Capsule profilCapsule(ERicocheyPowerUpKind k){
        // optique : réfraction radiale signée, torsion, dispersion, fréquence
        // spatiale. radio : mélange temporaire du son, jamais son volume.
        constexpr Capsule profils[]={
            {{.35f,1,.35f,1},{ .35f, .31f,.36f,16.f},.29f,Prisme,false},   // vie : respiration
            {{.11f,.81f,1,1},{ .96f, .20f,.60f,11.f},.33f,Prisme,true},    // agrandissement
            {{1,.51f,.23f,1},{-.79f, .27f,.48f,22.f},0,Prisme,false},   // contraction
            {{1,.79f,.14f,1},{ .22f, .09f,.84f,34.f},0,Rangee,false},   // x2
            {{.13f,1,.73f,1},{ .54f, .48f,.25f,19.f},0,Prisme,false},   // verre vert
            {{.59f,.44f,.91f,1},{ .32f, .82f,.61f,12.f},.43f,Courant,false},// brume radio
            {{.96f,.25f,.53f,1},{ .62f,-.65f,.34f,14.f},.27f,Orbites,true},// étirement
            {{.24f,.57f,1,1},{ .28f,-.29f,.26f, 8.f},.34f,Courant,false},// traînée
            {{1,.30f,.16f,1},{ .79f, .80f,.93f,31.f},.27f,Courant,true},// accélération
            {{.19f,1,.60f,1},{ .42f, .15f,1.f,40.f},.31f,Rangee,true}, // coupe
            {{.55f,.24f,1,1},{ .53f, .88f,.89f,26.f},.36f,Orbites,true},   // multibille
            {{.35f,.90f,1,1},{-.33f,-.86f,.74f,29.f},.21f,Orbites,false},// jumeau
            {{1,.19f,.67f,1},{ .39f, .60f,.70f,17.f},0,Prisme,true},
            {{.43f,.98f,.30f,1},{ .34f,-.35f,.31f,8.f},.34f,Courant,true},// Ganja : traînée verte, dub
            {{1.f,.17f,.09f,1},{-.21f,.31f,.29f,13.f},.32f,Rangee,true}, // Rouge : prismes plissés
            {{.09f,.57f,1.f,1},{ .53f,.12f,.18f,9.f},.32f,Orbites,true}  // Bleu : caustique ample
        };
        const unsigned i=unsigned(k);
        return profils[i<std::size(profils)?i:std::size(profils)-1];
    }
    enum Relief { Optique=0, Conte=8, Cassure=16, Caustique=24, Cristaux=32, Dub=40, Voute=48, Damier=56 };
    static constexpr Relief reliefCapsule(ERicocheyPowerUpKind genre,bool fortunes=true){
        using B=ERicocheyPowerUpKind;
        switch(genre){
            case B::Life: return fortunes?Conte:Optique;
            case B::Multi: return fortunes?Cristaux:Optique;
            case B::Bigger: return fortunes?Dub:Optique;
            case B::Shield: return fortunes?Voute:Optique;
            case B::X2: return fortunes?Damier:Optique;
            case B::Glue: return Conte;
            case B::Fog: return Cristaux;
            case B::Ganja: return Dub;
            case B::RealiteRouge: return Cassure;
            case B::RealiteBleue: return Caustique;
            default: return Optique;
        }
    }
    float arcade=0,quantiteRadio=0,dureeVision=0;
    bool visionRamassee=false;
    ERicocheyPowerUpKind capsuleSon=ERicocheyPowerUpKind::Other;
    int motif=Prisme;
    V couleurArcade{},signatureVision{};
    unsigned bonusVisuels=0;
    static float dureeAudio(ERicocheyPowerUpKind type){
        // Durées de mise en scène, indépendantes des bonus de simulation.
        constexpr float durees[]{5.5f,6.6f,6.f,6.4f,7.2f,9.5f,8.5f,9.f,7.f,8.f,9.f,8.5f,6.5f,9.f,10.f,10.f};
        const auto i=unsigned(type);
        return durees[i<std::size(durees)?i:std::size(durees)-1];
    }
    static float dureeCapsule(ERicocheyPowerUpKind type){
        // Seulement la durée visuelle : ni acquisition ni lois du bonus.
        return dureeAudio(type)+3.5f;
    }
    void commencerVision(ERicocheyPowerUpKind kind, bool ramassee){
        const auto p=profilCapsule(kind);
        motif=p.motif;couleurArcade=p.couleur;signatureVision=p.vision;
        quantiteRadio=ramassee?p.radio:0.f;
        capsuleSon=kind;visionRamassee=ramassee;
        dureeVision=ramassee?dureeCapsule(kind):1.34f;
        arcade=1;++bonusVisuels;
    }
    void bonus(ERicocheyPowerUpKind kind){commencerVision(kind,true);}
    bool capsuleActive() const{return visionRamassee&&arcade>0.f;}
    void accentArcade(ERicocheyPowerUpKind kind){
        if(!capsuleActive())commencerVision(kind,false);
    }
    float doseCapsule(bool confort) const{
        return !confort&&capsuleActive()?doseVision():0.f;
    }
    float deformationSon(bool confort) const{
        if(confort||!capsuleActive()||quantiteRadio<=0.f)return 0;
        const float age=(1.f-arcade)*dureeVision;
        const float reste=dureeAudio(capsuleSon)-age;
        // Audio seul : entrée brève et queue encore lisible jusqu'au dernier reflet.
        return quantiteRadio*lisse(age/.28f)*lisse((reste-.12f)/.72f);
    }
    static float lisse(float u){
        const float a=std::clamp(u,0.f,1.f);
        return a*a*(3.f-2.f*a);
    }
    float doseVision() const{
        if(arcade<=0.f)return 0.f;
        const float age=(1.f-arcade)*dureeVision, reste=arcade*dureeVision;
        return lisse(age/(visionRamassee?.43f:.25f))*lisse(reste/(visionRamassee?3.2f:.80f));
    }
    V intensiteArcade(float boost,bool confort) const {
        if(confort)return {};
        const float phase=1.f-std::clamp(arcade,0.f,1.f);
        // Un seul gonflement lisse, pas de stroboscope ni de flash de plein écran.
        const float enveloppe=doseVision();
        const float vitesse=std::clamp(boost,0.f,1.f);
        return {enveloppe,vitesse*vitesse,phase,float(motif)};
    }

    void avancer(float dt,bool confort){
        ageImpact=confort?attenteImpact:std::min(attenteImpact,ageImpact+dt);
        // En Confort on abandonne les fronts en cours, au lieu de les
        // masquer puis de les faire réapparaître en quittant ce mode.
        for(auto& f:fronts)f.age=confort?1.f:std::min(1.f,f.age+dt/1.18f);
        danger=std::max(0.f,danger-dt/.30f);
        passage=std::max(0.f,passage-dt/.16f);
        victoire=std::max(0.f,victoire-dt/.80f);
        prise=std::max(0.f,prise-dt/.35f);
        if(arcade>0.f)arcade=std::max(0.f,arcade-dt/dureeVision);
        for(auto& f:fissures)f.flash=confort?0.f:std::max(0.f,f.flash-dt/.20f);
        for(auto& e:elements){
            if(confort){e.reste=0;continue;}
            if(e.reste<=0)continue;
            e.reste=std::max(0.f,e.reste-dt);
            e.v.y+=860.f*dt; // gravité Unreal en +Y FERRO
            e.v=e.v*(1.f/(1.f+2.1f*dt));
            e.p=e.p+e.v*dt;
        }
    }
    unsigned nombre() const{
        return unsigned(std::count_if(elements.begin(),elements.end(),[](auto& e){return e.reste>0;}));
    }
    static V position(FVector2D balle,double profondeur,FVector2D monde){
        constexpr float r=FRicocheyOriginalArtSpec::BallGameplayRadius;
        return {float(balle.X*std::max(40.,monde.X-r)),float(-balle.Y*std::max(40.,monde.Y-r)),float(profondeur),0};
    }
    static V impactParoi(const FRicocheySimEventRecord& e,double travel,FVector2D monde){
        auto p=position(e.Ball,travel+e.Depth,monde);
        // Aux donne les axes effectivement heurtés, plutôt qu'une
        // déduction de la couleur du décor ou de la caméra.
        constexpr float rayon=FRicocheyOriginalArtSpec::BallGameplayRadius;
        // Point de la sphère sur l'axe du rebond simulé. Le bord visuel
        // du tunnel est parfois en retrait de ce plan de jeu historique :
        // ne pas téléporter la source sur ce décor.
        if(e.Aux&1)p.x=std::clamp(p.x+std::copysign(rayon,p.x),-float(monde.X),float(monde.X));
        if(e.Aux&2)p.y=std::clamp(p.y+std::copysign(rayon,p.y),-float(monde.Y),float(monde.Y));
        return p;
    }
    void lancer(V p,V c,int compte,float streng,uint32 graine,bool confort){
        if(confort)return;
        uint32 s=graine?graine:1;
        auto alea=[&]{s^=s<<13;s^=s>>17;s^=s<<5;return (s&0xffffffu)/8388607.5f-1.f;};
        for(int i=0;i<compte;++i){
            auto& e=elements[curseur++%Max];
            const float v=(240.f+540.f*std::abs(alea()))*(.55f+.75f*streng);
            V dir{alea(),-alea(),alea()*.9f-.55f,0};
            const float len=std::max(.0001f,std::sqrt(dir.x*dir.x+dir.y*dir.y+dir.z*dir.z));
            e.v=dir*(v/len);
            e.p=p+V{8*alea(),-8*alea(),8*alea(),0};
            e.duree=e.reste=.30f+.28f*std::abs(alea());
            e.taille=3.2f+5.f*std::abs(alea());e.c=c;
        }
    }
    void amorcerOnde(V p){
        // Ne pas téléporter un front encore visible sur le prochain choc.
        // Avec deux fronts actifs, on laisse terminer les deux animations.
        auto libre=std::find_if(fronts.begin(),fronts.end(),[](auto& f){return f.age>=1.f;});
        if(libre!=fronts.end())*libre={p,0.f};
    }
    V onde(bool confort,int indice=0) const {
        const auto& f=fronts[indice==1?1:0];
        return confort||f.age>=1.f?V{}:V{f.origine.x,f.origine.y,f.origine.z,.001f+f.age};
    }
    void contact(V p,V c,int compte,float streng,uint32 t,bool confort){
        if(!confort&&ageImpact>=attenteImpact){
            impact.position=p;impact.teinte=c*.74f+V{1,1,1,0}*.26f;
            ageImpact=0;force=std::clamp(streng,.2f,1.f);
        }
        if(!confort)amorcerOnde(p);
        ++generation;
        lancer(p,c,compte,streng,t*7u+13u,confort);
    }
    void pas(const Partie& j,V neon,bool confort){
        using E=ERicocheySimEvent;
        avancer(float(FRicocheySimulation::FixedDeltaSeconds),confort);
        const auto& a=j.etat();
        const auto monde=j.monde();
        const uint32 t=uint32(a.Tick);
        const bool franchi=ancien>=0&&ancien!=a.Stage;
        const float decalage=franchi?spanAncien:0.f;
        if(franchi){
            for(auto& e:elements)if(e.reste>0)e.p.z-=decalage;
            impact.position.z-=decalage;
            for(auto& f:fronts)f.origine.z-=decalage;
            passage=std::max(.4f,passage); // jamais de voile blanc au passage normal
        }
        ancien=a.Stage;spanAncien=j.stage().Span;
        for(const auto& c:j.contactsVisuels()){
            const bool porte=c.genre==ContactVisuel::Porte,casse=c.genre==ContactVisuel::Casse;
            contact(position(c.bille,c.surface-decalage,monde),neon,porte?16:casse?26:10,porte||casse?1:.75f,t,confort);
        }
        for(const auto& e:j.evenements()){
            auto p=position(e.Ball,a.Travel+e.Depth,monde);
            switch(e.Type){
                case E::WallBounce:
                    p=impactParoi(e,a.Travel,monde);
                    if(!confort)amorcerOnde(p);
                    lancer(p,neon,5,.45f,t,confort);break;
                case E::FarBounce:lancer(p,neon,8,.55f,t*3u,confort);break;
                case E::PaddleCatch:
                    prise=1;
                    qualite=e.bClutch||e.Aux==2?2:e.Aux==1?1:0;
                    if(qualite==2)lancer(p,{.95f,.98f,1,0},16,1,t*5u,confort);
                    else if(qualite==1)lancer(p,{.35f,1,.74f,0},11,.76f,t*5u,confort);
                    else lancer(p,neon,7,.58f,t*5u,confort);
                    break;
                case E::PaddleMiss:dernierePerte=e.Ball;danger=1;break;
                case E::Timeout:dernierePerte={0,.12};[[fallthrough]];
                case E::GateHit:danger=std::max(.85f,danger);break;
                case E::GatePass:passage=std::max(.55f,passage);break;
                case E::PowerUp:
                    bonus(static_cast<ERicocheyPowerUpKind>(e.Aux));
                    prise=std::max(.8f,prise);passage=std::max(.5f,passage);
                    p.z=float(a.Travel);lancer(p,{.35f,1,.52f,0},12,.8f,t*11u,confort);break;
                case E::ShieldSave:passage=1;break;
                case E::Win:victoire=passage=1;break;
                default:break;
            }
        }
        pertes(a.Lives,t);
    }
    void pertes(int viesActuelles,uint32 graine){
        if(vies>=0&&viesActuelles<vies)
            fissures.push_back({dernierePerte,graine&0x7fffffffu,1});
        vies=viesActuelles;
        const unsigned garde=unsigned(std::clamp(5-viesActuelles,0,5));
        if(fissures.size()>garde)fissures.erase(fissures.begin(),fissures.end()-garde);
    }
    static std::vector<Fente> segments(const Fissure& f,int indice,FVector2D monde){
        std::vector<Fente> segments;segments.reserve(30);
        auto hasard=[s=f.graine](float a,float b) mutable{
            s=s*196314165u+907633515u;
            return a+(b-a)*((s&0x7fffffu)/8388608.f);
        };
        auto origine=position(f.bille,0,monde);
        const FVector2D centre(std::clamp(double(origine.x),-.82*monde.X,.82*monde.X),
                               std::clamp(double(origine.y),-.82*monde.Y,.82*monde.Y));
        const float rayon=std::lerp(16.f,30.f,std::lerp(.42f,.95f,std::min(1.f,indice/3.f)));
        auto point=[](float angle){return FVector2D{std::cos(angle),std::sin(angle)};};
        auto ajouter=[&](FVector2D a,FVector2D b,float largeur){
            if(segments.size()>=30)return;
            auto limite=[&](FVector2D p){return FVector2D{
                std::clamp(p.X,-monde.X,monde.X),std::clamp(p.Y,-monde.Y,monde.Y)};};
            a=limite(a);b=limite(b);
            if((a-b).Size()>=4)segments.push_back({a,b,largeur,hasard(-2.4f,2.4f)});
        };
        const float base=hasard(0,2*PI);
        for(int j=0;j<7;++j){
            float angle=base+2*PI*j/7+hasard(-.18f,.18f);
            const float longueur=rayon*hasard(.75f,1.35f)/3;
            auto a=centre;
            for(int n=0;n<3;++n){
                angle+=hasard(-.2f,.2f);
                auto b=a+point(angle)*longueur;
                ajouter(a,b,std::lerp(.85f,.18f,n*.5f));a=b;
            }
        }
        for(int ring=0;ring<2;++ring){
            const int arcs=6+ring*2;
            for(int n=0;n<arcs;++n){
                if(hasard(0,1)<.34f)continue;
                const float a=2*PI*n/arcs,b=2*PI*(n+.72f)/arcs;
                const float r=rayon*(ring?.62f:.34f);
                const auto p=centre+point(a)*(r*hasard(.9f,1.1f));
                const auto q=centre+point(b)*(r*hasard(.9f,1.1f));
                ajouter(p,q,ring?.24f:.42f);
            }
        }
        return segments;
    }
    Lumiere lumiere(bool confort) const{
        auto l=impact;
        l.position.w=confort?0.f:.84f*force*lisse(ageImpact/monteeImpact)*
            lisse((dureeImpact-ageImpact)/(dureeImpact-monteeImpact));
        return l;
    }
    V teintePalette(V base) const{
        if(prise<=0)return base;
        const auto blanc=V{1,1,1,1};
        const auto cible=qualite==2?blanc:qualite==1?V{.35f,1,.74f,1}:base*.45f+blanc*.55f;
        auto c=(base*(1-prise)+cible*prise)*(1+(qualite==2?1.2f:qualite==1?.9f:.65f)*prise);
        c.w=base.w;
        return c;
    }
};
}
