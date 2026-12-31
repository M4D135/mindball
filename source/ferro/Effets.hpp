#pragma once
#include "Partie.hpp"
#ifdef RICOCHEY_VOYAGE_VIRAGE
#include "Portes.hpp"
#endif
#include "RicocheyOriginalArtSpec.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <vector>

namespace fx {
struct alignas(16) V {
    float x=0,y=0,z=0,w=0;
    V operator+(V b)const{return {x+b.x,y+b.y,z+b.z,w+b.w};}
    V operator*(float a)const{return {x*a,y*a,z*a,w*a};}
};
struct Lumiere { V position,teinte; };
struct Fente { FVector2D a,b;float largeur=0,relief=0; };
struct Fissure { FVector2D bille;uint32 graine;float flash=1; };
static_assert(sizeof(Fente)==40 && offsetof(Fente,largeur)==32 && sizeof(V)==16);
extern "C" {
void ferro_impact_paroi(V&,const FVector2D&,double,const FVector2D&,int);
void ferro_impact_obstacle(V&,const FVector2D&,float,float,float,bool);
size_t ferro_fissure(Fente*,const FVector2D&,uint32,int,const FVector2D&);
#ifdef RICOCHEY_VOYAGE_VIRAGE
void ferro_impact_dalle(V&,const portes::Sommet*,size_t);
#endif
}
struct Etincelle {V p,v,c;float reste=0,duree=1,taille=0;};
struct Front {V origine{};float age=1.f;};

// Base Rust : champs contigus, aucune #ifdef de disposition, vagueVitre toujours présent.
struct FxPartage {
    enum Motif { Prisme=0, Rangee=1, Orbites=2, Courant=3 };
    enum Relief { Optique=0, Conte=8, Cassure=16, Caustique=24, Cristaux=32, Dub=40, Voute=48, Damier=56 };
    struct Capsule { V couleur, vision; float radio; int motif; bool capsule; };
    static constexpr unsigned Max=96;
    static constexpr float dureeImpact=.42f, attenteImpact=.56f, monteeImpact=.075f;
    std::array<Etincelle,Max> elements{};
    Lumiere impact{};
    std::array<Front,2> fronts{};
    Front vagueVitre{};
    float ageImpact=attenteImpact,danger=0,passage=0,victoire=0,prise=0,force=0;
    int qualite=0,ancien=-1;
    float spanAncien=0;
    unsigned curseur=0;
    unsigned generation=0;
    float arcade=0,quantiteRadio=0,dureeVision=0;
    bool visionRamassee=false;
    ERicocheyPowerUpKind capsuleSon=ERicocheyPowerUpKind::Other;
    int motif=Prisme;
    V couleurArcade{},signatureVision{};
    unsigned bonusVisuels=0;
};
using Capsule = FxPartage::Capsule;
}
extern "C" {
void ferro_fx_commencer_vision(fx::FxPartage*,uint8_t,bool);
void ferro_fx_bonus(fx::FxPartage*,uint8_t);
bool ferro_fx_capsule_active(const fx::FxPartage*);
void ferro_fx_accent_arcade(fx::FxPartage*,uint8_t);
float ferro_fx_dose_capsule(const fx::FxPartage*,bool);
float ferro_fx_deformation_son(const fx::FxPartage*,bool);
float ferro_fx_dose_vision(const fx::FxPartage*);
void ferro_fx_intensite_arcade(const fx::FxPartage*,float,bool,fx::V*);
void ferro_fx_avancer(fx::FxPartage*,float,bool);
float ferro_fx_flash(float,float,bool);
unsigned ferro_fx_nombre(const fx::FxPartage*);
void ferro_fx_lancer(fx::FxPartage*,const fx::V*,const fx::V*,int,float,uint32_t,bool);
bool ferro_fx_amorcer_onde(fx::FxPartage*,const fx::V*);
void ferro_fx_onde(const fx::FxPartage*,bool,int,fx::V*);
void ferro_fx_contact(fx::FxPartage*,const fx::V*,const fx::V*,int,float,uint32_t,bool);
void ferro_fx_lumiere(const fx::FxPartage*,bool,fx::Lumiere*);
void ferro_fx_teinte_palette(const fx::FxPartage*,const fx::V*,fx::V*);
void ferro_fx_profil_capsule(uint8_t,fx::Capsule*);
float ferro_fx_duree_audio(uint8_t);
float ferro_fx_duree_capsule(uint8_t);
int ferro_fx_relief_capsule(uint8_t,bool);
bool ferro_fx_vision_sculptee(uint8_t);
int ferro_fx_variante_optique(uint8_t);
float ferro_fx_lisse(float);
}
namespace fx {
struct PasVisuel {
    FVector2D monde,raquette;
    double parcours;
    uint32 tick;
    int niveau;
    float portee,vitesse,boost,demi;
    bool confort,leger,trip;
};
static_assert(sizeof(PasVisuel)==72 && offsetof(PasVisuel,confort)==64);
static_assert(sizeof(FRicocheySimEventRecord)==48 && offsetof(FRicocheySimEventRecord,bVraiRenvoi)==41);
static_assert(int(ERicocheySimEvent::Win)==11 && int(ERicocheyPowerUpKind::Other)==12);
extern "C" float ferro_fx_section(FxPartage&,const PasVisuel&,const V&);
extern "C" void ferro_fx_impacts(FxPartage&,const PasVisuel&,const V&,const FRicocheySimEventRecord*,size_t,FVector2D&);
extern "C" uint8 ferro_fx_genre(const char*,size_t);
struct Effets : FxPartage {
    using Front=fx::Front;
    std::vector<Fissure> fissures;
    FVector2D dernierePerte{};
    int vies=-1;
    static ERicocheyPowerUpKind typeCapsule(const FString& k){
        return static_cast<ERicocheyPowerUpKind>(ferro_fx_genre(k.data(),k.size()));
    }
    static Capsule profilCapsule(ERicocheyPowerUpKind k){ Capsule out{}; ferro_fx_profil_capsule(static_cast<uint8_t>(k),&out); return out; }
    static Relief reliefCapsule(ERicocheyPowerUpKind genre,bool fortunes=true){ return static_cast<Relief>(ferro_fx_relief_capsule(static_cast<uint8_t>(genre),fortunes)); }
    static bool visionSculptee(ERicocheyPowerUpKind type){ return ferro_fx_vision_sculptee(static_cast<uint8_t>(type)); }
    static int varianteOptique(ERicocheyPowerUpKind type){ return ferro_fx_variante_optique(static_cast<uint8_t>(type)); }
    static float dureeAudio(ERicocheyPowerUpKind type){ return ferro_fx_duree_audio(static_cast<uint8_t>(type)); }
    static float dureeCapsule(ERicocheyPowerUpKind type){ return ferro_fx_duree_capsule(static_cast<uint8_t>(type)); }
    void commencerVision(ERicocheyPowerUpKind kind, bool ramassee){ ferro_fx_commencer_vision(this,static_cast<uint8_t>(kind),ramassee); }
    void bonus(ERicocheyPowerUpKind kind){ ferro_fx_bonus(this,static_cast<uint8_t>(kind)); }
    bool capsuleActive() const{ return ferro_fx_capsule_active(this); }
    void accentArcade(ERicocheyPowerUpKind kind){ ferro_fx_accent_arcade(this,static_cast<uint8_t>(kind)); }
    float doseCapsule(bool confort) const{ return ferro_fx_dose_capsule(this,confort); }
    float deformationSon(bool confort) const{ return ferro_fx_deformation_son(this,confort); }
    static float lisse(float u){ return ferro_fx_lisse(u); }
    float doseVision() const{ return ferro_fx_dose_vision(this); }
    V intensiteArcade(float boost,bool confort) const{ V out{}; ferro_fx_intensite_arcade(this,boost,confort,&out); return out; }
    void avancer(float dt,bool confort){
        ferro_fx_avancer(this,dt,confort);
        for(auto& f:fissures)f.flash=ferro_fx_flash(f.flash,dt,confort);
    }
    unsigned nombre() const{ return ferro_fx_nombre(this); }
    static V position(FVector2D balle,double profondeur,FVector2D monde){
        V p; ferro_impact_paroi(p,balle,profondeur,monde,0); return p;
    }
#ifdef RICOCHEY_VOYAGE_VIRAGE
    static V surDalle(V p,const std::vector<portes::Sommet>& v){
        ferro_impact_dalle(p,v.data(),v.size()); return p;
    }
    static V surObstacle(V p,const FRicocheyObstacleData& b,FVector2D centre){
        const bool rond=b.Shape.Equals("sphere",ESearchCase::IgnoreCase)||
            b.Shape.Equals("cylinder",ESearchCase::IgnoreCase)||b.Shape.Equals("cone",ESearchCase::IgnoreCase);
        ferro_impact_obstacle(p,centre,b.Angle,b.Width,b.Height,rond); return p;
    }
#endif
    static V impactDecor(const Partie& j,const ContactVisuel& hit,float decalage=0){
        const auto m=j.monde();
        auto p=position(hit.bille,hit.surface-decalage,m);
#ifdef RICOCHEY_VOYAGE_VIRAGE
        const int secteur=hit.origine.secteur-j.etat().Stage;
        const auto* section=secteur==0?&j.stage():secteur==1?j.suivant():nullptr;
        if(!section)return p;
        const int i=hit.origine.indice;
        if(hit.genre==ContactVisuel::Porte){
            if(!section->Gates.IsValidIndex(i))return p;
            const auto& g=section->Gates[i];
            if(g.Holes.IsEmpty())return p;
            TArray<FRicocheyHoleData> trous;
            for(const auto& h:g.Holes)trous.Add(FRicocheyLevelPack::EffectiveOpening(h,j.temps(),m));
            return surDalle(p,portes::maillage(float(m.X),float(m.Y),std::clamp(g.Thickness,40.f,700.f),trous));
        }
        if(section->Obstacles.IsValidIndex(i)){
            const auto& b=section->Obstacles[i];
            return surObstacle(p,b,FRicocheyLevelPack::EffectiveObstacleCenter(b,j.temps(),m));
        }
#endif
        return p;
    }
    void lancer(V p,V c,int compte,float streng,uint32 graine,bool confort){ ferro_fx_lancer(this,&p,&c,compte,streng,graine,confort); }
    bool amorcerOnde(V p){ return ferro_fx_amorcer_onde(this,&p); }
    V onde(bool confort,int indice=0) const{ V out{}; ferro_fx_onde(this,confort,indice,&out); return out; }
    void contact(V p,V c,int compte,float streng,uint32 t,bool confort){ ferro_fx_contact(this,&p,&c,compte,streng,t,confort); }
    void pas(const Partie& j,V neon,bool confort,bool qualiteBasse=false){
        avancer(float(FRicocheySimulation::FixedDeltaSeconds),confort);
        const auto& a=j.etat();
        const auto monde=j.monde();
        const uint32 t=uint32(a.Tick);
        const PasVisuel pas{monde,a.Paddle,a.Travel,t,a.Stage,j.stage().Span,a.Speed,j.boost(),
                            j.demiRaquette(),confort,qualiteBasse,j.enTrip()};
        const float decalage=ferro_fx_section(*this,pas,neon);
        for(const auto& c:j.contactsVisuels()){
            const bool porte=c.genre==ContactVisuel::Porte,casse=c.genre==ContactVisuel::Casse;
            contact(confort?position(c.bille,c.surface-decalage,monde):impactDecor(j,c,decalage),neon,porte?16:casse?26:10,porte||casse?1:.75f,t,confort);
        }
        const auto& evenements=j.evenements();
        ferro_fx_impacts(*this,pas,neon,evenements.GetData(),evenements.size(),dernierePerte);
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
        std::vector<Fente> v(30);
        v.resize(ferro_fissure(v.data(),f.bille,f.graine,indice,monde));
        return v;
    }
    Lumiere lumiere(bool confort) const{ Lumiere out{}; ferro_fx_lumiere(this,confort,&out); return out; }
    V teintePalette(V base) const{ V out{}; ferro_fx_teinte_palette(this,&base,&out); return out; }
};
static_assert(std::is_standard_layout_v<FxPartage>);
static_assert(std::is_trivially_copyable_v<FxPartage>);
static_assert(sizeof(V)==16&&alignof(V)==16);
static_assert(sizeof(Lumiere)==32&&alignof(Lumiere)==16);
static_assert(sizeof(Etincelle)==64&&alignof(Etincelle)==16);
static_assert(sizeof(Front)==32&&alignof(Front)==16);
static_assert(sizeof(FxPartage::Capsule)==48&&alignof(FxPartage::Capsule)==16);
static_assert(sizeof(ERicocheyPowerUpKind)==1);
static_assert(sizeof(FxPartage)==6384&&alignof(FxPartage)==16);
static_assert(offsetof(FxPartage,elements)==0);
static_assert(offsetof(FxPartage,impact)==6144);
static_assert(offsetof(FxPartage,fronts)==6176);
static_assert(offsetof(FxPartage,vagueVitre)==6240);
static_assert(offsetof(FxPartage,ageImpact)==6272);
static_assert(offsetof(FxPartage,danger)==6276);
static_assert(offsetof(FxPartage,passage)==6280);
static_assert(offsetof(FxPartage,victoire)==6284);
static_assert(offsetof(FxPartage,prise)==6288);
static_assert(offsetof(FxPartage,force)==6292);
static_assert(offsetof(FxPartage,qualite)==6296);
static_assert(offsetof(FxPartage,ancien)==6300);
static_assert(offsetof(FxPartage,spanAncien)==6304);
static_assert(offsetof(FxPartage,curseur)==6308);
static_assert(offsetof(FxPartage,generation)==6312);
static_assert(offsetof(FxPartage,arcade)==6316);
static_assert(offsetof(FxPartage,quantiteRadio)==6320);
static_assert(offsetof(FxPartage,dureeVision)==6324);
static_assert(offsetof(FxPartage,visionRamassee)==6328);
static_assert(offsetof(FxPartage,capsuleSon)==6329);
static_assert(offsetof(FxPartage,motif)==6332);
static_assert(offsetof(FxPartage,couleurArcade)==6336);
static_assert(offsetof(FxPartage,signatureVision)==6352);
static_assert(offsetof(FxPartage,bonusVisuels)==6368);
}
