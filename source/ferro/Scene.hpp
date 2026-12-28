#pragma once
#include "FormatFenetre.hpp"
#include "Partie.hpp"
#include "TrameAmiga.hpp"
#include "Effets.hpp"
#include "ObjetsBonus.hpp"
#include "Serre.hpp"
#include "GalerieVitree.hpp"
#include "BaieSpatiale.hpp"
#include "CloisonBriques.hpp"
#include "AtelierMagnetique.hpp"
#include "ArcadeFantome.hpp"
#include "RicocheyOriginalArtSpec.h"
#include "RicocheySurfaceCatalog.h"
#ifdef RICOCHEY_ESSAI
#include "essai/Semis.hpp"
#endif
#ifdef RICOCHEY_TRIP
#include "essai/trip/ImageTrip.hpp"
#endif
#include <stdexcept>
#include <array>

namespace scene {
enum Forme { Bille, Bloc, Cylindre, Cone, Pyramide, Brique, Aimant, Embouts, Rebond, Vie, Bouclier, Double, BonusGenerique, Capsule, Comprime, ArbreSerre, FougereSerre, MeduseAbyssale, BobineAtelier, MasselotteAtelier, BobineAtelierLoin, ArcadeVitrine, LootPastille, LootFiole, LootCristal, Nombre };
enum Surface { Paroi, Sol, Porte, Obstacle, Chrome, Cadre, Verre, Bonus, Fer, Ligne, Etincelle, Fissure, Ruban, Tube, Vegetal, FerrureReserve, VitrailReserve, Meduse, EauProfond, MachineAtelier, Fantome, NavetteReserve, CielSpatial,
               FondTrip /* 23 : l'autre monde d'un trip, derrière la dernière section */,
               RideauTrip /* 24 : le voile d'un trip, là où la boule fait demi-tour (essai/trip/Murs.metal) */,
               ObjetTrip /* 25 : les objets des trips en champ de distances (essai/trip/Objets.metal) */,
               CouronneTrip /* 26 : effets des trouvailles */ };
// Ces transparences lisent la profondeur des rencontres. Les deux cartes
// les dessinent dans le même ordre et uniquement dans la vue directe.
inline constexpr bool apresRencontres(int m) {
    return m == Verre || m == Fissure || m == CouronneTrip;
}
struct alignas(16) V { float x=0,y=0,z=0,w=0; };
struct Passage { V cadre, rotation; };
struct Pose {
    V centre, taille, angles, teinte, matiere;
    Passage ouvertures[2];
};
struct Camera { V projection, monde, ambiance, neon, oeil; };
struct Reflet { V tint[2], mat[2], neon[2], sections, raquette, glow, atmosphere, arcade, chroma, optique, onde, ondeBis, rythme, pulsation; };
static_assert(sizeof(Reflet)==272);
struct ContactsSol {
    static constexpr int Max=12;
    // xy = centre du contact dans x/profondeur ; z = rayon x ; w = rayon en profondeur
    std::array<V,Max> empreintes{};
    std::array<V,Max> parametres{}; // x = intensité
    V compteur{};
    V appuis{}, poidsAppuis{}; // profondeurs et opacités des portes touchant la coque
};
static_assert(sizeof(Pose)==144 && sizeof(Camera)==80);
struct Dessin { Pose pose; Forme forme; int secteur,porte=-1; };
struct PorteActive { int cle; float largeur,hauteur,epaisseur; TArray<FRicocheyHoleData> trous; };
struct Scene {
    Camera vue;
#ifdef RICOCHEY_VOYAGE_VIRAGE
    bool vueAxiale=false;
    // Une fois la raquette au-delà du dos, finir le fondu avant que
    // l’œil atteigne la face avant, et avant le raccord de secteur.
    float opaciteSortie(float face,float dos,float finSection) const{
        const float recul=vue.monde.z-vue.oeil.z;
        const float limite=std::min(finSection,face+recul-24.f);
        const float u=std::clamp((vue.monde.z-dos)/std::clamp(limite-dos,1.f,120.f),0.f,1.f);
        return 1.f-u*u*(3.f-2.f*u);
    }
#endif
    Reflet reflet{};
    ContactsSol contactsSol{};
    std::array<FString,2> textures;
    std::vector<Dessin> objets;
    std::vector<PorteActive> portes;
    // Les sommets FERRO sont normalisés dans [-.5,.5]. L'origine de z
    // est la raquette. Y va vers le bas, comme dans les packs d'Unreal.
    Pose& poser(Forme forme, Surface surface, V p, V t, V c, int slot=0) {
        objets.push_back({{},forme,slot});
        auto& o=objets.back().pose;
        p.w=float(surface);
        o.centre=p; o.taille=t; o.teinte=c;
        return o;
    }
    static V couleur(FLinearColor c,float a=1){return {c.R,c.G,c.B,a};}
    static V teinte(const FRicocheyStageTheme& t, float value,float sat,float decalage=0) {
        float h=t.Hue+decalage;
        return couleur(FLinearColor::MakeFromHSV8(uint8(std::round((h-std::floor(h))*255)),
            uint8(std::round(std::max(sat,t.Saturation)*255)),uint8(std::round(value*255))));
    }
    static float opaciteObstacle(float raquette,float oeil,float entree,float sortie){
        constexpr float rayon=150.f, proche=20.f, minimum=.48f;
        // La raquette amorce le fondu. Seul l'œil peut le terminer après
        // la sortie : la caméra est encore en retrait quand la raquette
        // a déjà traversé l'obstacle.
        const float distance=std::max({entree-raquette,oeil-sortie,0.f});
        const float u=std::clamp((distance-proche)/(rayon-proche),0.f,1.f);
        return minimum+(1-minimum)*u*u*(3-2*u);
    }
    static V tempo(const FRicocheyHoleData& source,const FRicocheyHoleData& actuel,float temps,FVector2D monde){
        if(source.Mode.IsEmpty()||source.Mode.Equals("fixed",ESearchCase::IgnoreCase)||
            source.Mode.Equals("hole",ESearchCase::IgnoreCase))return {};
        const auto suite=FRicocheyLevelPack::EffectiveOpening(source,temps+1.f/30.f,monde);
        // Dérivée du même contour que la simulation, pas d'animation parallèle.
        const float dx=suite.X-actuel.X,dy=suite.Y-actuel.Y;
        const float taille=.5f*((suite.Width-actuel.Width)+(suite.Height-actuel.Height));
        const float t=std::hypot(dx,dy);
        const float mouvement=std::clamp(t/6.f,0.f,1.f), variation=std::clamp(taille/9.f,-1.f,1.f);
        return {t>.0001f?dx/t:0.f,t>.0001f?dy/t:0.f,mouvement,variation};
    }
    static V paletteNeon(const FRicocheyStageTheme& t,bool accessible){
        return accessible?V{.04f,.78f,1,1}:teinte(t,1.f,.82f);
    }
    static Passage passage(const FRicocheyHoleData& h) {
        const float a=h.Rotation*PI/180.f;
        return {{h.X,h.Y,h.Width*.5f,h.Height*.5f},
                {std::cos(a),std::sin(a),h.Shape=="round"?1.f:h.Shape=="triangle"?2.f:
                    h.Shape=="losange"||h.Shape=="diamond"?3.f:0.f,
                 FRicocheyLevelPack::OpeningCornerRadius(h)}};
    }
    void section(const Partie& jeu,const FRicocheyStageData& s,int index,int slot,float base,bool fondu,bool repere,bool condensation,bool galeries,bool lodAtelier,bool qualiteBasse=false,bool activerBaie=true) {
        const float w=vue.monde.x,h=vue.monde.y;
        const float camera=vue.oeil.z;
        const float lo=base-(slot==0?800.f:0.f), hi=base+s.Span;
        const float visible=std::max(camera+2.f,lo), loin=camera+11998.f;
        if(hi<=visible||lo>loin) return;
        const auto& t=s.Theme;
        auto token=FRicocheySurfaceCatalog::EffectiveToken("auto",t.Wall,index,0);
        textures[slot]=token;
        const auto& mat=FRicocheySurfaceCatalog::Resolve(token);
        #ifdef RICOCHEY_ESSAI
        const bool lumineux=(!jeu.arcade()&&!jeu.essai()&&index==0)||t.Light=="bright";
#else
        const bool lumineux=(!jeu.arcade()&&index==0)||t.Light=="bright";
#endif
        V ton=teinte(t,lumineux?.98f:.90f,lumineux?.70f:.88f);
        const float metal=std::clamp((mat.MetallicScale-.8f)*5,0.f,1.f);
        const float m=std::lerp(std::max(.92f,mat.ThemeInfluence),.3f,metal*metal*(3-2*metal));
        V couleurMur={std::lerp(1.f,ton.x,m),std::lerp(1.f,ton.y,m),std::lerp(1.f,ton.z,m),1};
        if(jeu.arcade()){
            couleurMur.x*=.61f;couleurMur.y*=.71f;couleurMur.z*=.82f;
        }
        V surface={mat.PatternScale,mat.RoughnessScale,mat.MetallicScale,mat.EmissiveStrength};
        auto habiller=[&](Pose& o) {
            o.matiere=surface;
            o.angles.w=lumineux?1.16f:t.Light=="dark"?.74f:1.f;
            o.taille.w=base;
        };
        reflet.tint[slot]=couleurMur;
        reflet.mat[slot]=surface;
        const float z=(hi+lo)*.5f;
        const V neon=paletteNeon(t,vue.ambiance.z!=0);
        const float pulse=vue.ambiance.w>.5?.90f:.90f+.28f*std::sin(jeu.temps()*2.1f);
        const V rail{neon.x*pulse,neon.y*pulse,neon.z*pulse,1};
        reflet.neon[slot]=rail;
        reflet.neon[slot].w=s.Span;
        const bool damier=t.Floor.find("checker")!=FString::npos||t.Floor.find("disco")!=FString::npos||t.Floor.find("grid")!=FString::npos;
        const bool hydro=galeries&&s.Status=="serre-voyage";
        const bool abysses=galeries&&s.Theme.GalerieAbyssale;
        const bool industriel=galeries&&s.Theme.AtelierMagnetique;
        const bool fantome=galeries&&s.Theme.ArcadeFantome;
        // La baie spatiale est un vrai passage orbital (pas une vitrine décorative imposée).
        const bool baie=activerBaie&&s.Theme.BaieSpatiale&&!abysses&&!industriel&&!fantome&&!hydro;
        const bool niche=abysses||industriel||fantome||baie;
#ifdef RICOCHEY_VOYAGE_VIRAGE
        const auto debutCoque=objets.size();
#endif
        const float retrait=hydro?serre::retrait:0.f;
        for(int i:{-1,1}) {
            if(!niche){
                auto& mur=poser(Bloc,Paroi,{i*(w+retrait+2),0,z},{4,2*h,hi-lo},
                                hydro?V{.067f,.24f,.16f,1.f}:couleurMur,slot);
                habiller(mur);
                mur.ouvertures[0].cadre.x=s.Span;
            }
            auto& dalle=poser(Bloc,i==1?Sol:Paroi,{0,i*(h+2)-(i==1?3.5f:0.f),z},{2*(w+retrait),4,hi-lo},
                             i==1?neon:couleurMur,slot);
            habiller(dalle);
            dalle.ouvertures[0].cadre.x=s.Span;
            // En Dérive, les trois noms passaient tous pour un damier.
            // Conserver le marquage historique de Voyage et du plafond.
            float motif=damier?1.f:0.f;
            if(i==1&&jeu.etat().Mode==ERicocheyRunMode::Infinite){
                if(t.Floor=="grid")motif=0.f;
                if(t.Floor=="checker_grid")motif=2.f;
            }
            dalle.ouvertures[0].rotation.w=motif;
        }
        for(int i:{-1,1})for(int j:{-1,1}){
            auto& o=poser(Bloc,Ligne,{i*(w-1),j*(h-1),z},{4.5f,4.5f,hi-lo},rail,slot);
            o.taille.w=base;
        }
#ifdef RICOCHEY_VOYAGE_VIRAGE
        // Un seul bloc couvrant toute la section couperait la corde
        // du virage. Aussi découper les rails et le sol de l'aperçu.
        const float debut=vue.oeil.w;
        float longueur=1600.f;
#ifdef RICOCHEY_TRIP
        if(vue.monde.w>=10.f)longueur=jeutrip::longueurCourbe;
#endif
        if(debut>0.f&&debut>=lo&&debut+longueur<=hi){
            // En virage, un même plan de coupe tous les 80 cm sur les
            // quatre faces et les rails. Flèche extérieure inférieure à 4 mm.
            const float pas=vue.monde.w>=10.f?80.f:100.f;
            const int tranches=int(longueur/pas);
            const auto finCoque=objets.size();
            for(auto i=debutCoque;i<finCoque;++i){
                auto morceau=objets[i];
                auto de=lo;
                // Deux raccords droits en plus des arcs. Le dernier sommet
                // de la courbe ne doit jamais être remplacé par la fin du secteur.
                for(int j=0;j<=tranches+1;++j){
                    const auto a=j>tranches?hi:debut+pas*j;
                    morceau.pose.centre.z=(de+a)*.5f;
                    morceau.pose.taille.z=a-de;
                    if(!j)objets[i]=morceau;
                    else objets.push_back(morceau);
                    de=a;
                }
            }
        }
#endif
        if(hydro)serre::galerie(w,h,base,s.Span,visible,loin,[&](const serre::Decoration& d){
            const auto v=[](serre::Pt p){return V{p.x,p.y,p.z,0};};
            const auto p=v(d.centre),t=v(d.taille);
            switch(d.sorte){
                case serre::Tole:poser(Bloc,Fer,p,t,{.052f+d.teinte*.15f,.14f+d.teinte*.16f,.14f+d.teinte*.17f,1},slot);break;
                case serre::Sol:poser(Bloc,Fer,p,t,{.087f,.114f,.064f,1},slot);break;
                case serre::Verre:{
                    auto& vitre=poser(Bloc,Verre,p,t,{.13f,.32f,.23f,.08f},slot);
                    vitre.matiere.x=condensation?1.f:0.f;
                    vitre.taille.w=base; // repère qui survit au raccord entre secteurs
                    break;
                }
                case serre::Fibre:poser(Bloc,Ligne,p,t,d.teinte>.5f?V{.94f,1.22f,.69f,1}:V{.10f,.59f,.30f,1},slot);break;
                case serre::Arbre:{
                    auto& arbre=poser(ArbreSerre,Vegetal,p,t,
                        {.102f+d.teinte*.071f,.30f+d.teinte*.139f,.061f+d.teinte*.055f,1},slot);
                    arbre.matiere.x=1.f;
                    arbre.angles.y=d.teinte>.5f?180.f:0.f;
                    break;
                }
                case serre::Fougere:poser(FougereSerre,Vegetal,p,t,{.10f,.51f+d.teinte*.25f,.37f,1},slot);break;
            }
        });
        if(baie){
            const auto v=[](baiespatiale::Pt p){return V{p.x,p.y,p.z,0};};
            const auto graine=std::uint32_t(s.Theme.Hue*16777216.f)^
                std::uint32_t(s.Span*16.f)^std::uint32_t(index)*0x9e3779b9u^0x51a7c92du;
            baiespatiale::construire(w,h,base,s.Span,vue.oeil.z,visible,loin,graine,qualiteBasse,[&](const baiespatiale::Objet& d){
                auto p=v(d.p),t=v(d.t);t.w=base;
                switch(d.type){
                    case baiespatiale::CielFond:{
                        auto& o=poser(Bloc,CielSpatial,p,t,{.04f,.07f,.14f,1.f},slot);
                        o.matiere.x=qualiteBasse?1.f:0.f;
                        break;
                    }
                    case baiespatiale::Vitre:{
                        auto& o=poser(Bloc,Verre,p,t,{.08f,.19f,.29f,.045f},slot);
                        o.matiere.x=-1.f;
                        break;
                    }
                    case baiespatiale::Meneau:
                        poser(Bloc,Fer,p,t,{.068f,.084f,.108f,1.f},slot);
                        break;
                    case baiespatiale::Lisere:
                        poser(Bloc,Ligne,p,t,{.18f,.62f,.82f,1.f},slot);
                        break;
                    case baiespatiale::PyloneMilieu:{
                        auto& o=poser(Bloc,Fer,p,t,{.085f+.05f*d.nuance,.105f+.05f*d.nuance,.145f+.06f*d.nuance,d.alpha},slot);
                        o.angles={d.angles.x,d.angles.y,d.angles.z,0.f};
                        break;
                    }
                    case baiespatiale::EclatAnneau:{
                        auto& o=poser(Pyramide,Fer,p,t,{.14f+.09f*d.nuance,.18f+.10f*d.nuance,.24f+.12f*d.nuance,d.alpha},slot);
                        o.angles={d.angles.x,d.angles.y,d.angles.z,0.f};
                        break;
                    }
                    case baiespatiale::BaliseLoin:{
                        auto& o=poser(Bloc,Fer,p,t,{.19f+.06f*d.nuance,.15f+.05f*d.nuance,.12f+.04f*d.nuance,d.alpha},slot);
                        o.angles={d.angles.x,d.angles.y,d.angles.z,0.f};
                        break;
                    }
                }
            });
        }else if(niche){
            const auto v=[](galerievitree::Pt p){return V{p.x,p.y,p.z,0};};
            const auto graine=std::uint32_t(s.Theme.Hue*16777216.f)^
                std::uint32_t(s.Span*16.f)^std::uint32_t(index)*0x9e3779b9u;
            galerievitree::cellule(industriel,w,h,base,s.Span,visible,loin,graine,[&](const auto& d){
                auto p=v(d.p),t=v(d.t);t.w=base;
                switch(d.type){
                    case galerievitree::Vitres:{
                        auto& o=poser(Bloc,Verre,p,t,industriel?V{.28f,.15f,.065f,.052f}:fantome?V{.16f,.12f,.29f,.062f}:V{.084f,.22f,.33f,.068f},slot);
                        o.matiere.x=-1.f; // verre bleu, sans condensation de serre
                        break;
                    }
                    case galerievitree::Traverse:poser(Bloc,Fer,p,t,industriel?V{.14f,.095f,.075f,1}:V{.024f,.046f,.064f,1},slot);break;
                    case galerievitree::Lisere:poser(Bloc,Ligne,p,t,industriel?V{.54f,.24f,.055f,1}:fantome?V{.32f,.11f,.48f,1}:V{.047f,.43f,.57f,1},slot);break;
                    case galerievitree::Fond:{
                        if(fantome){
                            auto& o=poser(Bloc,Fantome,p,t,{.106f,.078f,.16f,1},slot);
                            o.matiere.y=-1.f;break;
                        }
                        if(industriel){
                            auto& o=poser(Bloc,MachineAtelier,p,t,{.16f,.081f,.041f,1},slot);
                            o.matiere.y=-1.f;break;
                        }
                        auto& o=poser(Bloc,EauProfond,p,t,{.019f,.105f,.173f,1},slot);
                        o.matiere.x=d.nuance;break;
                    }
                    case galerievitree::BorneFantome:{
                        auto& o=poser(ArcadeVitrine,Fantome,p,t,{.13f,.106f,.18f,1},slot);
                        o.angles.y=p.x>0.f?-24.f:204.f;
                        o.matiere.x=d.nuance;break;
                    }
                    case galerievitree::Bobine:
                    case galerievitree::Masselotte:{
                        const bool mobile=d.type==galerievitree::Masselotte;
                        const bool detailLointain=lodAtelier&&ateliermagnetique::simplifie(
                            p.z-camera-t.z*.5f,vue.projection.z,vue.projection.y,h);
                        auto& o=poser(mobile?MasselotteAtelier:detailLointain?BobineAtelierLoin:BobineAtelier,
                            MachineAtelier,p,t,{.65f,.265f,.091f,1},slot);
                        o.matiere.x=d.nuance;o.matiere.y=mobile?1.f:0.f;
                        break;
                    }
                    case galerievitree::Meduse:{
                        auto& o=poser(MeduseAbyssale,Meduse,p,t,
                            {.08f+.42f*d.nuance,.73f-.38f*d.nuance,.97f,1},slot);
                        o.matiere.x=d.nuance;break;
                    }
                }
            },fantome);
        }
#ifdef RICOCHEY_TRIP
        // Hors de son corps : pas de boîtiers de service vissés aux murs (des blocs unis à
        // trait blanc, qui restaient tels quels jusqu'au niveau 4 : le contrôle les a relevés).
        if(s.Status=="infini"&&!niche&&!jeu.enTrip()){
#else
        if(s.Status=="infini"&&!niche){
#endif
            // Le décor de service n'utilise pas de scènes répliquées.
            // Le seed géométrique change aussi densité, motifs et volumes.
            const uint32 cle=uint32(s.Theme.Hue*16777216.f)^uint32(s.Span*16.f)^uint32(index)*0x9e3779b9u;
            auto hasard=[etat=cle?cle:1u]() mutable {
                etat^=etat<<13;etat^=etat>>17;etat^=etat<<5;
                return float(etat&65535u)/65535.f;
            };
            const int n=5+int(hasard()*6);
            const V fer={.06f+neon.x*.10f,.07f+neon.y*.10f,.10f+neon.z*.10f,1};
            const bool tube=hasard()>.53f;
            for(int i=0;i<n;++i){
                const float f=hasard(), q=hasard(), y=hasard(), d=hasard(), p=hasard();
                const int signe=f>.5f?1:-1;
                const float hauteur=24.f+q*65.f, longueur=88.f+d*280.f;
                const float z0=base+(i+.26f+.42f*p)*s.Span/n;
                if(z0+longueur<visible||z0-longueur>loin)continue;
                const float x=signe*(w-11.f), dy=(y-.5f)*h*1.6f;
                poser(tube?Cylindre:Bloc,Fer,{x,dy,z0},{10,hauteur,longueur},fer,slot);
                poser(Bloc,Ligne,{signe*(w-17.f),dy,z0},{3.6f,2.4f,longueur*.80f},neon,slot);
            }
        }
        const int vo=jeu.chapitreVoyage(index);
        if(vo>=3&&jeu.ancreVoyage(vo,index)){
            // Décor vissé aux parois : le joueur voit le prochain secteur
            // avant le raccord. Les volumes restent en dehors du gabarit de vol.
            const V azur{.14f,.72f,1.30f,1},ambre{1.46f,.58f,.13f,1},acier{.072f,.12f,.18f,1};
            const V choix=jeu.polariteVoyage()>0?ambre:azur;
            auto panneau=[&](float x,float y,float p,float hauteur,float profondeur,V tint){
                const float z0=base+p;
                if(z0+profondeur<visible||z0-profondeur>loin)return;
                poser(Bloc,Fer,{x,y,z0},{11,hauteur,profondeur},acier,slot);
                poser(Bloc,Ligne,{x*.983f,y,z0},{5,2.4f,profondeur*.88f},tint,slot);
            };
            if(vo==3){ // Deux observatoires optiques et chemin lumineux.
                for(int cote:{-1,1}){
                    const V tint=cote>0?ambre:azur;
                    const float x=cote*(w-11.f);
                    for(int i=0;i<4;++i)panneau(x,(i-1.5f)*36,1480,26,550,tint);
                    poser(Bloc,Ligne,{cote*w*.57f,h-6.5f,base+1500.f},{4,3.8f,1180.f},tint,slot);
                }
            }else if(vo==4){ // Rubans de données à la manière d'un écran vectoriel.
                for(int cote:{-1,1})for(int i=0;i<4;++i)
                    panneau(cote*(w-11.f),(i-1.5f)*77,1100.f+470.f*i,55,175,choix);
            }else if(vo==5){ // Dents froides et chaudes autour des anneaux du réacteur.
                for(int cote:{-1,1})for(int i=0;i<5;++i){
                    panneau(cote*(w-12.f),-h*.67f,690.f+710.f*i,38,172,i%2?azur:ambre);
                    panneau(cote*(w-12.f), h*.67f,690.f+710.f*i,38,172,i%2?ambre:azur);
                }
            }else if(vo==6){ // Lumière fixe, sans flash de sortie.
                for(int cote:{-1,1})for(int i=0;i<4;++i){
                    panneau(cote*(w-9.f),(i-1.5f)*64,1720.f,51,770,{1.14f,1.02f,.78f,1});
                }
            }
        }
        for(int i=0;i<s.Gates.Num();++i){
            const auto& g=s.Gates[i];
            float debut=base+g.Z, epaisseur=std::clamp(g.Thickness,40.f,700.f);
            if(debut+epaisseur<=visible||debut>std::min(hi,loin)) continue;
#ifdef RICOCHEY_VOYAGE_VIRAGE
            const float sortie=vueAxiale?opaciteSortie(debut,debut+epaisseur,hi):1.f;
            if(sortie<=0.f)continue; // Ne pas écrire de profondeur invisible.
#endif
            auto& o=poser(Bloc,Porte,{0,0,debut},{1,1,1},couleurMur,slot);
            habiller(o);
            if(trameamiga::habillage(g)){
                // Face et tranche restent une seule matière, moins brillante
                // que les rails pour lire la partie solide à contre-jour.
                o.teinte=g.Cover=="amiga-volets"?V{.51f,.42f,.31f,1.f}:
                    g.Cover=="amiga-pilier"?V{.39f,.46f,.48f,1.f}:V{.44f,.47f,.50f,1.f};
                o.matiere.y=.84f;o.matiere.z=.18f;o.matiere.w=0.f;
            }
            o.angles.w=epaisseur; // profondeur du chambranle, pas un angle
            if(fondu)o.teinte.w=opaciteObstacle(vue.monde.z,camera,debut,debut+epaisseur);
#ifdef RICOCHEY_VOYAGE_VIRAGE
            o.teinte.w*=sortie;
#endif
            objets.back().porte=int(portes.size());
            auto& choix=portes.emplace_back(PorteActive{slot*1000+i,w,h,epaisseur,{}});
            for(const auto& trou:g.Holes)
                choix.trous.Add(FRicocheyLevelPack::EffectiveOpening(trou,jeu.temps(),jeu.monde()));
            // Ne pas mettre un signal de mouvement sur l'autre ouverture
            // d'une dalle mixte. Ces rares dalles conservent l'habillage normal.
            if(repere&&g.Holes.Num()==1){
                o.ouvertures[0].cadre=tempo(g.Holes[0],choix.trous[0],jeu.temps(),jeu.monde());
                o.ouvertures[1]=passage(choix.trous[0]);
            }
            // Oculus usiné dans la première manche du Vortex. Le repère
            // est indépendant de l'aide et la porte ne change pas de forme.
            if(i==0&&jeu.ancreVoyage(5,index)&&choix.trous.Num()==1&&choix.trous[0].Shape=="round"){
                o.ouvertures[0].rotation.w=1.f;
                o.ouvertures[1]=passage(choix.trous[0]);
            }
        }
        for(int i=0;i<s.Obstacles.Num();++i) {
            const auto& b=s.Obstacles[i];
            if(jeu.casse(i,slot!=0)||b.Z+base+b.Depth<visible||b.Z+base>std::min(hi,loin))continue;
            auto centre=FRicocheyLevelPack::EffectiveObstacleCenter(b,jeu.temps(),jeu.monde());
            auto forme=b.Kind.Equals("bumper",ESearchCase::IgnoreCase)?Rebond:b.Shape=="cylinder"?Cylindre:b.Shape=="sphere"?Bille:b.Shape=="cone"?Cone:
                       b.Shape=="pyramid"?Pyramide:Brique;
            auto c=couleur(FRicocheyLevelPack::ParseHexColor(b.Color,s.Theme.MainColor(1)));
            auto& o=poser(forme,Obstacle,{float(centre.X),float(centre.Y),base+b.Z+b.Depth*.5f},
                          {b.Width,b.Height,b.Depth},c,slot);
            o.angles={b.RotationX,b.RotationY,b.Angle};
            habiller(o);
            const bool cellule=cloisonbriques::estBrique(b);
            if(cellule)o.ouvertures[1].rotation.w=1.f;
            if(fondu&&!cellule){
                const float demi=o.taille.z*.5f;
                const float a=o.angles.y*PI/180.f,b=o.angles.x*PI/180.f;
                const float rayon=demi*std::abs(std::cos(a)*std::cos(b)) +
                    o.taille.x*.5f*std::abs(std::sin(a)) + o.taille.y*.5f*std::abs(std::sin(b)*std::cos(a));
                o.teinte.w=opaciteObstacle(vue.monde.z,camera,o.centre.z-rayon,o.centre.z+rayon);
            }
            if(jeu.ancreVoyage(2,index)&&b.Kind=="drone"){
                const bool inverse=jeu.etat().PierceTime>0;
                const float a=o.teinte.w;
                if(a>=1.f){
                    const V voyant=inverse?V{.14f,1.f,.73f,1}:V{1.f,.34f,.075f,1};
                    const float nez=base+b.Z-1.8f;
                    poser(Bloc,Ligne,{float(centre.X),float(centre.Y)-14,nez},{b.Width*.60f,4,2},voyant,slot);
                    poser(Bloc,Fer,{float(centre.X),float(centre.Y)+11,nez},{b.Width*.43f,8,2},{.10f,.17f,.24f,1},slot);
                }
            }
        }
        for(int i=0;i<s.PowerUps.Num();++i) {
            const auto& b=s.PowerUps[i];
            const int serrure=cloisonbriques::dependance(s,i);
            if((serrure>=0&&(slot||!jeu.casse(serrure)))||
                (!slot&&jeu.pris(i))||b.Z+base<visible||b.Z+base>std::min(hi,loin)) continue;
            using B=ERicocheyPowerUpKind;
            const B kind=fx::Effets::typeCapsule(b.Kind);
            const auto profil=fx::Effets::profilCapsule(kind);
            V c={profil.couleur.x,profil.couleur.y,profil.couleur.z,1};
            const bool capsule=profil.capsule;
            bool temoin=false;
#if defined(RICOCHEY_QA) && RICOCHEY_QA
            temoin=loot::temoin;
#endif
            const auto objet=loot::dessin(kind,capsule,temoin);
            static constexpr Forme formes[]{Capsule,Comprime,LootPastille,LootFiole,LootCristal};
            const auto forme=formes[objet.forme];
            V p={b.X,b.Y,b.Z+base};
            if(jeu.ancreVoyage(2,index)&&b.Kind=="pierce"){
                c={.30f,1.f,.78f,1};
                const float z=b.Z+base;
                // Deux anneaux de signalisation latérale, pas d'obstacle.
                for(float signe:{-1.f,1.f})
                    poser(Bloc,Ligne,{signe*w*.66f,-h+21.f,z},{52,4,12},c,slot);
            }
            const float tailleLoot=jeu.lootEnVol()?.74f:1.f;
            auto& o=poser(forme,Bonus,p,{objet.x*tailleLoot,objet.y*tailleLoot,objet.z*tailleLoot},c,slot);
            o.angles={18,-jeu.temps()*75,25};
            o.matiere={forme==Capsule?1.f:0.f,float(kind),temoin?0.f:1.f+float(objet.forme),0};
        }
        for(const auto& b:s.Magnets) {
            if(b.Z+base+200<visible||b.Z+base>std::min(hi,loin))continue;
            const float k=std::max(.4f,b.Size);
            const V p={b.X*w/360,b.Y,base+b.Z};
            const V taille={100*k,100*std::max(10.f,b.Thickness)/44,100*k};
            const V angles={b.RotationX,-b.RotationY,b.RotationZ};
            poser(Aimant,Fer,p,taille,{1,.08f,.05f,1},slot).angles=angles;
            poser(Embouts,Fer,p,taille,{.93f,.95f,1,1},slot).angles=angles;
        }
#ifdef RICOCHEY_TRIP
        // La fin remet du couloir derrière le joueur : son joint lumineux tombait juste au bord
        // de l'image et y paraissait d'un coup (23 % de lumière en plus en une image).
        if(!(jeu.enTrip()&&trip::courant().phase==trip::Phase::Fin&&slot==0))
#endif
        for(float bord:{-1.f,1.f}) {
            poser(Bloc,Ligne,{bord*(w-4),0,hi-2},{8,2*h,4},rail,slot);
            poser(Bloc,Ligne,{0,bord*(h-4),hi-2},{2*w,8,4},rail,slot);
        }
    }
    void construire(const Partie& jeu,float largeur,float hauteur,bool palette,bool confort,const fx::Effets* effets=nullptr,bool fondu=true,bool profondeur=true,bool repere=true,bool spectacle=true,bool condensation=true,bool galeries=true,bool lodAtelier=true,Partie::VueSasMobile* suiviSasMobile=nullptr,bool ajusterPortrait=false,bool qualiteBasse=false,bool activerBaie=true){
        objets.clear();objets.reserve(70);portes.clear();
        reflet={};textures={};contactsSol={};
        const auto& e=jeu.etat();const auto& s=jeu.stage();
#ifdef RICOCHEY_VOYAGE_VIRAGE
        // L’axe d’Infini reste libre, y compris dans la présentation.
        // Le réalisateur peut ensuite substituer un cadre extérieur à la Démo.
        vueAxiale=e.Mode==ERicocheyRunMode::Infinite||(suiviSasMobile&&jeu.voyageLong());
        if(vueAxiale&&suiviSasMobile)*suiviSasMobile={};
        // Un arrêt contre la coque coupe le boost d'un coup. Employer
        // la focale de base pour que cette coupure ne recule pas l’œil.
        const auto focale=jeu.focale(confort||vueAxiale);
        const auto oeilSecurise=vueAxiale?Partie::PointVue{0,0,e.Travel-focale}:
            suiviSasMobile?jeu.vueJeuSecurisee(*suiviSasMobile,confort):jeu.vueSecurisee(confort);
#else
        const auto focale=jeu.focale(confort);
        const auto oeilSecurise=suiviSasMobile?jeu.vueJeuSecurisee(*suiviSasMobile,confort):jeu.vueSecurisee(confort);
#endif
        float w=float(jeu.monde().X),h=float(jeu.monde().Y), r=FRicocheyOriginalArtSpec::BallGameplayRadius;
        float energie=1.f;
        if(!confort){
            auto& lumiere=s.Theme.Light;
            if(lumiere=="pulse"||lumiere=="disco"||lumiere=="strobe")
                energie+=.14f*std::sin(jeu.temps()*(lumiere=="pulse"?3.f:7.f));
        }
        vue={{largeur,hauteur,ajusterPortrait?formatfenetre::focaleAffichee(focale,
             hauteur>0?double(largeur)/hauteur:1.,w,h,oeilSecurise.x,oeilSecurise.y,
             e.Travel+FRicocheyOriginalArtSpec::PaddleDepth-oeilSecurise.z):focale,jeu.temps()},{w,h,float(e.Travel),jeu.boost()},
             {e.FogTime>0?1.f:0.f,energie,float(palette),float(confort)},
             palette?V{.04f,.78f,1,1}:teinte(s.Theme,1,.82f),
             {float(oeilSecurise.x),float(oeilSecurise.y),float(oeilSecurise.z),0}};
#ifdef RICOCHEY_TRIP
        // La fin : seule la caméra est aspirée en arrière ; la vitre et la boule restent où elles sont.
        vue.oeil.z-=jeu.reculTrip(confort);
        vue.projection.z*=imagetrip::ouvertureFin(trip::courant(),confort);
        if(jeu.enTrip())vue.projection.z/=1.f+(confort?.06f:.18f)*jeu.jeuTrip().largeur;
        const bool astralTrip=imagetrip::astral(jeu.enTrip());
#endif
        const bool clair=(!jeu.arcade()&&jeu.departClair())||s.Theme.Light=="bright";
        reflet.atmosphere={clair?.00016f:.00022f,std::clamp(e.FogTime/1.5f,0.f,1.f),clair?.64f:.55f,profondeur?(qualiteBasse?2.f:1.f):0.f};
        reflet.sections={s.Span,0,0,0};
#ifdef RICOCHEY_VOYAGE_VIRAGE
        vue.oeil.w=float(jeu.debutVirageVoyage());
#ifdef RICOCHEY_TRIP
        // Une abscisse curviligne en cm pour tout le secteur, parois, sas,
        // billes et vitre. Garder la vue axiale des salles et du mode Confort.
        if(jeu.enTrip()&&!confort&&!jeu.jeuTrip().aventure.occupe()&&!trip::horsJeu(trip::courant())){
            float debut=jeutrip::debutCourbe(s.Span);
            auto rang=jeu.sectionTripAtteinte();
            if(debut==0.f||vue.oeil.z>=debut+jeutrip::longueurCourbe)if(auto* apres=jeu.suivant()){
                const float prochain=jeutrip::debutCourbe(apres->Span);
                debut=prochain==0.f?0.f:s.Span+prochain;++rang;
            }
            // Le secteur suivant apparaît en douceur après la sortie :
            // le même poids des deux côtés du changement de secteur.
            const float entree=debut>=s.Span?debut-s.Span:debut;
            const float horizon=std::min(4400.f,entree+720.f);
            const float approche=std::clamp((horizon-debut+vue.oeil.z)/std::min(1300.f,horizon-780.f),0.f,1.f);
            if(debut>0.f&&approche>0.f&&vue.oeil.z<debut+jeutrip::longueurCourbe){
                vue.oeil.w=debut;
                // 10,20,30,40 choisissent l'axe. La fraction raccorde l'aperçu.
                vue.monde.w=10.f*float(1+(rang%4))+approche*approche*(3.f-2.f*approche);
            }
        }
#endif
#endif
        section(jeu,s,e.Stage,0,0.f,fondu,repere,condensation,galeries,lodAtelier,qualiteBasse,activerBaie);
        if(auto* apres=jeu.suivant())section(jeu,*apres,jeu.indiceSuivant(),1,s.Span,fondu,repere,condensation,galeries,lodAtelier,qualiteBasse,activerBaie);
        reflet.sections.y=reflet.neon[1].w>0.f?1.f:0.f;
#ifdef RICOCHEY_TRIP
        // Quand le lieu d'un trip s'ouvre (niveau 4, envol, retour), un fond
        // lointain ferme l'image derrière la dernière section : il montre
        // l'autre monde, là où le jeu ne dessine rien.
        // Hors de son corps, ce fond est toujours là : la clarté au bout, et les étoiles.
        if(astralTrip||imagetrip::lieu(trip::courant()))
            poser(Bloc,FondTrip,{vue.oeil.x,vue.oeil.y,vue.oeil.z+11900.f},{90000.f,60000.f,2.f},{0,0,0,1});
#endif
        if(jeu.arcade()&&e.Stage==0){
            // Timonerie du vaisseau : écrans à tube encastrés, rails de
            // câblage, voyants et cartouches de données. Ce n'est pas une
            // salle d'arcade posée dans le couloir.
            const V chassis{.095f,.13f,.25f,1}, cadmium{.31f,.36f,.52f,1};
            const V cyan{.09f,.78f,1.f,1}, ambre{1.f,.43f,.17f,1};
            const V menthe{.30f,1.f,.72f,1}, mauve{.57f,.29f,1.f,1};
            const float oeil=vue.oeil.z;
            for(float signe:{-1.f,1.f}){
                const float x=signe;
                for(int j=0;j<3;++j){
                    const float z=680.f+470.f*j;
                    if(z+130<oeil)continue;
                    const float y=29.f;
                    const V col=j==1?ambre:cyan;
                    poser(Bloc,Fer,{x*(w-10),y,z},{20,124,228},chassis);
                    poser(Bloc,Fer,{x*(w-22),y-12,z},{7,80,194},cadmium);
                    poser(Bloc,Fer,{x*(w-27),y-13,z},{6,69,164},{.023f,.043f,.075f,1});
                    poser(Bloc,Tube,{x*(w-31),y-13,z},{2,59,147},col);
                    poser(Bloc,Ligne,{x*(w-23),y-52,z},{2,3,202},col);
                    for(int k=0;k<4;++k)
                        poser(Bloc,Ligne,{x*(w-23),y+43,z-55.f+37.f*k},{2,5,12},k<2?menthe:ambre);
                }
                // Les traits continus guident vers la porte, comme sur
                // un panneau de signalisation embarqué.
                for(int j=0;j<2;++j){
                    const float y=-h+20.f+j*17.f;
                    const float a=std::max(100.f,oeil-50.f), b=3300.f;
                    if(b>a)poser(Bloc,Ligne,{x*(w-10),y,(a+b)*.5f},{6,3,b-a},j?mauve:cyan);
                }
                for(int j=0;j<2;++j){
                    const float z=2790.f+j*255.f;
                    if(z+100<oeil)continue;
                    poser(Bloc,Fer,{x*(w-15.f),h-39,z},{30,52,214},chassis);
                    poser(Bloc,Ligne,{x*(w-32.f),h-64,z},{3,4,190},mauve);
                    for(int k=0;k<6;++k)
                        poser(Bloc,Fer,{x*(w-32.f),h-39,z-80.f+32*k},{8,36,24},k%2?cadmium:chassis);
                }
                poser(Bloc,Ligne,{x*(w-16),-h+56,3466.f},{9,20,7},jeu.sortieArcade()?menthe:ambre);
            }
        }
        auto balle=[&](FVector2D b,float profondeur) {
            poser(Bille,Chrome,{float(b.X)*(w-r),-float(b.Y)*(h-r),float(e.Travel)+profondeur},{2*r,2*r,2*r},{1,1,1,1},jeu.suivant()&&float(e.Travel)+profondeur>=s.Span?1:0);
        };
        // Les coordonnées d’attente ne sont pas une bille en vol. Les
        // vraies billes supplémentaires restent inchangées.
        if(!e.bServiceDiffere)balle(e.Ball,e.BallDepth);
        for(auto& b:e.ExtraBalls)balle(b.Ball,b.BallDepth);
        auto pad=[&](FVector2D p,V c,bool principale) {
            float a=jeu.demiRaquette(), b=FRicocheyOriginalArtSpec::PaddleStroke;
            float x=float(p.X)*std::max(40.f,w-a), y=-float(p.Y)*std::max(40.f,h-a);
            constexpr float d=FRicocheyOriginalArtSpec::PaddleDepth;
            if(principale){
                reflet.raquette={x,y,float(e.Travel)+d+60.f,confort?.56f:1.f};
                reflet.glow=c;
            }
            V bord=c;
#ifdef RICOCHEY_ESSAI
            // Le liseré du jeu mêle 16 % de blanc. Ici la couleur est la règle :
            // on la compense pour retrouver exactement celle de la boule.
            if(jeu.essai())bord={(c.x-.1536f)/.84f,(c.y-.1552f)/.84f,(c.z-.16f)/.84f,1};
#endif
            for(float signe:{-1.f,1.f}){
                poser(Bloc,Cadre,{x+signe*(a-b/2),y,float(e.Travel)+d},{b,a*2,d},bord);
                poser(Bloc,Cadre,{x,y+signe*(a-b/2),float(e.Travel)+d},{a*2,b,d},bord);
            }
            c.w=FRicocheyOriginalArtSpec::PaddleGlassOpacity;
            auto& vitre=poser(Bloc,Verre,{x,y,float(e.Travel)+d},{(a-b)*2,(a-b)*2,d},c);
#ifdef RICOCHEY_TRIP
            if(principale&&jeu.enTrip()&&effets&&!confort&&effets->vagueVitre.age<1.f){
                const auto& onde=effets->vagueVitre;
                vitre.ouvertures[0].cadre={onde.origine.x,onde.origine.y,onde.age,1.f};
            }
#endif
            (void)vitre;
            const float choc=principale?jeu.chocCoque():0.f;
            if(choc>.01f){
                constexpr std::array<V,7> traits{
                    V{-.76f,-.41f,-.38f,-.17f},V{-.38f,-.17f,-.21f,-.09f},
                    V{-.38f,-.17f,-.35f,.13f},V{.72f,.67f,.33f,.38f},
                    V{.33f,.38f,.17f,.17f},V{.33f,.38f,.45f,.68f},
                    V{.33f,.38f,.63f,.22f}};
                const float f=confort?.23f:.72f;
                for(const auto& t:traits){
                    const float ax=(t.z-t.x)*a,ay=(t.w-t.y)*a;
                    auto& trait=poser(Bloc,Fissure,{x+(t.x+t.z)*.5f*a,y+(t.y+t.w)*.5f*a,float(e.Travel)+d*.48f},
                                      {std::hypot(ax,ay),1.25f,1.f},{.64f,.77f,.94f,f*choc});
                    trait.angles.z=std::atan2(ay,ax)*180.f/PI;
                }
            }
        };
        if(e.bTwinActive) pad(e.TwinPaddle,{.12f,1,.45f,1},false);
        // Raquette réelle : verre froid et liseré constant, distinct des couleurs des bonus.
        V cadre=palette?V{.81f,.46f,.19f,1}:V{.14f,.57f,.72f,1};
#ifdef RICOCHEY_ESSAI
        // Le cadre porte la couleur que la vitre donnera à la boule.
        if(const auto* m=jeu.essai()){const auto t=essai::teinte(int(m->etat().file[0]));cadre={t.r*.80f+.012f,t.g*.80f+.012f,t.b*.80f+.012f,1};}
#endif
        if(effets&&!confort){
            const auto verre=effets->teintePalette({cadre.x,cadre.y,cadre.z,cadre.w});
            cadre.x=std::min(.82f,std::lerp(cadre.x,verre.x,.15f));
            cadre.y=std::min(.83f,std::lerp(cadre.y,verre.y,.15f));
            cadre.z=std::min(.91f,std::lerp(cadre.z,verre.z,.15f));
        }
        pad(e.Paddle,cadre,true);
        if(spectacle){
            const auto a=effets?effets->intensiteArcade(jeu.boost(),confort):fx::V{0,confort?0.f:jeu.boost()*jeu.boost(),0,0};
            const auto c=effets?effets->couleurArcade:fx::V{};
            reflet.arcade={a.x,a.y,a.z,a.w};
            if(effets&&a.x>0){const auto v=effets->signatureVision;reflet.optique={v.x,v.y,v.z,v.w};}
            reflet.chroma=palette?V{.10f,.78f,1.f,1}:V{c.x,c.y,c.z,c.w};
            // Le motif ne crée plus de cadre ou de cube détaché. La
            // déformation est liée aux murs, indépendamment de la coque.
            if(effets&&!confort){
                const auto o=effets->onde(false);const auto deux=effets->onde(false,1);
                reflet.onde={o.x,o.y,o.z,o.w};
                reflet.ondeBis={deux.x,deux.y,deux.z,deux.w};
            }
        }
        if(effets&&!confort)for(const auto& p:effets->elements){
            if(p.reste<=0)continue;
            const float distance=p.p.z-vue.oeil.z;
            if(distance<60||distance>9000)continue;
            // Le volume n'est que le support du point rond dessiné par le
            // shader. Entrée progressive, sans surbrillance blanche HDR.
            const float f=p.reste/p.duree;
            const float t=p.taille*.64f*(.35f+.65f*f)*std::min(1.f,(p.duree-p.reste)/.045f);
            if(t<.05f)continue;
            const float intensite=.65f+.68f*f;
            poser(Bloc,Etincelle,{p.p.x,p.p.y,p.p.z},{t,t,t},
                {p.c.x*intensite,p.c.y*intensite,p.c.z*intensite,1});
        }
        // On sélectionne les ombres proches en profondeur, en priorisant les
        // corps mobiles (bille, billes supplémentaires, raquette) avec relâchement
        // net en vol libre (aucune tache collée en altitude).
        constexpr float portee=4500.f;
        const auto ajouterContact=[&](const Pose& p,bool prioritaire){
            const int index=int(contactsSol.compteur.x);
            if(index>=ContactsSol::Max)return;
            const float hauteur=std::max(0.f,h-3.5f-(p.centre.y+p.taille.y*.5f));
            const float relache=1.f-std::clamp((hauteur-60.f)/220.f,0.f,1.f);
            const float poids=p.teinte.w*(prioritaire?.52f:.44f)*std::exp(-hauteur/165.f)*(relache*relache*(3.f-2.f*relache));
            if(poids<=.008f)return;
            const float rayon=std::max(p.taille.x*.56f,22.f)+hauteur*.16f;
            const float prof=std::max(p.taille.z*.56f,22.f)+hauteur*.18f;
            contactsSol.empreintes[index]={p.centre.x,p.centre.z,rayon,prof};
            contactsSol.parametres[index]={poids,0,0,0};
            contactsSol.compteur.x=float(index+1);
        };
        for(const auto& objet:objets){
            const auto& p=objet.pose;
            const int mat=int(p.centre.w);
            if(mat!=Chrome&&mat!=Cadre)continue;
            const float d=p.centre.z-float(e.Travel);
            if(d<-250||d>portee)continue;
            ajouterContact(p,true);
        }
        for(const auto& objet:objets){
            const auto& p=objet.pose;
            const int mat=int(p.centre.w);
            if(mat!=Porte&&mat!=Obstacle&&mat!=Fer)continue;
            const float d=p.centre.z-float(e.Travel);
            if(d<-250||d>portee)continue;
            const bool porte=mat==Porte;
            if(porte&&contactsSol.appuis.w<3){
                const auto& g=portes[objet.porte];
                // Une ouverture qui mord la coque n'est pas un appui sur tout le pourtour.
                bool bordPlein=true;
                for(const auto& trou:g.trous){
                    const float a=trou.Rotation*PI/180.f;
                    const float u=std::abs(std::cos(a))*trou.Width*.5f+std::abs(std::sin(a))*trou.Height*.5f;
                    const float v=std::abs(std::sin(a))*trou.Width*.5f+std::abs(std::cos(a))*trou.Height*.5f;
                    if(std::abs(trou.X)+u>=w-12||std::abs(trou.Y)+v>=h-12)bordPlein=false;
                }
                if(bordPlein){
                    const float z=p.centre.z;
                    if(contactsSol.appuis.w==0){contactsSol.appuis.x=z;contactsSol.poidsAppuis.x=p.teinte.w;}
                    else if(contactsSol.appuis.w==1){contactsSol.appuis.y=z;contactsSol.poidsAppuis.y=p.teinte.w;}
                    else{contactsSol.appuis.z=z;contactsSol.poidsAppuis.z=p.teinte.w;}
                    contactsSol.appuis.w+=1;
                }
            }
            if(porte){
                const int index=int(contactsSol.compteur.x);
                if(index>=ContactsSol::Max)continue;
                contactsSol.empreintes[index]={p.centre.x,p.centre.z+portes[objet.porte].epaisseur*.5f,
                    w*.96f,portes[objet.porte].epaisseur*.55f+45.f};
                contactsSol.parametres[index]={p.teinte.w*.45f,0,0,0};
                contactsSol.compteur.x=float(index+1);
            }else ajouterContact(p,false);
        }
#ifdef RICOCHEY_TRIP
        if(effets&&!astralTrip){ // plus de pare-brise : rien à fêler
#else
        if(effets){
#endif
            const float focale=vue.projection.z, proj=std::max(60.f,focale-24)/std::max(1.f,focale);
            unsigned indice=0;
            for(size_t i=0;i<effets->fissures.size();++i){
                const auto& f=effets->fissures[i];
                // En Confort, l'impact laisse le tracé mais aucun
                // pic lumineux. Sinon le liseré reste borné et local.
                const float flash=confort?0.f:.68f;
                const float alpha=(confort?.45f:.84f);
                const float gain=.22f+flash*f.flash*f.flash;
                for(const auto& trait:fx::Effets::segments(f,int(i),{w,h})){
                    const auto milieu=(trait.a+trait.b)*(.5f*proj);
                    const auto delta=(trait.b-trait.a)*proj;
                    const float a=((indice*2654435761u)%1000)/1000.f,b=((indice*40503u+17)%1000)/1000.f;
                    auto& p=poser(Bloc,Fissure,{float(milieu.X)+vue.oeil.x,float(milieu.Y)+vue.oeil.y,vue.oeil.z+focale*proj
                        -.8f+trait.relief*3.2f+(b-.5f)*5},
                        {float(delta.Size()),trait.largeur*proj,(.9f+trait.largeur*.8f)*(.8f+.4f*a)},
                        {.52f*gain,.76f*gain,.96f*gain,alpha});
                    p.angles={(a-.5f)*26,(b-.5f)*20,float(std::atan2(delta.Y,delta.X)*180/PI)};
                    ++indice;
                }
            }
        }
    }
};
}
