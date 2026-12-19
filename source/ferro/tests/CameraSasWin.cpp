#include "Scene.hpp"
#include <cassert>
#include <cstdio>
static void cameraNormaleAuSas(FVector2D dim,bool confort,int division){
    Partie jeu{ERicocheyBareme::Ferro},temoin{ERicocheyBareme::Ferro};
    assert(jeu.reprendreVoyage({.section=7,.vies=5,.bareme=2}));
    assert(temoin.reprendreVoyage({.section=7,.vies=5,.bareme=2}));
    jeu.fenetre(dim.X,dim.Y);temoin.fenetre(dim.X,dim.Y);
    const auto& g=jeu.stage().Gates[2];
    assert(g.Id=="l07_g02"&&g.Holes.Num()==1&&g.Holes[0].Mode=="elevator");
    const double face=g.Z,fin=face+std::clamp(g.Thickness,40.f,700.f);
    Partie::VueSasMobile memoire;
    scene::Scene joueur,ancienne;
    double bond=0.,bondZ=0.,brut=0.,brutZ=0.;
    int propres=0,derriere=0,passes=0,recule=0;
    for(int t=1;t<=4400&&jeu.etat().Stage==7;++t){
        auto in=jeu.pilote();in.bBoost=false;
        assert(!in.bGodMode&&in.TravelLimit<0.);
        jeu.pas(in);temoin.pas(in);
        assert(jeu.trajectoireQA()==temoin.trajectoireQA());
        if(t%division)continue;
        const double voulu=jeu.etat().Travel-jeu.focale(confort);
        if(voulu<face-300.||voulu>fin+300.)continue;
        const auto old=ancienne.vue.oeil,dernier=joueur.vue.oeil;
        ancienne.construire(temoin,dim.X,dim.Y,false,confort);
        joueur.construire(jeu,dim.X,dim.Y,false,confort,nullptr,true,true,true,true,&memoire);
        const auto a=ancienne.vue.oeil,b=joueur.vue.oeil;
        assert(joueur.vue.projection.z==ancienne.vue.projection.z&&joueur.vue.monde.z==ancienne.vue.monde.z);
        if(propres){
            const auto brutXY=std::hypot(a.x-old.x,a.y-old.y);
            brut=std::max(brut,double(brutXY)/division);
            brutZ=std::max(brutZ,double(a.z-old.z)/division);
            bond=std::max(bond,double(std::hypot(b.x-dernier.x,b.y-dernier.y))/division);
            bondZ=std::max(bondZ,double(b.z-dernier.z)/division);
            recule+=b.z<dernier.z-.01f;
            if(division==1&&brutXY>70.){
                for(const auto& evt:temoin.evenements())
                    assert(evt.Type!=ERicocheySimEvent::GateHit&&evt.Type!=ERicocheySimEvent::GatePass);
                assert(!temoin.chocCoque());
            }
        }
        ++propres;
        if(b.z>=face&&b.z<=fin){
            const auto h=FRicocheyLevelPack::EffectiveOpening(g.Holes[0],jeu.temps(),jeu.monde());
            assert(FRicocheyLevelPack::OpeningAdmits(h,{b.x,b.y},17.99f));
            ++passes;
        }
        if(b.z>fin+50.){++derriere;if(derriere>20)break;}
    }
    assert(propres*division>120&&passes&&derriere&&bond<=10.01&&bondZ<=13.01&&recule==0);
    if(division==1)assert(brut>70.&&brutZ>45.);
    printf("Vrai ascenseur S8 %.0fx%.0f confort=%d lots=%d, max brut %.3f XY / %.3f Z → %.3f XY / %.3f Z ; %d poses dans vraie ouverture, physique/focale identiques.\n",
           dim.X,dim.Y,int(confort),division,brut,brutZ,bond,bondZ,passes);
}

int main(){
    for(auto dim:{FVector2D{1100,690},FVector2D{440,680}})
        for(bool confort:{false,true})for(int lot:{1,4,8})cameraNormaleAuSas(dim,confort,lot);
}
