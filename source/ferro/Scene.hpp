#pragma once
#include "Partie.hpp"
#include "RicocheyOriginalArtSpec.h"
#include "RicocheySurfaceCatalog.h"
#include <stdexcept>
#include <array>

namespace scene {
enum Forme { Bille, Bloc, Cylindre, Cone, Pyramide, Cristal, Aimant, Anneau, Nombre };
enum Surface { Paroi, Sol, Porte, Obstacle, Chrome, Cadre, Verre, Bonus, Fer, Ligne };
struct alignas(16) V { float x=0,y=0,z=0,w=0; };
struct Passage { V cadre, rotation; };
struct Pose {
    V centre, taille, angles, teinte, matiere;
    Passage ouvertures[2];
};
struct Camera { V projection, monde, ambiance, neon; };
static_assert(sizeof(Pose)==144 && sizeof(Camera)==64);
struct Dessin { Pose pose; Forme forme; int secteur; };
struct Scene {
    Camera vue;
    std::array<FString,2> textures;
    std::vector<Dessin> objets;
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
    static Passage passage(const FRicocheyHoleData& h) {
        const float a=h.Rotation*PI/180.f;
        return {{h.X,h.Y,h.Width*.5f,h.Height*.5f},
                {std::cos(a),std::sin(a),h.Shape=="round"?1.f:h.Shape=="triangle"?2.f:
                    h.Shape=="losange"||h.Shape=="diamond"?3.f:0.f,1}};
    }
    void section(const Partie& jeu,const FRicocheyStageData& s,int index,int slot,float base) {
        const float w=vue.monde.x,h=vue.monde.y;
        const float camera=vue.monde.z-vue.projection.z;
        const float lo=base-(slot==0?800.f:0.f), hi=base+s.Span;
        const float visible=std::max(camera+2.f,lo), loin=camera+11998.f;
        if(hi<=visible||lo>loin) return;
        const auto& t=s.Theme;
        auto token=FRicocheySurfaceCatalog::EffectiveToken("auto",t.Wall,index,0);
        textures[slot]=token;
        const auto& mat=FRicocheySurfaceCatalog::Resolve(token);
        const bool lumineux=index==0||t.Light=="bright";
        V ton=teinte(t,lumineux?.98f:.90f,lumineux?.70f:.88f);
        const float metal=std::clamp((mat.MetallicScale-.8f)*5,0.f,1.f);
        const float m=std::lerp(std::max(.92f,mat.ThemeInfluence),.3f,metal*metal*(3-2*metal));
        V couleurMur={std::lerp(1.f,ton.x,m),std::lerp(1.f,ton.y,m),std::lerp(1.f,ton.z,m),1};
        V surface={mat.PatternScale,mat.RoughnessScale,mat.MetallicScale,mat.EmissiveStrength};
        auto habiller=[&](Pose& o) {
            o.matiere=surface;
            o.angles.w=lumineux?1.16f:t.Light=="dark"?.74f:1.f;
            o.taille.w=base;
        };
        const float z=(hi+lo)*.5f;
        for(int i:{-1,1}) {
            auto& mur=poser(Bloc,Paroi,{i*(w+2),0,z},{4,2*h,hi-lo},couleurMur,slot);
            habiller(mur);
            auto& dalle=poser(Bloc,Sol,{0,i*(h+2),z},{2*w,4,hi-lo},couleurMur,slot);
            habiller(dalle);
            dalle.angles.z=0; // Le motif de sol n'affecte jamais la géométrie.
            dalle.ouvertures[0].rotation.w=t.Floor=="casino"?1:t.Floor=="checker_soft"?2:
                t.Floor=="disco"?3:t.Floor=="ice"?4:t.Floor=="lava"?5:t.Floor=="stars"?6:0;
        }
        for(int i:{-1,1})for(int j:{-1,1}){
            const auto rail=vue.neon;
            auto& o=poser(Bloc,Ligne,{i*(w-1),j*(h-1),z},{3,3,hi-lo},rail,slot);
            o.taille.w=base;
        }
        for(const auto& g:s.Gates) {
            float debut=base+g.Z, epaisseur=std::clamp(g.Thickness,40.f,700.f);
            if(debut+epaisseur<=visible||debut>std::min(hi,loin)) continue;
            if(g.Holes.size()>2) throw std::runtime_error("Plus de deux ouvertures dans une porte");
            auto& o=poser(Bloc,Porte,{0,0,debut+epaisseur*.5f},{2*w,2*h,epaisseur},couleurMur,slot);
            habiller(o);
            for(int i=0;i<g.Holes.Num();++i) {
                auto trou=FRicocheyLevelPack::EffectiveOpening(g.Holes[i],jeu.temps(),jeu.monde());
                o.ouvertures[i]=passage(trou);
            }
        }
        for(int i=0;i<s.Obstacles.Num();++i) {
            const auto& b=s.Obstacles[i];
            if((!slot&&jeu.casse(i))||b.Z+base+b.Depth<visible||b.Z+base>std::min(hi,loin))continue;
            auto centre=FRicocheyLevelPack::EffectiveObstacleCenter(b,jeu.temps(),jeu.monde());
            auto forme=b.Shape=="cylinder"?Cylindre:b.Shape=="sphere"?Bille:b.Shape=="cone"?Cone:
                       b.Shape=="pyramid"?Pyramide:Bloc;
            auto c=couleur(FRicocheyLevelPack::ParseHexColor(b.Color,s.Theme.MainColor(1)));
            auto& o=poser(forme,Obstacle,{float(centre.X),float(centre.Y),base+b.Z+b.Depth*.5f},
                          {b.Width,b.Height,b.Depth},c,slot);
            o.angles={b.RotationX,b.RotationY,b.Angle};
            habiller(o);
        }
        for(int i=0;i<s.PowerUps.Num();++i) {
            const auto& b=s.PowerUps[i];
            if((!slot&&jeu.pris(i))||b.Z+base<visible||b.Z+base>std::min(hi,loin)) continue;
            V c=b.Kind=="life"?V{.30f,1,.40f,1}:b.Kind=="shield"?V{.3f,.65f,1,1}:
                b.Kind=="x2"?V{1,.68f,.04f,1}:b.Kind=="multi"?V{1,.08f,.66f,1}:
                b.Kind=="smaller"||b.Kind=="fast"||b.Kind=="fog"?V{1,.12f,.05f,1}:V{.38f,.92f,1,1};
            V p={b.X,b.Y,b.Z+base};
            poser(Cristal,Bonus,p,{92,92,92},c,slot).angles={0,jeu.temps()*95,25};
            poser(Anneau,Bonus,p,{104,104,104},c,slot).angles={25,0,jeu.temps()*60};
        }
        for(const auto& b:s.Magnets) {
            if(b.Z+base+200<visible||b.Z+base>std::min(hi,loin))continue;
            const float k=std::max(.4f,b.Size);
            auto& o=poser(Aimant,Fer,{b.X*w/360,b.Y,base+b.Z},
                {168*k,std::max(10.f,b.Thickness),172*k,28*k},{1,.08f,.05f,1},slot);
            o.angles={b.RotationX,b.RotationY,b.RotationZ};
        }
        for(float bord:{-1.f,1.f}) {
            poser(Bloc,Ligne,{bord*(w-4),0,hi-2},{8,2*h,4},vue.neon);
            poser(Bloc,Ligne,{0,bord*(h-4),hi-2},{2*w,8,4},vue.neon);
        }
    }
    void construire(const Partie& jeu,float largeur,float hauteur,bool palette,bool confort){
        objets.clear();objets.reserve(70);
        const auto& e=jeu.etat();const auto& s=jeu.stage();
        float w=float(jeu.monde().X),h=float(jeu.monde().Y), r=FRicocheyOriginalArtSpec::BallGameplayRadius;
        float energie=1.f;
        if(!confort){
            auto& lumiere=s.Theme.Light;
            if(lumiere=="pulse"||lumiere=="disco"||lumiere=="strobe")
                energie+=.14f*std::sin(jeu.temps()*(lumiere=="pulse"?3.f:7.f));
        }
        vue={{largeur,hauteur,jeu.focale(),jeu.temps()},{w,h,float(e.Travel),jeu.boost()},
             {e.FogTime>0?1.f:0.f,energie,float(palette),float(confort)},
             palette?V{.04f,.78f,1,1}:teinte(s.Theme,1,.82f)};
        section(jeu,s,e.Stage,0,0.f);
        if(auto* apres=jeu.suivant())section(jeu,*apres,e.Mode==ERicocheyRunMode::Infinite?
            (e.Stage+7)%jeu.nbStages():e.Stage+1,1,s.Span);
        auto balle=[&](FVector2D b,float profondeur) {
            poser(Bille,Chrome,{float(b.X)*(w-r),-float(b.Y)*(h-r),float(e.Travel)+profondeur},{2*r,2*r,2*r},{1,1,1,1});
        };
        balle(e.Ball,e.BallDepth);
        for(auto& b:e.ExtraBalls)balle(b.Ball,b.BallDepth);
        auto pad=[&](FVector2D p,V c) {
            float a=jeu.demiRaquette(), b=FRicocheyOriginalArtSpec::PaddleStroke;
            float x=float(p.X)*std::max(40.f,w-a), y=-float(p.Y)*std::max(40.f,h-a);
            constexpr float d=FRicocheyOriginalArtSpec::PaddleDepth;
            for(float signe:{-1.f,1.f}){
                poser(Bloc,Cadre,{x+signe*(a-b/2),y,float(e.Travel)+d},{b,a*2,d},c);
                poser(Bloc,Cadre,{x,y+signe*(a-b/2),float(e.Travel)+d},{a*2,b,d},c);
            }
            c.w=FRicocheyOriginalArtSpec::PaddleGlassOpacity;
            poser(Bloc,Verre,{x,y,float(e.Travel)+d},{(a-b)*2,(a-b)*2,d},c);
        };
        if(e.bTwinActive) pad(e.TwinPaddle,{.12f,1,.45f,1});
        pad(e.Paddle,palette?V{1,.55f,.05f,1}:teinte(s.Theme,.86f,.99f,.065f));
    }
};
}
